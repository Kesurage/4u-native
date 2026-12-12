#!/usr/bin/env python3
"""Parse an APK's signing block: which signature schemes, and the signer
certificate's SHA-256 fingerprint (the same 'first 8 bytes' form the app's
own diag prints). Untrusted APKs are read, never executed."""
import sys, struct, hashlib, zipfile

MAGIC = b'APK Sig Block 42'

def u32(b, o): return struct.unpack_from('<I', b, o)[0]
def u64(b, o): return struct.unpack_from('<Q', b, o)[0]

def lp(b, o):
    """one uint32-length-prefixed field -> (bytes, next offset)"""
    n = u32(b, o)
    return b[o+4:o+4+n], o+4+n

def eocd(data):
    i = data.rfind(b'PK\x05\x06')
    if i < 0: sys.exit('no EOCD')
    cd_off = u32(data, i+16)
    # ZIP64? our APKs are small; plain EOCD is fine
    return cd_off

def signing_block(data, cd_off):
    if data[cd_off-16:cd_off] != MAGIC:
        return None, []
    size = u64(data, cd_off-24)
    start = cd_off - size - 8
    pairs = []
    o = start + 8
    end = cd_off - 24
    while o < end:
        n = u64(data, o); o += 8
        pid = u32(data, o)
        pairs.append((pid, data[o+4:o+n]))
        o += n
    return start, pairs

def certs_from_v2(value):
    signers, _ = lp(value, 0)
    o = 0; out = []
    while o < len(signers):
        signer, o = lp(signers, o)
        signed_data, _ = lp(signer, 0)
        _, p = lp(signed_data, 0)          # digests
        certificates, _ = lp(signed_data, p)
        co = 0
        while co < len(certificates):
            cert, co = lp(certificates, co)
            out.append(cert)
    return out

def certs_from_v3(value):
    # v3 signer: signed-data, minSdk(u32), maxSdk(u32), signatures, pubkey
    signers, _ = lp(value, 0)
    o = 0; out = []
    while o < len(signers):
        signer, o = lp(signers, o)
        signed_data, p = lp(signer, 0)
        _, p = lp(signed_data, 0)          # digests
        certificates, _ = lp(signed_data, p)
        co = 0
        while co < len(certificates):
            cert, co = lp(certificates, co)
            out.append(cert)
    return out

def report(path):
    data = open(path, 'rb').read()
    print('== %s (%d bytes)' % (path, len(data)))
    z = zipfile.ZipFile(path)
    v1 = [n for n in z.namelist() if n.startswith('META-INF/') and
          n.upper().endswith(('.RSA', '.DSA', '.EC', '.SF'))]
    print('v1 (META-INF):', v1 if v1 else 'none')
    cd_off = eocd(data)
    start, pairs = signing_block(data, cd_off)
    if start is None:
        print('NO APK signing block: UNSIGNED -> Android refuses outright')
        return
    names = {0x7109871a: 'v2', 0xf05368c0: 'v3', 0x1b93ad61: 'v3.1',
             0x42726577: 'v4-replay?'}
    for pid, value in pairs:
        nm = names.get(pid, hex(pid))
        try:
            certs = certs_from_v2(value) if pid == 0x7109871a else \
                    certs_from_v3(value) if pid in (0xf05368c0, 0x1b93ad61) else []
        except Exception as e:
            certs = []; nm += ' (parse: %s)' % e
        print('scheme %s: %d signer cert(s)' % (nm, len(certs)))
        for c in certs:
            sha = hashlib.sha256(c).hexdigest()
            md5  = hashlib.md5(c).hexdigest()
            print('   SHA-256:', sha)
            print('   first-8 (diag form):', sha[:16])
            print('   MD5:', md5)
    # the build's git commit, if AGP wrote it
    try:
        print('version-control-info:', z.read('META-INF/version-control-info.textproto').decode(errors='replace').strip())
    except KeyError:
        pass

for p in sys.argv[1:]:
    report(p)
    print()
