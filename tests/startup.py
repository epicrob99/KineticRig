"""Run SKSEPlugin_Load once per process with the real plugin objects and a private log path."""
import ctypes as c
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile


def run(fixture, case):
    c.windll.kernel32.SetErrorMode(0x8003)
    os.environ["TMP"] = os.environ["TEMP"] = os.getcwd()
    logs = Path("logs")
    logs.mkdir()
    normal = logs / "KineticRig.log"
    fallback = Path("KineticRig-startup.log")
    if case in ("blocked", "both-blocked"):
        normal.mkdir()
    if case == "both-blocked":
        fallback.mkdir()
    scripts = Path("Data/Scripts")
    scripts.mkdir(parents=True)
    if case != "missing-script":
        (scripts / "KineticRigNative.pex").touch()
    plugins = Path("Data/SKSE/Plugins")
    plugins.mkdir(parents=True)
    if case == "cbp":
        (plugins / "cbp.dll").touch()
    # Only the format/runtime prefix is read during load. No game relocations.
    library = plugins / "versionlib-1-6-1170-0.bin"
    if case != "missing-library":
        header = struct.pack("<6I12sII", 2, 1, 6, 1130 if case == "wrong-library" else 1170,
                             0, 12, b"SkyrimSE.exe", 8, 1)
        library.write_bytes(header if case == "truncated-library" else header + struct.pack("<BQQ", 0, 1, 16))

    ptr, uint = c.c_void_p, c.c_uint32
    callbacks = []

    def address(signature, fn):
        callback = signature(fn)
        callbacks.append(callback)
        return c.cast(callback, ptr).value

    registered = []
    def papyrus(fn):
        registered.append("papyrus")
        return bool(fn) and case != "reject-papyrus"

    def messages(handle, name, fn):
        registered.append("messages")
        return handle == 7 and name == b"SKSE" and bool(fn) and case != "reject-messages"

    interfaces = {
        2: (ptr * 2)(1, address(c.CFUNCTYPE(c.c_bool, ptr), papyrus)),
        4: (ptr * 3)(2, None, None),
        5: (ptr * 4)(2, address(c.CFUNCTYPE(c.c_bool, uint, c.c_char_p, ptr), messages),
                     None, address(c.CFUNCTYPE(ptr, uint), lambda _: None)),
    }
    if case.startswith("missing-interface-"):
        del interfaces[int(case[-1])]

    class SKSE(c.Structure):
        _fields_ = [("version", uint), ("runtime", uint), ("editor", uint), ("isEditor", uint),
                    ("query", ptr), ("handle", ptr), ("release", ptr), ("info", ptr)]

    skse = SKSE(0x02020060, 0x01064920, 0, 0,
                address(c.CFUNCTYPE(ptr, uint), lambda i: c.addressof(interfaces[i]) if i in interfaces else None),
                address(c.CFUNCTYPE(uint), lambda: 7), address(c.CFUNCTYPE(uint), lambda: 0), None)
    dll = c.WinDLL(fixture)
    dll.SetTestRuntime.restype = c.c_bool
    if not dll.SetTestRuntime():
        raise RuntimeError("Unable to set simulated runtime")
    load = dll.SKSEPlugin_Load
    load.argtypes = [c.POINTER(SKSE)]
    load.restype = c.c_bool
    success = load(c.byref(skse))
    expected = case in ("normal", "blocked", "both-blocked")
    print(case, success, registered, flush=True)
    calls = ["papyrus", "messages"] if expected or case == "reject-messages" else []
    if case == "reject-papyrus":
        calls = ["papyrus"]
    if success != (expected or case == "reject-messages") or registered != calls:
        raise RuntimeError("Unexpected load or registration result")
    if case != "both-blocked":
        trace = fallback.read_text()
        assert "1.6.1170" in trace and "SKSE::Init" in trace
        assert ("Loaded Kinetic Rig" in trace) == expected
        if case == "normal":
            assert "Loaded Kinetic Rig" in normal.read_text()
        if case == "blocked":
            assert "KineticRig.log unavailable" in trace
        if not expected:
            assert "Disabled" in trace


if __name__ == "__main__":
    fixture = Path(sys.argv[1]).resolve()
    if len(sys.argv) == 3:
        run(str(fixture), sys.argv[2])
    else:
        for case in ("normal", "blocked", "both-blocked", "cbp", "missing-script",
                     "missing-library", "wrong-library", "truncated-library", "reject-papyrus", "reject-messages",
                     "missing-interface-2", "missing-interface-4", "missing-interface-5"):
            with tempfile.TemporaryDirectory() as tmp:
                subprocess.run([sys.executable, __file__, fixture, case], cwd=tmp, check=True, timeout=15)
        print("PASS simulated SKSE 2.2.6 / Skyrim 1.6.1170 plugin load and failure paths")
