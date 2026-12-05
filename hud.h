/* Dibujo del HUD sobre el framebuffer (sin dependencias del PSP) */
static const unsigned char FUENTE[][5] = {
 {0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},{0x18,0x14,0x12,0x7F,0x10},
 {0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},{0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},
 {0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},{0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},
 {0x7F,0x09,0x09,0x09,0x01},{0x3E,0x41,0x49,0x49,0x7A},{0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},{0x20,0x40,0x41,0x3F,0x01},
 {0x7F,0x08,0x14,0x22,0x41},{0x7F,0x40,0x40,0x40,0x40},{0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
 {0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},{0x01,0x01,0x7F,0x01,0x01},
 {0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},{0x63,0x14,0x08,0x14,0x63},{0x07,0x08,0x70,0x08,0x07},
 {0x61,0x51,0x49,0x45,0x43},{0x20,0x10,0x08,0x04,0x02},{0x00,0x00,0x5F,0x00,0x00},
 {0x00,0x36,0x36,0x00,0x00},{0x08,0x14,0x22,0x41,0x00},{0x00,0x41,0x22,0x14,0x08}
};

#include "marco.h"

typedef struct { int sin_uso; } Lienzo;

#define RGB(r,g,b) ((unsigned int)((r)|((g)<<8)|((b)<<16)))

/* cada rectangulo son dos vertices (sprite) que dibuja el GE */
typedef struct { unsigned int color; short x, y, z, relleno; } Vertice;
#define MAX_VERT 16000
static Vertice vert[MAX_VERT] __attribute__((aligned(16)));
static int n_vert = 0;

static void rect(Lienzo *l, int x, int y, int w, int h, unsigned int c)
{
    Vertice *v;
    if (w <= 0 || h <= 0 || n_vert + 2 > MAX_VERT) return;
    v = &vert[n_vert];
    v[0].color = v[1].color = 0xFF000000u | c;
    v[0].x = x; v[0].y = y; v[0].z = 0;
    v[1].x = x + w; v[1].y = y + h; v[1].z = 0;
    n_vert += 2;
}

static int glifo(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'z') c -= 32;
    if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
    if (c == '/') return 36;
    if (c == '!') return 37;
    if (c == ':') return 38;
    if (c == '<') return 39;
    if (c == '>') return 40;
    return -1;
}

static void trazo(Lienzo *l, int x, int y, const char *s, int e, unsigned int c)
{
    for (; *s; s++, x += 6 * e) {
        int g = glifo(*s), i, j;
        if (g < 0) continue;
        for (i = 0; i < 5; i++)
            for (j = 0; j < 7; j++)
                if (FUENTE[g][i] & (1 << j)) rect(l, x + i * e, y + j * e, e, e, c);
    }
}

static void texto(Lienzo *l, int x, int y, const char *s, int e, unsigned int c)
{
    trazo(l, x + 1, y + 1, s, e, RGB(0,0,0));
    trazo(l, x, y, s, e, c);
}

static int largo(const char *s) { int n = 0; while (s[n]) n++; return n; }

static char *numero(char *p, int v)
{
    char t[12]; int n = 0;
    if (v < 0) v = 0;
    do { t[n++] = '0' + v % 10; v /= 10; } while (v);
    while (n) *p++ = t[--n];
    *p = 0;
    return p;
}

typedef struct { int dmg, vida, tam; } Golpe;

#define NIVEL_MAX 21
#define PUNTOS_MAX 15
enum { P_VIDA, P_AGUANTE, P_DRENAR, P_DURACION, P_DANO };
typedef struct { int xp; unsigned char nivel, p[5], libre[2]; } Prog;

static int xp_para(int nivel) { return 60 * nivel * nivel + 940 * nivel; }

static int puntos_libres(const Prog *g)
{
    return 3 * (g->nivel - 1) - g->p[0] - g->p[1] - g->p[2] - g->p[3] - g->p[4];
}

