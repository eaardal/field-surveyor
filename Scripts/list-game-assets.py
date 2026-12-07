#!/usr/bin/env python3
# Lists every asset path in the shipped game's IoStore container (its .utoc directory index), as
# /Game/... paths. The starter project lacks most game assets, so this is how to find a real path:
#
#   python3 -I Scripts/list-game-assets.py | grep Desc_Crystal
#
# Default container: the Steam install's FactoryGame-Windows.utoc; or pass a .utoc path.
import struct, sys

def read_fstring(b, o):
    n = struct.unpack_from('<i', b, o)[0]; o += 4
    if n == 0: return '', o
    if n < 0:
        n = -n; s = b[o:o + 2 * n].decode('utf-16-le').rstrip('\0'); return s, o + 2 * n
    s = b[o:o + n].decode('latin-1').rstrip('\0'); return s, o + n

import os
default = os.path.expanduser('~/.local/share/Steam/steamapps/common/Satisfactory/FactoryGame/Content/Paks/FactoryGame-Windows.utoc')
b = open(sys.argv[1] if len(sys.argv) > 1 else default, 'rb').read()
assert b[:16] == b'-==--==--==--==-'
version = b[16]
(hdr_size, entry_count, block_count, block_entry_size, cm_count, cm_len, block_size, dir_size,
 part_count) = struct.unpack_from('<9I', b, 20)
container_id, = struct.unpack_from('<Q', b, 56)
flags = b[80]
seeds_count, = struct.unpack_from('<I', b, 84)
partition_size, = struct.unpack_from('<Q', b, 88)
no_hash_count, = struct.unpack_from('<I', b, 96)
o = hdr_size
o += 12 * entry_count + 10 * entry_count
o += 4 * seeds_count + 4 * no_hash_count
o += block_entry_size * block_count
o += cm_count * cm_len
if flags & 4:  # signed
    hash_size, = struct.unpack_from('<i', b, o); o += 4
    o += 2 * hash_size + 20 * block_count
d = b[o:o + dir_size]
p = 0
mount, p = read_fstring(d, p)
n, = struct.unpack_from('<i', d, p); p += 4
dirs = [struct.unpack_from('<4I', d, p + 16 * i) for i in range(n)]; p += 16 * n
n, = struct.unpack_from('<i', d, p); p += 4
files = [struct.unpack_from('<3I', d, p + 12 * i) for i in range(n)]; p += 12 * n
n, = struct.unpack_from('<i', d, p); p += 4
strings = []
for i in range(n):
    s, p = read_fstring(d, p); strings.append(s)
NONE = 0xFFFFFFFF
def walk(i, path):
    while i != NONE:
        name, child, sibling, first_file = dirs[i]
        here = path + ('/' + strings[name] if name != NONE else '')
        f = first_file
        while f != NONE:
            fname, nxt, _ = files[f]
            asset = (mount + here.lstrip('/') + '/' + strings[fname]).replace('../../../FactoryGame/Content/', '/Game/')
            print(asset); f = nxt
        walk(child, here)
        i = sibling
walk(0, '')
