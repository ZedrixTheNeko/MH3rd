/* Cargador de mods para DATA.BIN (sin tocar el ISO).
   El indice de DATA.BIN y cada archivo usan un cifrado de flujo (tabla de sustitucion + generador congruencial,
   claves publicas de mhtools). El plugin lee el indice, y cuando el juego lee la zona de un archivo para el que
   existe mods/NNNN.ext (NNNN = numero de archivo, contenido SIN cifrar), cifra nuestro contenido al vuelo y lo
   pone en el buffer. Nombres: NNNN.ext (numero de archivo, 4 cifras) o eXXXX.ext (ID de equipo en hex; archivo = ID+1).
   El tamano util del mod (sin ceros finales) no debe pasar la capacidad del original (sectores x 2048): si pasa, no se aplica. */
#ifndef MODS_H
#define MODS_H

#define MH_SA 0x7F8Du
#define MH_SB 0x2345u
#define MH_MA 0xFFF1u
#define MH_MB 0xFFD9u
#define MH_IDX_MAX 8192
#define MOD_MAX 48

static const unsigned char MH_TAB[256] = {
    0xCB,0x96,0x85,0xA6,0x5F,0x3E,0xAB,0x03,0x50,0xB7,0x9C,0x5C,0xB2,0x40,0xEF,0xF6,
    0xFF,0x61,0x15,0x29,0xA2,0xF1,0xEC,0x52,0x35,0x28,0xD9,0x68,0x24,0x36,0xC4,0x74,
    0x26,0xE2,0xD5,0x8C,0x47,0x4D,0x2C,0xFA,0x86,0x66,0xC1,0x4F,0x0B,0x81,0x5B,0x1B,
    0xC0,0x0A,0xFD,0x17,0xA4,0xA9,0x6D,0x63,0xAD,0xF3,0xF4,0x6E,0x8D,0x89,0x14,0xDD,
    0x59,0x87,0x4A,0x30,0xCE,0xFE,0x3F,0x7E,0x06,0x49,0xA5,0x04,0x5E,0xD0,0xDE,0xE8,
    0x0F,0xD4,0x13,0x1F,0xBA,0xB9,0x69,0x71,0x3D,0xE4,0xDC,0x58,0x90,0x34,0x3A,0x3C,
    0xCA,0x10,0x76,0xC7,0xC8,0x45,0x33,0xC3,0x92,0x1D,0x2B,0x1C,0x8F,0x6F,0x05,0x07,
    0x38,0x57,0x51,0xD6,0xDA,0x2D,0xB3,0xC6,0x2E,0x64,0x32,0x1E,0x43,0xB1,0x5D,0xE1,
    0xBB,0x8E,0x9D,0x72,0x77,0xF2,0x27,0xC9,0x7F,0x9E,0xAA,0x6A,0x2F,0x6C,0xF9,0x48,
    0xE7,0xA0,0x09,0x56,0xB8,0xBD,0x20,0x41,0xCD,0x95,0x80,0xD7,0x23,0x0C,0x42,0xE5,
    0xAE,0x8B,0x7D,0xBC,0x54,0x39,0xBF,0x65,0x01,0x88,0xE0,0x7B,0xB6,0x16,0x18,0x4B,
    0xCC,0x22,0x5A,0xB5,0xEB,0xFC,0xF8,0x9B,0x4E,0xE6,0xA8,0xBE,0x67,0x73,0x97,0x94,
    0x00,0x62,0xB4,0xD2,0x21,0x25,0x11,0x82,0xDB,0x93,0x02,0x84,0x7C,0xD3,0xB0,0xA3,
    0x91,0xA7,0xF7,0x55,0x70,0x7A,0x08,0x75,0x8A,0x53,0x79,0xFB,0x9F,0x46,0xF5,0x83,
    0xD8,0x0E,0xE9,0xED,0x12,0xD1,0xDF,0xF0,0x37,0x2A,0x44,0x19,0x9A,0x31,0xCF,0xA1,
    0xAF,0xE3,0x3B,0x1A,0x4C,0x78,0xC2,0x60,0xEE,0x98,0x6B,0x0D,0x99,0xEA,0xC5,0xAC,
};
static unsigned char MH_INV[256];
static unsigned int mh_idx[MH_IDX_MAX];
static int mh_cnt = 0;
typedef struct { int n; unsigned int size; char nom[112]; unsigned char mal, via; short at, ai; unsigned char aut; } Mod;      /* at/ai: solo con esa arma propia equipada (tipo, id); 0 = siempre */
static int mod_mal = 0;
static Mod mods[MOD_MAX];
static int mod_n = 0;
static int archivo_de(unsigned int sec);
static int es_modelo_arma(int n);
static void io_log(int op, int slot, unsigned int a, unsigned int b, unsigned int c);
static void taller_aplicar(void);
static void taller_cargar(void);

