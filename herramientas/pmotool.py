#!/usr/bin/env python3
"""MHP3rd .pac/.pmo tool: pac -> obj, obj -> pac (usa un .pac donante: huesos, material, textura)."""
import sys, struct, math, argparse, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pmolib import *

def al(n, a=16): return (n + a - 1) // a * a

def pac_build(parts):
    cur = 0x30; offs = []
    for p in parts:
        offs.append(cur); cur = al(cur + len(p), 16)
    out = bytearray(cur)
    struct.pack_into('<I', out, 0, len(parts))
    for i, (o, p) in enumerate(zip(offs, parts)):
        struct.pack_into('<II', out, 4 + i * 8, o, len(p)); out[o:o + len(p)] = p
    return bytes(out)

def read_obj(path, scale=1.0, swap=None):
    P = []; T = []; N = []; groups = {}; cur = 'mat0'
    for ln in open(path, errors='ignore'):
        t = ln.split()
        if not t: continue
        if t[0] == 'v': P.append([float(x) * scale for x in t[1:4]])
        elif t[0] == 'vt': T.append([float(t[1]), float(t[2])])
        elif t[0] == 'vn': N.append([float(x) for x in t[1:4]])
        elif t[0] in ('o', 'g', 'usemtl'): cur = t[1] if len(t) > 1 else 'mat0'
        elif t[0] == 'f':
            r = []
            for tok in t[1:]:
                s = tok.split('/'); f = lambda q, n: (int(q) - 1 if int(q) > 0 else n + int(q))
                r.append((f(s[0], len(P)), f(s[1], len(T)) if len(s) > 1 and s[1] else -1, f(s[2], len(N)) if len(s) > 2 and s[2] else -1))
            for i in range(1, len(r) - 1): groups.setdefault(cur, []).append((r[0], r[i], r[i + 1]))
    if swap:   # p.ej. 'xzy' (Blender Y-up -> eje Z del arma)
        idx = {'x': 0, 'y': 1, 'z': 2}
        sg = [-1 if c.isupper() else 1 for c in swap]
        ax = [idx[c.lower()] for c in swap]
        P = [[P[i][ax[k]] * sg[k] for k in range(3)] for i in range(len(P))] if False else [[p[ax[k]] * sg[k] for k in range(3)] for p in P]
        N = [[n[ax[k]] * sg[k] for k in range(3)] for n in N]
    return P, T, N, groups

def matidx(name):
    import re
    m = re.search(r'mat(\d+)', name)
    return int(m.group(1)) if m else 0

