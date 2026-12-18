/* Reemplazo de archivos SIN limite de tamano (el "File Replacer" de mhp3reload, de Kurogami2134).
   El juego pregunta el tamano del archivo en 0x08864EE8 y lo lee en bloques; el parche responde con el tamano
   real de ms0:/P3RDHDML/FILES/<ID en hex, 4 cifras> (archivo plano, sin cifrar) y lo lee directamente.
   - Si el juego ya trae ese cargador (ISO parcheada con P3rd ML) se usa tal cual.
   - Si no, el plugin instala el mismo codigo (en su propia memoria) y los 6 parches.
   Los mods de mods/ y del Taller que no caben en el hueco del original se copian aqui automaticamente. */
#ifndef REEMPLAZO_H
#define REEMPLAZO_H
#include "reemplazo_blob.inc"
#define FR_DIR "ms0:/P3RDHDML/FILES/"
#define FR_LISTA RUTA "datos/" "fr_lista.bin"
#define FR_REG 0x083B5600u            /* registro de mods de P3rd ML: pares (id, direccion) */
static int fr_estado = 0;             /* 0 sin mirar, 1 ya estaba, 2 instalado por el plugin, -1 no compatible */
static unsigned int fr_t0 = 0, fr_tchk = 0;
static unsigned char fr_buf[1024] __attribute__((aligned(64)));
static unsigned short fr_lista[64];
static int fr_nlista = 0;

static void fr_poke(unsigned int dir, unsigned int val)
{
    volatile unsigned int *p = (volatile unsigned int *)dir;
    *p = val;
    sceKernelDcacheWritebackInvalidateRange((void *)dir, 4);
    sceKernelIcacheInvalidateRange((void *)dir, 4);
}

static void fr_instalar(void)
{
    unsigned int p = 4, base = (unsigned int)fr_buf;
    int i;
    unsigned int hooks[8][3]; int nh = 0;
    unsigned int pat[4][2]; unsigned char *pd[4]; int np = 0;
    while (p + 4 <= sizeof(FR_BLOB)) {
        int t = *(const int *)(FR_BLOB + p);
        p += 4;
        if (t == -1) break;
        if (t == 1) {
            unsigned int sz = (*(const unsigned int *)(FR_BLOB + p)) & 0x7fffffffu;
            if (sz > sizeof(fr_buf)) { fr_estado = -1; return; }
            for (i = 0; i < (int)sz; i++) fr_buf[i] = FR_BLOB[p + 8 + i];
            p += 8 + sz;
        } else if (t == 2) {
            if (nh >= 8) { fr_estado = -1; return; }
            hooks[nh][0] = *(const unsigned int *)(FR_BLOB + p);
            hooks[nh][1] = (unsigned int)(int)*(const short *)(FR_BLOB + p + 4);
            hooks[nh][2] = ((unsigned int)FR_BLOB[p + 6] << 8) | FR_BLOB[p + 7];      /* operacion, relleno de nops */
            nh++; p += 8;
        } else if (t == 0) {
            unsigned int sz = (*(const unsigned int *)(FR_BLOB + p + 4)) & 0x7fffffffu;
            if (np >= 4 || sz != 4) { fr_estado = -1; return; }
            pat[np][0] = *(const unsigned int *)(FR_BLOB + p);
            pat[np][1] = *(const unsigned int *)(FR_BLOB + p + 8);
            np++; p += 8 + sz;
        } else { fr_estado = -1; return; }
    }
    sceKernelDcacheWritebackInvalidateRange((void *)fr_buf, sizeof(fr_buf));
    sceKernelIcacheInvalidateRange((void *)fr_buf, sizeof(fr_buf));
    (void)pd;
    for (i = 0; i < np; i++) fr_poke(pat[i][0], pat[i][1]);
    for (i = 0; i < nh; i++) {
        unsigned int op = hooks[i][2] >> 8, nops = hooks[i][2] & 255, k;
        fr_poke(hooks[i][0], (((base + hooks[i][1]) >> 2)) | (op << 24));
        for (k = 1; k <= nops; k++) fr_poke(hooks[i][0] + 4 * k, 0);
    }
    fr_estado = 2;
    msg = "REEMPLAZO DE ARCHIVOS OK"; msg_t = 150;
}

