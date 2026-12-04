#include <pspkernel.h>
#include <pspctrl.h>

/* Auto-recoger: manten circulo. SELECT+ABAJO lo activa o desactiva. */
PSP_MODULE_INFO("MHP3HUD", PSP_MODULE_USER, 1, 0);

#define NID_PEEK 0x3A622550
#define NID_READ 0x1F803938

static int recoger = 1;

static void botones(SceCtrlData *pad, int num)
{
    static unsigned int antes = 0, inicio = 0;
    static int pulsado = 0;
    int i;

    for (i = 0; i < num; i++) {
        unsigned int b = pad[i].Buttons;
        unsigned int nuevo = b & ~antes;
        antes = b;
        if ((b & PSP_CTRL_SELECT) && (nuevo & PSP_CTRL_DOWN)) recoger = !recoger;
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

        if (!en_ram((unsigned int)im->nombre) || im->len < 5 || im->len > 7) continue;
        if (!igual(im->nombre, "sceCtrl")) continue;
        if (!en_ram((unsigned int)im->nids) || !en_ram((unsigned int)im->stubs)) continue;
        if (im->funcs > 64) continue;

        for (i = 0; i < im->funcs; i++) {
            unsigned int *stub = im->stubs + i * 2;
            if (stub == (unsigned int *)sceCtrlPeekBufferPositive ||
                stub == (unsigned int *)sceCtrlReadBufferPositive) continue;
            if (im->nids[i] == NID_PEEK) redirigir(stub, hook_peek);
            if (im->nids[i] == NID_READ) redirigir(stub, hook_read);
        }
    }
}

int module_start(SceSize args, void *argp)
{
    instalar();
    return 0;
}