typedef struct {
    const char *nombre;
    int hp, max, st, st_max, rastro, aviso_t;
    const char *aviso;
    Golpe golpes[6];
    int intro, temblor;
    int combo, dps, record, golpes_n, segundos, resumen;
    /* ajustes */
    int ver_barra, ver_dano, ver_combo, abajo, recoger, menu, cursor;
    int gremio, zona;           /* zona: 0 no filtrar, 1 candidato A, 2 candidato B */
    int sangre, furia, reloj;   /* sangre 0..100, furia en cuadros */
    int zona_a, zona_b, zona_m;
    int mejor, nuevo_record, completa;
    int pestana, ver_valores, cura, cura_t, en_caza;
    Prog prog[9];
    int combate;
    int val[5];                 /* valores del jugador sin confirmar */
} Estado;

static void barra(Lienzo *l, int x, int y, int w, int h, int v, int rastro, int max,
                  unsigned int claro, unsigned int oscuro)
{
    int lleno = max > 0 ? w * v / max : 0, r = max > 0 ? w * rastro / max : 0;
    if (lleno > w) lleno = w;
    if (r > w) r = w;
    rect(l, x - 2, y - 2, w + 4, h + 4, RGB(200,170,90));   /* marco dorado */
    rect(l, x - 1, y - 1, w + 2, h + 2, RGB(20,16,12));
    rect(l, x, y, w, h, RGB(48,40,36));
    if (r > lleno) rect(l, x + lleno, y, r - lleno, h, RGB(255,235,200)); /* dano reciente */
    rect(l, x, y, lleno, h / 2, claro);
    rect(l, x, y + h / 2, lleno, h - h / 2, oscuro);
}

static void centrado(Lienzo *l, int y, const char *s, int e, unsigned int c)
{
    texto(l, 240 - largo(s) * 3 * e, y, s, e, c);
}

static void rombo(Lienzo *l, int cx, int cy, int r, unsigned int c)
{
    int i;
    for (i = -r; i <= r; i++) {
        int a = r - (i < 0 ? -i : i);
        rect(l, cx - a, cy + i, a * 2 + 1, 1, c);
    }
}

static void par(Lienzo *l, int x, int y, const char *nombre, int v, const char *fin)
{
    char t[40], *p = t;
    while (*nombre) *p++ = *nombre++;
    p = numero(p, v);
    while (*fin) *p++ = *fin++;
    *p = 0;
    texto(l, x, y, t, 1, RGB(235,230,215));
}

static const char *rango_caza(int s) { return s < 180 ? "S" : s < 360 ? "A" : s < 600 ? "B" : "C"; }

/* relleno de la barra, sin marco (el marco es el arte) */
static void relleno(Lienzo *l, int x, int y, int w, int h, int v, int rastro, int max,
                    unsigned int claro, unsigned int oscuro)
{
    int lleno = max > 0 ? w * v / max : 0, r = max > 0 ? w * rastro / max : 0;
    if (lleno > w) lleno = w;
    if (r > w) r = w;
    rect(l, x, y, w, h, RGB(38,28,24));
    if (r > lleno) rect(l, x + lleno, y, r - lleno, h, RGB(255,235,200));
    rect(l, x, y, lleno, h, oscuro);
    rect(l, x, y, lleno, h / 2, claro);
}

static void panel_jefe(Lienzo *l, Estado *e)
{
    unsigned int a, b, i;
    char t[32], *p;
    int x = 112, w = 256, y = e->abajo ? 238 : 37, hp;

    if (e->hp * 2 > e->max)      { a = RGB(110,230,90); b = RGB(50,150,40); }
    else if (e->hp * 5 > e->max) { a = RGB(250,215,70); b = RGB(185,140,20); }
    else if (e->reloj & 8)       { a = RGB(255,130,100); b = RGB(215,50,40); }  /* capturable: parpadea */
    else                         { a = RGB(245,80,60);  b = RGB(150,30,25); }

    if (e->temblor > 0) x += (e->temblor & 2) ? 2 : -2;
    hp = e->intro < 30 ? e->hp * e->intro / 30 : e->hp;

    centrado(l, y, e->nombre, 1, RGB(255,225,150));
    p = numero(t, e->hp); *p++ = '/'; numero(p, e->max);
    texto(l, x + w - largo(t) * 6, y, t, 1, RGB(255,255,255));
    relleno(l, x, y + 12, w, 8, hp, e->intro < 30 ? 0 : e->rastro, e->max, a, b);
    relleno(l, x, y + 23, w, 2, e->st, 0, e->st_max, RGB(110,190,255), RGB(50,110,200));
    for (i = 0; i < sizeof(MARCO) / sizeof(MARCO[0]); i++)
        rect(l, x - 22 + MARCO[i][0], y + 7 + MARCO[i][1], MARCO[i][2], MARCO[i][3],
             MARCO_COL[MARCO[i][4]]);
    rect(l, x + w / 5, y + 11, 1, 10, RGB(255,255,255));   /* marca de captura: 20% */
}

