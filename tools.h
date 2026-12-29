/* TOOLS: menu de herramientas del plugin (SELECT + IZQUIERDA).
   Cada herramienta vive en su carpeta: ms0:/PSP/PLUGINS/mhp3hud/Tools/<id>/  con un tool.ini:
       nombre=TEXTO        (lo que se ve en el menu)
       desc=TEXTO          (una linea)
       tipo=lista          (extrae los archivos de DATA.BIN indicados en archivos=)
       archivos=17,18,100-120
   Integradas: "extractor" (descifra todo DATA.BIN + informe ultradetallado) y "grabadora" (grabadora v2).
   Salida del extractor: Tools/extractor/salida/subir/  (informes, listos para subir a GitHub)
                         Tools/extractor/salida/archivos/<TIPO>/NNNN.ext  (archivos descifrados, NO subir: son de Capcom). */
#ifndef TOOLS_H
#define TOOLS_H

#define HR_DIR RUTA "Tools/"
#define HR_MAXT 12
#define HR_NT 14

typedef struct { char id[24]; char nom[28]; char desc[60]; unsigned char tipo; char lista[100]; } Herr;
static Herr hr_h[HR_MAXT];
static int hr_nh = 0;

/* ---- moneda propia: GZ (se gana al cazar; tienda fuera de la mision) ---- */
static int gz = 0, gz_cur = 0;
static void gz_comprar(int n);
static int obj_nombre(int id, char *out, int n);
static void go_comprar(void);
static int go_precio(int id);
static int sv_cur = 0, go_vend = 0;                 /* modo VENDER de la tienda Gz */
static int go_vende(int id, char *nm);
static int go_vslots(int *out);
static void go_vender(int todo);
static int go_vid(int k);
static int go_vn(int k);
static int go_on = 0, go_id = 8, go_q = 1;       /* catalogo de TODOS los objetos (TRIANGULO en la tienda) */
static int gz_precio(int n) { const Articulo *a = &ARTICULOS[n]; return a->precio * a->lote / 20 + 1; }
static void gz_cargar(void)
{
    char b[16]; int f = sceIoOpen(RUTA "datos/gz.txt", PSP_O_RDONLY, 0777), r, i; gz = 0;
    if (f < 0) return;
    r = sceIoRead(f, b, 15); sceIoClose(f);
    for (i = 0; i < r && b[i] >= '0' && b[i] <= '9' && gz < 100000000; i++) gz = gz * 10 + (b[i] - '0');
}
static void gz_guardar(void)
{
    char b[16]; int f, n = 0, v = gz, i;
    char t[12];
    sceIoMkdir(RUTA "datos", 0777);
    f = sceIoOpen(RUTA "datos/gz.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f < 0) return;
    if (v <= 0) t[n++] = '0';
    while (v > 0) { t[n++] = (char)('0' + v % 10); v /= 10; }
    for (i = 0; i < n; i++) b[i] = t[n - 1 - i];
    sceIoWrite(f, b, (unsigned int)n); sceIoClose(f);
}
/* ---- DIFICULTAD (1 facil .. 5 infernal): vida y dano del monstruo, y Gz ganados ---- */
static int dif = 2, dif_c[5];
static const int DIF_HP[5] = { 80, 100, 150, 200, 300 }, DIF_DANO[5] = { 70, 100, 140, 190, 260 }, DIF_GZ[5] = { 50, 100, 150, 250, 400 };
static const char *const DIF_NOM[5] = { "FACIL", "NORMAL", "DIFICIL", "EXTREMO", "INFERNAL" };
static int dif_num(char *b, int n, int v)
{
    char t[12]; int k = 0, i;
    if (v <= 0) t[k++] = '0';
    while (v > 0 && k < 11) { t[k++] = (char)('0' + v % 10); v /= 10; }
    for (i = 0; i < k; i++) b[n++] = t[k - 1 - i];
    return n;
}
static void dif_guardar(void)
{
    char b[80]; int f, i, n;
    sceIoMkdir(RUTA "datos", 0777);
    f = sceIoOpen(RUTA "datos/dificultad.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f < 0) return;
    n = dif_num(b, 0, dif);
    for (i = 0; i < 5; i++) { b[n++] = ' '; n = dif_num(b, n, dif_c[i]); }
    b[n++] = '\n';
    sceIoWrite(f, b, (unsigned int)n); sceIoClose(f);
}
static void dif_cargar(void)
{
    char b[80]; int f, r, i = 0, k, v;
    f = sceIoOpen(RUTA "datos/dificultad.txt", PSP_O_RDONLY, 0777);
    if (f < 0) return;
    r = sceIoRead(f, b, 79); sceIoClose(f);
    if (r <= 0) return;
    b[r] = 0;
    for (k = 0; k < 6; k++) {
        while (b[i] && (b[i] < '0' || b[i] > '9')) i++;
        if (!b[i]) break;
        for (v = 0; b[i] >= '0' && b[i] <= '9'; i++) if (v < 1000000) v = v * 10 + (b[i] - '0');
        if (k == 0) dif = v < 1 ? 1 : v > 5 ? 5 : v; else dif_c[k - 1] = v;
    }
}
static void gz_suma(int n) { gz += n; if (gz > 99999999) gz = 99999999; gz_guardar(); }
static int hr_on = 0, hr_cur = 0, hr_vista = 0, hr_op = 0, hr_msg_t = 0;
static int hr_desde_menu = 0;                      /* la herramienta se abrio desde el menu: CRUZ vuelve a el */
static const char *hr_msg = "";
static unsigned int hr_marca = 0;                 /* la grabadora v2 la vacia: marca manual (L+R+START o menu) */

static const char *HR_T[HR_NT] = { "", "BIN", "PNG", "GIF", "TMH", "GIM", "MWO", "HEAD", "DBST", "WAV", "PAC", "TXT", "CERO16", "PMF" };
static const char *HR_E[HR_NT] = { ".bin", ".bin", ".png", ".gif", ".tmh", ".gim", ".mwo", ".head", ".dbst", ".wav", ".pac", ".txt", ".bin", ".pmf" };

/* ---------- estado del trabajo ---------- */
typedef struct {
    unsigned int modo, sig;                         /* 1 informe, 2 extraer ; siguiente archivo */
    unsigned int cnt[HR_NT], byt[HR_NT];
    unsigned int vacios, tot, rec;
    unsigned int topn[10], tops[10];
} TlSt;
static TlSt hr_st;
static int hr_job = 0;                              /* 0 parado, 1 informe, 2 extraer todo, 3 lista */
static int hr_fd = -1, hr_out = -1, hr_csv = -1, hr_pcsv = -1;
static int hr_n = -1, hr_fase = 0;
static unsigned int hr_pos, hr_len, hr_lo, hr_up, hr_crc, hr_ceros, hr_util, hr_ini;
static unsigned int hr_hist[256];
static unsigned char hr_cab[16];
static int hr_tipo = 0, hr_dmk = 0, hr_plano = 0;
static unsigned char hr_raw[16];
static unsigned int hr_crct[256];
static char hr_base[120];
static int hr_rg[16][2], hr_nr = 0, hr_ri = 0, hr_rn = -1;
static char hr_b[512];
static int hr_bn = 0;
static unsigned int hr_vis = 0;                     /* progreso en mil: archivos hechos en esta pasada */

static void hr_bs(const char *s) { while (*s && hr_bn < (int)sizeof(hr_b) - 1) hr_b[hr_bn++] = *s++; }
static void hr_bd(unsigned int v)
{
    char t[12]; int n = 0;
    if (!v) t[n++] = '0';
    while (v) { t[n++] = '0' + v % 10; v /= 10; }
    while (n && hr_bn < (int)sizeof(hr_b) - 1) hr_b[hr_bn++] = t[--n];
}
static void hr_bh(unsigned int v, int dig)
{
    int i;
    for (i = (dig - 1) * 4; i >= 0; i -= 4) if (hr_bn < (int)sizeof(hr_b) - 1) hr_b[hr_bn++] = "0123456789abcdef"[(v >> i) & 15];
}
static void hr_bflush(int fd) { if (fd >= 0 && hr_bn) sceIoWrite(fd, hr_b, hr_bn); hr_bn = 0; }

static void hr_crc_init(void)
{
    unsigned int i, j, c;
    for (i = 0; i < 256; i++) { c = i; for (j = 0; j < 8; j++) c = (c & 1) ? (c >> 1) ^ 0xEDB88320u : c >> 1; hr_crct[i] = c; }
}

static int hr_existe(const char *p)
{
    int f = sceIoOpen(p, PSP_O_RDONLY, 0777);
    if (f < 0) return 0;
    sceIoClose(f);
    return 1;
}

static int hr_slen(const char *s) { int n = 0; while (s[n]) n++; return n; }

#include "volcador.h"

/* ---------- armas propias desde archivos (datos/armas/*.txt) y exportador de tablas para el HTML ---------- */
static int fa_parsea(const char *b, int *n, char *nom, int nl)   /* "tipo ranura atq rar pre filo def et ev st sv ran afi+100 esp|NOMBRE" */
{
    int c = 0, i = 0, k;
    for (k = 0; k < 14; k++) n[k] = 0;
    for (;;) {
        while (b[i] == ' ') i++;
        if (b[i] < '0' || b[i] > '9') break;
        if (c < 14) { for (; b[i] >= '0' && b[i] <= '9'; i++) if (n[c] < 100000000) n[c] = n[c] * 10 + (b[i] - '0'); c++; }
        else { while (b[i] >= '0' && b[i] <= '9') i++; }
    }
    nom[0] = 0;
    if (b[i] == '|') {
        k = 0; i++;
        while (b[i] && b[i] != '\n' && b[i] != '\r' && k < nl - 1) {
            unsigned char ch = (unsigned char)b[i++];
            if (ch >= 'a' && ch <= 'z') ch -= 32;
            if (ch >= 32 && ch < 127) nom[k++] = (char)ch;
        }
        nom[k] = 0;
    }
    return c;
}
static void fa_exporta(void)                    /* tablas originales de las armas para el HTML */
{
    int f, t, id, j, mxf = 0;
    FilaArma d;
    unsigned char buf[28];
    sceIoMkdir(RUTA "datos", 0777);
    f = sceIoOpen(RUTA "datos/armas_base.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f < 0) return;
    hr_bn = 0; hr_bs("# MH3 FORJA tipo id atq rar pre filo def et ev st sv ran afi+100 esp | nombre\n"); hr_bflush(f);
    for (t = 0; t < FA_NT; t++) {
        if (fa_mx[t][2] > mxf) mxf = fa_mx[t][2];
        for (id = 1; id < FA_NF[t]; id++) {
            unsigned int a = FA_BASE[t] - 4u + (unsigned int)id * 28u;
            const char *nm;
            for (j = 0; j < fa_n; j++) if (fa_e[j].tipo == FA_TIPO[t] && fa_e[j].id == id && !fa_reub) {   /* fila editada sin copia: usar su original */
                int q; for (q = 0; q < 28; q++) buf[q] = fa_e[j].orig[q];
                a = (unsigned int)buf;
            }
            fa_lee_dir = a; fa_lee(FA_TIPO[t], id, &d); fa_lee_dir = 0;
            hr_bn = 0;
            hr_bd((unsigned int)d.tipo); hr_bs(" "); hr_bd((unsigned int)d.id); hr_bs(" "); hr_bd((unsigned int)d.atq); hr_bs(" "); hr_bd((unsigned int)d.rar); hr_bs(" ");
            hr_bd((unsigned int)d.pre); hr_bs(" "); hr_bd((unsigned int)d.filo); hr_bs(" "); hr_bd((unsigned int)d.def); hr_bs(" "); hr_bd((unsigned int)d.et); hr_bs(" ");
            hr_bd((unsigned int)d.ev); hr_bs(" "); hr_bd((unsigned int)d.st); hr_bs(" "); hr_bd((unsigned int)d.sv); hr_bs(" "); hr_bd((unsigned int)d.ran); hr_bs(" ");
            hr_bd((unsigned int)(d.afi + 100)); hr_bs(" "); hr_bd((unsigned int)d.esp);
            nm = fa_nombre(FA_TIPO[t], id);
            if (nm) { hr_bs(" | "); hr_bs(nm); }
            hr_bs("\n"); hr_bflush(f);
        }
    }
    for (id = 0; id <= mxf; id++) {                                 /* tabla de filo */
        unsigned int a = FA_FILO + (unsigned int)id * 12u;
        hr_bn = 0; hr_bs("F "); hr_bd((unsigned int)id);
        for (j = 0; j < 6; j++) { hr_bs(" "); hr_bd(*(volatile unsigned short *)(a + (unsigned int)j * 2u)); }
        hr_bs("\n"); hr_bflush(f);
    }
    sceIoClose(f);
}
/* ---------- FRAGUA ELEMENTAL: runas (datos/runas.txt) y elemento forjado por arma propia (datos/fragua.txt) ---------- */
#define FG_MAX 120
static int fg_rn[6], fg_el = 1, fg_ok = 0, fg_n = 0;
static short fg_t[FG_MAX], fg_i[FG_MAX], fg_et[FG_MAX], fg_ev[FG_MAX];
static void fg_guardar(void)
{
    int f, i;
    sceIoMkdir(RUTA "datos", 0777);
    f = sceIoOpen(RUTA "datos/runas.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f >= 0) { hr_bn = 0; for (i = 1; i <= 5; i++) { hr_bd((unsigned int)fg_rn[i]); hr_bs(" "); } hr_bs("\n"); hr_bflush(f); sceIoClose(f); }
    f = sceIoOpen(RUTA "datos/fragua.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f < 0) return;
    for (i = 0; i < fg_n; i++) { hr_bn = 0; hr_bd(fg_t[i]); hr_bs(" "); hr_bd(fg_i[i]); hr_bs(" "); hr_bd(fg_et[i]); hr_bs(" "); hr_bd(fg_ev[i]); hr_bs("\n"); hr_bflush(f); }
    sceIoClose(f);
}
static int fg_lee_nums(const char *ruta, int *x, int max)       /* numeros de un archivo */
{
    static char b[7000]; int f, r, i = 0, k = 0;
    f = sceIoOpen(ruta, PSP_O_RDONLY, 0777);
    if (f < 0) return 0;
    r = sceIoRead(f, b, sizeof(b) - 1); sceIoClose(f);
    if (r <= 0) return 0;
    b[r] = 0;
    while (b[i] && k < max) {
        while (b[i] && (b[i] < '0' || b[i] > '9')) i++;
        if (!b[i]) break;
        for (x[k] = 0; b[i] >= '0' && b[i] <= '9'; i++) if (x[k] < 100000) x[k] = x[k] * 10 + (b[i] - '0');
        k++;
    }
    return k;
}
static void fg_exporta_obj(void);
static int fg_mn = 0;
static short fg_mid[400], fg_mel[400];             /* datos/materiales.txt: "id elemento" por linea */
/* materiales por elemento (ID del juego) segun MHP3rd; datos/materiales.txt, si existe, manda sobre esto */
static const short fg_def[][2] = {
{343,1},{344,1},{345,1},{346,1},{347,1},{348,1},{349,1},{350,1},{404,1},{405,1},{406,1},{407,1},{408,1},{409,1},{410,1},{411,1},{412,1},{413,1},{414,1},{415,1},{416,1},{417,1},{418,1},{419,1},{420,1},{421,1},{422,1},{423,1},{424,1},{425,1},{426,1},{427,1},{428,1},{429,1},{430,1},{484,1},{485,1},{486,1},{487,1},{529,1},{530,1},{531,1},{532,1},{533,1},{534,1},{535,1},{536,1},{537,1},{538,1},{539,1},{540,1},{541,1},{566,1},{567,1},{568,1},{569,1},{570,1},{571,1},{572,1},{354,2},{355,2},{356,2},{357,2},{358,2},{359,2},{360,2},{361,2},{362,2},{363,2},{364,2},{365,2},{384,2},{385,2},{386,2},{387,2},{388,2},{389,2},{390,2},{391,2},{392,2},{588,2},{589,2},{590,2},{591,2},{592,2},{593,2},{594,2},{595,2},{351,3},{352,3},{353,3},{402,3},{403,3},{431,3},{432,3},{433,3},{434,3},{435,3},{436,3},{437,3},{438,3},{439,3},{440,3},{441,3},{442,3},{443,3},{558,4},{559,4},{560,4},{561,4},{562,4},{563,4},{564,4},{565,4},{566,4},{567,4},{568,4},{569,4},{570,4},{571,4},{572,4},{580,4},{581,4},{582,4},{583,4},{584,4},{585,4},{586,4},{587,4},{330,5},{331,5},{332,5},{333,5},{334,5},{335,5},{336,5},{337,5},{378,5},{379,5},{380,5},{381,5},{382,5},{383,5},{460,5},{461,5},{462,5},{463,5},{464,5},{465,5},{466,5},{467,5},{468,5},{469,5},{542,5},{543,5},{544,5},{545,5},{546,5},{547,5},{548,5},{573,5},{574,5},{575,5},{576,5},{577,5},{578,5},{579,5}};
#define FG_NDEF ((int)(sizeof(fg_def) / sizeof(fg_def[0])))
static void fg_mat_carga(void)
{
    int x[800], n, i;
    n = fg_lee_nums(RUTA "datos/materiales.txt", x, 800) / 2;
    for (i = 0; i < n && i < 400; i++) { fg_mid[i] = (short)x[i * 2]; fg_mel[i] = (short)x[i * 2 + 1]; }
    if (n <= 0) { for (i = 0; i < FG_NDEF && i < 400; i++) { fg_mid[i] = fg_def[i][0]; fg_mel[i] = fg_def[i][1]; } n = FG_NDEF; }
    fg_mn = n > 400 ? 400 : n;
}
static void fg_cargar(void)
{
    int x[4 * FG_MAX], n, i;
    fg_ok = 1; fg_n = 0;
    fg_mat_carga();
    fg_exporta_obj();
    for (i = 0; i < 6; i++) fg_rn[i] = 0;
    n = fg_lee_nums(RUTA "datos/runas.txt", x, 5);
    for (i = 0; i < n; i++) fg_rn[i + 1] = x[i];
    n = fg_lee_nums(RUTA "datos/fragua.txt", x, 4 * FG_MAX) / 4;
    for (i = 0; i < n; i++) { fg_t[i] = (short)x[i * 4]; fg_i[i] = (short)x[i * 4 + 1]; fg_et[i] = (short)x[i * 4 + 2]; fg_ev[i] = (short)x[i * 4 + 3]; }
    fg_n = n;
}
static void fg_aplica(void)                     /* elemento forjado de cada arma propia (se pone sobre la fila al cargar) */
{
    int i, j;
    if (!fg_ok) fg_cargar();
    for (i = 0; i < fg_n; i++)
        for (j = 0; j < fa_n; j++)
            if (fa_e[j].prop && fa_e[j].tipo == fg_t[i] && fa_e[j].id == fg_i[i]) { fa_e[j].et = fg_et[i]; fa_e[j].ev = fg_ev[i]; if (fg_et[i]) { fa_e[j].st = 0; fa_e[j].sv = 0; } fa_pon(&fa_e[j]); }
}
static void fg_marca(int tipo, int id, int et, int ev)
{
    int i;
    for (i = 0; i < fg_n; i++) if (fg_t[i] == tipo && fg_i[i] == id) break;
    if (i == fg_n) { if (fg_n >= FG_MAX) return; fg_n++; }
    fg_t[i] = (short)tipo; fg_i[i] = (short)id; fg_et[i] = (short)et; fg_ev[i] = (short)ev;
}
static void fg_hacer(int accion);
static int fg_mats(int el, int consumir);

/* ---------- COLECCION INCLUIDA: 20 armas por tipo (ranuras 17..36), sacadas de las filas reales del tipo ordenadas por ataque ---------- */
#define FA_PRE0 17
static const char *const PN_B[10] = { "COLMILLO", "LAMENTO", "JURAMENTO", "FILO", "GARRA", "CORONA", "PESADILLA", "ECO", "SENTENCIA", "VIGILIA" };
static const char *const PN_A[18] = { "ALBA", "CENIZA", "ESCARCHA", "TORMENTA", "ABISMO", "BRASA", "ECLIPSE", "VENENO", "TRUENO", "MARFIL", "OBSIDIANA", "LUNA", "ESPINA", "RUGIDO", "FURIA", "NIEBLA", "FACTRAL", "SOMBRA" };
static void fa_don(int t, int id, FilaArma *d)       /* fila original del juego (sin las ediciones del usuario) */
{
    unsigned char buf[28];
    unsigned int a = FA_BASE[t] - 4u + (unsigned int)id * 28u;
    int j, q;
    for (j = 0; j < fa_n; j++) if (fa_e[j].tipo == FA_TIPO[t] && fa_e[j].id == id) { for (q = 0; q < 28; q++) buf[q] = fa_e[j].orig[q]; a = (unsigned int)buf; }
    fa_lee_dir = a; fa_lee(FA_TIPO[t], id, d); fa_lee_dir = 0;
}
static int fa_presets(void)
{
    int t, k, j, n = 0;
    static unsigned char usada[FA_NT][FA_EXTRA + 1];
    static int ya = 0;
    if (ya || !fa_reub) return 0;
    ya = 1;
    for (t = 0; t < FA_NT; t++) for (k = 0; k < FA_EXTRA; k++) usada[t][k] = 0;
    for (j = 0; j < fa_n; j++) if (fa_e[j].prop) {
        int ti = fa_ti(fa_e[j].tipo);
        if (ti >= 0) { int s = fa_e[j].id - FA_NF[ti]; if (s >= 0 && s < FA_EXTRA) usada[ti][s] = 1; }
    }
    for (t = 0; t < FA_NT; t++) {
        int ids[100], at[100], m = 0, id, x, y;
        for (id = 1; id < FA_NF[t] && m < 100; id++) { FilaArma d; fa_don(t, id, &d); ids[m] = id; at[m] = d.atq; m++; }
        for (x = 1; x < m; x++) { int i2 = ids[x], a2 = at[x]; for (y = x - 1; y >= 0 && at[y] > a2; y--) { ids[y + 1] = ids[y]; at[y + 1] = at[y]; } ids[y + 1] = i2; at[y + 1] = a2; }
        for (k = 0; k < 20; k++) {
            int s = FA_PRE0 - 1 + k, nid = FA_NF[t] + s, nm = t * 20 + k;
            FilaArma d, *w = 0;
            const char *p; char *o;
            if (usada[t][s] || FA_PRE0 + k > FA_EXTRA || fa_n >= FA_MAX) continue;
            fa_don(t, ids[k * (m - 1) / 19], &d);
            for (j = 0; j < fa_n; j++) if (fa_e[j].tipo == d.tipo && fa_e[j].id == nid) w = &fa_e[j];
            if (!w) {
                w = &fa_e[fa_n++];
                for (j = 0; j < 28; j++) w->orig[j] = *(volatile unsigned char *)(fa_dir(d.tipo, nid) + j);
            }
            w->prop = 1; w->tipo = d.tipo; w->id = nid; w->atq = d.atq * 112 / 100 + 4; w->rar = d.rar; w->pre = d.pre; w->filo = d.filo; w->def = d.def;
            w->et = d.et; w->ev = d.ev; w->st = d.st; w->sv = d.sv; w->ran = d.ran; w->afi = d.afi; w->esp = d.esp;
            fa_limita(w);
            fa_pon(w);
            o = fa_pnom[t][s];
            for (p = PN_B[nm / 18 % 10], j = 0; *p && j < 12; p++) o[j++] = *p;
            for (p = " DE "; *p; p++) o[j++] = *p;
            for (p = PN_A[nm % 18]; *p && j < 23; p++) o[j++] = *p;
            o[j] = 0;
            n++;
        }
    }
    return n;
}
static void fa_armas_carga(void)                 /* lee datos/armas/*.txt: una arma por archivo, en la ranura que dice el archivo */
{
    SceIoDirent e;
    int d, nuevas = 0;
    static char b[300];
    if (!fa_reub) return;
    d = sceIoDopen(RUTA "datos/armas");
    if (d < 0) return;
    for (;;) {
        char ruta[112], pac[112], nom[24], *p, *z = (char *)&e;
        int j, f, r, c, ti, n[14], k = 0, id, dir;
        for (j = 0; j < (int)sizeof(e); j++) z[j] = 0;
        if (sceIoDread(d, &e) <= 0) break;
        p = e.d_name;
        dir = (e.d_stat.st_mode & 0x1000) != 0;
        pac[0] = 0;
        for (j = 0; p[j]; j++) ;
        if (dir) { if (j < 1 || j > 40) continue; }                         /* paquete: datos/armas/NOMBRE/arma.txt + 0.pac (modelo) */
        else if (j < 5 || j > 60 || p[j - 4] != '.' || (p[j - 3] | 32) != 't' || (p[j - 2] | 32) != 'x' || (p[j - 1] | 32) != 't') continue;
        { const char *pre = RUTA "datos/armas/"; while (*pre) ruta[k++] = *pre++; for (j = 0; p[j]; j++) ruta[k++] = p[j]; ruta[k] = 0; }
        if (dir) {
            const char *a = "/arma.txt", *b2 = "/0.pac";
            int q;
            for (q = 0; ruta[q]; q++) pac[q] = ruta[q];
            for (j = 0; b2[j]; j++) pac[q + j] = b2[j];
            pac[q + j] = 0;
            for (j = 0; a[j]; j++) ruta[k + j] = a[j];
            ruta[k + j] = 0;
        }
        f = sceIoOpen(ruta, PSP_O_RDONLY, 0777);
        if (f < 0) continue;
        r = sceIoRead(f, b, sizeof(b) - 1); sceIoClose(f);
        if (r <= 0) continue;
        b[r] = 0;
        c = fa_parsea(b, n, nom, 24);
        ti = fa_ti(n[0]);
        if (c < 14 || ti < 0 || n[1] < 1 || n[1] > FA_EXTRA) continue;
        id = FA_NF[ti] + n[1] - 1;
        {
            FilaArma *w = 0;
            for (j = 0; j < fa_n; j++) if (fa_e[j].tipo == n[0] && fa_e[j].id == id) w = &fa_e[j];
            if (!w) {
                if (fa_n >= FA_MAX) continue;
                w = &fa_e[fa_n++];
                for (j = 0; j < 28; j++) w->orig[j] = *(volatile unsigned char *)(fa_dir(n[0], id) + j);   /* molde: de ahi sale el multiplicador de dano */
            }
            w->prop = 1; w->tipo = n[0]; w->id = id; w->atq = n[2]; w->rar = n[3]; w->pre = n[4]; w->filo = n[5]; w->def = n[6]; w->et = n[7]; w->ev = n[8];
            w->st = n[9]; w->sv = n[10]; w->ran = n[11]; w->afi = n[12] - 100; w->esp = n[13];
            fa_limita(w);
            fa_pon(w);
            for (j = 0; j < 24; j++) fa_pnom[ti][n[1] - 1][j] = nom[j];
            nuevas++;
            if (pac[0]) {
                int g = sceIoOpen(pac, PSP_O_RDONLY, 0777);
                if (g >= 0) { int sz = (int)sceIoLseek(g, 0, 2); sceIoClose(g); if (sz > 0) mod_pack_reg(n[0], id, pac, (unsigned int)sz); }
            }
        }
    }
    sceIoDclose(d);
    nuevas += fa_presets();
    fg_aplica();
    if (nuevas) { hr_msg = "ARMAS PROPIAS CARGADAS"; hr_msg_t = 90; }
}
static void fa_armas_inicio(void)
{
    int f = sceIoOpen(RUTA "datos/armas_base.txt", PSP_O_RDONLY, 0777);
    if (f >= 0) sceIoClose(f); else fa_exporta();
    sceIoMkdir(RUTA "datos/armas", 0777);
    fa_armas_carga();
}

/* ---------- ARMAS PROPIAS: se compran con Gz y se equipan desde TOOLS ---------- */
static int pr_k[FA_MAX], pr_n = 0, pr_cur = 0, pr_ok = 0;
static void pr_cargar(void)
{
    static char b[1800]; int f, r, i = 0, v;
    pr_n = 0; pr_ok = 1;
    f = sceIoOpen(RUTA "datos/propias_compradas.txt", PSP_O_RDONLY, 0777);
    if (f < 0) return;
    r = sceIoRead(f, b, sizeof(b) - 1); sceIoClose(f);
    if (r <= 0) return;
    b[r] = 0;
    while (b[i] && pr_n < FA_MAX) {
        while (b[i] && (b[i] < '0' || b[i] > '9')) i++;
        if (!b[i]) break;
        for (v = 0; b[i] >= '0' && b[i] <= '9'; i++) if (v < 1000000) v = v * 10 + (b[i] - '0');
        pr_k[pr_n++] = v;
    }
}
static void pr_guardar(void)
{
    int f, i;
    sceIoMkdir(RUTA "datos", 0777);
    f = sceIoOpen(RUTA "datos/propias_compradas.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f < 0) return;
    for (i = 0; i < pr_n; i++) { hr_bn = 0; hr_bd((unsigned int)pr_k[i]); hr_bs("\n"); hr_bflush(f); }
    sceIoClose(f);
}
static int pr_tiene(const FilaArma *w) { int i, k = w->tipo * 1000 + w->id; for (i = 0; i < pr_n; i++) if (pr_k[i] == k) return 1; return 0; }
static int pr_precio(const FilaArma *w) { return w->atq * w->atq / 200 + (w->rar + 1) * 10; }
static int pr_lista(int *ix) { int i, n = 0; for (i = 0; i < fa_n; i++) if (fa_e[i].prop) ix[n++] = i; return n; }
static void pr_equipa(const FilaArma *w)
{
    *(volatile unsigned char *)(FA_EQ - 1) = (unsigned char)w->tipo;
    *(volatile unsigned short *)FA_EQ = (unsigned short)w->id;
    sceKernelDcacheWritebackInvalidateRange((void *)(FA_EQ - 1), 4);
}
static void pr_entrada(unsigned int nuevo)
{
    int ix[FA_MAX], n;
    if (!pr_ok) pr_cargar();
    fa_init();
    n = pr_lista(ix);
    if (n == 0) { if (nuevo & PSP_CTRL_CROSS) hr_vista = 0; return; }
    if (pr_cur >= n) pr_cur = n - 1;
    if (nuevo & PSP_CTRL_UP) pr_cur = (pr_cur + n - 1) % n;
    if (nuevo & PSP_CTRL_DOWN) pr_cur = (pr_cur + 1) % n;
    if (nuevo & PSP_CTRL_RIGHT) pr_cur = pr_cur + 9 < n ? pr_cur + 9 : n - 1;
    if (nuevo & PSP_CTRL_LEFT) pr_cur = pr_cur >= 9 ? pr_cur - 9 : 0;
    if (nuevo & PSP_CTRL_RTRIGGER) { int tp = fa_e[ix[pr_cur]].tipo; while (pr_cur < n - 1 && fa_e[ix[pr_cur]].tipo == tp) pr_cur++; }
    if (nuevo & PSP_CTRL_LTRIGGER) { int tp = fa_e[ix[pr_cur]].tipo; while (pr_cur > 0 && fa_e[ix[pr_cur]].tipo == tp) pr_cur--; while (pr_cur > 0 && fa_e[ix[pr_cur - 1]].tipo == fa_e[ix[pr_cur]].tipo) pr_cur--; }
    if (nuevo & PSP_CTRL_CROSS) hr_vista = 0;
    if (nuevo & PSP_CTRL_CIRCLE) {
        FilaArma *w = &fa_e[ix[pr_cur]];
        hr_msg_t = 120;
        if (pr_tiene(w)) { pr_equipa(w); hr_msg = "EQUIPADA. CAMBIA DE ZONA PARA VERLA"; }
        else if (gz < pr_precio(w)) hr_msg = "NO TE ALCANZAN LOS GZ";
        else if (pr_n >= FA_MAX) hr_msg = "LISTA LLENA";
        else { gz_suma(-pr_precio(w)); pr_k[pr_n++] = w->tipo * 1000 + w->id; pr_guardar(); hr_msg = "COMPRADA! PULSA CIRCULO PARA EQUIPAR"; }
    }
}
static void pr_ui(Lienzo *l)
{
    int ix[FA_MAX], n, top, i;
    char t[16];
    if (!pr_ok) pr_cargar();
    n = pr_lista(ix);
    texto(l, 52, 36, "ARMAS PROPIAS", 1, RGB(255,200,70));
    par(l, 52, 48, "TUS GZ ", gz, "");
    if (n == 0) { texto(l, 52, 80, "NO HAY ARMAS. CREALAS EN EL HTML Y PON", 1, RGB(200,190,175)); texto(l, 52, 92, "LOS ARCHIVOS EN datos/armas", 1, RGB(200,190,175)); texto(l, 52, 104, "ACTIVA ARMAS PROPIAS EN LA FORJA", 1, RGB(200,190,175)); return; }
    if (pr_cur >= n) pr_cur = n - 1;
    top = pr_cur < 4 ? 0 : pr_cur - 4;
    for (i = 0; i < 9; i++) {
        int q = top + i, y = 66 + i * 14;
        FilaArma *w;
        if (q >= n) break;
        w = &fa_e[ix[q]];
        if (q == pr_cur) rect(l, 50, y - 3, 380, 13, RGB(90,38,20));
        texto(l, 60, y, fa_nombre(w->tipo, w->id), 1, q == pr_cur ? RGB(255,255,255) : RGB(200,190,175));
        if (pr_tiene(w)) texto(l, 290, y, "TUYA", 1, RGB(120,220,140));
        else { vd_dec(t, (unsigned int)pr_precio(w)); texto(l, 290, y, t, 1, RGB(255,215,90)); texto(l, 330, y, "GZ", 1, RGB(255,215,90)); }
    }
    if (n > 0) {
        FilaArma *w = &fa_e[ix[pr_cur]];
        par(l, 52, 188, "ATQ ", w->atq, ""); par(l, 112, 188, "RAR ", w->rar + 1, ""); par(l, 162, 188, "FILO ", w->filo, "");
        par(l, 232, 188, "ELEM ", w->et ? w->ev : 0, ""); par(l, 300, 188, "", pr_cur + 1, ""); par(l, 330, 188, "/ ", n, "");
    }
    if (hr_msg_t > 0) { centrado(l, 204, hr_msg, 1, RGB(255,255,255)); hr_msg_t--; }
    texto(l, 52, 222, "CIRCULO COMPRAR/EQUIPAR  IZQ/DER SALTA  L/R TIPO", 1, RGB(150,200,150));
    centrado(l, 240, "CRUZ ATRAS", 1, RGB(200,190,175));
}


/* ---- BAUL (PRUEBA): añade un arma REAL del juego a la lista del baul para confirmar donde esta ----
   Entradas de 12 bytes: [01 | tipo<<8 | id<<16][segunda][0]. Se busca la lista en RAM por su forma. */
static int bx_t = 7, bx_id = 35, bx_n = 0;
static unsigned int bx_ini = 0, bx_libre = 0;
static const char *bx_msg = "";
static const int BX_TIPOS[13] = { 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17 };
static int bx_ti = 2;
static int bx_valida(unsigned int a)
{
    unsigned int w0 = *(volatile unsigned int *)a, w1 = *(volatile unsigned int *)(a + 4), w2 = *(volatile unsigned int *)(a + 8);
    return w0 && (w0 & 0xFF) == 1 && w1 < 0x10000 && w2 == 0;
}
static void bx_busca(void)
{
    unsigned int a, mejor = 0; int mn = 0;
    bx_ini = bx_libre = 0; bx_n = 0;
    for (a = 0x09E00000u; a < 0x09FFB000u; a += 4) {
        int n = 0;
        unsigned int b = a;
        while (b + 12 < 0x09FFC000u && bx_valida(b)) { n++; b += 12; }
        if (n > mn) { mn = n; mejor = a; }
        if (n > 1) a += (n - 1) * 12;
    }
    if (mn < 10) { bx_msg = "NO ENCUENTRO LA LISTA (ABRE EL BAUL Y VUELVE)"; return; }
    bx_ini = mejor; bx_n = mn;
    {
        unsigned int b = mejor + mn * 12;
        if (*(volatile unsigned int *)b == 0 && *(volatile unsigned int *)(b + 4) == 0 && *(volatile unsigned int *)(b + 8) == 0) bx_libre = b;
    }
    bx_msg = bx_libre ? "LISTA ENCONTRADA" : "LISTA SIN HUECO AL FINAL";
}
static int bx_anade(int tipo, int id)
{
    unsigned int w0 = 1u | ((unsigned int)tipo << 8) | ((unsigned int)id << 16), b;
    bx_busca();
    if (!bx_ini || !bx_libre) return 0;
    for (b = bx_ini; b < bx_ini + bx_n * 12; b += 12) if (*(volatile unsigned int *)b == w0) return 1;
    *(volatile unsigned int *)(bx_libre + 4) = 0;
    *(volatile unsigned int *)(bx_libre + 8) = 0;
    *(volatile unsigned int *)bx_libre = w0;
    bx_busca();
    return 1;
}
static void bx_entrada(unsigned int nuevo)
{
    if (nuevo & PSP_CTRL_UP) bx_ti = (bx_ti + 12) % 13;
    if (nuevo & PSP_CTRL_DOWN) bx_ti = (bx_ti + 1) % 13;
    bx_t = BX_TIPOS[bx_ti];
    if (nuevo & PSP_CTRL_LEFT) { if (bx_id > 1) bx_id--; }
    if (nuevo & PSP_CTRL_RIGHT) { if (bx_id < 250) bx_id++; }
    if (nuevo & PSP_CTRL_TRIANGLE) bx_busca();
    if (nuevo & PSP_CTRL_CIRCLE) {
        unsigned int w0 = 1u | ((unsigned int)bx_t << 8) | ((unsigned int)bx_id << 16), b;
        int dup = 0;
        hr_msg_t = 150;
        bx_busca();
        if (!bx_ini) { hr_msg = bx_msg; return; }
        for (b = bx_ini; b < bx_ini + bx_n * 12; b += 12) if (*(volatile unsigned int *)b == w0) dup = 1;
        if (dup) hr_msg = "ESA ARMA YA ESTA EN LA LISTA";
        else if (!bx_libre) hr_msg = "NO HAY HUECO LIBRE";
        else {
            *(volatile unsigned int *)(bx_libre + 4) = 0;
            *(volatile unsigned int *)(bx_libre + 8) = 0;
            *(volatile unsigned int *)bx_libre = w0;
            hr_msg = "ANADIDA. ABRE EL BAUL EN LA CASA A VER SI SALE";
            bx_busca();
        }
    }
    if (nuevo & PSP_CTRL_CROSS) hr_vista = 0;
}
static void bx_ui(Lienzo *l)
{
    char t[16];
    texto(l, 52, 36, "BAUL (PRUEBA)", 1, RGB(255,200,70));
    texto(l, 52, 52, "ANADE UN ARMA REAL DEL JUEGO A LA LISTA DEL BAUL", 1, RGB(200,190,175));
    par(l, 52, 78, "TIPO ", bx_t, "   (ARRIBA/ABAJO)");
    par(l, 52, 92, "ARMA ", bx_id, "   (IZQ/DER)");
    texto(l, 52, 106, fa_nombre(bx_t, bx_id), 1, RGB(255,255,255));
    if (bx_ini) { vd_hex(t, bx_ini); texto(l, 52, 130, "LISTA EN ", 1, RGB(150,200,150)); texto(l, 112, 130, t, 1, RGB(255,255,255)); par(l, 52, 142, "ENTRADAS ", bx_n, ""); }
    else texto(l, 52, 130, "LISTA SIN BUSCAR (TRIANGULO)", 1, RGB(200,190,175));
    if (hr_msg_t > 0) { centrado(l, 204, hr_msg, 1, RGB(255,255,255)); hr_msg_t--; }
    texto(l, 52, 222, "CIRCULO: ANADIR   TRIANGULO: BUSCAR LISTA", 1, RGB(150,200,150));
    centrado(l, 240, "CRUZ ATRAS", 1, RGB(200,190,175));
}


/* ---- ARMERIA: un solo menu para tipo -> arma -> editar/equipar/comprar/baul ---- */
static const char *const AM_TIPO[FA_NT] = { "ESPADA GRANDE", "ESPADA Y ESCUDO", "MARTILLO", "LANZA", "KATANA", "HACHA ESPADA", "LANZA PISTOLA", "DUALES", "CORNAMUSA" };
static int am_p = 0, am_ti = 0, am_cur = 1, am_f = 0;
static int arma_arch = 0;                       /* ultimo archivo de modelo de arma leido de DATA.BIN (lo pone main.c) */
static void arma_reescanear(void);
static const unsigned char AM_FILAS[11] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12 };      /* campos de fa_campo que se editan */
static const char *const AM_ROT[11] = { "ATAQUE", "AFINIDAD %", "ELEMENTO", "PODER ELEMENTO", "ESTADO", "PODER ESTADO", "RANURAS", "FILO", "DEFENSA +", "RAREZA", "ESPECIAL" };
static FilaArma *am_prop(int tipo, int id) { int i; for (i = 0; i < fa_n; i++) if (fa_e[i].prop && fa_e[i].tipo == tipo && fa_e[i].id == id) return &fa_e[i]; return 0; }
static int bx_anade(int tipo, int id);
static void am_abre(void) { fa_init(); if (!pr_ok) pr_cargar(); am_p = 0; arma_reescanear(); }
static void am_entrada(unsigned int nuevo)
{
    int tipo = FA_TIPO[am_ti], nf;
    if (!fa_ini) { if (nuevo & PSP_CTRL_CROSS) hr_vista = 0; return; }
    nf = fa_nf(am_ti);
    if (am_p == 0) {
        if (nuevo & PSP_CTRL_UP) am_ti = (am_ti + FA_NT - 1) % FA_NT;
        if (nuevo & PSP_CTRL_DOWN) am_ti = (am_ti + 1) % FA_NT;
        if (nuevo & PSP_CTRL_CIRCLE) { am_p = 1; am_cur = 1; }
        if (nuevo & PSP_CTRL_CROSS) hr_vista = 0;
        return;
    }
    if (am_p == 1) {
        FilaArma *w;
        if (nuevo & PSP_CTRL_UP) { am_cur--; if (am_cur < 1) am_cur = nf - 1; }
        if (nuevo & PSP_CTRL_DOWN) { am_cur++; if (am_cur > nf - 1) am_cur = 1; }
        if (nuevo & PSP_CTRL_LTRIGGER) { am_cur -= 8; if (am_cur < 1) am_cur = 1; }
        if (nuevo & PSP_CTRL_RTRIGGER) { am_cur += 8; if (am_cur > nf - 1) am_cur = nf - 1; }
        w = am_prop(tipo, am_cur);
        if (nuevo & PSP_CTRL_CROSS) { am_p = 0; return; }
        hr_msg_t = 120;
        if (nuevo & PSP_CTRL_CIRCLE) { fa_lee(tipo, am_cur, &fa_d); am_f = 0; am_p = 2; }
        if (nuevo & PSP_CTRL_TRIANGLE) {                                  /* EQUIPAR (las propias, solo si ya son tuyas) */
            if (w && !pr_tiene(w)) hr_msg = "PRIMERO COMPRALA CON CUADRADO";
            else { *(volatile unsigned char *)(FA_EQ - 1) = (unsigned char)tipo; *(volatile unsigned short *)FA_EQ = (unsigned short)am_cur; sceKernelDcacheWritebackInvalidateRange((void *)(FA_EQ - 1), 4); hr_msg = "EQUIPADA. CAMBIA DE ZONA PARA VERLA"; }
        }
        if (nuevo & PSP_CTRL_SQUARE) {
            if (w && !pr_tiene(w)) {                                       /* COMPRAR con Gz */
                if (gz < pr_precio(w)) hr_msg = "NO TE ALCANZAN LOS GZ";
                else if (pr_n >= FA_MAX) hr_msg = "LISTA LLENA";
                else { gz_suma(-pr_precio(w)); pr_k[pr_n++] = w->tipo * 1000 + w->id; pr_guardar(); hr_msg = "COMPRADA!"; }
            } else if (bx_anade(tipo, am_cur)) hr_msg = "ANADIDA AL BAUL"; else hr_msg = "NO PUDE ANADIR AL BAUL (ABRELO ANTES)";
        }
        return;
    }
    {
        int s = AM_FILAS[am_f], *c, antes, pq = (s == 2) ? 5 : 1, gr = 10;
        if (nuevo & PSP_CTRL_CROSS) { am_p = 1; return; }
        if (nuevo & PSP_CTRL_UP) { if (am_f > 0) am_f--; }
        if (nuevo & PSP_CTRL_DOWN) { if (am_f < 10) am_f++; }
        c = fa_campo(s); antes = *c;
        if (nuevo & PSP_CTRL_LEFT) *c -= pq;
        if (nuevo & PSP_CTRL_RIGHT) *c += pq;
        if (nuevo & PSP_CTRL_LTRIGGER) *c -= gr;
        if (nuevo & PSP_CTRL_RTRIGGER) *c += gr;
        if (*c != antes) { fa_limita(&fa_d); if (s == 3 && fa_d.et && !fa_d.ev) fa_d.ev = 10; if (s == 5 && fa_d.st && !fa_d.sv) fa_d.sv = 10; }
        if (nuevo & PSP_CTRL_TRIANGLE) fa_lee(fa_d.tipo, fa_d.id, &fa_d);
        if (nuevo & PSP_CTRL_CIRCLE) { fa_aplicar_ui(); hr_msg = "APLICADO Y GUARDADO"; hr_msg_t = 120; }
        if (nuevo & PSP_CTRL_SQUARE) { fa_restaura(); hr_msg = "ARMA ORIGINAL RESTAURADA"; hr_msg_t = 120; }
        if (nuevo & PSP_CTRL_START) { *(volatile unsigned char *)(FA_EQ - 1) = (unsigned char)fa_d.tipo; *(volatile unsigned short *)FA_EQ = (unsigned short)fa_d.id; sceKernelDcacheWritebackInvalidateRange((void *)(FA_EQ - 1), 4); hr_msg = "EQUIPADA. CAMBIA DE ZONA PARA VERLA"; hr_msg_t = 120; }
    }
}
static void am_ui(Lienzo *l)
{
    static const unsigned int FC[6] = { RGB(220,50,50), RGB(240,130,30), RGB(240,220,50), RGB(90,200,70), RGB(70,120,235), RGB(240,240,240) };
    char t[16];
    int i, tipo = FA_TIPO[am_ti];
    if (!fa_ini) { texto(l, 52, 60, "ENTRA A LA PARTIDA Y VUELVE A ABRIR", 1, RGB(230,110,110)); centrado(l, 240, "CRUZ ATRAS", 1, RGB(200,190,175)); return; }
    par(l, 300, 36, "GZ ", gz, "");
    if (am_p == 0) {
        texto(l, 52, 36, "ARMERIA  1/3  TIPO DE ARMA", 1, RGB(255,200,70));
        for (i = 0; i < FA_NT; i++) {
            int y = 56 + i * 15;
            if (i == am_ti) rect(l, 50, y - 3, 260, 14, RGB(90,38,20));
            texto(l, 60, y, AM_TIPO[i], 1, i == am_ti ? RGB(255,255,255) : RGB(200,190,175));
        }
        centrado(l, 240, "CIRCULO ELEGIR  CRUZ ATRAS", 1, RGB(200,190,175));
        return;
    }
    if (am_p == 1) {
        int nf = fa_nf(am_ti), top = am_cur < 5 ? 1 : am_cur - 4;
        texto(l, 52, 36, "ARMERIA  2/3  ", 1, RGB(255,200,70)); texto(l, 140, 36, AM_TIPO[am_ti], 1, RGB(255,200,70));
        for (i = 0; i < 9; i++) {
            int id = top + i, y = 52 + i * 14;
            FilaArma o; FilaArma *w;
            const char *nm;
            if (id > nf - 1) break;
            fa_lee(tipo, id, &o);
            w = am_prop(tipo, id);
            nm = fa_nombre(tipo, id);
            if (id == am_cur) rect(l, 50, y - 3, 380, 13, RGB(90,38,20));
            texto(l, 60, y, nm ? nm : "?", 1, id == am_cur ? RGB(255,255,255) : RGB(200,190,175));
            vd_dec(t, (unsigned int)o.atq); texto(l, 250, y, t, 1, RGB(235,230,215));
            if (o.et) texto(l, 290, y, fa_net(o.et, 0), 1, RGB(240,160,80));
            if (w && va_nivel(tipo, id) > 0) { vd_dec(t, (unsigned int)va_nivel(tipo, id)); texto(l, 330, y, "NV", 1, RGB(120,200,255)); texto(l, 346, y, t, 1, RGB(120,200,255)); }
            if (w) { if (pr_tiene(w)) texto(l, 370, y, "TUYA", 1, RGB(120,220,140)); else { vd_dec(t, (unsigned int)pr_precio(w)); texto(l, 370, y, t, 1, RGB(255,215,90)); } }
        }
        if (hr_msg_t > 0) { centrado(l, 196, hr_msg, 1, RGB(255,255,255)); hr_msg_t--; }
        texto(l, 52, 214, "CIRCULO EDITAR  TRIANGULO EQUIPAR", 1, RGB(150,200,150));
        texto(l, 52, 226, "CUADRADO: COMPRAR (PROPIA) / AL BAUL", 1, RGB(150,200,150));
        centrado(l, 240, "L/R SALTA 8  CRUZ ATRAS", 1, RGB(200,190,175));
        return;
    }
    {
        FilaArma o, *d = &fa_d;
        unsigned int a;
        int p = 0, k;
        const char *nm = fa_nombre(d->tipo, d->id);
        fa_lee(d->tipo, d->id, &o);
        texto(l, 52, 36, "ARMERIA  3/3  ", 1, RGB(255,200,70)); texto(l, 140, 36, nm ? nm : "?", 1, RGB(255,255,255));
        for (i = 0; i < 11; i++) {
            int s = AM_FILAS[i], v = *fa_campo(s), y = 54 + i * 12, ch;
            FilaArma *dd = &o; int ov = s == 1 ? dd->atq : s == 2 ? dd->afi : s == 3 ? dd->et : s == 4 ? dd->ev : s == 5 ? dd->st : s == 6 ? dd->sv : s == 7 ? dd->ran : s == 8 ? dd->filo : s == 9 ? dd->def : s == 10 ? dd->rar : dd->esp;
            ch = v != ov;
            if (i == am_f) rect(l, 50, y - 2, 230, 11, RGB(90,38,20));
            texto(l, 56, y, s == 12 ? fa_esp_nom(d->tipo) : AM_ROT[i], 1, i == am_f ? RGB(255,255,255) : RGB(200,190,175));
            if (s == 3) texto(l, 170, y, fa_net(v, 0), 1, ch ? RGB(255,215,60) : RGB(235,230,215));
            else if (s == 5) texto(l, 170, y, fa_net(v, 1), 1, ch ? RGB(255,215,60) : RGB(235,230,215));
            else { fa_num(t, s == 10 ? v + 1 : v); texto(l, 170, y, t, 1, ch ? RGB(255,215,60) : RGB(235,230,215)); }
        }
        rect(l, 288, 54, 146, 100, RGB(18,22,30));
        texto(l, 294, 58, "ATAQUE", 1, RGB(120,160,220));
        vd_dec(t, (unsigned int)d->atq); texto(l, 350, 58, t, 2, d->atq != o.atq ? RGB(255,215,60) : RGB(255,255,255));
        rect(l, 293, 82, 132, 10, RGB(0,0,0));
        a = FA_FILO + (unsigned int)d->filo * 12u;
        for (k = 0; k < 6; k++) { int c = *(volatile unsigned short *)(a + k * 2), x1 = c * 130 / 400; if (x1 > 130) x1 = 130; if (x1 > p) { rect(l, 294 + p, 83, x1 - p, 8, FC[k]); p = x1; } }
        for (k = 0; k < 3; k++) texto(l, 294 + k * 14, 98, k < d->ran ? "O" : "-", 1, RGB(235,230,215));
        texto(l, 294, 112, fa_net(d->et, 0), 1, RGB(235,230,215));
        if (d->et) { vd_dec(t, (unsigned int)d->ev); texto(l, 372, 112, t, 1, RGB(235,230,215)); }
        texto(l, 294, 126, fa_net(d->st, 1), 1, RGB(235,230,215));
        if (d->st) { vd_dec(t, (unsigned int)d->sv); texto(l, 372, 126, t, 1, RGB(235,230,215)); }
        texto(l, 294, 140, "AMARILLO: SIN APLICAR", 1, RGB(255,215,60));
        if (arma_arch) { par(l, 294, 152, "MODELO: ARCHIVO ", arma_arch, ""); }
        if (hr_msg_t > 0) { centrado(l, 196, hr_msg, 1, RGB(255,255,255)); hr_msg_t--; }
        texto(l, 52, 214, "IZQ/DER +-1  L/R +-10  CIRCULO APLICAR", 1, RGB(150,200,150));
        texto(l, 52, 226, "TRIANGULO DESHACER  CUADRADO RESTAURAR  START EQUIPAR", 1, RGB(150,200,150));
        centrado(l, 240, "CRUZ ATRAS", 1, RGB(200,190,175));
    }
}

/* escribe un archivo de texto entero (si overwrite=0, solo si no existe) */
static void hr_texto(const char *p, const char *t, int overwrite)
{
    int f;
    if (!overwrite && hr_existe(p)) return;
    f = sceIoOpen(p, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f < 0) return;
    sceIoWrite(f, t, hr_slen(t));
    sceIoClose(f);
}

static void hr_crear(void)
{
    sceIoMkdir(RUTA "Tools", 0777);
    sceIoMkdir(RUTA "Tools/extractor", 0777);
    sceIoMkdir(RUTA "Tools/grabadora", 0777);
    sceIoMkdir(RUTA "Tools/ejemplo_lista", 0777);
    hr_texto(HR_DIR "extractor/tool.ini",
        "nombre=EXTRACTOR DE DATA.BIN\ndesc=DESCIFRA TODO DATA.BIN Y HACE EL INFORME\n", 0);
    hr_texto(HR_DIR "extractor/LEEME.txt",
        "EXTRACTOR DE DATA.BIN\n\n"
        "salida/subir/      -> informes (indice.csv, informe.csv, partes.csv, informe.md, descifrado.md). Subir esto a GitHub.\n"
        "salida/archivos/   -> archivos descifrados por tipo. Son de Capcom: NO subir.\n"
        "salida/progreso.bin-> para continuar si se corta.\n", 0);
    hr_texto(HR_DIR "grabadora/tool.ini",
        "nombre=GRABADORA V2\ndesc=GRABA BOTONES, MEMORIA Y LECTURAS DE DATA.BIN\n", 0);
    hr_texto(HR_DIR "grabadora/LEEME.txt",
        "GRABADORA V2\n\nLas grabaciones siguen en grabaciones/cajaN.rec (L+R+SELECT inicia/para, L+R+START pone una marca).\n"
        "Formato y lector: herramientas/analizar_rec.py y docs/GRABADORA.md del repositorio.\n", 0);
    hr_texto(HR_DIR "ejemplo_lista/tool.ini",
        "nombre=EJEMPLO: LISTA DE ARCHIVOS\ndesc=EXTRAE LOS ARCHIVOS DE archivos= A SU salida/\ntipo=lista\narchivos=1716,1736\n", 0);
}

/* ---------- registro de herramientas ---------- */
static void hr_valor(const char *ln, const char *clave, char *d, int max)
{
    int k = 0;
    while (clave[k] && ln[k] == clave[k]) k++;
    if (clave[k] || ln[k] != '=') return;
    fb_cadena(d, ln + k + 1, max);
}

static void hr_leer_ini(Herr *h)
{
    char p[100], buf[600], ln[120];
    int f, r, i, j = 0;
    p[0] = 0; fb_anade(p, HR_DIR, sizeof(p)); fb_anade(p, h->id, sizeof(p)); fb_anade(p, "/tool.ini", sizeof(p));
    f = sceIoOpen(p, PSP_O_RDONLY, 0777);
    if (f < 0) return;
    r = sceIoRead(f, buf, sizeof(buf) - 1);
    sceIoClose(f);
    if (r <= 0) return;
    buf[r] = 0;
    for (i = 0; i <= r; i++) {
        if (buf[i] == '\n' || buf[i] == '\r' || buf[i] == 0) {
            ln[j] = 0;
            if (j) {
                char t[8];
                t[0] = 0;
                hr_valor(ln, "nombre", h->nom, sizeof(h->nom));
                hr_valor(ln, "desc", h->desc, sizeof(h->desc));
                hr_valor(ln, "archivos", h->lista, sizeof(h->lista));
                hr_valor(ln, "tipo", t, sizeof(t));
                if (t[0] == 'l') h->tipo = 2;
            }
            j = 0;
        } else if (j < (int)sizeof(ln) - 1) ln[j++] = buf[i];
    }
}

static void hr_escanear(void)
{
    int d, k;
    SceIoDirent e;
    hr_nh = 0;
    fb_cadena(hr_h[0].id, "extractor", 24); fb_cadena(hr_h[0].nom, "EXTRACTOR DE DATA.BIN", 28);
    fb_cadena(hr_h[0].desc, "DESCIFRA TODO DATA.BIN E INFORME", 60); hr_h[0].tipo = 0; hr_h[0].lista[0] = 0;
    fb_cadena(hr_h[1].id, "grabadora", 24); fb_cadena(hr_h[1].nom, "GRABADORA V2", 28);
    fb_cadena(hr_h[1].desc, "BOTONES, MEMORIA Y LECTURAS", 60); hr_h[1].tipo = 1; hr_h[1].lista[0] = 0;
    fb_cadena(hr_h[2].id, "volcador", 24); fb_cadena(hr_h[2].nom, "VOLCADOR DE RAM", 28);
    fb_cadena(hr_h[2].desc, "VOLCADOS, SERIES Y BUSCADOR DE VALORES", 60); hr_h[2].tipo = 4; hr_h[2].lista[0] = 0;
    fb_cadena(hr_h[3].id, "forja", 24); fb_cadena(hr_h[3].nom, "FORJA DE ARMAS", 28);
    fb_cadena(hr_h[3].desc, "EDITA ARMAS CON VISTA PREVIA Y DANO REAL", 60); hr_h[3].tipo = 5; hr_h[3].lista[0] = 0;
    fb_cadena(hr_h[4].id, "gz", 24); fb_cadena(hr_h[4].nom, "TIENDA GZ (FUERA DE MISION)", 28);
    fb_cadena(hr_h[4].desc, "GASTA LAS MONEDAS GZ QUE GANAS AL CAZAR", 60); hr_h[4].tipo = 6; hr_h[4].lista[0] = 0;
    fb_cadena(hr_h[5].id, "propias", 24); fb_cadena(hr_h[5].nom, "ARMAS PROPIAS (GZ)", 28);
    fb_cadena(hr_h[5].desc, "COMPRA Y EQUIPA TUS ARMAS CREADAS CON GZ", 60); hr_h[5].tipo = 7; hr_h[5].lista[0] = 0;
    fb_cadena(hr_h[6].id, "dificultad", 24); fb_cadena(hr_h[6].nom, "DIFICULTAD", 28);
    fb_cadena(hr_h[6].desc, "MAS RIESGO, MAS GZ. ELIGE ANTES DE LA MISION", 60); hr_h[6].tipo = 8; hr_h[6].lista[0] = 0;
    fb_cadena(hr_h[7].id, "baul", 24); fb_cadena(hr_h[7].nom, "BAUL (PRUEBA)", 28);
    fb_cadena(hr_h[7].desc, "ANADE UN ARMA REAL AL BAUL PARA PROBAR", 60); hr_h[7].tipo = 9; hr_h[7].lista[0] = 0;
    fb_cadena(hr_h[8].id, "armeria", 24); fb_cadena(hr_h[8].nom, "ARMERIA", 28);
    fb_cadena(hr_h[8].desc, "ELIGE, EDITA, COMPRA Y EQUIPA ARMAS", 60); hr_h[8].tipo = 10; hr_h[8].lista[0] = 0;
    hr_nh = 9;
    hr_leer_ini(&hr_h[0]); hr_leer_ini(&hr_h[1]);
    hr_h[0].tipo = 0; hr_h[1].tipo = 1; hr_h[2].tipo = 4; hr_h[3].tipo = 5; hr_h[4].tipo = 6; hr_h[5].tipo = 7; hr_h[6].tipo = 8; hr_h[7].tipo = 9; hr_h[8].tipo = 10;
    { Herr tmp = hr_h[0]; hr_h[0] = hr_h[8]; hr_h[8] = tmp; }                /* ARMERIA va primero */
    d = sceIoDopen(RUTA "Tools");
    if (d < 0) return;
    for (;;) {
        char *p;
        { char *z = (char *)&e; int j; for (j = 0; j < (int)sizeof(e); j++) z[j] = 0; }
        if (sceIoDread(d, &e) <= 0) break;
        p = e.d_name;
        if (!(e.d_stat.st_mode & 0x1000)) continue;
        if (p[0] == '.') continue;
        if (hr_nh >= HR_MAXT) break;
        for (k = 0; p[k]; k++) ;
        if (k >= 24) continue;
        { const char *a = "extractor", *b = "grabadora", *c = "volcador"; int i1 = 0, i2 = 0, i3 = 0;
          while (a[i1] && a[i1] == p[i1]) i1++; while (b[i2] && b[i2] == p[i2]) i2++; while (c[i3] && c[i3] == p[i3]) i3++;
          if (!a[i1] && !p[i1]) continue; if (!b[i2] && !p[i2]) continue; if (!c[i3] && !p[i3]) continue; }
        fb_cadena(hr_h[hr_nh].id, p, 24);
        fb_cadena(hr_h[hr_nh].nom, p, 28);
        hr_h[hr_nh].desc[0] = 0; hr_h[hr_nh].lista[0] = 0; hr_h[hr_nh].tipo = 3;
        hr_leer_ini(&hr_h[hr_nh]);
        hr_nh++;
    }
    sceIoDclose(d);
}

/* ---------- tipo de archivo (con los 16 primeros bytes ya descifrados) ---------- */
static int hr_tipo_de(const unsigned char *c)
{
    unsigned int w0 = c[0] | (c[1] << 8) | (c[2] << 16) | ((unsigned int)c[3] << 24);
    unsigned int w1 = c[4] | (c[5] << 8) | (c[6] << 16) | ((unsigned int)c[7] << 24);
    int i, cero = 1, txt = 1;
    for (i = 0; i < 16; i++) {
        if (c[i]) cero = 0;
        if (!(c[i] == 9 || c[i] == 10 || c[i] == 13 || (c[i] >= 32 && c[i] < 127))) txt = 0;
    }
    if (cero) return 12;
    if (w0 == 0x474E5089u) return 2;
    if (w0 == 0x38464947u) return 3;
    if (w0 == 0x484D542Eu) return 4;
    if (w0 == 0x2E47494Du) return 5;
    if (w0 == 0x336F574Du) return 6;
    if (w0 == 0x64616548u) return 7;
    if (w0 == 0x54736264u) return 8;
    if (w0 == 0x46464952u) return 9;
    if (w0 >= 1 && w0 <= 255 && w1 == ((4 + 8 * w0 + 15) & ~15u)) return 10;
    if (txt) return 11;
    return 1;
}

/* ---------- textos de los informes ---------- */
static void hr_w(int fd, const char *s) { sceIoWrite(fd, s, hr_slen(s)); }

static void hr_descifrado(void)
{
    int f, i;
    char p[140];
    p[0] = 0; fb_anade(p, hr_base, sizeof(p)); fb_anade(p, "subir/descifrado.md", sizeof(p));
    f = sceIoOpen(p, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f < 0) return;
    hr_w(f, "# DATA.BIN de Monster Hunter Portable 3rd HD: como se lee y se descifra\n\n"
        "Generado por el plugin (Tools > Extractor). Todo lo de aqui sale del codigo que ya usa el plugin (mods.h) y se puede reproducir en PC.\n\n"
        "## 1. Estructura\n"
        "- Archivo: disc0:/PSP_GAME/USRDIR/DATA.BIN. Se lee en sectores de 2048 bytes.\n"
        "- Al principio hay un INDICE: lista de enteros u32 little-endian, cada uno cifrado. El valor descifrado numero N es el sector FINAL (exclusivo) del archivo N.\n"
        "- El archivo N empieza en el sector final del N-1 (el archivo 0 empieza en el sector 0). Tamano = (final - inicio) * 2048 (con relleno de ceros).\n"
        "- El indice termina cuando, despues de haber visto valores > 0xFF, aparece un valor <= 0xFF (relleno). El plugin guarda hasta 8192 entradas; este DATA.BIN tiene unas 6044.\n"
        "- indice.csv de esta carpeta lista todos: numero, sector inicial, sector final, sectores, bytes.\n\n"
        "## 2. Cifrado (flujo por palabras de 4 bytes)\n"
        "Constantes publicas (herramientas mhtools): SA=0x7F8D, SB=0x2345, MA=0xFFF1, MB=0xFFD9 y una tabla de sustitucion TAB de 256 bytes (abajo).\n\n"
        "```\n"
        "estado inicial:\n"
        "  indice:        lo = SA, up = SB\n"
        "  archivo N:     s = sector inicial de N\n"
        "                 lo = s & 0xFFFF ; si 0 -> SA\n"
        "                 up = (s >> 16) & 0xFFFF ; si 0 -> SB\n"
        "por cada palabra (4 bytes b0..b3 del archivo cifrado):\n"
        "  w    = TAB[b0] | TAB[b1]<<8 | TAB[b2]<<16 | TAB[b3]<<24\n"
        "  lo   = lo * SA % MA\n"
        "  up   = up * SB % MB\n"
        "  beta = lo + (up << 16)\n"
        "  claro = w ^ beta            (u32 little-endian)\n"
        "```\n"
        "Para cifrar (lo que hace el cargador de mods): w = claro ^ beta y cada byte de w pasa por la tabla inversa INV[TAB[i]] = i.\n"
        "Si se salta a la palabra j de un archivo: lo = lo0 * SA^j % MA y up = up0 * SB^j % MB (potencia modular).\n"
        "No hay compresion ni clave del sistema (KIRK) en este nivel.\n\n"
        "## 3. Deteccion de tipo (primeros 16 bytes ya descifrados)\n"
        "PNG 89 50 4E 47 | GIF 'GIF8' | TMH '.TMH' | GIM '.GIM' | MWO 'MWo3' | HEAD 'Head' | DBST 'dbsT' | WAV 'RIFF'.\n"
        "PAC: u32 cuenta (1..255) y u32 primer_offset == (4 + 8*cuenta + 15) & ~15; despues cuenta pares (offset, tamano) y los datos de cada parte.\n"
        "TXT: los 16 bytes son ASCII imprimible. CERO16: los 16 primeros bytes son cero (NO significa vacio: puede tener datos). PMF: pelicula PSMF, guardada SIN cifrar (se extrae tal cual). BIN: todo lo demas (tablas de datos, modelos sin cabecera, etc.).\n\n"
        "## 4. Columnas de informe.csv\n"
        "num, sector, sectores, bytes (con relleno), util (hasta el ultimo byte distinto de cero), tipo, crc32 (de los bytes descifrados completos), "
        "ceros_pct (porcentaje de bytes cero), distintos (cuantos valores de byte distintos aparecen: cerca de 256 suele indicar datos comprimidos o cifrados de otra forma), "
        "cab (primeros 16 bytes descifrados en hexadecimal), cab_cruda (los mismos 16 bytes tal como estan en el disco, sin descifrar).\n"
        "partes.csv (solo PAC): num, indice de parte, offset, tamano, primeros 4 bytes de la parte en hexadecimal ('-' si no se leyeron).\n\n"
        "## 5. Tabla TAB (indice = byte cifrado)\n```\n");
    hr_bn = 0;
    for (i = 0; i < 256; i++) {
        hr_bh(MH_TAB[i], 2); hr_b[hr_bn++] = (i & 15) == 15 ? '\n' : ' ';
        if ((i & 15) == 15) hr_bflush(f);
    }
    hr_bflush(f);
    hr_w(f, "```\n\n## 6. Reproducir en Python (resumen)\n```python\n"
        "def descifrar(datos, sector):\n"
        "    lo = (sector & 0xFFFF) or 0x7F8D; up = ((sector >> 16) & 0xFFFF) or 0x2345\n"
        "    out = bytearray()\n"
        "    for i in range(0, len(datos) - 3, 4):\n"
        "        w = TAB[datos[i]] | TAB[datos[i+1]] << 8 | TAB[datos[i+2]] << 16 | TAB[datos[i+3]] << 24\n"
        "        lo = lo * 0x7F8D % 0xFFF1; up = up * 0x2345 % 0xFFD9\n"
        "        out += (w ^ (lo + (up << 16))).to_bytes(4, 'little')\n"
        "    return bytes(out)\n```\n");
    sceIoClose(f);
}

static void hr_indice(void)
{
    int f, i;
    char p[140];
    p[0] = 0; fb_anade(p, hr_base, sizeof(p)); fb_anade(p, "subir/indice.csv", sizeof(p));
    f = sceIoOpen(p, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f >= 0) {
        hr_bn = 0; hr_bs("num,sector_ini,sector_fin,sectores,bytes\n");
        for (i = 0; i < mh_cnt; i++) {
            unsigned int a = (unsigned int)mh_inicio(i), z = mh_idx[i];
            hr_bd(i); hr_bs(","); hr_bd(a); hr_bs(","); hr_bd(z); hr_bs(","); hr_bd(z - a); hr_bs(","); hr_bd((z - a) * 2048u); hr_bs("\n");
            if (hr_bn > 400) hr_bflush(f);
        }
        hr_bflush(f);
        sceIoClose(f);
    }
    p[0] = 0; fb_anade(p, hr_base, sizeof(p)); fb_anade(p, "subir/indice_raw.bin", sizeof(p));
    f = sceIoOpen(p, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f >= 0) { sceIoWrite(f, mh_idx, mh_cnt * 4); sceIoClose(f); }
}

static void hr_md(void)
{
    int f, i, j;
    char p[140];
    p[0] = 0; fb_anade(p, hr_base, sizeof(p)); fb_anade(p, "subir/informe.md", sizeof(p));
    f = sceIoOpen(p, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f < 0) return;
    hr_bn = 0;
    hr_bs("# Informe del extractor de DATA.BIN\n\nArchivos procesados: "); hr_bd(hr_st.tot);
    hr_bs(" de "); hr_bd(mh_cnt); hr_bs(". Vacios: "); hr_bd(hr_st.vacios);
    hr_bs(". Con tipo reconocido (sin contar BIN, TXT y CERO16): "); hr_bd(hr_st.rec);
    hr_bs("\n\n| tipo | archivos | bytes |\n|---|---|---|\n");
    hr_bflush(f);
    for (i = 1; i < HR_NT; i++) {
        if (!hr_st.cnt[i]) continue;
        hr_bs("| "); hr_bs(HR_T[i]); hr_bs(" | "); hr_bd(hr_st.cnt[i]); hr_bs(" | "); hr_bd(hr_st.byt[i]); hr_bs(" |\n");
        hr_bflush(f);
    }
    hr_bs("\n## Los 10 mas grandes\n\n| num | bytes |\n|---|---|\n");
    hr_bflush(f);
    for (j = 0; j < 10; j++) {
        if (!hr_st.tops[j]) break;
        hr_bs("| "); hr_bd(hr_st.topn[j]); hr_bs(" | "); hr_bd(hr_st.tops[j]); hr_bs(" |\n");
        hr_bflush(f);
    }
    hr_bs("\nVer descifrado.md (metodo), indice.csv (indice), informe.csv (un renglon por archivo) y partes.csv (partes de los PAC).\n");
    hr_bflush(f);
    sceIoClose(f);
}

/* ---------- motor ---------- */
static void hr_ruta_sub(char *d, int max, const char *sub, const char *nom)
{
    d[0] = 0; fb_anade(d, hr_base, max); fb_anade(d, sub, max); fb_anade(d, nom, max);
}

static void hr_guardar_prog(void)
{
    char p[140];
    int f;
    if (hr_job == 3) return;
    hr_ruta_sub(p, sizeof(p), "", "progreso.bin");
    f = sceIoOpen(p, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f < 0) return;
    sceIoWrite(f, &hr_st, sizeof(hr_st));
    sceIoClose(f);
}

static void hr_cerrar_todo(void)
{
    if (hr_out >= 0) { sceIoClose(hr_out); hr_out = -1; }
    if (hr_csv >= 0) { sceIoClose(hr_csv); hr_csv = -1; }
    if (hr_pcsv >= 0) { sceIoClose(hr_pcsv); hr_pcsv = -1; }
    if (hr_fd >= 0) { sceIoClose(hr_fd); hr_fd = -1; }
    hr_fase = 0;
}

static void hr_parar(const char *m)
{
    if (hr_job) hr_guardar_prog();
    hr_cerrar_todo();
    hr_job = 0;
    hr_msg = m; hr_msg_t = 150;
}

static void hr_rangos(const char *s)
{
    int v = 0, a = -1, ok = 0;
    hr_nr = 0; hr_ri = 0; hr_rn = -1;
    for (;; s++) {
        char c = *s;
        if (c >= '0' && c <= '9') { v = v * 10 + c - '0'; ok = 1; }
        else if (c == '-') { a = v; v = 0; ok = 0; }
        else {
            if (ok && hr_nr < 16) {
                hr_rg[hr_nr][0] = a >= 0 ? a : v;
                hr_rg[hr_nr][1] = v;
                hr_nr++;
            }
            v = 0; a = -1; ok = 0;
            if (!c) break;
        }
    }
}

static void hr_mk(const char *rel)
{
    char p[140];
    hr_ruta_sub(p, sizeof(p), "", rel);
    sceIoMkdir(p, 0777);
}

/* empieza un trabajo: modo 1 informe, 2 extraer todo, 3 lista (carpeta de la herramienta hi) */
static void hr_empezar(int modo, int continuar, int hi)
{
    char p[140];
    if (hr_job) return;
    if (!mh_cnt) mods_cargar();
    if (!mh_cnt) { hr_msg = "SIN INDICE DE DATA.BIN"; hr_msg_t = 120; return; }
    hr_crc_init();
    sceIoMkdir(RUTA "Tools", 0777);
    hr_base[0] = 0; fb_anade(hr_base, HR_DIR, sizeof(hr_base)); fb_anade(hr_base, hr_h[hi].id, sizeof(hr_base)); fb_anade(hr_base, "/", sizeof(hr_base));
    hr_mk("");
    fb_anade(hr_base, "salida/", sizeof(hr_base));
    hr_mk(""); hr_mk("subir"); hr_mk("archivos");
    hr_dmk = 0;
    {   int k; char *z = (char *)&hr_st; for (k = 0; k < (int)sizeof(hr_st); k++) z[k] = 0; }
    hr_st.modo = modo == 3 ? 2 : modo;
    if (modo == 3) hr_rangos(hr_h[hi].lista);
    if (continuar && modo != 3) {
        int f;
        TlSt t;
        hr_ruta_sub(p, sizeof(p), "", "progreso.bin");
        f = sceIoOpen(p, PSP_O_RDONLY, 0777);
        if (f >= 0) {
            if (sceIoRead(f, &t, sizeof(t)) == (int)sizeof(t) && t.sig < (unsigned int)mh_cnt && t.modo >= 1 && t.modo <= 2) {
                hr_st = t; modo = (int)t.modo;
            } else continuar = 0;
            sceIoClose(f);
        } else continuar = 0;
    }
    if (modo != 3) { hr_st.modo = modo; }
    hr_job = modo;
    if (modo != 3) { hr_descifrado(); hr_indice(); }
    hr_ruta_sub(p, sizeof(p), "subir/", "informe.csv");
    hr_csv = sceIoOpen(p, continuar ? (PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND) : (PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC), 0777);
    hr_ruta_sub(p, sizeof(p), "subir/", "partes.csv");
    hr_pcsv = sceIoOpen(p, continuar ? (PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND) : (PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC), 0777);
    hr_fd = sceIoOpen("disc0:/PSP_GAME/USRDIR/DATA.BIN", PSP_O_RDONLY, 0777);
    if (hr_csv < 0 || hr_pcsv < 0 || hr_fd < 0) { hr_cerrar_todo(); hr_job = 0; hr_msg = "NO SE PUEDE ESCRIBIR O LEER"; hr_msg_t = 150; return; }
    if (!continuar) {
        hr_bn = 0; hr_bs("num,sector,sectores,bytes,util,tipo,crc32,ceros_pct,distintos,cab,cab_cruda\n"); hr_bflush(hr_csv);
        hr_bn = 0; hr_bs("num,parte,offset,tamano,magic\n"); hr_bflush(hr_pcsv);
    }
    hr_n = -1; hr_fase = 0; hr_vis = 0;
}

static int hr_siguiente(void)
{
    if (hr_job == 3) {
        while (hr_ri < hr_nr) {
            if (hr_rn < 0) hr_rn = hr_rg[hr_ri][0];
            if (hr_rn <= hr_rg[hr_ri][1]) { int n = hr_rn++; if (n < mh_cnt) return n; }
            else { hr_ri++; hr_rn = -1; }
        }
        return -1;
    }
    return hr_st.sig < (unsigned int)mh_cnt ? (int)hr_st.sig : -1;
}

static void hr_fin_archivo(void)
{
    unsigned int c = ~hr_crc, nz = 0, i, sec = (unsigned int)mh_inicio(hr_n), tam = hr_pos;
    int t = hr_tipo;
    if (hr_out >= 0) { sceIoClose(hr_out); hr_out = -1; }
    for (i = 0; i < 256; i++) if (hr_hist[i]) nz++;
    hr_bn = 0;
    hr_bd(hr_n); hr_bs(","); hr_bd(sec); hr_bs(","); hr_bd(mh_idx[hr_n] - sec); hr_bs(","); hr_bd(tam); hr_bs(",");
    hr_bd(hr_util); hr_bs(","); hr_bs(HR_T[t]); hr_bs(","); hr_bh(c, 8); hr_bs(",");
    hr_bd(tam ? hr_ceros / (tam / 100 + 1) : 0); hr_bs(","); hr_bd(nz); hr_bs(",");
    for (i = 0; i < 16; i++) hr_bh(hr_cab[i], 2);
    hr_bs(",");
    for (i = 0; i < 16; i++) hr_bh(hr_raw[i], 2);
    hr_bs("\n");
    hr_bflush(hr_csv);
    hr_st.tot++;
    hr_st.cnt[t]++; hr_st.byt[t] += tam;
    if (t == 12) hr_st.vacios++;
    if ((t >= 2 && t <= 10) || t == 13) hr_st.rec++;
    {   /* top 10 por tamano */
        int j, k;
        for (j = 0; j < 10; j++) if (tam > hr_st.tops[j]) {
            for (k = 9; k > j; k--) { hr_st.tops[k] = hr_st.tops[k - 1]; hr_st.topn[k] = hr_st.topn[k - 1]; }
            hr_st.tops[j] = tam; hr_st.topn[j] = hr_n;
            break;
        }
    }
    if (hr_job != 3) hr_st.sig = hr_n + 1;
    hr_vis++;
    if (!(hr_vis & 7)) hr_guardar_prog();
    hr_fase = 0;
}

/* la primera tanda de un archivo ya esta descifrada en fb_buf: tipo, partes de PAC y archivo de salida */
static void hr_primera(unsigned int r)
{
    unsigned int i;
    for (i = 0; i < 16; i++) hr_cab[i] = fb_buf[i];
    hr_tipo = hr_plano ? 13 : hr_tipo_de(hr_cab);
    if (hr_tipo == 10) {
        unsigned int cnt = fb_buf[0] | (fb_buf[1] << 8) | (fb_buf[2] << 16) | ((unsigned int)fb_buf[3] << 24);
        int ok = cnt >= 1 && cnt <= 255 && 4 + 8 * cnt <= r;
        for (i = 0; ok && i < cnt; i++) {
            unsigned int o = fb_buf[4 + i * 8] | (fb_buf[5 + i * 8] << 8) | (fb_buf[6 + i * 8] << 16) | ((unsigned int)fb_buf[7 + i * 8] << 24);
            if (o > hr_len) ok = 0;
        }
        for (i = 0; ok && i < cnt; i++) {
            unsigned int o = fb_buf[4 + i * 8] | (fb_buf[5 + i * 8] << 8) | (fb_buf[6 + i * 8] << 16) | ((unsigned int)fb_buf[7 + i * 8] << 24);
            unsigned int s = fb_buf[8 + i * 8] | (fb_buf[9 + i * 8] << 8) | (fb_buf[10 + i * 8] << 16) | ((unsigned int)fb_buf[11 + i * 8] << 24);
            hr_bn = 0;
            hr_bd(hr_n); hr_bs(","); hr_bd(i); hr_bs(","); hr_bd(o); hr_bs(","); hr_bd(s); hr_bs(",");
            if (o + 4 <= r) { int k; for (k = 0; k < 4; k++) hr_bh(fb_buf[o + k], 2); } else hr_bs("-");
            hr_bs("\n");
            hr_bflush(hr_pcsv);
        }
    }
    if (hr_job != 1) {
        char p[140], nom[16];
        int k;
        const char *T = HR_T[hr_tipo];
        if (!(hr_dmk & (1 << hr_tipo))) {
            char rel[40];
            rel[0] = 0; fb_anade(rel, "archivos/", sizeof(rel)); fb_anade(rel, T, sizeof(rel));
            hr_mk(rel);
            hr_dmk |= 1 << hr_tipo;
        }
        p[0] = 0; fb_anade(p, hr_base, sizeof(p)); fb_anade(p, "archivos/", sizeof(p)); fb_anade(p, T, sizeof(p)); fb_anade(p, "/", sizeof(p));
        k = 0;
        nom[k++] = '0' + hr_n / 1000 % 10; nom[k++] = '0' + hr_n / 100 % 10; nom[k++] = '0' + hr_n / 10 % 10; nom[k++] = '0' + hr_n % 10;
        nom[k] = 0;
        fb_anade(p, nom, sizeof(p)); fb_anade(p, HR_E[hr_tipo], sizeof(p));
        hr_out = sceIoOpen(p, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    }
}

static void hr_tick(void)
{
    int it;
    if (!hr_job) return;
    for (it = 0; it < 4 && hr_job; it++) {
        unsigned int pide, r, i;
        if (!hr_fase) {
            unsigned int ini, fin;
            hr_n = hr_siguiente();
            if (hr_n < 0) {                                           /* terminado */
                hr_md();
                hr_guardar_prog();
                hr_cerrar_todo();
                if (hr_job == 3) hr_msg = "LISTA EXTRAIDA"; else hr_msg = "TERMINADO: VER salida/subir";
                hr_msg_t = 300; hr_job = 0;
                return;
            }
            ini = (unsigned int)mh_inicio(hr_n); fin = mh_idx[hr_n];
            hr_ini = ini;
            hr_len = fin > ini ? (fin - ini) * 2048u : 0;
            hr_pos = 0; hr_crc = 0xFFFFFFFFu; hr_ceros = 0; hr_util = 0; hr_tipo = 12; hr_plano = 0;
            for (i = 0; i < 256; i++) hr_hist[i] = 0;
            for (i = 0; i < 16; i++) hr_cab[i] = 0;
            hr_lo = ini & 0xFFFF; if (!hr_lo) hr_lo = MH_SA;
            hr_up = (ini >> 16) & 0xFFFF; if (!hr_up) hr_up = MH_SB;
            if (!hr_len) { hr_fin_archivo(); continue; }
            sceIoLseek(hr_fd, (SceOff)ini * 2048, 0);
            hr_fase = 1;
        }
        pide = hr_len - hr_pos;
        if (pide > sizeof(fb_buf)) pide = sizeof(fb_buf);
        r = (unsigned int)sceIoRead(hr_fd, fb_buf, pide);
        if ((int)r <= 0) { hr_len = hr_pos; hr_fin_archivo(); continue; }
        r &= ~3u;
        if (hr_pos == 0) {                                          /* bytes crudos; las peliculas PSMF no estan cifradas */
            for (i = 0; i < 16; i++) hr_raw[i] = fb_buf[i];
            hr_plano = hr_raw[0] == 'P' && hr_raw[1] == 'S' && hr_raw[2] == 'M' && hr_raw[3] == 'F';
        }
        for (i = 0; !hr_plano && i + 4 <= r; i += 4) {
            unsigned int w, beta;
            w = MH_TAB[fb_buf[i]] | (MH_TAB[fb_buf[i + 1]] << 8) | (MH_TAB[fb_buf[i + 2]] << 16) | ((unsigned int)MH_TAB[fb_buf[i + 3]] << 24);
            hr_lo = hr_lo * MH_SA % MH_MA;
            hr_up = hr_up * MH_SB % MH_MB;
            beta = hr_lo + (hr_up << 16);
            w ^= beta;
            fb_buf[i] = (unsigned char)w; fb_buf[i + 1] = (unsigned char)(w >> 8);
            fb_buf[i + 2] = (unsigned char)(w >> 16); fb_buf[i + 3] = (unsigned char)(w >> 24);
        }
        if (hr_pos == 0) hr_primera(r);
        {
            unsigned int c = hr_crc, z = 0, u = hr_util;
            for (i = 0; i < r; i++) {
                unsigned char b = fb_buf[i];
                c = hr_crct[(c ^ b) & 255] ^ (c >> 8);
                hr_hist[b]++;
                if (!b) z++; else u = hr_pos + i + 1;
            }
            hr_crc = c; hr_ceros += z; hr_util = u;
        }
        if (hr_out >= 0) sceIoWrite(hr_out, fb_buf, r);
        hr_pos += r;
        if (hr_pos >= hr_len || r < pide) { hr_len = hr_pos; hr_fin_archivo(); }
    }
}

/* ---------- menu ---------- */
static void hr_abrir(void)
{
    hr_crear();
    hr_escanear();
    hr_cur = 0; hr_vista = 0; hr_op = 0;
    if (!mh_cnt) mods_cargar();
}
static void hr_cerrar(void) { if (hr_job) hr_parar("PAUSADO: PUEDES CONTINUAR"); }

static void hr_entrada(unsigned int nuevo)
{
    if (hr_job) {
        if (nuevo & PSP_CTRL_CROSS) hr_parar("PAUSADO: PUEDES CONTINUAR");
        return;
    }
    if (hr_vista == 0) {
        if (nuevo & PSP_CTRL_UP) { if (hr_cur > 0) hr_cur--; }
        if (nuevo & PSP_CTRL_DOWN) { if (hr_cur + 1 < hr_nh) hr_cur++; }
        if (nuevo & PSP_CTRL_CIRCLE) { hr_vista = 1; hr_op = 0; if (hr_h[hr_cur].tipo == 10) am_abre(); }
        if (nuevo & PSP_CTRL_CROSS) { hr_on = 0; }
        return;
    }
    if ((hr_h[hr_cur].tipo == 4 || hr_h[hr_cur].tipo == 5) && vs_on) { vs_entrada(nuevo); return; }
    if (hr_h[hr_cur].tipo == 8) {
        if ((nuevo & (PSP_CTRL_LEFT | PSP_CTRL_RIGHT)) && !est.en_caza) {
            dif += (nuevo & PSP_CTRL_RIGHT) ? 1 : -1;
            if (dif < 1) dif = 1; if (dif > 5) dif = 5;
            dif_guardar();
        }
        if (nuevo & PSP_CTRL_CROSS) hr_vista = 0;
        return;
    }
    if (hr_h[hr_cur].tipo == 10) { am_entrada(nuevo); return; }
    if (hr_h[hr_cur].tipo == 9) { bx_entrada(nuevo); return; }
    if (hr_h[hr_cur].tipo == 7) { pr_entrada(nuevo); return; }
    if (hr_h[hr_cur].tipo == 6) {                                   /* TIENDA GZ */
        if (nuevo & PSP_CTRL_SQUARE) go_vend = !go_vend;
        if (go_vend) {
            int s[24], n = go_vslots(s);
            if (nuevo & PSP_CTRL_UP) { if (sv_cur > 0) sv_cur--; }
            if (nuevo & PSP_CTRL_DOWN) { if (sv_cur + 1 < n) sv_cur++; }
            if (nuevo & PSP_CTRL_CIRCLE) go_vender(0);
            if (nuevo & PSP_CTRL_RTRIGGER) go_vender(1);
            if (nuevo & PSP_CTRL_CROSS) { go_vend = 0; sv_cur = 0; }
            return;
        }
        if (nuevo & PSP_CTRL_TRIANGLE) go_on = !go_on;
        if (go_on) {
            if (nuevo & PSP_CTRL_UP) { go_id--; if (go_id < 8) go_id = 0x2FF; }
            if (nuevo & PSP_CTRL_DOWN) { go_id++; if (go_id > 0x2FF) go_id = 8; }
            if (nuevo & PSP_CTRL_LTRIGGER) { go_id -= 20; if (go_id < 8) go_id += 0x2F8; }
            if (nuevo & PSP_CTRL_RTRIGGER) { go_id += 20; if (go_id > 0x2FF) go_id -= 0x2F8; }
            if (nuevo & PSP_CTRL_LEFT) { go_q -= (go_q > 10) ? 10 : 1; if (go_q < 1) go_q = 1; }
            if (nuevo & PSP_CTRL_RIGHT) { go_q += (go_q >= 10) ? 10 : 1; if (go_q > 99) go_q = 99; }
            if (nuevo & PSP_CTRL_CIRCLE) go_comprar();
        } else {
        if (nuevo & PSP_CTRL_UP) gz_cur = (gz_cur + N_ART - 1) % N_ART;
        if (nuevo & PSP_CTRL_DOWN) gz_cur = (gz_cur + 1) % N_ART;
        if (nuevo & PSP_CTRL_CIRCLE) gz_comprar(gz_cur);
        }
        if (nuevo & PSP_CTRL_CROSS) hr_vista = 0;
        return;
    }
    {
        Herr *h = &hr_h[hr_cur];
        int nop = h->tipo == 0 ? 5 : h->tipo == 1 ? 3 : h->tipo == 4 ? 5 : h->tipo == 5 ? 6 : 2;
        if (nuevo & PSP_CTRL_UP) { if (hr_op > 0) hr_op--; }
        if (nuevo & PSP_CTRL_DOWN) { if (hr_op + 1 < nop) hr_op++; }
        if (nuevo & PSP_CTRL_CROSS) { hr_vista = 0; return; }
        if (!(nuevo & PSP_CTRL_CIRCLE)) return;
        if (h->tipo == 0) {
            if (hr_op == 0) hr_empezar(1, 0, hr_cur);
            else if (hr_op == 1) hr_empezar(2, 0, hr_cur);
            else if (hr_op == 2) hr_empezar(2, 1, hr_cur);
            else if (hr_op == 3) {
                if (!mh_cnt) mods_cargar();
                hr_crc_init();
                hr_base[0] = 0; fb_anade(hr_base, HR_DIR "extractor/salida/", sizeof(hr_base));
                sceIoMkdir(HR_DIR "extractor/salida", 0777); sceIoMkdir(HR_DIR "extractor/salida/subir", 0777);
                hr_descifrado(); hr_indice();
                hr_msg = "INDICE Y METODO GUARDADOS"; hr_msg_t = 150;
            } else hr_vista = 0;
        } else if (h->tipo == 1) {
            if (hr_op == 0) { est.grabar = !est.grabar; hr_msg = est.grabar ? "GRABANDO" : "GRABACION GUARDADA"; hr_msg_t = 90; }
            else if (hr_op == 1) { hr_marca++; hr_msg = "MARCA PUESTA"; hr_msg_t = 60; }
            else hr_vista = 0;
        } else if (h->tipo == 2) {
            if (hr_op == 0) hr_empezar(3, 0, hr_cur);
            else hr_vista = 0;
        } else if (h->tipo == 4) {
            if (hr_op == 0) { vd_pedir = 1; hr_on = 0; }
            else if (hr_op == 1) { vd_serie = 6; vd_serie_t = 60; hr_on = 0; }
            else if (hr_op == 2) { vs_on = 1; vs_vista = 1; }
            else if (hr_op == 3) { vd_have = 0; hr_msg = "EL PROXIMO VOLCADO SERA COMPLETO"; hr_msg_t = 90; }
            else hr_vista = 0;
        } else if (h->tipo == 5) {
            if (hr_op == 0) { vs_on = 1; vs_vista = 5; fa_abre(); }
            else if (hr_op == 1) { vs_on = 1; vs_vista = 4; }
            else if (hr_op == 2) { fa_init(); if (!fa_ini) fa_prop_lee(); fa_prop_cambia(); hr_msg = fa_prop ? "ON: REINICIA EL JUEGO Y ABRE LA FORJA" : "OFF: SE APLICA AL REINICIAR"; hr_msg_t = 120; }
            else if (hr_op == 3) { fa_init(); if (fa_ini) { fa_exporta(); hr_msg = "EXPORTADO: datos/armas_base.txt"; } else hr_msg = "ENTRA A LA PARTIDA PRIMERO"; hr_msg_t = 120; }
            else if (hr_op == 4) { if (fa_reub) { fa_armas_carga(); if (hr_msg_t <= 0) { hr_msg = "NO HAY ARMAS NUEVAS"; hr_msg_t = 90; } } else { hr_msg = "ACTIVA ARMAS PROPIAS Y REINICIA"; hr_msg_t = 120; } }
            else hr_vista = 0;
        } else hr_vista = 0;
    }
}

static void hr_mb(char *t, unsigned int b)
{
    int n = 0, k;
    char r[12];
    unsigned int v = b >> 20;
    if (!v) v = 0;
    k = 0; if (!v) r[k++] = '0';
    while (v) { r[k++] = '0' + v % 10; v /= 10; }
    while (k) t[n++] = r[--k];
    t[n++] = ' '; t[n++] = 'M'; t[n++] = 'B'; t[n] = 0;
}

static void tools_ui(Lienzo *l)
{
    int i;
    fondo_pagina(l);
    rect(l, 40, 18, 400, 3, RGB(255,200,70));
    centrado(l, 26, "TOOLS", 2, RGB(255,200,70));
    if (hr_job) {
        char t[20];
        unsigned int hechos = hr_job == 3 ? hr_vis : hr_st.sig;
        unsigned int total = hr_job == 3 ? 1 : (unsigned int)mh_cnt;
        int w;
        texto(l, 52, 56, hr_job == 1 ? "INFORME COMPLETO (SIN GUARDAR ARCHIVOS)" : hr_job == 2 ? "EXTRAYENDO TODO + INFORME" : "EXTRAYENDO LISTA", 1, RGB(255,200,70));
        par(l, 52, 78, "ARCHIVO ", hr_n < 0 ? 0 : hr_n, "");
        texto(l, 200, 78, HR_T[hr_tipo], 1, RGB(255,215,120));
        hr_mb(t, hr_pos); texto(l, 280, 78, t, 1, RGB(150,200,150));
        if (hr_job != 3) {
            w = (int)(hechos * 360u / (total ? total : 1u));
            par(l, 52, 100, "HECHOS ", hechos, "");
            par(l, 200, 100, "DE ", total, "");
            rect(l, 60, 130, 360, 10, RGB(50,42,46));
            rect(l, 60, 130, w > 360 ? 360 : w, 10, RGB(110,230,110));
        } else {
            par(l, 52, 100, "HECHOS ", hechos, "");
        }
        par(l, 52, 156, "RECONOCIDOS ", hr_st.rec, "");
        par(l, 200, 156, "CERO16 ", hr_st.vacios, "");
        centrado(l, 228, "CRUZ: PAUSAR Y GUARDAR PROGRESO", 1, RGB(200,190,175));
        return;
    }
    if (hr_vista == 0) {
        texto(l, 52, 44, "ELIGE UNA HERRAMIENTA (CARPETA Tools/)", 1, RGB(255,170,100));
        for (i = 0; i < hr_nh && i < 9; i++) {
            int y = 62 + i * 16, sel = i == hr_cur;
            if (sel) { rect(l, 50, y - 3, 380, 14, RGB(90,38,20)); rect(l, 50, y - 3, 4, 14, RGB(255,200,70)); }
            texto(l, 60, y, hr_h[i].nom, 1, sel ? RGB(255,255,255) : RGB(190,180,165));
        }
        if (hr_cur < hr_nh) texto(l, 52, 214, hr_h[hr_cur].desc, 1, RGB(150,200,150));
        if (hr_msg_t > 0) { centrado(l, 196, hr_msg, 1, RGB(255,255,255)); hr_msg_t--; }
        centrado(l, 240, "CIRCULO ABRIR  CRUZ CERRAR", 1, RGB(200,190,175));
        return;
    }
    if (hr_h[hr_cur].tipo == 8) {
        int i;
        texto(l, 52, 36, "DIFICULTAD", 1, RGB(255,200,70));
        centrado(l, 56, DIF_NOM[dif - 1], 3, RGB(255,120 + 20 * (5 - dif), 60));
        par(l, 52, 92, "VIDA DEL MONSTRUO: ", DIF_HP[dif - 1], " %");
        par(l, 52, 104, "DANO QUE RECIBES: ", DIF_DANO[dif - 1], " %");
        par(l, 52, 116, "GZ GANADOS: ", DIF_GZ[dif - 1], " %");
        for (i = 0; i < 5; i++) { texto(l, 52 + i * 78, 142, DIF_NOM[i], 1, i == dif - 1 ? RGB(255,255,255) : RGB(150,150,160)); par(l, 52 + i * 78, 154, "CAZAS ", dif_c[i], ""); }
        texto(l, 52, 190, est.en_caza ? "NO SE PUEDE CAMBIAR EN MISION" : "IZQUIERDA / DERECHA: CAMBIAR", 1, RGB(150,200,150));
        centrado(l, 240, "CRUZ ATRAS", 1, RGB(200,190,175));
        return;
    }
    if (hr_h[hr_cur].tipo == 10) { am_ui(l); return; }
    if (hr_h[hr_cur].tipo == 9) { bx_ui(l); return; }
    if (hr_h[hr_cur].tipo == 7) { pr_ui(l); return; }
    if (hr_h[hr_cur].tipo == 6 && go_vend) {
        int s[24], n = go_vslots(s), i, top;
        char t[16], nm[48];
        texto(l, 52, 36, "VENDER MATERIALES", 1, RGB(255,200,70));
        par(l, 52, 48, "TUS GZ ", gz, "");
        if (sv_cur >= n) sv_cur = n > 0 ? n - 1 : 0;
        top = sv_cur < 4 ? 0 : sv_cur - 4;
        if (n == 0) texto(l, 60, 90, "NO LLEVAS NADA QUE SE PUEDA VENDER", 1, RGB(200,190,175));
        for (i = 0; i < 9 && top + i < n; i++) {
            int k = s[top + i], y = 66 + i * 14, id = go_vid(k);
            if (top + i == sv_cur) rect(l, 50, y - 3, 380, 13, RGB(90,38,20));
            obj_nombre(id, nm, 40);
            texto(l, 60, y, nm, 1, top + i == sv_cur ? RGB(255,255,255) : RGB(200,190,175));
            vd_dec(t, (unsigned int)go_vn(k)); texto(l, 230, y, "X", 1, RGB(150,150,160)); texto(l, 242, y, t, 1, RGB(200,190,175));
            vd_dec(t, (unsigned int)go_vende(id, nm)); texto(l, 330, y, t, 1, RGB(255,215,90)); texto(l, 372, y, "GZ", 1, RGB(255,215,90));
        }
        if (hr_msg_t > 0) { centrado(l, 204, hr_msg, 1, RGB(255,255,255)); hr_msg_t--; }
        texto(l, 52, 222, "PRECIO POR UNIDAD. SOLO FUERA DE MISION", 1, RGB(150,200,150));
        centrado(l, 240, "CIRCULO VENDER 1  R VENDER TODO  CRUZ ATRAS", 1, RGB(200,190,175));
        return;
    }
    if (hr_h[hr_cur].tipo == 6 && go_on) {
        int i;
        char t[16], nm[44];
        texto(l, 52, 36, "CATALOGO DE OBJETOS", 1, RGB(255,200,70));
        par(l, 52, 48, "TUS GZ ", gz, "");
        for (i = -3; i <= 3; i++) {
            int id = go_id + i, y = 100 + (i + 3) * 14;
            if (id < 8 || id > 0x2FF) continue;
            if (i == 0) rect(l, 50, y - 3, 380, 13, RGB(90,38,20));
            if (!obj_nombre(id, nm, 40)) { nm[0] = '?'; nm[1] = '?'; nm[2] = '?'; nm[3] = 0; }
            vd_dec(t, (unsigned int)id); texto(l, 56, y, t, 1, RGB(150,150,160));
            texto(l, 92, y, nm, 1, i == 0 ? RGB(255,255,255) : RGB(200,190,175));
            if (i == 0) { vd_dec(t, (unsigned int)go_precio(id)); texto(l, 330, y, t, 1, RGB(255,215,90)); texto(l, 372, y, "GZ", 1, RGB(255,215,90)); }
        }
        par(l, 52, 60, "CANTIDAD ", go_q, "");
        par(l, 52, 72, "TOTAL ", go_precio(go_id) * go_q, " GZ");
        if (hr_msg_t > 0) { centrado(l, 204, hr_msg, 1, RGB(255,255,255)); hr_msg_t--; }
        texto(l, 52, 222, "L/R SALTA 20  IZQ/DER CANTIDAD  TRIANGULO LISTA  CUADRADO VENDER", 1, RGB(150,200,150));
        centrado(l, 240, "CIRCULO COMPRAR  CRUZ ATRAS", 1, RGB(200,190,175));
        return;
    }
    if (hr_h[hr_cur].tipo == 6) {
        int top = gz_cur < 4 ? 0 : gz_cur > N_ART - 5 ? N_ART - 9 : gz_cur - 4, i;
        char t[16];
        texto(l, 52, 36, "TIENDA GZ", 1, RGB(255,200,70));
        par(l, 52, 48, "TUS GZ ", gz, "");
        for (i = 0; i < 9; i++) {
            int n = top + i, y = 66 + i * 14;
            if (n >= N_ART) break;
            if (n == gz_cur) rect(l, 50, y - 3, 380, 13, RGB(90,38,20));
            texto(l, 60, y, ARTICULOS[n].nombre, 1, n == gz_cur ? RGB(255,255,255) : RGB(200,190,175));
            vd_dec(t, (unsigned int)gz_precio(n)); texto(l, 250, y, t, 1, RGB(255,215,90)); texto(l, 290, y, "GZ", 1, RGB(255,215,90));
        }
        if (hr_msg_t > 0) { centrado(l, 204, hr_msg, 1, RGB(255,255,255)); hr_msg_t--; }
        texto(l, 52, 222, "SE GANAN CAZANDO. CUADRADO: VENDER MATERIALES", 1, RGB(150,200,150));
        centrado(l, 240, "CIRCULO COMPRAR  CRUZ ATRAS", 1, RGB(200,190,175));
        return;
    }
    {
        Herr *h = &hr_h[hr_cur];
        static const char *OPE[5] = { "INFORME COMPLETO (SIN GUARDAR ARCHIVOS)", "EXTRAER TODO + INFORME", "CONTINUAR LO PENDIENTE", "SOLO INDICE Y METODO", "ATRAS" };
        static const char *OPG[3] = { "INICIAR / PARAR GRABACION", "PONER MARCA EN LA GRABACION", "ATRAS" };
        static const char *OPL[2] = { "EXTRAER LA LISTA", "ATRAS" };
        static const char *OPI[1] = { "ATRAS" };
        static const char *OPV[5] = { "VOLCADO AHORA (CIERRA EL MENU)", "SERIE: 6 VOLCADOS CADA 5 SEG", "BUSCADOR / TRUCOS (CHEAT ENGINE)", "REINICIAR CADENA (PROXIMO COMPLETO)", "ATRAS" };
        static const char *OPF[6] = { "EDITAR ARMA (VISTA PREVIA)", "NOMBRE, ATAQUE MOSTRADO, MULTIPLICADOR", "", "EXPORTAR TABLAS PARA EL HTML", "RECARGAR ARMAS DE datos/armas", "ATRAS" };
        OPF[2] = fa_reub ? "ARMAS PROPIAS: ACTIVAS" : fa_prop ? "ARMAS PROPIAS: ON (REINICIA EL JUEGO)" : "ARMAS PROPIAS: APAGADAS";
        const char **op = h->tipo == 0 ? OPE : h->tipo == 1 ? OPG : h->tipo == 2 ? OPL : h->tipo == 4 ? OPV : h->tipo == 5 ? OPF : OPI;
        int nop = h->tipo == 0 ? 5 : h->tipo == 1 ? 3 : h->tipo == 2 ? 2 : h->tipo == 4 ? 5 : h->tipo == 5 ? 6 : 1;
        if ((h->tipo == 4 || h->tipo == 5) && vs_on) { vs_ui(l); return; }
        texto(l, 52, 40, h->nom, 1, RGB(255,200,70));
        texto(l, 52, 54, h->desc, 1, RGB(150,200,150));
        if (h->tipo == 2) texto(l, 52, 68, h->lista, 1, RGB(255,215,120));
        if (h->tipo == 1) {
            par(l, 52, 68, est.grabar ? "GRABANDO  KB " : "PARADA  KB ", est.grab_kb, "");
        }
        if (h->tipo == 4) {
            par(l, 52, 68, vd_have ? "SIGUIENTE VOLCADO: v" : "SIGUIENTE (COMPLETO): v", vd_num + 1, "");
            texto(l, 52, 82, "ATAJO: L+R+TRIANGULO (MENU CERRADO)", 1, RGB(255,170,100));
        }
        if (h->tipo == 0) {
            par(l, 52, 68, "ARCHIVOS EN DATA.BIN ", mh_cnt, "");
            texto(l, 52, 82, "SALIDA: Tools/extractor/salida/subir", 1, RGB(255,170,100));
        }
        for (i = 0; i < nop; i++) {
            int y = 104 + i * 18;
            if (i == hr_op) rect(l, 50, y - 3, 380, 15, RGB(90,38,20));
            texto(l, 60, y, op[i], 1, i == hr_op ? RGB(255,255,255) : RGB(200,190,175));
        }
        if (hr_msg_t > 0) { centrado(l, 214, hr_msg, 1, RGB(255,255,255)); hr_msg_t--; }
        centrado(l, 240, "CIRCULO ELEGIR  CRUZ ATRAS", 1, RGB(200,190,175));
    }
}

#endif


/* ---------- paginas nuevas del menu: ARMERIA (10), TIENDA GZ (11), DIFICULTAD (12), HERRAMIENTAS (13) ---------- */
static void elem_cicla(void);
static const char *const NP_FILA[5][5] = {
    { "ABRIR LA ARMERIA", "CAMBIAR ELEMENTO DEL ARMA" },
    { "ABRIR LA TIENDA GZ", "CATALOGO DE TODOS LOS OBJETOS", "ARMAS PROPIAS (180 ARMAS)" },
    { 0 },
    { "EXPLORADOR DE ARCHIVOS", "GRABADORA (REC)", "TODAS LAS HERRAMIENTAS" },
    { "ELEMENTO", "CREAR RUNA", "FORJAR RUNA EN EL ARMA", "EXTRAER ELEMENTO DEL ARMA" } };
static const char *const NP_DESC[5][5] = {
    { "ELIGE, EDITA, COMPRA Y EQUIPA ARMAS", "CICLA EL ELEMENTO DEL ARMA EQUIPADA" },
    { "OBJETOS CON GZ", "COMPRA CUALQUIER OBJETO DEL JUEGO", "COMPRA Y EQUIPA ARMAS CON GZ" },
    { 0 },
    { "NAVEGA POR LOS ARCHIVOS. SELECT CIERRA", "ACTIVA O DETIENE LA GRABADORA", "EXTRACTOR, VOLCADOR Y BAUL DE PRUEBA" },
    { "IZQ/DER ELIGE EL ELEMENTO DE LA RUNA", "300 GZ + 5 MATERIALES DE ESE ELEMENTO", "USA 1 RUNA. SOLO ARMAS PROPIAS", "200 GZ: QUITA EL ELEMENTO Y DA SU RUNA" } };

static void nuevas_tab(Lienzo *l, Estado *e, int onda)
{
    int p = e->pestana, i, n = FILAS[p], c = e->cursor;
    char t[48], *q;
    for (i = 0; i < n; i++) {
        int y = 81 + i * 17, sel = i == c;
        unsigned int col = sel ? RGB(255,240,200) : RGB(180,140,120);
        if (p == 12) {
            int cur = dif == i + 1;
            texto(l, 78, y, DIF_NOM[i], 1, cur ? RGB(120,230,120) : col);
            q = t; *q++ = 'V'; q = numero(q, DIF_HP[i]); *q++ = '%'; *q++ = ' ';
            *q++ = 'D'; q = numero(q, DIF_DANO[i]); *q++ = '%'; *q++ = ' ';
            *q++ = 'G'; q = numero(q, DIF_GZ[i]); *q = 0;
            texto(l, 160, y, t, 1, sel ? RGB(235,200,170) : RGB(140,105,90));
            if (cur) texto(l, 412 - 6 * 6, y, "ACTUAL", 1, RGB(120,230,120));
            else { q = t; q = numero(q, dif_c[i]); *q++ = ' '; *q++ = 'C'; *q = 0; texto(l, 412 - largo(t) * 6, y, t, 1, RGB(120,95,85)); }
        } else {
            const char *v = "CIRCULO";
            static const char *const EN2[6] = { "", "FUEGO", "AGUA", "TRUENO", "DRAGON", "HIELO" };
            texto(l, 78, y, NP_FILA[p - 10][i], 1, col);
            if (p == 14 && i == 0) v = EN2[fg_el];
            if (p == 13 && i == 1) v = e->grabar ? "ACTIVA" : "NO";
            texto(l, 412 - largo(v) * 6, y, v, 1, p == 13 && i == 1 && e->grabar ? RGB(255,90,70) : col);
        }
    }
    if (p == 10) {                                  /* arma viva equipada */
        int tp = *(volatile unsigned char *)(FA_EQ - 1), id = *(volatile unsigned short *)FA_EQ, j, el = 0, pr = 0;
        ArmaViva *a;
        for (j = 0; j < fa_n; j++) if (fa_e[j].prop && fa_e[j].tipo == tp && fa_e[j].id == id) { pr = 1; el = fa_e[j].et; }
        a = pr ? va_busca(tp, id, 0) : 0;
        if (!pr) texto(l, 78, 124, "LLEVAS UN ARMA DEL JUEGO: NO ES VIVA", 1, RGB(140,105,90));
        else {
            int nv = a ? a->nv : 0, xp = a ? a->xp : 0, ne = a && el > 0 && el < 8 ? a->en[el] : 0, ex = a && el > 0 && el < 8 ? a->ex[el] : 0;
            texto(l, 78, 124, "ARMA VIVA", 1, RGB(255,200,70));
            par(l, 150, 124, "NV ", nv, nv >= VA_NV ? " MAX" : "");
            if (nv < VA_NV) { rect(l, 78, 136, 160, 5, RGB(50,22,16)); rect(l, 78, 136, xp * 160 / va_necesita(nv), 5, RGB(210,80,30)); }
            if (el > 0 && el < 8) { par(l, 252, 124, "ELEMENTO NV ", ne, ne >= VA_NE ? " MAX" : ""); if (ne < VA_NE) { rect(l, 252, 136, 150, 5, RGB(50,22,16)); rect(l, 252, 136, ex * 150 / va_necesita_e(ne), 5, RGB(80,160,230)); } }
            else texto(l, 252, 124, "SIN ELEMENTO", 1, RGB(140,105,90));
        }
    }
    if (p == 14) {
        static const char *const EN[6] = { "", "FUEGO", "AGUA", "TRUENO", "DRAGON", "HIELO" };
        static int mc = 0, mel = 0, mt = 0;
        int j;
        if (!fg_ok) fg_cargar();
        if (mel != fg_el || ++mt >= 30) { mel = fg_el; mt = 0; mc = fg_mats(fg_el, 0); }
        for (j = 1; j <= 5; j++) { par(l, 78 + (j - 1) * 66, 150, "", fg_rn[j], ""); texto(l, 96 + (j - 1) * 66 - (fg_rn[j] > 9 ? 0 : 6), 150, EN[j], 1, j == fg_el ? RGB(255,200,70) : RGB(140,105,90)); }
        texto(l, 78, 166, "RUNAS", 1, RGB(165,125,110));
        par(l, 78, 182, "MATERIALES DE ", fg_el, "");
        texto(l, 78 + 14 * 6, 182, EN[fg_el], 1, RGB(255,200,70));
        par(l, 250, 182, "TIENES ", mc, " DE 5");
    }
    icono(l, 224, 150, p == 10 ? I_ESPADA : p == 11 ? I_VIDA : p == 12 ? I_LLAMA : I_REINICIO, 3, RGB(48 + onda * 3,34 + onda,28));
    if (p == 11) { texto(l, 78, 184, "TUS GZ: ", 1, RGB(165,125,110)); q = numero(t, gz); *q = 0; texto(l, 126, 184, t, 1, RGB(255,215,80)); }
    if (p == 12) {
        centrado(l, 190, e->en_caza ? "SOLO SE CAMBIA FUERA DE MISION" : "V VIDA  D DANO  G GZ GANADOS  C CAZAS HECHAS", 1, e->en_caza ? RGB(255,110,90) : RGB(160,120,100));
        centrado(l, 205, "MAS DIFICIL: MAS RECOMPENSA", 1, RGB(200,150,120));
    } else if (NP_DESC[p - 10][c])
        centrado(l, p == 14 ? 222 : 205, NP_DESC[p - 10][c], 1, RGB(235,200,170));
}

static void abrir_herr(int tipo, int catalogo)
{
    int k;
    hr_on = 1; hr_abrir();
    for (k = 0; k < hr_nh; k++) if (hr_h[k].tipo == tipo) break;
    if (k >= hr_nh) return;
    hr_cur = k; hr_vista = 1; hr_op = 0;
    if (tipo == 10) am_abre();
    if (tipo == 6) go_on = catalogo;
    hr_desde_menu = 1;
}

static void nuevas_entrada(unsigned int nuevo, int p, int c)
{
    if (p == 12) {
        if (est.en_caza) return;
        if (nuevo & PSP_CTRL_CIRCLE) dif = c + 1;
        else dif += (nuevo & PSP_CTRL_RIGHT) ? 1 : -1;
        if (dif < 1) dif = 1;
        if (dif > 5) dif = 5;
        dif_guardar();
        return;
    }
    if (p == 14) {
        if (c == 0 && (nuevo & (PSP_CTRL_LEFT | PSP_CTRL_RIGHT | PSP_CTRL_CIRCLE))) {
            fg_el += (nuevo & PSP_CTRL_LEFT) ? -1 : 1;
            if (fg_el < 1) fg_el = 5;
            if (fg_el > 5) fg_el = 1;
        } else if (c > 0 && (nuevo & PSP_CTRL_CIRCLE)) fg_hacer(c);
        return;
    }
    if (!(nuevo & PSP_CTRL_CIRCLE)) return;
    if (p == 10) { if (c == 0) abrir_herr(10, 0); else elem_cicla(); }
    else if (p == 11) { if (c == 2) abrir_herr(7, 0); else abrir_herr(6, c); }
    else if (p == 13) {
        if (c == 0) { fb_on = 1; fb_abrir(); }
        else if (c == 1) { est.grabar = !est.grabar; if (!est.grabar) msg_t = 0; }
        else { hr_on = 1; hr_abrir(); hr_desde_menu = 2; }          /* la lista de herramientas: CRUZ la cierra y vuelve al menu */
    }
}


/* ---------- selector de dificultad al empezar una caza ---------- */
static int dsel = 0, dsel_c = 0;
static void dsel_ui(Lienzo *l)
{
    int i;
    char t[48], *q;
    fondo_pagina(l);
    centrado(l, 30, "ELIGE LA DIFICULTAD", 2, RGB(255,200,70));
    for (i = 0; i < 5; i++) {
        int y = 66 + i * 24, sel = i == dsel_c;
        if (sel) { rect(l, 60, y - 5, 360, 20, RGB(90,38,20)); rect(l, 60, y - 5, 3, 20, RGB(255,200,70)); }
        texto(l, 74, y, DIF_NOM[i], 1, sel ? RGB(255,240,200) : RGB(180,140,120));
        q = t; *q++ = 'V'; q = numero(q, DIF_HP[i]); *q++ = '%'; *q++ = ' ';
        *q++ = 'D'; q = numero(q, DIF_DANO[i]); *q++ = '%'; *q++ = ' ';
        *q++ = 'G'; q = numero(q, DIF_GZ[i]); *q++ = '%'; *q = 0;
        texto(l, 410 - largo(t) * 6, y, t, 1, sel ? RGB(235,200,170) : RGB(140,105,90));
    }
    centrado(l, 200, "V VIDA  D DANO RECIBIDO  G GZ GANADOS", 1, RGB(160,120,100));
    centrado(l, 222, "CIRCULO ELEGIR   CRUZ MANTENER LA ACTUAL", 1, RGB(235,200,170));
}
static void dsel_entrada(unsigned int nuevo)
{
    if (nuevo & PSP_CTRL_UP) dsel_c = (dsel_c + 4) % 5;
    else if (nuevo & PSP_CTRL_DOWN) dsel_c = (dsel_c + 1) % 5;
    else if (nuevo & PSP_CTRL_CIRCLE) { dif = dsel_c + 1; dif_guardar(); dsel = 0; }
    else if (nuevo & PSP_CTRL_CROSS) dsel = 0;
}