static unsigned int mh_pot(unsigned int b, unsigned int e, unsigned int m)
{
    unsigned int r = 1;
    b %= m;
    while (e) { if (e & 1) r = r * b % m; b = b * b % m; e >>= 1; }
    return r;
}

/* lee y descifra el indice: valores = sector final de cada archivo */
static void mh_init(void)
{
    int f, i, r, fin = 0;
    unsigned int lo = MH_SA, up = MH_SB;
    for (i = 0; i < 256; i++) MH_INV[MH_TAB[i]] = i;
    f = sceIoOpen("disc0:/PSP_GAME/USRDIR/DATA.BIN", PSP_O_RDONLY, 0777);
    if (f < 0) return;
    r = sceIoRead(f, mh_idx, MH_IDX_MAX * 4);
    sceIoClose(f);
    mh_cnt = 0;
    for (i = 0; i < r / 4; i++) {
        unsigned char *b = (unsigned char *)&mh_idx[i];
        unsigned int w, g;
        w = MH_TAB[b[0]] | (MH_TAB[b[1]] << 8) | (MH_TAB[b[2]] << 16) | ((unsigned int)MH_TAB[b[3]] << 24);
        lo = lo * MH_SA % MH_MA;
        up = up * MH_SB % MH_MB;
        g = w ^ (lo + (up << 16));
        if (g > 0xFF) fin = 1;
        else if (fin) break;
        mh_idx[i] = g;
        mh_cnt = i + 1;
    }
}

static int mh_inicio(int n) { return n == 0 ? 0 : (int)mh_idx[n - 1]; }

/* tamano util: sin los ceros de relleno del final; marca 'mal' si no cabe en el hueco del original */
static void mod_util(Mod *m)
{
    static unsigned char t[512];
    unsigned int cap = (mh_idx[m->n] - (unsigned int)mh_inicio(m->n)) * 2048u;
    unsigned int pos = m->size;
    int f = sceIoOpen(m->nom, PSP_O_RDONLY, 0777);
    if (f >= 0) {
        while (pos > 0) {
            unsigned int ini = pos > 512 ? pos - 512 : 0, n = pos - ini;
            int i;
            sceIoLseek(f, (SceOff)ini, 0);
            if (sceIoRead(f, t, n) != (int)n) break;
            for (i = (int)n - 1; i >= 0; i--) if (t[i]) break;
            if (i >= 0) { pos = ini + i + 1; break; }
            pos = ini;
        }
        sceIoClose(f);
        m->size = (pos + 15) & ~15u;
    }
    if (m->size > cap) m->mal = 1;
}

/* si no cabe en el hueco del original y el reemplazo de archivos esta activo, va por FILES (sin limite) */
static void mod_resolver(Mod *m)
{
    if (m->mal && fr_estado > 0 && fr_copiar(m->nom, m->n)) { m->mal = 0; m->via = 1; }
}

