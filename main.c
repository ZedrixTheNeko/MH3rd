#include <pspkernel.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <pspge.h>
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

static int hook_frame(void *top, int ancho, int formato, int sync)
{
    if (top) {
        Lienzo l;
        n_vert = 0;
        actualizar();
        if (ver_hud && monstruo) dibujar(&l, &est);
        if (msg_t > 0) { texto(&l, 8, 255, msg, 1, RGB(255,255,255)); msg_t--; }
        if (n_vert) enviar((unsigned int)top, ancho, formato);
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
        if (t > 250000 && (((t - 250000) / 70000) & 1) == 0)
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
            if (ctrl && im->nids[i] == NID_PEEK) redirigir(stub, hook_peek);
            if (ctrl && im->nids[i] == NID_READ) redirigir(stub, hook_read);
            if (disp && im->nids[i] == NID_FRAME) redirigir(stub, hook_frame);
        }
    }
}

int module_start(SceSize args, void *argp)
{
    instalar();
    return 0;
}
