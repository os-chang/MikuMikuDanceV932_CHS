# -*- coding: utf-8 -*-
"""Append a PE section containing an import descriptor for chs_plugin.dll.

The Windows loader loads the DLL before the executable entry point, so the
plugin installs its hooks without an external launcher. The icon and all other
resources are untouched.
"""
import struct, sys, shutil, os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

SRC = 'tools/MikuMikuDance.base.exe'
DST = 'bin/MikuMikuDance.exe'
DLL = 'chs_plugin.dll'

u16 = lambda d, o: struct.unpack_from('<H', d, o)[0]
u32 = lambda d, o: struct.unpack_from('<I', d, o)[0]


def align(v, a):
    return (v + a - 1) // a * a


def main():
    data = bytearray(open(os.path.join(ROOT, SRC), 'rb').read())
    pe = u32(data, 0x3c)
    nsec = u16(data, pe + 6)
    opt = pe + 24
    optsize = u16(data, pe + 20)
    sec_tab = opt + optsize
    file_align = u32(data, opt + 36)
    sect_align = u32(data, opt + 32)
    image_size = u32(data, opt + 56)

    secs = []
    p = sec_tab
    for _ in range(nsec):
        name = bytes(data[p:p + 8]).rstrip(b'\0').decode('latin1')
        vs, va, rs, ra = struct.unpack_from('<IIII', data, p + 8)
        secs.append([name, va, vs, rs, ra])
        p += 40

    def rva_to_off(rva):
        for name, va, vs, rs, ra in secs:
            if va <= rva < va + max(vs, rs):
                return ra + (rva - va)
        raise ValueError('bad rva %x' % rva)

    # New section: next aligned RVA after last section, next aligned file offset
    last = max(s[1] + max(s[2], s[3]) for s in secs)
    new_rva = align(last, sect_align)
    new_raw = align(len(data), file_align)
    new_size = 0x400

    # Import descriptors: copy originals, append one for chs_plugin.dll
    imp_rva = u32(data, opt + 112 + 8)
    imp_off = rva_to_off(imp_rva)
    descriptors = []
    q = imp_off
    while True:
        vals = struct.unpack_from('<IIIII', data, q)
        if not any(vals):
            break
        descriptors.append(vals)
        q += 20

    # Layout inside new section:
    #   0x000 descriptors (20 * (n+1))
    #   0x200 DLL name "chs_plugin.dll\0"
    #   0x280 hint/name for a dummy export, plus IAT/ILT thunk arrays
    desc_off = 0
    name_off = 0x200
    thunk_off = 0x280
    dll_name_off = new_rva + name_off
    hint_name_off = new_rva + thunk_off

    blob = bytearray(new_size)
    # Original descriptors keep their OriginalFirstThunk / FirstThunk addresses.
    for i, (ilt, ts, fc, nm, iat) in enumerate(descriptors):
        struct.pack_into('<IIIII', blob, desc_off + i * 20, ilt, ts, fc, nm, iat)
    n = len(descriptors)
    # Appended descriptor: one thunk, name pointer, IAT copy of the same thunk.
    struct.pack_into('<IIIII', blob, desc_off + n * 20,
                     thunk_off + new_rva, 0, 0, dll_name_off, thunk_off + new_rva + 16)
    # DLL name only. Import by ordinal so no export is required.
    blob[name_off:name_off + len(DLL) + 1] = DLL.encode() + b'\0'
    ordinal_thunk = 0x8000000000000001   # ordinal 1, no name
    struct.pack_into('<Q', blob, thunk_off + 8, ordinal_thunk)       # ILT
    struct.pack_into('<Q', blob, thunk_off + 16, ordinal_thunk)      # IAT
    struct.pack_into('<Q', blob, thunk_off + 24, 0)                  # terminator

    # Append section header
    header = bytearray(40)
    header[0:8] = b'.chs\0\0\0\0'
    struct.pack_into('<IIII', header, 8, new_size, new_rva, new_size, new_raw)
    struct.pack_into('<I', header, 36, 0x60000020)   # CODE | EXECUTE | READ
    data.extend(b'\0' * (new_raw - len(data)))
    data.extend(blob)
    data[sec_tab + nsec * 40:sec_tab + (nsec + 1) * 40] = header

    # Update PE header
    struct.pack_into('<H', data, pe + 6, nsec + 1)
    struct.pack_into('<I', data, opt + 56, image_size + sect_align)
    struct.pack_into('<I', data, opt + 112 + 8, new_rva)
    struct.pack_into('<I', data, opt + 112 + 12, 20 * (n + 1))
    struct.pack_into('<I', data, opt + 64, 0)   # clear checksum

    open(os.path.join(ROOT, DST), 'wb').write(data)
    print('%s written: %d bytes, import of %s appended' % (DST, len(data), DLL))


if __name__ == '__main__':
    main()
