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
 {0x00,0x36,0x36,0x00,0x00},{0x08,0x14,0x22,0x41,0x00},{0x00,0x41,0x22,0x14,0x08},
 {0x08,0x08,0x3E,0x08,0x08},{0x08,0x08,0x08,0x08,0x08},{0x23,0x13,0x08,0x64,0x62},{0x00,0x60,0x60,0x00,0x00},
 {0x00,0x50,0x30,0x00,0x00}
};

#include "marco.h"

typedef struct { int sin_uso; } Lienzo;

#define RGB(r,g,b) ((unsigned int)((r)|((g)<<8)|((b)<<16)))

/* cada rectangulo son dos vertices (sprite) que dibuja el GE */
typedef struct { unsigned int color; short x, y, z, relleno; } Vertice;
#define MAX_VERT 36000
static Vertice vert[MAX_VERT] __attribute__((aligned(16)));
static int n_vert = 0;
static int dy_menu = 0;      /* deslizamiento al abrir el menu */
static int dx_menu = 0;      /* desplazamiento horizontal del contenido del menu (deja sitio a la barra lateral) */

static void rect(Lienzo *l, int x, int y, int w, int h, unsigned int c)
{
    Vertice *v;
    if (w <= 0 || h <= 0 || n_vert + 2 > MAX_VERT) return;
    v = &vert[n_vert];
    v[0].color = v[1].color = 0xFF000000u | c;
    v[0].x = x + dx_menu; v[0].y = y + dy_menu; v[0].z = 0;
    v[1].x = x + dx_menu + w; v[1].y = y + dy_menu + h; v[1].z = 0;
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
    if (c == '+') return 41;
    if (c == '-') return 42;
    if (c == '%') return 43;
    if (c == '.') return 44;
    if (c == ',') return 45;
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

#include "icons.h"
static unsigned int tono(unsigned int c, int k)       /* k en 256avos */
{
    int r = ((c & 255) * k) >> 8, g = (((c >> 8) & 255) * k) >> 8, b = (((c >> 16) & 255) * k) >> 8;
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    return RGB(r, g, b);
}

/* dibuja un icono del juego (24 o 16 px) tenido del color c, por tramos para gastar pocos vertices */
static void ico(Lienzo *l, int x, int y, int n, int t, unsigned int c)
{
    unsigned int col[5];
    const unsigned char *d = t == 24 ? IC24[n] : IC16[n];
    int i, j, s, v, w;
    col[1] = RGB(14,8,6); col[2] = tono(c, 140); col[3] = tono(c, 200); col[4] = tono(c, 262);
    for (j = 0; j < t; j++) {
        i = 0;
        while (i < t) {
            v = (d[(j * t + i) >> 1] >> (((j * t + i) & 1) * 4)) & 15;
            if (!v) { i++; continue; }
            s = i;
            for (; i < t; i++) {
                w = (d[(j * t + i) >> 1] >> (((j * t + i) & 1) * 4)) & 15;
                if (w != v) break;
            }
            rect(l, x + s, y + j, i - s, 1, col[v]);
        }
    }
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

enum { S_CAZAS = 0, S_ABATIDAS, S_CAPTURAS, S_RANGOS, S_COMBO, S_GOLPE, S_GOLPES, S_DANO, S_COMPRAS, S_FURIA, S_IMPACTO, S_DANZA, S_RESERVA, S_MIN, S_INTOC, S_PEQ, S_NIV, S_NVAMP, S_NCAZ, S_ZEN };
typedef struct { int s[16]; unsigned char hecho[48], cobrado[48]; } Logros;

typedef struct {
    const char *nombre;
    int hp, max, st, st_max, rastro, aviso_t;
    const char *aviso;
    Golpe golpes[6];
    int intro, temblor;
    int combo, dps, record, golpes_n, segundos, resumen;
    int capturado, max_combo;
    Logros lg;
    int nuevos, herido;
    /* ajustes */
    int ver_barra, ver_dano, ver_combo, abajo, recoger, menu, cursor;
    int gremio, zona;           /* zona: 0 no filtrar, 1 candidato A, 2 candidato B */
    int sangre, furia, reloj;   /* sangre 0..100, furia en cuadros */
    int zona_a, zona_b, zona_m;
    int mejor, nuevo_record, completa;
    int pestana, ver_valores, cura, cura_t, en_caza;
    Prog prog[9];
    int combate, subio;
    int cargas, aire, aire_usado;                     /* cazador */
    int racha, nv_racha, subio_racha, roto, danza, acumulado, estallido, golpe_caz;
    int escudo, escudo_max, reserva_usada, afilado, filete, presa_debil;
    int espera, comio, bono;     /* cazador: cuadros de espera y de efecto */
    int prueba, luna, luna_usada, frenesi, pacto;
    int rapida;                 /* recoleccion rapida si/no */
    int menu_caza, pag;         /* menu reducido de caza */
    int s_dash;                                  /* recarga del dash (cuadros) */
    int alfa, alfa_on;   /* monstruo alfa: opcion de depuracion (0 no, 1 45%, 2 100%) y estado */
    int l_hab[4], l_cd[4], l_act[4], l_at[3], l_av[3], l_bm[2], l_anim, l_re, l_suerte, l_jack, l_oro, l_rolled;   /* lucky */
    int a_ritmo, a_fant, a_danza, a_kuni, a_sang, a_humo, a_bomba, a_expl, a_cd[3], a_ult;   /* asesino: ritmo 0-100 y habilidades (cuadros) */
    int s_aura, s_aura_t, s_aura_dur;            /* aura del Samurai: nivel 0-3 (blanca, amarilla, roja), cuadros restantes y total */
    int comprado[24], tienda_espera, tienes;     /* tienda de caza */
    int en_pelea;               /* monstruo delante o golpe reciente */
    int mis[5];                 /* estado de la mision, SIN CONFIRMAR */
    int tiempo, filo_max;       /* cuadros de caza y mayor filo visto */
    const char *tienda_msg;
    int tl_modo, tl_fila, tl_slot, tl_cant, tl_zen, tl_usos, tl_kx, tl_ky, tl_dest, tl_len;
    int d_id, d_n, d_zen, d_usos, tl_oid, tl_on, tl_rl;               /* TransferLink: codigo leido */
    char tl_txt[64], tl_rem[20], tl_cod[48], tl_yo[20], tl_de[16];
    const char *tl_msg;
    int s_ki, s_modo, s_t, s_cortes, s_ctr, s_ctr_cd, s_conc, s_desenf, s_tajo, s_ult, s_tx, s_sang, s_contra;   /* samurai */
    int g_def;                             /* defensa visible del Guardian en decimas */
    int hab_e[3], hab_p[3], hab_n[3];      /* circulos de habilidad: estado, porcentaje, numero */
    int obj_n, obj_i, obj_t, obj_fijo;     /* cambio de objetivo */
    const char *obj_nombre;
    int d_golpes, d_bloq, d_filo, diff_n;  /* depuracion */
    int cam_pend;                          /* giros de camara pendientes (pasos de 45 grados) */
    int mec[4];                            /* MODS: fauces, carga, cazeria, venganza (se guardan en mecanicas.txt) */
    int mod[8];                            /* MODS: sexo, tamano, sin viento, sin hambre, sin frio, camara modo/dist/giro */
    int grabar, grab_kb;                   /* grabadora de caza: activa y KB escritos */
    int g_med, g_modo, g_barrera, g_bar_max, g_bar_t, g_lleno_t, g_suelta, g_libre, g_cel, g_choque, g_ult;   /* guardian */
    int zenny, ran_id[8], ran_n[8];     /* dinero y bolsa (confirmados en el pueblo) */
    int impacto, golpe_sangre, golpe_dmg;   /* sobrecarga armada y estallido */
    int val[6];                 /* valores del jugador sin confirmar */
    int mae_xp[12], mae_nv[12], mae_arma;   /* maestria por arma (xp, nivel) y arma detectada (-1 ninguna) */
    int mae_sube;               /* cuadros de aviso al subir de nivel una maestria */
    int carga, carga_pico, carga_t, carga_bono, carga_t5, carga_prev, fauces, fauces_on;
    int imp, bz, bz_pct, fur_cd[2];
    int rg, rg_t, flash, caz_lv, ven_lv, diaria, dsc, dsc_n, dsc_ok;      /* Furibundo: puntos de furia 0-100; efecto blanco; Cazeria y Venganza del monstruo */                          /* Impetu 0-100, Berserker (cuadros restantes), % de vida actual */   /* Espada grande: nivel de carga (0-5), pico alcanzado, cuadros desde que bajo, aviso de bono */
} Estado;

/* nivel que cuenta para las habilidades (el de prueba no toca el progreso) */
static int nivel_vampiro(const Estado *e) { return e->prueba ? e->prueba : e->prog[7].nivel; }

static int nivel_cazador(const Estado *e) { return e->prueba ? e->prueba : e->prog[1].nivel; }

static int nivel_guardian(const Estado *e) { return e->prueba ? e->prueba : e->prog[2].nivel; }

static int nivel_asesino(const Estado *e) { return e->prueba ? e->prueba : e->prog[5].nivel; }
static int nivel_lucky(const Estado *e) { return e->prueba ? e->prueba : e->prog[6].nivel; }
static int nivel_samurai(const Estado *e) { return e->prueba ? e->prueba : e->prog[4].nivel; }

static const char *const HAB_SAM[4] = { "TAJO SAKURA NV5", "TAJO CONCENTRADO NV10", "CONTRAATAQUE NV15",
    "MURAMASA NV20" };

static const char *const HAB_GUA[4] = { "FURIA ACUMULADA NV5", "BENDICION DIVINA NV10", "CORAZON DE ROCA NV15",
    "GRITO GUARDIA NV20" };

static const char *const HAB_CAZ[4] = { "SEGUNDO AIRE NV5", "REMATADOR NV10", "RESERVA X2 NV15",
    "ULTIMA RESERVA NV20" };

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

/* rango: por tiempo de mision; un combo de 30 sube uno y de 50 sube dos */
static const char *rango_caza(int s, int combo)
{
    static const char *const R[4] = { "S", "A", "B", "C" };
    int r = s < 600 ? 0 : s < 1080 ? 1 : s < 1680 ? 2 : 3;   /* s = segundos desde que empieza la mision */
    r -= combo >= 50 ? 2 : combo >= 30 ? 1 : 0;
    return R[r < 0 ? 0 : r];
}

/* relleno de la barra, sin marco (el marco es el arte) */
/* barra inclinada */
static void sesgo(Lienzo *l, int x, int y, int w, int h, unsigned int c)
{
    int j;
    if (w <= 0) return;
    for (j = 0; j < h; j++) rect(l, x + (h - 1 - j) / 2, y + j, w, 1, c);
}

/* anillo que se vacia en sentido horario; junta pixeles iguales en tiras */
static void anillo(Lienzo *l, int cx, int cy, int r, int g, int pct, unsigned int c, unsigned int f)
{
    int x, y;
    for (y = -r; y <= r; y++) {
        int ini = 0;
        unsigned int act = 0;
        for (x = -r; x <= r + 1; x++) {
            int d = x * x + y * y;
            unsigned int col = 0;
            if (x <= r && d <= r * r && d > (r - g) * (r - g)) {
                int ax = x < 0 ? -x : x, ay = y < 0 ? -y : y, t = ax + ay ? 25 * ax / (ax + ay) : 0;
                int a = x >= 0 ? (y < 0 ? t : 50 - t) : (y >= 0 ? 50 + t : 100 - t);
                col = (a < pct || pct >= 100 ? c : f) | 0x01000000;
            }
            if (col != act) {
                if (act) rect(l, cx + ini, cy + y, x - ini, 1, act & 0xFFFFFF);
                act = col; ini = x;
            }
        }
    }
}

static void disco(Lienzo *l, int cx, int cy, int r, unsigned int c)
{
    anillo(l, cx, cy, r, r + 1, 100, c, c);
    rect(l, cx, cy, 1, 1, c);
}

static void panel_jefe(Lienzo *l, Estado *e)
{
    unsigned int a, b;
    char t[32], *p;
    int x = 106, w = 222, y = e->abajo ? 244 : 218, hp, r, pct, i, st;

    if (e->hp * 2 > e->max)      { a = RGB(110,230,90); b = RGB(50,150,40); }
    else if (e->hp * 4 > e->max) { a = RGB(250,215,70); b = RGB(185,140,20); }
    else if (e->reloj & 8)       { a = RGB(255,130,100); b = RGB(215,50,40); }  /* capturable: parpadea */
    else                         { a = RGB(245,80,60);  b = RGB(150,30,25); }

    if (e->temblor > 0) x += (e->temblor & 2) ? 2 : -2;
    hp = e->intro < 30 ? e->hp * e->intro / 30 : e->hp;
    pct = e->max > 0 ? hp * 100 / e->max : 0;
    r = e->intro < 30 || e->max <= 0 ? 0 : e->rastro * w / e->max;
    hp = e->max > 0 ? hp * w / e->max : 0;
    if (hp > w) hp = w;
    if (r > w) r = w;

    sesgo(l, x - 2, y - 1, w + 4, 12, RGB(214,180,96));
    sesgo(l, x, y, w, 10, RGB(10,8,8));
    if (r > hp) sesgo(l, x + hp, y + 1, r - hp, 8, RGB(255,235,200));
    sesgo(l, x, y + 1, hp, 4, a);
    sesgo(l, x, y + 5, hp, 4, b);
    rect(l, x + w / 4 + 2, y - 3, 1, 15, RGB(130,215,255));   /* marca de captura: 25% */
    st = e->st_max > 0 ? e->st * 8 / e->st_max : 0;
    for (i = 0; i < 8; i++)
        sesgo(l, x + 2 + i * 22, y + 13, 19, 4, i < st ? RGB(255,215,80) : RGB(70,55,30));

    disco(l, 84, y + 3, 18, RGB(10,8,8));
    anillo(l, 84, y + 3, 18, 2, 100, RGB(214,180,96), RGB(214,180,96));
    anillo(l, 84, y + 3, 15, 4, pct, a, RGB(60,20,15));
    p = numero(t, pct); *p++ = '%'; *p = 0;
    texto(l, 84 - largo(t) * 3, y, t, 1, RGB(255,235,210));

    texto(l, x + 3, y - 11, e->nombre, 1, RGB(10,8,8));
    if (e->alfa_on) texto(l, x + w - 30, y - 11, "ALFA", 1, (e->reloj & 8) ? RGB(255,225,90) : RGB(255,140,40));
    texto(l, x + 2, y - 12, e->nombre, 1, RGB(255,225,150));
    p = numero(t, e->hp); *p++ = '/'; numero(p, e->max);
    texto(l, x + w - largo(t) * 6, y - 12, t, 1, RGB(255,255,255));
}

static const char *const GREMIOS[9] = { "NINGUNO", "CAZADOR", "GUARDIAN", "SANADOR", "SAMURAI",
                                        "ASESINO", "LUCKY", "VAMPIRO", "BERSERKER" };
#define G_VAMPIRO 7
#define G_FURIBUNDO 8
#define IMP_COSTE 50
#define G_CAZADOR 1
#define G_GUARDIAN 2
#define G_SANADOR 3
#define G_SAMURAI 4
#define G_ASESINO 5
#define G_LUCKY 6
#define G_TOPE 240                 /* medidor del Guardian: dano absorbido */

static const char *const LK_NOM[8] = { "KUNAIS", "ESCUDO", "SALTO", "SANGRADO", "CURA", "FURIA", "VELOCIDAD", "BOMBA" };
static const short LK_CD[8] = { 450, 600, 120, 600, 900, 900, 600, 450 };
static const char *const LK_ATN[5] = { "VIDA", "DANO", "DEFENSA", "VELOCIDAD", "AGUANTE" };
static const char *const LK_BMN[7] = { "", "TRIPLE DANO", "DANO A ORO", "VIDA -7%", "DEFENSA -7%", "DANO -7%", "VELOC. -7%" };
#define LIMITE_CAZA (50 * 60 * 30)          /* 50 minutos en cuadros */

/* emblemas de cada gremio (16 x 18) */
static const char *const EMBLEMA[9][18] = {
 { "................","................","................","................","................","......####......",".....######.....","....########....","....########....","....########....","....########....",".....######.....","......####......","................","................","................","................","................" },
 { ".............##.","............###.","...........####.","..........#####.",".........#####..","........#####...",".......#####....","......#####.....",".....#####......",".##.#####.......",".######.........","..####..........","..#####.........",".###.###........","###...##........","###.............","##..............","................" },
 { "................",".##############.","################","################","################","################","################","################",".##############.",".##############.","..############..","..############..","...##########...","....########....",".....######.....","......####......",".......##.......","................" },
 { "................",".....######.....",".....######.....",".....######.....",".....######.....","################","################","################","################","################","################",".....######.....",".....######.....",".....######.....",".....######.....",".....######.....","................","................" },
 { "..............##",".............###","............###.","...........###..","..........###...",".........###....","........###.....",".......###......","......###.......","...######.......","....####........","...####.........","..####..........",".####...........","####............","###.............","##..............","................" },
 { "................","..............##","...........#####",".......#########","....############","..##############",".#########......","################",".###########....","..###...........","..##########....","...########.....","....##..........","....######......",".....###........",".....##.........","................","................" },
 { "................","..####....####..",".######..######.",".######..######.","..#####..#####..","....#######.....","....#######.....","..#####..#####..",".######..######.",".######..######.","..####....####..","......####......",".......##.......","......##........",".....##.........","....##..........","................","................" },
 { ".......##.......",".......##.......","......####......","......####......",".....######.....",".....######.....","....########....","...##########...","...##########...","..############..",".##############.",".##############.",".##############.",".##############.","..############..","...##########...",".....######.....","................" },
 { "#..#...##...#..#","##.##.####.##.##",".##############.","################","####.######.####","###..######..###","################","#######..#######",".######..######.","..####.##.####..","..###.####.###..","...##.####.##...","...#..#..#..#...","...#..#..#..#...","....#.#..#.#....","................","................","................" },
};

/* emblema que se llena como un liquido segun pct */
static void emblema_gremio(Lienzo *l, int x, int y, int g, int pct, int reloj,
                           unsigned int claro, unsigned int lleno, unsigned int borde)
{
    int i, j, nivel = 18 - pct * 17 / 100;
    for (j = -1; j <= 18; j++) {
        unsigned int act = 0;
        int ini = 0;
        for (i = -1; i <= 17; i++) {
            #define DENTRO(a, b) ((a) >= 0 && (a) < 16 && (b) >= 0 && (b) < 18 && EMBLEMA[g][b][a] == '#')
            unsigned int c = 0;
            if (i <= 16) {
                if (DENTRO(i, j)) {
                    int ola = (i + reloj / 3) % 8;
                    int sup = nivel + (pct > 0 && pct < 100 ? (ola < 4 ? 0 : 1) : 0);
                    c = pct > 0 && j >= sup ? (j == sup || (i == 5 && j > 8 && j < 14) ? claro : lleno)
                                            : RGB(48,34,38);
                } else if (DENTRO(i - 1, j) || DENTRO(i + 1, j) || DENTRO(i, j - 1) || DENTRO(i, j + 1))
                    c = borde;
                if (c) c |= 0x01000000;
            }
            #undef DENTRO
            if (c != act) {
                if (act) rect(l, x + ini, y + j, i - ini, 1, act & 0xFFFFFF);
                act = c; ini = i;
            }
        }
    }
}

/* solo la barra del gremio, junto a la HUD original y con su mismo estilo */
static void habilidades(Lienzo *l, Estado *e);
static void hud_jugador(Lienzo *l, Estado *e)
{
    int vam = e->gremio == G_VAMPIRO, caz = e->gremio == G_CAZADOR, gua = e->gremio == G_GUARDIAN, sam = e->gremio == G_SAMURAI, ase = e->gremio == G_ASESINO, luc = e->gremio == G_LUCKY;
    int n = 0, i, listo, activo;
    unsigned int oro = RGB(198,166,88), sombra = RGB(24,18,10), c, luz;
    char t[24], *p;
    const char *txt = 0;

    if (e->gremio <= 0 || e->gremio > 8) return;
    if (vam) {
        int dur = (15 + e->prog[G_VAMPIRO].p[P_DURACION]) * 30;
        n = e->furia ? e->furia * 100 / dur : e->sangre;
        c = RGB(205,30,45); luz = RGB(255,130,125);
        txt = e->furia ? "FURIA" : e->impacto ? "GOLPEA!" : n >= 100 ? "SELECT TRI" : 0;
    } else if (caz) {
        n = e->danza ? e->danza * 100 / 240 : e->racha * 5;
        c = RGB(80,190,70); luz = RGB(200,255,170);
        if (e->nv_racha == 3) { c = RGB(120,230,60); luz = RGB(240,255,190); }
        txt = e->danza ? "DANZA" : e->nv_racha == 3 ? "SELECT TRI: DANZA" :
              e->nv_racha == 2 ? "FRENESI DE PRESA" : e->nv_racha ? "ACECHO" : 0;
    } else if (sam) {
        int nv = nivel_samurai(e);
        c = RGB(240,120,160); luz = RGB(255,225,235);
        if (e->s_modo == 1) { n = e->s_t * 100 / 900; c = RGB(255,95,150); txt = "SAKURA"; }
        else if (e->s_modo == 2) { n = 100; c = RGB(255,255,255); txt = "ENVAINA!"; }
        else if (e->s_modo >= 3) { n = e->s_cortes * 100 / 30; c = RGB(235,235,240); txt = "CORTES"; }
        else {
            n = e->s_ki;
            txt = n >= 100 && nv >= 5 ? "SEL TRI" : e->s_conc ? "CONCENTRADO" : e->s_ctr ? "POSTURA" : "KI";
        }
    } else if (ase) {
        c = RGB(60,170,240); luz = RGB(210,240,255);
        n = e->a_danza > 0 ? 100 : e->a_ritmo;
        if (e->a_danza > 0) { c = RGB(255,80,70); luz = RGB(255,220,200); }
        txt = e->a_danza > 0 ? (e->a_ult > 0 ? "ULTRAVELOCIDAD" : "MODO SOMBRA") : e->a_fant > 0 ? "KAWARIMI" : e->a_ritmo >= 100 && nivel_asesino(e) >= 20 ? "SEL CIR" : "RITMO";
    } else if (luc) {
        c = RGB(255,200,50); luz = RGB(255,245,170);
        n = e->l_jack > 0 ? 100 : e->l_suerte;
        if (e->l_jack > 0) { c = (e->reloj & 4) ? RGB(255,60,60) : RGB(255,210,40); }
        txt = e->l_jack > 0 ? "JACKPOT 777!" : e->l_anim > 0 ? "TIRANDO..." : "SUERTE";
    } else if (gua) {
        int nv = nivel_guardian(e);
        if (e->g_modo == 2 && e->g_bar_max > 0) {
            n = e->g_barrera * 100 / e->g_bar_max;
            c = RGB(235,190,60); luz = RGB(255,252,225); txt = "BARRERA";
        } else if (e->g_modo == 1) {
            n = e->g_med * 100 / G_TOPE;
            c = RGB(190,20,25); luz = RGB(255,95,70); txt = "CONTRAGOLPE!";
        } else {
            n = e->g_med * 100 / G_TOPE;
            c = RGB(70,140,230); luz = RGB(185,225,255);
            txt = n >= 100 && nv >= 5 ? "SEL TRI O CIR" : n >= 50 && nv >= 10 ? "SEL CIR" : "GUARDIA";
        }
    } else if (e->gremio == G_FURIBUNDO) {
        static const char *const RKT[5] = { "RANGO D", "RANGO C", "RANGO B", "RANGO A", "RANGO S" };
        int rk = e->rg / 20 > 4 ? 4 : e->rg / 20;
        n = e->bz > 0 ? 100 : e->rg;
        c = RGB(235,60,30); luz = RGB(255,190,90);
        txt = e->bz > 0 ? "FRENESI" : RKT[rk];
    } else {
        c = RGB(200,170,90); luz = RGB(255,235,170);
        txt = "PRONTO";
    }
    if (n > 100) n = 100;
    if (n < 0) n = 0;
    activo = (vam && (e->furia || e->impacto)) || (caz && e->danza) || (gua && e->g_modo) || (sam && (e->s_modo || e->s_conc || e->s_ctr)) || (ase && (e->a_danza || e->a_fant)) || (luc && e->l_jack > 0) || (e->gremio == G_FURIBUNDO && e->bz > 0);
    listo = !activo && n >= 100;

    /* marco: contorno oscuro, filete dorado y puntas como las barras del juego */
    rect(l, 216, 24, 112, 11, sombra);
    rect(l, 217, 25, 110, 1, oro);
    rect(l, 217, 33, 110, 1, oro);
    for (i = 0; i < 8; i++) rect(l, 224 + i * 13, 35, 2, 2, sombra);     /* muescas */
    rombo(l, 330, 29, 6, sombra);
    rombo(l, 330, 29, 4, oro);
    rombo(l, 330, 29, 2, listo && (e->reloj & 8) ? RGB(255,255,255) : c);
    rect(l, 220, 27, 104, 5, RGB(52,40,30));
    rect(l, 220, 27, n * 104 / 100, 5, listo && (e->reloj & 8) ? luz : c);
    rect(l, 220, 27, n * 104 / 100, 1, luz);
    if (n > 8) rect(l, 220 + (e->reloj * 2) % (n * 104 / 100 - 4), 28, 3, 3, luz);

    emblema_gremio(l, 200, 20, e->gremio, n, e->reloj, luz, c,
                   (listo || activo) && (e->reloj & 8) ? RGB(255,255,255) : oro);
    if (listo || activo)                                  /* chispas girando */
        for (i = 0; i < 4; i++) {
            static const signed char G[8][2] = { {0,-13},{8,-9},{11,0},{8,9},{0,12},{-8,9},{-11,0},{-8,-9} };
            int k = (e->reloj / 3 + i * 2) & 7;
            rect(l, 207 + G[k][0], 28 + G[k][1], 2, 2, i & 1 ? luz : RGB(255,255,255));
        }
    if (vam && (listo || activo)) rect(l, 220 + n, 36 + e->reloj % 18 / 3, 2, 3, c);

    if (e->gremio == G_FURIBUNDO) {                       /* colmillos de leon que se encienden con el rango + aura de fuego */
        int rk = e->rg / 20 > 4 ? 4 : e->rg / 20, fr = e->bz > 0;
        for (i = 0; i < 5; i++) {
            int fx = 236 + i * 20, r;
            unsigned int k = fr ? ((e->reloj + i * 3) & 4 ? RGB(255,235,150) : RGB(255,90,40)) :
                             i <= rk && e->rg > 0 ? (i == 4 ? RGB(255,120,50) : RGB(245,230,195)) : RGB(70,58,48);
            for (r = 0; r < 6; r++) rect(l, fx - (6 - r) / 2, 18 + r, (6 - r) / 2 * 2 + 1, 1, r == 0 ? sombra : k);
            rect(l, fx - 4, 17, 9, 1, sombra);
        }
        if (fr || rk >= 4)                                /* llamas que suben */
            for (i = 0; i < 10; i++) {
                int fh = 4 + (e->reloj / 2 + i * 5) % 7, fx = 222 + i * 10 + (e->reloj / 3 + i * 7) % 4;
                rect(l, fx, 16 - fh, 2, fh, (i + e->reloj / 4) & 1 ? RGB(255,90,30) : RGB(255,190,70));
                rect(l, fx, 16 - fh, 2, 1, RGB(255,245,200));
            }
        if (fr)                                           /* halo rojo alrededor del emblema */
            for (i = 0; i < 8; i++) {
                int ang = (e->reloj / 2 + i) & 7;
                static const signed char H[8][2] = { {0,-12},{9,-9},{12,0},{9,9},{0,12},{-9,9},{-12,0},{-9,-9} };
                rect(l, 207 + H[ang][0], 28 + H[ang][1], 3, 3, (i & 1) ? RGB(255,120,40) : RGB(200,30,20));
            }
    }
    if (caz) {                                            /* colmillos, escudo y cargas */
        for (i = 0; i < 3; i++) {
            unsigned int k = e->nv_racha > i ? (e->subio_racha & 2 ? RGB(255,255,255) : luz) : RGB(70,60,48);
            int x = 252 + i * 8;
            rect(l, x, 17, 5, 2, k); rect(l, x + 1, 19, 3, 2, k); rect(l, x + 2, 21, 1, 2, k);
        }
        if (e->escudo > 0) {
            rect(l, 218, 47, 108, 7, sombra);
            rect(l, 220, 49, e->escudo * 104 / e->escudo_max, 3, RGB(90,180,255));
            rect(l, 220, 49, e->escudo * 104 / e->escudo_max, 1, RGB(220,240,255));
            par(l, 330, 47, "ESCUDO ", e->escudo, "");
        }
        par(l, 338, 38, "PROV X", e->cargas, "");
    }
    p = numero(t, n); *p++ = '%'; *p = 0;
    texto(l, 339, 27, t, 1, sombra);
    texto(l, 338, 26, t, 1, RGB(255,255,255));
    if (txt) {
        texto(l, 221, 39, txt, 1, sombra);
        texto(l, 220, 38, txt, 1, (e->reloj & 8) ? RGB(255,255,255) : luz);
    }
    if (sam && e->s_modo == 1) par(l, 224, 49, "CORTES ", e->s_cortes, "");
    if (sam && e->s_ctr > 0) {                            /* ventana del contraataque */
        rect(l, 218, 47, 108, 7, sombra);
        rect(l, 220, 49, e->s_ctr * 104 / 135, 3, RGB(255,255,255));
        rect(l, 220, 49, e->s_ctr * 104 / 135, 1, RGB(255,130,150));
    }
    if (gua && e->g_choque > 0) par(l, 300, 49, "+", e->g_ult, "");
    if (gua) {                                            /* defensa visible */
        char t[12], *q = t;
        *q++ = 'D'; *q++ = 'E'; *q++ = 'F'; *q++ = ' '; *q++ = 'X';
        *q++ = '0' + e->g_def / 10; *q++ = '.'; *q++ = '0' + e->g_def % 10; *q = 0;
        texto(l, 225, 50, t, 1, RGB(10,8,12));
        texto(l, 224, 49, t, 1, e->g_def > 25 || e->g_modo == 1 ? RGB(255,120,90) : RGB(255,215,120));
    }
    if (gua && e->g_modo == 2 && e->g_barrera > 0) par(l, 330, 47, "", e->g_barrera, "");
    if (ase && e->a_sang > 0) texto(l, 224, 49, "SANGRADO", 1, RGB(255,90,90));
    if (e->gremio == G_FURIBUNDO) {                       /* Descarga (si esta activa) o Impetu, bajo la barra */
        int dsc = e->dsc > 0 || e->dsc_ok;
        rect(l, 218, 47, 108, 7, sombra);
        if (dsc) {
            int w = e->dsc_ok ? 104 : e->dsc_n * 104 / 3;
            rect(l, 220, 49, w, 3, e->dsc_ok && (e->reloj & 4) ? RGB(255,255,255) : RGB(140,190,255));
            rect(l, 220, 49, w, 1, RGB(225,242,255));
            if (e->dsc_ok) texto(l, 224, 56, "DESCARGA LISTA", 1, RGB(200,230,255));
            else par(l, 330, 47, "", e->dsc / 30 + 1, "S");
        } else {
            rect(l, 220, 49, e->imp * 104 / 100, 3, e->imp >= 50 ? RGB(255,170,50) : RGB(190,80,30));
            rect(l, 220, 49, e->imp * 104 / 100, 1, RGB(255,225,160));
            rect(l, 220 + 52, 48, 1, 5, RGB(255,230,120));
            par(l, 330, 47, "", e->imp, "");
        }
    }
    par(l, 300, 38, "NV", vam ? nivel_vampiro(e) : caz ? nivel_cazador(e) : gua ? nivel_guardian(e) : sam ? nivel_samurai(e) : e->prog[e->gremio].nivel, "");
    habilidades(l, e);
}


/* ---------- circulos de habilidad (SEL+TRI arriba, SEL+CIR abajo a la derecha, SEL+CUA abajo a la izquierda) ---------- */
static void glifo_boton(Lienzo *l, int cx, int cy, int k, unsigned int c)
{
    int i;
    if (k == 0) {                                         /* triangulo */
        for (i = 0; i < 7; i++) rect(l, cx - i / 2, cy - 4 + i, 1 + (i / 2) * 2, 1, c);
        rect(l, cx - 3, cy + 2, 7, 1, c);
    } else if (k == 1) {                                  /* circulo */
        anillo(l, cx, cy, 5, 2, 100, c, c);
    } else {                                              /* cuadrado */
        rect(l, cx - 4, cy - 4, 9, 2, c); rect(l, cx - 4, cy + 3, 9, 2, c);
        rect(l, cx - 4, cy - 4, 2, 9, c); rect(l, cx + 3, cy - 4, 2, 9, c);
    }
}

static void habilidades(Lienzo *l, Estado *e)
{
    static const short POS[3][2] = { { 310, 62 }, { 328, 86 }, { 290, 84 } };
    static int prev[3], flash[3];
    unsigned int col, luz, gris = RGB(110,106,116);
    int k, i, r = 12;
    if (e->mis[3]) return;                               /* mision terminada: los iconos se esconden */
    switch (e->gremio) {
    case G_VAMPIRO:  col = RGB(205,30,45);  luz = RGB(255,130,125); break;
    case G_CAZADOR:  col = RGB(80,190,70);  luz = RGB(200,255,170); break;
    case G_GUARDIAN: col = RGB(210,45,35);  luz = RGB(255,205,90);  break;
    case G_SAMURAI:  col = RGB(255,110,160); luz = RGB(255,232,240); break;
    case G_ASESINO:  col = RGB(60,170,240);  luz = RGB(210,240,255); break;
    case G_LUCKY:    col = RGB(255,200,50);  luz = RGB(255,245,170); break;
    case G_FURIBUNDO: col = RGB(235,60,30);  luz = RGB(255,190,90);  break;
    default:         col = RGB(200,170,90); luz = RGB(255,235,170); break;
    }
    for (k = 0; k < 3; k++) {
        int st = e->hab_e[k], cx = POS[k][0], cy = POS[k][1], p = e->hab_p[k], n = e->hab_n[k];
        char t[12], *q;
        if (st != 3 && prev[k] == 3) flash[k] = 0;
        if (st == 3 && prev[k] != 3 && prev[k] != 0) flash[k] = 14;       /* acaba de quedar lista */
        prev[k] = st;
        if (!st) continue;
        disco(l, cx, cy, r + 1, RGB(6,4,8));
        disco(l, cx, cy, r - 1, st == 1 ? RGB(26,24,30) : RGB(16,12,22));
        if (st == 1) {                                                    /* bloqueada: nivel */
            anillo(l, cx, cy, r, 2, 100, RGB(70,68,76), RGB(70,68,76));
            q = numero(t, n); *q = 0;
            texto(l, cx - largo(t) * 3 + 1, cy - 2, t, 1, RGB(150,146,156));
        } else if (st == 2) {                                             /* cargando: gris que se llena */
            anillo(l, cx, cy, r, 3, p, col, RGB(52,48,58));
            if (n > 0 && n < 100) {
                q = numero(t, n); *q = 0;
                texto(l, cx - largo(t) * 3 + 1, cy - 2, t, 1, RGB(235,230,235));
            } else if (n >= 100) glifo_boton(l, cx, cy, k, gris);
            else glifo_boton(l, cx, cy, k, gris);
        } else if (st == 3) {                                             /* lista: pulso y chispas */
            int pul = (e->reloj / 3) % 6, ro = r + 1 + (pul < 3 ? pul : 5 - pul) / 2;
            anillo(l, cx, cy, r, 3, 100, (e->reloj & 8) ? luz : col, col);
            anillo(l, cx, cy, ro + 1, 1, 100, col, col);
            glifo_boton(l, cx, cy, k, luz);
            for (i = 0; i < 3; i++) {
                static const signed char G[8][2] = { {0,-14},{10,-10},{14,0},{10,10},{0,14},{-10,10},{-14,0},{-10,-10} };
                int a = (e->reloj / 2 + i * 3 + k) & 7;
                rect(l, cx + G[a][0], cy + G[a][1], 2, 2, i & 1 ? luz : RGB(255,255,255));
            }
        } else {                                                          /* activa: cuenta atras */
            anillo(l, cx, cy, r, 3, p, RGB(255,255,255), col);
            if (n > 0) {
                q = numero(t, n); *q = 0;
                texto(l, cx - largo(t) * 3 + 1, cy - 2, t, 1, luz);
            } else glifo_boton(l, cx, cy, k, luz);
        }
        if (flash[k] > 0) {                                               /* destello al quedar lista */
            int g = 14 - flash[k];
            anillo(l, cx, cy, r + 2 + g, 2, 100, flash[k] > 6 ? RGB(255,255,255) : luz, luz);
            flash[k]--;
        }
    }
    if (e->gremio == G_FURIBUNDO && !e->mis[3]) {                        /* Fauces: 3 golpes cargados */
        for (i = 0; i < 3; i++)
            rect(l, 281 + i * 8, 100, 5, 5, e->fauces_on ? ((e->reloj & 4) ? RGB(255,230,150) : RGB(255,60,40)) : i < e->fauces ? RGB(255,90,40) : RGB(60,26,22));
    }
    if (e->gremio == G_SAMURAI && nivel_samurai(e) >= 10) {              /* aura: blanca / amarilla / roja */
        static const unsigned int AC[4] = { RGB(70,66,78), RGB(240,240,245), RGB(255,215,60), RGB(235,40,40) };
        int cx = 376, cy = 62, rr = 10, a = e->s_aura;
        disco(l, cx, cy, rr + 1, RGB(6,4,8));
        disco(l, cx, cy, rr - 1, a ? AC[a] : RGB(16,12,22));
        if (a) anillo(l, cx, cy, rr, 3, e->s_aura_dur > 0 ? e->s_aura_t * 100 / e->s_aura_dur : 0, AC[a], RGB(52,48,58));
        else anillo(l, cx, cy, rr, 3, 100, RGB(52,48,58), RGB(52,48,58));
    }
    if ((e->gremio == G_SAMURAI && nivel_samurai(e) >= 20) || (e->gremio == G_ASESINO && nivel_asesino(e) >= 15) || e->gremio == G_LUCKY || e->gremio == G_FURIBUNDO) {   /* Dash (SELECT + X) */
        int ase = e->gremio == G_ASESINO, lk = e->gremio == G_LUCKY, fu = e->gremio == G_FURIBUNDO, cd = fu ? (e->dsc > 0 || e->dsc_ok || e->imp >= 30 ? 0 : 30 - e->imp) : lk ? e->l_cd[3] : ase ? e->a_cd[2] : e->s_dash, tot = fu ? 30 : lk ? LK_CD[e->l_hab[3] & 7] : ase ? 60 : 90;
        int cx = 352, cy = 62, rr = 10, lista = cd <= 0;
        disco(l, cx, cy, rr + 1, RGB(6,4,8));
        disco(l, cx, cy, rr - 1, RGB(16,12,22));
        anillo(l, cx, cy, rr, 3, lista ? 100 : 100 - cd * 100 / tot, lista ? ((e->reloj & 8) ? luz : col) : col, RGB(52,48,58));
        {   /* X */
            int d;
            unsigned int xc = lista ? luz : gris;
            for (d = -3; d <= 3; d++) { rect(l, cx + d, cy + d, 2, 1, xc); rect(l, cx + d, cy - d, 2, 1, xc); }
        }
    }
}

/* selector de objetivo: L+izq/der cambia, L+arriba fija; nombre al cambiar */
static void selector_objetivo(Lienzo *l, Estado *e)
{
    char t[24], *p = t;
    if (e->obj_n > 1) {
        int y = 104;
        *p++ = 'L'; *p++ = '<'; *p++ = ' ';
        p = numero(p, e->obj_i); *p++ = '/'; p = numero(p, e->obj_n); *p++ = ' '; *p++ = '>';
        if (e->obj_fijo) { *p++ = ' '; *p++ = '+'; }
        *p = 0;
        texto(l, 283, y + 1, t, 1, RGB(10,8,12));
        texto(l, 282, y, t, 1, e->obj_fijo ? RGB(255,215,90) : RGB(235,230,215));
    }
    if (e->obj_t > 0 && e->obj_nombre && *e->obj_nombre) {
        char b[40], *q = b;
        const char *s = "OBJETIVO ";
        while (*s) *q++ = *s++;
        s = e->obj_nombre;
        while (*s && q < b + 38) *q++ = *s++;
        *q = 0;
        centrado(l, 150, b, 2, e->obj_t > 8 ? RGB(255,235,150) : RGB(190,170,100));
        rect(l, 240 - largo(b) * 6, 168, largo(b) * 12, 2, RGB(255,215,90));
    }
}

/* cruces verdes que suben al usar las provisiones */
static void efecto_cazador(Lienzo *l, Estado *e)
{
    static const short X[6] = { 196, 214, 232, 250, 268, 286 };
    int i, paso = 45 - e->comio;
    for (i = 0; i < 6; i++) {
        int y = 190 - paso * 2 - (i * 17) % 30;
        rect(l, X[i], y + 3, 9, 3, RGB(110,255,110));
        rect(l, X[i] + 3, y, 3, 9, RGB(110,255,110));
    }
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

/* Guardian: borde azul al llenarse, rojo y negro al armar, dorado con la barrera */
static void efectos_guardian(Lienzo *l, Estado *e)
{
    int i, g = (e->reloj & 8) ? 5 : 3;
    if (e->g_modo == 1) {                         /* furia acumulada: rojo y negro */
        for (i = 0; i < 2; i++) {
            rect(l, 0, i ? 272 - 14 : 0, 480, 14, RGB(8,2,4));          /* barras negras */
            rect(l, 0, i ? 272 - 14 : 11, 480, 3, RGB(190,15,25));
        }
        rect(l, 0, 14, g, 244, RGB(150,10,20));
        rect(l, 480 - g, 14, g, 244, RGB(150,10,20));
        for (i = 0; i < 12; i++) {                /* brasas negras y rojas que suben */
            int t = (e->reloj * 2 + i * 41) % 200;
            rect(l, 14 + (i * 37) % 450, 258 - t, 3, 5, i & 1 ? RGB(235,40,30) : RGB(30,10,14));
        }
    } else if (e->g_modo == 2) {                  /* barrera celestial: dorado y blanco */
        rect(l, 0, 0, 480, g, RGB(255,215,90));
        rect(l, 0, 272 - g, 480, g, RGB(255,215,90));
        rect(l, 0, g, g, 272 - 2 * g, RGB(255,215,90));
        rect(l, 480 - g, g, g, 272 - 2 * g, RGB(255,215,90));
        rect(l, 0, 0, 30, 2, RGB(255,255,255)); rect(l, 0, 0, 2, 30, RGB(255,255,255));
        rect(l, 450, 0, 30, 2, RGB(255,255,255)); rect(l, 478, 0, 2, 30, RGB(255,255,255));
        for (i = 0; i < 10; i++) {                /* motas de luz que suben */
            int t = (e->reloj + i * 29) % 160;
            rect(l, 20 + (i * 47) % 440, 250 - t * 3 / 2, 2, 4, i & 1 ? RGB(255,255,255) : RGB(255,225,120));
        }
    } else if (e->g_med >= G_TOPE && (e->reloj & 8)) {          /* medidor lleno */
        rect(l, 0, 0, 480, 2, RGB(90,170,255));
        rect(l, 0, 270, 480, 2, RGB(90,170,255));
        rect(l, 0, 0, 2, 272, RGB(90,170,255));
        rect(l, 478, 0, 2, 272, RGB(90,170,255));
    }
    if (e->g_cel > 0) {                           /* al activar la barrera: anillos y columna */
        int paso = 45 - e->g_cel;
        rect(l, 232, 0, 16, 272 * (paso < 12 ? paso : 12) / 12, RGB(255,248,200));
        for (i = 0; i < 2; i++) {
            int r = (paso - i * 6) * 9, a = r * 3 / 5;
            if (r <= 0) continue;
            rect(l, 240 - r, 136 - a, 2 * r, 3, RGB(255,225,110));
            rect(l, 240 - r, 136 + a, 2 * r, 3, RGB(255,225,110));
            rect(l, 240 - r, 136 - a, 3, 2 * a, RGB(255,255,255));
            rect(l, 240 + r, 136 - a, 3, 2 * a + 3, RGB(255,255,255));
        }
    }
    if (e->g_suelta > 0) {                        /* golpe liberado: tajos negros y rojos y numero */
        int k = 45 - e->g_suelta, largo_x = k < 8 ? k * 10 : 80;
        char s[16];
        if (e->g_suelta > 12)
            for (i = -largo_x; i <= largo_x; i += 3) {
                rect(l, 240 + i, 120 + i / 2, 6, 4, RGB(235,25,30));
                rect(l, 240 - i, 120 + i / 2, 6, 4, RGB(15,4,8));
                rect(l, 240 + i, 124 + i / 2, 3, 2, RGB(255,150,100));
            }
        for (i = 0; i < 3; i++) {                 /* onda de choque */
            int r = (k - i * 4) * 12;
            if (r <= 0 || r > 240) continue;
            rect(l, 240 - r, 120, 2 * r, 2, RGB(190,15,25));
            rect(l, 240 - r, 120 - r / 4, 2, r / 2, RGB(190,15,25));
            rect(l, 240 + r, 120 - r / 4, 2, r / 2, RGB(190,15,25));
        }
        numero(s, e->g_libre);
        centrado(l, 100, s, 4, (e->reloj & 2) ? RGB(255,70,50) : RGB(255,230,210));
    }
}

/* Samurai: petalos y tinta; la envainada, el tajo y el contraataque */
static void efectos_samurai(Lienzo *l, Estado *e)
{
    int i;
    if (e->s_modo == 1) {                         /* sakura: petalos que caen y filete blanco */
        for (i = 0; i < 14; i++) {
            int t = (e->reloj * (2 + i % 3) + i * 37) % 300;
            int x = (i * 71 + t / 3 + (i % 2 ? t / 5 : -t / 7) + 480) % 480;
            rect(l, x, t - 20, 4, 3, i & 1 ? RGB(255,170,200) : RGB(255,215,230));
            rect(l, x + 1, t - 22, 2, 2, RGB(255,255,255));
        }
        rect(l, 0, 0, 480, 2, RGB(255,255,255));
        rect(l, 0, 270, 480, 2, RGB(255,255,255));
    }
    if (e->s_modo == 2 || e->s_modo == 3) {       /* envaina: barras negras y aviso */
        int abre = e->s_modo == 3 ? 3 : (e->reloj & 15) < 8 ? 1 : 0;
        rect(l, 0, 0, 480, 26, RGB(6,4,8));
        rect(l, 0, 246, 480, 26, RGB(6,4,8));
        rect(l, 0, 26, 480, 1, RGB(255,255,255));
        rect(l, 0, 245, 480, 1, RGB(255,255,255));
        if (e->s_modo == 2) {
            centrado(l, 112, "ENVAINA EL ARMA", 3, abre ? RGB(255,255,255) : RGB(255,150,180));
            par(l, 190, 150, "CORTES GUARDADOS: ", e->s_cortes, "");
        } else {
            centrado(l, 118, "...", 4, RGB(255,255,255));
            rect(l, 140, 160, 200 * (90 - e->s_t) / 90, 2, RGB(255,120,150));
        }
    }
    if (e->s_modo == 4) {                         /* lluvia de cortes */
        rect(l, 0, 0, 480, 22, RGB(6,4,8));
        rect(l, 0, 250, 480, 22, RGB(6,4,8));
    }
    if (e->s_tajo > 0) {                          /* cada corte: una linea blanca de lado a lado */
        int k = e->s_tx % 4, y0 = 40 + (e->s_tx * 37) % 120, g = e->s_tajo;
        char s[16];
        for (i = 0; i < 480; i += 4) {
            int d = k == 0 ? i / 3 : k == 1 ? 160 - i / 3 : k == 2 ? i / 5 : 90 - i / 5;
            rect(l, i, y0 + d, 5, g > 3 ? 3 : 1, RGB(255,255,255));
            if (g > 3) rect(l, i, y0 + d + 3, 5, 1, RGB(255,130,160));
        }
        numero(s, e->s_ult);
        texto(l, 200 + (e->s_tx * 29) % 100, 96 + (e->s_tx * 13) % 40, s, 2, RGB(255,235,240));
    }
    if (e->s_desenf > 0) {                        /* desenfunde: un tajo y el aviso */
        int k = 24 - e->s_desenf;
        for (i = 0; i < 480; i += 4)
            rect(l, i, 40 + i / 3 + (e->s_desenf < 12 ? 0 : 0), 5, e->s_desenf > 8 ? 4 : 1, RGB(255,255,255));
        centrado(l, 190, "DESENFUNDE!", 2, k & 2 ? RGB(255,255,255) : RGB(255,140,170));
    }
    if (e->s_conc > 0 && (e->reloj & 8)) {        /* concentrado listo: borde rojo fino */
        rect(l, 0, 0, 480, 2, RGB(255,60,70));
        rect(l, 0, 270, 480, 2, RGB(255,60,70));
        rect(l, 0, 0, 2, 272, RGB(255,60,70));
        rect(l, 478, 0, 2, 272, RGB(255,60,70));
    }
    if (e->s_ctr > 0) {                           /* postura: marco blanco que se cierra */
        int g = 2 + e->s_ctr / 30;
        rect(l, 0, 0, 480, 1, RGB(255,255,255));
        rect(l, 0, 271, 480, 1, RGB(255,255,255));
        rect(l, 110 - g * 6, 128, g * 6, 1, RGB(255,255,255));
        rect(l, 370, 128, g * 6, 1, RGB(255,255,255));
    }
    if (e->s_contra > 0) {                        /* contraataque logrado */
        int k = 40 - e->s_contra;
        for (i = -k * 8; i <= k * 8; i += 3) {
            rect(l, 240 + i, 136 + i / 2, 6, 4, RGB(255,255,255));
            rect(l, 240 - i, 136 + i / 2, 6, 3, RGB(255,110,140));
        }
        centrado(l, 90, "CONTRAATAQUE!", 3, (e->reloj & 2) ? RGB(255,255,255) : RGB(255,130,160));
    }
    if (e->s_sang > 0) {                          /* gotas de sangrado cerca de la barra del jefe */
        for (i = 0; i < 3; i++) {
            int t = (e->reloj * 2 + i * 17) % 40;
            rect(l, 232 + i * 8, 62 + t / 2, 2, 3, RGB(210,20,35));
        }
        texto(l, 246, 64, "SANGRADO", 1, RGB(255,90,100));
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
    centrado(l, 92, e->capturado ? "PRESA CAPTURADA" : "PRESA ABATIDA", 2, RGB(luz, luz * 3 / 4, luz / 4));
    rect(l, 150, 112, 180, 1, RGB(200,170,90));
    par(l, 145, 120, "TIEMPO: ", e->segundos, " S");
    par(l, 145, 132, "GOLPE MAX: ", e->record, "");
    par(l, 145, 144, "GOLPES: ", e->golpes_n, "");
    par(l, 262, 176, "COMBO MAX ", e->max_combo, "");
    par(l, 145, 156, "DPS: ", e->dps, "");
    texto(l, 280, 120, "RANGO", 1, RGB(235,230,215));
    texto(l, 285, 134, rango_caza(e->tiempo / 30, e->max_combo), 4, RGB(255,205,60));
    if (e->bono) par(l, 262, 164, "XP MAS ", e->bono, "");
    if (e->nuevo_record) {
        if (e->reloj & 8) centrado(l, 174, "NUEVO RECORD!", 1, RGB(255,120,60));
    } else if (e->mejor) par(l, 145, 174, "RECORD: ", e->mejor, " S");
}

/* pestanas del menu: 0..9 las de siempre; 10 ARMERIA, 11 TIENDA GZ, 12 DIFICULTAD, 13 HERRAMIENTAS (se dibujan en tools.h) */
#define NPEST 15
static const int FILAS[NPEST] = { 3, 3, 7, 3, 6, 37, 2, 12, 12, 1, 2, 3, 5, 3, 4 };
/* orden en la barra lateral, por grupos: equipo, tienda, cazador, ajustes, sistema */
static const unsigned char ORD[NPEST] = { 10, 14, 8, 11, 2, 4, 5, 12, 0, 1, 6, 7, 9, 3, 13 };
static int pest_slot(int p) { int k; for (k = 0; k < NPEST; k++) if (ORD[k] == p) return k; return 0; }
static int pest_sig(int p, int d) { return ORD[(pest_slot(p) + d + NPEST) % NPEST]; }
static void nuevas_tab(Lienzo *l, Estado *e, int onda);
static void nuevas_entrada(unsigned int nuevo, int p, int c);
static void envios_tab(Lienzo *l, Estado *e, int onda);
static void taller_tab(Lienzo *l, Estado *e, int onda);

static int tope_log(int c) { int t = c - 3; return t < 0 ? 0 : t > 31 ? 31 : t; }


enum { I_OJO, I_ESPADA, I_ESCUDO, I_RUEDA, I_VIDA, I_RAYO, I_GOTA, I_RELOJ, I_LLAMA, I_REINICIO };
static const unsigned char ICONOS[10][8] = {
 {0x00,0x3C,0x42,0x99,0x99,0x42,0x3C,0x00},
 {0x03,0x07,0x0E,0x9C,0x78,0x30,0x58,0x80},
 {0xFF,0x99,0x99,0xFF,0x99,0x5A,0x3C,0x18},
 {0x18,0x5A,0x3C,0xE7,0xE7,0x3C,0x5A,0x18},
 {0x66,0xFF,0xFF,0xFF,0x7E,0x3C,0x18,0x00},
 {0x0E,0x1C,0x38,0x7E,0x1C,0x38,0x60,0x40},
 {0x18,0x18,0x3C,0x7E,0xDF,0xDF,0x7E,0x3C},
 {0xFF,0x42,0x24,0x18,0x18,0x24,0x5A,0xFF},
 {0x10,0x30,0x3A,0x7B,0x6F,0xC7,0xC6,0x7C},
 {0x3C,0x42,0x02,0x82,0xE2,0x42,0x3C,0x00}
};

static void icono(Lienzo *l, int x, int y, int n, int e, unsigned int c)
{
    int i, j;
    for (j = 0; j < 8; j++)
        for (i = 0; i < 8; i++)
            if (ICONOS[n][j] & (0x80 >> i)) rect(l, x + i * e, y + j * e, e, e, c);
}

static const char *const NOMBRE_VAL[6] = { "VIDA: ", "VIDA ROJA: ", "VIDA MAXIMA: ", "AGUANTE: ", "AGUANTE MAXIMO: ", "FILO: " };

/* primeras 8 ranuras de la bolsa, para anotar los ID */
static void tienda_datos(Lienzo *l, Estado *e, int x, int y)
{
    static const char *const R[8] = { "R1 ID ", "R2 ID ", "R3 ID ", "R4 ID ",
                                      "R5 ID ", "R6 ID ", "R7 ID ", "R8 ID " };
    int i;
    for (i = 0; i < 8; i++) {
        par(l, x + (i / 4) * 130, y + (i % 4) * 8, R[i], e->ran_id[i], "");
        par(l, x + (i / 4) * 130 + 64, y + (i % 4) * 8, "CANT ", e->ran_n[i], "");
    }
}

/* recuadro de dinero: sale solo fuera de las misiones */
#define N_LOG 37
typedef struct { const char *nombre, *desc; unsigned char stat; int meta, zenny, xp; } Logro;
static const Logro LOGROS[N_LOG] = {
    { "PRIMERA SANGRE", "ABATE UNA PRESA", S_ABATIDAS, 1, 300, 0 },
    { "CAZADOR NOVATO", "COMPLETA 5 CAZAS", S_CAZAS, 5, 500, 0 },
    { "CAZADOR VETERANO", "COMPLETA 25 CAZAS", S_CAZAS, 25, 2000, 0 },
    { "LEYENDA VIVA", "COMPLETA 100 CAZAS", S_CAZAS, 100, 10000, 2000 },
    { "ATRAPABESTIAS", "CAPTURA UNA PRESA", S_CAPTURAS, 1, 500, 0 },
    { "DOMADOR", "CAPTURA 10 PRESAS", S_CAPTURAS, 10, 3000, 0 },
    { "MAESTRO CAPTOR", "CAPTURA 30 PRESAS", S_CAPTURAS, 30, 8000, 500 },
    { "CAZA RAPIDA", "CONSIGUE RANGO S", S_RANGOS, 1, 500, 0 },
    { "RANGO DE ELITE", "CONSIGUE RANGO S 10 VECES", S_RANGOS, 10, 3000, 0 },
    { "PERFECCIONISTA", "CONSIGUE RANGO S 50 VECES", S_RANGOS, 50, 12000, 1000 },
    { "COMBO 20", "ENCADENA 20 GOLPES", S_COMBO, 20, 400, 0 },
    { "COMBO 40", "ENCADENA 40 GOLPES", S_COMBO, 40, 1500, 0 },
    { "COMBO 80", "ENCADENA 80 GOLPES", S_COMBO, 80, 5000, 500 },
    { "GOLPE FUERTE", "UN GOLPE DE 150 DE DANO", S_GOLPE, 150, 500, 0 },
    { "GOLPE DEVASTADOR", "UN GOLPE DE 400 DE DANO", S_GOLPE, 400, 2500, 0 },
    { "GOLPE LEGENDARIO", "UN GOLPE DE 1000 DE DANO", S_GOLPE, 1000, 8000, 500 },
    { "MIL GOLPES", "ACIERTA 1000 GOLPES", S_GOLPES, 1000, 800, 0 },
    { "DIEZ MIL GOLPES", "ACIERTA 10000 GOLPES", S_GOLPES, 10000, 4000, 0 },
    { "DEMOLEDOR", "20000 DE DANO EN TOTAL", S_DANO, 20000, 1500, 0 },
    { "DESTRUCTOR", "200000 DE DANO EN TOTAL", S_DANO, 200000, 10000, 500 },
    { "MERCADER", "COMPRA 20 OBJETOS EN CAZA", S_COMPRAS, 20, 600, 0 },
    { "HORAS DE CAZA", "60 MINUTOS EN CAZAS", S_MIN, 60, 1500, 0 },
    { "INCANSABLE", "600 MINUTOS EN CAZAS", S_MIN, 600, 8000, 500 },
    { "INTOCABLE", "ABATE UN JEFE SIN RECIBIR DANO", S_INTOC, 1, 1000, 0 },
    { "SOMBRA ESQUIVA", "10 CAZAS SIN RECIBIR DANO", S_INTOC, 10, 6000, 500 },
    { "SED DE SANGRE", "USA FURIA 10 VECES", S_FURIA, 10, 800, 0 },
    { "GOLPE DE SANGRE", "USA IMPACTO 10 VECES", S_IMPACTO, 10, 800, 0 },
    { "DANZA MORTAL", "USA LA DANZA 10 VECES", S_DANZA, 10, 800, 0 },
    { "ULTIMA ESPERANZA", "USA ULTIMA RESERVA 3 VECES", S_RESERVA, 3, 800, 0 },
    { "EXTERMINADOR", "200 GOLPES A MONSTRUOS PEQUENOS", S_PEQ, 200, 800, 0 },
    { "INICIADO", "LLEGA A NIVEL 5 EN UN GREMIO", S_NIV, 5, 500, 0 },
    { "EXPERTO", "LLEGA A NIVEL 10 EN UN GREMIO", S_NIV, 10, 1500, 0 },
    { "MAESTRO", "LLEGA A NIVEL 15 EN UN GREMIO", S_NIV, 15, 4000, 0 },
    { "GRAN MAESTRO", "LLEGA A NIVEL 20 EN UN GREMIO", S_NIV, 20, 10000, 0 },
    { "LEYENDA DE SANGRE", "VAMPIRO A NIVEL 20", S_NVAMP, 20, 6000, 0 },
    { "INSTINTO PURO", "CAZADOR A NIVEL 20", S_NCAZ, 20, 6000, 0 },
    { "ACAUDALADO", "TEN 100000 ZENNY A LA VEZ", S_ZEN, 100000, 0, 500 },
};

static int valor_logro(const Estado *e, int i)
{
    int s = LOGROS[i].stat, k, v = 0;
    if (s == S_NIV) { for (k = 1; k < 9; k++) if (e->prog[k].nivel > v) v = e->prog[k].nivel; return v; }
    if (s == S_NVAMP) return e->prog[G_VAMPIRO].nivel;
    if (s == S_NCAZ) return e->prog[G_CAZADOR].nivel;
    if (s == S_ZEN) return e->zenny;
    return e->lg.s[s];
}

/* aviso en el pueblo: logros por cobrar */
static void aviso_logros(Lienzo *l, Estado *e)
{
    if (e->en_caza || e->nuevos <= 0 || e->zenny <= 0 || e->zenny > 9999999) return;
    rect(l, 3, 24, 120, 13, RGB(200,170,90));
    rect(l, 4, 25, 118, 11, RGB(18,12,10));
    par(l, 8, 28, "LOGROS: ", e->nuevos, (e->reloj & 16) ? " NUEVOS" : " ");
}

static void cartel_dinero(Lienzo *l, Estado *e)
{
    if (e->en_caza || e->zenny <= 0 || e->zenny > 9999999 ||
        e->ran_id[0] > 2000 || e->ran_n[0] > 99) return;      /* titulo o carga */
    rect(l, 3, 3, 86, 19, RGB(200,170,90));
    rect(l, 4, 4, 84, 17, RGB(18,12,10));
    rombo(l, 15, 12, 6, RGB(255,205,70));
    rombo(l, 15, 12, 3, RGB(160,115,30));
    par(l, 26, 9, "", e->zenny, " Z");
}

/* valores en vivo, para jugar mientras se miran */
static void valores(Lienzo *l, Estado *e)
{
    int i;
    if (!e->en_caza) return;
    for (i = 0; i < 6; i++) par(l, 112, 100 + i * 11, NOMBRE_VAL[i], e->val[i], "");
    par(l, 260, 100, "GOLPES ", e->d_golpes, "");               /* contadores de depuracion */
    par(l, 260, 111, "BLOQUEOS ", e->d_bloq, "");
    par(l, 260, 122, "FILO CON R ", e->d_filo, "");
    par(l, 260, 133, "DIFF ", e->diff_n, "");
    par(l, 260, 144, "OBJETIVOS ", e->obj_n, "");
    {   /* datos que toca el truco "Complete Mission" */
        static const char *const M[5] = { "MISION A: ", "MISION B: ", "MISION C: ",
                                          "MISION D: ", "MISION E: " };
        for (i = 0; i < 5; i++) par(l, 112, 170 + i * 11, M[i], e->mis[i], "");
    }
}

/* titulo con degradado de oro a brasa */
static void titulo(Lienzo *l, int y, const char *s, int e)
{
    int x = 240 - largo(s) * 3 * e, i, j;
    trazo(l, x + 2, y + 2, s, e, RGB(90,15,10));
    for (; *s; s++, x += 6 * e) {
        int g = glifo(*s);
        if (g < 0) continue;
        for (i = 0; i < 5; i++)
            for (j = 0; j < 7; j++)
                if (FUENTE[g][i] & (1 << j))
                    rect(l, x + i * e, y + j * e, e, e, RGB(255, 235 - j * 24, 150 - j * 20));
    }
}

/* tres zarpazos */
static void zarpazo(Lienzo *l, int x, int y, int sentido)
{
    int k, i;
    for (k = 0; k < 3; k++)
        for (i = 0; i < 26; i++) {
            int grueso = i < 13 ? 1 + i / 4 : 1 + (25 - i) / 4;
            rect(l, x + sentido * (k * 10 + 12 - i / 2), y + i, grueso, 1,
                 RGB(190 - k * 25, 30, 22));
        }
}

static const char *titulo_vampiro(int n)
{
    return n >= 20 ? "SENOR CARMESI" : n >= 15 ? "FRENETICO" : n >= 10 ? "PACTADO" :
           n >= 5 ? "SEDIENTO" : "NEOFITO";
}

/* luna roja que asciende durante la furia definitiva */
static void luna_carmesi(Lienzo *l, Estado *e, int paso)
{
    int cx = 345, cy = paso < 40 ? 220 - paso * 2 : 140, r = 22, y, x;
    for (y = -r; y <= r; y += 2) {
        for (x = 0; (x + 1) * (x + 1) + y * y <= r * r; x++) ;
        rect(l, cx - x, cy + y, 2 * x, 2, (e->reloj & 16) ? RGB(215,25,40) : RGB(185,15,35));
    }
    rect(l, cx - 9, cy - 8, 8, 6, RGB(130,8,25));
    rect(l, cx + 3, cy + 5, 11, 7, RGB(130,8,25));
    for (x = 0; x < 14; x++)                    /* brasas que suben */
        rect(l, 12 + x * 34, 266 - (e->reloj * (2 + x % 3) + x * 41) % 120, 3, 3,
             RGB(255,60,50));
    if (paso < 75) centrado(l, 112, "LUNA CARMESI", 3, RGB(255,70,60));
}

/* ayudas: dos lineas por opcion (maximo 52 letras) */
static const char *const AY_HUD[4][2] = {
    { "VIDA DEL MONSTRUO GRANDE DE TU ZONA", "" },
    { "NUMEROS DE DANO AL GOLPEAR", "" },
    { "GOLPES SEGUIDOS Y DANO POR SEGUNDO", "" },
    { "ALTURA DE LA BARRA DEL JEFE", "ALTA DEJA LIBRES LOS BOTONES TACTILES" } };
static const char *const AY_CAZA[3][2] = {
    { "MANTEN CIRCULO PARA RECOGER SIN REPETIR", "EN CAZA: SELECT Y ABAJO LO CAMBIA" },
    { "CIRCULO MANTENIDO Y QUIETO: VELOCIDAD X2", "APAGALA PARA MINAR. PIDE AUTO RECOGER" },
    { "MUESTRA LA BARRA SOLO SI ESTAS CON EL", "DEJALO EN A" } };
static const char *const AY_GRE[3][2] = {
    { "TU CLASE. SOLO LA ACTIVA GANA EXPERIENCIA", "NO SE CAMBIA EN COMBATE" },
    { "+5 DE VIDA MAXIMA POR PUNTO", "CIRCULO O DERECHA PARA SUBIR" },
    { "+5 DE AGUANTE MAXIMO POR PUNTO", "CIRCULO O DERECHA PARA SUBIR" } };
static const char *const AY_VAM[3][2] = {
    { "EN FURIA TE CURAS MAS CON TU DANO", "DEL 10% AL 45%" },
    { "+1 SEGUNDO DE FURIA POR PUNTO", "SIN PUNTOS DURA 15 SEGUNDOS" },
    { "POR PUNTO: +5% EN FURIA Y +20% EN IMPACTO", "" } };
static const char *const AY_CAZ[3][2] = {
    { "PROVISIONES CURA MAS VIDA", "30% Y +2% POR PUNTO" },
    { "-2 SEGUNDOS DE ESPERA POR PUNTO", "SIN PUNTOS ESPERA 60 SEGUNDOS" },
    { "PROVISIONES DEVUELVE MAS AGUANTE", "DEL 50% AL 100%" } };
static const char *const AY_GUA[3][2] = {
    { "EL MEDIDOR SE LLENA MAS RAPIDO", "+3% POR PUNTO" },
    { "LA BARRERA CELESTIAL ABSORBE MAS", "+3% POR PUNTO" },
    { "EL CONTRAGOLPE HACE MAS DANO", "+5% POR PUNTO" } };
static const char *const AY_SAM[3][2] = {
    { "EL SANGRADO QUITA MAS VIDA POR SEGUNDO", "" },
    { "LA POSTURA DURA +0.1 S POR PUNTO", "SIN PUNTOS DURA 3 SEGUNDOS" },
    { "CADA TAJO DEL SAKURA HACE MAS DANO", "" } };
static const char *const AY_ASE[3][2] = {
    { "MAS VELOCIDAD BASE Y POR RITMO", "" },
    { "LOS KUNAIS HACEN MAS DANO Y VENENO", "EN MODO SOMBRA DAN PARALISIS" },
    { "EL SANGRADO QUITA MAS VIDA", "" } };
static const char *const AY_DEP[2][2] = {
    { "MUESTRA DATOS DE MEMORIA MIENTRAS JUEGAS", "" },
    { "PRUEBA HABILIDADES DE TU CLASE", "NO TOCA TU PROGRESO" } };
static const char *const AY_POD[6][2] = {
    { "BARRA LLENA. 15 S DE +50% DANO", "Y TE CURAS AL GOLPEAR" },
    { "BARRA LLENA. UN GOLPE DEVASTADOR EN 20 S", "Y TE CURA UN 25% DE VIDA" },
    { "SIN FURIA TE CURAS UN 3% DE TU DANO", "SE ACTIVA SOLA" },
    { "PAGAS 25% DE TU VIDA MAXIMA", "Y GANAS 50 DE SANGRE" },
    { "CUANTA MENOS VIDA, MAS DANO", "HASTA +40%. SE ACTIVA SOLA" },
    { "PRIMERA FURIA CONTRA CADA MONSTRUO", "MAS DANO Y MAS CURA" } };

/* cartel que aparece si dejas el cursor quieto */
static void cartel(Lienzo *l, int fila_y, int t, const char *const *d)
{
    int alto = t < 6 ? t * 5 : 30, y = fila_y > 128 ? fila_y - 38 : fila_y + 18;
    rect(l, 70, y + 2, 344, alto, RGB(0,0,0));              /* sombra */
    rect(l, 68, y, 344, alto, RGB(255,200,90));
    rect(l, 69, y + 1, 342, alto - 2, RGB(30,22,34));
    rombo(l, 96, fila_y > 128 ? y + alto : y, 4, RGB(255,200,90));
    if (t < 6) return;
    if (*d[1]) {
        centrado(l, y + 6, d[0], 1, RGB(255,245,220));
        centrado(l, y + 18, d[1], 1, RGB(255,195,110));
    } else centrado(l, y + 11, d[0], 1, RGB(255,245,220));
}

static void marco_menu(Lienzo *l)
{
    unsigned int oro = RGB(200,170,90), bronce = RGB(110,76,40);
    int i;
    rect(l, 54, 4, 372, 264, RGB(0,0,0));
    rect(l, 56, 6, 368, 260, oro);
    rect(l, 57, 7, 366, 258, bronce);
    rect(l, 60, 10, 360, 252, oro);
    rect(l, 61, 11, 358, 250, RGB(12,9,9));
    for (i = 0; i < 4; i++) {                 /* esquinas */
        int x = (i & 1) ? 422 : 58, y = (i & 2) ? 264 : 8;
        rombo(l, x, y, 7, oro);
        rombo(l, x, y, 3, RGB(160,28,22));
    }
}

/* pestana LOGROS (solo en el pueblo) */
static void logros_tab(Lienzo *l, Estado *e, int onda)
{
    int top = tope_log(e->cursor), k, hechos = 0, i = e->cursor, v, m;
    const Logro *g = &LOGROS[i];
    for (k = 0; k < N_LOG; k++) if (e->lg.hecho[k]) hechos++;
    for (k = 0; k < 6; k++) {
        int n = top + k, y = 81 + k * 17, sel = n == e->cursor;
        int cob = e->lg.cobrado[n], listo = e->lg.hecho[n] && !cob;
        unsigned int c = sel ? RGB(255,255,225) : cob ? RGB(120,200,120) : RGB(180,170,155);
        unsigned int d = cob ? RGB(110,230,110) : listo ? ((e->reloj & 8) ? RGB(255,235,120) : RGB(220,150,40)) : RGB(80,70,62);
        rombo(l, 80, y + 4, 4, d);
        if (cob || listo) rombo(l, 80, y + 4, 2, RGB(255,255,255));
        if (sel) trazo(l, 95, y + 1, LOGROS[n].nombre, 1, RGB(30,8,6));
        texto(l, 94, y, LOGROS[n].nombre, 1, c);
        if (cob) texto(l, 350, y, "HECHO", 1, RGB(110,230,110));
        else if (listo) texto(l, 350, y, "COBRAR", 1, d);
        else {
            int vv = valor_logro(e, n);
            char t[24], *q = numero(t, vv > LOGROS[n].meta ? LOGROS[n].meta : vv);
            *q++ = '/'; q = numero(q, LOGROS[n].meta); *q = 0;
            texto(l, 398 - largo(t) * 6, y, t, 1, sel ? c : RGB(150,140,128));
        }
    }
    rect(l, 408, 78, 3, 102, RGB(50,40,34));                 /* barra de desplazamiento */
    rect(l, 408, 78 + top * 70 / 31, 3, 32, RGB(220,170,70));
    v = valor_logro(e, i);
    m = g->meta;
    if (v > m) v = m;
    centrado(l, 184, g->desc, 1, RGB(235,225,205));
    barra(l, 120, 198, 240, 5, m ? v * 240 / m : 0, 0, 240, RGB(255,200,80), RGB(190,130,30));
    { char t[24], *q = numero(t, v); *q++ = '/'; q = numero(q, m); *q = 0; texto(l, 120, 207, t, 1, RGB(255,225,150)); }
    if (g->zenny) par(l, 120, 219, "PREMIO: ", g->zenny, " Z");
    if (g->xp) par(l, 280, 219, "+", g->xp, " XP");
    par(l, 340, 207, "", hechos, "/37");
}

/* pestana MODS: ajustes verificados con trucos CWCheat (solo en el pueblo; se aplican en la cacería) */
static void mods_tab(Lienzo *l, Estado *e, int onda)
{
    static const char *const N[12] = { "SEXO DEL PERSONAJE", "TAMANO DEL MONSTRUO", "SIN VIENTO", "SIN HAMBRE", "SIN FRIO",
        "CAMARA", "CAMARA DISTANCIA", "CAMARA GIRO", "FAUCES", "GOLPE CARGADO", "CAZERIA", "VENGANZA" };
    static const char *const SX[3] = { "NO TOCAR", "HOMBRE", "MUJER" };
    static const char *const TM[4] = { "NORMAL", "X1.5", "X1.75", "X2" };
    static const char *const CM[2] = { "NORMAL", "1RA PERSONA" };
    static const char *const CD[5] = { "NORMAL", "X0.5", "X1.5", "X2", "X3" };
    static const char *const CG[8] = { "0", "45", "90", "135", "180", "225", "270", "315" };
    static const char *const AY[12] = { "CAMBIA EL SEXO (RECARGA EL JUEGO SI NO SE VE)", "EL JEFE CRECE: MAS GRANDE, MAS ESPECTACULAR",
        "EL AIRE DE LOS MONSTRUOS NO TE EMPUJA", "LA COMIDA NO BAJA CON EL TIEMPO", "SIN FRIO EN LA MONTANA NEVADA",
        "EXPERIMENTAL: CAMARA EN LA CABEZA DEL CAZADOR", "EXPERIMENTAL: ACERCA O ALEJA LA CAMARA",
        "GIRA LA CAMARA 45 GRADOS CADA VEZ",
        "3 GOLPES CARGADOS Y EL SIGUIENTE HACE X3", "BONO DE DANO AL SOLTAR UN CARGADO", "MAS DANO CONTRA MONSTRUOS QUE YA CAZASTE",
        "MAS DANO CONTRA EL MONSTRUO QUE TE MATO" };
    static const unsigned char IC[12] = { I_OJO, I_ESPADA, I_RUEDA, I_GOTA, I_LLAMA, I_OJO, I_OJO, I_OJO, I_RAYO, I_ESPADA, I_RELOJ, I_LLAMA };
    int i;
    {
        int top = e->cursor - 3; if (top < 0) top = 0; if (top > 4) top = 4;
        for (i = top; i < top + 8; i++) {
            int y = 78 + (i - top) * 14, sel = i == e->cursor;
            unsigned int c = sel ? RGB(255,255,225) : RGB(180,170,155), vc;
            const char *v = i == 0 ? SX[e->mod[0] % 3] : i == 1 ? TM[e->mod[1] & 3] : i == 5 ? CM[e->mod[5] & 1] :
                            i == 6 ? CD[e->mod[6] % 5] : i == 7 ? CG[e->mod[7] & 7] : i >= 8 ? (e->mec[i - 8] ? "SI" : "NO") : e->mod[i] ? "SI" : "NO";
            int d = sel ? onda / 6 : 0, on = v[0] == 'S' && v[1] == 'I';
            vc = (v[0] == 'S' && v[1] == 'I') ? RGB(120,235,120) : (v[0] == 'N' && v[1] == 'O' && !v[2]) ? RGB(235,90,70) : c;
            if (sel) {                                         /* franja de la fila elegida */
                rect(l, 74, y - 3, 318, 13, RGB(60,14,10));
                rect(l, 74, y - 3, 3, 13, RGB(255,150,40));
            }
            icono(l, 80, y - 1, IC[i], 1, sel ? RGB(255,220,100) : RGB(150,125,70));
            if (sel) trazo(l, 95, y + 1, N[i], 1, RGB(30,8,6));
            texto(l, 94, y, N[i], 1, c);
            texto(l, 300 - d, y, "<", 1, sel ? c : RGB(90,76,56));
            if (on || (v[0] == 'N' && v[1] == 'O' && !v[2])) rect(l, 322, y - 2, 46, 11, on ? RGB(22,64,26) : RGB(64,22,18));
            texto(l, 345 - largo(v) * 3, y, v, 1, vc);
            texto(l, 386 + d, y, ">", 1, sel ? c : RGB(90,76,56));
        }
        rect(l, 396, 78, 3, 108, RGB(50,40,34));              /* barra de desplazamiento */
        rect(l, 396, 78 + top * 108 / 12, 3, 72, RGB(220,170,70));
        if (top > 0) texto(l, 392, 70, "^", 1, RGB(255,200,90));
        if (top < 4) texto(l, 392, 188, "v", 1, RGB(255,200,90));
    }
    centrado(l, 198, AY[e->cursor % 12], 1, RGB(255,200,90));
    centrado(l, 212, "SE GUARDAN SOLOS. SI EL JUEGO SE ROMPE, APAGA LO ULTIMO", 1, RGB(160,150,135));
}


/* ---- Menu Brasa: marco negro y rojo con brasas, barra lateral y maestria de arma ---- */
#define MAE_MAX 10
static int xp_mae(int n) { return 600 * n; }                       /* xp para pasar del nivel n al n+1 */
static int bono_mae(int n) { return n + (n >= MAE_MAX ? 5 : 0); }   /* % de dano: 1% por nivel y +5% al llegar al maximo */

static const char *const NOM_ARMA[12] = { "ESPADA GRANDE", "ESPADA LARGA", "ESPADA Y ESCUDO", "DUALES",
    "MARTILLO", "CORNETA", "LANZA", "LANZA PISTOLA", "HACHA ESPADA", "BALLESTA LIGERA", "BALLESTA PESADA", "ARCO" };

static void marco_brasa(Lienzo *l, int reloj)
{
    int i, ox = dx_menu;
    dx_menu = 0;
    for (i = 0; i < 17; i++)                                   /* fondo: negro arriba, rojo oscuro abajo */
        rect(l, 0, i * 16, 480, 16, RGB(7 + i * 3, 2 + i / 2, 3));
    for (i = 0; i < 30; i++) {                                 /* brasas que suben */
        int k = 1 + i % 3, y = 272 - (reloj * k / 2 + i * 37) % 280;
        int x = 8 + (i * 97) % 462 + ((reloj / 6 + i * 5) % 12 > 6 ? 1 : 0);
        unsigned int c = i % 3 == 0 ? RGB(255,150,40) : i % 3 == 1 ? RGB(230,70,25) : RGB(255,205,90);
        rect(l, x, y, 1 + (i & 1), 1 + (i & 1), c);
    }
    rect(l, 3, 3, 474, 266, RGB(95,18,12));                    /* marco doble */
    rect(l, 5, 5, 470, 262, RGB(7,3,3));
    rect(l, 7, 7, 466, 258, RGB(170,60,25));
    rect(l, 8, 8, 464, 256, RGB(12,5,5));
    for (i = 0; i < 4; i++) {                                  /* esquinas */
        int x = (i & 1) ? 472 : 8, y = (i & 2) ? 264 : 8;
        rombo(l, x, y, 8, RGB(170,60,25));
        rombo(l, x, y, 4, RGB(235,60,35));
    }
    dx_menu = ox;
}

/* fondo de las paginas a pantalla completa (herramientas, armeria, explorador): mismo marco que el menu */
static int fondo_t = 0;
static void fondo_pagina(Lienzo *l)
{
    marco_brasa(l, fondo_t++);
    rect(l, 40, 18, 400, 236, RGB(170,60,25));
    rect(l, 41, 19, 398, 234, RGB(16,6,6));
}

/* barra lateral: 7 secciones visibles, la elegida se abre hacia el contenido */
static void lateral(Lienzo *l, int pid, int n, int onda)
{
    static const char *const NOM[NPEST] = { "HUD", "CAZA", "GREMIO", "DEPURAR", "PODERES", "LOGROS", "ENVIOS", "MODS", "MAESTRIA", "TALLER",
                                            "ARMERIA", "TIENDA GZ", "DIFICULTAD", "HERRAM.", "FRAGUA" };
    static const unsigned char IC[NPEST] = { I_OJO, I_ESPADA, I_ESCUDO, I_RAYO, I_LLAMA, I_RELOJ, I_GOTA, I_REINICIO, I_ESPADA, I_RAYO,
                                             I_ESPADA, I_VIDA, I_LLAMA, I_REINICIO, I_RAYO };
    int ox = dx_menu, i, p = pest_slot(pid), ini = p - 3;
    dx_menu = 0;
    if (ini < 0) ini = 0;
    if (ini > n - 7) ini = n - 7;
    rect(l, 12, 52, 94, 180, RGB(20,7,7));
    rect(l, 12, 52, 94, 1, RGB(120,35,20));
    rect(l, 12, 231, 94, 1, RGB(120,35,20));
    for (i = 0; i < 7 && ini + i < n; i++) {
        int k = ini + i, y = 55 + i * 25, sel = k == p, id = ORD[k];
        if (sel) {
            rect(l, 12, y, 98, 23, RGB(190 + onda * 4,80 + onda * 2,30));      /* se prolonga hasta el panel */
            rect(l, 14, y + 2, 96, 19, RGB(105 + onda * 2,16,14));
            rect(l, 14, y + 2, 4, 19, RGB(255,170,60));
            rombo(l, 104 + onda / 6, y + 11, 4, RGB(255,200,90));
        } else
            rect(l, 14, y + 2, 90, 19, RGB(30,11,11));
        icono(l, 22, y + 8, IC[id], 1, sel ? RGB(255,225,150) : RGB(140,95,80));
        texto(l, 34, y + 8, NOM[id], 1, sel ? RGB(255,240,200) : RGB(165,125,110));
    }
    if (ini > 0) rombo(l, 59, 49, 3, RGB(255,150,50));
    if (ini + 7 < n) rombo(l, 59, 235, 3, RGB(255,150,50));
    dx_menu = ox;
}

static void maestria_tab(Lienzo *l, Estado *e, int onda)
{
    int i, c = e->cursor;
    char t[48], *q;
    if (e->mae_arma >= 0) {
        texto(l, 72, 72, "TU ARMA: ", 1, RGB(165,125,110));
        texto(l, 126, 72, NOM_ARMA[e->mae_arma], 1, RGB(255,200,90));
    } else
        texto(l, 72, 72, "ARMA NO DETECTADA: AUN NO SUBE XP", 1, RGB(255,120,100));
    for (i = 0; i < 12; i++) {
        int y = 82 + i * 10, nv = e->mae_nv[i], sel = i == c, lleno;
        unsigned int col = sel ? RGB(255,240,200) : RGB(180,140,120);
        if (sel) rect(l, 68, y - 1, 344, 10, RGB(90 + onda * 3,16,14));
        if (i == e->mae_arma) rombo(l, 72, y + 3, 2, RGB(255,200,90));
        texto(l, 78, y, NOM_ARMA[i], 1, col);
        lleno = nv >= MAE_MAX ? 100 : e->mae_xp[i] * 100 / xp_mae(nv + 1);
        rect(l, 200, y + 1, 102, 7, RGB(45,15,12));
        rect(l, 201, y + 2, lleno, 5, nv >= MAE_MAX ? RGB(255,215,80) : RGB(210,60 + onda * 4,30));
        q = t; *q++ = 'N'; *q++ = 'V'; *q++ = ' '; q = numero(q, nv); *q = 0;
        texto(l, 312, y, t, 1, nv >= MAE_MAX ? RGB(255,215,80) : col);
        q = t; *q++ = '+'; q = numero(q, bono_mae(nv)); *q++ = '%'; *q = 0;
        texto(l, 362, y, t, 1, nv ? RGB(120,230,120) : RGB(110,90,80));
    }
    {
        int nv = e->mae_nv[c];
        if (nv >= MAE_MAX) texto(l, 72, 206, "MAESTRIA MAXIMA: +15% DANO", 1, RGB(255,215,80));
        else {
            texto(l, 72, 206, "XP ", 1, RGB(165,125,110));
            q = numero(t, e->mae_xp[c]); *q++ = '/'; q = numero(q, xp_mae(nv + 1)); *q = 0;
            texto(l, 92, 206, t, 1, RGB(235,200,170));
        }
        texto(l, 170, 206, "+1% DANO POR NIVEL", 1, RGB(160,120,100));
        texto(l, 72, 217, "TRIANGULO: DETECTAR ARMA DE NUEVO", 1, RGB(200,130,90));
    }
}

static void menu(Lienzo *l, Estado *e)
{
    static const char *const OP[6][7] = {
        { "BARRA", "DANO", "COMBO Y DPS" },
        { "AUTO RECOGER", "RECOGIDA RAPIDA", "SOLO MI ZONA" },
        { "GREMIO", "VIDA", "AGUANTE", "DRENAR", "DURACION FURIA", "DANO FURIA",
          "REINICIAR PUNTOS" },
        { "VER VALORES", "NIVEL PRUEBA", "MONSTRUO ALFA" },
        { "FURIA DE SANGRE", "IMPACTO DE SANGRE", "SED", "PACTO", "FRENESI", "LUNA CARMESI" }, { "" } };
    static const unsigned char ICO[6][7] = {
        { I_VIDA, I_LLAMA, I_ESPADA },
        { I_GOTA, I_RAYO, I_OJO },
        { I_ESCUDO, I_VIDA, I_RAYO, I_GOTA, I_RELOJ, I_LLAMA, I_REINICIO },
        { I_OJO, I_ESCUDO, I_LLAMA },
        { I_LLAMA, I_ESPADA, I_GOTA, I_VIDA, I_RAYO, I_OJO }, { 0 } };
    static const char *const BOT[2] = { "SELECT TRIANGULO", "SELECT CIRCULO" };
    static int ult = 0, abre = 0, quieto = 0, antes = -1, sy = 0;
    const Prog *g = &e->prog[e->gremio];
    int i, p = e->pestana, onda, ysel = 81 + (p == 5 ? e->cursor - tope_log(e->cursor) : p == 6 && e->tl_modo == 1 ? e->tl_fila : e->cursor) * 17;
    int vam = e->gremio == G_VAMPIRO;

    if ((unsigned int)(e->reloj - ult) > 3) { abre = 8; antes = -1; sy = ysel; }
    ult = e->reloj;
    if (antes != p * 16 + e->cursor) { antes = p * 16 + e->cursor; quieto = 0; }
    else if (quieto < 1000) quieto++;
    sy += (ysel - sy) / 2;
    if (ysel - sy < 2 && sy - ysel < 2) sy = ysel;
    onda = e->reloj & 31;
    if (onda > 15) onda = 31 - onda;                 /* 0..15..0 */
    dy_menu = abre * abre / 2;
    if (abre) abre--;

    marco_brasa(l, e->reloj);
    zarpazo(l, 80, 17, 1);
    zarpazo(l, 400, 17, -1);
    centrado(l, 16, "MONSTER HUNTER 3RD", 1, RGB(235,190,150));
    titulo(l, 27, "INFINITE", 3);
    for (i = 0; i < 6; i++)                          /* brasas junto al titulo */
        rect(l, i < 3 ? 132 + i * 11 : 318 + i * 9 - 9,
             48 - (e->reloj / 2 + i * 13) % 30, 2, 2, RGB(255,120 + i * 15,40));
    lateral(l, p, NPEST, onda);
    rect(l, 106, 52, 350, 180, RGB(170,60,25));            /* panel de contenido */
    rect(l, 107, 53, 348, 178, RGB(16,6,6));
    dx_menu = 40;
    {
        static const char *const TIT[NPEST] = { "INTERFAZ", "CAZA", "GREMIO", "DEPURACION", "PODERES", "LOGROS", "ENVIOS", "MODS", "MAESTRIA DE ARMA", "TALLER DE MODS",
                                                "ARMERIA Y ELEMENTO", "TIENDA GZ", "DIFICULTAD", "HERRAMIENTAS", "FRAGUA ELEMENTAL" };
        centrado(l, 58, TIT[p], 1, RGB(255,170,60));
        rect(l, 76, 69, 328, 1, RGB(95,30,18));
    }

    if ((p != 4 || vam) && p != 8 && p != 7 && p != 9 && !(p == 6 && e->tl_modo >= 2)) {   /* seleccion que se desliza */
        rect(l, 68, sy - 5, 344, 17, RGB(130 + onda * 5,70 + onda * 3,30));
        rect(l, 69, sy - 4, 342, 15, RGB(66 + onda,28,20));
        rect(l, 68, sy - 4, 4, 15, RGB(255,200,70));
        rombo(l, 64 + onda / 5, sy + 3, 3, RGB(255,220,100));
    }

    if (p == 5) logros_tab(l, e, onda);
    else if (p == 6) envios_tab(l, e, onda);
    else if (p == 7) mods_tab(l, e, onda);
    else if (p == 8) maestria_tab(l, e, onda);
    else if (p == 9) taller_tab(l, e, onda);
    else if (p >= 10) nuevas_tab(l, e, onda);
    else if (p == 4 && !vam) {
        centrado(l, 130, e->gremio == G_CAZADOR ? "CAZADOR: INSTINTO DEL DEPREDADOR" :
                 e->gremio == G_GUARDIAN ? "GUARDIAN: MURO DE ACERO" :
                 e->gremio == G_SAMURAI ? "SAMURAI: CAMINO DEL BUSHIDO" :
                 e->gremio == G_ASESINO ? "ASESINO: REY DEL RITMO" :
                 e->gremio == G_LUCKY ? "LUCKY: EL 7 ES TU NUMERO" :
                 e->gremio == G_FURIBUNDO ? "BERSERKER: LA FURIA ES TU ARMA" : "ELIGE VAMPIRO, CAZADOR O GUARDIAN",
                 1, RGB(215,208,195));
        if (e->gremio == G_LUCKY) {
            centrado(l, 146, "AL EMPEZAR LA CAZA: 4 HABILIDADES Y 3 ATRIBUTOS AL AZAR", 1, RGB(255,200,90));
            centrado(l, 160, "SELECT + TRI / CIR / CUAD / CRUZ. SELECT + L: VOLVER A TIRAR (1 VEZ)", 1, RGB(215,208,195));
            if (e->l_rolled) {
                for (i = 0; i < 4; i++) texto(l, 112 + i * 62, 178, LK_NOM[e->l_hab[i] & 7], 1, RGB(110,230,110));
                for (i = 0; i < 3; i++) {
                    char t[24], *q = t;
                    const char *s = LK_ATN[e->l_at[i] % 5];
                    while (*s) *q++ = *s++;
                    *q++ = ' ';
                    if (e->l_av[i] >= 0) *q++ = '+'; else *q++ = '-';
                    q = numero(q, e->l_av[i] < 0 ? -e->l_av[i] : e->l_av[i]); *q++ = '%'; *q = 0;
                    texto(l, 112 + i * 84, 192, t, 1, e->l_av[i] >= 0 ? RGB(120,230,120) : RGB(255,120,110));
                }
            }
            centrado(l, 218, "NIVEL ALTO = HABILIDADES MAS POTENTES (77% A 100%)", 1, RGB(160,150,135));
        }
        if (e->gremio == G_FURIBUNDO) {
            centrado(l, 142, "RANGO D A S: GOLPEA SIN QUE TE GOLPEEN (+DANO Y VELOCIDAD)", 1, RGB(255,200,90));
            centrado(l, 154, "RANGO S: FRENESI SOLO. MONSTRUO X2, VIDA MINIMA 10%", 1, RGB(255,120,80));
            centrado(l, 166, "SELECT+TRI: EJECUCION (40). EL MONSTRUO DEBE ESTAR AGOTADO", 1, RGB(255,200,90));
            centrado(l, 178, "SELECT+CIR: FRENESI YA (50)", 1, RGB(215,208,195));
            centrado(l, 198, "SELECT+CUA: FAUCES. 3 CARGADOS Y EL SIGUIENTE X3 Y CURA", 1, RGB(255,200,90));
            centrado(l, 210, "SELECT+CRUZ: DESCARGA (30). 60 S PARA PARALIZAR", 1, RGB(255,200,90));
        }
        if (e->gremio == G_ASESINO) {
            static const char *const HAB_ASE[4] = { "NV5 TRI KUNAIS: RAFAGA A DISTANCIA", "NV10 CUAD KAWARIMI: SUSTITUCION",
                                                    "NV15 CRUZ DASH DE SOMBRA", "NV20 RITMO LLENO: MODO SOMBRA" };
            centrado(l, 146, "SELECT + BOTON. MENOS DANO Y DEFENSA, MAS VELOCIDAD", 1, RGB(255,200,90));
            for (i = 0; i < 4; i++)
                centrado(l, 164 + i * 13, HAB_ASE[i], 1, nivel_asesino(e) >= 5 * (i + 1) ? RGB(110,230,110) : RGB(120,112,105));
            centrado(l, 218, "RITMO LLENO: MODO SOMBRA HASTA QUE TE GOLPEEN", 1, RGB(160,150,135));
        }
        if (e->gremio == G_SAMURAI) {
            centrado(l, 146, "SEL TRI SAKURA  SEL CIR CONC.  SEL CUAD CONTRA", 1, RGB(255,200,90));
            for (i = 0; i < 4; i++)
                centrado(l, 164 + i * 13, HAB_SAM[i], 1,
                         nivel_samurai(e) >= 5 * (i + 1) ? RGB(110,230,110) : RGB(120,112,105));
            centrado(l, 218, "DESENFUNDE TRAS 3 S SIN ATACAR. MENOS FILO", 1, RGB(160,150,135));
            if (nivel_samurai(e) >= 20) centrado(l, 230, "SEL CRUZ: DASH", 1, RGB(255,200,90));
        }
        if (e->gremio == G_GUARDIAN) {
            centrado(l, 146, "SEL TRI FURIA  CIR BENDIC  CUAD GRITO", 1, RGB(255,200,90));
            for (i = 0; i < 4; i++)
                centrado(l, 164 + i * 13, HAB_GUA[i], 1,
                         nivel_guardian(e) >= 5 * (i + 1) ? RGB(110,230,110) : RGB(120,112,105));
            centrado(l, 218, "VIDA AL 50%. DANO RECIBIDO A LA MITAD", 1, RGB(160,150,135));
        }
        if (e->gremio == G_CAZADOR) {
            centrado(l, 146, "SEL TRI DANZA   SEL CIR PROVIS.", 1, RGB(255,200,90));
            for (i = 0; i < 4; i++)
                centrado(l, 164 + i * 13, HAB_CAZ[i], 1,
                         nivel_cazador(e) >= 5 * (i + 1) ? RGB(110,230,110) : RGB(120,112,105));
            centrado(l, 218, "SELECT CUADRADO: ULTIMA RESERVA", 1, RGB(255,200,90));
        }
    } else
    for (i = 0; i < (p == 6 ? 0 : FILAS[p]); i++) {
        const char *v = "";
        int y = 81 + i * 17, sel = i == e->cursor, apagada = 0;
        unsigned int c;

        if (p == 2 && i >= 3 && i <= 5 && !vam && e->gremio != G_CAZADOR && e->gremio != G_GUARDIAN && e->gremio != G_SAMURAI && e->gremio != G_ASESINO) apagada = 1;
        if (p == 2 && i >= 1 && !e->gremio) apagada = 1;
        if (p == 4 && i >= 2 && nivel_vampiro(e) < 5 * (i - 1)) apagada = 1;
        c = sel ? RGB(255,255,225) : apagada ? RGB(85,80,78) : RGB(180,170,155);
        {
            static const signed char ICA[6][7] = {
                { IC_FRASCO, IC_ESPADA2, IC_BOMBA, -1, -1, -1, -1 },
                { IC_PICO, IC_RED, -1, -1, -1, -1, -1 },
                { IC_ESPADAESC, IC_FRASCO, IC_PLATO, IC_GEMA, -1, IC_ESPADA2, -1 },
                { -1, -1, -1, -1, -1, -1, -1 },
                { IC_ESPADA2, IC_MARTILLO, IC_GEMA, IC_FRASCO, IC_BOMBA, -1, -1 }, { -1 } };
            static const unsigned int ICC[6][7] = {
                { RGB(95,200,95), RGB(225,70,60), RGB(245,215,70) },
                { RGB(150,175,200), RGB(95,200,95) },
                { RGB(235,200,110), RGB(95,200,95), RGB(240,145,50), RGB(225,70,60), 0, RGB(225,70,60) },
                { 0 },
                { RGB(225,70,60), RGB(235,200,110), RGB(225,70,60), RGB(95,200,95), RGB(245,215,70) }, { 0 } };
            int k = ICA[p][i];
            if (k >= 0) ico(l, 76, y - 3, k, 16, apagada ? RGB(85,80,78) : sel ? ICC[p][i] : tono(ICC[p][i], 180));
            else icono(l, 78, y - 1, ICO[p][i], 1, sel ? RGB(255,220,100) : apagada ? c : RGB(180,150,80));
        }
        {
            static const char *const CAZ[3] = { "CURACION", "MENOS ESPERA", "RECUPERA AGUANTE" };
            static const char *const GUA3[3] = { "LLENADO", "BARRERA", "CONTRAGOLPE" };
            static const char *const SAM3[3] = { "SANGRADO", "CONTRAATAQUE", "TAJOS" };
            static const char *const ASE3[3] = { "VELOCIDAD", "KUNAIS", "SANGRADO" };
            const char *n = p == 2 && e->gremio == G_ASESINO && i >= 3 && i <= 5 ? ASE3[i - 3] :
                            p == 2 && e->gremio == G_SAMURAI && i >= 3 && i <= 5 ? SAM3[i - 3] :
                            p == 2 && e->gremio == G_CAZADOR && i >= 3 && i <= 5 ? CAZ[i - 3] :
                            p == 2 && e->gremio == G_GUARDIAN && i >= 3 && i <= 5 ? GUA3[i - 3] : OP[p][i];
            if (sel) trazo(l, 95, y + 1, n, 1, RGB(30,8,6));      /* sombra */
            texto(l, 94, y, n, 1, c);
        }

        if (p == 0) v = (i == 0 ? e->ver_barra : i == 1 ? e->ver_dano : e->ver_combo) ? "SI" : "NO";
        else if (p == 1) v = i == 0 ? (e->recoger ? "SI" : "NO") :
                        i == 1 ? (e->rapida ? "SI" : "NO") :
                        e->zona == 0 ? "NO" : e->zona == 1 ? "A" : "B";
        else if (p == 3) v = i == 0 ? (e->ver_valores ? "SI" : "NO") : i == 2 ? (e->alfa == 2 ? "100%" : e->alfa == 1 ? "45%" : "NO") :
                 e->prueba == 5 ? "5" : e->prueba == 10 ? "10" : e->prueba == 15 ? "15" :
                 e->prueba == 20 ? "20" : "NO";
        else if (p == 2 && i == 0) v = GREMIOS[e->gremio];

        if (p == 4) {
            if (i < 2) texto(l, 406 - largo(BOT[i]) * 6, y, BOT[i], 1, sel ? c : RGB(255,160,110));
            else if (!apagada) texto(l, 370, y, "ACTIVA", 1, RGB(110,230,110));
            else par(l, 358, y, "NIVEL ", 5 * (i - 1), "");
        } else if (p == 2 && i >= 1 && i <= 5) {
            int k;
            if (apagada) continue;
            for (k = 0; k < PUNTOS_MAX; k++)      /* 15 casillas */
                rect(l, 220 + k * 8, y, 6, 7, k < g->p[i - 1] ?
                     (sel ? RGB(255,95 + onda * 4,70) : RGB(200,50,42)) : RGB(55,42,38));
            par(l, 348, y, "", g->p[i - 1], "/15");
        } else if (*v) {
            int d = sel ? onda / 6 : 0;
            texto(l, 300 - d, y, "<", 1, sel ? c : RGB(110,95,70));
            texto(l, 345 - largo(v) * 3, y, v, 1, c);
            texto(l, 386 + d, y, ">", 1, sel ? c : RGB(110,95,70));
        }
    }

    if (p == 4 && vam) {
        centrado(l, 189, titulo_vampiro(nivel_vampiro(e)), 2, RGB(235,50,55));
        centrado(l, 208, "RECIBES DANO X2. EL EXTRA NO TE REMATA", 1, RGB(200,180,170));
        centrado(l, 220, "BARRA LLENA: DANO X1.5 Y +1 VIDA POR SEG", 1, RGB(255,150,130));
    }
    if (p == 2 && e->gremio) {
        int max = xp_para(g->nivel), lleno;
        lleno = g->nivel >= NIVEL_MAX ? 200 : g->xp * 200 / max;
        par(l, 72, 206, "NIVEL ", g->nivel, "/21");
        barra(l, 156, 207, 200, 5, lleno, 0, 200, RGB(190,120,255), RGB(120,60,200));
        par(l, 364, 206, "PTS ", puntos_libres(g), "");
        if (g->nivel >= NIVEL_MAX) centrado(l, 219, "NIVEL MAXIMO", 1, RGB(255,215,80));
        else {
            char t[40], *q = numero(t, g->xp);
            const char *s = " / ";
            while (*s) *q++ = *s++;
            q = numero(q, max);
            s = " XP"; while (*s) *q++ = *s++;
            *q = 0;
            centrado(l, 219, t, 1, RGB(190,170,220));
        }
    }
    if (p < 2) {
        icono(l, 224, 160, p == 0 ? I_OJO : I_ESPADA, 4, RGB(48 + onda * 3,34 + onda,28));
    }
    if (p == 3) {
        if (e->en_caza)
            for (i = 0; i < 6; i++) par(l, 94 + (i / 3) * 110, 190 + (i % 3) * 11, NOMBRE_VAL[i], e->val[i], "");
        else tienda_datos(l, e, 94, 190);          /* en el pueblo: la bolsa */
        par(l, 345, 190, "ZONA: ", e->zona_a, "");
        par(l, 345, 201, "MONSTRUO: ", e->zona_m, "");
        par(l, 345, 212, "ZENNY: ", e->zenny, "");
    }

    rect(l, 68, 232, 344, 1, RGB(110,76,40));
    if (p == 2 && e->combate) centrado(l, 238, "EN COMBATE: GREMIO BLOQUEADO", 1, RGB(255,110,90));
    else if (p == 5) centrado(l, 238, "CIRCULO: COBRAR   IZQ DER: SALTAR", 1, RGB(160,150,135));
    else if (p == 6 && e->tl_modo == 2) centrado(l, 238, "O:LETRA CUAD:BORRAR TRI:ESPACIO START:LISTO X:SALIR", 1, RGB(160,150,135));
    else if (p == 6 && e->tl_modo) centrado(l, 238, "O: ELEGIR   X: VOLVER", 1, RGB(160,150,135));
    else centrado(l, 238, "L R: SECCION    CIRCULO: ELEGIR", 1, RGB(200,150,120));
    centrado(l, 250, "SELECT Y ARRIBA: CERRAR", 1, RGB(150,100,85));

    if (quieto > 45 && p < 10 && p != 5 && p != 6&& p != 7 && p != 8 && p != 9 && (p != 4 || vam)) {      /* 1,5 segundos */
        int c = e->cursor, h = e->gremio == G_CAZADOR;
        const char *const *d = 0;
        static const char *const NO[2] = { "AUN NO DISPONIBLE", "PARA ESTE GREMIO" };
        static const char *const RE[2] = { "RECUPERA TODOS TUS PUNTOS", "PULSA CIRCULO" };
        if (p == 0) d = AY_HUD[c];
        else if (p == 1) d = AY_CAZA[c];
        else if (p == 3) d = AY_DEP[c];
        else if (p == 4) d = AY_POD[c];
        else if (c == 0) d = AY_GRE[0];
        else if (!e->gremio) d = NO;
        else if (c == 6) d = RE;
        else if (c <= 2) d = AY_GRE[c];
        else d = vam ? AY_VAM[c - 3] : h ? AY_CAZ[c - 3] : e->gremio == G_GUARDIAN ? AY_GUA[c - 3] : e->gremio == G_SAMURAI ? AY_SAM[c - 3] : e->gremio == G_ASESINO ? AY_ASE[c - 3] : NO;
        cartel(l, ysel, quieto - 45, d);
    }
    dy_menu = 0;
    dx_menu = 0;
}

/* pestana ENVIOS: TransferLink (solo en el pueblo) */
static const char TL_TECLAS[41] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -.,";
typedef struct { short id; const char *n; } ObjNom;
static const ObjNom OBJ_NOM[] = {
    { 8, "POCION" }, { 28, "PSICOSUERO" }, { 39, "CARNE CRUDA" }, { 44, "FILETE AL PUNTO" },
    { 59, "BOLA DE PINTURA" }, { 68, "BOMBA TRANQUIL." }, { 72, "TRAMPA DE CAIDA" },
    { 73, "TRAMPA ELECTRICA" }, { 85, "PICO DE HIERRO" }, { 88, "RED DE BICHOS" },
    { 91, "PIEDRA DE AFILAR" } };

static const char *nombre_obj(int id, char *buf)
{
    int i;
    for (i = 0; i < (int)(sizeof OBJ_NOM / sizeof OBJ_NOM[0]); i++)
        if (OBJ_NOM[i].id == id) return OBJ_NOM[i].n;
    { char *q = buf; *q++ = '#'; numero(q, id); }
    return buf;
}

static void envios_tab(Lienzo *l, Estado *e, int onda)
{
    char t[40], b[12];
    int i, m = e->tl_modo;
    unsigned int dor = RGB(255,225,150), gris = RGB(180,170,155), rojo = RGB(255,120,100);
    if (m == 0) {
        static const char *const F[2] = { "CREAR CODIGO", "CANJEAR CODIGO" };
        for (i = 0; i < 2; i++) {
            int y = 81 + i * 17;
            icono(l, 78, y - 1, i ? I_GOTA : I_ESPADA, 1, e->cursor == i ? RGB(255,220,100) : RGB(180,150,80));
            texto(l, 94, y, F[i], 1, e->cursor == i ? RGB(255,255,225) : gris);
        }
        centrado(l, 130, e->cursor ? "ESCRIBE UN CODIGO QUE TE DIERON" : "ENVIA OBJETOS Y ZENNY A OTRO JUGADOR", 1, RGB(215,208,195));
        centrado(l, 144, "CREAR Y CANJEAR CUESTAN 500 Z CADA UNO", 1, dor);
        texto(l, 94, 166, "TU PERSONAJE:", 1, gris);
        texto(l, 200, 166, e->tl_yo[0] ? e->tl_yo : "?", 1, dor);
        par(l, 94, 180, "DINERO: ", e->zenny, " Z");
    } else if (m == 1) {
        static const char *const F[6] = { "OBJETO", "CANTIDAD", "ZENNY", "USOS", "PARA", "GENERAR CODIGO" };
        for (i = 0; i < 6; i++) {
            int y = 81 + i * 17, sel = i == e->tl_fila;
            const char *v = 0;
            t[0] = 0;
            if (i == 0) {
                if (e->tl_slot < 0) v = "NINGUNO";
                else {
                    char *q = t; const char *s = nombre_obj(e->tl_oid, b);
                    while (*s && q < t + 30) *q++ = *s++;
                    *q++ = ' '; *q++ = 'X'; q = numero(q, e->tl_on); v = t;
                }
            } else if (i == 1) { numero(t, e->tl_cant); v = t; }
            else if (i == 2) { numero(t, e->tl_zen); v = t; }
            else if (i == 3) { numero(t, e->tl_usos); v = t; }
            else if (i == 4) v = e->tl_rem[0] ? e->tl_rem : "ESCRIBIR";
            texto(l, 94, y, F[i], 1, sel ? RGB(255,255,225) : gris);
            if (v) {
                int d = sel ? onda / 6 : 0;
                texto(l, 232 - d, y, "<", 1, sel ? RGB(255,255,225) : RGB(110,95,70));
                texto(l, 244, y, v, 1, dor);
                texto(l, 244 + largo(v) * 6 + 6 + d, y, ">", 1, sel ? RGB(255,255,225) : RGB(110,95,70));
            }
        }
        { int usos = e->tl_usos, cant = e->tl_cant, zen = e->tl_zen;
          char *q = t; const char *s = "SE DESCUENTA: ";
          while (*s) *q++ = *s++;
          q = numero(q, 500 + zen * usos); s = " Z"; while (*s) *q++ = *s++;
          if (cant) { s = " + "; while (*s) *q++ = *s++; q = numero(q, cant * usos); s = " OBJ"; while (*s) *q++ = *s++; }
          *q = 0;
          centrado(l, 190, t, 1, dor);
          centrado(l, 203, "L R: ZENNY X1000  IZQ DER: X100", 1, RGB(150,140,125)); }
    } else if (m == 2) {
        int k;
        texto(l, 94, 79, e->tl_dest ? "ESCRIBE EL CODIGO" : "NOMBRE DEL DESTINATARIO", 1, gris);
        rect(l, 90, 91, 300, 26, RGB(20,14,12));
        rect(l, 91, 92, 298, 24, RGB(52,38,30));
        { int n = e->tl_len, ini = n > 30 ? n - 30 : 0, x = 96;
          for (i = ini; i < n; i++, x += 9) { t[0] = e->tl_txt[i]; t[1] = 0; texto(l, x, 99, t, 1, RGB(255,255,225)); }
          if (e->reloj & 8) rect(l, x, 107, 7, 2, dor);
          par(l, 340, 79, "", n, e->tl_dest ? "" : "/16"); }
        for (k = 0; k < 40; k++) {
            int cx = 99 + (k % 8) * 36, cy = 124 + (k / 8) * 19, sel = k == e->tl_kx + e->tl_ky * 8;
            rect(l, cx - 3, cy - 3, 31, 17, sel ? RGB(255,200 + onda,70) : RGB(70,54,42));
            rect(l, cx - 2, cy - 2, 29, 15, sel ? RGB(130,40,28) : RGB(30,22,18));
            t[0] = TL_TECLAS[k] == ' ' ? '_' : TL_TECLAS[k]; t[1] = 0;
            if (t[0] == '_') rect(l, cx + 7, cy + 7, 10, 2, sel ? RGB(255,255,225) : gris);
            else texto(l, cx + 9, cy + 2, t, 1, sel ? RGB(255,255,225) : gris);
        }
    } else if (m == 3) {
        int n = largo(e->tl_cod), k;
        centrado(l, 80, "CODIGO CREADO", 2, RGB(255,215,80));
        for (k = 0; k * 17 < n; k++) {
            char ln[20]; int j;
            for (j = 0; j < 17 && k * 17 + j < n; j++) ln[j] = e->tl_cod[k * 17 + j];
            ln[j] = 0;
            centrado(l, 108 + k * 14, ln, 2 - 1, RGB(255,255,225));
        }
        centrado(l, 160, "TAMBIEN QUEDA EN codigos.txt", 1, RGB(150,140,125));
        centrado(l, 174, "SOLO LO PUEDE CANJEAR:", 1, gris);
        centrado(l, 188, e->tl_rem, 1, dor);
    } else {
        char x[24];
        texto(l, 94, 80, "REGALO RECIBIDO", 2, RGB(255,215,80));
        texto(l, 94, 104, "DE:", 1, gris); texto(l, 130, 104, e->tl_de, 1, dor);
        if (e->d_n) {
            char *q = t; const char *s = nombre_obj(e->d_id, x);
            while (*s) *q++ = *s++;
            *q++ = ' '; *q++ = 'X'; q = numero(q, e->d_n); *q = 0;
            texto(l, 94, 120, t, 1, RGB(255,255,225));
        }
        if (e->d_zen) par(l, 94, 136, "", e->d_zen, " ZENNY");
        par(l, 94, 156, "USOS RESTANTES: ", e->d_usos, "");
        par(l, 94, 172, "COSTO DE CANJEAR: ", 500, " Z");
        centrado(l, 200, "O: ACEPTAR", 1, RGB(110,230,110));
    }
    if (e->tl_msg) centrado(l, m == 2 ? 216 : 218, e->tl_msg, 1, (e->reloj & 8) ? RGB(255,255,255) : rojo);
}

/* menu reducido: solo dentro de una caceria */
/* tienda: id en la bolsa, compras por caza, tope en la mochila y precio (+50%) */
typedef struct { const char *nombre; short id, limite, pila, precio, lote, ic; unsigned int color; unsigned char cat; } Articulo;
#define N_ART 20
#define C_VERDE RGB(95,200,95)
#define C_NARANJA RGB(240,145,50)
#define C_ROJO RGB(225,70,60)
#define C_AMARILLO RGB(245,215,70)
#define C_BLANCO RGB(235,235,235)
static const char *const CAT_NOM[3] = { "CURAS Y COMIDA", "HERRAMIENTAS", "MUNICION" };
static const Articulo ARTICULOS[N_ART] = {
    { "POCION",            8, 15, 10,  99, 1, IC_FRASCO,  C_VERDE,    0 },
    { "PSICOSUERO",       28, 6,  5, 450, 1, IC_FRASCO,  C_NARANJA,  0 },
    { "CARNE CRUDA",      39, 9, 10,  30, 1, IC_BOLA,    C_ROJO,     0 },
    { "FILETE AL PUNTO",  44, 15, 10, 150, 1, IC_BOLA,    C_NARANJA,  0 },
    { "PIEDRA DE AFILAR", 91, 15, 20, 120, 1, IC_PIEDRA,  C_AMARILLO, 1 },
    { "BOLA DE PINTURA",  59, 9, 99,  60, 1, IC_GEMA,    RGB(240,130,170), 1 },
    { "BOMBA TRANQUIL.",  68, 12,  8, 300, 1, IC_BOMBA,   C_ROJO,     1 },
    { "TRAMPA DE CAIDA",  72, 1,  1, 600, 1, IC_TRAMPA,  RGB(200,150,90), 1 },
    { "TRAMPA ELECTRICA", 73, 1,  1, 600, 1, IC_TRAMPA,  C_AMARILLO, 1 },
    { "PICO DE HIERRO",   85, 12,  5, 240, 1, IC_PICO,    RGB(150,175,200), 1 },
    { "MEGA PICO",        86, 12,  5, 600, 1, IC_PICO,    C_AMARILLO, 1 },   /* id 86 sin verificar: comprobar el nombre en la bolsa */
    { "RED DE BICHOS",    88, 12,  5, 120, 1, IC_RED,     C_VERDE,    1 },
    { "MEGA RED",         89, 12,  5, 450, 1, IC_RED,     C_AMARILLO, 1 },   /* id 89 sin verificar */
    { "NORMAL NV2",       95, 3, 60,   6, 10, IC_BALA,   C_BLANCO,   2 },
    { "PERFORANTE NV1",   97, 3, 60,  12, 10, IC_BALA,   C_BLANCO,   2 },
    { "PERDIGON NV1",    100, 3, 60,  12, 10, IC_BALA,   C_BLANCO,   2 },
    { "EXPLOSIVA NV1",   103, 3, 60,  20, 10, IC_BALA,   C_BLANCO,   2 },
    { "GRUPO NV1",       106, 3, 60,  20, 10, IC_BALA,   C_BLANCO,   2 },
    { "LLAMA",           109, 3, 60,  24, 10, IC_BALA,   C_ROJO,     2 },
    { "AGUA",            110, 3, 60,  24, 10, IC_BALA,   RGB(110,190,255), 2 } };

static const int FILAS_CAZA[5] = { 1, 6, 11, N_ART, 3 };

static void menu_caza(Lienzo *l, Estado *e)
{
    static const char *const PEST[5] = { "ESTADO", "PODERES", "AJUSTES", "TIENDA", "CAMARA" };
    static const char *const AJ[11] = { "BARRA", "DANO", "COMBO Y DPS", "POSICION", "AUTO RECOGER",
        "RECOGIDA RAPIDA", "VER VALORES", "GUARDAR CAPTURA", "GUARDAR NORMAL", "EXPLORADOR DE ARCHIVOS", "GRABADORA (REC)" };
    static const char *const HAB[6] = { "FURIA DE SANGRE", "IMPACTO DE SANGRE", "SED", "PACTO",
        "FRENESI", "LUNA CARMESI" };
    static const char *const BOT[2] = { "SELECT TRI", "SELECT CIR" };
    static int antes = -1, quieto = 0, ult = 0, abre = 0;
    const Prog *g = &e->prog[e->gremio];
    int vam = e->gremio == G_VAMPIRO, caz = e->gremio == G_CAZADOR, p = e->pag, c = e->cursor;
    int i, y, onda = e->reloj & 31;

    if (onda > 15) onda = 31 - onda;
    if ((unsigned int)(e->reloj - ult) > 3) { abre = 8; antes = -1; }
    ult = e->reloj;
    if (antes != p * 16 + c) { antes = p * 16 + c; quieto = 0; }
    else if (quieto < 1000) quieto++;
    dy_menu = abre * abre / 2;
    if (abre) abre--;

    rect(l, 100, 34, 280, 204, RGB(200,170,90));
    rect(l, 102, 36, 276, 200, RGB(12,9,9));
    rombo(l, 101, 35, 5, RGB(160,28,22));
    rombo(l, 379, 35, 5, RGB(160,28,22));
    for (i = 0; i < 5; i++) {
        int x = 106 + i * 54;
        rect(l, x, 40, 53, 17, i == p ? RGB(255,190 + onda * 3,90) : RGB(60,48,38));
        rect(l, x + 1, 41, 51, 15, i == p ? RGB(115,28,22) : RGB(26,20,18));
        texto(l, x + 27 - largo(PEST[i]) * 3, 45, PEST[i], 1,
              i == p ? RGB(255,235,170) : RGB(125,115,105));
    }

    if (p == 0) {
        titulo(l, 64, GREMIOS[e->gremio], 2);
        if (!e->gremio) centrado(l, 110, "ELIGE GREMIO EN EL PUEBLO", 1, RGB(215,208,195));
        else {
            int max = xp_para(g->nivel);
            par(l, 112, 84, "NIVEL ", g->nivel, "/21");
            barra(l, 180, 85, 130, 5, g->nivel >= NIVEL_MAX ? 130 : g->xp * 130 / max, 0, 130,
                  RGB(190,120,255), RGB(120,60,200));
            par(l, 320, 84, "PTS ", puntos_libres(g), "");
            par(l, 112, 98, "VIDA +", g->p[0] * 5, "");
            par(l, 240, 98, "AGUANTE +", g->p[1] * 5, "");
            rect(l, 112, 111, 256, 1, RGB(110,76,40));
            texto(l, 112, 117, "ACTIVO AHORA", 1, RGB(255,200,90));
            y = 131;
            if (vam) {
                par(l, 112, y, "SANGRE ", e->sangre, "%"); y += 13;
                if (e->furia) { par(l, 112, y, "FURIA: ", (e->furia + 29) / 30, " S"); y += 13; }
                if (e->impacto) { par(l, 112, y, "IMPACTO ARMADO: ", (e->impacto + 29) / 30, " S"); y += 13; }
                if (e->frenesi) { par(l, 112, y, "FRENESI: +", e->frenesi, "% DANO"); y += 13; }
                texto(l, 112, y, e->sangre >= 100 ? "DANO RECIBIDO X1.5" : "DANO RECIBIDO X2", 1,
                      RGB(255,140,120)); y += 13;
                if (e->sangre >= 100) texto(l, 112, y, "+1 DE VIDA POR SEGUNDO", 1, RGB(120,230,120));
            } else if (caz) {
                if (!e->cargas) par(l, 112, y, "PROVISIONES EN ", (e->espera + 29) / 30, " S");
                else texto(l, 112, y, "PROVISIONES LISTAS", 1, RGB(120,230,120));
            }
        }
    } else if (p == 3) {
        const Articulo *sa = &ARTICULOS[c];
        int top = c < 2 ? 0 : c > N_ART - 3 ? N_ART - 5 : c - 2;
        centrado(l, 61, CAT_NOM[sa->cat], 1, RGB(255,200,90));
        par(l, 330, 61, "", c + 1, "");
        par(l, 348, 61, "/", N_ART, "");
        if (top > 0) { rect(l, 365, 64, 5, 1, RGB(255,200,90)); rect(l, 366, 63, 3, 1, RGB(255,200,90)); }
        if (top + 5 < N_ART) { rect(l, 365, 186, 5, 1, RGB(255,200,90)); rect(l, 366, 187, 3, 1, RGB(255,200,90)); }
        for (i = top; i < top + 5; i++) {
            const Articulo *a = &ARTICULOS[i];
            int sel = i == c, agotado = e->comprado[i] >= a->limite;
            unsigned int col = sel ? RGB(255,255,225) : agotado ? RGB(95,90,88) : RGB(190,180,165);
            y = 68 + (i - top) * 24;
            if (sel) {
                rect(l, 106, y - 2, 268, 24, RGB(130 + onda * 5,70 + onda * 3,30));
                rect(l, 107, y - 1, 266, 22, RGB(80 + onda,26,20));
                rect(l, 106, y - 1, 4, 22, RGB(255,200,70));
            } else rect(l, 112, y + 21, 256, 1, RGB(40,30,24));
            ico(l, 114, y - 1, a->ic, 24, agotado ? tono(a->color, 90) : a->color);
            texto(l, 144, y + 7, a->nombre, 1, col);
            par(l, 262, y + 7, "", e->comprado[i], "/");
            par(l, 262 + (e->comprado[i] > 9 ? 18 : 12), y + 7, "", a->limite, "");
            par(l, 318, y + 7, "", a->precio * a->lote, " Z");
        }
        par(l, 112, 192, "ZENNY ", e->zenny, "");
        par(l, 260, 192, "TIENES ", e->tienes, "");
        if (e->en_pelea)
            centrado(l, 203, "EN COMBATE: TIENDA CERRADA", 1, RGB(255,110,90));
        else if (e->tienda_espera)
            par(l, 190, 203, "ESPERA ", (e->tienda_espera + 29) / 30, " S");
        else if (e->tienda_msg)
            centrado(l, 203, e->tienda_msg, 1, RGB(255,200,90));
        else {
            char t[24], *q = t;
            const char *s = "CIRCULO: COMPRAR ";
            while (*s) *q++ = *s++;
            q = numero(q, sa->lote); *q = 0;
            centrado(l, 203, t, 1, RGB(255,200,90));
        }
    } else if (p == 1 && !vam) {
        centrado(l, 100, caz ? "INSTINTO DEL DEPREDADOR" : e->gremio == G_GUARDIAN ? "MURO DE ACERO" :
                 e->gremio == G_SAMURAI ? "CAMINO DEL BUSHIDO" : "SIN PODERES", 1, RGB(255,215,80));
        if (e->gremio == G_SAMURAI) {
            centrado(l, 118, "SEL TRI SAKURA SEL CIR CONC SEL CUAD CONTRA", 1, RGB(215,208,195));
            for (i = 0; i < 4; i++)
                centrado(l, 136 + i * 14, HAB_SAM[i], 1,
                         nivel_samurai(e) >= 5 * (i + 1) ? RGB(110,230,110) : RGB(120,112,105));
            par(l, 150, 196, "KI ", e->s_ki, "%");
            centrado(l, 210, "AURA: TAJO CONCENTRADO LA SUBE (BLANCA, AMARILLA, ROJA)", 1, RGB(215,208,195));
        }
        if (e->gremio == G_GUARDIAN) {
            centrado(l, 118, "SEL TRI FURIA   SEL CIR BENDIC.", 1, RGB(215,208,195));
            for (i = 0; i < 4; i++)
                centrado(l, 136 + i * 14, HAB_GUA[i], 1,
                         nivel_guardian(e) >= 5 * (i + 1) ? RGB(110,230,110) : RGB(120,112,105));
            par(l, 150, 196, "MEDIDOR ", e->g_med * 100 / G_TOPE, "%");
        }
        if (caz) {
            centrado(l, 118, "SEL TRI DANZA   SEL CIR PROVIS.", 1, RGB(215,208,195));
            for (i = 0; i < 4; i++)
                centrado(l, 136 + i * 14, HAB_CAZ[i], 1,
                         nivel_cazador(e) >= 5 * (i + 1) ? RGB(110,230,110) : RGB(120,112,105));
            centrado(l, 196, "SELECT CUADRADO: ULTIMA RESERVA", 1, RGB(255,200,90));
        }
    } else if (p == 4) {
        static const char *const CN[3] = { "CAMARA", "DISTANCIA", "GIRAR" };
        static const char *const CM2[2] = { "NORMAL", "1RA PERSONA" };
        static const char *const CD2[5] = { "NORMAL", "X0.5", "X1.5", "X2", "X3" };
        for (i = 0; i < 3; i++) {
            int sel = i == c;
            unsigned int col = sel ? RGB(255,255,225) : RGB(180,170,155);
            const char *t = i == 0 ? CM2[e->mod[5] & 1] : i == 1 ? CD2[e->mod[6] % 5] : "< 45 >";
            y = 70 + i * 20;
            if (sel) {
                rect(l, 106, y - 5, 268, 16, RGB(130 + onda * 5,70 + onda * 3,30));
                rect(l, 107, y - 4, 266, 14, RGB(66 + onda,28,20));
                rect(l, 106, y - 4, 4, 14, RGB(255,200,70));
            }
            texto(l, 116, y, CN[i], 1, col);
            texto(l, 368 - largo(t) * 6, y, t, 1, col);
        }
        centrado(l, 150, "IZQ DER: CAMBIAR", 1, RGB(215,208,195));
        centrado(l, 170, "EXPERIMENTAL. EL D-PAD TAMBIEN MUEVE LA CAMARA", 1, RGB(255,200,90));
    } else {
        int paso = p == 1 ? 18 : p == 2 ? 13 : 17;
        for (i = 0; i < FILAS_CAZA[p]; i++) {
            int sel = i == c, apagada = p == 1 && i >= 2 && nivel_vampiro(e) < 5 * (i - 1);
            unsigned int col = sel ? RGB(255,255,225) : apagada ? RGB(85,80,78) : RGB(180,170,155);
            y = 66 + i * paso;
            if (sel) {
                rect(l, 106, y - 5, 268, 16, RGB(130 + onda * 5,70 + onda * 3,30));
                rect(l, 107, y - 4, 266, 14, RGB(66 + onda,28,20));
                rect(l, 106, y - 4, 4, 14, RGB(255,200,70));
            }
            texto(l, 116, y, p == 1 ? HAB[i] : AJ[i], 1, col);
            if (p == 1) {
                if (i < 2) texto(l, 368 - largo(BOT[i]) * 6, y, BOT[i], 1,
                                 e->sangre >= 100 ? RGB(120,230,120) : RGB(255,160,110));
                else if (!apagada) texto(l, 332, y, "ACTIVA", 1, RGB(110,230,110));
                else par(l, 320, y, "NIVEL ", 5 * (i - 1), "");
            } else {
                int v = i == 0 ? e->ver_barra : i == 1 ? e->ver_dano : i == 2 ? e->ver_combo :
                        i == 4 ? e->recoger : i == 5 ? e->rapida : e->ver_valores;
                const char *t = i == 3 ? (e->abajo ? "BAJA" : "ALTA") : i >= 7 ? "CIRCULO" :
                                v ? "SI" : "NO";
                texto(l, 368 - largo(t) * 6, y, t, 1, col);
            }
        }
        if (p == 1) {
            centrado(l, 182, "BARRA LLENA: ELIGE FURIA O IMPACTO", 1, RGB(255,150,130));
            if (quieto > 45) cartel(l, 66 + c * paso, quieto - 45, AY_POD[c]);
        } else if (p == 2 && quieto > 45 && c >= 4 && c < 6)
            cartel(l, 66 + c * paso, quieto - 45, AY_CAZA[c - 4]);
    }
    centrado(l, 214, "L R: PESTANA", 1, RGB(160,150,135));
    centrado(l, 225, "SELECT Y ARRIBA: CERRAR", 1, RGB(120,112,102));
    dy_menu = 0;
}

static void aviso_nivel(Lienzo *l, Estado *e)
{
    int y = 196;
    rect(l, 109, y - 1, 262, 40, RGB(200,170,90));
    rect(l, 110, y, 260, 38, RGB(20,10,16));
    icono(l, 118, y + 11, I_ESCUDO, 2, RGB(255,200,70));
    icono(l, 346, y + 11, I_ESCUDO, 2, RGB(255,200,70));
    titulo(l, y + 5, "SUBES DE NIVEL!", 2);
    par(l, 171, y + 26, "NIVEL ", e->prog[e->gremio].nivel, "  PUNTOS NUEVOS!");
}

static void dibujar(Lienzo *l, Estado *e)
{
    int i;

    if (e->resumen > 0) { resumen(l, e); return; }
    if (e->hp <= 0) return;
    if (e->furia && e->luna) {
        int paso = (15 + e->prog[G_VAMPIRO].p[P_DURACION]) * 30 - e->furia;
        if (paso < 75) luna_carmesi(l, e, paso);          /* solo la entrada */
        else texto(l, 114, 110, "LUNA CARMESI", 1, RGB(255,70,60));
    }
    if (e->impacto > 0) {                     /* sobrecarga: rayos junto a la barra */
        int y = 48;
        for (i = 0; i < 10; i++) {
            int x = 220 + i * 10 + (e->reloj * 3 + i * 7) % 9;
            rect(l, x, y - 3 + (e->reloj + i) % 4, 2, 4, RGB(255,230,230));
            rect(l, x + 2, y + 3 + (e->reloj + i * 3) % 4, 2, 3, RGB(255,60,60));
        }
        centrado(l, 122, "SOBRECARGA!", (e->reloj & 8) ? 2 : 1, RGB(255,80,70));
    }
    if (e->golpe_sangre > 0) {                /* estallido */
        int paso = 45 - e->golpe_sangre, k;
        char t[16];
        if (paso < 14)
            for (k = 0; k < 24; k++) {        /* esquirlas en 8 direcciones */
                static const signed char D[8][2] = { {10,0},{7,7},{0,10},{-7,7},{-10,0},{-7,-7},{0,-10},{7,-7} };
                int r = paso * (2 + k / 8);
                rect(l, 240 + D[k % 8][0] * r / 2, 136 + D[k % 8][1] * r / 3, 7 - k / 8 * 2,
                     7 - k / 8 * 2, k < 8 ? RGB(255,220,200) : RGB(235,25,40));
            }
        numero(t, e->golpe_dmg);
        centrado(l, 112, t, 5, RGB(255,70,50));
        centrado(l, 152, "IMPACTO DE SANGRE", 2, RGB(255,200,180));
    }
    if (e->ver_barra) panel_jefe(l, e);
    if (e->ver_combo && e->golpes_n)
        par(l, 218, e->abajo ? 232 : 206, "DPS ", e->dps, "");

    if (e->aviso) centrado(l, 92, e->aviso, 2, RGB(255,215,80));
}

/* barra de carga de la Espada grande: vertical, lateral derecho, con cualquier clase */
static void barra_carga(Lienzo *l, Estado *e)
{
    int i, x = 448, y0 = 122, c = e->carga, pico = e->carga_pico;
    if (e->fauces_on && c >= 3) c = 5;
    int lleno = c >= 5, vivo = c >= 3 || (pico >= 4 && c >= 1);
    char t[16], *q;
    if (e->mae_arma != 0 || !e->en_caza) return;
    if (e->fauces > 0 || e->fauces_on) {             /* Fauces: 3 golpes cargados la llenan */
        for (i = 0; i < 3; i++)
            rombo(l, x + 6 + i * 8, 70, 3, e->fauces_on ? ((e->reloj & 4) ? RGB(255,230,120) : RGB(255,60,40)) :
                  i < e->fauces ? RGB(255,70,40) : RGB(60,24,20));
        if (e->fauces_on) texto(l, x - 4, 78, "FAUCES", 1, (e->reloj & 4) ? RGB(255,230,120) : RGB(255,70,50));
        else if (e->fauces >= 3) texto(l, x - 8, 78, "SEL+DER", 1, (e->reloj & 8) ? RGB(255,230,120) : RGB(215,150,110));
    }
    if (!vivo && e->carga_bono <= 0) return;
    if (vivo) {
        int sub = e->reloj & 4;
        rect(l, x - 8, y0 - 14, 38, 134, RGB(10,4,4));
        rect(l, x - 8, y0 - 14, 38, 1, lleno ? RGB(255,90,50) : RGB(150,50,25));
        rect(l, x - 8, y0 + 119, 38, 1, lleno ? RGB(255,90,50) : RGB(150,50,25));
        texto(l, x - 4, y0 - 10, "CARGA", 1, lleno && sub ? RGB(255,230,160) : RGB(215,165,120));
        for (i = 0; i < 5; i++) {                     /* de abajo hacia arriba */
            int on = i + 1 <= c, sy = y0 + (4 - i) * 22;
            unsigned int col = i < 2 ? RGB(235,150,40) : i == 2 ? RGB(240,110,30) : i == 3 ? RGB(235,60,30) : RGB(255,35,35);
            if (i >= 3 && on && sub) col = RGB(255,210,120);
            rect(l, x + 6, sy, 18, 20, RGB(45,16,12));
            if (on) rect(l, x + 7, sy + 1, 16, 18, col);
        }
        if (lleno) {                                  /* tiempo para soltar en el nivel 5 (1 s) */
            int rest = 60 - e->carga_t5; if (rest < 0) rest = 0;
            rect(l, x - 4, y0, 6, 108, RGB(45,16,12));
            rect(l, x - 3, y0 + 108 - rest * 108 / 60, 4, rest * 108 / 60, rest < 20 ? RGB(255,60,50) : RGB(255,215,80));
            if (sub) texto(l, x - 5, y0 + 123, "YA!", 1, RGB(255,230,120));
        } else if (c >= 4) {
            texto(l, x - 2, y0 + 123, "+12%", 1, RGB(255,230,120));
        }
        if (lleno) { q = t; *q++ = '+'; q = numero(q, 25); *q++ = '%'; *q = 0; texto(l, x - 2, y0 + 112, t, 1, RGB(255,230,120)); }
    }
    if (e->carga_bono > 0) centrado(l, 150, "CARGA MAXIMA!", 2, (e->reloj & 4) ? RGB(255,230,150) : RGB(255,90,60));
}

/* Furibundo: rango de furia D..S, barra de racha, Impetu y habilidades en una franja sobre la barra del monstruo */
static void barra_impetu(Lienzo *l, Estado *e)
{
    int f, g;
    if (e->flash > 9) rect(l, 0, 0, 480, 272, RGB(255,255,255));
    if (!e->en_caza || e->gremio != G_FURIBUNDO || e->bz <= 0) return;
    f = 2 + (100 - e->bz_pct) / 25; g = (e->reloj & 4) ? RGB(255,60,40) : RGB(170,20,20);
    rect(l, 0, 0, 480, f, g); rect(l, 0, 272 - f, 480, f, g);
    rect(l, 0, 0, f, 272, g); rect(l, 480 - f, 0, f, 272, g);
    if (e->bz > 420) centrado(l, 120, "FRENESI!", 3, (e->reloj & 2) ? RGB(255,230,150) : RGB(255,60,40));
}

/* furia, numeros de dano y combo: funcionan con cualquier monstruo */
static void globales(Lienzo *l, Estado *e)
{
    char t[32];
    int i;
    barra_carga(l, e);
    barra_impetu(l, e);
    if (e->en_caza && (e->caz_lv || e->ven_lv)) {
        char t[40], *q = t;
        const char *s = e->caz_lv ? "CAZERIA " : "";
        while (*s) *q++ = *s++;
        if (e->caz_lv) q = numero(q, e->caz_lv);
        if (e->ven_lv) { if (e->caz_lv) { *q++ = ' '; *q++ = ' '; } s = "VENGANZA "; while (*s) *q++ = *s++; q = numero(q, e->ven_lv); }
        *q = 0;
        centrado(l, 50, t, 1, e->ven_lv ? RGB(255,90,70) : RGB(255,200,110));
    }
    selector_objetivo(l, e);
    if (e->gremio == G_LUCKY && e->l_anim > 0) {           /* tragaperras de inicio de caza */
        int t = 150 - e->l_anim, k;
        int x0 = 110, y0 = 58;
        rect(l, x0 - 2, y0 - 2, 264, 128, RGB(200,170,90));
        rect(l, x0, y0, 260, 124, RGB(14,8,10));
        centrado(l, y0 + 4, "7  L U C K Y  7", 1, (e->reloj & 4) ? RGB(255,225,90) : RGB(255,160,60));
        for (k = 0; k < 4; k++) {
            int stop = 40 + k * 20, fin = t >= stop;
            const char *s = fin ? LK_NOM[e->l_hab[k] & 7] : LK_NOM[(e->reloj / 2 + k * 3) & 7];
            rect(l, x0 + 8 + k * 62, y0 + 20, 58, 20, fin ? RGB(60,44,16) : RGB(30,24,28));
            if (fin && t < stop + 6) rect(l, x0 + 8 + k * 62, y0 + 20, 58, 20, RGB(255,240,160));
            texto(l, x0 + 37 + k * 62 - largo(s) * 3, y0 + 26, s, 1, fin ? RGB(120,240,120) : RGB(140,130,120));
        }
        for (k = 0; k < 3; k++) {
            int stop = 110 + k * 15, fin = t >= stop;
            char tx[24], *q = tx;
            int v = fin ? e->l_av[k] : ((e->reloj * 7 + k * 31) % 181) - 90;
            const char *s = fin ? LK_ATN[e->l_at[k] % 5] : LK_ATN[(e->reloj / 2 + k) % 5];
            while (*s) *q++ = *s++;
            *q++ = ' ';
            *q++ = v >= 0 ? '+' : '-';
            q = numero(q, v < 0 ? -v : v); *q++ = '%'; *q = 0;
            rect(l, x0 + 8 + k * 84, y0 + 48, 80, 20, fin ? RGB(40,34,16) : RGB(30,24,28));
            texto(l, x0 + 48 + k * 84 - largo(tx) * 3, y0 + 54, tx, 1,
                  !fin ? RGB(140,130,120) : v >= 0 ? RGB(120,240,120) : RGB(255,110,100));
        }
        if (t >= 140) {
            int n = 0;
            for (k = 0; k < 2; k++) if (e->l_bm[k]) {
                const char *s = LK_BMN[e->l_bm[k] % 7];
                centrado(l, y0 + 78 + n * 14, s, 1, e->l_bm[k] <= 2 ? RGB(255,225,90) : RGB(255,90,90));
                n++;
            }
            if (!n) centrado(l, y0 + 78, "SIN BENDICIONES NI MALDICIONES", 1, RGB(150,145,140));
        }
    }
    if (e->gremio == G_LUCKY && e->l_jack > 0 && (e->reloj & 4)) centrado(l, 90, "7 7 7", 2, RGB(255,220,60));
    if (e->furia) efectos_furia(l, e);
    if (e->gremio == G_GUARDIAN) efectos_guardian(l, e);
    if (e->gremio == G_SAMURAI) efectos_samurai(l, e);
    if (e->gremio == G_ASESINO && e->a_humo > 0) {         /* humo y tronco: el cuerpo se sustituye */
        static const signed char G[8][2] = { {0,-1},{7,-7},{10,0},{7,7},{0,10},{-7,7},{-10,0},{-7,-7} };
        int g = 24 - e->a_humo;
        for (i = 0; i < 8; i++) {
            int r = 2 + g / 3;
            disco(l, 240 + G[i][0] * (2 + g / 2), 150 + G[i][1] * (2 + g / 2), r, e->a_humo > 10 ? RGB(205,205,215) : RGB(140,140,150));
        }
    }
    if (e->gremio == G_ASESINO && e->a_bomba > 0) {         /* mini bomba con la mecha encendida */
        int ch = (e->reloj / 2) & 1;
        disco(l, 240, 158, 7, RGB(18,18,24));
        disco(l, 238, 156, 2, RGB(70,70,84));
        rect(l, 238, 148, 4, 3, RGB(120,86,50));
        rect(l, 240 + ch, 144, 3, 3, ch ? RGB(255,230,90) : RGB(255,130,40));
    }
    if (e->gremio == G_ASESINO && e->a_expl > 0) {          /* explosion */
        int g = 12 - e->a_expl;
        disco(l, 240, 156, 8 + g * 3, e->a_expl > 6 ? RGB(255,240,160) : RGB(255,150,50));
        disco(l, 240, 156, 4 + g * 2, e->a_expl > 6 ? RGB(255,255,255) : RGB(255,210,90));
    }
    if (e->gremio == G_CAZADOR) {
        if (e->nv_racha == 3 || e->danza)                 /* estelas verdes */
            for (i = 0; i < 10; i++) {
                int y = 60 + (i * 37) % 180, x = (e->reloj * (6 + i % 3) + i * 53) % 90;
                rect(l, x, y, 14, 1, RGB(130,240,90));
                rect(l, 466 - x, y + 11, 14, 1, RGB(130,240,90));
            }
        if (e->subio_racha > 12)
            for (i = 0; i < 12; i++)
                rect(l, 220 + i * 9, 14 + (i * 5 + e->reloj) % 28, 2, 2, RGB(255,255,200));
        if (e->roto)                                      /* cristal roto */
            for (i = 0; i < 14; i++)
                rect(l, 220 + (i * 29) % 110 + (i % 3 - 1) * (24 - e->roto),
                     28 + (24 - e->roto) * (1 + i % 3), 4, 2 + i % 3, RGB(190,230,190));
        if (e->danza) par(l, 220, 62, "TAJOS ", e->acumulado, "");
        if (e->estallido) {                               /* X de tajos */
            int k = 45 - e->estallido, largo_x = k < 10 ? k * 8 : 80;
            char s[16];
            if (e->estallido > 15)
                for (i = -largo_x; i <= largo_x; i += 4) {
                    rect(l, 240 + i, 120 + i / 2, 5, 3, RGB(210,255,170));
                    rect(l, 240 - i, 120 + i / 2, 5, 3, RGB(130,230,90));
                }
            numero(s, e->golpe_caz);
            centrado(l, 108, s, 4, RGB(230,255,180));
        }
        if (e->presa_debil) {                             /* marca sobre la barra del jefe */
            int y = e->abajo ? 214 : 182;
            rect(l, 232, y, 17, 1, RGB(255,90,60));
            rect(l, 240, y - 8, 1, 17, RGB(255,90,60));
            texto(l, 254, y - 3, "PRESA DEBIL", 1, (e->reloj & 8) ? RGB(255,255,255) : RGB(255,140,90));
        }
    }
    if (e->gremio == G_VAMPIRO) {
        int y = 74;
        if (e->frenesi) par(l, 114, y, "FRENESI MAS ", e->frenesi, "/100");
        if (e->pacto > 0) {                    /* sangre que vuela a la barra */
            for (i = 0; i < 8; i++)
                rect(l, 240 + (270 - 240) * (30 - e->pacto) / 30 + (i * 13) % 31 - 15,
                     170 - 141 * (30 - e->pacto) / 30 + (i * 7) % 19, 4, 4, RGB(230,25,40));
        }
    }
    if (e->cura_t > 0) {                      /* vida robada, sube flotando */
        char c[16], *p = c;
        const char *s = "VIDA ";
        while (*s) *p++ = *s++;
        numero(p, e->cura);
        texto(l, 112, 130 - (40 - e->cura_t) / 2, c, 2, RGB(120,255,120));
    }
    if (e->ver_dano)
        for (i = 0; i < 6; i++) {
            Golpe *g = &e->golpes[i];
            if (g->vida <= 0) continue;
            numero(t, g->dmg);
            texto(l, 130 + i * 34, 70 + g->vida, t, g->tam == 1 ? 1 : 2,
                  g->tam == 3 ? RGB(255,80,60) : g->tam == 2 ? RGB(255,205,60) : RGB(255,255,255));
        }

    if (e->ver_combo && e->combo >= 2) {
            const char *r = e->combo >= 12 ? "S" : e->combo >= 8 ? "A" : e->combo >= 5 ? "B" :
                            e->combo >= 3 ? "C" : "D";
            texto(l, 345, 72, r, 4, RGB(255,150,60));
            par(l, 345, 104, "X", e->combo, "");
    }
}
