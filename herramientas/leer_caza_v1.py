#!/usr/bin/env python3
"""Uso: python3 leer_caza.py caza1.rec
Crea caza1_resumen.txt (botones, ruido, cambios tras cada boton) y caza1_cambios.txt (todos los cambios
poco ruidosos, uno por linea: cuadro, direccion, antes, despues)."""
import struct, sys, collections
src = sys.argv[1]
pre = src.rsplit('.', 1)[0]
d = open(src, 'rb').read()
assert d[:4] == b'MHRC', 'no es una grabacion'
base, largo, nmon = struct.unpack_from('<III', d, 4)
BTN = [(0x1,'SELECT'),(0x8,'START'),(0x10,'ARRIBA'),(0x20,'DERECHA'),(0x40,'ABAJO'),(0x80,'IZQUIERDA'),
       (0x100,'L'),(0x200,'R'),(0x1000,'TRIANGULO'),(0x2000,'CIRCULO'),(0x4000,'X'),(0x8000,'CUADRADO')]
def nombres(b): return '+'.join(n for m, n in BTN if b & m) or '-'
rec = [struct.unpack_from('<III', d, p) for p in range(16, len(d) - 11, 12)]
est = {}; cambios = []; pad = []; mon = 0; mem = {}; tiempo = {}
frames = 0
for w0, a, v in rec:
    r, f = w0 >> 28, w0 & 0x0FFFFFFF
    frames = max(frames, f)
    if r == 0:
        k = a; ant = mem.get(k, 0); mem[k] = v
        if f > 0: cambios.append((f, k, ant, v))
    elif r == 1:
        k = ('M', mon, a); ant = mem.get(k, 0); mem[k] = v
        cambios.append((f, 0xA0000000 + a if False else a + 0x100000000 * 0, ant, v) if False else (f, 'M+%03X' % a, ant, v))
    elif r == 2: cambios.append((f, 'TABLA+%02X' % a, mem.get(('T', a), 0), v)); mem[('T', a)] = v
    elif r == 12: mon = v
    elif r == 15: pad.append((f, v))
    elif r == 13: tiempo[f] = v
cont = collections.Counter(c[1] for c in cambios)
ruido = {k for k, n in cont.items() if n > max(60, frames // 3)}
def fa(k): return '%08X' % k if isinstance(k, int) else k
out = open(pre + '_resumen.txt', 'w')
out.write('cuadros: %d (~%d s a 30 FPS)\nregistros: %d\ndirecciones con ruido (se ocultan): %d\n\n' % (frames, frames // 30, len(rec), len(ruido)))
out.write('== BOTONES (cuadro: botones) ==\n')
prev = 0
for f, b in pad:
    out.write('%6d  %s\n' % (f, nombres(b)))
out.write('\n== CAMBIOS EN LOS 20 CUADROS TRAS CADA PULSACION NUEVA ==\n')
por_f = collections.defaultdict(list)
for c in cambios:
    if c[1] not in ruido: por_f[c[0]].append(c)
prev = 0
for f, b in pad:
    nuevo = b & ~prev; prev = b
    if not nuevo: continue
    ls = [c for g in range(f, f + 20) for c in por_f.get(g, [])]
    out.write('\n-- cuadro %d: %s (%d cambios)\n' % (f, nombres(nuevo), len(ls)))
    for c in ls[:40]:
        out.write('   +%02d  %s  %s -> %s\n' % (c[0] - f, fa(c[1]), hex(c[2]), hex(c[3])))
out.close()
o2 = open(pre + '_cambios.txt', 'w')
for c in cambios:
    if c[1] in ruido: continue
    o2.write('%d\t%s\t%08X\t%08X\n' % (c[0], fa(c[1]), c[2], c[3]))
o2.close()
print('listo:', pre + '_resumen.txt', pre + '_cambios.txt')