/* se llama a menudo; mira cada medio segundo y solo hace algo una vez */
static void fr_vigilar(void)
{
    unsigned int ya = sceKernelGetSystemTimeLow();
    volatile unsigned int *r = (volatile unsigned int *)FR_REG;
    volatile unsigned int *s = (volatile unsigned int *)0x08864EE8u;
    int i;
    if (fr_estado != 0) return;
    if (!fr_t0) { fr_t0 = ya; return; }
    if (ya - fr_t0 < 6000000u) return;                 /* deja que el juego (y P3rd ML si esta) arranquen */
    if (ya - fr_tchk < 500000u) return;
    fr_tchk = ya;
    for (i = 0; i < 32 && r[i * 2]; i++) if (r[i * 2] == 0x50524C46u) { fr_estado = 1; return; }       /* 'FLRP' */
    if (s[0] == 0x00051080u && s[1] == 0x00441021u) fr_instalar();                                      /* originales del HD v1.00 */
    else if ((s[0] >> 26) == 2) fr_estado = 1;          /* ya hay un salto (otro cargador): lo usamos */
    else fr_estado = -1;
}

static void fr_hex(char *d, unsigned int v)
{
    int k;
    for (k = 3; k >= 0; k--) { unsigned int c = v & 15; d[k] = (char)(c < 10 ? '0' + c : 'A' + c - 10); v >>= 4; }
    d[4] = 0;
}

static void fr_guarda_lista(void)
{
    int f = sceIoOpen(FR_LISTA, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f < 0) return;
    sceIoWrite(f, fr_lista, fr_nlista * 2);
    sceIoClose(f);
}

/* borra lo que copiamos la vez anterior (asi un mod apagado deja de reemplazar) */
static void fr_limpiar(void)
{
    int f, i;
    if (fr_estado <= 0) return;
    if (!fr_nlista) {
        f = sceIoOpen(FR_LISTA, PSP_O_RDONLY, 0777);
        if (f >= 0) { int n = sceIoRead(f, fr_lista, sizeof(fr_lista)); fr_nlista = n > 0 ? n / 2 : 0; sceIoClose(f); }
    }
    for (i = 0; i < fr_nlista; i++) {
        char nom[40]; int k = 0;
        while (FR_DIR[k]) { nom[k] = FR_DIR[k]; k++; }
        fr_hex(nom + k, fr_lista[i]);
        sceIoRemove(nom);
    }
    if (fr_nlista) { fr_nlista = 0; fr_guarda_lista(); }
}

/* copia un mod demasiado grande a FILES/<ID>; n = numero de archivo en DATA.BIN (ID = n-1). 1 si ha ido bien */
static int fr_copiar(const char *origen, int n)
{
    static unsigned char b[4096];
    char dst[40]; int k = 0, a, o, ok = 1;
    if (fr_estado <= 0 || n < 1 || fr_nlista >= 64) return 0;
    sceIoMkdir("ms0:/P3RDHDML", 0777);
    sceIoMkdir("ms0:/P3RDHDML/FILES", 0777);
    while (FR_DIR[k]) { dst[k] = FR_DIR[k]; k++; }
    fr_hex(dst + k, (unsigned int)(n - 1));
    a = sceIoOpen(origen, PSP_O_RDONLY, 0777);
    if (a < 0) return 0;
    o = sceIoOpen(dst, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (o < 0) { sceIoClose(a); return 0; }
    for (;;) {
        int r = sceIoRead(a, b, sizeof(b));
        if (r <= 0) break;
        if (sceIoWrite(o, b, r) != r) { ok = 0; break; }
    }
    sceIoClose(a); sceIoClose(o);
    if (!ok) { sceIoRemove(dst); return 0; }
    fr_lista[fr_nlista++] = (unsigned short)(n - 1);
    fr_guarda_lista();
    return 1;
}
#endif