static const char *const GREMIOS[9] = { "NINGUNO", "CAZADOR", "GUARDIAN", "SANADOR", "ASESINO",
                                        "EVASOR", "BOMBARDERO", "VAMPIRO", "ODIN" };
#define G_VAMPIRO 7

static void barra_sangre(Lienzo *l, Estado *e)
{
    int y = e->abajo ? 222 : 70, lleno, brillo;
    const Prog *pr = &e->prog[G_VAMPIRO];
    int dur = (15 + pr->p[P_DURACION]) * 30, w = 90 + pr->p[P_DURACION] * 9;
    int v = e->furia ? e->furia * 100 / dur : e->sangre;
    unsigned int c = e->furia ? RGB(255,60,60) : e->sangre >= 100 && (e->reloj & 8) ?
                     RGB(255,120,120) : RGB(190,20,35);
    barra(l, 114, y, w, 4, v, 0, 100, c, e->furia ? RGB(170,10,20) : c);
    lleno = w * v / 100;
    brillo = (e->reloj * 2) % 120;            /* destello que recorre la sangre */
    if (brillo + 4 < lleno) rect(l, 114 + brillo, y, 4, 4, RGB(255,170,170));
    if (v >= 100 || e->furia) {               /* gota que cae del extremo */
        int cae = e->reloj % 18;
        rect(l, 114 + lleno - 3, y + 6 + cae / 2, 2, 3, RGB(200,15,30));
    }
    texto(l, 114, y + 8, e->furia ? "FURIA DE SANGRE" : e->sangre >= 100 ? "SELECT TRI" : "SANGRE",
          1, c);
    par(l, 210, y + 8, "NV ", pr->nivel, "");
}

/* borde, goteo y estallido al activar */
static void efectos_furia(Lienzo *l, Estado *e)
{
    static const short GX[8] = { 18, 61, 97, 140, 332, 377, 425, 458 };
    int i, g = (e->reloj & 8) ? 6 : 3;
    int paso = (15 + e->prog[G_VAMPIRO].p[P_DURACION]) * 30 - e->furia;

    rect(l, 0, 0, 480, g, RGB(190,15,25));
    rect(l, 0, 272 - g, 480, g, RGB(190,15,25));
    rect(l, 0, g, g, 272 - 2 * g, RGB(190,15,25));
    rect(l, 480 - g, g, g, 272 - 2 * g, RGB(190,15,25));

    for (i = 0; i < 8; i++) {                 /* hilos de sangre arriba */
        int t = (e->reloj + i * 23) % 90;
        int largo_h = t < 45 ? t / 2 : 22;
        int caida = t < 45 ? 0 : (t - 45) * 2;
        rect(l, GX[i], g, 2, largo_h, RGB(150,8,18));
        rect(l, GX[i] - 1, g + largo_h + caida, 4, 4, RGB(205,20,35));
    }
    if (paso < 18) {                          /* dos anillos que se abren */
        for (i = 0; i < 2; i++) {
            int r = (paso - i * 5) * 14, a = r * 3 / 5;
            if (r <= 0) continue;
            rect(l, 240 - r, 136 - a, 2 * r, 3, RGB(255,50,50));
            rect(l, 240 - r, 136 + a, 2 * r, 3, RGB(255,50,50));
            rect(l, 240 - r, 136 - a, 3, 2 * a, RGB(255,50,50));
            rect(l, 240 + r, 136 - a, 3, 2 * a + 3, RGB(255,50,50));
        }
    }
}

