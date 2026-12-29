#include <pspkernel.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <pspge.h>
#include "hud.h"
#include "enlace.h"

PSP_MODULE_INFO("MHP3HUD", PSP_MODULE_USER, 1, 0);

/* direcciones de NPJB40001 tomadas del mod de cheats */
#define TABLA_MONSTRUOS 0x0A1B0AE0
#define TABLA_NOMBRES   0x08A4070C
#define LOCK_ACTIVO     (*(volatile unsigned char *)0x0B104000)
#define LOCK_INDICE     (*(volatile unsigned char *)0x0B104001)

#define NID_PEEK  0x3A622550
#define NID_READ  0x1F803938
#define NID_FRAME 0x289D82FE

static Estado est;
static unsigned int monstruo = 0, ultimo = 0;
static unsigned int atrapado = 0;     /* monstruo ya capturado */
static int cuadros_pelea = 0;
static int suma = 0, msg_t = 0;
static unsigned int t_golpe = 0;
static const char *msg = 0;

#define RUTA "ms0:/PSP/PLUGINS/mhp3hud/"
#include "reemplazo.h"
#include "mods.h"
#include "io.h"
#include "archivos.h"
#include "taller.h"
#include "tools.h"

static void guardar_ajustes(void)
{
    unsigned char a[16] = { est.ver_barra, est.ver_dano, est.ver_combo, est.abajo, est.recoger,
                            est.gremio, est.zona, est.rapida, est.mod[0], est.mod[1], est.mod[2], est.mod[3], est.mod[4],
                            est.mod[5], est.mod[6], est.mod[7] };
    int f = sceIoOpen(RUTA "datos/" "ajustes.bin", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f >= 0) { sceIoWrite(f, a, 16); sceIoClose(f); }
}

static void cargar_ajustes(void)
{
    unsigned char a[16] = { 1, 1, 1, 0, 1, 0, 1, 1, 0, 0, 0, 0, 0 };
    int f = sceIoOpen(RUTA "datos/" "ajustes.bin", PSP_O_RDONLY, 0777);
    if (f >= 0) { sceIoRead(f, a, 16); sceIoClose(f); }
    est.ver_barra = a[0]; est.ver_dano = a[1]; est.ver_combo = a[2];
    est.abajo = a[3]; est.recoger = a[4];
    est.gremio = a[5] % 9; est.zona = a[6] % 3;
    est.rapida = a[7] != 0;
    est.mod[0] = a[8] % 3; est.mod[1] = a[9] & 3;
    est.mod[2] = a[10] != 0; est.mod[3] = a[11] != 0; est.mod[4] = a[12] != 0;
    est.mod[5] = a[13] & 1; est.mod[6] = a[14] % 5; est.mod[7] = a[15] & 7;
    est.prueba = 20; est.alfa = 1;                       /* por defecto: nivel de prueba 20 y alfa al 45% */
}

static int valido(unsigned int a) { return a >= 0x08800000 && a < 0x0BFFF000 && !(a & 3); }
static int leer16(unsigned int a) { return *(volatile short *)a; }

static int es_grande(unsigned int m) { return valido(m) && leer16(m + 0x288) > 400; }

/* monstruo valido para mostrar (grande o pequeno) en mi zona */
static int objetivo_ok(unsigned int m)
{
    int hp;
    if (!valido(m) || m == atrapado) return 0;
    if (*(volatile unsigned char *)(m + 0xD6) != *(volatile unsigned char *)0x096499A6) return 0;
    hp = leer16(m + 0x246);
    return hp > 0 && hp <= leer16(m + 0x288) && leer16(m + 0x288) > 0;
}

static int lista_objetivos(int *idx)
{
    volatile unsigned int *t = (volatile unsigned int *)TABLA_MONSTRUOS;
    int i, n = 0;
    for (i = 0; i < 6; i++) if (objetivo_ok(t[i])) idx[n++] = i;
    return n;
}

/* con el truco Lock-On: el objetivo fijado. Sin el: el monstruo grande de mi zona */
static unsigned int buscar_monstruo(void)
{
    volatile unsigned int *t = (volatile unsigned int *)TABLA_MONSTRUOS;
    unsigned int m, libre = 0;
    unsigned char zona;
    int i;

    if (est.en_caza && LOCK_ACTIVO == 1 && LOCK_INDICE < 6 && objetivo_ok(t[LOCK_INDICE])) return t[LOCK_INDICE];
    if (!est.en_caza) return 0;
    zona = *(volatile unsigned char *)0x096499A6;
    for (i = 0; i < 6; i++) {
        m = t[i];
        if (!es_grande(m) || m == atrapado || *(volatile unsigned char *)(m + 0xD6) != zona) continue;
        if (leer16(m + 0x246) > leer16(m + 0x288)) continue;
        if (m == ultimo) return m;                  /* seguir con el mismo */
        if (!libre && leer16(m + 0x246) > 0) libre = m;
    }
    return libre;
}

static const char *nombre_de(unsigned int m)
{
    unsigned int id = *(volatile unsigned char *)(m + 0x62);
    unsigned int off = *(volatile unsigned int *)(TABLA_NOMBRES + (id + 0x17E) * 4 + 4);
    if (off == 0 || off >= 0x100000) return "MONSTRUO";
    return (const char *)(TABLA_NOMBRES + off);
}

/* copia los datos del monstruo para investigar la captura */
/* bolsa: 24 ranuras de (id, cantidad) */
#define BOLSA_ID(k)   (*(volatile unsigned short *)(0x09FAF7FE + (k) * 4))
#define BOLSA_N(k)    (*(volatile unsigned short *)(0x09FAF800 + (k) * 4))
#define DINERO        (*(volatile int *)0x09FAC8D4)
static void suma_s(int k, int n);
static void sube_max(int k, int v);
static void revisar_logros(void);

/* no se escribe nada si la memoria no tiene forma de bolsa */
static int bolsa_valida(void)
{
    int k;
    for (k = 0; k < 24; k++)
        if (BOLSA_ID(k) > 0x300 || BOLSA_N(k) > 99) return 0;
    return DINERO >= 0 && DINERO <= 9999999;
}

static int ranura_de(int id)
{
    int k;
    for (k = 0; k < 24; k++)
        if (BOLSA_ID(k) == id && BOLSA_N(k)) return k;
    return -1;
}

/* BOTIN DE LA MISION: objetos que entraron a la bolsa durante la caceria (se muestra al terminar) */
static short bt_ini[0x400], bt_ult[0x400];
static int bt_act = 0, bt_t = 0, bt_n = 0, bt_id[6], bt_c[6], bt_f = 0, bt_off = 0;
static void bt_lee(short *d)
{
    int k;
    for (k = 0; k < 0x400; k++) d[k] = 0;
    for (k = 0; k < 24; k++) { int id = BOLSA_ID(k); if (id > 0 && id < 0x400) d[id] += (short)BOLSA_N(k); }
}
static void botin_tick(void)
{
    if (est.en_caza && bolsa_valida()) {
        bt_off = 0;
        if (!bt_act) { bt_lee(bt_ini); bt_lee(bt_ult); bt_act = 1; bt_f = 0; bt_t = 0; }
        else if (++bt_f >= 10) { bt_f = 0; bt_lee(bt_ult); }
    } else if (bt_act && ++bt_off >= 90) {              /* 3 s fuera de la caceria: la mision termino */
        int k;
        bt_act = 0; bt_n = 0;
        for (k = 1; k < 0x400 && bt_n < 6; k++)
            if (bt_ult[k] > bt_ini[k]) { bt_id[bt_n] = k; bt_c[bt_n] = bt_ult[k] - bt_ini[k]; bt_n++; }
        if (bt_n) bt_t = 420;
    }
}
/* nombres de objetos del juego: cadenas UTF-8 seguidas; "Pocion" es el id 8 */
#define NOM_OBJ_8 0x08A4E88Cu
static int obj_nombre(int id, char *out, int n)
{
    const unsigned char *p = (const unsigned char *)NOM_OBJ_8;
    int k, j = 0;
    if (id < 8 || id > 0x3FF || p[0] != 'P' || p[1] != 'o' || p[2] != 'c' || p[3] != 'i') return 0;
    for (k = 8; k < id; k++) {
        int c = 0;
        while (*p && c < 48) { p++; c++; }
        if (*p) return 0;
        p++;
    }
    while (*p && j < n - 1 && j < 40) {
        unsigned char c = *p++;
        if (c >= 'a' && c <= 'z') c -= 32;
        if (c == 0xC3 && *p) {                         /* letras con tilde y enie -> sin tilde */
            unsigned char d = *p++;
            const char *m = "AAAAAAACEEEEIIIIDNOOOOO*OUUUUYTSAAAAAAACEEEEIIIIDNOOOOO/OUUUUYTY";
            if (d >= 0x80 && d <= 0xBF) c = (unsigned char)m[d - 0x80]; else continue;
        }
        if (c >= 32 && c < 127) out[j++] = (char)c;
    }
    out[j] = 0;
    return j > 0;
}
static void botin_ui(Lienzo *l)
{
    int i, k;
    if (bt_t <= 0 || est.menu) return;
    bt_t--;
    rect(l, 129, 59, 222, 16 + bt_n * 12 + 8, RGB(200,170,90));
    rect(l, 130, 60, 220, 14 + bt_n * 12 + 8, RGB(18,12,10));
    centrado(l, 64, "BOTIN DE LA MISION", 1, RGB(255,205,60));
    for (i = 0; i < bt_n; i++) {
        char t[40], *q = t;
        const char *nm = 0;
        for (k = 0; k < N_ART; k++) if (ARTICULOS[k].id == bt_id[i]) { nm = ARTICULOS[k].nombre; break; }
        char on[44];
        if (nm) { while (*nm && q < t + 26) *q++ = *nm++; }
        else if (obj_nombre(bt_id[i], on, 30)) { const char *o = on; while (*o && q < t + 26) *q++ = *o++; }
        else { const char *o = "OBJETO "; while (*o) *q++ = *o++; q = numero(q, bt_id[i]); }
        *q++ = ' '; *q++ = 'X'; q = numero(q, bt_c[i]); *q = 0;
        texto(l, 140, 80 + i * 12, t, 1, RGB(235,230,215));
    }
}

static void comprar(int n)
{
    const Articulo *a = &ARTICULOS[n];
    int k, tiene, hueco, cant, cura = a->id == 8 || a->id == 44 || a->id == 28;
    if (est.en_pelea) return;
    if (cura && est.tienda_espera) return;            /* solo lo que cura espera; lo demas se compra seguido */
    if (!est.en_caza || !bolsa_valida()) { est.tienda_msg = "NO DISPONIBLE"; return; }
    if (est.comprado[n] >= a->limite) { est.tienda_msg = "AGOTADO EN ESTA CAZA"; return; }
    k = ranura_de(a->id);
    tiene = k >= 0 ? BOLSA_N(k) : 0;
    hueco = a->pila - tiene;
    if (hueco <= 0) { est.tienda_msg = "NO PUEDES LLEVAR MAS"; return; }
    cant = hueco < a->lote ? hueco : a->lote;          /* se compra un lote (o lo que quepa) */
    if (DINERO < a->precio * cant) { est.tienda_msg = "NO TE ALCANZA EL DINERO"; return; }
    if (k >= 0) BOLSA_N(k) = BOLSA_N(k) + cant;
    else {
        for (k = 0; k < 24 && (BOLSA_ID(k) || BOLSA_N(k)); k++) ;
        if (k == 24) { est.tienda_msg = "MOCHILA LLENA"; return; }
        BOLSA_ID(k) = a->id;
        BOLSA_N(k) = cant;
    }
    DINERO = DINERO - a->precio * cant;
    suma_s(S_COMPRAS, 1);
    est.comprado[n]++;
    if (cura) est.tienda_espera = 30 * 30;             /* curas: 30 segundos de espera */
    est.tienda_msg = "COMPRADO!";
}

static void gz_comprar(int n)                    /* tienda Gz: solo fuera de la mision */
{
    const Articulo *a = &ARTICULOS[n];
    int k, tiene, hueco, cant, p;
    hr_msg_t = 90;
    if (est.en_caza || !bolsa_valida()) { hr_msg = "SOLO FUERA DE MISION"; return; }
    k = ranura_de(a->id);
    tiene = k >= 0 ? BOLSA_N(k) : 0;
    hueco = a->pila - tiene;
    if (hueco <= 0) { hr_msg = "NO PUEDES LLEVAR MAS"; return; }
    cant = hueco < a->lote ? hueco : a->lote;
    p = a->precio * cant / 20 + 1;
    if (gz < p) { hr_msg = "NO TE ALCANZAN LOS GZ"; return; }
    if (k >= 0) BOLSA_N(k) = BOLSA_N(k) + cant;
    else {
        for (k = 0; k < 24 && (BOLSA_ID(k) || BOLSA_N(k)); k++) ;
        if (k == 24) { hr_msg = "MOCHILA LLENA"; return; }
        BOLSA_ID(k) = a->id;
        BOLSA_N(k) = cant;
    }
    gz_suma(-p);
    hr_msg = "COMPRADO CON GZ!";
}

/* precio en Gz de un objeto del catalogo: datos/precios.txt ("id precio" por linea) o 150 por defecto */
static int go_precio(int id)
{
    static char b[2048]; static int ld = 0, n = 0;
    int i = 0, v;
    if (!ld) {
        int f = sceIoOpen(RUTA "datos/precios.txt", PSP_O_RDONLY, 0777);
        ld = 1;
        if (f >= 0) { n = sceIoRead(f, b, 2047); sceIoClose(f); if (n < 0) n = 0; }
    }
    while (i < n) {
        int a = 0, p = 0;
        while (i < n && b[i] >= '0' && b[i] <= '9') a = a * 10 + (b[i++] - '0');
        while (i < n && b[i] == ' ') i++;
        while (i < n && b[i] >= '0' && b[i] <= '9') p = p * 10 + (b[i++] - '0');
        while (i < n && b[i] != '\n') i++;
        i++;
        if (a == id && p > 0) return p;
    }
    v = 150;
    return v;
}
/* ---------- VENDER por Gz: carne, peces, bichos, minerales, huesos y materiales de monstruos ---------- */
static int go_vende(int id, char *nm)             /* precio de venta en Gz de 1 unidad (0 = no se vende) */
{
    int p = 0, i;
    if (id >= 39 && id <= 51) p = 15;
    else if (id >= 186 && id <= 200) p = 30;
    else if (id >= 201 && id <= 216) p = 20;
    else if (id >= 217 && id <= 234) p = 40;
    else if (id >= 235 && id <= 247) p = 25;
    else if (id >= 248 && id <= 270) p = 35;
    else if (id >= 271 && id <= 595) p = 80;
    else if (id >= 733 && id <= 767) p = 30;
    else if (id >= 702 && id <= 711) p = 120;
    if (p <= 0) return 0;
    for (i = 0; nm[i]; i++) if (nm[i + 1] == 0 && nm[i] == '+') p = p * 2;
    if (id >= 271 && id <= 595) for (i = 0; nm[i]; i++) if ((nm[i] == 'G' && nm[i + 1] == 'E' && nm[i + 2] == 'M' && nm[i + 3] == 'A') || (nm[i] == 'R' && nm[i + 1] == 'U' && nm[i + 2] == 'B' && nm[i + 3] == 'I') || (nm[i] == 'J' && nm[i + 1] == 'A' && nm[i + 2] == 'S' && nm[i + 3] == 'P')) p = 400;
    return p;
}
static int go_vid(int k) { return BOLSA_ID(k); }
static int go_vn(int k) { return BOLSA_N(k); }
static int go_vslots(int *out)                    /* ranuras de la mochila que se pueden vender */
{
    int k, n = 0;
    char nm[48];
    if (!bolsa_valida()) return 0;
    for (k = 0; k < 24; k++) {
        int id = BOLSA_ID(k);
        if (id < 8 || BOLSA_N(k) <= 0 || !obj_nombre(id, nm, sizeof(nm))) continue;
        if (go_vende(id, nm) > 0) out[n++] = k;
    }
    return n;
}
static void go_vender(int todo)
{
    int s[24], n, k, c, p;
    char nm[48];
    hr_msg_t = 90;
    if (est.en_caza) { hr_msg = "SOLO FUERA DE MISION"; return; }
    n = go_vslots(s);
    if (n <= 0) { hr_msg = "NADA QUE VENDER"; return; }
    if (sv_cur >= n) sv_cur = n - 1;
    k = s[sv_cur];
    obj_nombre(BOLSA_ID(k), nm, sizeof(nm));
    p = go_vende(BOLSA_ID(k), nm);
    c = todo ? BOLSA_N(k) : 1;
    gz_suma(p * c);
    BOLSA_N(k) = BOLSA_N(k) - c;
    if (!BOLSA_N(k)) BOLSA_ID(k) = 0;
    hr_msg = "VENDIDO!";
}
static void go_comprar(void)                      /* catalogo completo: solo fuera de la mision */
{
    char nm[44];
    int k, tiene, hueco, cant, p;
    hr_msg_t = 90;
    if (est.en_caza || !bolsa_valida()) { hr_msg = "SOLO FUERA DE MISION"; return; }
    if (!obj_nombre(go_id, nm, 40)) { hr_msg = "OBJETO NO DISPONIBLE"; return; }
    k = ranura_de(go_id);
    tiene = k >= 0 ? BOLSA_N(k) : 0;
    hueco = 99 - tiene;
    if (hueco <= 0) { hr_msg = "NO PUEDES LLEVAR MAS"; return; }
    cant = go_q < hueco ? go_q : hueco;
    p = go_precio(go_id) * cant;
    if (gz < p) { hr_msg = "NO TE ALCANZAN LOS GZ"; return; }
    if (k >= 0) BOLSA_N(k) = BOLSA_N(k) + cant;
    else {
        for (k = 0; k < 24 && (BOLSA_ID(k) || BOLSA_N(k)); k++) ;
        if (k == 24) { hr_msg = "MOCHILA LLENA"; return; }
        BOLSA_ID(k) = go_id;
        BOLSA_N(k) = cant;
    }
    gz_suma(-p);
    hr_msg = "COMPRADO CON GZ!";
}

/* ELEMENTO RAPIDO (SELECT + L): cambia el elemento del arma equipada (fuego, agua, trueno, ...) sin menus */
static void elem_cicla(void)
{
    FilaArma w; int t = *(volatile unsigned char *)(FA_EQ - 1), id = *(volatile unsigned short *)FA_EQ, i, k, mx;
    static char tx[28];
    const char *n;
    fa_init();
    i = fa_ti(t);
    if (!fa_ini || i < 0 || id < 1 || id >= fa_nf(i)) { msg = "ARMA NO COMPATIBLE"; msg_t = 90; return; }
    fa_lee(t, id, &w);
    mx = fa_mx[i][0];
    if (mx < 1) { msg = "ESTE TIPO NO USA ELEMENTO"; msg_t = 90; return; }
    w.et = w.et >= mx ? 1 : w.et + 1;
    if (w.ev < 10) w.ev = 20;
    w.st = 0; w.sv = 0;
    fa_pon(&w);
    for (k = 0; k < fa_n; k++) if (fa_e[k].tipo == t && fa_e[k].id == id) { fa_e[k].et = w.et; fa_e[k].ev = w.ev; fa_e[k].st = 0; fa_e[k].sv = 0; }
    n = fa_net(w.et, 0);
    for (k = 0; k < 20 && "ELEMENTO: "[k]; k++) tx[k] = "ELEMENTO: "[k];
    for (i = 0; n[i] && k < 27; i++) tx[k++] = n[i];
    tx[k] = 0;
    msg = tx; msg_t = 120;
}

/* ---------- FRAGUA ELEMENTAL: materiales de monstruos por elemento (se reconocen por el nombre del objeto en la mochila) ---------- */
static const char *const FG_KW[6][7] = {
    { 0 },
    { "RATHALOS", "RATHIAN", "AGNAKTOR", "QURUPECO", "AKANTOR", "PEDERNAL", "FUEGO" },
    { "LUDROTH", "NIBELSNARF", "AMATSU", "HIDRO", "AGUA", 0, 0 },
    { "ZINOGRE", "GIGGINOX", "VOLTSTONE", "RAYO", "TRUENO", 0, 0 },
    { "DEVILJHO", "ALATREON", "AKANTOR", "DRAGON", 0, 0, 0 },
    { "BARIOTH", "LAGOMBI", "UKANLOS", "HIELO", "ESCARCHA", 0, 0 } };
