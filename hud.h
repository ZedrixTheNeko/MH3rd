/* Dibujo del HUD sobre el framebuffer (sin dependencias del PSP) */
static const unsigned char FUENTE[][5] = {
 {0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},{0x18,0x14,0x12,0x7F,0x10},
 {0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},{0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},
 {0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},{0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},
 {0x7F,0x09,0x09,0x09,0x01},{0x3E,0x41,0x49,0x49,0x7A},{0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},{0x20,0x40,0x41,0x3F,0x01},
 {0x7F,0x08,0x14,0x22,0x41},{0x7F,0x40,0x40,0x40,0x40},{0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
 {0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},{0x01,0x01,0x7F,0x01,0x01},
 {0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},{0x63,0x14,0x08,0x14,0x63},{0x07,0x08,0x70,0x08,0x07},
 {0x61,0x51,0x49,0x45,0x43},{0x20,0x10,0x08,0x04,0x02},{0x00,0x00,0x5F,0x00,0x00}
};

typedef struct { void *base; int ancho, formato, w, h; } Lienzo;

#define RGB(r,g,b) ((unsigned int)((r)|((g)<<8)|((b)<<16)))

static void punto(Lienzo *l, int x, int y, unsigned int c)
{
    unsigned int r = c & 255, g = (c >> 8) & 255, b = (c >> 16) & 255;
    int i;
    if (x < 0 || y < 0 || x >= l->w || y >= l->h) return;
    i = y * l->ancho + x;
    if (l->formato == 3) ((unsigned int *)l->base)[i] = 0xFF000000u | c;
    else if (l->formato == 0) ((unsigned short *)l->base)[i] = (r >> 3) | ((g >> 2) << 5) | ((b >> 3) << 11);
    else if (l->formato == 1) ((unsigned short *)l->base)[i] = (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10) | 0x8000;
    else ((unsigned short *)l->base)[i] = (r >> 4) | ((g >> 4) << 4) | ((b >> 4) << 8) | 0xF000;
}

/* las coordenadas son de PSP (480x272); se escalan si el buffer es mayor */
static void rect(Lienzo *l, int x, int y, int w, int h, unsigned int c)
{
    int s = l->w / 480, i, j;
    if (s < 1) s = 1;
    for (j = y * s; j < (y + h) * s; j++)
        for (i = x * s; i < (x + w) * s; i++) punto(l, i, j, c);
}

static int glifo(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'z') c -= 32;
    if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
    if (c == '/') return 36;
    if (c == '!') return 37;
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

static void dibujar(Lienzo *l, Estado *e)
{
    unsigned int a, b;
    char t[32], *p;
    int i, x = 140, w = 200;

    if (e->hp * 2 > e->max)      { a = RGB(110,230,90); b = RGB(50,150,40); }
    else if (e->hp * 4 > e->max) { a = RGB(250,215,70); b = RGB(185,140,20); }
    else                         { a = RGB(245,80,60);  b = RGB(150,30,25); }

    texto(l, x, 36, e->nombre, 1, RGB(255,255,255));
    p = numero(t, e->hp); *p++ = '/'; numero(p, e->max);
    texto(l, x + w - largo(t) * 6, 36, t, 1, RGB(255,255,255));
    barra(l, x, 46, w, 8, e->hp, e->rastro, e->max, a, b);
    barra(l, x, 59, w, 3, e->st, 0, e->st_max, RGB(110,190,255), RGB(50,110,200));

    for (i = 0; i < 6; i++) {
        Golpe *g = &e->golpes[i];
        if (g->vida <= 0) continue;
        numero(t, g->dmg);
        texto(l, 130 + i * 40, 80 + g->vida, t, g->tam,
              g->tam == 3 ? RGB(255,80,60) : g->tam == 2 ? RGB(255,205,60) : RGB(255,255,255));
    }
    if (e->aviso)
        texto(l, 240 - largo(e->aviso) * 9, 72, e->aviso, 3, RGB(255,215,80));
}