static void resumen(Lienzo *l, Estado *e)
{
    int paso = 240 - e->resumen;          /* 0 al aparecer */
    int abre = paso < 20 ? paso : 20;
    int ancho = 220 * abre / 20, luz = paso < 30 ? 80 + paso * 175 / 30 : 255;

    rect(l, 240 - ancho / 2 - 1, 83, ancho + 2, 106, RGB(200,170,90));
    rect(l, 240 - ancho / 2, 84, ancho, 104, RGB(18,12,10));
    if (abre < 20) return;
    centrado(l, 92, "PRESA ABATIDA", 2, RGB(luz, luz * 3 / 4, luz / 4));
    rect(l, 150, 112, 180, 1, RGB(200,170,90));
    par(l, 145, 120, "TIEMPO: ", e->segundos, " S");
    par(l, 145, 132, "GOLPE MAX: ", e->record, "");
    par(l, 145, 144, "GOLPES: ", e->golpes_n, "");
    par(l, 145, 156, "DPS: ", e->dps, "");
    texto(l, 280, 120, "RANGO", 1, RGB(235,230,215));
    texto(l, 285, 134, rango_caza(e->segundos), 4, RGB(255,205,60));
    if (e->nuevo_record) {
        if (e->reloj & 8) centrado(l, 174, "NUEVO RECORD!", 1, RGB(255,120,60));
    } else if (e->mejor) par(l, 145, 174, "RECORD: ", e->mejor, " S");
}

static const int FILAS[4] = { 4, 2, 7, 4 };

static const char *const NOMBRE_VAL[5] = { "VIDA: ", "VIDA ROJA: ", "VIDA MAXIMA: ", "AGUANTE: ", "AGUANTE MAXIMO: " };

/* valores en vivo, para jugar mientras se miran */
static void valores(Lienzo *l, Estado *e)
{
    int i;
    if (!e->en_caza) return;
    for (i = 0; i < 5; i++) par(l, 112, 100 + i * 11, NOMBRE_VAL[i], e->val[i], "");
}

static void ficha(Lienzo *l, Estado *e)
{
    static const char *const MEJ[5] = { "VIDA", "AGUANTE", "DRENAR", "DURACION FURIA", "DANO FURIA" };
    const Prog *g = &e->prog[e->gremio];
    int i;

    for (i = 0; i < 6; i++) {
        unsigned int c = e->cursor == i + 1 ? RGB(255,215,80) : RGB(200,200,200);
        int y = 96 + i * 13, propia = i < 2 || e->gremio == G_VAMPIRO;
        if (e->cursor == i + 1) texto(l, 126, y, ">", 1, c);
        if (i == 5) { texto(l, 136, y, "REINICIAR PUNTOS", 1, c); break; }
        texto(l, 136, y, MEJ[i], 1, propia && e->gremio ? c : RGB(100,100,100));
        if (!e->gremio || !propia) continue;
        par(l, 240, y, "", g->p[i], "/15");
        rect(l, 282, y + 2, 60, 3, RGB(60,45,40));
        rect(l, 282, y + 2, g->p[i] * 4, 3, RGB(220,60,50));
    }
    if (!e->gremio) { centrado(l, 180, "ELIGE UN GREMIO", 1, RGB(170,170,170)); return; }
    par(l, 136, 177, "NIVEL ", g->nivel, "/21");
    par(l, 250, 177, "PUNTOS ", puntos_libres(g), "");
    if (g->nivel >= NIVEL_MAX) texto(l, 136, 189, "NIVEL MAXIMO", 1, RGB(255,215,80));
    else {
        par(l, 136, 189, "XP ", g->xp, "");
        par(l, 250, 189, "DE ", xp_para(g->nivel), "");
    }
    if (e->combate) centrado(l, 60 + 144, "EN COMBATE: BLOQUEADO", 1, RGB(255,110,90));
}

