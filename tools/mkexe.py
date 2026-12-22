# Exigo.exe -> ExigoHD.exe: static patches (every patch asserts the original bytes where they are known).
import re, struct
B = 0x400000

def build(src, dst):
    d = bytearray(open(src, 'rb').read())
    def patch(va, old, new):
        o=va-B
        assert d[o:o+len(old)]==bytes(old), (hex(va), d[o:o+len(old)].hex(), bytes(old).hex())
        d[o:o+len(new)]=new
    # Resolutions: width->height comes from aoxhook.dll (it hooks the helper at 0x45fcc0, src\resolution.cpp).
    def call(at, tgt): return b'\xe8'+struct.pack('<i', tgt-(at+5))
    # import redirect
    for m in re.finditer(rb'libxml2\.dll',d): d[m.start():m.start()+11]=b'aoxhook.dll'
    # cvar ui_Resolution validator (45fd10): return helper(atoi(value))
    blk = b'\x50'+call(0x45fd22,0x45fcc0)+b'\x83\xc4\x04\xc3'
    patch(0x45fd21, bytes(d[0x45fd21-B:0x45fd21-B+len(blk)]), blk)
    # display mode setup (461150): ebx = helper(width)
    blk = b'\x55'+call(0x46117a,0x45fcc0)+b'\x83\xc4\x04\x8b\xd8\xeb'+bytes([0x4611a6-(0x461179+13)])
    patch(0x461179, bytes(d[0x461179-B:0x461179-B+len(blk)]), blk)
    # 1280-class checks -> any width >= 1280
    patch(0x52b38f, b'\x3d\x00\x05\x00\x00\x75', b'\x3d\x00\x05\x00\x00\x7c')   # per-resolution UI constants
    patch(0x529569, b'\x3d\x00\x05\x00\x00\x75', b'\x3d\x00\x05\x00\x00\x7c')   # window sizes
    patch(0x5645cb, b'\x3d\x00\x05\x00\x00\x74', b'\x3d\x00\x05\x00\x00\x7d')   # mode-set failure fallback
    # camera tweaks from v1 (32.0 -> 42.0)
    for va in (0x43f198, 0x44280f, 0x44282d):
        patch(va, b'\x00\x00\x00\x42', b'\x00\x00\x28\x42')
    # startup logos / intro movies: no hard patch any more, aoxhook.dll ties the check to the ui_SkipIntro cvar (Options > Game)
    # GUI default MaxSize 2048 -> 8192
    patch(0x6e209d, b'\xb9\x00\x08\x00\x00', b'\xb9\x00\x20\x00\x00')
    # HUD calc at 542357: call cave that maps W -> virtual 1280x1024 (v1 approach); cave in dead code at 78ab90
    cave = bytes.fromhex('8b4c2404') + b'\x81\xf9\x00\x05\x00\x00' + bytes.fromhex('7e0bb800040000bf00050000c3') + bytes.fromhex('e9') + struct.pack('<i', 0x45fcc0 - (0x78ab90+4+6+13+5))
    patch(0x78ab90, bytes(d[0x78ab90-B:0x78ab90-B+len(cave)]), cave)
    rel = 0x78ab90 - (0x542357+5)
    patch(0x542357, b'\xe8'+struct.pack('<i', 0x45fcc0-(0x542357+5)), b'\xe8'+struct.pack('<i', rel))
    # large address aware: 4 GB of address space instead of 2 on 64-bit Windows
    pe = struct.unpack_from('<I', d, 0x3c)[0]
    assert d[pe:pe+4] == b'PE\0\0'
    flags = struct.unpack_from('<H', d, pe+22)[0]
    assert flags == 0x10e, hex(flags)
    struct.pack_into('<H', d, pe+22, flags | 0x20)
    open(dst, 'wb').write(d)
