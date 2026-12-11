/* Explorador de archivos dentro del juego (SELECT + ABAJO, en aldea y en caza).
   Navega ms0:/ y disc0:/ ; CIRCULO entra o exporta (copia a exportados/), CRUZ sube, TRIANGULO cambia de unidad. */
#ifndef ARCHIVOS_H
#define ARCHIVOS_H

#include "equip.h"
#define FB_MAX 160
#define FB_NOM 48
#define FB_VIS 9

static int fb_on = 0, fb_n = 0, fb_cur = 0, fb_top = 0;
static char fb_ruta[200];
static char fb_nom[FB_MAX][FB_NOM];
static unsigned char fb_dir[FB_MAX];
static unsigned int fb_tam[FB_MAX];
static const char *fb_msg = 0;
static int fb_msg_t = 0;
/* copia en curso */
static int fb_src = -1, fb_dst = -1;
static unsigned int fb_total = 0, fb_hecho = 0, fb_limite = 0;
static char fb_dnom[FB_NOM];
static unsigned char fb_buf[32768] __attribute__((aligned(64)));
static int fb_num_on = 0, fb_num = 0, fb_desc = 0;
static int fb_lst = -1;                            /* listado completo de DATA.BIN en curso (indice) */
static int fb_virt = 0, fb_vcur = 0, fb_vtop = 0, fb_pop = 0, fb_popsel = 0, fb_vfd = -1;
static unsigned char fb_tipo[MH_IDX_MAX];          /* 0 = sin mirar, si no indice en FB_TIPOS */
static const char *FB_TIPOS[11] = { "", "BIN", "PNG", "GIF", "TMH", "GIM", "MWO", "HEAD", "DBST", "WAV", "PAK" };
static const char *FB_EXT[11] = { ".bin", ".bin", ".png", ".gif", ".tmh", ".gim", ".mwo", ".head", ".dbst", ".wav", ".pac" };
static unsigned int fb_lo = 0, fb_up = 0;

static void fb_cadena(char *d, const char *s, int max)
{
    int i = 0;
    while (s[i] && i < max - 1) { d[i] = s[i]; i++; }
    d[i] = 0;
}

static void fb_anade(char *d, const char *s, int max)
{
    int i = 0;
    while (d[i]) i++;
    while (*s && i < max - 1) d[i++] = *s++;
    d[i] = 0;
}

static void fb_listar(void)
{
    int pasada;
    fb_n = fb_cur = fb_top = 0;
    for (pasada = 0; pasada < 2; pasada++) {        /* primero carpetas, luego archivos */
        int d = sceIoDopen(fb_ruta);
        SceIoDirent e;
        if (d < 0) { fb_msg = "NO SE PUEDE ABRIR"; fb_msg_t = 90; return; }
        for (;;) {
            int k = 0, esdir, r;
            char *p;
            { char *z = (char *)&e; int j; for (j = 0; j < (int)sizeof(e); j++) z[j] = 0; }
            r = sceIoDread(d, &e);
            if (r <= 0) break;
            p = e.d_name;
            if (p[0] == '.' && (p[1] == 0 || (p[1] == '.' && p[2] == 0))) continue;
            while (p[k]) k++;
            if (k >= FB_NOM) continue;
            esdir = (e.d_stat.st_mode & 0x1000) != 0;
            if (esdir != (pasada == 0)) continue;
            if (fb_n >= FB_MAX) break;
            fb_cadena(fb_nom[fb_n], p, FB_NOM);
            fb_dir[fb_n] = esdir;
            fb_tam[fb_n] = (unsigned int)e.d_stat.st_size;
            fb_n++;
        }
        sceIoDclose(d);
    }
}

static void io_volcar(void);
static void imports_volcar(void);
static void fb_abrir(void)
{
    io_volcar();
    imports_volcar();
    mods_cargar();
    if (!fb_ruta[0]) fb_cadena(fb_ruta, "ms0:/PSP/", sizeof(fb_ruta));
    fb_listar();
}

static void fb_cancelar(void)
{
    fb_desc = 0;
    if (fb_src >= 0) sceIoClose(fb_src);
    if (fb_dst >= 0) sceIoClose(fb_dst);
    fb_src = fb_dst = -1;
}

static void fb_exportar(int i, unsigned int limite)
{
    char o[260], d[120];
    unsigned int t;
    if (fb_src >= 0) return;
    o[0] = 0; fb_anade(o, fb_ruta, sizeof(o)); fb_anade(o, fb_nom[i], sizeof(o));
    sceIoMkdir(RUTA "exportados", 0777);
    d[0] = 0; fb_anade(d, RUTA "exportados/", sizeof(d)); fb_anade(d, fb_nom[i], sizeof(d));
    if (limite) fb_anade(d, ".head", sizeof(d));
    fb_limite = limite;
    fb_src = sceIoOpen(o, PSP_O_RDONLY, 0777);
    if (fb_src < 0) { fb_msg = "NO SE PUEDE LEER"; fb_msg_t = 90; return; }
    fb_dst = sceIoOpen(d, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fb_dst < 0) { sceIoClose(fb_src); fb_src = -1; fb_msg = "NO SE PUEDE ESCRIBIR"; fb_msg_t = 90; return; }
    t = fb_tam[i];
    if (limite && t > limite) t = limite;
    fb_total = t ? t : 1;
    fb_hecho = 0;
    fb_cadena(fb_dnom, fb_nom[i], FB_NOM);
}

