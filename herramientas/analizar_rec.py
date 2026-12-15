#!/usr/bin/env python3
"""Lector de grabaciones .rec (grabadora v1 y v2) del plugin MHP3rd.

Uso:
  python3 analizar_rec.py resumen  caza1.rec [--indice indice.csv] [--informe informe.csv]
  python3 analizar_rec.py eventos  caza1.rec [--indice indice.csv] [--informe informe.csv]   -> caza1_eventos.jsonl + caza1_resumen.txt
  python3 analizar_rec.py dir      caza1.rec 0x09649B16            historial de una direccion (jugador, saves, monstruo: M+off)
  python3 analizar_rec.py ram      caza1.rec 0x0A0F1234 --indice indice.csv   de que archivo de DATA.BIN salio esa direccion de RAM
  python3 analizar_rec.py archivo  caza1.rec 1716 --indice indice.csv        cuando se leyo el archivo 1716 y donde cayo en RAM
  python3 analizar_rec.py valor    caza1.rec 0x64                            cambios cuyo valor nuevo es 0x64

indice.csv e informe.csv salen del Extractor (Tools > Extractor, carpeta salida/subir).
Registros (u32 x3 = reg<<28|cuadro, direccion, valor):
 0 jugador (0x09640000+0x20000)   1 monstruo fijado (offset)   2 tabla de monstruos   3 diagnostico del hook
 4 camara/zona                    5 partida guardada (0x09FAC000+0x8000: dinero, bolsa, cofre, mision)
 6 lectura de archivo: dir=posicion en el archivo, valor=direccion de RAM donde se escribio
 7 lectura (continuacion): dir=bytes pedidos, valor=bytes leidos | ranura<<24 | 0x80000000 si era asincrona
 8 nombre de archivo en trozos de 4 letras: dir=ranura<<8|trozo      9 abrir/cerrar: dir=ranura|dat<<8|abre<<9, valor=fd
 10 marcas: dir 6=marca automatica (codigo<<24|dato), 1=version del formato, 2=gremio, 3=marca manual (L+R+START), 5=en caza (0/1)
 12 puntero del monstruo fijado   13 reloj del sistema (cada 30 cuadros)   14 analogico (Lx<<8|Ly)   15 botones
Nota: las lecturas de archivo se vuelcan en el cuadro siguiente a su ejecucion (como mucho 1 cuadro de retraso)."""
import sys, struct, json, collections, csv, os, bisect

BTN = [(0x1, 'SELECT'), (0x8, 'START'), (0x10, 'ARRIBA'), (0x20, 'DERECHA'), (0x40, 'ABAJO'), (0x80, 'IZQUIERDA'),
       (0x100, 'L'), (0x200, 'R'), (0x1000, 'TRIANGULO'), (0x2000, 'CIRCULO'), (0x4000, 'X'), (0x8000, 'CUADRADO')]
# direcciones conocidas (ver PENDIENTES.md)
CONOCIDAS = {
    0x09649B16: 'JUG_VIDA', 0x09649B56: 'JUG_VIDA_ROJA', 0x09649B58: 'JUG_VIDA_MAX', 0x09649900: 'JUG_DIR_A', 0x09649908: 'JUG_DIR_B',
    0x0964AD18: 'JUG_MEDIDOR_DEMONIO', 0x0964AD10: 'JUG_EVENTOS_DAGAS', 0x09649DF0: 'JUG_AGUANTE', 0x0964A49A: 'JUG_AGUANTE_MAX',
    0x09FAC8D4: 'DINERO', 0x09FAF7FE: 'BOLSA', 0x09FB2B18: 'MISION_A', 0x09FB2CD4: 'MISION_B', 0x09FB2CDB: 'MISION_C',
    0x09FB2CF0: 'MISION_D', 0x09FB2BFC: 'MISION_E', 0x09F4E3A0: 'CAMARA_YAW',
}
MON = {0x62: 'tipo', 0x246: 'vida', 0x288: 'vida_max', 0xD0: 'tamano', 0xBC8: 'furia', 0x23C: 'veneno', 0x24E: 'sueno', 0x25A: 'paralisis'}
TIPOS_REG = {0: 'jug', 1: 'mon', 2: 'tabla', 3: 'hook', 4: 'cam', 5: 'save', 6: 'io_pos', 7: 'io_res', 8: 'io_nom', 9: 'io_abre',
             10: 'marca', 12: 'mon_ptr', 13: 'reloj', 14: 'analog', 15: 'pad'}