static void mods_scan_base(void)
{
    int d, k;
    SceIoDirent e;
    mod_n = 0; mod_mal = 0;
    if (!mh_cnt) return;
    d = sceIoDopen(RUTA "mods/");
    if (d < 0) return;
    for (;;) {
        char *p;
        int n = 0, q;
        { char *z = (char *)&e; int j; for (j = 0; j < (int)sizeof(e); j++) z[j] = 0; }
        if (sceIoDread(d, &e) <= 0) break;
        p = e.d_name;
        if (e.d_stat.st_mode & 0x1000) continue;
        mods[mod_n].at = 0; mods[mod_n].ai = 0;
        mods[mod_n].aut = 0;
        if (p[0] == 'a' && p[3] == '_' && p[7] == '.') {                             /* aTT_III.ext: modelo SIN numero de archivo: sustituye el modelo de arma que cargue el juego con esa arma equipada */
            int ok = 1, tt = 0, ii = 0;
            for (q = 1; q < 3; q++) { if (p[q] < '0' || p[q] > '9') ok = 0; tt = tt * 10 + p[q] - '0'; }
            for (q = 4; q < 7; q++) { if (p[q] < '0' || p[q] > '9') ok = 0; ii = ii * 10 + p[q] - '0'; }
            if (!ok || mod_n >= MOD_MAX) continue;
            mods[mod_n].at = (short)tt; mods[mod_n].ai = (short)ii; mods[mod_n].aut = 1;
            mods[mod_n].n = 0; mods[mod_n].size = (unsigned int)e.d_stat.st_size; mods[mod_n].mal = 0; mods[mod_n].via = 0;
            { const char *r = RUTA "mods/"; int j = 0; while (r[j]) { mods[mod_n].nom[j] = r[j]; j++; } for (k = 0; p[k] && k < 40; k++) mods[mod_n].nom[j + k] = p[k]; mods[mod_n].nom[j + k] = 0; }
            mod_n++;
            continue;
        }
        if (p[0] == 'a' && p[3] == '_' && p[7] == '_' && p[12] == '.') {            /* aTT_III_NNNN.ext: modelo del archivo NNNN solo con el arma propia (tipo TT, id III) equipada */
            int ok = 1, tt = 0, ii = 0;
            for (q = 1; q < 3; q++) { if (p[q] < '0' || p[q] > '9') ok = 0; tt = tt * 10 + p[q] - '0'; }
            for (q = 4; q < 7; q++) { if (p[q] < '0' || p[q] > '9') ok = 0; ii = ii * 10 + p[q] - '0'; }
            for (q = 8; q < 12; q++) { if (p[q] < '0' || p[q] > '9') ok = 0; n = n * 10 + p[q] - '0'; }
            if (!ok) continue;
            mods[mod_n].at = (short)tt; mods[mod_n].ai = (short)ii;
        } else if ((p[0] == 'e' || p[0] == 'E') && p[5] == '.') {
            for (q = 1; q < 5; q++) {
                char c = p[q];
                int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
                if (v < 0) break;
                n = n * 16 + v;
            }
            n++;
            if (q < 5) continue;
        } else {
            for (q = 0; q < 4; q++) { if (p[q] < '0' || p[q] > '9') break; n = n * 10 + p[q] - '0'; }
            if (q < 4) continue;
        }
        if (n >= mh_cnt || mod_n >= MOD_MAX) continue;
        for (k = 0; p[k] && k < 40; k++) ;
        if (p[k]) continue;
        mods[mod_n].n = n;
        mods[mod_n].size = (unsigned int)e.d_stat.st_size;
        mods[mod_n].mal = 0;
        {
            const char *r = RUTA "mods/";
            int j = 0;
            while (r[j]) { mods[mod_n].nom[j] = r[j]; j++; }
            for (k = 0; p[k]; k++) mods[mod_n].nom[j + k] = p[k];
            mods[mod_n].nom[j + k] = 0;
        }
        mods[mod_n].via = 0;
        mod_util(&mods[mod_n]);
        mod_resolver(&mods[mod_n]);
        if (mods[mod_n].mal) mod_mal++;
        mod_n++;
    }
    sceIoDclose(d);
}

/* modelos de armas propias que vienen en paquetes (datos/armas/<NOMBRE>/0.pac): se anotan aqui y se anaden a la lista de mods */
static Mod pk_m[16];
static int pk_n = 0;
static void mods_pk_sync(void)
{
    int i, j = 0;
    for (i = 0; i < mod_n; i++) if (!(mods[i].aut == 2)) mods[j++] = mods[i];
    mod_n = j;
    for (i = 0; i < pk_n && mod_n < MOD_MAX; i++) mods[mod_n++] = pk_m[i];
}
static void mod_pack_reg(int tipo, int id, const char *ruta, unsigned int size)
{
    int i, k;
    for (i = 0; i < pk_n; i++) if (pk_m[i].at == tipo && pk_m[i].ai == id) break;
    if (i == pk_n) { if (pk_n >= 16) return; pk_n++; }
    pk_m[i].at = (short)tipo; pk_m[i].ai = (short)id; pk_m[i].aut = 2; pk_m[i].n = 0; pk_m[i].size = size; pk_m[i].mal = 0; pk_m[i].via = 0;
    for (k = 0; ruta[k] && k < 110; k++) pk_m[i].nom[k] = ruta[k];
    pk_m[i].nom[k] = 0;
    mods_pk_sync();
}

static void mods_scan(void) { fr_limpiar(); mods_scan_base(); mods_pk_sync(); taller_aplicar(); }

static void mods_cargar(void)
{
    if (!mh_cnt) mh_init();
    taller_cargar();
    mods_scan();
}

