"""python test_build.py <folder with Saber.m2>: every colour gives a model and skin the client can read."""
import struct
import sys
from pathlib import Path

import build

source = Path(sys.argv[1])
m2, sk = (source / "Saber.m2").read_bytes(), (source / "Saber00.skin").read_bytes()
skin = build.skin(sk)
nv, ov, ni, oi, nb, ob, ns, os_, nbatch, obatch = struct.unpack_from("<10I", skin, 4)
vertices, indices = struct.unpack_from(f"<{nv}H", skin, ov), struct.unpack_from(f"<{ni}H", skin, oi)
assert (nv, nb, ns, nbatch) == (build.VERTS + 4, nv, 3, 3) and max(indices) < nv and sorted(vertices) == list(range(nv))
assert obatch + 24 * nbatch <= len(skin)
SIZES = {0x14: 4, 0x1C: 64, 0x2C: 88, 0x34: 2, 0x3C: 48, 0x48: 40, 0x50: 16, 0x70: 4, 0x78: 2, 0xF0: 40, 0x100: 36}
for saber in build.SABERS:
    core, glow, loop = build.looks(saber)
    d = build.model(m2, core, glow, loop)
    at = {o: struct.unpack_from("<2I", d, o) for o in SIZES}
    assert all(offset + n * SIZES[o] <= len(d) for o, (n, offset) in at.items()), saber[0]
    # the pack's own vertices follow the four new ones unchanged
    assert d[at[0x3C][1] + 4 * 48:][:build.VERTS * 48] == m2[1489:1489 + build.VERTS * 48], saber[0]
    for i, keys in enumerate((core, glow)):
        kind, clock, _, times, _, values = struct.unpack_from("<HHIIII", d, at[0x48][1] + 40 * i)
        n, t = struct.unpack_from("<2I", d, times)
        count, v = struct.unpack_from("<2I", d, values)
        t = struct.unpack_from(f"<{n}I", d, t)
        v = [struct.unpack_from("<3f", d, v + 12 * k) for k in range(count)]
        assert n == count and all(abs(a - b) < 1e-6 for key, want in zip(v, keys) for a, b in zip(key, want)), saber[0]
        if loop:
            assert v[0] == v[-1] and t[-1] == loop == struct.unpack_from("<I", d, at[0x14][1] + 4 * clock)[0] and kind == 1
        else:
            assert (kind, clock, n) == (0, 0xFFFF, 1)
print(len(build.SABERS), "lightsabers ok")