def botones(b):
    return '+'.join(n for m, n in BTN if b & m) or '-'


def cargar(ruta):
    d = open(ruta, 'rb').read()
    if d[:4] != b'MHRC':
        sys.exit('no es una grabacion MHRC')
    base, largo, nmon = struct.unpack_from('<III', d, 4)
    n = (len(d) - 16) // 12
    rec = [struct.unpack_from('<III', d, 16 + 12 * i) for i in range(n)]
    return base, largo, nmon, rec


class Indice:
    """indice.csv (num,sector_ini,sector_fin,...) e informe.csv (tipo) del extractor"""
    def __init__(self, ind=None, inf=None):
        self.ini, self.num, self.tipo = [], [], {}
        if ind and os.path.exists(ind):
            for r in csv.DictReader(open(ind)):
                a, z = int(r['sector_ini']), int(r['sector_fin'])
                if z > a:
                    self.ini.append(a * 2048); self.num.append((int(r['num']), z * 2048))
        if inf and os.path.exists(inf):
            for r in csv.DictReader(open(inf)):
                self.tipo[int(r['num'])] = r['tipo']
        self.ok = bool(self.ini)

    def archivo(self, pos):
        if not self.ok:
            return None
        i = bisect.bisect_right(self.ini, pos) - 1
        if i < 0:
            return None
        n, fin = self.num[i]
        if pos >= fin:
            return None
        return n, pos - self.ini[i], self.tipo.get(n, '?')


