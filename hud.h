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

typedef struct { int sin_uso; } Lienzo;

#define RGB(r,g,b) ((unsigned int)((r)|((g)<<8)|((b)<<16)))

/* cada rectangulo son dos vertices (sprite) que dibuja el GE */
typedef struct { unsigned int color; short x, y, z, relleno; } Vertice;
#define MAX_VERT 8000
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

typedef struct {
    const char *nombre;
    int hp, max, st, st_max, rastro, aviso_t;
    const char *aviso;
    Golpe golpes[6];
    int intro, temblor;
    int combo, dps, record, golpes_n, segundos, resumen;
    /* ajustes */
    int ver_barra, ver_dano, ver_combo, abajo, recoger, menu, cursor;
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

static void panel_jefe(Lienzo *l, Estado *e)
{
    unsigned int a, b, oro = RGB(200,170,90);
    char t[32], *p;
    int x = 112, w = 256, y = e->abajo ? 244 : 37, hp;

    if (e->hp * 2 > e->max)      { a = RGB(110,230,90); b = RGB(50,150,40); }
    else if (e->hp * 4 > e->max) { a = RGB(250,215,70); b = RGB(185,140,20); }
    else                         { a = RGB(245,80,60);  b = RGB(150,30,25); }

    if (e->temblor > 0) x += (e->temblor & 2) ? 2 : -2;
    hp = e->intro < 30 ? e->hp * e->intro / 30 : e->hp;

    centrado(l, y, e->nombre, 1, RGB(255,225,150));
    p = numero(t, e->hp); *p++ = '/'; numero(p, e->max);
    texto(l, x + w - largo(t) * 6, y, t, 1, RGB(255,255,255));
    barra(l, x, y + 12, w, 8, hp, e->intro < 30 ? 0 : e->rastro, e->max, a, b);
    barra(l, x, y + 23, w, 2, e->st, 0, e->st_max, RGB(110,190,255), RGB(50,110,200));
    /* remates y marcas cada 25 por ciento */
    rombo(l, x - 6, y + 16, 7, oro);  rombo(l, x - 6, y + 16, 3, RGB(150,30,25));
    rombo(l, x + w + 5, y + 16, 7, oro);  rombo(l, x + w + 5, y + 16, 3, RGB(150,30,25));
    rect(l, x + w / 4, y + 12, 1, 8, oro);
    rect(l, x + w / 2, y + 12, 1, 8, oro);
    rect(l, x + w * 3 / 4, y + 12, 1, 8, oro);
}

static void resumen(Lienzo *l, Estado *e)
{
    int paso = 240 - e->resumen;          /* 0 al aparecer */
    int abre = paso < 20 ? paso : 20;
    int ancho = 220 * abre / 20, luz = paso < 30 ? 80 + paso * 175 / 30 : 255;

    rect(l, 240 - ancho / 2 - 1, 83, ancho + 2, 90, RGB(200,170,90));
    rect(l, 240 - ancho / 2, 84, ancho, 88, RGB(18,12,10));
    if (abre < 20) return;
    centrado(l, 92, "PRESA ABATIDA", 2, RGB(luz, luz * 3 / 4, luz / 4));
    rect(l, 150, 112, 180, 1, RGB(200,170,90));
    par(l, 145, 120, "TIEMPO: ", e->segundos, " S");
    par(l, 145, 132, "GOLPE MAX: ", e->record, "");
    par(l, 145, 144, "GOLPES: ", e->golpes_n, "");
    par(l, 145, 156, "DPS: ", e->dps, "");
    texto(l, 280, 120, "RANGO", 1, RGB(235,230,215));
    texto(l, 285, 134, rango_caza(e->segundos), 4, RGB(255,205,60));
}

static void menu(Lienzo *l, Estado *e)
{
    static const char *op[5] = { "BARRA", "DANO", "COMBO Y DPS", "POSICION", "AUTO RECOGER" };
    int i;
    rect(l, 139, 79, 202, 100, RGB(200,170,90));
    rect(l, 140, 80, 200, 98, RGB(18,12,10));
    centrado(l, 85, "AJUSTES", 1, RGB(255,225,150));
    for (i = 0; i < 5; i++) {
        int v = i == 0 ? e->ver_barra : i == 1 ? e->ver_dano : i == 2 ? e->ver_combo :
                i == 3 ? e->abajo : e->recoger;
        unsigned int c = i == e->cursor ? RGB(255,215,80) : RGB(200,200,200);
        if (i == e->cursor) texto(l, 145, 100 + i * 13, ">", 1, c);
        texto(l, 155, 100 + i * 13, op[i], 1, c);
        texto(l, 280, 100 + i * 13, i == 3 ? (v ? "ABAJO" : "ARRIBA") : (v ? "SI" : "NO"), 1, c);
    }
    centrado(l, 167, "SELECT Y ARRIBA: CERRAR", 1, RGB(150,150,150));
}

static void dibujar(Lienzo *l, Estado *e)
{
    char t[32];
    int i;

    if (e->resumen > 0) { resumen(l, e); return; }
    if (e->hp <= 0) return;
    if (e->ver_barra) panel_jefe(l, e);

    if (e->ver_dano)
        for (i = 0; i < 6; i++) {
            Golpe *g = &e->golpes[i];
            if (g->vida <= 0) continue;
            numero(t, g->dmg);
            texto(l, 130 + i * 40, 70 + g->vida, t, g->tam == 1 ? 1 : 2,
                  g->tam == 3 ? RGB(255,80,60) : g->tam == 2 ? RGB(255,205,60) : RGB(255,255,255));
        }

    if (e->ver_combo && e->golpes_n) {
        if (e->combo >= 2) {
            const char *r = e->combo >= 12 ? "S" : e->combo >= 8 ? "A" : e->combo >= 5 ? "B" :
                            e->combo >= 3 ? "C" : "D";
            texto(l, 390, 124, r, 4, RGB(255,150,60));
            par(l, 390, 156, "X", e->combo, "");
        }
        par(l, 390, 168, "DPS ", e->dps, "");
    }

    if (e->aviso) centrado(l, e->abajo ? 45 : 68, e->aviso, 2, RGB(255,215,80));
}