static int fg_contiene(const char *s, const char *k)
{
    int i, j;
    for (i = 0; s[i]; i++) { for (j = 0; k[j] && s[i + j] == k[j]; j++) ; if (!k[j]) return 1; }
    return 0;
}
static int fg_mats(int el, int consumir)          /* cuenta (o gasta 5) los materiales del elemento en la mochila */
{
    int k, n = 0, j, quedan = 5;
    char nm[48];
    if (el < 1 || el > 5 || !bolsa_valida()) return 0;
    for (k = 0; k < 24; k++) {
        int id = BOLSA_ID(k), c = BOLSA_N(k), ok = 0;
        if (id < 8 || c <= 0) continue;
        if (fg_mn > 0) {                                  /* tabla por ID (datos/materiales.txt): manda sobre los nombres */
            for (j = 0; j < fg_mn; j++) if (fg_mid[j] == id && fg_mel[j] == el) ok = 1;
            if (!ok) continue;
            n += c;
            if (consumir && quedan > 0) { int g = c < quedan ? c : quedan; BOLSA_N(k) = BOLSA_N(k) - g; if (!BOLSA_N(k)) BOLSA_ID(k) = 0; quedan -= g; }
            continue;
        }
        if (!obj_nombre(id, nm, sizeof(nm))) continue;
        if (!fg_contiene(nm, "ESCAMA") && !fg_contiene(nm, "GARRA") && !fg_contiene(nm, "COLMILLO") && !fg_contiene(nm, "PIEL") && !fg_contiene(nm, "CARAPACHO") &&
            !fg_contiene(nm, "CUERNO") && !fg_contiene(nm, "COLA") && !fg_contiene(nm, "ALA") && !fg_contiene(nm, "HUESO") && !fg_contiene(nm, "CORTEZA") && !fg_contiene(nm, "GLANDULA") &&
            !fg_contiene(nm, "CRESTA") && !fg_contiene(nm, "PICO") && !fg_contiene(nm, "SACO") && !fg_contiene(nm, "PLACA") && !fg_contiene(nm, "CABEZA") &&
            !fg_contiene(nm, "PLEURA") && !fg_contiene(nm, "PIEDRA") && !fg_contiene(nm, "GEMA") && !fg_contiene(nm, "JOYA") && !fg_contiene(nm, "PEDERNAL")) continue;   /* solo partes de monstruo */
        for (j = 0; j < 7 && FG_KW[el][j]; j++) if (fg_contiene(nm, FG_KW[el][j])) ok = 1;
        if (!ok) continue;
        n += c;
        if (consumir && quedan > 0) { int g = c < quedan ? c : quedan; BOLSA_N(k) = BOLSA_N(k) - g; if (!BOLSA_N(k)) BOLSA_ID(k) = 0; quedan -= g; }
    }
    return n;
}
static void fg_exporta_obj(void)                  /* datos/objetos.txt: "id nombre" de todos los objetos (para armar datos/materiales.txt) */
{
    int f, id;
    char nm[48];
    f = sceIoOpen(RUTA "datos/objetos.txt", PSP_O_RDONLY, 0777);
    if (f >= 0) { sceIoClose(f); return; }
    f = sceIoOpen(RUTA "datos/objetos.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f < 0) return;
    for (id = 8; id < 0x300; id++) {
        if (!obj_nombre(id, nm, sizeof(nm))) continue;
        hr_bn = 0; hr_bd((unsigned int)id); hr_bs(" "); hr_bs(nm); hr_bs("\n"); hr_bflush(f);
    }
    sceIoClose(f);
}
static void fg_hacer(int a)                       /* 1 crear runa, 2 forjar en el arma, 3 extraer del arma */
{
    int t = *(volatile unsigned char *)(FA_EQ - 1), id = *(volatile unsigned short *)FA_EQ, k, el = fg_el;
    FilaArma *w = 0;
    if (!fg_ok) fg_cargar();
    msg_t = 120;
    if (est.en_caza) { msg = "SOLO FUERA DE MISION"; return; }
    if (a == 1) {
        if (gz < 300) { msg = "FALTAN GZ (300)"; return; }
        if (fg_mats(el, 0) < 5) { msg = "FALTAN 5 MATERIALES"; return; }
        fg_mats(el, 1); gz_suma(-300); fg_rn[el]++; fg_guardar();
        msg = "RUNA CREADA!"; return;
    }
    fa_init();
    for (k = 0; k < fa_n; k++) if (fa_e[k].prop && fa_e[k].tipo == t && fa_e[k].id == id) w = &fa_e[k];
    if (!w) { msg = "EQUIPA UN ARMA PROPIA"; return; }
    if (a == 2) {
        if (fg_rn[el] < 1) { msg = "NO TIENES ESA RUNA"; return; }
        if (w->et == el) { msg = "YA TIENE ESE ELEMENTO"; return; }
        fg_rn[el]--;
        w->et = el; if (w->ev < 10) w->ev = 20; w->st = 0; w->sv = 0;
        fa_limita(w);
        fa_pon(w);
        fg_marca(t, id, w->et, w->ev); fg_guardar();
        msg = "ELEMENTO FORJADO!";
    } else {
        int e = w->et;
        if (e < 1 || e > 5) { msg = "EL ARMA NO TIENE ELEMENTO"; return; }
        if (gz < 200) { msg = "FALTAN GZ (200)"; return; }
        gz_suma(-200); fg_rn[e]++;
        w->et = 0; w->ev = 0;
        fa_pon(w);
        fg_marca(t, id, 0, 0); fg_guardar();
        msg = "ELEMENTO EXTRAIDO: RUNA GANADA";
    }
}

static void volcar(const char *ruta)
{
    int f;
    if (!ultimo) { msg = "FIJA UN OBJETIVO"; msg_t = 60; return; }
    f = sceIoOpen(ruta, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f < 0) return;
    sceIoWrite(f, (const void *)ultimo, 0x1000);
    sceIoClose(f);
    msg = "DATOS GUARDADOS"; msg_t = 60;
}

/* 64 KB alrededor de los datos del jugador: jug1.bin ... jug9.bin */
/* memoria completa (56 MB) comprimida en ram1.mhz, ram2.mhz...: paginas de 4 KB; las que son todo
   ceros ocupan 1 byte. Formato: "MHRZ", u32 base, u32 paginas, y por pagina: 0 = ceros, 1 + 4096 bytes.
   Se descomprime con descomprimir_ram.py (base 0x08800000) */
static unsigned char rz_buf[0x10000 + 4100];
static void volcar_ram(void)
{
    char ruta[] = RUTA "grabaciones/" "ram1.mhz";
    char *num = ruta + sizeof(ruta) - 6;
    unsigned int dir, n = 0, fin = 0x0C000000, base = 0x08800000, hdr[3];
    int f, i, ok = 1;
    for (i = 1; i <= 9; i++) {
        *num = '0' + i;
        f = sceIoOpen(ruta, PSP_O_RDONLY, 0777);
        if (f < 0) break;
        sceIoClose(f);
    }
    if (i > 9) { msg = "BORRA LOS RAM"; msg_t = 90; return; }
    f = sceIoOpen(ruta, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f < 0) { msg = "NO SE PUDO"; msg_t = 90; return; }
    hdr[0] = 0x5A52484D;                               /* "MHRZ" */
    hdr[1] = base;
    hdr[2] = (fin - base) / 4096;
    sceIoWrite(f, hdr, 12);
    for (dir = base; dir < fin; dir += 4096) {
        const unsigned int *p = (const unsigned int *)dir;
        int k, cero = 1;
        for (k = 0; k < 1024; k++) if (p[k]) { cero = 0; break; }
        if (cero) rz_buf[n++] = 0;
        else {
            rz_buf[n++] = 1;
            for (k = 0; k < 4096; k++) rz_buf[n + k] = ((const unsigned char *)dir)[k];
            n += 4096;
        }
        if (n >= 0x10000) {
            if (sceIoWrite(f, rz_buf, n) != (int)n) { ok = 0; break; }
            n = 0;
        }
    }
    if (ok && n && sceIoWrite(f, rz_buf, n) != (int)n) ok = 0;
    sceIoClose(f);
    msg = ok ? "RAM GUARDADA (COMPRIMIDA)" : "RAM INCOMPLETA"; msg_t = 120;
}

/* comparador de memoria: A (estado 1), A2 (mismo estado, filtra el ruido), B (estado 2) -> diff.txt */
#define CMP_BASE 0x09640000
#define CMP_LEN  0x20000
static unsigned char cmp_a[CMP_LEN], cmp_r[CMP_LEN];
static int cmp_fase = 0;

static void comparar_ram(void)
{
    static const char H[] = "0123456789ABCDEF";
    unsigned int i, n = 0;
    int f;
    if (cmp_fase == 0) {
        for (i = 0; i < CMP_LEN; i++) { cmp_a[i] = *(volatile unsigned char *)(CMP_BASE + i); cmp_r[i] = 0; }
        cmp_fase = 1; msg = "A GUARDADO: ESPERA 2 S Y REPITE"; msg_t = 120; return;
    }
    if (cmp_fase == 1) {
        for (i = 0; i < CMP_LEN; i++) {
            unsigned char b = *(volatile unsigned char *)(CMP_BASE + i);
            if (b != cmp_a[i]) cmp_r[i] = 1;
        }
        cmp_fase = 2; msg = "RUIDO FILTRADO: CAMBIA Y REPITE"; msg_t = 120; return;
    }
    f = sceIoOpen(RUTA "grabaciones/" "diff.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    cmp_fase = 0;
    if (f < 0) { msg = "NO SE PUDO"; msg_t = 90; return; }
    for (i = 0; i < CMP_LEN && n < 3000; i++) {
        unsigned char b = *(volatile unsigned char *)(CMP_BASE + i);
        if (b != cmp_a[i] && !cmp_r[i]) {
            char lin[16];
            unsigned int a = CMP_BASE + i;
            int k;
            for (k = 0; k < 8; k++) lin[k] = H[(a >> (28 - k * 4)) & 15];
            lin[8] = ' '; lin[9] = H[cmp_a[i] >> 4]; lin[10] = H[cmp_a[i] & 15];
            lin[11] = ' '; lin[12] = H[b >> 4]; lin[13] = H[b & 15]; lin[14] = '\n';
            sceIoWrite(f, lin, 15);
            n++;
        }
    }
    sceIoClose(f);
    est.diff_n = n;
    msg = "DIFF.TXT LISTO"; msg_t = 120;
}

static void volcar_jugador(void)
{
    char ruta[] = RUTA "grabaciones/" "jug1.bin";
    char *num = ruta + sizeof(ruta) - 6;
    int f, i, ok;

    for (i = 1; i <= 9; i++) {
        *num = '0' + i;
        f = sceIoOpen(ruta, PSP_O_RDONLY, 0777);
        if (f < 0) break;
        sceIoClose(f);
    }
    if (i > 9) { msg = "BORRA LOS JUG"; msg_t = 90; return; }
    f = sceIoOpen(ruta, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f < 0) { msg = "ERROR AL GUARDAR"; msg_t = 90; return; }
    ok = sceIoWrite(f, (const void *)0x09640000, 0x10000) == 0x10000;
    sceIoClose(f);
    msg = ok ? "JUGADOR GUARDADO" : "ERROR AL GUARDAR"; msg_t = 90;
}

/* direcciones SIN CONFIRMAR de la zona del jugador (se comprueban en el menu) */
#define ZONA_A (*(volatile unsigned char *)0x096499A6)
#define ZONA_B (*(volatile unsigned char *)0x096499E6)

static int en_mi_zona(void)
{
    if (!est.zona || !monstruo) return 1;
    return (est.zona == 1 ? ZONA_A : ZONA_B) == *(volatile unsigned char *)(monstruo + 0xD6);
}

/* mejor tiempo (segundos) por tipo de monstruo */
static unsigned short records[256];

static void cargar_records(void)
{
    int f = sceIoOpen(RUTA "datos/" "records.bin", PSP_O_RDONLY, 0777);
    if (f >= 0) { sceIoRead(f, records, sizeof(records)); sceIoClose(f); }
}

/* logros: estadisticas guardadas en logros.bin */
static int lg_sucio = 0;

static void guardar_logros(void)
{
    int f = sceIoOpen(RUTA "datos/" "logros.bin", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f >= 0) { sceIoWrite(f, &est.lg, sizeof(est.lg)); sceIoClose(f); lg_sucio = 0; }
}

static void cargar_logros(void)
{
    int i, f = sceIoOpen(RUTA "datos/" "logros.bin", PSP_O_RDONLY, 0777);
    if (f >= 0) { sceIoRead(f, &est.lg, sizeof(est.lg)); sceIoClose(f); }
    for (i = 0; i < 16; i++) if (est.lg.s[i] < 0) est.lg.s[i] = 0;
    for (i = 0; i < 48; i++) {
        if (est.lg.hecho[i] > 1) est.lg.hecho[i] = 0;
        if (est.lg.cobrado[i] > 1 || !est.lg.hecho[i]) est.lg.cobrado[i] = 0;
    }
}

static void suma_s(int k, int n) { if (est.lg.s[k] < 2000000000 - n) est.lg.s[k] += n; lg_sucio = 1; }
static void sube_max(int k, int v) { if (v > est.lg.s[k]) { est.lg.s[k] = v; lg_sucio = 1; } }

/* una presa cae (abatida o capturada) */
static void dar_xp(int gi, int xp);
static void fin_caza(int captura)
{
    if (est.alfa_on) {                                   /* premio del monstruo alfa */
        if (DINERO >= 0 && DINERO < 9990000) DINERO += 8000;
        dar_xp(est.gremio, 400);
        msg = "PREMIO ALFA: +8000 Z"; msg_t = 120;
    }
    {                                                    /* Gz: 10 base, mas segun el rango de la caza, +5 si es captura */
        const char *rg = rango_caza(est.tiempo / 30, est.max_combo);
        static char gzm[28]; char *q = gzm; const char *s = "+"; int g = 10 + (rg[0] == 'S' ? 40 : rg[0] == 'A' ? 25 : rg[0] == 'B' ? 15 : 5) + (captura ? 5 : 0);
        g = g * DIF_GZ[dif - 1] / 100; if (g < 1) g = 1;
        dif_c[dif - 1]++; dif_guardar();
        gz_suma(g);
        while (*s) *q++ = *s++;
        q = numero(q, g); *q++ = ' '; *q++ = 'G'; *q++ = 'Z'; *q = 0;
        if (msg_t <= 0) { msg = gzm; msg_t = 120; }
    }
    suma_s(S_CAZAS, 1);
    suma_s(captura ? S_CAPTURAS : S_ABATIDAS, 1);
    if (rango_caza(est.tiempo / 30, est.max_combo)[0] == 'S') suma_s(S_RANGOS, 1);
    if (!est.herido) suma_s(S_INTOC, 1);
    revisar_logros();
    guardar_logros();
}

static void anotar_record(unsigned int m)
{
    int id = *(volatile unsigned char *)(m + 0x62), f;
    est.mejor = records[id];
    est.nuevo_record = 0;
    /* solo cuenta si se fijo al monstruo con la vida llena */
    if (!est.completa || est.segundos <= 0 || (est.mejor && est.segundos >= est.mejor)) return;
    records[id] = est.segundos;
    est.nuevo_record = 1;
    f = sceIoOpen(RUTA "datos/" "records.bin", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f >= 0) { sceIoWrite(f, records, sizeof(records)); sceIoClose(f); }
}

/* jugador: direcciones confirmadas en el juego (2026-12-04) */
#define JUG_VIDA        (*(volatile short *)0x09649B16)
#define JUG_ROJA        (*(volatile short *)0x09649B56)
#define JUG_VIDA_MAX    (*(volatile short *)0x09649B58)
#define JUG_AGUANTE     (*(volatile float *)0x09649DF0)
#define JUG_AGUANTE_MAX (*(volatile short *)0x0964A49A)

static int vida_antes = 0;
static unsigned int t_ataque = 0;
static unsigned int r_t = 0;
static unsigned int x_t = 0;        /* ultima vez que rodaste (X) */        /* ultima vez que tuviste R (guardia) */
static unsigned int t_select = 0;   /* SELECT = patada: no gasta la sobrecarga */
static int espera_danza = 0;
static int pendiente = 0;          /* SELECT+triangulo esperando el circulo */
static int prog_cambiado = 0;
static unsigned int t_combate = 0;
static unsigned int t_filo = 0;     /* ultima vez que bajo tu filo */
static int filo_antes = 0, usa_filo = 0;
static int recolectando = 0;        /* manteniendo circulo, quieto */

/* velocidad del jugador (del truco "Speed Hack"): solo al recolectar */
#define JUG_VELOCIDAD   (*(volatile float *)0x0964A594)
#define JUG_POSX        (*(volatile float *)0x09649C20)
#define JUG_POSY         (*(volatile float *)0x09649C24)
#define JUG_POSZ        (*(volatile float *)0x09649C28)
#define CAM_YAW   0x09F4E3A0
#define CAM_YAW2  0x09F4E3A2
#define CAM_HD    0x09F4E3B8
#define JUG_DIR_X       (*(volatile float *)0x09649900)   /* direccion a la que MIRA el cazador (verificada con grabacion: coincide con el movimiento) */
#define JUG_DIR_Z       (*(volatile float *)0x09649908)
#define JUG_MIRA_X      (*(volatile float *)0x096498E0)   /* vector de direccion a la que mira (sin trig) */
#define JUG_MIRA_Z      (*(volatile float *)0x096498E8)
#define VEL_RECOGER     2.0f
static int s_dash_cd = 0, s_dash_f = 0;      /* dash del Samurai: recarga y cuadros restantes */

static int en_caceria(void);

/* un solo sitio decide la velocidad; si el juego pone otra, no se toca */
static int lucky_attr(int tipo);
static float lucky_vel(void);
static void lucky_vida(void);
static void lucky_tick(void);
static void lucky_hab(int k);
static int lucky_golpe(int dmg);
static void lucky_reroll(void);
static void alfa_tick(void);
/* ---- mecanicas.txt: interruptores para activar o apagar mecanicas sin recompilar ---- */
static int mec_furia = 1, mec_fauces = 1, mec_carga = 1, mec_caz = 0, mec_ven = 0, mec_dia = 0;
static const char MEC_BASE[] =
    "# MECANICAS: 1 = activa, 0 = apagada. Si el juego no abre, apaga las ultimas que probaste.\n"
    "furia=1\nfauces=1\ncarga=1\ncazeria=0\nvenganza=0\ndiaria=0\n";
static void cargar_caceria(void);
static void guardar_mecanicas(void)
{
    char t[160]; char *q = t; int f;
    const char *s = "# MECANICAS: 1 = activa, 0 = apagada (tambien se cambian desde MODS)\nfuria=1\n";
    while (*s) *q++ = *s++;
    s = mec_fauces ? "fauces=1\n" : "fauces=0\n"; while (*s) *q++ = *s++;
    s = mec_carga ? "carga=1\n" : "carga=0\n"; while (*s) *q++ = *s++;
    s = mec_caz ? "cazeria=1\n" : "cazeria=0\n"; while (*s) *q++ = *s++;
    s = mec_ven ? "venganza=1\n" : "venganza=0\n"; while (*s) *q++ = *s++;
    s = "diaria=0\n"; while (*s) *q++ = *s++;
    f = sceIoOpen(RUTA "datos/" "mecanicas.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f >= 0) { sceIoWrite(f, t, q - t); sceIoClose(f); }
}
static void cargar_mecanicas(void)
{
    char t[400]; int n = 0, i = 0, f = sceIoOpen(RUTA "datos/" "mecanicas.txt", PSP_O_RDONLY, 0777);
    if (f < 0) {
        f = sceIoOpen(RUTA "datos/" "mecanicas.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
        if (f >= 0) { sceIoWrite(f, MEC_BASE, sizeof(MEC_BASE) - 1); sceIoClose(f); }
        est.mec[0] = mec_fauces; est.mec[1] = mec_carga;
        return;
    }
    n = sceIoRead(f, t, sizeof(t) - 1); sceIoClose(f);
    if (n <= 0) return;
    t[n] = 0;
    while (i < n) {                                      /* tolera espacios, mayusculas, \r, "=1", "= 1", "=si" */
        char c[24]; int cl = 0, v = 0, ig = 0;
        for (; i < n && t[i] != '\n'; i++) {
            char ch = t[i];
            if (ig) { if (ch == '1' || ch == 's' || ch == 'S' || ch == 'o' || ch == 'O') v = 1; continue; }
            if (ch == '=' || ch == ':') { ig = 1; continue; }
            if (ch >= 'A' && ch <= 'Z') ch += 32;
            if (ch >= 'a' && ch <= 'z' && cl < 23) c[cl++] = ch;
        }
        i++;
        if (!ig || cl < 3) continue;
        c[cl] = 0;
        if (c[0] == 'f' && c[1] == 'u') mec_furia = v;
        else if (c[0] == 'f' && c[1] == 'a') mec_fauces = v;
        else if (c[0] == 'c' && c[1] == 'a' && c[2] == 'r') mec_carga = v;
        else if (c[0] == 'c' && c[1] == 'a' && c[2] == 'z') mec_caz = v;
        else if (c[0] == 'v') mec_ven = v;
        else if (c[0] == 'd') mec_dia = v;
    }
    est.mec[0] = mec_fauces; est.mec[1] = mec_carga; est.mec[2] = mec_caz; est.mec[3] = mec_ven;
    mec_dia = 0;                                         /* caza diaria apagada: era la que dejaba la pantalla en negro */
}

/* ---- CAZERIA (maestria por monstruo), VENGANZA (te matan: mas dano contra el mismo monstruo) y CAZA DIARIA ---- */
static unsigned short caz_n[256], ven_n[256];
static unsigned int tj = 0;                              /* segundos jugados en caza; cada 30 min cambia la caza diaria */

static void guardar_caceria(void)
{
    int f = sceIoOpen(RUTA "datos/" "caceria.bin", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f >= 0) { sceIoWrite(f, caz_n, sizeof(caz_n)); sceIoWrite(f, ven_n, sizeof(ven_n)); sceIoWrite(f, &tj, sizeof(tj)); sceIoClose(f); }
}
static void cargar_caceria(void)
{
    int f = sceIoOpen(RUTA "datos/" "caceria.bin", PSP_O_RDONLY, 0777);
    if (f >= 0) { sceIoRead(f, caz_n, sizeof(caz_n)); sceIoRead(f, ven_n, sizeof(ven_n)); sceIoRead(f, &tj, sizeof(tj)); sceIoClose(f); }
}
static int caz_nivel(int n) { return n >= 15 ? 5 : n >= 10 ? 4 : n >= 6 ? 3 : n >= 3 ? 2 : n >= 1 ? 1 : 0; }
static int bono_mon(unsigned int m)               /* % de dano extra contra este monstruo */
{
    int id = *(volatile unsigned char *)(m + 0x62);
    return (mec_caz ? caz_nivel(caz_n[id]) * 3 : 0) + (mec_ven ? (ven_n[id] > 10 ? 10 : ven_n[id]) * 4 : 0);
}
static int dia_hoy = 0;
static int diaria_id(void)                         /* un monstruo ya cazado, distinto cada dia */
{
    int i, n = 0, k, dia = dia_hoy;
    for (i = 0; i < 256; i++) if (caz_n[i]) n++;
    if (!n) return -1;
    k = dia % n;
    for (i = 0; i < 256; i++) if (caz_n[i] && k-- == 0) return i;
    return -1;
}
static int dia_cumplido = -1;
static void ganar_xp(int xp);
static void caceria_fin(unsigned int m)           /* al cazar o capturar */
{
    int id = *(volatile unsigned char *)(m + 0x62), dia = (int)(tj / 1800);
    if (!mec_caz && !mec_ven && !mec_dia) return;
    if (mec_dia && est.diaria == id && dia_cumplido != dia) { dia_cumplido = dia; ganar_xp(est.max / 3); msg = "CAZA DIARIA CUMPLIDA!"; msg_t = 90; }
    if (caz_n[id] < 60000) caz_n[id]++;
    ven_n[id] = 0;                                 /* te vengaste */
    guardar_caceria();
}
static int vv_prev = 0, vv_muerto = 0, vv_ini = 0, tj_f = 0;
static void caceria_tick(void)
{
    int v = JUG_VIDA;
    static char buf[48];
    if (est.flash > 0) est.flash--;
    if (est.en_caza && ++tj_f >= 30) { tj_f = 0; tj++; }
    if (!est.en_caza) { vv_prev = 0; vv_muerto = 0; vv_ini = 0; est.caz_lv = est.ven_lv = 0; return; }
    if (monstruo && valido(monstruo)) {
        int id = *(volatile unsigned char *)(monstruo + 0x62);
        est.caz_lv = mec_caz ? caz_nivel(caz_n[id]) : 0; est.ven_lv = mec_ven ? (ven_n[id] > 10 ? 10 : ven_n[id]) : 0;
        if (!vv_ini) {
            char *q = buf; const char *s;
            vv_ini = 1; if (!mec_dia) { } dia_hoy = (int)(tj / 1800); est.diaria = mec_dia ? diaria_id() : -1;
            if (est.diaria == id && dia_cumplido != dia_hoy) { msg = "CAZA DIARIA! XP EXTRA"; msg_t = 90; }
            else if (est.ven_lv) { s = "VENGANZA NIVEL "; while (*s) *q++ = *s++; q = numero(q, est.ven_lv); *q = 0; msg = buf; msg_t = 90; }
            else if (est.caz_lv) { s = "CAZERIA NIVEL "; while (*s) *q++ = *s++; q = numero(q, est.caz_lv); *q = 0; msg = buf; msg_t = 70; }
        }
        if (mec_ven && vv_prev > 0 && v <= 0 && !vv_muerto) { vv_muerto = 1; if (ven_n[id] < 60000) ven_n[id]++; guardar_caceria(); }
    }
    if (v > 0) vv_muerto = 0;
    vv_prev = v;
}

/* IMPETU y BERSERKER (SELECT+CIRCULO): monstruo x2 de dano, tu vida no baja del 10%, mas dano y velocidad con menos vida,
   tus golpes rellenan la vida roja. Cualquier clase */
static int rec_gp = 0, rec_gp_fuerte = 0, rec_gp_dmg = 0;   /* para marcas automaticas */
static int bz_prev = 0, fuerte_otro = 0, dprom = 0, dp_arma = -2, dp_esp = 0;
static void berserker(void)
{
    int v = JUG_VIDA, mx = JUG_VIDA_MAX, piso, d;
    if (!mec_furia || est.gremio != G_FURIBUNDO || !est.en_caza || v <= 0 || mx <= 0) { est.imp = est.bz = est.rg = est.dsc = est.dsc_n = est.dsc_ok = 0; bz_prev = 0; return; }
    est.bz_pct = v * 100 / mx;
    d = bz_prev - v;
    if (s_dash_f > 0 && bz_prev > 0 && d >= 2 && d < 400) { JUG_VIDA = v = bz_prev; d = 0; }   /* Paso de brasa: sin dano */
    if (est.dsc > 0 && --est.dsc == 0 && !est.dsc_ok) { est.dsc_n = 0; msg = "DESCARGA PERDIDA"; msg_t = 40; }
    if (est.fur_cd[0] > 0) est.fur_cd[0]--;
    if (est.fur_cd[1] > 0) est.fur_cd[1]--;
    if (est.bz <= 0) {                                       /* racha: baja sola si dejas de golpear; al llegar a S entra el Berserker */
        if (++est.rg_t > 120 && est.rg > 0 && !(est.rg_t % 6)) est.rg--;
        if (est.rg >= 80) { est.bz = 450; est.temblor = 24; est.imp += 0; msg = "RANGO S: FRENESI!"; msg_t = 60; if (monstruo) *(volatile short *)(monstruo + 0xBC2) = 500; }
    } else if (est.rg < 100) est.rg = 100;
    if (bz_prev > 0 && d >= 2 && d < 400) {                 /* te golpearon */
        if (est.bz <= 0) { est.rg -= 25; if (est.rg < 0) est.rg = 0; }
        if (est.bz > 0) {
            int nueva = v - d;                                /* el monstruo hace el doble */
            piso = mx / 10;
            if (nueva < piso) nueva = piso;
            if (nueva < v) { JUG_VIDA = nueva; v = nueva; }
        } else if (est.imp < 100) { est.imp += d * 400 / mx; if (est.imp > 100) est.imp = 100; }
    }
    if (est.bz > 0) {
        piso = mx / 10;
        if (v < piso) { JUG_VIDA = v = piso; }              /* nunca bajas del 10% */
        if (JUG_ROJA > mx) JUG_ROJA = mx;
        if (--est.bz == 0) { est.rg = 40; est.rg_t = 0; }
        if (monstruo) {                                     /* el monstruo siempre enfurecido */
            *(volatile unsigned char *)(monstruo + 0xBCA) = 1;
            if (*(volatile unsigned short *)(monstruo + 0xBC8) < 300) *(volatile unsigned short *)(monstruo + 0xBC8) = 600;
        }
        est.bz_pct = v * 100 / mx;
    }
    bz_prev = v;
}

static void velocidad(void)
{
    static float puesto = 1.0f;
    float quiero = 1.0f, v = JUG_VELOCIDAD;
    int caz = est.gremio == G_CAZADOR && est.en_caza;
    int sam = est.gremio == G_SAMURAI && est.en_caza;
    int ase = est.gremio == G_ASESINO && est.en_caza;
    int luc = est.gremio == G_LUCKY && est.en_caza && est.l_rolled;
    static float ag_prev = 0;
    static unsigned int t_baja = 0;
    unsigned int t_ya = sceKernelGetSystemTimeLow();
    int sam_veloz;
    if (JUG_AGUANTE < ag_prev - 0.5f) t_baja = t_ya;
    ag_prev = JUG_AGUANTE;
    sam_veloz = (t_ya - r_t < 300000 && t_ya - t_baja < 300000) || t_ya - x_t < 900000;
    if (caz && est.danza) quiero = 1.3f;
    else if (caz && est.aire) quiero = 1.35f;
    else if (recolectando && en_caceria() && !(monstruo && en_mi_zona() && est.hp > 0)) quiero = VEL_RECOGER;
    else if (caz && est.nv_racha == 3) quiero = 1.15f;
    else if (luc && s_dash_f > 0) quiero = 2.6f;
    else if (luc) quiero = lucky_vel();
    else if (ase && s_dash_f > 0) quiero = 3.5f;             /* dash de sombra */
    else if (ase && est.a_ult > 0) quiero = 2.6f;            /* ultravelocidad tras dash/kawarimi del Modo Sombra */
    else if (ase && est.a_danza > 0) quiero = 1.8f;
    else if (ase) quiero = 1.10f + est.prog[G_ASESINO].p[2] * 0.004f + est.a_ritmo * (0.0035f + est.prog[G_ASESINO].p[2] * 0.0002f);    /* hasta 1.45 con el ritmo lleno */
    else if (est.gremio == G_FURIBUNDO && s_dash_f > 0) quiero = 2.6f;
    else if (sam && s_dash_f > 0) quiero = 3.2f;            /* Dash */
    else if (sam && sam_veloz) quiero = 1.12f;          /* solo con R gastando aguante, o justo tras rodar con X */
    else if (est.gremio == G_GUARDIAN && est.en_caza && est.g_modo == 2) quiero = 1.2f;   /* Bendicion Divina */
    if (est.bz > 0) quiero *= 1.0f + (100 - est.bz_pct) / 225.0f;      /* Berserker: hasta x1.4 */
    if (mec_furia && est.gremio == G_FURIBUNDO && est.en_caza) quiero *= 1.08f + (est.rg / 20 > 4 ? 4 : est.rg / 20) * 0.04f;
    {   static int vp = 0;                                 /* la animacion de retroceso se rompe con la velocidad cambiada */
        static unsigned int t_her = 0;
        unsigned int ahora = sceKernelGetSystemTimeLow();
        int hv = JUG_VIDA;
        if (hv < vp - 1 && vp - hv < 400) t_her = ahora;
        vp = hv;
        if (ahora - t_her < 1500000 && !recolectando) quiero = 1.0f;
    }
    if (quiero != puesto && (v == 1.0f || v == puesto)) { JUG_VELOCIDAD = quiero; puesto = quiero; }
    else if (quiero == puesto && quiero != 1.0f && v == 1.0f) JUG_VELOCIDAD = quiero;
}

/* parche vivo de una instruccion (como los trucos CWCheat): escribe y limpia la cache */
static void parchear(unsigned int dir, unsigned int val)
{
    volatile unsigned int *p = (volatile unsigned int *)dir;
    if (*p == val) return;
    *p = val;
    sceKernelDcacheWritebackInvalidateRange((void *)dir, 4);
    sceKernelIcacheInvalidateRange((void *)dir, 4);
}

/* defensa real: el juego guarda tu defensa en +0x2D4; el truco "Defense x2" cambia la
   instruccion en 0x088A81B8 por un desplazamiento (x2, x4, x8). El valor n es el desplazamiento */
#define DEF_A 0x088A81B8
#define DEF_B 0x088A81C0
static void defensa_n(int n)
{
    static int puesto = 0;
    if (n == puesto) return;
    if (n > 0) {                                   /* primero el guardado en el hueco, luego el desplazamiento */
        parchear(DEF_B, 0xA62202D4);
        parchear(DEF_A, 0x00021000 | (n << 6));
    } else {                                       /* restaurar: primero el guardado original, luego el hueco */
        parchear(DEF_A, 0xA62202D4);
        parchear(DEF_B, 0x00000000);
    }
    puesto = n;
}

static void defensa_viva(void)
{
    int n = 0;
    unsigned int ya = sceKernelGetSystemTimeLow();
    if (est.en_caza && est.gremio == G_GUARDIAN) {
        int lleno = est.g_med >= G_TOPE || est.g_modo == 1;
        if (est.g_barrera > 0 || est.g_modo == 1) n = 2;                    /* barrera o Furia: x4 */
        else if (ya - r_t < 300000) n = lleno && nivel_guardian(&est) >= 15 ? 2 : 1;   /* Defensor nato: x2 */
    } else if (est.en_caza && est.gremio == G_SAMURAI) {
        if (est.s_ctr > 0 || est.s_contra > 0) n = 2;                       /* postura: x4 */
    }
    defensa_n(n);
}

/* ===== MODS: parches verificados con trucos CWCheat. Cada grupo solo se toca si la "firma" del codigo
   del juego (media palabra en una direccion) coincide; se guarda el original para poder quitarlo ===== */
typedef struct { unsigned int dir, val, orig; } ParM;
typedef struct { unsigned int firma_dir; unsigned short firma; int n; ParM p[3]; int puesto; } GrupoM;
#define OV 0x08800000
static GrupoM g_viento = { OV + 0x1457C90, 0x5FA0, 3, { { OV + 0x14F60DC, 0x1000FBE9, 0 },
                          { OV + 0x14F6194, 0x10000006, 0 }, { OV + 0x14F6258, 0x1000FB8A, 0 } }, 0 };
static GrupoM g_hambre = { OV + 0x1457C90, 0x5FA0, 1, { { OV + 0x14EDF30, 0x00000000, 0 } }, 0 };
static GrupoM g_frio = { OV + 0x1646F90, 0x3844, 1, { { OV + 0x164C174, 0xA220013D, 0 } }, 0 };

static void grupo_mod(GrupoM *g, int activo)
{
    int i, ok = *(volatile unsigned short *)g->firma_dir == g->firma;
    if (!ok) { g->puesto = 0; return; }                  /* el codigo no esta cargado: no tocar */
    if (activo) {
        if (!g->puesto) for (i = 0; i < g->n; i++) g->p[i].orig = *(volatile unsigned int *)g->p[i].dir;
        g->puesto = 1;
        for (i = 0; i < g->n; i++) parchear(g->p[i].dir, g->p[i].val);
    } else if (g->puesto) {
        for (i = 0; i < g->n; i++) parchear(g->p[i].dir, g->p[i].orig);
        g->puesto = 0;
    }
}

static void aplicar_mods(void)
{
    static int tam_puesto = 0, cuenta = 0;
    static const unsigned int TAM[4] = { 0x3F800000, 0x3FC00000, 0x3FE00000, 0x40000000 };
    if (++cuenta < 15) return;                           /* dos veces por segundo basta */
    cuenta = 0;
    if (est.en_caza) {
        unsigned int t0 = *(volatile unsigned int *)TABLA_MONSTRUOS;
        grupo_mod(&g_viento, est.mod[2]);
        grupo_mod(&g_hambre, est.mod[3]);
        grupo_mod(&g_frio, est.mod[4]);
        if ((est.mod[1] || tam_puesto) && valido(t0) && leer16(t0 + 0x288) > 0) {
            *(volatile unsigned int *)(t0 + 0xD0) = TAM[est.mod[1] & 3];
            tam_puesto = est.mod[1] != 0;
        }
    } else {
        g_viento.puesto = g_hambre.puesto = g_frio.puesto = 0;
        tam_puesto = 0;
    }
    if (est.mod[0]) *(volatile unsigned char *)0x09F4FCC7 = est.mod[0] == 2;   /* 0 hombre, 1 mujer */
}

static void guardar_progreso(void)
{
    int f = sceIoOpen(RUTA "datos/" "gremios.bin", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f >= 0) { sceIoWrite(f, est.prog, sizeof(est.prog)); sceIoClose(f); prog_cambiado = 0; }
}

static void cargar_progreso(void)
{
    int i, k;
    int f = sceIoOpen(RUTA "datos/" "gremios.bin", PSP_O_RDONLY, 0777);
    if (f >= 0) { sceIoRead(f, est.prog, sizeof(est.prog)); sceIoClose(f); }
    for (i = 0; i < 9; i++) {
        Prog *g = &est.prog[i];
        if (g->nivel < 1 || g->nivel > NIVEL_MAX) { g->nivel = 1; g->xp = 0; }
        for (k = 0; k < 5; k++) if (g->p[k] > PUNTOS_MAX) g->p[k] = 0;
        if (puntos_libres(g) < 0) for (k = 0; k < 5; k++) g->p[k] = 0;
    }
}

static void dar_xp(int gi, int xp)
{
    Prog *g = &est.prog[gi];
    if (gi <= 0 || gi > 8 || g->nivel >= NIVEL_MAX) return;
    g->xp += xp;
    prog_cambiado = 1;
    while (g->nivel < NIVEL_MAX && g->xp >= xp_para(g->nivel)) {
        g->xp -= xp_para(g->nivel);
        g->nivel++;
        est.subio = 150;                      /* 5 segundos */
        guardar_progreso();
    }
}

static void ganar_xp(int xp) { dar_xp(est.gremio, xp); }

/* ---- maestria por arma: nivel y xp por tipo de arma, guardado en datos/maestria.bin ---- */
static int mae_sucio = 0;

static void guardar_maestria(void)
{
    int f = sceIoOpen(RUTA "datos/" "maestria.bin", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f >= 0) {
        sceIoWrite(f, est.mae_xp, sizeof(est.mae_xp));
        sceIoWrite(f, est.mae_nv, sizeof(est.mae_nv));
        sceIoClose(f);
        mae_sucio = 0;
    }
}

static void cargar_maestria(void)
{
    int i, f = sceIoOpen(RUTA "datos/" "maestria.bin", PSP_O_RDONLY, 0777);
    if (f >= 0) {
        sceIoRead(f, est.mae_xp, sizeof(est.mae_xp));
        sceIoRead(f, est.mae_nv, sizeof(est.mae_nv));
        sceIoClose(f);
    }
    for (i = 0; i < 12; i++) {
        if (est.mae_nv[i] < 0 || est.mae_nv[i] > MAE_MAX) est.mae_nv[i] = 0;
        if (est.mae_xp[i] < 0) est.mae_xp[i] = 0;
    }
    est.mae_arma = -1;
}

/* tipo de arma (0..11, orden de EQ_CATS): se deduce del modelo de arma que el juego lee de DATA.BIN
   (archivo n = ID + 1). La ultima arma cargada es la que llevas equipada */
static unsigned int arma_vistos = 0;
static int arma_det = -1;

static int es_modelo_arma(int n)
{
    int c, k;
    for (c = 0; c < EQ_NCATS; c++) for (k = 1; k < EQ_CATS[c].n; k++) if (EQ_CATS[c].v[k].id == n - 1) return 1;
    return 0;
}

static int archivo_de(unsigned int sec)
{
    int lo = 0, hi = mh_cnt - 1;
    if (mh_cnt <= 0) return -1;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (mh_idx[mid] > sec) hi = mid; else lo = mid + 1;
    }
    return (sec >= (unsigned int)mh_inicio(lo) && sec < mh_idx[lo]) ? lo : -1;
}

static int arma_tipo(void)
{
    static unsigned int reint = 0;
    if (!mh_cnt && reint++ % 120 == 0) mh_init();         /* el indice se lee en cuanto se pueda */
    if (io_dn - arma_vistos > 256) arma_vistos = io_dn - 256;
    for (; arma_vistos != io_dn; arma_vistos++) {
        int n = archivo_de(io_dpos[arma_vistos & 255] / 2048u), c, k;
        if (n < 1) continue;
        for (c = 0; c < EQ_NCATS; c++)
            for (k = 0; k < EQ_CATS[c].n; k++)
                if (EQ_CATS[c].v[k].id == n - 1) { arma_det = c; arma_arch = n; }
    }
    return arma_det;
}

/* vuelve a mirar las ultimas lecturas (se usa al abrir el menu y con triangulo en Maestria) */
static void arma_reescanear(void)
{
    int antes = arma_det;
    if (!mh_cnt) mh_init();
    arma_vistos = io_dn > 256 ? io_dn - 256 : 0;
    arma_tipo();
    if (arma_det < 0) arma_det = antes;
}

/* dano al monstruo con el arma actual: da xp y devuelve el dano extra (en puntos) */
static int maestria_golpe(int dmg)
{
    int a = est.mae_arma, extra;
    if (a < 0 || dmg <= 0) return 0;
    if (est.mae_nv[a] < MAE_MAX) {
        est.mae_xp[a] += dmg;
        mae_sucio = 1;
        while (est.mae_nv[a] < MAE_MAX && est.mae_xp[a] >= xp_mae(est.mae_nv[a] + 1)) {
            est.mae_xp[a] -= xp_mae(est.mae_nv[a] + 1);
            est.mae_nv[a]++;
            est.mae_sube = 150;
            msg = "MAESTRIA DE ARMA SUBE!"; msg_t = 90;
            guardar_maestria();
        }
        if (est.mae_nv[a] >= MAE_MAX) est.mae_xp[a] = 0;
    }
    extra = dmg * bono_mae(est.mae_nv[a]) / 100;
    return extra;
}

/* desbloqueo: se mira cada segundo */
static void revisar_logros(void)
{
    int i, n = 0;
    for (i = 0; i < N_LOG; i++) {
        if (!est.lg.hecho[i] && valor_logro(&est, i) >= LOGROS[i].meta) { est.lg.hecho[i] = 1; lg_sucio = 1; }
        if (est.lg.hecho[i] && !est.lg.cobrado[i]) n++;
    }
    est.nuevos = n;
}

static void cobrar_logro(int i)
{
    int k;
    if (i < 0 || i >= N_LOG || est.en_caza || !est.lg.hecho[i] || est.lg.cobrado[i]) return;
    if (LOGROS[i].zenny) {
        if (DINERO < 0 || DINERO > 9999999) return;               /* lectura rara: no tocar */
        DINERO = DINERO + LOGROS[i].zenny > 9999999 ? 9999999 : DINERO + LOGROS[i].zenny;
    }
    if (LOGROS[i].xp) for (k = 1; k < 9; k++) dar_xp(k, LOGROS[i].xp);
    est.lg.cobrado[i] = 1;
    prog_cambiado = 1;
    guardar_logros();
    revisar_logros();
}

/* vida y aguante maximos: base del juego mas las mejoras del gremio puesto */
static void aplicar_mejoras(void)
{
    static int base_v = 0, puesto_v = 0, base_a = 0, puesto_a = 0, estable = 0;
    int v, a, quiero, antes;
    const Prog *g = &est.prog[est.gremio];

    if (!est.en_caza) { estable = 0; return; }   /* se recuerda lo puesto: no sumar dos veces */
    if (estable < 30) { estable++; return; }

    v = JUG_VIDA_MAX;
    if (v != puesto_v) base_v = puesto_v = v;          /* el juego lo cambio */
    quiero = base_v + (est.gremio ? g->p[P_VIDA] * 5 : 0);
    if (quiero > 225) quiero = 225;
    if (est.gremio == G_GUARDIAN) quiero = quiero * 7 / 10;      /* Guardian: 70% de vida */
    if (est.gremio == G_LUCKY && est.l_rolled) { quiero = quiero * (100 + lucky_attr(0)) / 100; if (quiero < 20) quiero = 20; }
    if (quiero != v) {
        antes = JUG_VIDA;
        JUG_VIDA_MAX = puesto_v = quiero;
        if (antes == v || antes > quiero) { JUG_VIDA = JUG_ROJA = quiero; vida_antes = 0; }
    }

    a = JUG_AGUANTE_MAX;
    if (a != puesto_a) base_a = puesto_a = a;
    quiero = base_a + (est.gremio ? g->p[P_AGUANTE] * 30 : 0);   /* 5 puntos = 30 */
    if (est.gremio == G_LUCKY && est.l_rolled) { quiero = quiero * (100 + lucky_attr(4)) / 100; if (quiero < 200) quiero = 200; }
    if (quiero > 1350) quiero = 1350;
    if (quiero != a) {
        JUG_AGUANTE_MAX = puesto_a = quiero;
        if (JUG_AGUANTE > quiero) JUG_AGUANTE = quiero;
    }
}

static int en_caceria(void)
{
    int v = JUG_VIDA, x = JUG_VIDA_MAX;
    return x >= 25 && x <= 250 && v >= 0 && v <= x;
}

/* ===== GANCHO DE DANO: el juego resta la vida del cazador en 0x088AB41C (instruccion addu v0,s1,a1).
   Se cambian 4 instrucciones por un salto a un pequeno codigo propio que, SOLO para el cazador local
   (estructura 0x096498D0) y solo si es dano (s1 < 0), calcula  vida - dano*mult/256  y anota el golpe.
   mult=256 es normal, 0 anula el golpe. Se instala solo si las 4 instrucciones originales coinciden
   exactamente (si no, todo sigue con el sistema antiguo de devolver la vida). ===== */
#define HP_SITIO 0x088AB41C
static volatile unsigned int hp_dat[4] __attribute__((aligned(16))) = { 256, 0, 0, 0 };   /* mult/256, ultimo dano, golpes */
static unsigned int hp_stub[32] __attribute__((aligned(64)));
static int hp_ok = 0;

static void hp_mult(int m256) { if (hp_ok) hp_dat[0] = m256 < 0 ? 0 : m256 * (est.alfa_on ? 384 : 256) / 256 * DIF_DANO[dif - 1] / 100; }   /* el alfa pega 50% mas */
static unsigned int hp_hits(void) { return hp_dat[2]; }
static int hp_last(void) { return (int)hp_dat[1]; }

static void hp_instalar(void)
{
    static unsigned int t_chk = 0;
    static const unsigned int plantilla[28] = {
        0x3c190964, 0x373998d0, 0x16190011, 0x00000000, 0x0621000f, 0x00000000,   /* jugador y dano? si no, normal */
        0x3c180000, 0x37180000, 0x00111023, 0xaf020004, 0x8f190008, 0x27390001,   /* t8 = datos; dano; golpes+1 */
        0xaf190008, 0x8f190000, 0x00590018, 0x00001012, 0x00021203, 0x00a21023,   /* v0 = vida - dano*mult/256 */
        0x10000002, 0x00000000, 0x02251021, 0x7c021620, 0xa6020246, 0x00402821,   /* original + guardar vida */
        0x3c19088a, 0x3739b42c, 0x03200008, 0x00000000 };                          /* vuelve a 0x088AB42C */
    volatile unsigned int *c = (volatile unsigned int *)HP_SITIO;
    unsigned int ya = sceKernelGetSystemTimeLow();
    unsigned int D = (unsigned int)hp_dat, S = (unsigned int)hp_stub;
    unsigned int lui_s = 0x3c190000 | (S >> 16), ori_s = 0x37390000 | (S & 0xffff);
    int i;
    if (ya - t_chk < 500000) return;
    t_chk = ya;
    if (c[0] == lui_s && c[1] == ori_s && c[2] == 0x03200008) { hp_ok = 1; return; }     /* ya puesto */
    hp_ok = 0;
    if (!(c[0] == 0x02251021 && c[1] == 0x7c021620 && c[2] == 0xa6020246 && c[3] == 0x00402821)) return;
    for (i = 0; i < 28; i++) hp_stub[i] = plantilla[i];
    hp_stub[6] = 0x3c180000 | (D >> 16);
    hp_stub[7] = 0x37180000 | (D & 0xffff);
    hp_dat[0] = 256;
    sceKernelDcacheWritebackInvalidateRange((void *)hp_stub, sizeof(hp_stub));
    sceKernelIcacheInvalidateRange((void *)hp_stub, sizeof(hp_stub));
    c[3] = 0x00000000;                                   /* nop (hueco de salto) */
    c[1] = ori_s;
    c[0] = lui_s;
    c[2] = 0x03200008;                                   /* jr t9 (al final) */
    sceKernelDcacheWritebackInvalidateRange((void *)HP_SITIO, 16);
    sceKernelIcacheInvalidateRange((void *)HP_SITIO, 16);
    hp_ok = 1;
    msg = "GANCHO DE DANO OK"; msg_t = 120;
}

/* Vampiro: todo golpe recibido duele el doble (el extra nunca te mata) */
static void guardian_vida(void);
static void samurai_vida(void);
static int g_pend = 0;                  /* golpe de la Furia pendiente (cuadros) */
static int en_caceria_sam(void) { return est.en_caza && est.gremio == G_SAMURAI; }
/* Asesino: recibe 130% del dano; el paso fantasma y el dash dan invulnerabilidad real (gancho de dano) */
static void asesino_kawarimi(void);
static void asesino_vida(void)
{
    static unsigned int vis = 0;
    unsigned int n = hp_hits();
    if (!hp_ok) return;
    if (!est.en_caza) { hp_mult(256); vis = n; return; }
    if (n != vis) {
        vis = n;
        if (hp_last() >= 2) {
            if (est.a_fant > 0) asesino_kawarimi();
            else if (s_dash_f > 0 || est.a_humo > 0) { est.a_ritmo += 15; if (est.a_ritmo > 100) est.a_ritmo = 100; msg = "ESQUIVA PERFECTA"; msg_t = 30; }
            else if (est.a_danza > 0) { est.a_danza = 0; est.a_ritmo = 0; est.a_ult = 0; est.a_sang = 0; est.temblor = 12; msg = "FIN DEL MODO SOMBRA"; msg_t = 50; }
            else { est.a_ritmo /= 2; est.a_sang = 0; }
        }
    }
    hp_mult((est.a_fant > 0 || s_dash_f > 0 || est.a_humo > 0) ? 0 : 333);
}

/* SANADOR: aura vital (cura pasiva), Curacion, Cataplasma, Escudo vital y Bendicion (SELECT + TRI/CIR/CUAD/CRUZ) */
static int san_cd[4], san_f = 0, san_cat = 0, san_esc = 0, san_bend = 0;
static const int SAN_NV[4] = { 1, 5, 10, 20 }, SAN_CD[4] = { 1200, 1800, 2400, 7200 };
static void san_cura(int pct)
{
    int mx = JUG_VIDA_MAX, v = JUG_VIDA > JUG_ROJA ? JUG_VIDA : JUG_ROJA;
    if (JUG_VIDA <= 0 || mx <= 0) return;
    v += mx * pct / 100; if (v > mx) v = mx;
    JUG_VIDA = v; if (JUG_ROJA < v) JUG_ROJA = v;
}
static void sanador_hab(int k)
{
    int n = est.prog[G_SANADOR].nivel;
    if (est.gremio != G_SANADOR || !est.en_caza) return;
    if (n < SAN_NV[k]) { msg = "AUN NO DESBLOQUEADA"; msg_t = 45; return; }
    if (san_cd[k] > 0) { msg = "EN RECARGA"; msg_t = 30; return; }
    san_cd[k] = SAN_CD[k];
    if (k == 0) { san_cura(30 + n); msg = "CURACION!"; est.flash = 6; }
    else if (k == 1) { san_cat = 480; msg = "CATAPLASMA: CURA CONTINUA"; }
    else if (k == 2) { san_esc = 420; msg = "ESCUDO VITAL: MITAD DE DANO"; est.flash = 6; }
    else { san_cura(100); san_bend = 300; msg = "BENDICION! INVULNERABLE 5 S"; est.flash = 12; }
    msg_t = 70;
}
static void sanador_tick(void)
{
    int k, n = est.prog[G_SANADOR].nivel;
    if (est.gremio != G_SANADOR || !est.en_caza) { for (k = 0; k < 4; k++) san_cd[k] = 0; san_cat = san_esc = san_bend = san_f = 0; return; }
    for (k = 0; k < 4; k++) if (san_cd[k] > 0) san_cd[k]--;
    if (san_esc > 0) san_esc--;
    if (san_bend > 0) san_bend--;
    if (san_cat > 0) { san_cat--; if (san_cat % 12 == 0) san_cura(1); }                 /* ~5 % por segundo mientras dura... de la mitad: 1 % cada 12 cuadros */
    if (++san_f >= 120) { san_f = 0; san_cura(n >= 20 ? 3 : n >= 10 ? 2 : 1); }        /* aura vital pasiva */
}
static void sanador_vida(void)
{
    sanador_tick();
    if (est.en_caza) hp_mult(san_bend > 0 ? 0 : san_esc > 0 ? 128 : 256);
}
static void sanador_ui(Lienzo *l)
{
    static const char *const T[4] = { "TRI CURACION ", "CIR CATAPLASMA ", "CUA ESCUDO ", "X BENDICION " };
    int k, n = est.prog[G_SANADOR].nivel;
    if (est.gremio != G_SANADOR || !est.en_caza || est.menu || est.resumen) return;
    for (k = 0; k < 4; k++) {
        int y = 150 + k * 10;
        if (n < SAN_NV[k]) { texto(l, 6, y, T[k], 1, RGB(110,110,120)); par(l, 120, y, "NV ", SAN_NV[k], ""); }
        else if (san_cd[k] > 0) { texto(l, 6, y, T[k], 1, RGB(180,150,110)); par(l, 120, y, "", (san_cd[k] + 59) / 60, " S"); }
        else { texto(l, 6, y, T[k], 1, RGB(130,230,150)); texto(l, 120, y, "LISTO", 1, RGB(130,230,150)); }
    }
}

static void vigilar_vida(void)
{
    int v, d, nueva;
    if (hp_ok && est.gremio != G_GUARDIAN && est.gremio != G_SAMURAI && est.gremio != G_ASESINO && est.gremio != G_LUCKY) hp_mult(256);
    if (est.gremio == G_SANADOR) { sanador_vida(); return; }
    if (est.gremio == G_GUARDIAN) { guardian_vida(); return; }
    if (est.gremio == G_SAMURAI) { samurai_vida(); return; }
    if (est.gremio == G_ASESINO) { asesino_vida(); return; }
    if (est.gremio == G_LUCKY) { lucky_vida(); return; }
    if (est.gremio != G_VAMPIRO || !en_caceria()) { vida_antes = 0; return; }
    v = JUG_VIDA;
    d = vida_antes - v;
    if (vida_antes > 0 && d >= 2) {          /* 1 punto puede ser veneno */
        /* x2 normal; con la barra de sangre llena, x1.5 */
        nueva = v - (est.sangre >= 100 ? d / 2 : d);
        if (nueva < 1) nueva = 1;
        JUG_ROJA = JUG_ROJA - (v - nueva) > nueva ? JUG_ROJA - (v - nueva) : nueva;
        JUG_VIDA = nueva;
        v = nueva;
    }
    vida_antes = v;
}

/* en furia: recuperas del 10% al 45% del dano base */
static void robar_vida(int dmg, int pct)
{
    static int resto = 0;
    int cura, v;
    if (!en_caceria()) return;
    resto += dmg * pct;
    cura = resto / 100;
    resto %= 100;
    if (!cura) return;
    v = JUG_VIDA + cura;
    if (v > JUG_VIDA_MAX) v = JUG_VIDA_MAX;
    cura = v - JUG_VIDA;
    if (cura <= 0) return;
    est.cura = est.cura_t > 0 ? est.cura + cura : cura;
    est.cura_t = 40;
    JUG_VIDA = v;
    if (JUG_ROJA < v) JUG_ROJA = v;
    vida_antes = v;
}

/* Cazador: recupera vida y aguante de golpe */
static void provisiones(void)
{
    const Prog *g = &est.prog[G_CAZADOR];
    int v, max;
    float a, tope;
    if (!est.en_caza || JUG_VIDA <= 0) return;
    if (est.cargas <= 0) { msg = "AUN NO"; msg_t = 40; return; }
    max = JUG_VIDA_MAX;
    v = JUG_VIDA + max * (30 + g->p[2] * 2) / 100;          /* 30% a 60% */
    if (v > max) v = max;
    JUG_VIDA = v;
    if (JUG_ROJA < v) JUG_ROJA = v;
    tope = JUG_AGUANTE_MAX;
    a = JUG_AGUANTE + tope * (50 + g->p[4] * 50 / 15) / 100.0f;   /* 50% a 100% */
    JUG_AGUANTE = a > tope ? tope : a;
    est.cargas--;
    if (!est.espera) est.espera = (60 - 2 * g->p[3]) * 30;   /* 60 a 30 segundos */
    est.comio = 45;
    msg = "PROVISIONES!"; msg_t = 45;
}

static void ultima_reserva(void)
{
    if (nivel_cazador(&est) < 20) { msg = "ULTIMA RESERVA: NIVEL 20"; msg_t = 60; return; }
    if (!est.en_caza || est.reserva_usada || JUG_VIDA < 2) { msg = "YA USADA"; msg_t = 60; return; }
    est.reserva_usada = 1;
    suma_s(S_RESERVA, 1);
    est.escudo = est.escudo_max = JUG_VIDA / 2;
    msg = "ULTIMA RESERVA!"; msg_t = 90;
}

static void danza(void)
{
    if (!est.en_caza || est.danza) return;
    if (est.nv_racha < 3) { msg = "FALTA RACHA"; msg_t = 45; return; }
    est.danza = 240;                                     /* 8 segundos */
    suma_s(S_DANZA, 1);
    est.acumulado = 0;
    msg = "DANZA DE COLMILLOS!"; msg_t = 60;
}

static int nivel_de_racha(int r) { return r >= 20 ? 3 : r >= 12 ? 2 : r >= 5 ? 1 : 0; }

/* cada golpe tuyo del Cazador: racha, filo y segundo tajo */
static void golpe_cazador(int dmg)
{
    int antes = est.nv_racha;
    if (est.gremio != G_CAZADOR || !est.en_caza) return;
    if (est.racha < 20) est.racha++;
    est.nv_racha = nivel_de_racha(est.racha);
    if (est.nv_racha > antes) est.subio_racha = 24;
    if (est.danza) {
        int f = *(volatile short *)0x0964ACF6;
        est.acumulado += dmg * 30 / 100;
        if (f > 0 && f < est.filo_max) {                 /* recupera filo */
            f += dmg / 3 + 1;
            if (f > est.filo_max) f = est.filo_max;
            *(volatile short *)0x0964ACF6 = f;
            filo_antes = f;
        }
    }
}

static int cuantos(int id)
{
    int k, n = 0;
    for (k = 0; k < 24; k++) if (BOLSA_ID(k) == id) n += BOLSA_N(k);
    return n;
}

static void curar(int c)
{
    int v = JUG_VIDA;
    if (v <= 0) return;
    v += c;
    if (v > JUG_VIDA_MAX) v = JUG_VIDA_MAX;
    JUG_VIDA = v;
    if (JUG_ROJA < v) JUG_ROJA = v;
}

/* ---------- Guardian ---------- */
/* todo golpe recibido se reduce a la mitad (60% con el medidor lleno y nivel 15);
   lo que se absorbe llena el medidor, el doble de rapido al bloquear */
static float ag_g = 0;
static unsigned int t_gv = 0;                  /* ultimo golpe recibido por el Guardian */

/* Muro firme: al bloquear pierdes la mitad del aguante gastado y recuperas 1 de filo */
static void muro_firme(void)
{
    int f = *(volatile short *)0x0964ACF6;
    float perdido = ag_g - JUG_AGUANTE;
    if (perdido > 0 && perdido <= 240.0f) JUG_AGUANTE = JUG_AGUANTE + perdido / 2;
    if (f > 0 && f < est.filo_max) {
        *(volatile short *)0x0964ACF6 = f + 1;
        filo_antes = f + 1;
    }
}

/* colchon: mientras guardias, la vida visible sube GC_B para que ningun golpe te mate de golpe;
   la vida real se guarda aparte y se calcula con la defensa */
#define GC_B 450
static int gc_on = 0, gc_real = 0, gc_infv = 0;
static unsigned int gc_t = 0;

static int g_cura_ult = 0;
/* te llega un golpe de d: devuelve cuanta vida recuperas (barrera, defensa y curacion) */
static int guardian_golpe(int d)
{
    const Prog *g = &est.prog[G_GUARDIAN];
    unsigned int ahora = sceKernelGetSystemTimeLow();
    int lleno = est.g_med >= G_TOPE || est.g_modo == 1;
    int pct = lleno && nivel_guardian(&est) >= 15 ? 70 : 60;
    int bloq = ahora - t_filo < 300000;
    int paga = 0, vuelve, cura = 0, fill;
    t_gv = ahora;
    if (est.g_barrera > 0) {                           /* la barrera paga primero, completo */
        paga = d < est.g_barrera ? d : est.g_barrera;
        est.g_barrera -= paga;
    }
    vuelve = paga + (d - paga) * pct / 100;
    if (vuelve > d) vuelve = d;
    if (lleno && nivel_guardian(&est) >= 15) cura = vuelve / 3 + 1;     /* te curas al recibir */
    g_cura_ult = cura;
    fill = (vuelve * (bloq ? 4 : 2) + (bloq ? 6 : 0)) * (100 + g->p[P_DRENAR] * 3) / 100;
    est.g_med += fill;
    if (est.g_med > G_TOPE) est.g_med = G_TOPE;
    est.g_choque = 20;
    est.g_ult = fill;
    ganar_xp(vuelve);
    if (bloq) muro_firme();
    return vuelve + cura;
}

/* con el gancho de dano: el golpe llega ya reducido (40% normal, 30% con el medidor lleno nivel 15+;
   0 con la barrera, que paga lo que absorbe). Medidor, XP y curacion se calculan con el dano original */
static void guardian_vida_hp(void)
{
    static unsigned int vis = 0;
    unsigned int n = hp_hits();
    int lleno = est.g_med >= G_TOPE || est.g_modo == 1;
    int pct = lleno && nivel_guardian(&est) >= 15 ? 70 : 60;
    est.g_def = lleno && nivel_guardian(&est) >= 15 ? 33 : 25;
    if (!est.en_caza) { hp_mult(256); vis = n; vida_antes = 0; ag_g = 0; return; }
    if (n != vis) {
        int d = hp_last();
        vis = n;
        if (d >= 2 && en_caceria()) {
            guardian_golpe(d);
            if (g_cura_ult > 0 && JUG_VIDA > 0) {
                int v = JUG_VIDA + g_cura_ult;
                if (v > JUG_VIDA_MAX) v = JUG_VIDA_MAX;
                JUG_VIDA = v;
                if (JUG_ROJA < v) JUG_ROJA = v;
            }
        }
    }
    hp_mult(est.g_barrera > 0 ? 0 : (100 - pct) * 256 / 100);
    vida_antes = JUG_VIDA;
    ag_g = JUG_AGUANTE;
}

static void guardian_vida(void)
{
    unsigned int ahora = sceKernelGetSystemTimeLow();
    int v, d, quiere;
    if (hp_ok) { guardian_vida_hp(); return; }
    {   int lleno = est.g_med >= G_TOPE || est.g_modo == 1;
        est.g_def = lleno && nivel_guardian(&est) >= 15 ? 33 : 25;       /* defensa visible, en decimas */
    }
    if (!est.en_caza) {
        if (gc_on) { JUG_VIDA = gc_real > JUG_VIDA_MAX ? JUG_VIDA_MAX : gc_real; gc_on = 0; }
        vida_antes = 0; ag_g = 0;
        return;
    }
    quiere = est.g_barrera > 0 || est.g_modo == 1 || ahora - r_t < 300000;
    if (gc_on) {
        v = JUG_VIDA;
        d = gc_infv - v;
        if (d >= 2) {
            int back = guardian_golpe(d);
            gc_real = gc_real - d + back;
            if (gc_real > JUG_VIDA_MAX) gc_real = JUG_VIDA_MAX;
            if (gc_real <= 0) { JUG_VIDA = 0; gc_on = 0; vida_antes = 0; return; }
            gc_infv = gc_real + GC_B;
            JUG_VIDA = gc_infv;
            if (JUG_ROJA < gc_real) JUG_ROJA = gc_real;
        } else if (d == 1) { gc_real--; gc_infv = v; }
        else if (d < 0) {                              /* te curaste */
            gc_real -= d;
            if (gc_real > JUG_VIDA_MAX) gc_real = JUG_VIDA_MAX;
            gc_infv = gc_real + GC_B;
            JUG_VIDA = gc_infv;
        }
        if (quiere) gc_t = ahora;
        else if (ahora - gc_t > 500000) {              /* dejas de guardiar: vuelve la vida real */
            JUG_VIDA = gc_real;
            vida_antes = gc_real;
            gc_on = 0;
            return;
        }
        vida_antes = gc_real;
        ag_g = JUG_AGUANTE;
        return;
    }
    if (!en_caceria()) { vida_antes = 0; ag_g = 0; return; }
    v = JUG_VIDA;
    d = vida_antes - v;
    if (vida_antes > 0 && v > 0 && d >= 2) {           /* golpe sin colchon: se devuelve despues */
        int nuevo = v + guardian_golpe(d);
        if (nuevo > JUG_VIDA_MAX) nuevo = JUG_VIDA_MAX;
        JUG_VIDA = nuevo;
        if (JUG_ROJA < nuevo) JUG_ROJA = nuevo;
        v = nuevo;
    }
    (void)quiere;                                      /* sin colchon: la vida visible no se toca */
    vida_antes = v;
    ag_g = JUG_AGUANTE;
}

static void furia_acumulada(void)
{
    if (est.gremio != G_GUARDIAN || !est.en_caza) return;
    if (nivel_guardian(&est) < 5) { msg = "FURIA: NIVEL 5"; msg_t = 45; return; }
    if (est.g_modo == 1) return;
    if (est.g_med < G_TOPE) { msg = "MEDIDOR INCOMPLETO"; msg_t = 45; return; }
    est.g_modo = 1;
    est.g_barrera = 0;
    est.g_lleno_t = 0;
    est.temblor = 12;
    msg = "FURIA ACUMULADA!"; msg_t = 60;
}

/* Bendicion Divina: ya no es un escudo que absorbe, es un estado de 20 s que sube
   defensa (x4, via defensa_viva), velocidad, cura algo de vida por segundo y anade
   dano extra a tus golpes contra el monstruo marcado */
static void escudo_celestial(void)
{
    const Prog *g = &est.prog[G_GUARDIAN];
    if (est.gremio != G_GUARDIAN || !est.en_caza) return;
    if (nivel_guardian(&est) < 10) { msg = "BENDICION: NIVEL 10"; msg_t = 45; return; }
    if (est.g_med < G_TOPE / 2) { msg = "MEDIDOR AL 50%"; msg_t = 45; return; }
    est.g_barrera = est.g_bar_max = 0;
    est.g_bar_t = 20 * 30;                               /* dura 20 segundos */
    est.g_med = 0;
    est.g_modo = 2;
    est.g_lleno_t = 0;
    est.g_cel = 45;
    est.temblor = 12;
    msg = "BENDICION DIVINA!"; msg_t = 60;
}

/* Grito de Guardia (SELECT + cuadrado): gasta 30% del medidor y te cura 25% de la vida maxima */
static void grito_guardia(void)
{
    int c;
    if (est.gremio != G_GUARDIAN || !est.en_caza) return;
    if (nivel_guardian(&est) < 20) { msg = "GRITO: NIVEL 20"; msg_t = 45; return; }
    if (est.g_med < G_TOPE * 3 / 10) { msg = "MEDIDOR AL 30%"; msg_t = 45; return; }
    est.g_med -= G_TOPE * 3 / 10;
    c = JUG_VIDA_MAX / 4;
    if (gc_on) {
        gc_real += c; if (gc_real > JUG_VIDA_MAX) gc_real = JUG_VIDA_MAX;
        gc_infv = gc_real + GC_B; JUG_VIDA = gc_infv;
        if (JUG_ROJA < gc_real) JUG_ROJA = gc_real;
    } else {
        int v = JUG_VIDA + c; if (v > JUG_VIDA_MAX) v = JUG_VIDA_MAX;
        JUG_VIDA = v; if (JUG_ROJA < v) JUG_ROJA = v;
    }
    est.g_cel = 45;
    est.temblor = 14;
    msg = "GRITO DE GUARDIA!"; msg_t = 50;
}

/* temporizadores del Guardian, una vez por cuadro */
static void guardian(void)
{
    if (est.g_cel > 0) est.g_cel--;
    if (g_pend > 0) g_pend--;
    if (est.g_suelta > 0) est.g_suelta--;
    if (est.g_choque > 0) est.g_choque--;
    if (est.gremio != G_GUARDIAN || !est.en_caza) {
        est.g_med = est.g_modo = est.g_barrera = est.g_bar_max = est.g_bar_t = est.g_lleno_t = 0;
        return;
    }
    {                                                    /* bloqueo sin dano: tambien llena el medidor */
        static unsigned int tf_vis = 0, t_bloq = 0;
        static float ap = 0;
        unsigned int ahora = sceKernelGetSystemTimeLow();
        float caida = ap - JUG_AGUANTE;
        int ev = 0;
        ap = JUG_AGUANTE;
        if (t_filo != tf_vis) { tf_vis = t_filo; ev = 1; }              /* el filo bajo */
        if (caida >= 6.0f && caida <= 240.0f) ev = 1;                   /* o se gasto aguante */
        if (ev && !t_bloq && ahora - r_t < 250000) t_bloq = ahora;
        if (t_bloq && ahora - t_bloq > 250000) {
            unsigned int tb = t_bloq;
            t_bloq = 0;
            if (tb - t_golpe > 150000 && tb - t_gv > 400000 && ahora - t_gv > 400000 && est.g_med < G_TOPE) {
                int fill = 15 * (100 + est.prog[G_GUARDIAN].p[P_DRENAR] * 3) / 100;
                est.g_med += fill;
                if (est.g_med > G_TOPE) est.g_med = G_TOPE;
                est.g_choque = 20;
                est.g_ult = fill;
                est.d_bloq++;
                muro_firme();
            }
        }
    }
    if (est.g_modo == 2) {
        if (!(est.g_bar_t % 30) && JUG_VIDA > 0) {                /* cura 1 de vida por segundo */
            int v = JUG_VIDA + 1;
            if (v > JUG_VIDA_MAX) v = JUG_VIDA_MAX;
            JUG_VIDA = v;
            if (JUG_ROJA < v) JUG_ROJA = v;
        }
        if (--est.g_bar_t <= 0) est.g_modo = 0;
    }
    if (est.g_modo == 1) {                               /* armada: 20 s para soltarla, no se pierde nada */
        if (++est.g_lleno_t > 600) { est.g_modo = 0; est.g_lleno_t = 0; msg = "FURIA APAGADA"; msg_t = 45; }
    } else if (est.g_modo == 0 && est.g_med >= G_TOPE && nivel_guardian(&est) < 20) {
        if (++est.g_lleno_t > 450) {                     /* lleno y sin usar 15 s: se vacia */
            est.g_med = 0; est.g_lleno_t = 0; msg = "MEDIDOR PERDIDO"; msg_t = 45;
        }
    } else if (est.g_modo == 0) est.g_lleno_t = 0;
}

/* ---------- SAMURAI ---------- */
static int s_armado = 0;                  /* desenfunde listo (cuadros para acertar) */
static int s_sang_m = 0;                  /* cuadros de sangrado que quedan */
static int s_corte = 0;                   /* cortes por soltar */
static int cd_conc = 0;                   /* recarga del tajo concentrado */
static float ag_s = 0;
static unsigned int t_sa = 0;             /* ultimo golpe de ataque (triangulo o circulo) */
static unsigned int s_obj = 0;            /* ultimo monstruo que golpeaste */
static int s_lock = 0, s_lock_hp = 0;     /* vida bloqueada tras el contraataque */
static int s_inf = 0, s_real = 0, s_infv = 0;   /* postura: vida real guardada y vida visible inflada */
static int s_enf = 0;                     /* has guardado el arma (cuadrado) desde el ultimo desenfunde */

/* dano directo al jefe mostrado: nunca lo mata y no cuenta como dano tuyo */
static int sam_dano(int d)
{
    unsigned int m = s_obj;
    int hp;
    if (!m || !valido(m) || *(volatile short *)(m + 0x246) <= 1) m = monstruo;
    if (!m || !valido(m) || d <= 0) return 0;
    hp = *(volatile short *)(m + 0x246);
    if (d >= hp) d = hp - 1;
    if (d <= 0) return 0;
    *(volatile short *)(m + 0x246) = hp - d;
    if (m == monstruo) est.hp -= d;
    return d;
}

static void samurai_sangrado(void)
{
    s_sang_m = 300;
}

/* Dash: esquive largo. Avanza 8 cuadros seguidos hacia donde mira el jugador (sin trig: el juego
   guarda la direccion como vector). Se mueve tambien la posicion anterior (C40/C48) para que el
   motor no vea un salto brusco */
#define JUG_PREVX (*(volatile float *)0x09649C40)
#define JUG_PREVZ (*(volatile float *)0x09649C48)
static float s_dash_dx = 0, s_dash_dz = 0, s_ult_x = 0, s_ult_z = 0;
static int s_dash_ok = 0;
static float raiz(float n)                              /* sin libm: Newton */
{
    float x = n > 1.0f ? n : 1.0f;
    int i;
    for (i = 0; i < 8; i++) x = 0.5f * (x + n / x);
    return x;
}

static void samurai_dash(void)
{
    const Prog *g = &est.prog[G_SAMURAI];
    float dx = JUG_POSX - s_ult_x, dz = JUG_POSZ - s_ult_z, n = dx * dx + dz * dz, k;
    if (est.gremio != G_SAMURAI || !est.en_caza) return;
    if (nivel_samurai(&est) < 20) { msg = "DASH: NIVEL 20"; msg_t = 45; return; }
    if (s_dash_cd > 0) { msg = "DASH EN RECARGA"; msg_t = 30; return; }
    if (JUG_AGUANTE < 90) { msg = "FALTA AGUANTE"; msg_t = 30; return; }
    if (n > 4.0f && n < 90000.0f) {                      /* hacia donde te estabas moviendo */
        k = raiz(n); dx /= k; dz /= k; s_dash_ok = 1;
    } else {                                             /* quieto: hacia donde miras */
        float mx = JUG_MIRA_X, mz = JUG_MIRA_Z, m = mx * mx + mz * mz;
        if (m < 0.25f || m > 4.0f) { msg = "DASH: SIN DIRECCION"; msg_t = 30; return; }
        dx = mx; dz = mz; s_dash_ok = 0;
    }
    k = (s_dash_ok ? 4.0f : 14.0f) + g->p[1] * 0.1f;    /* empuje por cuadro (corriendo ya ayuda la velocidad) */
    s_dash_dx = dx * k;
    s_dash_dz = dz * k;
    s_dash_f = 16;
    JUG_AGUANTE -= 90;                                   /* 15 puntos */
    s_dash_cd = 90;
    est.temblor = 10;
    msg = "DASH!"; msg_t = 35;
}

static void samurai_dash_tick(void)
{
    if (s_dash_f > 0) {
        JUG_POSX += s_dash_dx;  JUG_POSZ += s_dash_dz;
        JUG_PREVX += s_dash_dx; JUG_PREVZ += s_dash_dz;
        s_dash_f--;
    }
    s_ult_x = JUG_POSX; s_ult_z = JUG_POSZ;              /* para saber hacia donde te mueves */
}

/* FURIBUNDO: Aliento (SELECT+CUADRADO) y Paso de brasa (SELECT+CRUZ) */
static void furibundo_aliento(void)
{
    int mx = JUG_VIDA_MAX, v = JUG_VIDA;
    if (est.gremio != G_FURIBUNDO || !est.en_caza || v <= 0) return;
    if (est.fur_cd[0] > 0) { msg = "ALIENTO EN RECARGA"; msg_t = 30; return; }
    if (est.imp < 30) { msg = "FALTA IMPETU"; msg_t = 30; return; }
    est.imp -= 30; est.fur_cd[0] = 150;
    v = JUG_ROJA > v ? JUG_ROJA : v;
    v += mx / 20;
    if (v > mx) v = mx;
    JUG_VIDA = v; if (JUG_ROJA < v) JUG_ROJA = v;
    est.temblor = 8; msg = "ALIENTO!"; msg_t = 40;
}

static void furibundo_ejecucion(void)
{
    unsigned int mo = monstruo;
    int hp, mx, ex, rk = est.rg / 20 > 4 ? 4 : est.rg / 20;
    if (est.gremio != G_FURIBUNDO || !est.en_caza || !mo || !valido(mo)) return;
    if (est.imp < 40) { msg = "FALTA IMPETU"; msg_t = 30; return; }
    if (*(volatile short *)(mo + 0xBC2) > 0) { msg = "NO ESTA AGOTADO"; msg_t = 30; return; }
    hp = *(volatile short *)(mo + 0x246); mx = *(volatile short *)(mo + 0x288);
    if (hp <= 1) return;
    ex = mx * (12 + rk * 3) / 100;
    if (ex >= hp) ex = hp - 1;
    *(volatile short *)(mo + 0x246) = hp - ex;
    *(volatile short *)(mo + 0xBC2) = 150;
    est.imp -= 40; est.temblor = 30; est.flash = 12; est.rg += 10; if (est.rg > 100) est.rg = 100;
    msg = "EJECUCION!"; msg_t = 60;
}

static void furibundo_paso(void)
{
    float dx = JUG_POSX - s_ult_x, dz = JUG_POSZ - s_ult_z, n = dx * dx + dz * dz, k;
    if (est.gremio != G_FURIBUNDO || !est.en_caza) return;
    if (est.fur_cd[1] > 0) { msg = "PASO EN RECARGA"; msg_t = 30; return; }
    if (est.imp < 20) { msg = "FALTA IMPETU"; msg_t = 30; return; }
    if (n > 4.0f && n < 90000.0f) { k = raiz(n); dx /= k; dz /= k; k = 4.0f; }
    else {
        float mx = JUG_MIRA_X, mz = JUG_MIRA_Z, m = mx * mx + mz * mz;
        if (m < 0.25f || m > 4.0f) { msg = "PASO: SIN DIRECCION"; msg_t = 30; return; }
        dx = mx; dz = mz; k = 14.0f;
    }
    s_dash_dx = dx * k; s_dash_dz = dz * k; s_dash_f = 16;
    est.imp -= 20; est.fur_cd[1] = 60;
    est.temblor = 10; msg = "PASO DE BRASA!"; msg_t = 35;
}

/* ===== ASESINO: ritmo ===== */
static unsigned int t_a_golpe = 0;
static void dano_directo(int d)
{
    unsigned int m = monstruo;
    int hp;
    if (!valido(m) || !en_mi_zona()) return;
    hp = leer16(m + 0x246);
    if (hp > d + 1) *(volatile short *)(m + 0x246) = hp - d;
}

/* Paso fantasma: si te iban a golpear, desapareces y reapareces detras (el cuerpo se sustituye) */
static float a_tx = 0, a_tz = 0;
static int a_tp = 0, a_elec = 0;      /* a_elec: los kunais de este lanzamiento electrocutan (50 % de suerte en Modo Sombra) */
static void asesino_kawarimi(void)
{
    float mx = JUG_DIR_X, mz = JUG_DIR_Z, mm = mx * mx + mz * mz, dx = 0, dz = 0;
    if (mm > 0.01f) { float k = raiz(mm); dx = -mx / k * 85.0f; dz = -mz / k * 85.0f; }   /* hacia atras, aunque el vector no sea unitario */
    else {                                               /* sin vector de mirada: contra tu movimiento; si no, hacia atras fijo */
        float vx = JUG_POSX - s_ult_x, vz = JUG_POSZ - s_ult_z, vv = vx * vx + vz * vz;
        if (vv > 1.0f) { float k = raiz(vv); dx = -vx / k * 85.0f; dz = -vz / k * 85.0f; }
        else dx = 85.0f;
    }
    if (est.a_danza > 0) { dx *= 2.5f; dz *= 2.5f; est.a_ult = 900; }   /* Modo Sombra: esquive mucho mas largo + 15 s de ultravelocidad */
    a_tx = JUG_POSX + dx * 3.0f; a_tz = JUG_POSZ + dz * 3.0f;   /* destino: se fija varios cuadros para vencer el retroceso del golpe */
    a_tp = est.a_danza > 0 ? 6 : 14;
    est.a_humo = 24;
    est.a_bomba = 30;                                    /* deja una mini bomba donde te golpearon */
    est.a_fant = 0;
    est.a_ritmo += 20; if (est.a_ritmo > 100) est.a_ritmo = 100;
    est.temblor = 14;
    if (est.a_danza > 0) est.a_ritmo = 100;
    msg = "KAWARIMI!"; msg_t = 40;
}

/* los kunais envenenan: suben el contador de veneno del monstruo (+0x23C, maximo +0x252) */
static void envenena(int n)
{
    unsigned int m = monstruo;
    int cur, max;
    if (!valido(m) || !en_mi_zona()) return;
    cur = *(volatile unsigned short *)(m + 0x23C);
    max = *(volatile unsigned short *)(m + 0x252);
    if (max <= 0 || max > 5000) return;
    cur += n;
    if (cur > max) cur = max;
    *(volatile unsigned short *)(m + 0x23C) = (unsigned short)cur;
}

/* en Modo Sombra los kunais paralizan (contador de paralisis +0x25A, maximo +0x258) */
static void paraliza(int n)
{
    unsigned int m = monstruo;
    int cur, max;
    if (!valido(m) || !en_mi_zona()) return;
    cur = *(volatile unsigned short *)(m + 0x25A);
    max = *(volatile unsigned short *)(m + 0x258);
    if (max <= 0 || max > 5000) return;
    cur += n;
    if (cur > max) cur = max;
    *(volatile unsigned short *)(m + 0x25A) = (unsigned short)cur;
}

/* tu golpe: devuelve cuanto dano se le quita (dano bajo y constante); con la Danza pega entero */
static int asesino_golpe(int dmg)
{
    est.a_ritmo += est.a_danza > 0 ? 0 : 4;
    if (est.a_ritmo > 100) est.a_ritmo = 100;
    t_a_golpe = sceKernelGetSystemTimeLow();
    if (est.a_ritmo >= 30) est.a_sang = 180;             /* sangrado que se acumula con los golpes */
    return est.a_danza > 0 ? dmg * 50 / 100 : dmg * 70 / 100;   /* devuelve al monstruo lo que sobra: pega 30 % (50 % en Modo Sombra) */
}

static void asesino_hab(int cual)
{
    int niv = nivel_asesino(&est);
    if (!est.en_caza) return;
    if (cual == 0) {
        if (niv < 5) { msg = "KUNAIS: NIVEL 5"; msg_t = 45; return; }
        if (est.a_cd[0] > 0) { msg = "EN RECARGA"; msg_t = 30; return; }
        est.a_kuni = est.a_danza > 0 ? 54 : 36; est.a_cd[0] = est.a_danza > 0 ? 250 : 450; a_elec = est.a_danza > 0 && ((sceKernelGetSystemTimeLow() >> 5) & 1); msg = a_elec ? "KUNAIS ELECTRICOS!" : "KUNAIS!"; msg_t = 35;
    } else if (cual == 1) {
        if (niv < 10) { msg = "PASO FANTASMA: NIVEL 10"; msg_t = 45; return; }
        if (est.a_cd[1] > 0) { msg = "EN RECARGA"; msg_t = 30; return; }
        est.a_fant = est.a_danza > 0 ? 120 : 75; est.a_cd[1] = est.a_danza > 0 ? 150 : 300; msg = "PASO FANTASMA: ESPERA EL GOLPE"; msg_t = 45;
    } else if (cual == 2) {
        float dx = JUG_POSX - s_ult_x, dz = JUG_POSZ - s_ult_z, n = dx * dx + dz * dz, k;
        if (niv < 15) { msg = "DASH: NIVEL 15"; msg_t = 45; return; }
        if (est.a_cd[2] > 0) { msg = "DASH EN RECARGA"; msg_t = 30; return; }
        if (JUG_AGUANTE < 30 && est.a_danza <= 0) { msg = "FALTA AGUANTE"; msg_t = 30; return; }
        if (n > 4.0f && n < 640000.0f) { k = raiz(n); dx /= k; dz /= k; s_dash_ok = 1; }
        else {
            float mx = JUG_DIR_X, mz = JUG_DIR_Z, mm = mx * mx + mz * mz;
            if (mm < 0.01f) { msg = "DASH: SIN DIRECCION"; msg_t = 30; return; }
            k = raiz(mm); dx = mx / k; dz = mz / k; s_dash_ok = 0;
        }
        if (est.a_danza > 0) {                           /* Modo Sombra: teletransporte hacia delante + 5 s de ultravelocidad */
            float fx = JUG_DIR_X, fz = JUG_DIR_Z, ff = fx * fx + fz * fz;
            if (ff > 0.01f) { k = raiz(ff); dx = fx / k; dz = fz / k; }   /* hacia donde mira el cazador */
            a_tx = JUG_POSX + dx * 650.0f; a_tz = JUG_POSZ + dz * 650.0f; a_tp = 3;
            est.a_humo = 24; est.a_ult = 300; est.a_cd[2] = 60; est.temblor = 10;
            msg = "SALTO DE SOMBRA!"; msg_t = 35;
            return;
        }
        k = s_dash_ok ? 10.0f : 28.0f;
        s_dash_dx = dx * k; s_dash_dz = dz * k; s_dash_f = 20;
        JUG_AGUANTE -= 30; est.a_cd[2] = 60; est.temblor = 8;
        msg = "DASH DE SOMBRA"; msg_t = 30;
    } else {
        if (niv < 20) { msg = "MODO SOMBRA: NIVEL 20"; msg_t = 45; return; }
        if (est.a_danza > 0) return;
        if (est.a_ritmo < 100) { msg = "RITMO INCOMPLETO"; msg_t = 45; return; }
        est.a_danza = 1; est.temblor = 12; msg = "MODO SOMBRA!"; msg_t = 60;
    }
}

static void asesino_tick(void)
{
    static int f = 0;
    unsigned int ahora = sceKernelGetSystemTimeLow();
    int i;
    if (est.gremio != G_ASESINO || !est.en_caza) {
        est.a_ult = est.a_ritmo = est.a_fant = est.a_danza = est.a_kuni = est.a_sang = est.a_humo = est.a_bomba = est.a_expl = 0;
        a_tp = 0;
        return;
    }
    f++;
    if (est.a_fant > 0) est.a_fant--;
    if (est.a_humo > 0) est.a_humo--;
    if (est.a_expl > 0) est.a_expl--;
    if (est.a_bomba > 0 && --est.a_bomba == 0) {         /* la bomba explota */
        dano_directo((est.max * (20 + est.prog[G_ASESINO].p[3]) / 1000 + 20) * (est.a_danza > 0 ? 3 : 2) / 2);
        est.a_expl = 12; est.temblor = 16; msg = "BOOM!"; msg_t = 30;
    }
    if (a_tp > 0) {                                      /* mantiene la posicion destino sobre todas las copias */
        static const unsigned int CX[5] = { 0x09649910, 0x09649950, 0x09649960, 0, 0 };
        static const unsigned int CZ[5] = { 0x09649918, 0x09649958, 0x09649968, 0x09649A08, 0 };
        int k;
        JUG_POSX = a_tx; JUG_POSZ = a_tz; JUG_PREVX = a_tx; JUG_PREVZ = a_tz;
        for (k = 0; k < 3; k++) *(volatile float *)CX[k] = a_tx;
        for (k = 0; k < 4; k++) *(volatile float *)CZ[k] = a_tz;
        a_tp--;
    }
    for (i = 0; i < 3; i++) if (est.a_cd[i] > 0) est.a_cd[i]--;
    if (est.a_ult > 0) est.a_ult--;
    if (est.a_danza > 0) est.a_ritmo = 100;              /* en Modo Sombra la barra no baja hasta que te golpeen */
    else if (est.a_ritmo >= 100 && nivel_asesino(&est) >= 20) { est.a_danza = 1; est.temblor = 12; msg = "MODO SOMBRA!"; msg_t = 60; }
    else if (ahora - t_a_golpe > 3000000 && !(f % 30) && est.a_ritmo > 0) est.a_ritmo -= 3;
    if (est.a_ritmo < 0) est.a_ritmo = 0;
    if (est.a_sang > 0) { est.a_sang--; if (!(f % 15)) dano_directo(est.max / (1500 - est.prog[G_ASESINO].p[4] * 70) + 1); }
    if (est.a_kuni > 0) {
        est.a_kuni--;
        if (!(f % 6)) { dano_directo((est.max * (5 + est.prog[G_ASESINO].p[3] / 2) / 1000 + 2) * (est.a_danza > 0 ? 3 : 2) / 2); if (a_elec) paraliza(30 + est.prog[G_ASESINO].p[3] * 4); else envenena(25 + est.prog[G_ASESINO].p[3] * 4); est.a_ritmo += 2; if (est.a_ritmo > 100) est.a_ritmo = 100; t_a_golpe = ahora; }
    }
}


/* ===== LUCKY: la suerte decide ===== */
static const short LK_ACT[8] = { 36, 60, 0, 240, 0, 300, 240, 30 };
static unsigned int lk_seed = 0x2545F491;
static int lk_rnd(int n)
{
    lk_seed ^= lk_seed << 13; lk_seed ^= lk_seed >> 17; lk_seed ^= lk_seed << 5;
    return (int)((lk_seed >> 4) % (unsigned int)n);
}

static int lucky_pot(void)                              /* 77 % de potencia, sube con el nivel hasta 100 % */
{
    int lv = nivel_lucky(&est), p;
    if (lv < 1) lv = 1;
    p = 77 + (lv - 1) * 23 / 20;
    return p > 100 ? 100 : p;
}

static int lk_act_id(int id)
{
    int k;
    for (k = 0; k < 4; k++) if ((est.l_hab[k] & 7) == id && est.l_act[k] > 0) return est.l_act[k];
    return 0;
}

static int lucky_attr(int tipo)                         /* porcentaje total de un atributo (tirada + maldiciones) */
{
    int i, s = 0;
    if (est.gremio != G_LUCKY || !est.l_rolled) return 0;
    for (i = 0; i < 3; i++) if (est.l_at[i] == tipo) s += est.l_av[i];
    for (i = 0; i < 2; i++) {
        int b = est.l_bm[i];
        if (b == 3 && tipo == 0) s -= 7;
        if (b == 4 && tipo == 2) s -= 7;
        if (b == 5 && tipo == 1) s -= 7;
        if (b == 6 && tipo == 3) s -= 7;
    }
    return s;
}

static float lucky_vel(void)
{
    float f = 1.0f + lucky_attr(3) / 100.0f;
    if (lk_act_id(6) > 0) f *= 1.0f + 0.6f * lucky_pot() / 100.0f;
    if (f < 0.5f) f = 0.5f;
    if (f > 2.2f) f = 2.2f;
    return f;
}

static void lucky_vida(void)
{
    int d;
    if (!hp_ok) return;
    if (!est.en_caza) { hp_mult(256); return; }
    d = lucky_attr(2);
    if (d > 90) d = 90;
    if (d < -90) d = -90;
    hp_mult(lk_act_id(1) > 0 ? 0 : 256 * (100 - d) / 100);
}

static void lucky_tirar(void)
{
    int i, j, id, dup;
    lk_seed ^= sceKernelGetSystemTimeLow() | 1;
    for (i = 0; i < 4; i++) {
        do {
            id = lk_rnd(8); dup = 0;
            for (j = 0; j < i; j++) if (est.l_hab[j] == id) dup = 1;
        } while (dup);
        est.l_hab[i] = id; est.l_cd[i] = 0; est.l_act[i] = 0;
    }
    for (i = 0; i < 3; i++) {
        do {
            id = lk_rnd(5); dup = 0;
            for (j = 0; j < i; j++) if (est.l_at[j] == id) dup = 1;
        } while (dup);
        est.l_at[i] = id;
        est.l_av[i] = lk_rnd(37) * 5 - 90;                /* de -90 a +90 */
    }
    est.l_bm[0] = est.l_bm[1] = 0;
    for (i = 0; i < 2; i++) if (lk_rnd(100) < 12) {       /* pequena posibilidad de bendicion o maldicion */
        int r = 1 + lk_rnd(6);
        if (i == 1 && r == est.l_bm[0]) r = 0;
        est.l_bm[i] = r;
    }
    est.l_anim = 150; est.l_suerte = 0; est.l_jack = 0; est.l_rolled = 1;
}

static void lucky_reroll(void)
{
    if (!est.en_caza || est.l_re <= 0 || est.l_anim > 0) { if (est.en_caza) { msg = est.l_re <= 0 ? "YA TIRASTE DE NUEVO" : "ESPERA"; msg_t = 40; } return; }
    est.l_re--;
    lucky_tirar();
    msg = "OTRA TIRADA!"; msg_t = 40;
}

static void lucky_hab(int k)
{
    int id = est.l_hab[k] & 7, pot = lucky_pot();
    if (!est.en_caza || !est.l_rolled || est.l_anim > 0) return;
    if (est.l_cd[k] > 0 || est.l_act[k] > 0) { msg = "EN RECARGA"; msg_t = 30; return; }
    if (id == 4) {                                          /* CURA */
        int v = JUG_VIDA + JUG_VIDA_MAX / 4 * pot / 100;
        if (v > JUG_VIDA_MAX) v = JUG_VIDA_MAX;
        JUG_VIDA = v; if (JUG_ROJA < v) JUG_ROJA = v;
        msg = "CURA DE LA SUERTE"; msg_t = 35;
    } else if (id == 2) {                                   /* SALTO */
        float fx = JUG_DIR_X, fz = JUG_DIR_Z, ff = fx * fx + fz * fz, kk;
        if (ff < 0.01f) { msg = "SALTO: SIN DIRECCION"; msg_t = 30; return; }
        kk = raiz(ff);
        s_dash_dx = fx / kk * 14.0f * pot / 100; s_dash_dz = fz / kk * 14.0f * pot / 100; s_dash_f = 16;
        est.temblor = 8; msg = "SALTO!"; msg_t = 30;
    } else {
        est.l_act[k] = LK_ACT[id];
        msg = LK_NOM[id]; msg_t = 35;
    }
    est.l_cd[k] = LK_CD[id];
}

/* tu golpe: devuelve el porcentaje de dano extra (negativo: se devuelve al monstruo) */
static int lucky_golpe(int dmg)
{
    int pct = lucky_attr(1), i;
    unsigned int ahora = sceKernelGetSystemTimeLow();
    if (lk_act_id(5) > 0) pct += 50 * lucky_pot() / 100;
    for (i = 0; i < 2; i++) if (est.l_bm[i] == 1) pct += 200;      /* bendicion: triple dano */
    if (est.l_jack > 0) pct += 600;                                /* 777: dano x7 */
    for (i = 0; i < 2; i++) if (est.l_bm[i] == 2) est.l_oro += dmg;  /* bendicion: el dano se hace dinero */
    est.l_suerte += 3;
    if (est.l_suerte >= 100) {
        est.l_suerte = 0;
        if (lk_rnd(100) < 7) { est.l_jack = 300; est.temblor = 20; msg = "JACKPOT 777!"; msg_t = 60; }
        else {
            int v = JUG_VIDA + JUG_VIDA_MAX / 20;
            if (v > JUG_VIDA_MAX) v = JUG_VIDA_MAX;
            JUG_VIDA = v; if (JUG_ROJA < v) JUG_ROJA = v;
            msg = "SUERTE: +VIDA"; msg_t = 30;
        }
    }
    (void)ahora;
    return pct < -90 ? -90 : pct;
}

static void lucky_tick(void)
{
    static int dentro = 0, f = 0;
    int k, pot = lucky_pot();
    if (est.gremio != G_LUCKY || !est.en_caza) {
        if (dentro && est.l_oro > 0) {                      /* fin de la caza: el dano se convierte en dinero */
            int z = est.l_oro > 99999 ? 99999 : est.l_oro;
            if (DINERO >= 0 && DINERO <= 9999999) DINERO = DINERO + z > 9999999 ? 9999999 : DINERO + z;
            msg = "DANO CONVERTIDO EN ZENNY"; msg_t = 90;
        }
        if (dentro) { est.l_oro = 0; est.l_anim = 0; est.l_jack = 0; est.l_suerte = 0; for (k = 0; k < 4; k++) est.l_act[k] = est.l_cd[k] = 0; }
        dentro = 0;
        if (est.gremio != G_LUCKY) est.l_rolled = 0;
        return;
    }
    if (!dentro) { dentro = 1; est.l_re = 1; lucky_tirar(); }
    f++;
    if (est.l_anim > 0) est.l_anim--;
    if (est.l_jack > 0) est.l_jack--;
    for (k = 0; k < 4; k++) {
        int id = est.l_hab[k] & 7;
        if (est.l_cd[k] > 0) est.l_cd[k]--;
        if (est.l_act[k] > 0) {
            est.l_act[k]--;
            if (id == 0 && !(f % 6)) dano_directo(est.max * 5 / 1000 * pot / 100 + 2);
            else if (id == 3 && !(f % 15)) dano_directo(est.max * pot / 70000 + 1);
            else if (id == 7 && est.l_act[k] == 0) {
                dano_directo(est.max * 25 / 1000 * pot / 100 + 20);
                est.temblor = 14; msg = "BOOM!"; msg_t = 30;
            }
        }
    }
}

/* ===== MONSTRUO ALFA: mas vida, mas grande, ira larga, pega mas y da mejor premio ===== */
static void alfa_tick(void)
{
    static int decidido = 0;
    unsigned int t0 = *(volatile unsigned int *)TABLA_MONSTRUOS;
    int hp, mx;
    if (!est.en_caza) { decidido = 0; est.alfa_on = 0; return; }
    if (!valido(t0)) return;
    hp = leer16(t0 + 0x246); mx = leer16(t0 + 0x288);
    if (!decidido && mx > 0 && hp * 10 >= mx * 9) {      /* monstruo recien aparecido, entero */
        decidido = 1;
        lk_seed ^= sceKernelGetSystemTimeLow() | 1;
        if (est.alfa == 2 || (est.alfa == 1 && lk_rnd(100) < 45)) {
            int nm = mx * 2 > 32000 ? 32000 : mx * 2, nh = hp * 2 > nm ? nm : hp * 2;
            *(volatile short *)(t0 + 0x288) = (short)nm;
            *(volatile short *)(t0 + 0x246) = (short)nh;
            est.alfa_on = 1; est.temblor = 24;
            msg = "MONSTRUO ALFA!"; msg_t = 120;
        }
    }
    if (est.alfa_on && mx > 0) {
        if (est.mod[1] == 0) *(volatile unsigned int *)(t0 + 0xD0) = 0x3FB33333;   /* 1.4 veces mas grande */
        if (*(volatile unsigned char *)(t0 + 0xBCA) && *(volatile unsigned short *)(t0 + 0xBC8) < 300)
            *(volatile unsigned short *)(t0 + 0xBC8) = 600;                          /* la ira dura mucho mas */
    }
}

/* tu golpe: devuelve el dano extra (desenfunde, tajo concentrado, sangrado, ki) */
/* un corte de Sakura: lo cuenta el filo O el dano al monstruo (el que llegue primero; nunca los dos) */
static unsigned int t_corte = 0;
static void contar_corte(unsigned int ahora)
{
    if (ahora - t_corte < 70000) return;
    t_corte = ahora;
    if (est.s_cortes < 30) est.s_cortes++;
    samurai_sangrado();
}

/* aura (guia MHP3rd): blanca x1.05 5 min, amarilla x1.10 3 min, roja x1.30 1 min; baja un nivel al agotarse */
static const int AURA_PCT[4] = { 0, 5, 10, 30 };
static const int AURA_DUR[4] = { 0, 9000, 5400, 1800 };
static void aura_sube(void)
{
    if (est.s_aura < 3) est.s_aura++;
    est.s_aura_dur = est.s_aura_t = AURA_DUR[est.s_aura];
    msg = est.s_aura == 1 ? "AURA BLANCA" : est.s_aura == 2 ? "AURA AMARILLA" : "AURA ROJA!"; msg_t = 60;
}

static int samurai_golpe(int dmg, int max, unsigned int m)
{
    const Prog *g = &est.prog[G_SAMURAI];
    int extra = 0;
    s_obj = m;
    if (est.s_modo == 0 && max > 0) { est.s_ki += dmg * 400 / max; if (est.s_ki > 100) est.s_ki = 100; }   /* ki segun el dano */
    if (est.s_modo == 1) contar_corte(sceKernelGetSystemTimeLow());
    if (est.s_conc > 0) {                                /* tajo concentrado */
        extra += dmg * (300 + g->p[4] * 10) / 100 + max * 3 / 100;
        est.s_conc = 0;
        cd_conc = 600;
        est.s_ult = extra + dmg;
        est.s_tajo = 10;
        est.s_tx++;
        est.temblor = 24;
        msg = "TAJO CONCENTRADO!"; msg_t = 45;
        aura_sube();
    }
    if (est.s_aura > 0) extra += dmg * AURA_PCT[est.s_aura] / 100;
    if (s_armado > 0) {                                  /* desenfunde */
        extra += dmg * 120 / 100 + max / 100;
        s_armado = 0;
        est.s_desenf = 24;
        est.temblor = 14;
        msg = "DESENFUNDE!"; msg_t = 40;
    }
    return extra;
}

/* cada golpe tuyo (baja el filo sin guardia): ki, cortes y sangrado con cualquier monstruo */
static void evento_golpe(unsigned int ahora)
{
    static unsigned int tf_ev = 0;
    if (t_filo == tf_ev) return;
    tf_ev = t_filo;
    if (!est.en_caza) return;
    if (ahora - r_t < 250000) { est.d_filo++; return; }           /* guardia */
    est.d_golpes++;
    if (est.gremio == G_SAMURAI) {
        if (est.s_modo == 0) { est.s_ki += 4; if (est.s_ki > 100) est.s_ki = 100; }
        if (est.s_modo == 1) contar_corte(ahora);
        if (nivel_samurai(&est) >= 20) samurai_sangrado();       /* Muramasa */
    } else if (est.gremio == G_GUARDIAN && est.g_modo == 1) {
        g_pend = 12;                                             /* la Furia sale con este golpe */
    } else if (est.gremio == G_GUARDIAN && est.g_med < G_TOPE && est.g_modo == 0) {
        est.g_med += 3 * (100 + est.prog[G_GUARDIAN].p[P_DRENAR] * 3) / 100;
        if (est.g_med > G_TOPE) est.g_med = G_TOPE;
    }
}

/* la Furia: golpe igual a la defensa acumulada; gasta el aguante del monstruo. Devuelve el dano extra */
static int guardian_libera(unsigned int m, int max, int hp)
{
    const Prog *g = &est.prog[G_GUARDIAN];
    int extra = est.g_med * 22 / 10 * (100 + g->p[P_DANO] * 5) / 100 + max / 100;
    if (extra > max * 35 / 100) extra = max * 35 / 100;     /* tope: 35% de la vida del monstruo */
    if (extra >= hp) extra = hp - 1;
    if (extra < 0) extra = 0;
    if (extra > 0) {
        *(volatile short *)(m + 0x246) = hp - extra;
        est.g_libre = extra;
    }
    *(volatile short *)(m + 0xBC2) = 0;                   /* le gasta todo el aguante */
    est.g_suelta = 45;
    est.temblor = 24;
    est.g_med = 0;
    est.g_modo = 0;
    est.g_lleno_t = 0;
    g_pend = 0;
    return extra;
}

/* Bendicion Divina: dano extra constante mientras dura, igual que Furia pero sin gastar el estado */
static int guardian_bendicion(unsigned int m, int dmg, int hp)
{
    const Prog *g = &est.prog[G_GUARDIAN];
    int extra = dmg * (15 + g->p[P_DANO]) / 100;       /* proporcional a tu golpe, no a la vida del monstruo */
    if (extra < 1) extra = 1;
    if (extra >= hp) extra = hp - 1;
    if (extra <= 0) return 0;
    *(volatile short *)(m + 0x246) = hp - extra;
    return extra;
}

static void tajo_sakura(void)
{
    if (!est.en_caza) return;
    if (nivel_samurai(&est) < 5) { msg = "SAKURA: NIVEL 5"; msg_t = 45; return; }
    if (est.s_modo != 0) return;
    if (est.s_ki < 100) { msg = "KI INCOMPLETO"; msg_t = 45; return; }
    est.s_modo = 1;
    est.s_t = 900;
    est.s_cortes = 0;
    est.s_ki = 0;
    est.temblor = 12;
    msg = "TAJO SAKURA!"; msg_t = 60;
}

static void samurai_envaina(void)
{
    if (est.s_modo != 2) return;
    est.s_modo = 3;
    est.s_t = 90;
    msg = 0; msg_t = 0;
}


static void tajo_concentrado(void)
{
    if (!est.en_caza) return;
    if (nivel_samurai(&est) < 10) { msg = "CONCENTRADO: NIVEL 10"; msg_t = 45; return; }
    if (est.s_conc > 0) return;
    if (cd_conc > 0) { msg = "RECARGANDO"; msg_t = 30; return; }
    est.s_conc = 300;
    msg = "TAJO CONCENTRADO"; msg_t = 40;
}

static void contraataque(void)
{
    const Prog *g = &est.prog[G_SAMURAI];
    if (!est.en_caza) return;
    if (nivel_samurai(&est) < 15) { msg = "CONTRAATAQUE: NIVEL 15"; msg_t = 45; return; }
    if (est.s_ctr > 0) return;
    if (est.s_ctr_cd > 0) { msg = "RECARGANDO"; msg_t = 30; return; }
    est.s_ctr = 90 + g->p[3] * 3;                        /* 3 s + 0.1 s por punto */
    est.s_ctr_cd = 750;
    msg = "POSTURA!"; msg_t = 40;
}

/* vida del Samurai: la postura anula el golpe y lo devuelve; si te hieren, el ki baja a la mitad */
static void samurai_contra(int d)
{
    int ap;
    s_lock = 24;
    s_lock_hp = s_real;
    ap = sam_dano(d * 4 + est.max * 3 / 100);
    est.s_ult = ap;
    est.s_tajo = 10;
    est.s_tx++;
    est.s_contra = 40;
    est.s_ctr = 0;
    est.s_ki += 60;                                      /* el parry es lo que mas llena el ki */
    if (est.s_ki > 100) est.s_ki = 100;
    est.temblor = 16;
    msg = "CONTRAATAQUE!"; msg_t = 50;
    if (ap > 0) ganar_xp(ap);
}

static void samurai_vida(void)
{
    int v, d;
    if (hp_ok) {                                         /* gancho de dano: la postura anula el golpe de verdad */
        static unsigned int vis = 0;
        unsigned int n = hp_hits();
        if (!en_caceria_sam()) { hp_mult(256); vis = n; vida_antes = 0; return; }
        if (n != vis) {
            int dm = hp_last();
            vis = n;
            if (est.s_ctr > 0 && dm >= 2) samurai_contra(dm);
            else if (dm >= 2 && s_lock <= 0) est.s_ki /= 2;           /* te hirieron: el ki baja a la mitad */
        }
        if (s_lock > 0) s_lock--;
        hp_mult((est.s_ctr > 0 || s_lock > 0 || est.s_contra > 0) ? 0 : 256);
        vida_antes = JUG_VIDA;
        return;
    }

    if (s_inf) {                                         /* postura activa */
        v = JUG_VIDA;
        d = s_infv - v;
        if (d >= 2) {                                    /* te golpearon: se anula y se devuelve */
            JUG_VIDA = s_real;
            if (JUG_ROJA < s_real) JUG_ROJA = s_real;
            s_inf = 0;
            vida_antes = s_real;
            samurai_contra(d);
            return;
        }
        if (d == 1) { s_real--; s_infv = v; }            /* veneno u otros picos */
        else if (d < 0) { s_real -= d; s_infv = v; }     /* te curaste */
        if (est.s_ctr <= 1 || !en_caceria_sam()) {       /* se acabo la ventana: vida real */
            JUG_VIDA = s_real > JUG_VIDA_MAX ? JUG_VIDA_MAX : s_real;
            s_inf = 0;
            vida_antes = JUG_VIDA;
        }
        return;
    }
    if (!en_caceria()) { vida_antes = 0; return; }
    v = JUG_VIDA;
    if (s_lock > 0) {                                    /* golpes que duran varios cuadros */
        s_lock--;
        if (v < s_lock_hp) { JUG_VIDA = s_lock_hp; v = s_lock_hp; }
        if (JUG_ROJA < v) JUG_ROJA = v;
        vida_antes = v;
        return;
    }
    d = vida_antes - v;
    if (est.s_ctr > 0 && vida_antes > 0 && v > 0 && d >= 2) {   /* postura: se devuelve el golpe y contraatacas */
        s_real = vida_antes;
        JUG_VIDA = s_real;
        if (JUG_ROJA < s_real) JUG_ROJA = s_real;
        vida_antes = s_real;
        samurai_contra(d);
        return;
    }
    if (vida_antes > 0 && v > 0 && d >= 2) est.s_ki /= 2;    /* te hirieron: el ki baja a la mitad */
    vida_antes = v;
}

/* temporizadores y estados del Samurai, una vez por cuadro */
static void samurai(void)
{
    static int f_s = 0, alt = 0;
    float a, mx;
    int f;
    if (est.s_tajo > 0) est.s_tajo--;
    if (est.s_desenf > 0) est.s_desenf--;
    if (est.s_contra > 0) est.s_contra--;
    if (s_dash_cd > 0) s_dash_cd--;
    est.s_dash = s_dash_cd;
    samurai_dash_tick();
    asesino_tick();
    lucky_tick();
    alfa_tick();
    if (est.s_aura > 0 && est.en_caza && --est.s_aura_t <= 0) {      /* se agota: baja un nivel */
        est.s_aura--;
        est.s_aura_dur = est.s_aura_t = AURA_DUR[est.s_aura];
        msg = est.s_aura ? "AURA BAJA" : "AURA PERDIDA"; msg_t = 40;
    }
    if (est.gremio != G_SAMURAI || !est.en_caza) {
        est.s_ki = est.s_modo = est.s_t = est.s_cortes = est.s_ctr = est.s_ctr_cd = est.s_conc = 0;
        est.s_sang = 0;
        est.s_aura = est.s_aura_t = est.s_aura_dur = 0;
        s_sang_m = s_armado = s_corte = cd_conc = 0;
        if (s_inf) { JUG_VIDA = s_real > JUG_VIDA_MAX ? JUG_VIDA_MAX : s_real; s_inf = 0; }
        s_enf = 1;                                       /* al empezar, el arma esta guardada */
        s_armado = 0;
        f_s = 0;
        return;
    }
    {   /* bandera del juego: 0x09649B4C bit 3 = arma desenvainada (confirmada con grabacion de katana) */
        static int dr_prev = 0;
        static unsigned int t_guard = 0;
        unsigned int ya = sceKernelGetSystemTimeLow();
        int dr = (*(volatile unsigned int *)0x09649B4C & 8) != 0;
        if (!dr && dr_prev) t_guard = ya;                              /* acabas de guardar el arma */
        if (dr && !dr_prev && ya - t_guard >= 3000000) { s_armado = 90; msg = "DESENFUNDE LISTO"; msg_t = 30; }
        if (!dr && est.s_modo == 2) samurai_envaina();                 /* Sakura: guardar el arma basta */
        dr_prev = dr;
    }
    if (est.s_ctr > 0) est.s_ctr--;
    if (est.s_ctr_cd > 0) est.s_ctr_cd--;
    if (cd_conc > 0) cd_conc--;
    if (s_armado > 0) s_armado--;
    if (est.s_conc > 0 && --est.s_conc == 0) { msg = "CONCENTRADO PERDIDO"; msg_t = 40; }

    if (s_sang_m > 0) {                                  /* sangrado: un tick por segundo */
        s_sang_m--;
        if (!(s_sang_m % 30)) {
            int t = est.max * (4 + est.prog[G_SAMURAI].p[2] / 3) / 1000;
            if (t < 1) t = 1;
            sam_dano(t);
        }
    }
    est.s_sang = s_sang_m;

    switch (est.s_modo) {
    case 1:                                              /* sakura: 30 s */
        if (--est.s_t <= 0) {
            if (est.s_cortes > 0) { est.s_modo = 2; est.s_t = 300; msg = "ENVAINA EL ARMA!"; msg_t = 60; }
            else est.s_modo = 0;
        }
        break;
    case 2:                                              /* 10 s para envainar */
        if (--est.s_t <= 0) { est.s_modo = 0; est.s_cortes = 0; msg = "CORTES PERDIDOS"; msg_t = 45; }
        break;
    case 3:                                              /* 3 s de silencio */
        if (--est.s_t <= 0) { est.s_modo = 4; est.s_t = 0; s_corte = est.s_cortes; }
        break;
    case 4:                                              /* lluvia de cortes */
        if (++est.s_t >= 3) {
            int d = est.max * (12 + est.prog[G_SAMURAI].p[4] / 2) / 1000, ap;
            est.s_t = 0;
            if (d < 1) d = 1;
            ap = sam_dano(d);
            est.s_ult = ap > 0 ? ap : d;
            est.s_tajo = 8;
            est.s_tx++;
            est.temblor = 6;
            samurai_sangrado();
            if (ap > 0) ganar_xp(ap);
            if (s_corte > 0) s_corte--;
            if (est.s_cortes > 0) est.s_cortes--;
        }
        if (s_corte <= 0) { est.s_modo = 0; est.s_cortes = 0; est.s_ki = 0; s_enf = 1; msg = "SAKURA!"; msg_t = 45; }
        break;
    }

    a = JUG_AGUANTE;                                     /* cuesta menos aguante y vuelve mas rapido */
    mx = JUG_AGUANTE_MAX;
    if (a < ag_s && ag_s - a <= 240.0f) a += (ag_s - a) * 4 / 10;
    else if (a < mx && a >= ag_s) a += 0.8f;
    if (a > mx) a = mx;
    JUG_AGUANTE = a;
    ag_s = a;

    f = *(volatile short *)0x0964ACF6;                   /* el filo se gasta la mitad */
    if (f_s > 0 && f < f_s && f_s - f <= 3) {
        int lost = f_s - f, back = lost / 2;
        if (lost & 1) { alt ^= 1; back += alt; }
        if (back > 0) {
            f += back;
            *(volatile short *)0x0964ACF6 = f;
            filo_antes = f;
            est.val[5] = f;
        }
    }
    f_s = f;
}

/* estado de los tres circulos de habilidad: 0 oculta, 1 bloqueada, 2 cargando, 3 lista, 4 activa */
static void hab(int k, int e, int p, int n)
{
    est.hab_e[k] = e;
    est.hab_p[k] = p < 0 ? 0 : p > 100 ? 100 : p;
    est.hab_n[k] = n;
}

static void habilidades_est(void)
{
    int i, lv;
    for (i = 0; i < 3; i++) est.hab_e[i] = 0;
    if (!est.en_caza || est.gremio <= 0) return;
    if (est.obj_t > 0) est.obj_t--;
    if (est.gremio == G_SAMURAI) {
        const Prog *g = &est.prog[G_SAMURAI];
        lv = nivel_samurai(&est);
        if (lv < 5) hab(0, 1, 0, 5);
        else if (est.s_modo) hab(0, 4, est.s_modo == 1 ? est.s_t * 100 / 900 : est.s_modo == 2 ? est.s_t * 100 / 300 : 100, est.s_modo <= 2 ? est.s_t / 30 + 1 : 0);
        else if (est.s_ki >= 100) hab(0, 3, 100, 0);
        else hab(0, 2, est.s_ki, est.s_ki);
        if (lv < 10) hab(1, 1, 0, 10);
        else if (est.s_conc > 0) hab(1, 4, est.s_conc * 100 / 300, est.s_conc / 30 + 1);
        else if (cd_conc > 0) hab(1, 2, 100 - cd_conc * 100 / 600, cd_conc / 30 + 1);
        else hab(1, 3, 100, 0);
        if (lv < 15) hab(2, 1, 0, 15);
        else if (est.s_ctr > 0) hab(2, 4, est.s_ctr * 100 / (90 + g->p[3] * 3), (est.s_ctr + 29) / 30);
        else if (est.s_ctr_cd > 0) hab(2, 2, 100 - est.s_ctr_cd * 100 / 750, est.s_ctr_cd / 30 + 1);
        else hab(2, 3, 100, 0);
    } else if (est.gremio == G_LUCKY) {
        int k;
        for (k = 0; k < 3; k++) {
            int id = est.l_hab[k] & 7;
            if (!est.l_rolled) hab(k, 1, 0, 1);
            else if (est.l_act[k] > 0) hab(k, 4, est.l_act[k] * 100 / (LK_ACT[id] ? LK_ACT[id] : 1), est.l_act[k] / 30 + 1);
            else if (est.l_cd[k] > 0) hab(k, 2, 100 - est.l_cd[k] * 100 / LK_CD[id], est.l_cd[k] / 30 + 1);
            else hab(k, 3, 100, 0);
        }
    } else if (est.gremio == G_FURIBUNDO) {
        if (est.imp < 40 || !monstruo || *(volatile short *)(monstruo + 0xBC2) > 0) hab(0, 2, est.imp >= 40 ? 100 : est.imp * 100 / 40, est.imp >= 40 ? 0 : 40 - est.imp);
        else hab(0, 3, 100, 0);
        if (est.bz > 0) hab(1, 4, est.bz * 100 / 600, est.bz / 30 + 1);
        else if (est.imp >= IMP_COSTE) hab(1, 3, 100, 0);
        else hab(1, 2, est.imp * 100 / IMP_COSTE, IMP_COSTE - est.imp);
        if (est.fauces_on) hab(2, 4, 100, 0);
        else if (est.fauces >= 3) hab(2, 3, 100, 0);
        else hab(2, 2, est.fauces * 100 / 3, 3 - est.fauces);
    } else if (est.gremio == G_ASESINO) {
        lv = nivel_asesino(&est);
        if (lv < 5) hab(0, 1, 0, 5);
        else if (est.a_kuni > 0) hab(0, 4, est.a_kuni * 100 / 36, est.a_kuni / 6 + 1);
        else if (est.a_cd[0] > 0) hab(0, 2, 100 - est.a_cd[0] * 100 / 450, est.a_cd[0] / 30 + 1);
        else hab(0, 3, 100, 0);
        if (lv < 20) hab(1, 1, 0, 20);
        else if (est.a_danza > 0) hab(1, 4, est.a_ult > 0 ? est.a_ult * 100 / 900 : 100, est.a_ult > 0 ? est.a_ult / 30 + 1 : 0);
        else if (est.a_ritmo >= 100) hab(1, 3, 100, 0);
        else hab(1, 2, est.a_ritmo, est.a_ritmo);
        if (lv < 10) hab(2, 1, 0, 10);
        else if (est.a_fant > 0) hab(2, 4, est.a_fant * 100 / 75, est.a_fant / 30 + 1);
        else if (est.a_cd[1] > 0) hab(2, 2, 100 - est.a_cd[1] * 100 / 300, est.a_cd[1] / 30 + 1);
        else hab(2, 3, 100, 0);
    } else if (est.gremio == G_GUARDIAN) {
        lv = nivel_guardian(&est);
        if (lv < 5) hab(0, 1, 0, 5);
        else if (est.g_modo == 1) hab(0, 4, (600 - est.g_lleno_t) * 100 / 600, (600 - est.g_lleno_t) / 30);
        else if (est.g_med >= G_TOPE) hab(0, 3, 100, 0);
        else hab(0, 2, est.g_med * 100 / G_TOPE, est.g_med * 100 / G_TOPE);
        if (lv < 10) hab(1, 1, 0, 10);
        else if (est.g_modo == 2) hab(1, 4, est.g_bar_t * 100 / 900, est.g_bar_t / 30 + 1);
        else if (est.g_med * 2 >= G_TOPE) hab(1, 3, 100, 0);
        else hab(1, 2, est.g_med * 200 / G_TOPE, est.g_med * 200 / G_TOPE);
    } else if (est.gremio == G_VAMPIRO) {
        int dur = (15 + est.prog[G_VAMPIRO].p[P_DURACION]) * 30;
        lv = nivel_vampiro(&est);
        if (est.furia > 0) hab(0, 4, est.furia * 100 / dur, est.furia / 30 + 1);
        else if (est.sangre >= 100 && !est.impacto) hab(0, 3, 100, 0);
        else hab(0, 2, est.sangre, est.sangre);
        if (est.impacto > 0) hab(1, 4, est.impacto * 100 / 600, est.impacto / 30 + 1);
        else if (est.sangre >= 100 && !est.furia) hab(1, 3, 100, 0);
        else hab(1, 2, est.sangre, est.sangre);
        if (lv < 10) hab(2, 1, 0, 10);
        else if (est.furia > 0 || est.sangre >= 100) hab(2, 2, est.sangre, 0);
        else hab(2, 3, 100, 0);
    } else if (est.gremio == G_CAZADOR) {
        int total = (60 - 2 * est.prog[G_CAZADOR].p[3]) * 30;
        lv = nivel_cazador(&est);
        if (est.danza > 0) hab(0, 4, est.danza * 100 / 240, est.danza / 30 + 1);
        else if (est.nv_racha == 3) hab(0, 3, 100, 0);
        else hab(0, 2, est.racha * 5, 0);
        if (est.cargas > 0) hab(1, 3, 100, 0);
        else hab(1, 2, 100 - est.espera * 100 / (total > 0 ? total : 1), (est.espera + 29) / 30);
        if (lv < 20) hab(2, 1, 0, 20);
        else if (est.reserva_usada) hab(2, 2, 0, 0);
        else hab(2, 3, 100, 0);
    }
    {   /* cuantos objetivos hay y cual miras */
        int idx[6], n = lista_objetivos(idx), k;
        volatile unsigned int *t = (volatile unsigned int *)TABLA_MONSTRUOS;
        est.obj_n = n;
        est.obj_i = 0;
        for (k = 0; k < n; k++) if (t[idx[k]] == monstruo) est.obj_i = k + 1;
        est.obj_fijo = LOCK_ACTIVO == 1;
        {   static int pl = -1, pa = -1;
            if (LOCK_INDICE != pl || LOCK_ACTIVO != pa) { if (pl >= 0) est.obj_t = 75; pl = LOCK_INDICE; pa = LOCK_ACTIVO; }
        }
        est.obj_nombre = monstruo && valido(monstruo) ? nombre_de(monstruo) : "";
    }
}

/* racha, preparacion, danza, escudo y recargas: una vez por cuadro */
static void cazador(void)
{
    static int vida = 0, pocion = -1, piedra = -1, filete = -1;
    static float ag = 0;
    int caz = est.gremio == G_CAZADOR, max = caz && nivel_cazador(&est) >= 15 ? 2 : 1, v, d;

    {                                                    /* minutos de caza y dano recibido */
        static int cuadros = 0, pv = 0;
        if (!est.en_caza) { est.herido = 0; pv = 0; cuadros = 0; }
        else {
            if (++cuadros >= 1800) { cuadros = 0; suma_s(S_MIN, 1); }
            if (pv > 0 && JUG_VIDA < pv) est.herido = 1;
            pv = JUG_VIDA;
        }
        if (!(est.reloj % 30)) revisar_logros();
        if (lg_sucio && !est.en_caza && !(est.reloj % 900)) guardar_logros();
    if (mae_sucio && !est.en_caza && !(est.reloj % 900)) guardar_maestria();
    }
    if (est.espera > 0 && --est.espera == 0) est.cargas++;
    if (est.cargas > max) est.cargas = max;
    if (est.cargas < max && !est.espera)
        est.espera = (60 - 2 * est.prog[G_CAZADOR].p[3]) * 30;
    if (est.subio_racha > 0) est.subio_racha--;
    if (est.roto > 0) est.roto--;
    if (est.estallido > 0) est.estallido--;

    if (!caz || !est.en_caza) {
        est.aire = est.danza = est.racha = est.nv_racha = est.escudo = 0;
        est.afilado = est.filete = est.acumulado = 0;
        vida = 0;
        pocion = piedra = filete = -1;
        return;
    }

    /* golpe recibido: se rompe la racha; el escudo paga primero */
    v = JUG_VIDA;
    d = vida - v;
    if (vida > 0 && d >= 2) {
        /* bloqueo: poco dano y ademas se gasto filo. La racha se conserva */
        if (d * 100 <= JUG_VIDA_MAX * 15 && sceKernelGetSystemTimeLow() - t_filo < 300000) {
            msg = "BLOQUEO: RACHA A SALVO"; msg_t = 30;
        } else {
            if (est.racha >= 5) est.roto = 24;
            est.racha = est.nv_racha = 0;
        }
        if (est.escudo > 0 && v > 0) {
            int paga = d < est.escudo ? d : est.escudo;
            est.escudo -= paga;
            curar(paga);
            v = JUG_VIDA;
        }
    }

    /* preparacion: usar objetos importa (se nota al bajar la cantidad) */
    if (bolsa_valida()) {
        int p = cuantos(8), a = cuantos(91), f = cuantos(44);
        if (pocion > 0 && p < pocion) {
            curar(10);
            if (est.escudo_max && est.reserva_usada) est.escudo = est.escudo_max;
            est.comio = 45;
        }
        if (piedra > 0 && a < piedra) { est.afilado = 45 * 30; msg = "FILO PREPARADO"; msg_t = 45; }
        if (filete > 0 && f < filete) { est.filete = 20 * 30; msg = "BIEN ALIMENTADO"; msg_t = 45; }
        pocion = p; piedra = a; filete = f;
    }

    if (!est.aire_usado && nivel_cazador(&est) >= 5 && JUG_VIDA > 0 &&
        JUG_VIDA * 4 < JUG_VIDA_MAX) {
        curar(JUG_VIDA_MAX / 4);
        est.aire_usado = 1;
        est.aire = 240;                                  /* 8 segundos */
        est.comio = 45;
        msg = "SEGUNDO AIRE!"; msg_t = 60;
    }
    vida = JUG_VIDA;

    if (est.aire > 0) est.aire--;
    if (est.afilado > 0) est.afilado--;
    if (est.filete > 0) est.filete--;
    {
        float a = JUG_AGUANTE, tope = (float)JUG_AGUANTE_MAX;
        if (est.aire || est.danza || (est.filete && a < ag)) a = est.filete && !est.aire && !est.danza ? ag : tope;
        else if (est.nv_racha >= 2 && a > ag && a < tope) a += 3.0f;     /* recupera mas rapido */
        else if (a < ag && ag - a <= 120.0f && JUG_AGUANTE_MAX > 0) {   /* rodar y correr gastan menos */
            float gasto = ag - a;
            a += gasto * (est.nv_racha >= 2 ? 50 : 30) / 100.0f;
        }
        if (a > tope) a = tope;
        JUG_AGUANTE = a;
        ag = a;
    }
    if (est.danza > 0 && --est.danza == 0) {             /* estallido final */
        if (ultimo && ultimo != atrapado && es_grande(ultimo) && est.acumulado > 0) {
            int hp = leer16(ultimo + 0x246), x = est.acumulado;
            if (x >= hp) x = hp - 1;
            if (x > 0) {
                *(volatile short *)(ultimo + 0x246) = hp - x;
                est.golpe_caz = x;
                est.estallido = 45;
                est.temblor = 20;
            }
        }
        est.acumulado = est.racha = est.nv_racha = 0;
    }
}

/* dano extra del Cazador en % (m = el monstruo golpeado) */
static int pct_cazador(unsigned int m, int hp, int max)
{
    static const int R[4] = { 0, 10, 20, 35 };
    if (est.gremio != G_CAZADOR || !est.en_caza) return 0;
    return R[est.nv_racha] + (est.afilado ? 15 : 0) +
           (es_grande(m) && leer16(m + 0xBC2) == 0 ? 20 : 0) +          /* presa debil */
           (nivel_cazador(&est) >= 10 && hp * 4 < max ? 30 : 0);
}

/* numero flotante y combo */
static void anotar_golpe(int dmg, int prom, unsigned int ahora)
{
    static int n = 0;
    Golpe *g = &est.golpes[n];
    n = (n + 1) % 6;
    g->dmg = dmg;
    g->vida = 60;
    suma_s(S_GOLPES, 1);
    suma_s(S_DANO, dmg);
    sube_max(S_GOLPE, dmg);
    g->tam = dmg * 4 < prom * 3 ? 1 : dmg * 4 > prom * 5 ? 3 : 2;
    if (g->tam == 3) est.temblor = 10;
    est.combo = (est.combo && ahora - t_golpe < 4000000) ? est.combo + 1 : 1;
    t_golpe = ahora;
    sube_max(S_COMBO, est.combo);
}

static int golpe_propio(unsigned int ahora)
{
    if (usa_filo && est.val[5] > 0) return ahora - t_filo < 150000;
    return ahora - t_ataque < 1500000 && ahora - t_select > 2500000;
}

/* los demas monstruos (pequenos y otro grande): llenan la barra, dan XP y numeros */
static void otros_monstruos(unsigned int principal, unsigned int ahora)
{
    static unsigned int visto[6];
    static int vida[6], tope[6], resto = 0;
    volatile unsigned int *t = (volatile unsigned int *)TABLA_MONSTRUOS;
    int i, zona;
    if (!est.en_caza) { for (i = 0; i < 6; i++) visto[i] = 0; return; }
    if (ahora - t_filo < 150000) usa_filo = 1;
    zona = *(volatile unsigned char *)0x096499A6;
    for (i = 0; i < 6; i++) {
        unsigned int m = t[i];
        int hp, max, d, extra, pct;
        if (!valido(m)) { visto[i] = 0; continue; }
        hp = leer16(m + 0x246);
        max = leer16(m + 0x288);
        if (hp < 0) hp = 0;
        if (m != visto[i] || max != tope[i]) { visto[i] = m; tope[i] = max; vida[i] = hp; continue; }
        d = vida[i] - hp;
        vida[i] = hp;
        if (m == principal || d <= 0 || d > 2000 || max <= 0 || hp > max ||
            *(volatile unsigned char *)(m + 0xD6) != zona || !(golpe_propio(ahora) || g_pend > 0)) continue;
        pct = pct_cazador(m, hp, max);
        if (est.gremio == G_VAMPIRO) {
            const Prog *g = &est.prog[G_VAMPIRO];
            int drena = 0;
            if (nivel_vampiro(&est) >= 15) pct += (JUG_VIDA_MAX - JUG_VIDA) * 40 / JUG_VIDA_MAX;
            if (est.furia > 0) {
                pct += 50 + g->p[P_DANO] * 5 + (est.luna ? 25 : 0);
                drena = 10 + g->p[P_DRENAR] * 35 / 15;
            } else {
                if (nivel_vampiro(&est) >= 5) drena = 3;
                if (!est.impacto) {
                    resto += d * 100;                  /* 250 de dano llenan la barra */
                    est.sangre += resto / 250;
                    resto %= 250;
                    if (est.sangre > 100) est.sangre = 100;
                }
            }
            if (drena) robar_vida(d, drena);
        }
        extra = (d * pct + 50) / 100;
        if (est.gremio == G_SAMURAI && est.en_caza) extra += samurai_golpe(d, max, m);
        if (est.gremio == G_GUARDIAN && est.en_caza && est.g_modo == 1) {   /* la Furia tambien con los pequenos */
            int e2 = guardian_libera(m, max, hp - (extra < hp ? extra : hp - 1));
            extra += e2;
        }
        if (extra >= hp) extra = hp - 1;
        if (extra > 0) {
            hp -= extra;
            d += extra;
            vida[i] = hp;
            *(volatile short *)(m + 0x246) = hp;
        }
        ganar_xp(d);
        golpe_cazador(d);
        if (!es_grande(m)) suma_s(S_PEQ, 1);
        anotar_golpe(d, d, ahora);
        est.combate = 1;
        t_combate = ahora;
    }
}

/* apaga el truco Lock-On si el objetivo murio o desaparecio */
static void soltar_fijado(void)
{
    static int mal = 0;
    unsigned int m;
    if (!est.en_caza || LOCK_ACTIVO != 1 || LOCK_INDICE >= 6) { mal = 0; return; }
    m = ((volatile unsigned int *)TABLA_MONSTRUOS)[LOCK_INDICE];
    if (valido(m) && m != atrapado && leer16(m + 0x246) > 0 && leer16(m + 0x288) > 0) mal = 0;
    else if (++mal >= 15) { LOCK_ACTIVO = 0; mal = 0; }
}

/* captura: el objetivo se cumple (D pasa a 1, B 3 o 4) y el jefe sigue con vida */
static void detectar_captura(void)
{
    static int antes = 1;
    int hp;
    if (!est.en_caza) { atrapado = 0; antes = 1; est.capturado = 0; return; }
    if (!est.mis[3]) { antes = 0; atrapado = 0; return; }
    if (antes || est.mis[1] < 3 || est.mis[1] > 4) return;
    antes = 1;
    if (!ultimo || !es_grande(ultimo)) return;
    hp = leer16(ultimo + 0x246);
    if (hp <= 0 || hp * 5 > leer16(ultimo + 0x288) * 2) return;     /* mas del 40%: no */
    atrapado = ultimo;
    est.capturado = 1;
    est.resumen = 240;
    est.combate = 0;
    anotar_record(ultimo);
    caceria_fin(ultimo);
    fin_caza(1);
    est.bono = !est.gremio ? 0 : (suma + est.max / 3) *
               (est.tiempo / 30 < 600 ? 50 : est.tiempo / 30 < 1080 ? 25 : 0) / 100;
    ganar_xp(est.max / 3 + est.bono);
    guardar_progreso();
}

/* mision.txt: apunta cada cambio de estado, para aprender a detectar la captura */
static void anotar_mision(unsigned int m)
{
    static int antes[5], lineas = 0;
    int i, f, v[8], cambio = 0;
    char t[96], *p = t;
    for (i = 0; i < 5; i++) { if (est.mis[i] != antes[i]) cambio = 1; antes[i] = est.mis[i]; }
    if (!cambio || !est.en_caza || lineas >= 200) return;
    lineas++;
    for (i = 0; i < 5; i++) v[i] = est.mis[i];
    v[5] = m ? *(volatile unsigned char *)(m + 0x62) : 0;
    v[6] = m ? leer16(m + 0x246) : 0;
    v[7] = m ? leer16(m + 0x288) : 0;
    for (i = 0; i < 8; i++) { p = numero(p, v[i]); *p++ = ' '; }
    p[-1] = '\n';
    f = sceIoOpen(RUTA "grabaciones/" "mision.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777);
    if (f >= 0) { sceIoWrite(f, t, p - t); sceIoClose(f); }
}

static void pacto_de_sangre(void)
{
    int coste, v;
    if (nivel_vampiro(&est) < 10) { msg = "PACTO: NIVEL 10"; msg_t = 60; return; }
    if (!est.en_caza || est.furia || est.sangre >= 100) return;
    coste = JUG_VIDA_MAX / 4;
    if (JUG_VIDA <= coste) { msg = "POCA VIDA"; msg_t = 45; return; }
    v = JUG_VIDA - coste;
    JUG_VIDA = JUG_ROJA = v;
    vida_antes = v;                         /* no contar como golpe recibido */
    est.sangre += 50;
    if (est.sangre > 100) est.sangre = 100;
    est.pacto = 30;
    msg = "PACTO DE SANGRE"; msg_t = 45;
}

static int sangre_lista(void)
{
    if (est.furia || est.impacto) return 0;
    if (!est.en_caza) { msg = "SIN OBJETIVO"; msg_t = 60; return 0; }
    if (est.sangre < 100) { msg = "FALTA SANGRE"; msg_t = 60; return 0; }
    return 1;
}

static void activar_furia(void)
{
    if (!sangre_lista()) return;
    est.sangre = 0;
    est.furia = (15 + est.prog[G_VAMPIRO].p[P_DURACION]) * 30;
    suma_s(S_FURIA, 1);
    msg = "FURIA DE SANGRE!"; msg_t = 60;
    if (nivel_vampiro(&est) >= 20 && !est.luna_usada) {
        est.luna = est.luna_usada = 1;
        msg_t = 0;
    }
}

static void activar_impacto(void)
{
    if (!sangre_lista()) return;
    est.sangre = 0;
    est.impacto = 600;                       /* 20 segundos para acertar */
    suma_s(S_IMPACTO, 1);
}

static const char *aviso_antes = 0;
static int ver_aviso = 0, aviso_brutal = 0;

static void actualizar(void)
{
    unsigned int m = buscar_monstruo(), ahora = sceKernelGetSystemTimeLow();
    int hp, i, dmg;

    est.reloj++;
    est.zona_a = ZONA_A; est.zona_b = ZONA_B;
    est.val[0] = JUG_VIDA;
    est.val[1] = JUG_ROJA;
    est.val[2] = JUG_VIDA_MAX;
    est.val[3] = (int)JUG_AGUANTE / 6;       /* 600 unidades = 100 puntos */
    est.val[4] = JUG_AGUANTE_MAX / 6;
    est.val[5] = *(volatile short *)0x0964ACF6;   /* filo */
    est.zenny = *(volatile int *)0x09FAC8D4;            /* dinero */
    est.mis[0] = *(volatile unsigned char *)0x09FB2B18;
    est.mis[1] = *(volatile unsigned char *)0x09FB2CD4;
    est.mis[2] = *(volatile unsigned char *)0x09FB2CDB;
    est.mis[3] = *(volatile unsigned char *)0x09FB2CF0;
    est.mis[4] = *(volatile unsigned short *)0x09FB2BFC;
    for (int k = 0; k < 8; k++) {                       /* bolsa: id y cantidad */
        est.ran_id[k] = *(volatile unsigned short *)(0x09FAF7FE + k * 4);
        est.ran_n[k] = *(volatile unsigned short *)(0x09FAF800 + k * 4);
    }
    if (est.val[5] < filo_antes) t_filo = ahora;
    filo_antes = est.val[5];
    evento_golpe(ahora);
    hp_instalar();
    fr_vigilar();
    vigilar_vida();
    velocidad();
    defensa_viva();
    aplicar_mods();
    /* Vampiro con la barra llena: +1 de vida por segundo */
    if (est.gremio == G_VAMPIRO && est.sangre >= 100 && en_caceria() && !(est.reloj % 30)) {
        int v = JUG_VIDA;
        if (v > 0 && v < JUG_VIDA_MAX) {
            v++;
            JUG_VIDA = v;
            if (JUG_ROJA < v) JUG_ROJA = v;
            vida_antes = v;
        }
    }
    { int antes = est.en_caza; est.en_caza = en_caceria() && JUG_AGUANTE_MAX >= 150 && JUG_AGUANTE_MAX <= 1350;
      if (est.en_caza && !antes && !est.menu_caza) { dsel = 1; dsel_c = dif - 1; } if (!est.en_caza) dsel = 0; }
    botin_tick();
    aplicar_mejoras();
    /* combate: desde el primer golpe hasta matar, salir o 2 minutos sin pegar */
    if (est.combate && (!est.en_caza || sceKernelGetSystemTimeLow() - t_combate > 120000000))
        est.combate = 0;
    if (prog_cambiado && !(est.reloj % 900)) guardar_progreso();
    if (est.cura_t > 0) est.cura_t--;
    if (est.tienda_espera > 0) est.tienda_espera--;
    /* tienda cerrada con un monstruo grande en tu zona o golpe hace menos de 15 s */
    est.en_pelea = (monstruo && en_mi_zona() && est.hp > 0) ||
                   (est.combate && sceKernelGetSystemTimeLow() - t_combate < 15000000);
    {   /* las compras se reinician tras 10 s fuera de una caza */
        static int fuera = 0;
        int k;
        if (est.en_caza) {
            fuera = 0;
            est.tiempo++;
            if (est.val[5] > est.filo_max && est.val[5] < 1000) est.filo_max = est.val[5];
        }
        else if (++fuera == 300) {
            for (k = 0; k < N_ART; k++) est.comprado[k] = 0;
            est.tienda_espera = 0;
            est.tiempo = est.filo_max = 0;
            est.sangre = est.furia = est.espera = est.combo = 0;
            est.cargas = 2;                         /* se recorta al maximo del nivel */
            est.aire_usado = est.reserva_usada = 0;
            est.escudo_max = 0;
        }
    }
    if (est.menu && est.menu_caza && est.pag == 3) {
        int k = ranura_de(ARTICULOS[est.cursor].id);
        est.tienes = k >= 0 ? BOLSA_N(k) : 0;
    }
    if (est.comio > 0) est.comio--;
    if (est.pacto > 0) est.pacto--;
    if (est.impacto > 0) est.impacto--;
    if (est.golpe_sangre > 0) est.golpe_sangre--;
    if (!est.en_caza) est.impacto = 0;
    if (pendiente > 0 && --pendiente == 0) activar_furia();
    if (espera_danza > 0 && --espera_danza == 0) danza();
    est.zona_m = m ? *(volatile unsigned char *)(m + 0xD6) : 0;
    if (est.furia > 0) est.furia--;
    est.mae_arma = arma_tipo();
    berserker();
    if (mec_caz || mec_ven || mec_dia) caceria_tick();
    if (est.mae_sube > 0) est.mae_sube--;
    if (est.carga_bono > 0) est.carga_bono--;
    if (est.en_caza && est.mae_arma == 0) {                     /* Espada grande: nivel de carga */
        int c = *(volatile unsigned short *)0x09649EB0; if (c > 5) c = 0;
        if (c == 4 && est.carga_prev == 5 && !est.fauces_on) est.carga_pico = 4;     /* el juego lo solto solo: pierdes el nivel 5 */
        if (est.fauces_on && c >= 3) { if (est.carga_pico < 5) est.carga_pico = 5; est.carga_t = 0; }   /* Fauces: cuenta como carga 5 */
        est.carga_prev = c;
        est.carga = c;
        est.carga_t5 = c == 5 ? est.carga_t5 + 1 : 0;
        if (c >= 4 && c > est.carga_pico) est.carga_pico = c;
        if (c >= 4) est.carga_t = 0;
        else if (est.carga_pico && ++est.carga_t > 150) est.carga_pico = 0;
    } else est.carga = est.carga_pico = est.carga_t = est.carga_t5 = est.carga_prev = est.fauces_on = 0;
    cazador();
    guardian();
    samurai();
    habilidades_est();
    detectar_captura();
    otros_monstruos(m, ahora);
    soltar_fijado();
    anotar_mision(m);
    if (est.combo && ahora - t_golpe >= 4000000) est.combo = 0;
    for (i = 0; i < 6; i++) if (est.golpes[i].vida > 0) est.golpes[i].vida--;
    if (atrapado && (m == atrapado || (!m && est.capturado))) {      /* solo el resumen */
        monstruo = atrapado;
        est.hp = 0;
        est.aviso = 0;
        if (est.resumen > 0) est.resumen--;
        return;
    }
    if (!m) { monstruo = 0; est.resumen = 0; est.presa_debil = 0; return; }
    hp = leer16(m + 0x246);
    if (hp < 0) hp = 0;

    /* otro monstruo u otra caza: reiniciar. Volver a fijar el mismo NO reinicia */
    if (m != ultimo || leer16(m + 0x288) != est.max || (est.hp == 0 && hp > 0)) {
        monstruo = ultimo = m;
        est.completa = hp == leer16(m + 0x288);
        est.hp = est.rastro = hp;
        est.st_max = 1;
        est.intro = est.temblor = est.combo = est.dps = est.record = 0;
        est.golpes_n = est.segundos = est.resumen = 0;
        est.capturado = est.max_combo = cuadros_pelea = 0;
        suma = ver_aviso = aviso_brutal = 0;
        usa_filo = 0;
        est.luna = est.luna_usada = 0;
        est.impacto = est.golpe_sangre = 0;
        aviso_antes = 0;
        for (i = 0; i < 6; i++) est.golpes[i].vida = 0;
    }
    if (!monstruo) { monstruo = m; est.hp = est.rastro = hp; }   /* recien fijado */
    est.nombre = nombre_de(m);
    est.max = leer16(m + 0x288);
    est.st = leer16(m + 0xBC2);
    est.presa_debil = est.gremio == G_CAZADOR && est.st == 0 && hp > 0;
    if (est.st > est.st_max) est.st_max = est.st;

    dmg = est.hp - hp;
    /* Vampiro: furia, sed, frenesi y luna carmesi */
    est.frenesi = 0;
    if (est.gremio == G_VAMPIRO && est.en_caza && nivel_vampiro(&est) >= 15)
        est.frenesi = (JUG_VIDA_MAX - JUG_VIDA) * 40 / JUG_VIDA_MAX;
    if (!est.furia) est.luna = 0;
    if (dmg > 0 && est.gremio == G_VAMPIRO) {
        const Prog *g = &est.prog[G_VAMPIRO];
        int pct = est.frenesi, extra, drena = 0;
        if (est.furia > 0) {
            pct += 50 + g->p[P_DANO] * 5 + (est.luna ? 25 : 0);
            drena = 10 + g->p[P_DRENAR] * 35 / 15;
            if (est.luna) drena = drena * 3 / 2;
        } else {
            if (nivel_vampiro(&est) >= 5) drena = 3;
            if (est.max > 0 && !est.impacto) {
                static int resto_s = 0;
                resto_s += dmg * 400;                  /* llena con el 25% de su vida */
                est.sangre += resto_s / est.max;
                resto_s %= est.max;
                if (est.sangre > 100) est.sangre = 100;
            }
        }
        if (drena) robar_vida(dmg, drena);                  /* sobre el dano base */
        extra = (dmg * pct + 50) / 100;
        /* cuerpo a cuerpo: solo tu golpe baja tu filo (ni gatos ni amigos).
           Arco, ballestas o filo en 0: por boton y fuerza del golpe */
        int con_filo = ahora - t_filo < 150000, mio;
        if (con_filo) usa_filo = 1;
        if (usa_filo && est.val[5] > 0)
            mio = con_filo;
        else
            mio = ahora - t_ataque < 1500000 && ahora - t_select > 2500000 &&
                  (!est.golpes_n || dmg * 3 * est.golpes_n >= suma * 2);
        if (est.impacto > 0 && mio) {
            extra += dmg * (300 + g->p[P_DANO] * 20) / 100 + est.max * 3 / 100;
            est.golpe_dmg = extra + dmg < hp + dmg ? extra + dmg : hp + dmg - 1;
            est.golpe_sangre = 45;
            est.temblor = 20;
            est.impacto = 0;
            if (est.en_caza) {                              /* cura un 25% */
                int v = JUG_VIDA + JUG_VIDA_MAX / 4;
                if (v > JUG_VIDA_MAX) v = JUG_VIDA_MAX;
                JUG_VIDA = v;
                if (JUG_ROJA < v) JUG_ROJA = v;
                vida_antes = v;
            }
        }
        if (extra >= hp) extra = hp - 1;
        if (extra > 0) {
            hp -= extra;
            dmg += extra;
            *(volatile short *)(m + 0x246) = hp;
        }
    }
    if (dmg > 0 && hp > 0 && est.gremio == G_GUARDIAN && est.en_caza && est.g_modo == 1 &&
        (golpe_propio(ahora) || g_pend > 0)) {        /* Furia Acumulada: se suelta todo */
        int extra = guardian_libera(m, est.max, hp);
        if (extra > 0) {
            hp -= extra;
            dmg += extra;
        }
    }
    if (dmg > 0 && hp > 0 && est.gremio == G_GUARDIAN && est.en_caza && est.g_modo == 2 && golpe_propio(ahora)) {
        int extra = guardian_bendicion(m, dmg, hp);
        if (extra > 0) {
            hp -= extra;
            dmg += extra;
        }
    }
    if (dmg > 0 && hp > 0 && est.gremio == G_LUCKY && est.en_caza && est.l_rolled && golpe_propio(ahora)) {
        int pct = lucky_golpe(dmg);
        if (pct > 0) {
            int extra = dmg * pct / 100;
            if (extra >= hp) extra = hp - 1;
            if (extra > 0) { hp -= extra; dmg += extra; *(volatile short *)(m + 0x246) = hp; }
        } else if (pct < 0) {
            int dev = dmg * (-pct) / 100;
            if (dev >= dmg) dev = dmg - 1;
            if (dev > 0) { hp += dev; dmg -= dev; *(volatile short *)(m + 0x246) = hp; }
        }
    }
    est.mae_arma = arma_tipo();
    fuerte_otro = 0;
    if (dmg > 0 && est.en_caza && golpe_propio(ahora)) {          /* GOLPE FUERTE de cualquier arma: dano >= 1.7 veces el golpe normal */
        if (est.mae_arma != dp_arma) { dp_arma = est.mae_arma; dprom = 0; dp_esp = 0; }
        if (est.mae_arma > 0 && dprom > 0 && dp_esp <= 0 && dmg * 10 >= dprom * 17) { fuerte_otro = 1; dp_esp = 3; }
        if (dp_esp > 0) dp_esp--;
        rec_gp++; rec_gp_dmg = dmg; if (fuerte_otro) rec_gp_fuerte++;
        dprom = dprom == 0 ? dmg : (dprom * 7 + dmg) / 8;
    }
    if (dmg > 0 && est.en_caza && golpe_propio(ahora)) {          /* maestria del arma: xp y dano extra */
        int extra = maestria_golpe(dmg), pb = bono_mon(m);
        va_golpe(dmg);
        if (va_aviso_t > 0) { if (va_aviso_t == 150) { msg = va_txt; msg_t = 90; } va_aviso_t--; }
        if (est.gremio == G_FURIBUNDO) {
            int rk = est.rg / 20; if (rk > 4) rk = 4;
            pb += rk * 6;
            if (est.bz <= 0) { est.rg += 5; if (est.rg > 100) est.rg = 100; est.rg_t = 0; }
        }
        if (pb > 0) extra += dmg * pb / 100;
        if (est.dsc_ok) {                                       /* DESCARGA: x2, deja al monstruo paralizado (agotado) */
            extra += dmg;
            *(volatile short *)(m + 0xBC2) = 0;
            est.dsc_ok = 0; est.dsc_n = 0; est.temblor = 24; est.flash = 12;
            msg = "DESCARGA!"; msg_t = 50;
        }
        if (est.bz > 0) {
            extra += dmg * (100 - est.bz_pct) / 150;          /* hasta +60% con 10% de vida */
            JUG_ROJA = JUG_ROJA + dmg / 8 > JUG_VIDA_MAX ? JUG_VIDA_MAX : JUG_ROJA + dmg / 8;
            { short *st = (short *)(m + 0xBC2); *st = *st > 30 ? *st - 30 : 0; }      /* cada golpe gasta su aguante (maximo 500) */
        } else if (est.gremio == G_FURIBUNDO && est.imp < 100) { est.imp += 6; if (est.imp > 100) est.imp = 100; }
        if (hp > 1 && extra > 0) {
            if (extra >= hp) extra = hp - 1;
            hp -= extra;
            dmg += extra;
            *(volatile short *)(m + 0x246) = hp;
        }
    }
    {   /* FORJA: dano real = multiplicador manual (xN) por el automatico (ataque editado / original) */
        int m100 = fa_mult100();
        if (ar_dm_on && ar_dm > 1) m100 *= ar_dm;
        if (m100 > 20000) m100 = 20000;                                /* tope x200: evita desbordar dmg * m100 */
        if (m100 > 100 && dmg > 0 && hp > 1 && est.en_caza && golpe_propio(ahora)) {
            int extra = dmg * (m100 - 100) / 100;
            if (extra >= hp) extra = hp - 1;
            if (extra > 0) { hp -= extra; dmg += extra; *(volatile short *)(m + 0x246) = hp; }
        }
    }
    if (mec_carga && dmg > 0 && hp > 1 && est.en_caza && golpe_propio(ahora) &&
        ((est.mae_arma == 0 && est.carga_pico >= 4 && est.carga < 4) || fuerte_otro)) {                               /* Espada grande: golpe cargado en 4 o 5 */
        int extra = dmg * (est.carga_pico >= 5 ? 25 : 12) / 100;
        if (est.fauces_on) {                                  /* Fauces: x3 en total y te curas */
            int mx = JUG_VIDA_MAX, v = JUG_VIDA > JUG_ROJA ? JUG_VIDA : JUG_ROJA;
            extra = dmg * 2; est.fauces_on = 0; est.fauces = 0;
            v += mx * 12 / 100; if (v > mx) v = mx;
            if (JUG_VIDA > 0) { JUG_VIDA = v; if (JUG_ROJA < v) JUG_ROJA = v; }
            msg = "FAUCES! +VIDA"; msg_t = 45; est.flash = 6;
        }
        else if (mec_fauces && est.fauces < 3) est.fauces++;
        if (est.dsc > 0 && !est.dsc_ok && ++est.dsc_n >= 3) { est.dsc_ok = 1; est.dsc = 0; msg = "DESCARGA LISTA!"; msg_t = 50; }
        if (est.gremio == G_FURIBUNDO) { short *st = (short *)(m + 0xBC2); *st = *st > 100 ? *st - 100 : 0; }   /* golpe cargado: -100 de aguante */
        est.carga_pico = 0;
        if (est.mae_arma == 0) est.carga_bono = 45;
        if (extra >= hp) extra = hp - 1;
        if (extra > 0) { hp -= extra; dmg += extra; *(volatile short *)(m + 0x246) = hp; }
    }
    if (dmg > 0 && hp > 0 && est.gremio == G_ASESINO && est.en_caza && golpe_propio(ahora)) {
        int dev = asesino_golpe(dmg);
        if (dev >= dmg) dev = dmg - 1;
        if (dev > 0) {
            hp += dev;
            dmg -= dev;
            *(volatile short *)(m + 0x246) = hp;
        }
    }
    if (dmg > 0 && hp > 0 && est.gremio == G_SAMURAI && est.en_caza && golpe_propio(ahora)) {
        int extra = samurai_golpe(dmg, est.max, m);
        if (extra >= hp) extra = hp - 1;
        if (extra > 0) {
            hp -= extra;
            dmg += extra;
            *(volatile short *)(m + 0x246) = hp;
        }
    }
    if (dmg > 0 && hp > 0) {                          /* Rematador y Gran caceria */
        int extra = (dmg * pct_cazador(m, hp, est.max) + 50) / 100;
        if (extra >= hp) extra = hp - 1;
        if (extra > 0) {
            hp -= extra;
            dmg += extra;
            *(volatile short *)(m + 0x246) = hp;
        }
    }
    {   /* DIFICULTAD: vida efectiva del monstruo (si sube, se le devuelve parte del golpe; si baja, se le suma) */
        int f = DIF_HP[dif - 1];
        if (f != 100 && dmg > 0 && hp > 1 && est.en_caza && golpe_propio(ahora)) {
            if (f > 100) {
                int back = dmg - dmg * 100 / f, mx = leer16(m + 0x288);
                if (back > 0) { hp += back; if (hp > mx) hp = mx; *(volatile short *)(m + 0x246) = hp; }
            } else {
                int extra = dmg * (10000 / f - 100) / 100;
                if (extra >= hp) extra = hp - 1;
                if (extra > 0) { hp -= extra; dmg += extra; *(volatile short *)(m + 0x246) = hp; }
            }
        }
    }
    est.hp = hp;
    if (dmg > 0) {
        if (golpe_propio(ahora)) golpe_cazador(dmg);
        est.combate = hp > 0;
        t_combate = ahora;
        ganar_xp(dmg);
        int prom = est.golpes_n ? suma / est.golpes_n : dmg;
        if (est.golpes_n >= 5 && dmg > est.record) aviso_brutal = 45;
        if (dmg > est.record) est.record = dmg;
        anotar_golpe(dmg, prom, ahora);
        if (est.combo > est.max_combo) est.max_combo = est.combo;
        suma += dmg;
        est.golpes_n++;
    }
    if (est.golpes_n && hp > 0) {
        /* solo cuenta el tiempo peleando: se pausa tras 15 s sin golpear */
        if (ahora - t_golpe < 15000000) cuadros_pelea++;
        est.segundos = cuadros_pelea / 30;
        est.dps = suma / (est.segundos > 0 ? est.segundos : 1);
    }
    if (dmg > 0 && hp == 0) {
        est.resumen = 240;
        anotar_record(m);
        caceria_fin(m);
        fin_caza(0);
        est.bono = !est.gremio ? 0 : (suma + est.max / 3) *
                   (est.tiempo / 30 < 600 ? 50 : est.tiempo / 30 < 1080 ? 25 : 0) / 100;
        ganar_xp(est.max / 3 + est.bono);
        guardar_progreso();
    }
    else if (est.resumen > 0) est.resumen--;

    if (est.rastro > hp) est.rastro -= 1 + (est.rastro - hp) / 20;
    if (est.rastro < hp) est.rastro = hp;

    est.aviso = 0;
    if (aviso_brutal > 0) { est.aviso = "BRUTAL!"; aviso_brutal--; }
    else if (hp > 0 && hp * 4 <= est.max && est.max > 400) est.aviso = "CAPTURABLE!";   /* los pequenos no se capturan */
    else if (est.st == 0) est.aviso = "CANSADO!";
    if (est.aviso != aviso_antes) { aviso_antes = est.aviso; ver_aviso = 60; }
    if (ver_aviso > 0) ver_aviso--; else est.aviso = 0;

    if (est.intro < 30) est.intro++;
    if (est.temblor > 0) est.temblor--;
}

static unsigned int lista[32] __attribute__((aligned(16)));
static PspGeContext contexto __attribute__((aligned(16)));

#define CMD(c, a) lista[n++] = ((unsigned int)(c) << 24) | ((a) & 0x00FFFFFF)

/* envia los rectangulos al GE, sobre el cuadro que se va a mostrar */
static void enviar(unsigned int destino, int ancho, int formato)
{
    unsigned int v = (unsigned int)vert;
    int n = 0, id;

    sceGeDrawSync(0);
    sceGeSaveContext(&contexto);

    CMD(0x15, 0);                          /* region */
    CMD(0x16, 479 | (271 << 10));
    CMD(0xD4, 0);                          /* recorte */
    CMD(0xD5, 479 | (271 << 10));
    CMD(0x9C, destino);                    /* framebuffer */
    CMD(0x9D, ((destino >> 8) & 0xFF0000) | ancho);
    CMD(0xD2, formato);
    CMD(0xD3, 0x101);                      /* modo limpieza: color directo */
    CMD(0x12, 0x80011C);                   /* color 8888, xyz 16 bits, 2D */
    CMD(0x10, (v >> 8) & 0x0F0000);
    CMD(0x01, v);
    CMD(0x04, (6 << 16) | n_vert);         /* sprites */
    CMD(0xD3, 0);
    CMD(0x0F, 0);                          /* finish */
    CMD(0x0C, 0);                          /* end */

    sceKernelDcacheWritebackRange(vert, n_vert * sizeof(Vertice));
    sceKernelDcacheWritebackRange(lista, sizeof(lista));
    id = sceGeListEnQueue(lista, 0, -1, 0);
    if (id >= 0) sceGeListSync(id, 0);
    sceGeRestoreContext(&contexto);
}

/* ===== GRABADORA DE CAZA =====
   Anota en cajaN.rec cada cambio de memoria (jugador 128 KB, monstruo fijado, tabla), los botones y el
   tiempo, cuadro a cuadro. L+R+SELECT la enciende/apaga; si existe grabar.txt arranca sola en cada
   caza. Se lee con leer_caza.py. Registro: 3 palabras u32 = (region<<28 | cuadro), direccion, valor */
#define REC_A    0x09640000
#define REC_AL   0x20000
#define REC_MON  0xD00
#define REC_MAX  (24 * 1024 * 1024)
#define REC_B    0x09FAC000          /* zona de partida guardada: dinero, bolsa, cofre, mision (reg 5) */
#define REC_BL   0x8000
static unsigned int rec_sa[REC_AL / 4], rec_sm[REC_MON / 4], rec_st[8], rec_mp = 0, rec_sb[REC_BL / 4];
static unsigned int rec_buf[3 * 1024];
static int rec_caza_ant = 0;
static unsigned int rec_nmarca = 0;
static int rec_fd = -1, rec_n = 0, rec_cuadro = 0, rec_auto = -1, rec_bytes = 0;
static unsigned int rec_pad = 0, rec_pad_ant = 0xFFFFFFFF, rec_ana = 0, rec_ana_ant = 0xFFFFFFFF;

static void rec_poner(unsigned int reg, unsigned int dir, unsigned int val)
{
    if (rec_n >= 3 * 1000) {
        sceIoWrite(rec_fd, rec_buf, rec_n * 4);
        rec_bytes += rec_n * 4;
        rec_n = 0;
    }
    rec_buf[rec_n++] = (reg << 28) | (unsigned int)rec_cuadro;
    rec_buf[rec_n++] = dir;
    rec_buf[rec_n++] = val;
}

/* v2: apertura/cierre de archivos (reg 9) y su nombre en trozos de 4 letras (reg 8) */
static void rec_abre(int slot, int dat, unsigned int fd, const char *nom, int abre)
{
    int k;
    rec_poner(9, slot | (dat << 8) | (abre << 9), fd);
    if (abre && nom) for (k = 0; k < 12; k++) {
        unsigned int w = 0;
        int j, fin = 0;
        for (j = 0; j < 4; j++) {
            char c = fin ? 0 : nom[k * 4 + j];
            if (!c) fin = 1;
            w |= (unsigned int)(unsigned char)c << (8 * j);
        }
        rec_poner(8, (slot << 8) | k, w);
        if (fin) break;
    }
}

static void rec_io_volcar(void)
{
    while (io_qr != io_qw) {
        IoQ *e = &io_q[io_qr % IOQ_MAX];
        io_qr++;
        if (e->op == 'O') rec_abre(e->slot, e->dat, e->ret, e->nom, 1);
        else if (e->op == 'C') rec_abre(e->slot, e->dat, 0, 0, 0);
        else {
            rec_poner(6, e->pos, e->buf);
            rec_poner(7, e->size, (e->ret & 0xFFFFFF) | ((unsigned int)(e->slot & 15) << 24) | (e->op == 'A' ? 0x80000000u : 0));
        }
    }
}

static void rec_parar(void)
{
    if (rec_fd < 0) return;
    io_rec = 0;
    if (rec_n) sceIoWrite(rec_fd, rec_buf, rec_n * 4);
    rec_bytes += rec_n * 4;
    sceIoClose(rec_fd);
    rec_fd = -1; rec_n = 0;
    est.grabar = 0;
    msg = "GRABACION GUARDADA"; msg_t = 90;
}

static void rec_iniciar(void)
{
    char ruta[] = RUTA "grabaciones/" "caza1.rec";
    char *num = ruta + sizeof(ruta) - 6;
    unsigned int cab[4];
    int i;
    for (i = 1; i <= 9; i++) {
        int f;
        *num = '0' + i;
        f = sceIoOpen(ruta, PSP_O_RDONLY, 0777);
        if (f < 0) break;
        sceIoClose(f);
    }
    if (i > 9) { msg = "BORRA LAS GRABACIONES"; msg_t = 90; est.grabar = 0; return; }
    rec_fd = sceIoOpen(ruta, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (rec_fd < 0) { msg = "NO SE PUDO GRABAR"; msg_t = 90; est.grabar = 0; return; }
    cab[0] = 0x4352484D; cab[1] = REC_A; cab[2] = REC_AL; cab[3] = REC_MON;     /* "MHRC" */
    sceIoWrite(rec_fd, cab, 16);
    rec_n = 0; rec_bytes = 16; rec_cuadro = 0; rec_mp = 0;
    rec_pad_ant = rec_ana_ant = 0xFFFFFFFF;
    for (i = 0; i < REC_AL / 4; i++) {                 /* foto inicial: solo palabras distintas de cero */
        unsigned int w = *(volatile unsigned int *)(REC_A + i * 4);
        rec_sa[i] = w;
        if (w) rec_poner(0, REC_A + i * 4, w);
    }
    for (i = 0; i < REC_BL / 4; i++) {
        unsigned int w = *(volatile unsigned int *)(REC_B + i * 4);
        rec_sb[i] = w;
        if (w) rec_poner(5, REC_B + i * 4, w);
    }
    rec_poner(10, 1, 2);                               /* reg 10 = marcas: 1 version del formato (2), 2 gremio, 3 manual, 5 en caza */
    rec_poner(10, 2, est.gremio);
    rec_poner(10, 5, est.en_caza);
    rec_caza_ant = est.en_caza;
    io_qr = io_qw;
    io_rec = 1;
    for (i = 0; i < IO_FD; i++) if (io_nom[i][0]) rec_abre(i, io_dat[i], io_fd[i], io_nom[i], 1);   /* archivos ya abiertos */
    est.grabar = 1;
    msg = "GRABANDO..."; msg_t = 60;
}

/* una vez por cuadro, tras actualizar() */
static void grabadora(void)
{
    int i;
    if (rec_auto < 0) {                                /* grabar.txt: arranca sola en cada caza */
        int f = sceIoOpen(RUTA "grabar.txt", PSP_O_RDONLY, 0777);
        rec_auto = f >= 0;
        if (f >= 0) sceIoClose(f);
    }
    if (rec_auto && !est.grabar && rec_fd < 0 && est.en_caza) rec_iniciar();
    if (rec_auto && rec_fd >= 0 && !est.en_caza && est.grabar) rec_parar();
    if (!est.grabar) { if (rec_fd >= 0) rec_parar(); return; }
    if (rec_fd < 0) { rec_iniciar(); if (rec_fd < 0) return; }
    rec_cuadro++;
    if (rec_pad != rec_pad_ant) { rec_pad_ant = rec_pad; rec_poner(15, 0, rec_pad); }
    if (((rec_ana ^ rec_ana_ant) & 0xF8F8) != 0) { rec_ana_ant = rec_ana; rec_poner(14, 0, rec_ana); }
    if (!(rec_cuadro % 30)) rec_poner(13, 0, sceKernelGetSystemTimeLow());
    rec_io_volcar();
    if (hr_marca) { rec_poner(10, 3, ++rec_nmarca); hr_marca = 0; }
    {   /* MARCAS AUTOMATICAS: reg 10, clave 6, valor = (codigo<<24) | dato.
           1 golpe propio (dato=dano) 2 golpe fuerte 3 me golpean (dato=vida perdida) 4 monstruo enfurece
           5 monstruo agotado 6 monstruo muerto 7 desenvainar 8 envainar 9 gauge demoniaco sube de 0 10 gauge baja a 0
           11 uso de boton con SELECT (dato=botones) 12 cambio de arma */
        static int a_gp = 0, a_fu = 0, a_vida = -1, a_rab = 0, a_ag = -1, a_muerto = 0, a_des = -1, a_ga = -1, a_arma = -9, a_sel = 0, a_mon = 0;
        unsigned int mp = monstruo;
        int v, k;
        if (rec_gp != a_gp) { a_gp = rec_gp; rec_poner(10, 6, (1u << 24) | (rec_gp_dmg & 0xFFFFFF)); }
        if (rec_gp_fuerte != a_fu) { a_fu = rec_gp_fuerte; rec_poner(10, 6, (2u << 24) | (rec_gp_dmg & 0xFFFFFF)); }
        v = JUG_VIDA;
        if (a_vida >= 0 && v < a_vida && v >= 0) rec_poner(10, 6, (3u << 24) | ((a_vida - v) & 0xFFFFFF));
        a_vida = v;
        if (mp != (unsigned int)a_mon) { a_mon = (int)mp; a_rab = 0; a_ag = -1; a_muerto = 0; }
        if (mp) {
            k = *(volatile unsigned char *)(mp + 0xBCA) != 0;
            if (k && !a_rab) rec_poner(10, 6, (4u << 24) | *(volatile unsigned short *)(mp + 0xBC8));
            a_rab = k;
            v = *(volatile short *)(mp + 0xBC2);
            if (a_ag > 0 && v == 0) rec_poner(10, 6, 5u << 24);
            a_ag = v;
            v = *(volatile short *)(mp + 0x246);
            if (v <= 0 && !a_muerto && *(volatile short *)(mp + 0x288) > 0) { a_muerto = 1; rec_poner(10, 6, 6u << 24); }
        }
        k = (*(volatile unsigned int *)0x09649B4C & 8) != 0;
        if (a_des >= 0 && k != a_des) rec_poner(10, 6, ((k ? 7u : 8u) << 24));
        a_des = k;
        k = *(volatile unsigned short *)0x0964AD18 != 0;
        if (a_ga >= 0 && k != a_ga) rec_poner(10, 6, ((k ? 9u : 10u) << 24) | *(volatile unsigned short *)0x0964AD18);
        a_ga = k;
        if ((rec_pad & PSP_CTRL_SELECT) && !a_sel) rec_poner(10, 6, (11u << 24) | (rec_pad & 0xFFFFFF));
        a_sel = (rec_pad & PSP_CTRL_SELECT) != 0;
        k = est.mae_arma;
        if (a_arma != -9 && k != a_arma) rec_poner(10, 6, (12u << 24) | (k & 0xFF));
        a_arma = k;
    }
    if (est.en_caza != rec_caza_ant) { rec_caza_ant = est.en_caza; rec_poner(10, 5, est.en_caza); }
    for (i = 0; i < REC_AL / 4; i++) {
        unsigned int w = *(volatile unsigned int *)(REC_A + i * 4);
        if (w != rec_sa[i]) { rec_sa[i] = w; rec_poner(0, REC_A + i * 4, w); }
    }
    for (i = 0; i < REC_BL / 4; i++) {                 /* reg 5: dinero, bolsa, cofre y mision */
        unsigned int w = *(volatile unsigned int *)(REC_B + i * 4);
        if (w != rec_sb[i]) { rec_sb[i] = w; rec_poner(5, REC_B + i * 4, w); }
    }
    {   unsigned int mp = monstruo;                    /* monstruo fijado: si cambia, foto nueva */
        if (mp != rec_mp) {
            rec_mp = mp;
            rec_poner(12, 0, mp);
            if (mp) for (i = 0; i < REC_MON / 4; i++) {
                unsigned int w = *(volatile unsigned int *)(mp + i * 4);
                rec_sm[i] = w;
                if (w) rec_poner(1, i * 4, w);
            }
        } else if (mp) for (i = 0; i < REC_MON / 4; i++) {
            unsigned int w = *(volatile unsigned int *)(mp + i * 4);
            if (w != rec_sm[i]) { rec_sm[i] = w; rec_poner(1, i * 4, w); }
        }
    }
    for (i = 0; i < 8; i++) {                          /* tabla de monstruos (6 punteros) */
        unsigned int w = *(volatile unsigned int *)(TABLA_MONSTRUOS + i * 4);
        if (w != rec_st[i]) { rec_st[i] = w; rec_poner(2, i * 4, w); }
    }
    {   /* diagnostico del gancho (reg 3): 0=ok 1=mult 2=ultimo dano 3=golpes 4=postura samurai 5=gremio */
        static unsigned int dg[6] = { 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF };
        unsigned int nv[6];
        nv[0] = (unsigned int)hp_ok; nv[1] = hp_dat[0]; nv[2] = hp_dat[1]; nv[3] = hp_dat[2];
        nv[4] = (unsigned int)est.s_ctr; nv[5] = (unsigned int)est.gremio;
        for (i = 0; i < 6; i++) if (nv[i] != dg[i]) { dg[i] = nv[i]; rec_poner(3, i * 4, nv[i]); }
    }
    {   /* camara (reg 4): objeto de camara 0x09F4E3A0..+0x40 y ojo/objetivo 0x09F4F0E0..+0x20 */
        static unsigned int cm[244];
        for (i = 0; i < 244; i++) {
            unsigned int a = i < 16 ? CAM_YAW + i * 4 : i < 24 ? 0x09F4F0E0 + (i - 16) * 4 :
                             i < 116 ? 0x09F4E1D0 + (i - 24) * 4 : 0x09F4E3C0 + (i - 116) * 4;
            unsigned int w = *(volatile unsigned int *)a;
            if (w != cm[i]) { cm[i] = w; rec_poner(4, a, w); }
        }
    }
    est.grab_kb = (rec_bytes + rec_n * 4) / 1024;
    if (rec_bytes + rec_n * 4 > REC_MAX) { rec_parar(); msg = "GRABACION LLENA"; msg_t = 120; }
}

static int hook_frame(void *top, int ancho, int formato, int sync)
{
    if (top) {
        Lienzo l;
        n_vert = 0;
        actualizar();
        grabadora();
        if (monstruo && en_mi_zona() && !est.menu) dibujar(&l, &est);   /* el menu tapa todo */
        if (est.en_caza && !est.menu && !est.resumen) globales(&l, &est);
        if (est.menu) { if (est.menu_caza) menu_caza(&l, &est); else menu(&l, &est); }
        else if (est.ver_valores && !est.resumen) valores(&l, &est);
        if (!est.menu) { cartel_dinero(&l, &est); aviso_logros(&l, &est); botin_ui(&l); }
        if (est.en_caza && !est.menu && !est.resumen) hud_jugador(&l, &est);
        sanador_ui(&l);
        if (est.comio > 0 && !est.menu) efecto_cazador(&l, &est);
        if (est.subio > 0) { if (!est.menu) aviso_nivel(&l, &est); est.subio--; }
        if (msg_t > 0) { centrado(&l, 200, msg, 1, RGB(255,255,255)); msg_t--; }
        if (est.grabar && (est.reloj & 16)) { texto(&l, 6, 6, "REC", 1, RGB(255,60,60)); par(&l, 30, 6, "", est.grab_kb, " KB"); }
        if (fb_on) { fb_copiar_tick(); archivos_ui(&l); }
        vd_tick();
        if (vd_msg_t > 0) { centrado(&l, 184, vd_txt, 1, RGB(255,255,255)); vd_msg_t--; }
        if (hr_on) { hr_tick(); tools_ui(&l); }
        if (dsel) dsel_ui(&l);
        if (n_vert) enviar((unsigned int)top, ancho, formato);
    }
    return sceDisplaySetFrameBuf(top, ancho, formato, sync);
}

/* SELECT+ARRIBA: menu. SELECT+ABAJO: auto-recoger.
   SELECT+DERECHA: guardar datos tras CAPTURAR. SELECT+IZQUIERDA: datos normales. */
/* ---------- TransferLink ---------- */
typedef struct { unsigned int llave; unsigned char n, x[3]; } Uso;
static Uso usados[256];
static int usados_n = 0;

static void guardar_usados(void)
{
    int f = sceIoOpen(RUTA "datos/" "usados.bin", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f >= 0) { sceIoWrite(f, usados, usados_n * sizeof(Uso)); sceIoClose(f); }
}

static void cargar_usados(void)
{
    int f = sceIoOpen(RUTA "datos/" "usados.bin", PSP_O_RDONLY, 0777), r;
    if (f < 0) return;
    r = sceIoRead(f, usados, sizeof usados);
    sceIoClose(f);
    usados_n = r > 0 ? r / (int)sizeof(Uso) : 0;
}

static int usos_gastados(unsigned int llave)
{
    int i;
    for (i = 0; i < usados_n; i++) if (usados[i].llave == llave) return usados[i].n;
    return 0;
}

/* nombre del personaje (UTF-16 en la memoria) en MAYUSCULAS; vacio si no es valido */
static void nombre_jugador(char *o)
{
    volatile unsigned short *p = (volatile unsigned short *)0x09FA8280;
    int i, n = 0;
    for (i = 0; i < 16 && p[i]; i++) {
        unsigned short c = p[i];
        if (c >= 'a' && c <= 'z') c -= 32;
        o[n++] = (c >= 32 && c < 127) ? (char)c : '?';
    }
    while (n && o[n - 1] == ' ') n--;
    o[n] = 0;
}

static void tl_ranura(int dir)           /* siguiente ranura con objeto, o NINGUNO */
{
    int k = est.tl_slot, i;
    for (i = 0; i < 26; i++) {
        k += dir;
        if (k < -1) k = 23;
        if (k > 23) k = -1;
        if (k < 0 || (BOLSA_N(k) && BOLSA_ID(k))) break;
    }
    est.tl_slot = k;
}

static void tl_ajustar(void)             /* mantiene cantidades dentro de lo que tienes */
{
    int max, dmax;
    if (est.tl_usos < 1) est.tl_usos = 1;
    if (est.tl_usos > 9) est.tl_usos = 9;
    if (est.tl_slot >= 0 && (!BOLSA_N(est.tl_slot) || !BOLSA_ID(est.tl_slot))) est.tl_slot = -1;
    if (est.tl_slot >= 0) { est.tl_oid = BOLSA_ID(est.tl_slot); est.tl_on = BOLSA_N(est.tl_slot); }
    else { est.tl_oid = 0; est.tl_on = 0; }
    max = est.tl_slot >= 0 ? est.tl_on / est.tl_usos : 0;
    if (est.tl_cant > max) est.tl_cant = max;
    if (est.tl_cant < 0) est.tl_cant = 0;
    dmax = (DINERO - 500) / est.tl_usos;
    if (dmax < 0) dmax = 0;
    if (est.tl_zen > dmax) est.tl_zen = dmax;
    if (est.tl_zen < 0) est.tl_zen = 0;
}

static void tl_guardar_txt(const char *c)
{
    char t[64]; int n = 0, f;
    while (c[n] && n < 60) { t[n] = c[n]; n++; }
    t[n++] = '\n';
    f = sceIoOpen(RUTA "datos/" "codigos.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777);
    if (f >= 0) { sceIoWrite(f, t, n); sceIoClose(f); }
}

static void tl_crear(void)
{
    Enlace e;
    int i, ln = 0;
    tl_ajustar();
    if (!bolsa_valida()) { est.tl_msg = "NO DISPONIBLE AQUI"; return; }
    if (!est.tl_yo[0]) { est.tl_msg = "NO LEO TU NOMBRE"; return; }
    if (!est.tl_rem[0]) { est.tl_msg = "FALTA EL DESTINATARIO"; return; }
    if (!est.tl_cant && !est.tl_zen) { est.tl_msg = "NO HAY NADA QUE ENVIAR"; return; }
    if (DINERO < 500 + est.tl_zen * est.tl_usos) { est.tl_msg = "NO TE ALCANZA EL DINERO"; return; }
    e.serie = (sceKernelGetSystemTimeLow() ^ (est.reloj * 40503)) & 0xFFFF;
    e.usos = est.tl_usos;
    e.id = est.tl_cant ? est.tl_oid : 0;
    e.n = est.tl_cant;
    e.zen = est.tl_zen;
    e.dest = tl_hnombre(est.tl_rem);
    for (i = 0; i < 16; i++) e.de[i] = 0;
    while (est.tl_yo[ln] && ln < 12) { e.de[ln] = est.tl_yo[ln]; ln++; }
    tl_codificar(est.tl_cod, &e);
    if (est.tl_cant) {
        int k = est.tl_slot, q = BOLSA_N(k) - est.tl_cant * est.tl_usos;
        BOLSA_N(k) = q;
        if (q <= 0) { BOLSA_N(k) = 0; BOLSA_ID(k) = 0; }
    }
    DINERO = DINERO - 500 - est.tl_zen * est.tl_usos;
    tl_guardar_txt(est.tl_cod);
    est.tl_modo = 3;
    est.tl_msg = 0;
}

static void tl_leer(void)
{
    Enlace e;
    int r, i;
    est.tl_txt[est.tl_len] = 0;
    r = tl_decodificar(est.tl_txt, &e);
    if (r == 1) { est.tl_msg = "CODIGO NO VALIDO"; return; }
    if (r == 2) { est.tl_msg = "ERROR AL ESCRIBIR: REVISA"; return; }
    if (e.dest != tl_hnombre(est.tl_yo)) { est.tl_msg = "NO ES PARA TI"; return; }
    if (usos_gastados(e.llave) >= e.usos) { est.tl_msg = "ESTE CODIGO YA SE USO"; return; }
    for (i = 0; i < 16; i++) est.tl_de[i] = e.de[i];
    est.d_id = e.id; est.d_n = e.n; est.d_zen = e.zen;
    est.d_usos = e.usos - usos_gastados(e.llave);
    est.tl_rl = (int)e.llave;
    est.tl_modo = 4;
    est.tl_msg = 0;
}

static void tl_canjear(void)
{
    int k = -1, i;
    if (!bolsa_valida()) { est.tl_msg = "NO DISPONIBLE AQUI"; return; }
    if (DINERO < 500) { est.tl_msg = "NECESITAS 500 Z"; return; }
    if (DINERO - 500 + est.d_zen > 9999999) { est.tl_msg = "TU DINERO ESTA LLENO"; return; }
    if (est.d_n) {
        k = ranura_de(est.d_id);
        if (k >= 0) { if (BOLSA_N(k) + est.d_n > 99) { est.tl_msg = "NO PUEDES LLEVAR MAS"; return; } }
        else {
            for (k = 0; k < 24 && (BOLSA_ID(k) || BOLSA_N(k)); k++) ;
            if (k == 24) { est.tl_msg = "MOCHILA LLENA"; return; }
        }
    }
    if (usados_n >= 256) { est.tl_msg = "LISTA DE USADOS LLENA"; return; }
    for (i = 0; i < usados_n && usados[i].llave != (unsigned int)est.tl_rl; i++) ;
    if (i == usados_n) { usados[i].llave = est.tl_rl; usados[i].n = 0; usados_n++; }
    usados[i].n++;
    guardar_usados();                       /* primero se anota, despues se entrega */
    if (est.d_n) {
        if (BOLSA_N(k) == 0) BOLSA_ID(k) = est.d_id;
        BOLSA_N(k) = BOLSA_N(k) + est.d_n;
    }
    DINERO = DINERO - 500 + est.d_zen;
    est.tl_modo = 0;
    est.tl_msg = "RECIBIDO!";
}

static void tl_entrada(unsigned int n)
{
    int paso = (n & PSP_CTRL_LEFT) ? -1 : 1;
    nombre_jugador(est.tl_yo);
    if (est.tl_modo >= 1 && est.en_caza) { est.tl_modo = 0; return; }
    if (!n) return;
    est.tl_msg = 0;
    if (est.tl_modo == 0) {
        if (n & PSP_CTRL_CIRCLE) {
            if (!est.tl_yo[0]) { est.tl_msg = "NO LEO TU NOMBRE"; return; }
            if (est.cursor == 0) {
                est.tl_modo = 1; est.tl_fila = 0;
                if (!est.tl_usos) est.tl_usos = 1;
                tl_ajustar();
            } else { est.tl_modo = 2; est.tl_dest = 1; est.tl_len = 0; est.tl_txt[0] = 0; }
        }
    } else if (est.tl_modo == 1) {
        if (n & PSP_CTRL_UP) est.tl_fila = (est.tl_fila + 5) % 6;
        if (n & PSP_CTRL_DOWN) est.tl_fila = (est.tl_fila + 1) % 6;
        if (n & (PSP_CTRL_LEFT | PSP_CTRL_RIGHT)) {
            if (est.tl_fila == 0) tl_ranura(paso);
            else if (est.tl_fila == 1) est.tl_cant += paso;
            else if (est.tl_fila == 2) est.tl_zen += paso * 100;
            else if (est.tl_fila == 3) est.tl_usos += paso;
        }
        if (n & PSP_CTRL_LTRIGGER) est.tl_zen -= 1000;
        if (n & PSP_CTRL_RTRIGGER) est.tl_zen += 1000;
        if (n & PSP_CTRL_CIRCLE) {
            if (est.tl_fila == 4) {
                int i; est.tl_modo = 2; est.tl_dest = 0;
                for (i = 0; est.tl_rem[i]; i++) est.tl_txt[i] = est.tl_rem[i];
                est.tl_len = i; est.tl_txt[i] = 0;
            } else if (est.tl_fila == 5) tl_crear();
        }
        if (n & PSP_CTRL_CROSS) est.tl_modo = 0;
        if (est.tl_modo == 1) tl_ajustar();
    } else if (est.tl_modo == 2) {
        int max = est.tl_dest ? 60 : 16;
        if (n & PSP_CTRL_LEFT) est.tl_kx = (est.tl_kx + 7) % 8;
        if (n & PSP_CTRL_RIGHT) est.tl_kx = (est.tl_kx + 1) % 8;
        if (n & PSP_CTRL_UP) est.tl_ky = (est.tl_ky + 4) % 5;
        if (n & PSP_CTRL_DOWN) est.tl_ky = (est.tl_ky + 1) % 5;
        if ((n & PSP_CTRL_CIRCLE) && est.tl_len < max) {
            est.tl_txt[est.tl_len++] = TL_TECLAS[est.tl_kx + est.tl_ky * 8];
            est.tl_txt[est.tl_len] = 0;
        }
        if ((n & PSP_CTRL_SQUARE) && est.tl_len > 0) est.tl_txt[--est.tl_len] = 0;
        if ((n & PSP_CTRL_TRIANGLE) && est.tl_len < max) {
            est.tl_txt[est.tl_len++] = ' '; est.tl_txt[est.tl_len] = 0;
        }
        if (n & (PSP_CTRL_START | PSP_CTRL_RTRIGGER)) {
            if (est.tl_dest) tl_leer();
            else {
                int i;
                while (est.tl_len && est.tl_txt[est.tl_len - 1] == ' ') est.tl_len--;
                for (i = 0; i < est.tl_len; i++) est.tl_rem[i] = est.tl_txt[i];
                est.tl_rem[est.tl_len] = 0;
                est.tl_modo = 1;
            }
        }
        if (n & PSP_CTRL_CROSS) est.tl_modo = est.tl_dest ? 0 : 1;
    } else if (est.tl_modo == 3) {
        if (n & (PSP_CTRL_CIRCLE | PSP_CTRL_CROSS)) est.tl_modo = 0;
    } else if (est.tl_modo == 4) {
        if (n & PSP_CTRL_CIRCLE) tl_canjear();
        if (n & PSP_CTRL_CROSS) est.tl_modo = 0;
    }
}

static void botones(SceCtrlData *pad, int num)
{
    static unsigned int antes = 0, inicio = 0;
    static int pulsado = 0;
    int i;

    for (i = 0; i < num; i++) {
        unsigned int b = pad[i].Buttons;
        unsigned int nuevo = b & ~antes;
        antes = b;
        rec_pad = b;
        rec_ana = ((unsigned int)pad[i].Lx << 8) | pad[i].Ly;
        {   /* SELECT retenido: el juego solo ve la patada al SOLTAR, y solo si no usaste una combinacion */
            static int sel_ret = 0, sel_combo = 0;
            static unsigned int sel_t0 = 0;
            if (est.en_caza && !est.menu) {
                if (b & PSP_CTRL_SELECT) {
                    if (nuevo & PSP_CTRL_SELECT) { sel_ret = 1; sel_combo = 0; sel_t0 = pad[i].TimeStamp; }
                    if (b & (PSP_CTRL_TRIANGLE | PSP_CTRL_CIRCLE | PSP_CTRL_SQUARE | PSP_CTRL_CROSS |
                             PSP_CTRL_UP | PSP_CTRL_DOWN | PSP_CTRL_LEFT | PSP_CTRL_RIGHT |
                             PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER)) sel_combo = 1;
                    pad[i].Buttons &= ~PSP_CTRL_SELECT;
                } else if (sel_ret) {
                    if (!sel_combo && pad[i].TimeStamp - sel_t0 < 400000) pad[i].Buttons |= PSP_CTRL_SELECT;
                    sel_ret = 0;
                }
            } else sel_ret = 0;
        }
        if ((b & (PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER | PSP_CTRL_SELECT)) ==
            (PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER | PSP_CTRL_SELECT) && (nuevo & (PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER | PSP_CTRL_SELECT))) {
            est.grabar = !est.grabar;                   /* L+R+SELECT: grabadora */
            if (!est.grabar) msg_t = 0;
        }
        {   /* circulo mantenido 0.4 s, sin mover la palanca ni otros botones */
            static unsigned int desde = 0;
            int quieto = pad[i].Lx > 90 && pad[i].Lx < 166 && pad[i].Ly > 90 && pad[i].Ly < 166;
            if (est.recoger && est.rapida && !est.menu && quieto && (b & PSP_CTRL_CIRCLE) &&
                !(b & (PSP_CTRL_TRIANGLE | PSP_CTRL_SQUARE | PSP_CTRL_CROSS |
                       PSP_CTRL_RTRIGGER | PSP_CTRL_SELECT))) {
                if (!desde) desde = pad[i].TimeStamp | 1;
                recolectando = pad[i].TimeStamp - desde > 400000;
            } else { desde = 0; recolectando = 0; }
        }
        if (!est.menu && est.en_caza && est.fauces >= 3 && !est.fauces_on &&
            (b & PSP_CTRL_SELECT) && (nuevo & PSP_CTRL_RIGHT)) est.fauces_on = 1;       /* FAUCES */
        if (!est.menu && est.en_caza && est.gremio == G_FURIBUNDO && (b & PSP_CTRL_SELECT) &&
            (b & (PSP_CTRL_TRIANGLE | PSP_CTRL_CIRCLE | PSP_CTRL_SQUARE | PSP_CTRL_CROSS))) {       /* EJECUCION / BERSERKER / ALIENTO / PASO DE BRASA */
            if (nuevo & (PSP_CTRL_TRIANGLE | PSP_CTRL_CIRCLE | PSP_CTRL_SQUARE | PSP_CTRL_CROSS)) {
                if (b & PSP_CTRL_TRIANGLE) furibundo_ejecucion();
                else if (b & PSP_CTRL_CIRCLE) {
                    if (est.imp >= IMP_COSTE && est.bz <= 0) { est.imp -= IMP_COSTE; est.bz = 600; est.rg = 100; est.temblor = 24; if (monstruo) *(volatile short *)(monstruo + 0xBC2) = 500; msg = "FRENESI!"; msg_t = 60; }
                    else { msg = est.bz > 0 ? "YA EN FRENESI" : "FALTA IMPETU"; msg_t = 30; }
                } else if (b & PSP_CTRL_SQUARE) {
                    if (mec_fauces && est.fauces >= 3 && !est.fauces_on) { est.fauces_on = 1; msg = "FAUCES! SUELTA UN CARGADO"; msg_t = 50; }
                    else { msg = "FALTAN GOLPES CARGADOS"; msg_t = 30; }
                } else {
                    if (est.imp >= 30 && est.dsc <= 0 && !est.dsc_ok) { est.imp -= 30; est.dsc = 1800; est.dsc_n = 0; est.temblor = 10; msg = "DESCARGA! 60 S"; msg_t = 50; }
                    else { msg = est.dsc > 0 || est.dsc_ok ? "DESCARGA ACTIVA" : "FALTA IMPETU"; msg_t = 30; }
                }
            }
            t_select = sceKernelGetSystemTimeLow();
            pad[i].Buttons &= ~(PSP_CTRL_TRIANGLE | PSP_CTRL_CIRCLE | PSP_CTRL_SQUARE | PSP_CTRL_CROSS);
            pulsado = 0;
            continue;
        }
        if (dsel) { dsel_entrada(nuevo); pad[i].Buttons = 0; pulsado = 0; continue; }
        if (hr_on) {
            hr_entrada(nuevo);
            if (hr_desde_menu) {            /* venia del menu: CRUZ vuelve a el (el menu sigue abierto debajo) */
                if (!hr_on) hr_desde_menu = 0;
                else if (hr_desde_menu == 1 && !hr_job && hr_vista == 0) { hr_on = 0; hr_desde_menu = 0; }
            }
            if (!hr_on) hr_cerrar();
            pad[i].Buttons = 0; pulsado = 0; continue;
        }
        if (!est.menu && (b & (PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER | PSP_CTRL_TRIANGLE)) ==
            (PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER | PSP_CTRL_TRIANGLE) && (nuevo & PSP_CTRL_TRIANGLE)) vd_pedir = 1;   /* volcado de RAM */
        if (!est.menu && est.grabar && (b & (PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER | PSP_CTRL_START)) ==
            (PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER | PSP_CTRL_START) && (nuevo & PSP_CTRL_START)) hr_marca++;   /* marca manual */
        if (fb_on && (nuevo & PSP_CTRL_SELECT)) {     /* SELECT cierra el explorador y vuelve al menu */
            fb_on = 0; fb_cancelar(); fb_virt_cerrar(); fb_arm = 0;
            pad[i].Buttons = 0; pulsado = 0; continue;
        }
        if (fb_on) { fb_entrada(nuevo); pad[i].Buttons = 0; pulsado = 0; continue; }
        if ((b & PSP_CTRL_SELECT) && (nuevo & PSP_CTRL_UP)) {
            est.menu = !est.menu;
            if (est.menu) {                     /* en caceria: menu reducido */
                est.menu_caza = est.en_caza;
                est.cursor = est.pag = 0;
                arma_reescanear();
                if (!est.menu_caza && est.pestana >= NPEST) est.pestana = 0;
            }
            if (!est.menu) { guardar_ajustes(); if (prog_cambiado) guardar_progreso(); if (lg_sucio) guardar_logros(); if (mae_sucio) guardar_maestria(); }
        } else if (est.menu && est.menu_caza) {
            int c;
            if (nuevo & PSP_CTRL_LTRIGGER) { est.pag = (est.pag + 4) % 5; est.cursor = 0; est.tienda_msg = 0; }
            if (nuevo & PSP_CTRL_RTRIGGER) { est.pag = (est.pag + 1) % 5; est.cursor = 0; est.tienda_msg = 0; }
            if (nuevo & PSP_CTRL_UP) est.cursor = (est.cursor + FILAS_CAZA[est.pag] - 1) % FILAS_CAZA[est.pag];
            if (nuevo & PSP_CTRL_DOWN) est.cursor = (est.cursor + 1) % FILAS_CAZA[est.pag];
            c = est.cursor;
            if (nuevo & (PSP_CTRL_UP | PSP_CTRL_DOWN)) est.tienda_msg = 0;
            if (est.pag == 3 && (nuevo & PSP_CTRL_CIRCLE)) comprar(c);
            if (est.pag == 4 && (nuevo & (PSP_CTRL_LEFT | PSP_CTRL_RIGHT | PSP_CTRL_CIRCLE))) {
                int paso = (nuevo & PSP_CTRL_LEFT) ? -1 : 1;
                if (c == 0) est.mod[5] = !est.mod[5];
                else if (c == 1) est.mod[6] = (est.mod[6] + 5 + paso) % 5;
                else est.cam_pend += paso;
                guardar_ajustes();
            }
            if (est.pag == 2 && (nuevo & (PSP_CTRL_LEFT | PSP_CTRL_RIGHT | PSP_CTRL_CIRCLE))) {
                int *v[7] = { &est.ver_barra, &est.ver_dano, &est.ver_combo, &est.abajo,
                              &est.recoger, &est.rapida, &est.ver_valores };
                if (c < 7) *v[c] = !*v[c];
                else if ((nuevo & PSP_CTRL_CIRCLE) && c == 9) { fb_on = 1; fb_abrir(); }
                else if ((nuevo & PSP_CTRL_CIRCLE) && c == 10) { est.grabar = !est.grabar; if (!est.grabar) msg_t = 0; }
                else if (nuevo & PSP_CTRL_CIRCLE) volcar(c == 7 ? RUTA "grabaciones/" "captura.bin" : RUTA "grabaciones/" "normal.bin");
            }
        } else if (est.menu) {
            int p = est.pestana, c;
            int tl = p == 6 && est.tl_modo;
            if (!tl && (nuevo & PSP_CTRL_LTRIGGER)) { est.pestana = pest_sig(p, -1); est.cursor = 0; if (est.pestana == 9) mods_cargar(); }
            if (!tl && (nuevo & PSP_CTRL_RTRIGGER)) { est.pestana = pest_sig(p, 1); est.cursor = 0; if (est.pestana == 9) mods_cargar(); }
            p = est.pestana;
            if (p == 6) tl_entrada(tl ? nuevo : 0);
            { int nf = p == 9 ? (pq_n ? pq_n : 1) : FILAS[p];
              if (!tl && (nuevo & PSP_CTRL_UP)) est.cursor = (est.cursor + nf - 1) % nf;
              if (!tl && (nuevo & PSP_CTRL_DOWN)) est.cursor = (est.cursor + 1) % nf; }
            if (p == 6 && !tl) tl_entrada(nuevo & PSP_CTRL_CIRCLE);
            c = est.cursor;
            if (p == 9 && (nuevo & (PSP_CTRL_LEFT | PSP_CTRL_RIGHT | PSP_CTRL_CIRCLE | PSP_CTRL_TRIANGLE))) taller_entrada(nuevo, est.cursor);
            else if ((nuevo & (PSP_CTRL_LEFT | PSP_CTRL_RIGHT | PSP_CTRL_CIRCLE)) || (p == 8 && (nuevo & PSP_CTRL_TRIANGLE))) {
                int paso = (nuevo & PSP_CTRL_LEFT) ? -1 : 1;
                if (p == 0) {
                    int *v[3] = { &est.ver_barra, &est.ver_dano, &est.ver_combo };
                    *v[c] = !*v[c];
                } else if (p == 1) {
                    if (c == 0) est.recoger = !est.recoger;
                    else if (c == 1) est.rapida = !est.rapida;
                    else est.zona = (est.zona + 3 + paso) % 3;
                } else if (p == 2) {
                    Prog *g = &est.prog[est.gremio];
                    if (est.combate) { /* bloqueado en combate */ }
                    else if (c == 0) {
                        est.gremio = (est.gremio + 9 + paso) % 9;
                        est.sangre = est.furia = 0;
                    } else if (!est.gremio) { }
                    else if (c == 6) {
                        if (nuevo & PSP_CTRL_CIRCLE) {
                            int k;
                            for (k = 0; k < 5; k++) g->p[k] = 0;
                            prog_cambiado = 1;
                        }
                    } else if (paso > 0 && (c <= 2 || est.gremio == G_VAMPIRO || est.gremio == G_CAZADOR || est.gremio == G_GUARDIAN || est.gremio == G_SAMURAI || est.gremio == G_ASESINO || est.gremio == G_SANADOR) &&
                               puntos_libres(g) > 0 && g->p[c - 1] < PUNTOS_MAX) {
                        g->p[c - 1]++;
                        prog_cambiado = 1;
                    }
                } else if (p == 5) {
                    if (nuevo & PSP_CTRL_CIRCLE) cobrar_logro(c);
                    else {
                        int t = est.cursor + paso * 6;
                        est.cursor = t < 0 ? 0 : t >= N_LOG ? N_LOG - 1 : t;
                    }
                } else if (p >= 10) {
                    nuevas_entrada(nuevo, p, c);
                } else if (p == 8) {
                    if (nuevo & PSP_CTRL_TRIANGLE) arma_reescanear();
                } else if (p == 7) {
                    static const int NM[8] = { 3, 4, 2, 2, 2, 2, 5, 8 };
                    if (c >= 8) {
                        if (c == 8) mec_fauces = !mec_fauces; else if (c == 9) mec_carga = !mec_carga;
                        else if (c == 10) { mec_caz = !mec_caz; if (mec_caz) cargar_caceria(); }
                        else { mec_ven = !mec_ven; if (mec_ven) cargar_caceria(); }
                        est.mec[0] = mec_fauces; est.mec[1] = mec_carga; est.mec[2] = mec_caz; est.mec[3] = mec_ven;
                        guardar_mecanicas();
                    } else {
                    est.mod[c] = (est.mod[c] + NM[c] + paso) % NM[c];
                    if (c == 7) est.cam_pend += paso;
                    guardar_ajustes();
                    }
                } else if (p != 3) { }
                else if (c == 0) est.ver_valores = !est.ver_valores;
                else if (c == 2) est.alfa = (est.alfa + 3 + paso) % 3;
                else if (c == 1) {                      /* nivel de prueba: 0 5 10 15 20 */
                    if (!est.combate) est.prueba = (est.prueba + 25 + paso * 5) % 25;
                }
            }
        } else if (b & PSP_CTRL_SELECT) {
            if (nuevo & PSP_CTRL_DOWN) {
                est.recoger = !est.recoger;
                msg = est.recoger ? "RECOGER SI" : "RECOGER NO"; msg_t = 60;
                guardar_ajustes();
            }
        }
        if (!est.menu && est.gremio == G_GUARDIAN && (b & PSP_CTRL_SELECT) &&
            (b & (PSP_CTRL_TRIANGLE | PSP_CTRL_CIRCLE | PSP_CTRL_SQUARE))) {     /* Furia acumulada / Bendicion / Grito */
            if (b & PSP_CTRL_TRIANGLE) {
                if (nuevo & (PSP_CTRL_TRIANGLE | PSP_CTRL_SELECT)) furia_acumulada();
            } else if (b & PSP_CTRL_CIRCLE) {
                if (nuevo & (PSP_CTRL_CIRCLE | PSP_CTRL_SELECT)) escudo_celestial();
            } else if (nuevo & (PSP_CTRL_SQUARE | PSP_CTRL_SELECT)) grito_guardia();
            t_select = sceKernelGetSystemTimeLow();
            pad[i].Buttons &= ~(PSP_CTRL_TRIANGLE | PSP_CTRL_CIRCLE | PSP_CTRL_SQUARE);
            pulsado = 0;
            continue;
        }
        if (!est.menu && est.gremio == G_SANADOR && (b & PSP_CTRL_SELECT) &&
            (b & (PSP_CTRL_TRIANGLE | PSP_CTRL_CIRCLE | PSP_CTRL_SQUARE | PSP_CTRL_CROSS))) {   /* curacion / cataplasma / escudo / bendicion */
            if (nuevo & (PSP_CTRL_TRIANGLE | PSP_CTRL_CIRCLE | PSP_CTRL_SQUARE | PSP_CTRL_CROSS | PSP_CTRL_SELECT)) {
                if (b & PSP_CTRL_TRIANGLE) sanador_hab(0);
                else if (b & PSP_CTRL_CIRCLE) sanador_hab(1);
                else if (b & PSP_CTRL_SQUARE) sanador_hab(2);
                else sanador_hab(3);
            }
            t_select = sceKernelGetSystemTimeLow();
            pad[i].Buttons &= ~(PSP_CTRL_TRIANGLE | PSP_CTRL_CIRCLE | PSP_CTRL_SQUARE | PSP_CTRL_CROSS);
            pulsado = 0;
            continue;
        }
        if (!est.menu && est.gremio == G_ASESINO && (b & PSP_CTRL_SELECT) &&
            (b & (PSP_CTRL_TRIANGLE | PSP_CTRL_CIRCLE | PSP_CTRL_SQUARE | PSP_CTRL_CROSS))) {   /* kunais / danza / fantasma / dash */
            if (nuevo & (PSP_CTRL_TRIANGLE | PSP_CTRL_CIRCLE | PSP_CTRL_SQUARE | PSP_CTRL_CROSS | PSP_CTRL_SELECT)) {
                if (b & PSP_CTRL_TRIANGLE) asesino_hab(0);
                else if (b & PSP_CTRL_SQUARE) asesino_hab(1);
                else if (b & PSP_CTRL_CIRCLE) asesino_hab(3);
                else asesino_hab(2);
            }
            t_select = sceKernelGetSystemTimeLow();
            pad[i].Buttons &= ~(PSP_CTRL_TRIANGLE | PSP_CTRL_CIRCLE | PSP_CTRL_SQUARE | PSP_CTRL_CROSS);
            pulsado = 0;
            continue;
        }
        if (!est.menu && est.gremio == G_LUCKY && (b & PSP_CTRL_SELECT) && !(b & PSP_CTRL_RTRIGGER) && (nuevo & PSP_CTRL_LTRIGGER)) {
            lucky_reroll();                                  /* SELECT + L: volver a tirar (1 vez por caza) */
            t_select = sceKernelGetSystemTimeLow();
            pad[i].Buttons &= ~PSP_CTRL_LTRIGGER;
            pulsado = 0;
            continue;
        }
        if (!est.menu && est.gremio == G_LUCKY && (b & PSP_CTRL_SELECT) &&
            (b & (PSP_CTRL_TRIANGLE | PSP_CTRL_CIRCLE | PSP_CTRL_SQUARE | PSP_CTRL_CROSS))) {   /* las 4 habilidades de la suerte */
            if (nuevo & (PSP_CTRL_TRIANGLE | PSP_CTRL_CIRCLE | PSP_CTRL_SQUARE | PSP_CTRL_CROSS | PSP_CTRL_SELECT)) {
                if (b & PSP_CTRL_TRIANGLE) lucky_hab(0);
                else if (b & PSP_CTRL_CIRCLE) lucky_hab(1);
                else if (b & PSP_CTRL_SQUARE) lucky_hab(2);
                else lucky_hab(3);
            }
            t_select = sceKernelGetSystemTimeLow();
            pad[i].Buttons &= ~(PSP_CTRL_TRIANGLE | PSP_CTRL_CIRCLE | PSP_CTRL_SQUARE | PSP_CTRL_CROSS);
            pulsado = 0;
            continue;
        }
        if (!est.menu && est.gremio == G_SAMURAI && !(b & PSP_CTRL_SELECT) && (nuevo & PSP_CTRL_SQUARE))
            { samurai_envaina(); if (est.s_modo == 0) s_enf = 1; }   /* enfundar */
        if (!est.menu && est.gremio == G_SAMURAI && (b & PSP_CTRL_SELECT) &&
            (b & (PSP_CTRL_TRIANGLE | PSP_CTRL_CIRCLE | PSP_CTRL_SQUARE | PSP_CTRL_CROSS))) {   /* sakura / concentrado / contraataque / dash */
            if (nuevo & (PSP_CTRL_TRIANGLE | PSP_CTRL_CIRCLE | PSP_CTRL_SQUARE | PSP_CTRL_CROSS | PSP_CTRL_SELECT)) {
                if (b & PSP_CTRL_TRIANGLE) tajo_sakura();
                else if (b & PSP_CTRL_CIRCLE) tajo_concentrado();
                else if (b & PSP_CTRL_SQUARE) contraataque();
                else samurai_dash();
            }
            t_select = sceKernelGetSystemTimeLow();
            pad[i].Buttons &= ~(PSP_CTRL_TRIANGLE | PSP_CTRL_CIRCLE | PSP_CTRL_SQUARE | PSP_CTRL_CROSS);
            pulsado = 0;
            continue;
        }
        if (!est.menu && est.gremio == G_CAZADOR && (b & PSP_CTRL_SELECT) &&
            (b & (PSP_CTRL_TRIANGLE | PSP_CTRL_CIRCLE | PSP_CTRL_SQUARE))) {   /* danza / provisiones / ultima reserva */
            if (nuevo & (PSP_CTRL_TRIANGLE | PSP_CTRL_CIRCLE | PSP_CTRL_SQUARE | PSP_CTRL_SELECT)) {
                if (b & PSP_CTRL_TRIANGLE) danza();
                else if (b & PSP_CTRL_CIRCLE) provisiones();
                else ultima_reserva();
            }
            t_select = sceKernelGetSystemTimeLow();
            pad[i].Buttons &= ~(PSP_CTRL_TRIANGLE | PSP_CTRL_CIRCLE | PSP_CTRL_SQUARE);
            pulsado = 0;
            continue;
        }
        if (!est.menu && est.gremio == G_VAMPIRO && (b & PSP_CTRL_SELECT) &&
            (b & (PSP_CTRL_TRIANGLE | PSP_CTRL_CIRCLE | PSP_CTRL_SQUARE))) {   /* furia / impacto / pacto */
            if (nuevo & (PSP_CTRL_TRIANGLE | PSP_CTRL_CIRCLE | PSP_CTRL_SQUARE | PSP_CTRL_SELECT)) {
                if (b & PSP_CTRL_TRIANGLE) activar_furia();
                else if (b & PSP_CTRL_CIRCLE) activar_impacto();
                else pacto_de_sangre();
            }
            t_select = sceKernelGetSystemTimeLow();
            pad[i].Buttons &= ~(PSP_CTRL_TRIANGLE | PSP_CTRL_CIRCLE | PSP_CTRL_SQUARE);
            pulsado = 0;
            continue;
        }
        if (b & PSP_CTRL_SELECT) t_select = sceKernelGetSystemTimeLow();
        if (b & PSP_CTRL_RTRIGGER) r_t = sceKernelGetSystemTimeLow();
        if (nuevo & PSP_CTRL_CROSS) x_t = sceKernelGetSystemTimeLow();
        if (!est.menu && est.gremio == G_SAMURAI && (nuevo & (PSP_CTRL_TRIANGLE | PSP_CTRL_CIRCLE))) {
            unsigned int ta = sceKernelGetSystemTimeLow();
            t_sa = ta;
        }
        if (!est.menu && (b & (PSP_CTRL_TRIANGLE | PSP_CTRL_CIRCLE | PSP_CTRL_RTRIGGER)))   /* tambien al mantener (cargas) */
            t_ataque = sceKernelGetSystemTimeLow();
        if (est.menu) {              /* el juego no recibe botones */
            pad[i].Buttons = 0;
            pulsado = 0;
            continue;
        }
        if (!est.recoger || !(b & PSP_CTRL_CIRCLE)) { pulsado = 0; continue; }
        if (!pulsado) { pulsado = 1; inicio = pad[i].TimeStamp; }
        unsigned int t = pad[i].TimeStamp - inicio;
        if (t > 250000 && (((t - 250000) / 70000) & 1) == 0)
            pad[i].Buttons &= ~PSP_CTRL_CIRCLE;
    }
}

/* ===== CAMARA (experimental): parametros del objeto de camara del juego (hallados en estados de RAM):
   0x09F4E3A0/A2 = giro (u16, 65536 por vuelta; ojo = objetivo + (sin, cos)), 0x09F4E3B8 = distancia horizontal (float) ===== */
static void camara_mod(void)
{
    static const float DM[5] = { 1.0f, 0.5f, 1.5f, 2.0f, 3.0f };
    volatile float *hd = (volatile float *)CAM_HD;
    float h0 = *hd;
    if (!(h0 > 0.5f && h0 < 3000.0f)) return;         /* el objeto de camara no parece valido */
    if (est.cam_pend) {                                /* giro de una sola vez (sin bucle con la palanca) */
        int y = *(volatile unsigned short *)CAM_YAW2;
        y = (y + est.cam_pend * 8192) & 0xFFFF;
        *(volatile unsigned short *)CAM_YAW = (unsigned short)y;
        *(volatile unsigned short *)CAM_YAW2 = (unsigned short)y;
        est.cam_pend = 0;
    }
    if (est.mod[5] & 1) *hd = 4.0f;
    else if (est.mod[6] % 5) *hd = h0 * DM[est.mod[6] % 5];
}

static int hook_peek(SceCtrlData *pad, int count)
{
    int r = sceCtrlPeekBufferPositive(pad, count);
    camara_mod();
    if (r > 0) botones(pad, r);
    return r;
}

static int hook_read(SceCtrlData *pad, int count)
{
    int r = sceCtrlReadBufferPositive(pad, count);
    camara_mod();
    if (r > 0) botones(pad, r);
    return r;
}

typedef struct {
    const char *nombre;
    unsigned short version, atributos;
    unsigned char len, vars;
    unsigned short funcs;
    unsigned int *nids;
    unsigned int *stubs;
} Imports;

static int en_ram(unsigned int a) { return a >= 0x08800000 && a < 0x0A000000 - 0x1000; }

static int igual(const char *s, const char *r)
{
    while (*r && *s == *r) { s++; r++; }
    return *r == 0 && *s == 0;
}

static void redirigir(unsigned int *stub, void *destino)
{
    stub[0] = 0x08000000 | (((unsigned int)destino >> 2) & 0x03FFFFFF);
    stub[1] = 0;
    sceKernelDcacheWritebackInvalidateRange(stub, 8);
    sceKernelIcacheInvalidateRange(stub, 8);
}

static void instalar(void)
{
    unsigned int a;
    int i;

    for (a = 0x08800000; a < 0x0A000000 - sizeof(Imports); a += 4) {
        Imports *im = (Imports *)a;
        int ctrl, disp, io;

        if (!en_ram((unsigned int)im->nombre) || im->len < 5 || im->len > 7) continue;
        ctrl = igual(im->nombre, "sceCtrl");
        disp = igual(im->nombre, "sceDisplay");
        io = igual(im->nombre, "IoFileMgrForUser");
        if (!ctrl && !disp && !io) continue;
        if (!en_ram((unsigned int)im->nids) || !en_ram((unsigned int)im->stubs)) continue;
        if (im->funcs > 64) continue;

        for (i = 0; i < im->funcs; i++) {
            unsigned int *stub = im->stubs + i * 2;
            if (stub == (unsigned int *)sceCtrlPeekBufferPositive ||
                stub == (unsigned int *)sceCtrlReadBufferPositive ||
                stub == (unsigned int *)sceDisplaySetFrameBuf) continue;
            if (ctrl && im->nids[i] == NID_PEEK) redirigir(stub, hook_peek);
            if (ctrl && im->nids[i] == NID_READ) redirigir(stub, hook_read);
            if (disp && im->nids[i] == NID_FRAME) redirigir(stub, hook_frame);
            if (io) {
                unsigned int n = im->nids[i];
                if (stub == (unsigned int *)sceIoOpen || stub == (unsigned int *)sceIoRead ||
                    stub == (unsigned int *)sceIoLseek || stub == (unsigned int *)sceIoClose ||
                    stub == (unsigned int *)sceIoReadAsync || stub == (unsigned int *)sceIoLseekAsync) continue;
                if (n == NID_IOPEN) redirigir(stub, hook_iopen);
                else if (n == NID_IOREAD) redirigir(stub, hook_iread);
                else if (n == NID_ILSEEK) redirigir(stub, hook_ilseek);
                else if (n == NID_ICLOSE) redirigir(stub, hook_iclose);
                else if (n == NID_IREADA) redirigir(stub, hook_ireada);
                else if (n == NID_ILSEEKA) redirigir(stub, hook_ilseeka);
            }
        }
    }
}

/* lista de funciones del sistema que importa el juego (modulo y NID): para localizar el descifrado de DATA.BIN */
static void imports_volcar(void)
{
    unsigned int a;
    int i, k;
    io_f = sceIoOpen(RUTA "grabaciones/" "imports.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (io_f < 0) return;
    io_tn = 0;
    for (a = 0x08800000; a < 0x0A000000 - sizeof(Imports); a += 4) {
        Imports *im = (Imports *)a;
        const char *n;
        int ok = 1;
        if (!en_ram((unsigned int)im->nombre) || im->len < 5 || im->len > 7) continue;
        if (!en_ram((unsigned int)im->nids) || !en_ram((unsigned int)im->stubs)) continue;
        if (im->funcs == 0 || im->funcs > 300) continue;
        n = im->nombre;
        for (k = 0; k < 40 && n[k]; k++) if (n[k] < 33 || n[k] > 126) ok = 0;
        if (!ok || k < 4 || k >= 40) continue;
        io_s(n); io_c('\n');
        for (i = 0; i < im->funcs; i++) { io_c(' '); io_h(im->nids[i]); io_c(' '); io_h((unsigned int)(im->stubs + i * 2)); io_c('\n'); }
    }
    if (io_tn) sceIoWrite(io_f, io_txt, io_tn);
    sceIoClose(io_f);
}

/* crea datos/ y grabaciones/ y mueve ahi los archivos viejos de la carpeta principal */
static void mover(const char *sub, const char *n)
{
    char o[96], d[96];
    int i = 0, j = 0, k;
    const char *r = RUTA;
    while (r[i]) { o[i] = r[i]; d[i] = r[i]; i++; }
    o[i] = 0; j = i;
    for (k = 0; sub[k]; k++) d[j++] = sub[k];
    for (k = 0; n[k]; k++) { o[i++] = n[k]; d[j++] = n[k]; }
    o[i] = 0; d[j] = 0;
    sceIoRename(o, d);
}

static void carpetas(void)
{
    static const char *const D[] = { "ajustes.bin", "gremios.bin", "logros.bin", "records.bin", "usados.bin", "codigos.txt" };
    static const char *const G[] = { "normal.bin", "captura.bin", "mision.txt", "diff.txt" };
    int i;
    sceIoMkdir(RUTA "datos", 0777);
    sceIoMkdir(RUTA "grabaciones", 0777);
    sceIoMkdir(RUTA "mods", 0777);
    for (i = 0; i < 6; i++) mover("datos/", D[i]);
    for (i = 0; i < 4; i++) mover("grabaciones/", G[i]);
}

int module_start(SceSize args, void *argp)
{
    carpetas();
    cargar_ajustes();
    est.abajo = 1;
    cargar_records();
    cargar_logros(); gz_cargar(); dif_cargar();
    cargar_usados();
    cargar_progreso();
    cargar_maestria();
    cargar_mecanicas();
    if (mec_caz || mec_ven || mec_dia) cargar_caceria();
    instalar();
    return 0;
}