/* copia por trozos, unos cuantos por cuadro, para no congelar el juego */
static void fb_listado_tick(void);
static void fb_extraer(int n, int dest);
static short fb_cola[64];                          /* lote: archivos pendientes de extraer a mods/ */
static int fb_cn = 0, fb_ci = 0;
static void fb_copiar_tick(void)
{
    int k;
    fb_listado_tick();
    if (fb_src < 0 && fb_lst < 0 && fb_ci < fb_cn) {
        fb_extraer(fb_cola[fb_ci++], 0);
        if (fb_ci >= fb_cn) { fb_ci = fb_cn = 0; }
    }
    if (fb_src < 0) return;
    for (k = 0; k < 8; k++) {
        unsigned int pide = sizeof(fb_buf);
        int r;
        if (fb_limite && fb_hecho >= fb_limite) r = 0;
        else {
            if (fb_limite && fb_limite - fb_hecho < pide) pide = fb_limite - fb_hecho;
            r = sceIoRead(fb_src, fb_buf, pide);
        }
        if (r <= 0) {
            fb_cancelar();
            fb_msg = "ARCHIVO GUARDADO"; fb_msg_t = 150;
            mods_scan();
            return;
        }
        if (fb_desc) {                                   /* descifra el trozo en su sitio (r multiplo de 4) */
            int q, z;
            for (q = 0; q + 4 <= r; q += 4) {
                unsigned int w, beta;
                w = MH_TAB[fb_buf[q]] | (MH_TAB[fb_buf[q + 1]] << 8) | (MH_TAB[fb_buf[q + 2]] << 16) |
                    ((unsigned int)MH_TAB[fb_buf[q + 3]] << 24);
                fb_lo = fb_lo * MH_SA % MH_MA;
                fb_up = fb_up * MH_SB % MH_MB;
                beta = fb_lo + (fb_up << 16);
                w ^= beta;
                for (z = 0; z < 4; z++) fb_buf[q + z] = (unsigned char)(w >> (8 * z));
            }
        }
        if (sceIoWrite(fb_dst, fb_buf, r) != r) { fb_cancelar(); fb_msg = "ERROR AL ESCRIBIR"; fb_msg_t = 150; return; }
        fb_hecho += r;
    }
}

/* extrae el archivo N de DATA.BIN, descifrado, a mods/NNNN.bin (igual al original: sirve de prueba y de base para editar) */
static void fb_extraer_ruta(int n, const char *d)
{
    unsigned int ini, fin;
    int k;
    if (fb_src >= 0) return;
    if (!mh_cnt) mods_cargar();
    if (n < 0 || n >= mh_cnt) { fb_msg = "NUMERO FUERA DE RANGO"; fb_msg_t = 90; return; }
    ini = (unsigned int)mh_inicio(n);
    fin = mh_idx[n];
    if (fin <= ini) { fb_msg = "ARCHIVO VACIO"; fb_msg_t = 90; return; }
    fb_src = sceIoOpen("disc0:/PSP_GAME/USRDIR/DATA.BIN", PSP_O_RDONLY, 0777);
    if (fb_src < 0) { fb_msg = "NO SE PUEDE LEER"; fb_msg_t = 90; return; }
    sceIoLseek(fb_src, (SceOff)ini * 2048, 0);
    fb_dst = sceIoOpen(d, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fb_dst < 0) { sceIoClose(fb_src); fb_src = -1; fb_msg = "NO SE PUEDE ESCRIBIR"; fb_msg_t = 90; return; }
    fb_total = fb_limite = (fin - ini) * 2048u;
    fb_hecho = 0;
    fb_desc = 1;
    fb_lo = ini & 0xFFFF; if (!fb_lo) fb_lo = MH_SA;
    fb_up = (ini >> 16) & 0xFFFF; if (!fb_up) fb_up = MH_SB;
    k = 0; while (d[k]) k++;
    { int s = k; while (s > 0 && d[s - 1] != '/') s--; fb_cadena(fb_dnom, d + s, FB_NOM); }
}

