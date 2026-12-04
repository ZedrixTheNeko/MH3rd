#include <pspkernel.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include "hud.h"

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
static unsigned int monstruo = 0;
static int ver_hud = 1, recoger = 1, suma = 0, record = 0, golpes = 0, msg_t = 0;
static const char *msg = 0;

static int n_ctrl = 0, n_disp = 0, cuadros = 0;

/* diagnostico: anota el estado en un archivo de texto */
static void anotar(const char *clave, unsigned int v)
{
    char t[48], *p = t;
    int i, f = sceIoOpen("ms0:/PSP/PLUGINS/mhp3hud/log.txt",
                         PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777);
    if (f < 0) return;
    while (*clave) *p++ = *clave++;
    *p++ = '=';
    for (i = 28; i >= 0; i -= 4) *p++ = "0123456789ABCDEF"[(v >> i) & 15];
    *p++ = '\n';
    sceIoWrite(f, t, p - t);
    sceIoClose(f);
}

static int valido(unsigned int a) { return a >= 0x08800000 && a < 0x0BFFF000 && !(a & 3); }
static int leer16(unsigned int a) { return *(volatile short *)a; }

static int es_grande(unsigned int m) { return valido(m) && leer16(m + 0x288) > 400; }

static unsigned int buscar_monstruo(void)
{
    volatile unsigned int *t = (volatile unsigned int *)TABLA_MONSTRUOS;
    int i;
    if (LOCK_ACTIVO == 1 && LOCK_INDICE < 6 && es_grande(t[LOCK_INDICE])) return t[LOCK_INDICE];
    for (i = 0; i < 6; i++)
        if (es_grande(t[i]) && leer16(t[i] + 0x246) > 0) return t[i];
    if (valido(monstruo)) /* conserva el abatido */
        for (i = 0; i < 6; i++) if (t[i] == monstruo) return monstruo;
    return 0;
}

static const char *nombre_de(unsigned int m)
{
    unsigned int id = *(volatile unsigned char *)(m + 0x62);
    unsigned int off = *(volatile unsigned int *)(TABLA_NOMBRES + (id + 0x17E) * 4 + 4);
    if (off == 0 || off >= 0x100000) return "MONSTRUO";
    return (const char *)(TABLA_NOMBRES + off);
}

static void actualizar(void)
{
    static int n = 0;
    unsigned int m = buscar_monstruo();
    int hp, i, dmg;

    if (!m) { monstruo = 0; return; }
    hp = leer16(m + 0x246);
    if (hp < 0) hp = 0;

    if (m != monstruo) {
        monstruo = m;
        est.hp = est.rastro = hp;
        est.st_max = 1;
        est.aviso_t = suma = record = golpes = 0;
        for (i = 0; i < 6; i++) est.golpes[i].vida = 0;
    }
    est.nombre = nombre_de(m);
    est.max = leer16(m + 0x288);
    est.st = leer16(m + 0xBC2);
    if (est.st > est.st_max) est.st_max = est.st;

    dmg = est.hp - hp;
    est.hp = hp;
    if (dmg > 0) {
        Golpe *g = &est.golpes[n];
        int prom = golpes ? suma / golpes : dmg;
        n = (n + 1) % 6;
        g->dmg = dmg;
        g->vida = 60;
        g->tam = dmg * 4 < prom * 3 ? 1 : dmg * 4 > prom * 5 ? 3 : 2;
        if (golpes >= 5 && dmg > record) est.aviso_t = 45;
        if (dmg > record) record = dmg;
        suma += dmg;
        golpes++;
    }
    for (i = 0; i < 6; i++) if (est.golpes[i].vida > 0) est.golpes[i].vida--;
    if (est.rastro > hp) est.rastro -= 1 + (est.rastro - hp) / 20;
    if (est.rastro < hp) est.rastro = hp;

    est.aviso = 0;
    if (hp == 0) est.aviso = "PRESA ABATIDA";
    else if (est.aviso_t > 0) { est.aviso = "BRUTAL!"; est.aviso_t--; }
    else if (hp * 5 < est.max) est.aviso = "FURIA!";
    else if (est.st == 0) est.aviso = "CANSADO!";
}