def analizar(ruta, ind):
    base, largo, nmon, rec = cargar(ruta)
    ev = []                       # eventos de alto nivel
    mem = {}
    slots = {}                    # ranura -> {'nombre','dat'}
    nombres = collections.defaultdict(dict)
    pend = {}                     # lectura pendiente: (pos, buf)
    mon = 0
    ultimo_ana = None
    reads = []
    for w0, a, v in rec:
        r, f = w0 >> 28, w0 & 0x0FFFFFFF
        if r == 15:
            ev.append({'f': f, 't': 'pad', 'btn': botones(v), 'raw': v})
        elif r == 14:
            lx, ly = (v >> 8) & 255, v & 255
            ev.append({'f': f, 't': 'analog', 'x': lx, 'y': ly})
        elif r == 8:                                  # el nombre llega DESPUES del registro de apertura
            sl = a >> 8
            if sl in slots:
                slots[sl]['bytes'] = slots[sl].get('bytes', b'') + struct.pack('<I', v)
                nom = slots[sl]['bytes'].split(b'\0')[0].decode('latin1')
                slots[sl]['nombre'] = nom
                if slots[sl].get('ev') is not None:
                    slots[sl]['ev']['archivo'] = nom
        elif r == 9:
            sl = a & 255
            if (a >> 9) & 1:
                e = {'f': f, 't': 'abre', 'ranura': sl, 'fd': v, 'archivo': ''}
                slots[sl] = {'nombre': '', 'dat': (a >> 8) & 1, 'bytes': b'', 'ev': e}
                ev.append(e)
            else:
                ev.append({'f': f, 't': 'cierra', 'ranura': sl, 'archivo': slots.get(sl, {}).get('nombre', '?')})
        elif r == 6:
            pend = (a, v)
        elif r == 7:
            sl = (v >> 24) & 15
            ret = v & 0xFFFFFF
            pos, buf = pend if pend else (0, 0)
            s = slots.get(sl, {'nombre': '?', 'dat': 0})
            e = {'f': f, 't': 'lee', 'ranura': sl, 'archivo': s['nombre'], 'pos': pos, 'ram': buf, 'pedido': a, 'leido': ret,
                 'async': bool(v >> 31)}
            if s['dat'] or s['nombre'].upper().endswith('DATA.BIN'):
                x = ind.archivo(pos)
                if x:
                    e['databin'] = {'num': x[0], 'desplazamiento': x[1], 'tipo': x[2]}
            ev.append(e); reads.append(e)
        elif r == 10:
            if a == 6:
                NA = {1: 'golpe', 2: 'golpe_fuerte', 3: 'me_golpean', 4: 'monstruo_enfurece', 5: 'monstruo_agotado', 6: 'monstruo_muerto',
                      7: 'desenvaina', 8: 'envaina', 9: 'gauge_sube', 10: 'gauge_a_cero', 11: 'select_boton', 12: 'cambio_arma'}
                ev.append({'f': f, 't': 'marca', 'tipo': 'auto:' + NA.get(v >> 24, str(v >> 24)), 'valor': v & 0xFFFFFF})
            else:
                ev.append({'f': f, 't': 'marca', 'tipo': {1: 'version', 2: 'gremio', 3: 'manual', 5: 'en_caza'}.get(a, a), 'valor': v})
        elif r in (0, 5, 4, 2):
            ant = mem.get((r, a), 0)
            mem[(r, a)] = v
            if f > 0 and ant != v:
                ev.append({'f': f, 't': 'mem', 'reg': TIPOS_REG[r], 'dir': '0x%08X' % a, 'antes': ant, 'despues': v,
                           'nombre': CONOCIDAS.get(a, '')})
        elif r == 1:
            ant = mem.get((1, mon, a), 0)
            mem[(1, mon, a)] = v
            if f > 0 and ant != v:
                ev.append({'f': f, 't': 'mem', 'reg': 'mon', 'dir': 'M+%03X' % a, 'antes': ant, 'despues': v, 'nombre': MON.get(a, '')})
        elif r == 12:
            mon = v
            ev.append({'f': f, 't': 'monstruo', 'ptr': '0x%08X' % v})
        elif r == 13:
            ev.append({'f': f, 't': 'reloj', 'us': v})
        elif r == 3:
            ev.append({'f': f, 't': 'hook', 'campo': a // 4, 'valor': v})
    return base, rec, ev, reads


def ruido(ev):
    c = collections.Counter(e['dir'] for e in ev if e['t'] == 'mem')
    cuadros = max((e['f'] for e in ev), default=1)
    return {k for k, n in c.items() if n > max(60, cuadros // 3)}


def cmd_eventos(args, ind):
    base, rec, ev, reads = analizar(args.rec, ind)
    pre = args.rec.rsplit('.', 1)[0]
    ru = ruido(ev)
    with open(pre + '_eventos.jsonl', 'w') as o:
        for e in ev:
            if e['t'] == 'mem' and e['dir'] in ru:
                continue
            o.write(json.dumps(e, ensure_ascii=False) + '\n')
    resumen(args, ind, ev, reads, ru, pre + '_resumen.txt')
    print('listo:', pre + '_eventos.jsonl', pre + '_resumen.txt', '(direcciones con ruido ocultas: %d)' % len(ru))


def resumen(args, ind, ev, reads, ru, salida=None):
    cuadros = max((e['f'] for e in ev), default=0)
    out = open(salida, 'w') if salida else sys.stdout
    P = lambda *a: print(*a, file=out)
    P('cuadros: %d (~%d s a 30 FPS) | eventos: %d' % (cuadros, cuadros // 30, len(ev)))
    P('por tipo:', dict(collections.Counter(e['t'] for e in ev)))
    P('\n== MARCAS ==')
    for e in ev:
        if e['t'] == 'marca':
            P('%6d  %s = %s' % (e['f'], e['tipo'], e['valor']))
    P('\n== BOTONES ==')
    for e in ev:
        if e['t'] == 'pad':
            P('%6d  %s' % (e['f'], e['btn']))
    P('\n== ARCHIVOS ABIERTOS ==')
    for e in ev:
        if e['t'] in ('abre', 'cierra'):
            P('%6d  %s ranura %s %s' % (e['f'], e['t'], e['ranura'], e['archivo']))
    P('\n== LECTURAS DE DATA.BIN (cuadro, archivo, tipo, desplazamiento, RAM, bytes) ==')
    vistos = collections.Counter()
    for e in reads:
        d = e.get('databin')
        if d:
            vistos[d['num']] += e['leido']
            P('%6d  #%-5d %-5s +0x%06X  ram 0x%08X  %d B' % (e['f'], d['num'], d['tipo'], d['desplazamiento'], e['ram'], e['leido']))
    if not ind.ok:
        P('(sin indice.csv: no se puede decir de que archivo es cada lectura; usa --indice)')
    P('\n== ARCHIVOS MAS LEIDOS ==')
    for n, b in vistos.most_common(25):
        P('#%d  %d bytes  %s' % (n, b, ind.tipo.get(n, '?')))
    P('\n== CAMBIOS TRAS CADA PULSACION NUEVA (20 cuadros) ==')
    por_f = collections.defaultdict(list)
    for e in ev:
        if e['t'] == 'mem' and e['dir'] not in ru:
            por_f[e['f']].append(e)
    prev = 0
    for e in ev:
        if e['t'] != 'pad':
            continue
        nuevo = e['raw'] & ~prev; prev = e['raw']
        if not nuevo:
            continue
        ls = [c for g in range(e['f'], e['f'] + 20) for c in por_f.get(g, [])]
        P('\n-- %d: %s (%d cambios)' % (e['f'], botones(nuevo), len(ls)))
        for c in ls[:40]:
            P('   +%02d %s %s %s -> %s' % (c['f'] - e['f'], c['dir'], c['nombre'], hex(c['antes']), hex(c['despues'])))
    if salida:
        out.close()


def cmd_resumen(args, ind):
    base, rec, ev, reads = analizar(args.rec, ind)
    resumen(args, ind, ev, reads, ruido(ev))


def num(s):
    return int(s, 0)


def cmd_dir(args, ind):
    base, rec, ev, reads = analizar(args.rec, ind)
    obj = args.arg.upper()
    if not obj.startswith('M+'):
        obj = '0X%08X' % num(args.arg)
    for e in ev:
        if e['t'] == 'mem' and e['dir'].upper() == obj:
            print('%6d  %s  %s -> %s  %s' % (e['f'], e['dir'], hex(e['antes']), hex(e['despues']), e['nombre']))


def cmd_valor(args, ind):
    base, rec, ev, reads = analizar(args.rec, ind)
    v = num(args.arg)
    for e in ev:
        if e['t'] == 'mem' and e['despues'] == v:
            print('%6d  %s  %s -> %s  %s' % (e['f'], e['dir'], hex(e['antes']), hex(e['despues']), e['nombre']))


def cmd_ram(args, ind):
    base, rec, ev, reads = analizar(args.rec, ind)
    a = num(args.arg)
    for e in reads:
        if e['ram'] <= a < e['ram'] + max(e['leido'], 1):
            d = e.get('databin')
            print('cuadro %d: %s%s  +0x%X dentro de la lectura (RAM 0x%08X, %d B)' % (
                e['f'], e['archivo'], (' -> archivo #%d (%s) desplazamiento 0x%X' % (d['num'], d['tipo'], d['desplazamiento'] + a - e['ram'])) if d else '',
                a - e['ram'], e['ram'], e['leido']))


def cmd_archivo(args, ind):
    base, rec, ev, reads = analizar(args.rec, ind)
    n = int(args.arg)
    for e in reads:
        d = e.get('databin')
        if d and d['num'] == n:
            print('cuadro %d: +0x%X  %d B  -> RAM 0x%08X..0x%08X' % (e['f'], d['desplazamiento'], e['leido'], e['ram'], e['ram'] + e['leido']))


if __name__ == '__main__':
    import argparse
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('cmd', choices=['resumen', 'eventos', 'dir', 'ram', 'archivo', 'valor'])
    p.add_argument('rec')
    p.add_argument('arg', nargs='?')
    p.add_argument('--indice', default='indice.csv')
    p.add_argument('--informe', default='informe.csv')
    a = p.parse_args()
    ind = Indice(a.indice, a.informe)
    {'resumen': cmd_resumen, 'eventos': cmd_eventos, 'dir': cmd_dir, 'ram': cmd_ram, 'archivo': cmd_archivo, 'valor': cmd_valor}[a.cmd](a, ind)