/* extrae el archivo N de DATA.BIN, descifrado, a mods/NNNN.bin o exportados/NNNN.bin */
static void fb_mirar_tipo(int n);
static void fb_extraer(int n, int dest)
{
    char d[100];
    int k;
    sceIoMkdir(RUTA "mods", 0777);
    sceIoMkdir(RUTA "exportados", 0777);
    d[0] = 0; fb_anade(d, dest ? RUTA "exportados/" : RUTA "mods/", sizeof(d));
    k = 0; while (d[k]) k++;
    d[k++] = '0' + n / 1000 % 10; d[k++] = '0' + n / 100 % 10; d[k++] = '0' + n / 10 % 10; d[k++] = '0' + n % 10;
    d[k] = 0;
    if (n >= 0 && n < mh_cnt) { if (!fb_tipo[n]) fb_mirar_tipo(n); fb_anade(d, FB_EXT[fb_tipo[n]], sizeof(d)); }
    else fb_anade(d, ".bin", sizeof(d));
    fb_extraer_ruta(n, d);
}

static void fb_sube(void)
{
    int n = 0, i;
    while (fb_ruta[n]) n++;
    if (n <= 6) return;                                  /* ms0:/ o disc0:/ ya es la raiz */
    i = n - 2;                                           /* salta la barra final */
    while (i > 0 && fb_ruta[i] != '/') i--;
    if (i < 5) return;
    fb_ruta[i + 1] = 0;
    fb_listar();
}

/* tipo de un archivo de DATA.BIN: descifra sus primeros 16 bytes */
static void fb_mirar_tipo(int n)
{
    unsigned char b[16];
    unsigned int sec = (unsigned int)mh_inicio(n), lo, up, w[4];
    int i, t = 1, fd = fb_vfd, loc = 0;
    if (fd < 0) { fd = sceIoOpen("disc0:/PSP_GAME/USRDIR/DATA.BIN", PSP_O_RDONLY, 0777); loc = 1; }
    if (fd < 0) return;
    sceIoLseek(fd, (SceOff)sec * 2048, 0);
    i = sceIoRead(fd, b, 16);
    if (loc) sceIoClose(fd);
    if (i != 16) { fb_tipo[n] = 1; return; }
    lo = sec & 0xFFFF; if (!lo) lo = MH_SA;
    up = (sec >> 16) & 0xFFFF; if (!up) up = MH_SB;
    for (i = 0; i < 4; i++) {
        lo = lo * MH_SA % MH_MA; up = up * MH_SB % MH_MB;
        w[i] = (MH_TAB[b[i*4]] | (MH_TAB[b[i*4+1]] << 8) | (MH_TAB[b[i*4+2]] << 16) | ((unsigned int)MH_TAB[b[i*4+3]] << 24)) ^ (lo + (up << 16));
    }
    if (w[0] == 0x474E5089u) t = 2;                       /* PNG */
    else if (w[0] == 0x38464947u) t = 3;                  /* GIF */
    else if (w[0] == 0x484D542Eu) t = 4;                  /* .TMH */
    else if (w[0] == 0x2E47494Du) t = 5;                  /* MIG. */
    else if (w[0] == 0x33774F4Du) t = 6;                  /* MWo3 */
    else if (w[0] == 0x64616548u) t = 7;                  /* Head */
    else if (w[0] == 0x54736264u) t = 8;                  /* dbsT */
    else if (w[0] == 0x46464952u) t = 9;                  /* RIFF */
    else {
        unsigned int cnt = w[0];
        if (cnt >= 1 && cnt <= 255 && w[1] == ((4 + 8 * cnt + 15) & ~15u)) t = 10;      /* PAK/PAC: cuenta y primer offset alineado a 16 */
    }
    fb_tipo[n] = t;
}

static void fb_virt_abrir(void)
{
    if (!mh_cnt) mods_cargar();
    if (!mh_cnt) { fb_msg = "SIN INDICE"; fb_msg_t = 90; return; }
    fb_vfd = sceIoOpen("disc0:/PSP_GAME/USRDIR/DATA.BIN", PSP_O_RDONLY, 0777);
    if (fb_vfd < 0) { fb_msg = "NO SE PUEDE LEER"; fb_msg_t = 90; return; }
    fb_virt = 1; fb_pop = 0;
}