static int hook_frame(void *top, int ancho, int formato, int sync)
{
    if (top && ancho >= 480) {
        Lienzo l;
        l.base = (void *)((unsigned int)top | 0x40000000); /* sin cache */
        l.ancho = ancho;
        l.formato = formato;
        l.w = ancho >= 960 ? 960 : 480;
        l.h = ancho >= 960 ? 544 : 272;
        actualizar();
        if (++cuadros == 600) {
            anotar("top", (unsigned int)top);
            anotar("ancho", ancho);
            anotar("formato", formato);
            anotar("monstruo", monstruo);
        }
        texto(&l, 8, 8, "MHP3HUD", 2, RGB(255,255,0));
        if (ver_hud && monstruo) dibujar(&l, &est);
        if (msg_t > 0) { texto(&l, 8, 255, msg, 1, RGB(255,255,255)); msg_t--; }
    }
    return sceDisplaySetFrameBuf(top, ancho, formato, sync);
}

/* SELECT+ARRIBA: interfaz. SELECT+ABAJO: auto-recoger. */
static void botones(SceCtrlData *pad, int num)
{
    static unsigned int antes = 0, inicio = 0;
    static int pulsado = 0;
    int i;

    for (i = 0; i < num; i++) {
        unsigned int b = pad[i].Buttons;
        unsigned int nuevo = b & ~antes;
        antes = b;
        if (b & PSP_CTRL_SELECT) {
            if (nuevo & PSP_CTRL_UP) { ver_hud = !ver_hud; msg = ver_hud ? "HUD ON" : "HUD OFF"; msg_t = 60; }
            if (nuevo & PSP_CTRL_DOWN) { recoger = !recoger; msg = recoger ? "RECOGER ON" : "RECOGER OFF"; msg_t = 60; }
        }
        if (!recoger || !(b & PSP_CTRL_CIRCLE)) { pulsado = 0; continue; }
        if (!pulsado) { pulsado = 1; inicio = pad[i].TimeStamp; }
        unsigned int t = pad[i].TimeStamp - inicio;
        if (t > 400000 && (((t - 400000) / 100000) & 1) == 0)
            pad[i].Buttons &= ~PSP_CTRL_CIRCLE;
    }
}

static int hook_peek(SceCtrlData *pad, int count)
{
    int r = sceCtrlPeekBufferPositive(pad, count);
    if (r > 0) botones(pad, r);
    return r;
}

static int hook_read(SceCtrlData *pad, int count)
{
    int r = sceCtrlReadBufferPositive(pad, count);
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
        int ctrl, disp;

        if (!en_ram((unsigned int)im->nombre) || im->len < 5 || im->len > 7) continue;
        ctrl = igual(im->nombre, "sceCtrl");
        disp = igual(im->nombre, "sceDisplay");
        if (!ctrl && !disp) continue;
        if (!en_ram((unsigned int)im->nids) || !en_ram((unsigned int)im->stubs)) continue;
        if (im->funcs > 64) continue;

        for (i = 0; i < im->funcs; i++) {
            unsigned int *stub = im->stubs + i * 2;
            if (stub == (unsigned int *)sceCtrlPeekBufferPositive ||
                stub == (unsigned int *)sceCtrlReadBufferPositive ||
                stub == (unsigned int *)sceDisplaySetFrameBuf) continue;
            if (ctrl && im->nids[i] == NID_PEEK) { redirigir(stub, hook_peek); n_ctrl++; }
            if (ctrl && im->nids[i] == NID_READ) { redirigir(stub, hook_read); n_ctrl++; }
            if (disp && im->nids[i] == NID_FRAME) { redirigir(stub, hook_frame); n_disp++; }
        }
    }
}

/* reintenta durante 30 s por si el juego carga sus modulos despues */
static int hilo(SceSize args, void *argp)
{
    int i;
    for (i = 0; i < 30; i++) {
        n_ctrl = n_disp = 0;
        instalar();
        if (i == 0 || i == 29) {
            anotar("intento", i);
            anotar("botones", n_ctrl);
            anotar("pantalla", n_disp);
            anotar("cuadros", cuadros);
        }
        sceKernelDelayThread(1000000);
    }
    return 0;
}

int module_start(SceSize args, void *argp)
{
    int id;
    anotar("inicio", 2);
    instalar();
    id = sceKernelCreateThread("mhp3hud", hilo, 0x18, 0x2000, 0, 0);
    if (id >= 0) sceKernelStartThread(id, 0, 0);
    return 0;
}
