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
    legacy=plugins/"KineticRig.ini"
    user=plugins/"KineticRig/User.ini"
    user.parent.mkdir()
    defaults=user.with_name("Defaults.ini")
    defaults.write_bytes(b"[Regions]\nButtJiggle=100\n")
    previous=b"[Regions]\r\nButtJiggle=159\r\n[Import]\r\nAttachments=80-CBPC-005.ini\r\n"
    if case in ("legacy","migrated","reject-messages","readonly-user"):
        legacy.write_bytes(previous)
    if case=="migrated":
        user.write_bytes(b"[Regions]\nButtJiggle=83\n")
    if case in ("current","future"):
        stamped=b"[Tuning]\nTuningVersion="+(b"0.9.7" if case=="current" else b"0.9.8")+b"\n[Regions]\nButtJiggle=83\n"
        user.write_bytes(stamped)
    if case=="readonly-user":
        user.mkdir()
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
    if case=="normal":
        # Provide a real ABI-shaped co-save interface to the fixture. Verify
        # its callbacks, including unresolved forms and clearing on revert.
        serializer={}
        records=[]
        written=[]
        region=0x4B525247
        ultra=0x4B524754
        payload=b"[Profile]\nFormat=1\n[ Tune Chest.* ]\nMul.motion=0.8\n"
        records.extend([(region,struct.pack("<III",0xff000001,9,0)+payload),
                        (region,struct.pack("<III",0xff000002,99,1)+payload),
                        (ultra,struct.pack("<III",20,7,3))])
        def register(key):
            def setter(handle,fn):
                serializer[key]=c.CFUNCTYPE(None,ptr)(fn)
            return address(c.CFUNCTYPE(None,uint,ptr),setter)
        def next_record(kind,version,length):
            if not records:return False
            kind[0],version[0],length[0]=records[0][0],1,len(records[0][1])
            return True
        def read_record(buf,n):
            data=records.pop(0)[1]
            if len(data)!=n:return 0
            c.memmove(buf,data,n)
            return n
        def write_record(kind,version,buf,n):
            written.append((kind,version,c.string_at(buf,n)))
            return True
        def resolve(old,new):
            new[0]=old+1 if old==9 else old
            return old!=99
        uref=c.POINTER(uint)
        interfaces[3]=(ptr*13)(4,address(c.CFUNCTYPE(None,uint,uint),lambda h,k:serializer.update(id=k)),
            register("revert"),register("save"),register("load"),None,
            address(c.CFUNCTYPE(c.c_bool,uint,uint,ptr,uint),write_record),None,None,
            address(c.CFUNCTYPE(c.c_bool,uref,uref,uref),next_record),
            address(c.CFUNCTYPE(uint,ptr,uint),read_record),None,address(c.CFUNCTYPE(c.c_bool,uint,uref),resolve))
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
    if case=="normal":
        assert serializer["id"]==region
        def invoke(key):
            serializer[key](c.addressof(interfaces[3]))
        invoke("load")
        invoke("save")
        assert sorted(written)==sorted([(region,1,struct.pack("<III",0xff000001,10,0)+payload),
                                        (ultra,1,struct.pack("<III",20,7,3))]),written
        written.clear()
        invoke("revert")
        invoke("save")
        assert not written
        print("PASS co-save callbacks, reference resolution and revert",flush=True)
    expected = case in ("normal", "blocked", "both-blocked","legacy","migrated","readonly-user","current","future")
    print(case, success, registered, flush=True)
    calls = ["papyrus", "messages"] if expected or case == "reject-messages" else []
    if case == "reject-papyrus":
        calls = ["papyrus"]
    if success != (expected or case == "reject-messages") or registered != calls:
        raise RuntimeError("Unexpected load or registration result")
    assert defaults.read_bytes()==b"[Regions]\nButtJiggle=100\n"
    if legacy.exists():
        assert legacy.read_bytes()==previous
    if case=="legacy":
        assert "ButtJiggle=118" in user.read_text() and "Attachments=80-CBPC-005.ini" in user.read_text()
        assert "TuningVersion=0.9.7" in user.read_text()
    elif case=="migrated":
        assert "ButtJiggle=61" in user.read_text() and "TuningVersion=0.9.7" in user.read_text()
        assert user.with_suffix(".ini.pre-0.9.7").read_bytes()==b"[Regions]\nButtJiggle=83\n"
    elif case in ("current","future"):
        assert user.read_bytes()==stamped and not user.with_suffix(".ini.pre-0.9.7").exists()
    elif case=="readonly-user":
        assert user.is_dir()
    elif expected:
        assert user.read_text()=="[Tuning]\nTuningVersion=0.9.7\n"
    else:
        assert not user.exists()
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
        for case in ("normal", "legacy", "migrated", "current", "future", "readonly-user", "blocked", "both-blocked", "cbp", "missing-script",
                     "missing-library", "wrong-library", "truncated-library", "reject-papyrus", "reject-messages",
                     "missing-interface-2", "missing-interface-4", "missing-interface-5"):
            with tempfile.TemporaryDirectory() as tmp:
                subprocess.run([sys.executable, __file__, fixture, case], cwd=tmp, check=True, timeout=15)
        print("PASS simulated SKSE 2.2.6 / Skyrim 1.6.1170 plugin load and failure paths")