static void menu(Lienzo *l, Estado *e)
{
    static const char *const PEST[4] = { "HUD", "CAZA", "GREMIO", "DEPURAR" };
    static const char *const OP[4][4] = {
        { "BARRA", "DANO", "COMBO Y DPS", "POSICION" },
        { "AUTO RECOGER", "SOLO MI ZONA" },
        { "GREMIO" },
        { "VER VALORES", "GUARDAR JUGADOR", "GUARDAR NORMAL", "GUARDAR CAPTURA" } };
    int i, p = e->pestana;

    rect(l, 119, 49, 242, 182, RGB(200,170,90));
    rect(l, 120, 50, 240, 180, RGB(18,12,10));
    for (i = 0; i < 4; i++) {
        int x = 124 + i * 59;
        if (i == p) rect(l, x, 54, 55, 15, RGB(120,30,25));
        texto(l, x + 28 - largo(PEST[i]) * 3, 58, PEST[i], 1,
              i == p ? RGB(255,225,150) : RGB(140,140,140));
    }
    rect(l, 124, 72, 232, 1, RGB(200,170,90));

    for (i = 0; i < FILAS[p]; i++) {
        const char *v = "";
        unsigned int c = i == e->cursor ? RGB(255,215,80) : RGB(200,200,200);
        int y = 82 + i * 14;
        if (p == 2 && i > 0) break;
        if (p == 0) v = i == 3 ? (e->abajo ? "ABAJO" : "ARRIBA") :
                        (i == 0 ? e->ver_barra : i == 1 ? e->ver_dano : e->ver_combo) ? "SI" : "NO";
        else if (p == 1) v = i == 0 ? (e->recoger ? "SI" : "NO") :
                        e->zona == 0 ? "NO" : e->zona == 1 ? "A" : "B";
        else if (p == 2) v = GREMIOS[e->gremio];
        else v = i == 0 ? (e->ver_valores ? "SI" : "NO") : "CIRCULO";
        if (i == e->cursor) texto(l, 126, y, ">", 1, c);
        texto(l, 136, y, OP[p][i], 1, c);
        texto(l, 280, y, v, 1, c);
    }

    if (p == 2) ficha(l, e);
    if (p == 3) {
        if (e->en_caza)
            for (i = 0; i < 5; i++) par(l, 136, 142 + i * 11, NOMBRE_VAL[i], e->val[i], "");
        else texto(l, 136, 142, "SIN CACERIA", 1, RGB(150,150,150));
        par(l, 260, 142, "ZONA: ", e->zona_a, "");
        par(l, 260, 153, "MONSTRUO: ", e->zona_m, "");
    }
    if (!(p == 2 && e->combate)) centrado(l, 204, "L R: PESTANA", 1, RGB(150,150,150));
    centrado(l, 217, "SELECT Y ARRIBA: CERRAR", 1, RGB(150,150,150));
}

static void dibujar(Lienzo *l, Estado *e)
{
    char t[32];
    int i;

    if (e->resumen > 0) { resumen(l, e); return; }
    if (e->hp <= 0) return;
    if (e->furia) efectos_furia(l, e);
    if (e->cura_t > 0) {                      /* vida robada, sube flotando */
        char c[16], *p = c;
        const char *s = "VIDA ";
        while (*s) *p++ = *s++;
        numero(p, e->cura);
        texto(l, 112, 130 - (40 - e->cura_t) / 2, c, 2, RGB(120,255,120));
    }
    if (e->ver_barra) panel_jefe(l, e);
    if (e->gremio == G_VAMPIRO) barra_sangre(l, e);
    if (e->gremio && e->gremio != G_VAMPIRO) {
        texto(l, 114, e->abajo ? 222 : 70, GREMIOS[e->gremio], 1, RGB(255,225,150));
        par(l, 190, e->abajo ? 222 : 70, "NV ", e->prog[e->gremio].nivel, "");
    }

    if (e->ver_dano)
        for (i = 0; i < 6; i++) {
            Golpe *g = &e->golpes[i];
            if (g->vida <= 0) continue;
            numero(t, g->dmg);
            texto(l, 130 + i * 34, 70 + g->vida, t, g->tam == 1 ? 1 : 2,
                  g->tam == 3 ? RGB(255,80,60) : g->tam == 2 ? RGB(255,205,60) : RGB(255,255,255));
        }

    if (e->ver_combo && e->golpes_n) {
        if (e->combo >= 2) {
            const char *r = e->combo >= 12 ? "S" : e->combo >= 8 ? "A" : e->combo >= 5 ? "B" :
                            e->combo >= 3 ? "C" : "D";
            texto(l, 345, 72, r, 4, RGB(255,150,60));
            par(l, 345, 104, "X", e->combo, "");
        }
        par(l, 112, e->abajo ? 244 : 37, "DPS ", e->dps, "");
    }

    if (e->aviso) centrado(l, e->abajo ? 45 : 92, e->aviso, 2, RGB(255,215,80));
}
