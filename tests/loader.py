"""Exercise the packaged 64-bit SKSE query export without starting Skyrim."""
import ctypes as c
import sys
from pathlib import Path

class Info(c.Structure):
    _fields_ = [('infoVersion', c.c_uint32), ('name', c.c_char_p), ('version', c.c_uint32)]

def check(path):
    dll = c.WinDLL(str(Path(path).resolve()))
    query = dll.SKSEPlugin_Query
    query.argtypes = [c.c_void_p, c.POINTER(Info)]
    query.restype = c.c_bool
    metadata = (c.c_uint32 * (0x350 // 4)).in_dll(dll, 'SKSEPlugin_Version')
    if metadata[:2] != [1, 0x00090060]:
        raise ValueError('Wrong plugin version')
    versions = metadata[0x30c // 4:0x34c // 4]
    if not {0x01064920, 0x01070680}.issubset(versions[:versions.index(0)]) or metadata[0x308 // 4] & 5 != 5:
        raise ValueError('Missing AE runtime or Address Library/updated structs flags')
    if hasattr(dll, 'SetTestRuntime'):
        raise ValueError('Test log directory linked into production DLL')
    for runtime, editor, expected in [
        (0x010400F0, 0, True), (0x010400F1, 0, True),
        (0x01064920, 0, True), (0x01070680, 0, True),
        (0x01064920, 1, False), (0x01064930, 0, False),
        (0x01050610, 0, True), (0x01040100, 0, False),
        (0x010400F2, 0, False), (0x010400F0, 1, False)
    ]:
        info = Info()
        skse = (c.c_uint32 * 16)(0x020000C0, runtime, 0, editor)
        if query(skse, c.byref(info)) != expected:
            raise ValueError(f'Wrong query result for {runtime:#x}, editor={editor}')
        if expected and (info.name != b'KineticRig' or info.version != 0x906):
            raise ValueError('Wrong legacy plugin identity')
    print('PASS AE 1.6.1170 / 1.7.104, VR 1.4.15.0/.1 and SE 1.5.97 queries, metadata and guards')

if __name__ == '__main__':
    check(sys.argv[1])
