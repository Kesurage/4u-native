#!/usr/bin/env python3
"""Read versionCode / versionName / sdk levels straight out of an APK's
binary AndroidManifest.xml. Untrusted APKs are only read, never run."""
import sys, zipfile, struct

def u16(b, o): return struct.unpack_from('<H', b, o)[0]
def u32(b, o): return struct.unpack_from('<I', b, o)[0]

ATTRS = {0x0101021b: 'versionCode', 0x0101021c: 'versionName',
         0x0101020c: 'minSdk', 0x01010270: 'targetSdk',
         0x01010203: 'platformBuildVersionCode', 0x01010221: 'compileSdk'}

def parse(path):
    z = zipfile.ZipFile(path)
    b = z.read('AndroidManifest.xml')
    if b[:4] != b'\x03\x00\x08\x00':
        print('  manifest header:', b[:8].hex())
    # string pool
    n_str = u32(b, 8)
    flags = u32(b, 16)
    str_start = u32(b, 20)
    utf8 = bool(flags & (1 << 8))
    def get_str(i):
        o = str_start
        for k in range(i):
            if utf8:
                # u16le len, u8? , then u8 len, u8? then bytes... simple skip:
                l1 = b[o] | (b[o+1] << 8); o += 2
                l2 = b[o]; o += 1 + l2  # jump over the chars
            else:
                l = u16(b, o); o += 2 + l * 2
        if utf8:
            l2 = b[o+1]
            return b[o+2:o+2+l2].decode('utf-8', 'replace')
        l = u16(b, o)
        return b[o+2:o+2+l*2].decode('utf-16-le', 'replace')
    print('  strings:', n_str)
    o = str_start
    o += u32(b, 12)  # headersAt
    # after string pool: 4-byte aligned; then the XML resource map, then nodes
    o = (o + 3) & ~3
    # skip RES_XML_RESOURCE_MAP_TYPE chunks (0x0180)
    while u16(b, o + 2) == 0x0180:
        o += u32(b, o) + 0  # full chunk
        o = (o + 3) & ~3
    # now walk start-element nodes
    depth = []
    cur = None
    out = []
    while o < len(b) - 8:
        typ = u16(b, o + 2)
        size = u32(b, o)
        if typ == 0x0102:  # START_ELEMENT
            line = u32(b, o + 8)
            ns = u32(b, o + 20)
            name = u32(b, o + 24)
            nattr = u16(b, o + 28)
            tag = get_str(name)
            ao = o + 36
            vals = []
            for k in range(nattr):
                a_ns = u32(b, ao); a_name = u32(b, ao + 4)
                a_raw = u32(b, ao + 8)
                a_type = u32(b, ao + 16) >> 24
                a_data = u32(b, ao + 16) & 0xFFFFFF
                vals.append((get_str(a_name), a_type, a_data, a_raw))
                ao += 20
            out.append((tag, vals))
        elif typ == 0x0103:  # END_ELEMENT
            pass
        o += size
    for tag, vals in out[:14]:
        print('  <%s>' % tag)
        for nm, t, d, raw in vals:
            if nm in ATTRS or nm in ('label', 'name', 'debuggable', 'extractNativeLibs', 'useEmbeddedDex', 'hasCode'):
                s = get_str(raw) if t == 3 else d
                print('     %-24s type=%d value=%s' % (nm, t, s))

for p in sys.argv[1:]:
    print('== ' + p)
    try:
        parse(p)
    except Exception as e:
        import traceback; traceback.print_exc()
