#!/usr/bin/env python3
"""Lector de volcados del VOLCADOR DE RAM (grabaciones/vNNN.mhd).
Uso:
  volcados.py info  v001.mhd v002.mhd ...            resumen de cada archivo
  volcados.py diff  A B  v001.mhd v002.mhd v003.mhd  cambios entre el volcado A y el B (indices desde 1 en la lista)
  volcados.py busca N valor v001.mhd v002.mhd ...    busca un valor de 32/16/8 bits en el volcado N: busca 2 1234 ...
Los archivos deben darse en orden y empezar por uno completo (el primero de la sesion).
Las direcciones se imprimen en hexadecimal (base 0x08800000)."""
import struct, sys

PAG = 4096

def carga(rutas):
    estados, pags, base = [], None, 0x08800000
    for r in rutas:
        d = open(r, 'rb').read()
        if d[:4] != b'MHRD':
            sys.exit(f'{r}: no es un volcado MHRD')
        base, n, completo, _t = struct.unpack_from('<4I', d, 4)
        if completo or pags is None:
            pags = [None] * n
        pags = list(pags)
        o = 20
        for i in range(n):
            t = d[o]; o += 1
            if t == 0: pags[i] = b'\0' * PAG
            elif t == 1: pags[i] = d[o:o + PAG]; o += PAG
            # t == 2: sin cambios
        estados.append(pags)
    return estados, base

def info(rutas):
    for r in rutas:
        d = open(r, 'rb').read()
        base, n, completo, t = struct.unpack_from('<4I', d, 4)
        o, ch, ce, ig = 20, 0, 0, 0
        for _ in range(n):
            tt = d[o]; o += 1
            if tt == 1: ch += 1; o += PAG
            elif tt == 0: ce += 1
            else: ig += 1
        print(f'{r}: {"COMPLETO" if completo else "delta"}  paginas con datos {ch}  ceros {ce}  sin cambios {ig}  tiempo {t}')

def diff(a, b, rutas):
    est, base = carga(rutas)
    A, B = est[a - 1], est[b - 1]
    tot = 0
    for i in range(len(A)):
        if A[i] == B[i] or A[i] is None or B[i] is None: continue
        for w in range(0, PAG, 4):
            x = A[i][w:w + 4]; y = B[i][w:w + 4]
            if x != y:
                tot += 1
                print(f'{base + i * PAG + w:08X}  {struct.unpack("<I", x)[0]:10d} -> {struct.unpack("<I", y)[0]:10d}   ({struct.unpack("<I", x)[0]:08X} -> {struct.unpack("<I", y)[0]:08X})')
    print(f'# {tot} palabras distintas', file=sys.stderr)

def busca(n, valor, rutas):
    est, base = carga(rutas)
    for tam, fmt in ((4, '<I'), (2, '<H'), (1, '<B')):
        if valor >= 1 << (8 * tam): continue
        pat = struct.pack(fmt, valor)
        print(f'## {tam * 8} bits')
        for i, p in enumerate(est[n - 1]):
            if p is None: continue
            j = p.find(pat)
            while j >= 0:
                if j % tam == 0: print(f'{base + i * PAG + j:08X}')
                j = p.find(pat, j + 1)

if __name__ == '__main__':
    a = sys.argv[1:]
    if not a: sys.exit(__doc__)
    if a[0] == 'info': info(a[1:])
    elif a[0] == 'diff': diff(int(a[1]), int(a[2]), a[3:])
    elif a[0] == 'busca': busca(int(a[1]), int(a[2]), a[3:])
    else: sys.exit(__doc__)