def build_pmo(donor_pmo, P, T, N, groups, maxv=255):
    H, M, S = parse_pmo(donor_pmo)
    donor_mesh0 = donor_pmo[H['mo']:H['mo'] + 48]
    mats = donor_pmo[H['mt']:H['md']]
    _mats0 = mats
    bone = donor_pmo[H['bo']:H['mt']][:16]
    mx = max(max(abs(c) for c in p) for p in P) or 1.0
    scale = mx * 1.0001
    # trocear en strips de <=255 vertices unicos
    strips = []
    for gname, tris in groups.items():
        cur = {}; vl = []; il = []
        def flush():
            nonlocal cur, vl, il
            if il: strips.append((matidx(gname), vl, il))
            cur = {}; vl = []; il = []
        for tri in tris:
            new = [v for v in tri if v not in cur]
            if len(cur) + len(set(new)) > maxv: flush()
            for v in tri:
                if v not in cur: cur[v] = len(vl); vl.append(v)
                il.append(cur[v])
        flush()
    nm0 = len(_mats0) // 16; need = max([s[0] for s in strips] + [0]) + 1
    if nm0 >= 1 and need > nm0:   # el OBJ usa mas materiales que el donante: clonar el 0 (si no, el juego lee basura)
        mats = _mats0[:nm0 * 16] + _mats0[:16] * (need - nm0)
    ns = len(strips)
    mo = 0x40; to = al(mo + ns * 48, 16); bo = to + ns * 16; mt = bo + 16; md = al(mt + len(mats), 16)
    body = bytearray(); st_hdr = []
    for (mat, vl, il) in strips:
        dl_off = len(body)
        nprim = 1
        dl_size = 7 * 4 + nprim * 4 + 4
        vstart = al(dl_size, 16); istart = vstart + len(vl) * 16
        dl = struct.pack('<7I', 0x14000000, 0x10000000, 0x02000000 | istart, 0x01000000 | vstart, 0x12000000 | 0xb22, 0x1d000000, 0x9b000000)
        dl += struct.pack('<I', 0x04000000 | (3 << 16) | len(il)) + struct.pack('<I', 0x0b000000)
        seg = bytearray(al(istart + len(il), 16)); seg[:len(dl)] = dl
        for i, (pi, ti, ni) in enumerate(vl):
            p = P[pi]; u, v = (T[ti] if ti >= 0 else (0.5, 0.5))
            if ni >= 0: n = N[ni]
            else: n = (0, 0, 1)
            l = math.sqrt(sum(c * c for c in n)) or 1
            struct.pack_into('<B', seg, vstart + i * 16, 128)
            struct.pack_into('<2H', seg, vstart + i * 16 + 2, max(0, min(65535, int(round(u * 32768)))), max(0, min(65535, int(round((1 - v) * 32768)))))
            struct.pack_into('<3b', seg, vstart + i * 16 + 6, *[int(round(c / l * 127)) for c in n])
            struct.pack_into('<3h', seg, vstart + i * 16 + 10, *[max(-32768, min(32767, int(round(c / scale * 32767)))) for c in p])
        seg[istart:istart + len(il)] = bytes(il)
        st_hdr.append((mat, dl_off, dl_off + vstart, dl_off + istart))
        body += seg
    out = bytearray(md + len(body))
    out[0:8] = donor_pmo[0:8]
    struct.pack_into('<I', out, 8, len(out))
    struct.pack_into('<4f', out, 12, scale, scale, scale, scale)
    ma = max([s[0] for s in strips] + [0]) + 1
    struct.pack_into('<HH6I', out, 28, ns, max(ma, H['matc'], len(mats) // 16), mo, to, 0, bo, mt, md)
    for i in range(ns):
        mh = bytearray(donor_mesh0)
        struct.pack_into('<4f', mh, 0, scale, scale, scale, 0)
        struct.pack_into('<4H', mh, 40, 1, 0, 1, i)
        out[mo + i * 48: mo + i * 48 + 48] = mh
        mat, a, b, c = st_hdr[i]
        struct.pack_into('<BbhIII', out, to + i * 16, 0, 1, mat, a, b, c)
    out[bo:bo + len(bone)] = bone
    out[mt:mt + len(mats)] = mats
    out[md:] = body
    return bytes(out), strips

def cmd_export(a):
    d = open(a.pac, 'rb').read(); parts = pac_split(d)
    H, m = pmo_to_mesh(parts[0])
    open(a.out, 'w').write(mesh_to_obj(m, os.path.basename(a.pac)))
    print('OK %s: %d partes, %d vertices, %d triangulos, escala %.2f' % (a.out, len(m), sum(len(x['V']) for x in m), sum(len(x['tris']) for x in m), H['scale'][0]))

def cmd_build(a):
    donor = pac_split(open(a.donor, 'rb').read())
    P, T, N, G = read_obj(a.obj, a.scale, a.swap)
    pmo, strips = build_pmo(donor[0], P, T, N, G)
    res = pac_build([pmo] + donor[1:]); open(a.out, 'wb').write(res)
    cap = (len(open(a.donor, 'rb').read()) + 2047) // 2048 * 2048
    print('Tamano %d bytes; hueco del donante %d bytes -> %s' % (len(res), cap, 'CABE' if len(res) <= cap else 'NO CABE (menos vertices)'))
    # comprobacion: releer
    H, back = pmo_to_mesh(pac_split(open(a.out, 'rb').read())[0])
    print('OK %s: %d strips, %d vertices, %d triangulos (releido)' % (a.out, len(back), sum(len(x['V']) for x in back), sum(len(x['tris']) for x in back)))

def cmd_repack(a):  # test: reempaquetar sin tocar
    parts = pac_split(open(a.pac, 'rb').read()); open(a.out, 'wb').write(pac_build(parts)); print('OK', a.out)

if __name__ == '__main__':
    ap = argparse.ArgumentParser(); sp = ap.add_subparsers(dest='c', required=True)
    e = sp.add_parser('export'); e.add_argument('pac'); e.add_argument('out'); e.set_defaults(f=cmd_export)
    b = sp.add_parser('build'); b.add_argument('donor'); b.add_argument('obj'); b.add_argument('out'); b.add_argument('--scale', type=float, default=1.0); b.add_argument('--swap', default=None); b.set_defaults(f=cmd_build)
    r = sp.add_parser('repack'); r.add_argument('pac'); r.add_argument('out'); r.set_defaults(f=cmd_repack)
    a = ap.parse_args(); a.f(a)