/* listado de los 6044 archivos (numero, tipo, tamano) a exportados/lista.txt, por tandas */
static void fb_listado_tick(void)
{
    int k;
    if (fb_lst < 0 || fb_vfd < 0) return;
    if (fb_lst == 0) {
        sceIoMkdir(RUTA "exportados", 0777);
        io_f = sceIoOpen(RUTA "exportados/" "lista.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
        if (io_f < 0) { fb_lst = -1; fb_msg = "NO SE PUEDE ESCRIBIR"; fb_msg_t = 90; return; }
        io_tn = 0;
        io_s("num tipo bytes sector\n");
    }
    for (k = 0; k < 80 && fb_lst < mh_cnt; k++, fb_lst++) {
        unsigned int tam = (mh_idx[fb_lst] - (unsigned int)mh_inicio(fb_lst)) * 2048u, v;
        int d;
        if (!fb_tipo[fb_lst]) fb_mirar_tipo(fb_lst);
        for (d = 1000; d > 0; d /= 10) io_c('0' + fb_lst / d % 10);
        io_c(' '); io_s(FB_TIPOS[fb_tipo[fb_lst]]); io_c(' ');
        v = tam;
        { char t[12]; int n = 0; if (!v) t[n++] = '0'; while (v) { t[n++] = '0' + v % 10; v /= 10; } while (n) io_c(t[--n]); }
        io_c(' '); io_h((unsigned int)mh_inicio(fb_lst)); io_c('\n');
    }
    if (fb_lst >= mh_cnt) {
        if (io_tn) sceIoWrite(io_f, io_txt, io_tn);
        io_tn = 0;
        sceIoClose(io_f);
        fb_lst = -1;
        fb_msg = "LISTA EN EXPORTADOS"; fb_msg_t = 150;
    }
}

static void fb_virt_cerrar(void)
{
    if (fb_lst >= 0) { sceIoClose(io_f); fb_lst = -1; }
    if (fb_vfd >= 0) sceIoClose(fb_vfd);
    fb_vfd = -1; fb_virt = 0; fb_pop = 0;
}

static void fb_virt_entrada(unsigned int nuevo)
{
    if (fb_pop) {                                            /* menu de opciones del archivo */
        if (nuevo & PSP_CTRL_UP) { if (fb_popsel > 0) fb_popsel--; }
        if (nuevo & PSP_CTRL_DOWN) { if (fb_popsel < 4) fb_popsel++; }
        if (nuevo & PSP_CTRL_CROSS) fb_pop = 0;
        if (nuevo & PSP_CTRL_CIRCLE) {
            if (fb_popsel == 0) fb_extraer(fb_vcur, 0);
            else if (fb_popsel == 1) fb_extraer(fb_vcur, 1);
            else if (fb_popsel == 2) {                       /* lote: las tablas candidatas (BIN pequenos) */
                static const short T[20] = { 17,18,19,20,21,117,118,119,120,121,122,123,124,125,126,127,128,129,130,131 };
                int q;
                for (q = 0; q < 20; q++) fb_cola[q] = T[q];
                fb_cn = 20; fb_ci = 0;
                fb_msg = "LOTE: 20 TABLAS EN MODS"; fb_msg_t = 120;
            } else if (fb_popsel == 3) {                     /* lote: este y los 19 siguientes */
                int q;
                for (q = 0; q < 20 && fb_vcur + q < mh_cnt; q++) fb_cola[q] = (short)(fb_vcur + q);
                fb_cn = q; fb_ci = 0;
                fb_msg = "LOTE: 20 ARCHIVOS EN MODS"; fb_msg_t = 120;
            }
            fb_pop = 0;
        }
        return;
    }
    if (fb_lst >= 0) return;
    if (fb_src >= 0) { if (nuevo & PSP_CTRL_CROSS) { fb_cancelar(); fb_cn = fb_ci = 0; fb_msg = "CANCELADO"; fb_msg_t = 60; } return; }
    if (nuevo & PSP_CTRL_UP) { if (fb_vcur > 0) fb_vcur--; }
    if (nuevo & PSP_CTRL_DOWN) { if (fb_vcur + 1 < mh_cnt) fb_vcur++; }
    if (nuevo & PSP_CTRL_LEFT) { fb_vcur -= 10; if (fb_vcur < 0) fb_vcur = 0; }
    if (nuevo & PSP_CTRL_RIGHT) { fb_vcur += 10; if (fb_vcur >= mh_cnt) fb_vcur = mh_cnt - 1; }
    if (nuevo & PSP_CTRL_LTRIGGER) { fb_vcur -= 100; if (fb_vcur < 0) fb_vcur = 0; }
    if (nuevo & PSP_CTRL_RTRIGGER) { fb_vcur += 100; if (fb_vcur >= mh_cnt) fb_vcur = mh_cnt - 1; }
    if (fb_vcur < fb_vtop) fb_vtop = fb_vcur;
    if (fb_vcur >= fb_vtop + FB_VIS) fb_vtop = fb_vcur - FB_VIS + 1;
    if (nuevo & PSP_CTRL_CIRCLE) { fb_pop = 1; fb_popsel = 0; }
    if ((nuevo & PSP_CTRL_START) && fb_lst < 0) fb_lst = 0;
    if (nuevo & PSP_CTRL_CROSS) fb_virt_cerrar();
}

/* ---- ARMAS: modelos por nombre (ID + 1 = archivo de DATA.BIN); reemplazo propio: mods/NNNN.bin (sin ModLoader) ---- */
static int fb_arm = 0, fb_acat = 0, fb_acur = 0, fb_atop = 0, fb_apop = 0, fb_apsel = 0;
static int fb_orig = -1;                          /* ID del arma elegida como origen */
static const char *fb_orig_nom = "";

static void fb_hex4(char *d, unsigned int v)
{
    int i;
    for (i = 0; i < 4; i++) d[i] = "0123456789ABCDEF"[(v >> (12 - 4 * i)) & 15];
    d[4] = 0;
}

static void fb_arm_entrada(unsigned int nuevo)
{
    const EqCat *c = &EQ_CATS[fb_acat];
    if (fb_src >= 0) { if (nuevo & PSP_CTRL_CROSS) { fb_cancelar(); fb_cn = fb_ci = 0; fb_msg = "CANCELADO"; fb_msg_t = 60; } return; }
    if (!mh_cnt) mods_cargar();
    if (fb_arm == 1) {
        if (nuevo & PSP_CTRL_UP) { if (fb_acur > 0) fb_acur--; }
        if (nuevo & PSP_CTRL_DOWN) { if (fb_acur + 1 < EQ_NCATS) fb_acur++; }
        if (fb_acur < fb_atop) fb_atop = fb_acur;
        if (fb_acur >= fb_atop + FB_VIS) fb_atop = fb_acur - FB_VIS + 1;
        if (nuevo & PSP_CTRL_CIRCLE) { fb_acat = fb_acur; fb_arm = 2; fb_acur = 0; fb_atop = 0; }
        if (nuevo & PSP_CTRL_CROSS) fb_arm = 0;
        return;
    }
    if (fb_apop) {
        if (nuevo & PSP_CTRL_UP) { if (fb_apsel > 0) fb_apsel--; }
        if (nuevo & PSP_CTRL_DOWN) { if (fb_apsel < 3) fb_apsel++; }
        if (nuevo & PSP_CTRL_CROSS) fb_apop = 0;
        if (nuevo & PSP_CTRL_CIRCLE) {
            const EqItem *it = &c->v[fb_acur];
            if (fb_apsel == 0) { fb_orig = it->id; fb_orig_nom = it->nom; fb_msg = "ORIGEN ELEGIDO"; fb_msg_t = 90; }
            else if (fb_apsel == 1) {
                if (fb_orig < 0) { fb_msg = "ELIGE UN ORIGEN PRIMERO"; fb_msg_t = 90; }
                else {
                    char d[64];
                    int k, n = it->id + 1;
                    sceIoMkdir(RUTA "mods", 0777);
                    d[0] = 0; fb_anade(d, RUTA "mods/", sizeof(d));
                    k = 0; while (d[k]) k++;
                    d[k++] = '0' + n / 1000 % 10; d[k++] = '0' + n / 100 % 10; d[k++] = '0' + n / 10 % 10; d[k++] = '0' + n % 10;
                    d[k] = 0; fb_anade(d, ".bin", sizeof(d));
                    fb_extraer_ruta(fb_orig + 1, d);
                }
            } else if (fb_apsel == 2) fb_extraer(it->id + 1, 0);
            fb_apop = 0;
        }
        return;
    }
    if (nuevo & PSP_CTRL_UP) { if (fb_acur > 0) fb_acur--; }
    if (nuevo & PSP_CTRL_DOWN) { if (fb_acur + 1 < c->n) fb_acur++; }
    if (nuevo & PSP_CTRL_LEFT) { fb_acur -= 10; if (fb_acur < 0) fb_acur = 0; }
    if (nuevo & PSP_CTRL_RIGHT) { fb_acur += 10; if (fb_acur >= c->n) fb_acur = c->n - 1; }
    if (fb_acur < fb_atop) fb_atop = fb_acur;
    if (fb_acur >= fb_atop + FB_VIS) fb_atop = fb_acur - FB_VIS + 1;
    if (nuevo & PSP_CTRL_CIRCLE) { fb_apop = 1; fb_apsel = 0; }
    if (nuevo & PSP_CTRL_CROSS) { fb_arm = 1; fb_acur = fb_acat; fb_atop = 0; if (fb_acur >= FB_VIS) fb_atop = fb_acur - FB_VIS + 1; }
}

static void fb_entrada(unsigned int nuevo)
{
    if (fb_arm) { fb_arm_entrada(nuevo); return; }
    if (fb_virt) { fb_virt_entrada(nuevo); return; }
    if ((nuevo & PSP_CTRL_START) && fb_src < 0) { fb_arm = 1; fb_acur = 0; fb_atop = 0; return; }
    if (fb_num_on) {                                     /* elegir numero de archivo de DATA.BIN */
        if (!mh_cnt) mods_cargar();
        if (nuevo & PSP_CTRL_RIGHT) fb_num++;
        if (nuevo & PSP_CTRL_LEFT) fb_num--;
        if (nuevo & PSP_CTRL_UP) fb_num += 10;
        if (nuevo & PSP_CTRL_DOWN) fb_num -= 10;
        if (nuevo & PSP_CTRL_RTRIGGER) fb_num += 100;
        if (nuevo & PSP_CTRL_LTRIGGER) fb_num -= 100;
        if (fb_num < 0) fb_num = 0;
        if (mh_cnt && fb_num >= mh_cnt) fb_num = mh_cnt - 1;
        if (nuevo & PSP_CTRL_CIRCLE) fb_extraer(fb_num, 0);
        if (nuevo & PSP_CTRL_CROSS) {
            if (fb_src >= 0) { fb_cancelar(); fb_cn = fb_ci = 0; fb_msg = "CANCELADO"; fb_msg_t = 60; }
            else fb_num_on = 0;
        }
        return;
    }
    if (nuevo & PSP_CTRL_UP) { if (fb_cur > 0) fb_cur--; }
    if (nuevo & PSP_CTRL_DOWN) { if (fb_cur + 1 < fb_n) fb_cur++; }
    if (nuevo & PSP_CTRL_LTRIGGER) { fb_cur -= FB_VIS; if (fb_cur < 0) fb_cur = 0; }
    if (nuevo & PSP_CTRL_RTRIGGER) { fb_cur += FB_VIS; if (fb_cur >= fb_n) fb_cur = fb_n ? fb_n - 1 : 0; }
    if (fb_cur < fb_top) fb_top = fb_cur;
    if (fb_cur >= fb_top + FB_VIS) fb_top = fb_cur - FB_VIS + 1;
    if (nuevo & PSP_CTRL_CROSS) {
        if (fb_src >= 0) { fb_cancelar(); fb_cn = fb_ci = 0; fb_msg = "CANCELADO"; fb_msg_t = 60; }
        else fb_sube();
    }
    if (nuevo & PSP_CTRL_TRIANGLE) {
        int ms = fb_ruta[0] == 'm';
        fb_cancelar();
        fb_cadena(fb_ruta, ms ? "disc0:/PSP_GAME/" : "ms0:/PSP/", sizeof(fb_ruta));
        fb_listar();
    }
    if ((nuevo & PSP_CTRL_CIRCLE) && fb_n > 0 && fb_src < 0) {
        if (fb_dir[fb_cur]) {
            fb_anade(fb_ruta, fb_nom[fb_cur], sizeof(fb_ruta));
            fb_anade(fb_ruta, "/", sizeof(fb_ruta));
            fb_listar();
        } else if (fb_nom[fb_cur][0]=='D' && fb_nom[fb_cur][1]=='A' && fb_nom[fb_cur][2]=='T' && fb_nom[fb_cur][3]=='A' &&
                   fb_nom[fb_cur][4]=='.' && fb_nom[fb_cur][5]=='B' && fb_nom[fb_cur][6]=='I' && fb_nom[fb_cur][7]=='N' && !fb_nom[fb_cur][8]) {
            fb_virt_abrir();                       /* DATA.BIN se abre como carpeta de archivos numerados */
        } else fb_exportar(fb_cur, 0);
    }
    if ((nuevo & PSP_CTRL_SQUARE) && fb_n > 0 && fb_src < 0 && !fb_dir[fb_cur]) fb_exportar(fb_cur, 65536);   /* solo la cabecera */
}

static void fb_tam_txt(char *t, unsigned int b)
{
    int n = 0, i;
    char tmp[12];
    unsigned int v = b;
    const char *u = "B";
    if (b >= 1048576) { v = b >> 20; u = "MB"; }
    else if (b >= 1024) { v = b >> 10; u = "KB"; }
    i = 0;
    if (!v) tmp[i++] = '0';
    while (v) { tmp[i++] = '0' + v % 10; v /= 10; }
    while (i) t[n++] = tmp[--i];
    while (*u) t[n++] = *u++;
    t[n] = 0;
}

static void archivos_ui(Lienzo *l)
{
    int i;
    char vis[FB_NOM + 2], tam[16];
    rect(l, 0, 0, 480, 272, RGB(10,8,14));
    rect(l, 40, 18, 400, 236, RGB(30,20,22));
    rect(l, 42, 20, 396, 232, RGB(18,14,18));
    rect(l, 40, 18, 400, 3, RGB(255,200,70));
    centrado(l, 26, "ARCHIVOS", 2, RGB(255,200,70));
    if (fb_arm) {
        int ai;
        const EqCat *c = &EQ_CATS[fb_acat];
        par(l, 52, 30, "MODS ", mod_n, "");
        if (mod_mal) par(l, 150, 30, "NO CABEN ", mod_mal, "");
        if (fb_arm == 1) texto(l, 52, 50, "ARMAS: ELIGE EL TIPO", 1, RGB(255,170,100));
        else texto(l, 52, 50, c->nom, 1, RGB(255,170,100));
        if (fb_orig >= 0) texto(l, 230, 50, fb_orig_nom, 1, RGB(150,200,150));
        for (ai = 0; ai < FB_VIS; ai++) {
            int k = fb_atop + ai, y = 66 + ai * 15, sel = k == fb_acur, tot = fb_arm == 1 ? EQ_NCATS : c->n;
            if (k >= tot) break;
            if (sel) {
                rect(l, 50, y - 3, 380, 14, RGB(130,70,30));
                rect(l, 51, y - 2, 378, 12, RGB(66,28,20));
                rect(l, 50, y - 2, 4, 12, RGB(255,200,70));
            }
            if (fb_arm == 1) texto(l, 60, y, EQ_CATS[k].nom, 1, sel ? RGB(255,255,225) : RGB(190,180,165));
            else {
                char nm[8];
                fb_hex4(nm, c->v[k].id);
                texto(l, 60, y, nm, 1, RGB(255,215,120));
                texto(l, 110, y, c->v[k].nom, 1, sel ? RGB(255,255,225) : RGB(190,180,165));
                par(l, 380, y, "", c->v[k].id + 1, "");
            }
        }
        if (fb_apop) {
            static const char *OP[4] = { "MARCAR COMO ORIGEN", "REEMPLAZAR POR EL ORIGEN", "EXTRAER A MODS", "CANCELAR" };
            int oi;
            rect(l, 110, 90, 260, 86, RGB(255,200,70));
            rect(l, 112, 92, 256, 82, RGB(24,16,18));
            for (oi = 0; oi < 4; oi++) {
                if (oi == fb_apsel) rect(l, 116, 96 + oi * 18, 248, 14, RGB(130,70,30));
                texto(l, 124, 99 + oi * 18, OP[oi], 1, oi == fb_apsel ? RGB(255,255,225) : RGB(200,190,175));
            }
        }
        if (fb_src >= 0) {
            int w = (int)((fb_hecho >> 12) * 360 / ((fb_total >> 12) + 1));
            if (w > 360) w = 360;
            texto(l, 60, 206, fb_dnom, 1, RGB(255,255,255));
            rect(l, 60, 220, 360, 8, RGB(50,42,46));
            rect(l, 60, 220, w, 8, RGB(110,230,110));
            centrado(l, 232, "CRUZ: CANCELAR", 1, RGB(200,190,175));
        } else {
            if (fb_msg_t > 0) { centrado(l, 210, fb_msg, 1, RGB(255,255,255)); fb_msg_t--; }
            centrado(l, 228, "CIRCULO OPCIONES  CRUZ ATRAS", 1, RGB(200,190,175));
            centrado(l, 240, "COLUMNA DERECHA: NUMERO DE ARCHIVO EN DATA.BIN", 1, RGB(200,190,175));
        }
        return;
    }
    if (fb_virt) {
        int vi, nt = 0;
        texto(l, 52, 50, "DATA.BIN  (ARCHIVOS NUMERADOS, DESCIFRADOS AL EXTRAER)", 1, RGB(255,170,100));
        par(l, 52, 30, "MODS ", mod_n, "");
        if (mod_mal) par(l, 150, 30, "NO CABEN ", mod_mal, "");
        for (vi = 0; vi < FB_VIS && fb_vtop + vi < mh_cnt; vi++) {
            int k = fb_vtop + vi, y = 66 + vi * 15, sel = k == fb_vcur;
            char nm[8], tam[16];
            if (!fb_tipo[k] && nt < 3) { fb_mirar_tipo(k); nt++; }
            if (sel) {
                rect(l, 50, y - 3, 380, 14, RGB(130,70,30));
                rect(l, 51, y - 2, 378, 12, RGB(66,28,20));
                rect(l, 50, y - 2, 4, 12, RGB(255,200,70));
            }
            nm[0] = '0' + k / 1000 % 10; nm[1] = '0' + k / 100 % 10; nm[2] = '0' + k / 10 % 10; nm[3] = '0' + k % 10; nm[4] = 0;
            texto(l, 60, y, nm, 1, sel ? RGB(255,255,225) : RGB(190,180,165));
            texto(l, 120, y, FB_TIPOS[fb_tipo[k]], 1, RGB(255,215,120));
            fb_tam_txt(tam, (mh_idx[k] - (unsigned int)mh_inicio(k)) * 2048u);
            texto(l, 420 - largo(tam) * 6, y, tam, 1, RGB(150,200,150));
        }
        if (fb_pop) {
            static const char *OP[5] = { "EXTRAER A MODS (EDITABLE)", "EXTRAER A EXPORTADOS", "LOTE: 20 TABLAS (17-21,117-131)", "LOTE: ESTE + 19 SIGUIENTES", "CANCELAR" };
            int oi;
            rect(l, 90, 80, 300, 106, RGB(255,200,70));
            rect(l, 92, 82, 296, 102, RGB(24,16,18));
            for (oi = 0; oi < 5; oi++) {
                if (oi == fb_popsel) rect(l, 96, 86 + oi * 18, 288, 14, RGB(130,70,30));
                texto(l, 104, 89 + oi * 18, OP[oi], 1, oi == fb_popsel ? RGB(255,255,225) : RGB(200,190,175));
            }
        }
        if (fb_lst >= 0) {
            texto(l, 60, 206, "CREANDO LISTA...", 1, RGB(255,255,255));
            rect(l, 60, 220, 360, 8, RGB(50,42,46));
            rect(l, 60, 220, fb_lst * 360 / (mh_cnt ? mh_cnt : 1), 8, RGB(110,230,110));
        } else if (fb_src >= 0) {
            int w = (int)((fb_hecho >> 12) * 360 / ((fb_total >> 12) + 1));
            if (w > 360) w = 360;
            texto(l, 60, 206, fb_dnom, 1, RGB(255,255,255));
            rect(l, 60, 220, 360, 8, RGB(50,42,46));
            rect(l, 60, 220, w, 8, RGB(110,230,110));
            centrado(l, 232, "CRUZ: CANCELAR", 1, RGB(200,190,175));
        } else {
            if (fb_msg_t > 0) { centrado(l, 210, fb_msg, 1, RGB(255,255,255)); fb_msg_t--; }
            centrado(l, 228, "CIRCULO OPCIONES  CRUZ SALIR", 1, RGB(200,190,175));
            centrado(l, 240, "START LISTA COMPLETA  ARR ABA 1  IZQ DER 10", 1, RGB(200,190,175));
        }
        return;
    }
    par(l, 52, 30, "MODS ", mod_n, "");
        if (mod_mal) par(l, 150, 30, "NO CABEN ", mod_mal, "");
    {   /* ruta (cola si es larga, y sin guion bajo que la fuente no tiene) */
        const char *r = fb_ruta;
        int n = largo(r);
        if (n > 60) r += n - 60;
        texto(l, 52, 50, r, 1, RGB(255,170,100));
    }
    for (i = 0; i < FB_VIS && fb_top + i < fb_n; i++) {
        int k = fb_top + i, y = 66 + i * 15, j = 0;
        int sel = k == fb_cur;
        if (sel) {
            rect(l, 50, y - 3, 380, 14, RGB(130,70,30));
            rect(l, 51, y - 2, 378, 12, RGB(66,28,20));
            rect(l, 50, y - 2, 4, 12, RGB(255,200,70));
        }
        if (fb_dir[k]) vis[j++] = '>';
        {
            int q;
            for (q = 0; fb_nom[k][q] && j < FB_NOM; q++) vis[j++] = fb_nom[k][q] == '_' ? '-' : fb_nom[k][q];
        }
        vis[j] = 0;
        texto(l, 60, y, vis, 1, sel ? RGB(255,255,225) : fb_dir[k] ? RGB(255,215,120) : RGB(190,180,165));
        if (!fb_dir[k]) { fb_tam_txt(tam, fb_tam[k]); texto(l, 420 - largo(tam) * 6, y, tam, 1, RGB(150,200,150)); }
    }
    if (fb_n == 0) centrado(l, 120, "VACIO", 1, RGB(150,140,130));
    else if (fb_n > FB_VIS) {                                   /* barra de desplazamiento */
        int h = 9 * 15, bh = h * FB_VIS / fb_n, by = 63 + (h - bh) * fb_top / (fb_n - FB_VIS);
        if (bh < 6) bh = 6;
        rect(l, 432, 63, 3, h, RGB(50,42,46));
        rect(l, 432, by, 3, bh, RGB(255,200,70));
    }
    if (fb_num_on) {
        char t[24];
        rect(l, 60, 100, 360, 56, RGB(40,26,24));
        centrado(l, 106, "EXTRAER ARCHIVO DE DATA.BIN", 1, RGB(255,200,70));
        par(l, 150, 124, "NUMERO ", fb_num, "");
        if (mh_cnt && fb_num < mh_cnt) { fb_tam_txt(t, (mh_idx[fb_num] - (unsigned int)mh_inicio(fb_num)) * 2048u); texto(l, 290, 124, t, 1, RGB(150,200,150)); }
        centrado(l, 140, "IZQ DER 1  ARR ABA 10  L R 100", 1, RGB(200,190,175));
    }
    if (fb_src >= 0) {                                          /* progreso de la copia */
        int w = (int)((fb_hecho >> 12) * 360 / ((fb_total >> 12) + 1));
        if (w > 360) w = 360;
        texto(l, 60, 206, fb_dnom, 1, RGB(255,255,255));
        rect(l, 60, 220, 360, 8, RGB(50,42,46));
        rect(l, 60, 220, w, 8, RGB(110,230,110));
        centrado(l, 232, "CRUZ: CANCELAR", 1, RGB(200,190,175));
    } else {
        if (fb_msg_t > 0) { centrado(l, 210, fb_msg, 1, RGB(255,255,255)); fb_msg_t--; }
        centrado(l, 228, "CIRCULO ENTRAR O EXPORTAR  CRUZ SUBIR", 1, RGB(200,190,175));
        centrado(l, 240, "START ARMAS  ABRE DATA.BIN PARA SUS ARCHIVOS", 1, RGB(200,190,175));
    }
}

#endif