static int mod_fl[MOD_MAX];                     /* archivo de modelo al que se ata cada arma propia (0 = aun no visto) */
static unsigned int eq_ult = 0xFFFFFFFFu;
/* tras la lectura real de DATA.BIN [pos, pos+len): cambia lo que toque por nuestro contenido cifrado */
static void mods_aplicar(unsigned int slot, unsigned int pos, unsigned char *buf, unsigned int len)
{
    int m;
    int tocado = 0;
    {
        unsigned int eq = ((unsigned int)*(volatile unsigned char *)0x09F4FCE5u << 16) | *(volatile unsigned short *)0x09F4FCE6u;
        if (eq != eq_ult) { int q; eq_ult = eq; for (q = 0; q < MOD_MAX; q++) mod_fl[q] = 0; }
    }
    for (m = 0; m < mod_n; m++) {
        int fn = mods[m].n;
        unsigned int ini, cap, L, lo, hi, j0, i, nw;
        unsigned int sec;
        unsigned int la, ua, rest;
        int f;
        unsigned char *p;
        if (mods[m].aut) {                                                    /* modelo automatico: el archivo es el que lee el juego ahora */
            if (!(*(volatile unsigned char *)0x09F4FCE5u == mods[m].at && *(volatile unsigned short *)0x09F4FCE6u == mods[m].ai)) continue;
            fn = archivo_de(pos / 2048u);
            if (fn < 1 || !es_modelo_arma(fn)) continue;
            if (mods[m].aut == 2) {                                           /* paquete: solo UN archivo de modelo (el primero tras equipar), no todas las armas */
                if (!mod_fl[m]) mod_fl[m] = fn;
                else if (mod_fl[m] != fn) continue;
            }
        }
        sec = (unsigned int)mh_inicio(fn);
        ini = sec * 2048u;
        cap = (mh_idx[fn] - sec) * 2048u;
        L = mods[m].size < cap ? mods[m].size : cap;
        if (mods[m].aut && mods[m].size > cap) continue;
        if (mods[m].mal || mods[m].via) continue;
        if (mods[m].at && !(*(volatile unsigned char *)0x09F4FCE5u == mods[m].at && *(volatile unsigned short *)0x09F4FCE6u == mods[m].ai)) continue;     /* modelo de arma propia: solo si esta equipada */
        if (pos + len <= ini || pos >= ini + L) continue;
        lo = pos > ini ? pos : ini;
        hi = pos + len < ini + L ? pos + len : ini + L;
        if ((lo - ini) & 3) continue;
        f = sceIoOpen(mods[m].nom, PSP_O_RDONLY, 0777);
        if (f < 0) continue;
        sceIoLseek(f, (SceOff)(lo - ini), 0);
        p = buf + (lo - pos);
        if (sceIoRead(f, p, hi - lo) != (int)(hi - lo)) { sceIoClose(f); continue; }
        sceIoClose(f);
        /* estado del generador para la palabra j0 de este archivo */
        la = sec & 0xFFFF; if (!la) la = MH_SA;
        ua = (sec >> 16) & 0xFFFF; if (!ua) ua = MH_SB;
        j0 = (lo - ini) / 4;
        la = la * mh_pot(MH_SA, j0, MH_MA) % MH_MA;
        ua = ua * mh_pot(MH_SB, j0, MH_MB) % MH_MB;
        nw = (hi - lo) / 4;
        rest = (hi - lo) & 3;
        for (i = 0; i < nw + (rest ? 1 : 0); i++) {
            unsigned char t[4];
            unsigned int w, beta;
            int k;
            if (i < nw) { for (k = 0; k < 4; k++) t[k] = p[i * 4 + k]; }
            else { for (k = 0; k < 4; k++) t[k] = k < (int)rest ? p[i * 4 + k] : 0; }
            la = la * MH_SA % MH_MA;
            ua = ua * MH_SB % MH_MB;
            beta = la + (ua << 16);
            w = (t[0] | (t[1] << 8) | (t[2] << 16) | ((unsigned int)t[3] << 24)) ^ beta;
            t[0] = MH_INV[w & 255]; t[1] = MH_INV[(w >> 8) & 255]; t[2] = MH_INV[(w >> 16) & 255]; t[3] = MH_INV[w >> 24];
            if (i < nw) { for (k = 0; k < 4; k++) p[i * 4 + k] = t[k]; }
            else { for (k = 0; k < (int)rest; k++) p[i * 4 + k] = t[k]; }
        }
        io_log('M', slot, fn, lo, hi - lo);
        tocado = 1;
    }
    if (tocado) sceKernelDcacheWritebackInvalidateRange(buf, len);
}

#endif
