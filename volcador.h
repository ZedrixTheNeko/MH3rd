/* VOLCADOR DE RAM + BUSCADOR DE VALORES (Tools -> VOLCADOR DE RAM).
   Volcados: grabaciones/vNNN.mhd. El primero de la sesion es completo; los siguientes guardan solo
   las paginas (4 KB) que cambiaron respecto al volcado anterior, asi pesan muy poco.
   Atajo con el menu cerrado: L+R+TRIANGULO = volcado.  Lector: herramientas/volcados.py
   Formato: "MHRD", u32 base, u32 paginas, u32 completo(1)/delta(0), u32 tiempo; por pagina:
            0 = todo ceros, 1 = +4096 bytes, 2 = igual que en el volcado anterior.
   Buscador: valores de 8/16/32 bits; filtra por valor, "cambio" o "igual" entre pasadas (como un trainer). */
#ifndef VOLCADOR_H
#define VOLCADOR_H

#define VD_BASE 0x08800000u
#define VD_FIN  0x0C000000u
#define VD_PAG  ((VD_FIN - VD_BASE) / 4096u)
#define VS_MAX  16384

static unsigned int vd_hash[VD_PAG];
static int vd_have = 0, vd_num = 0, vd_pedir = 0, vd_serie = 0, vd_serie_t = 0, vd_msg_t = 0;
static unsigned char vd_buf[0x10000 + 4100];
static char vd_txt[48];

static unsigned int vs_a[VS_MAX], vs_v[VS_MAX];
static int vs_n = 0, vs_on = 0, vs_tipo = 2, vs_dig = 9, vs_tot = 0, vs_pasadas = 0;
static unsigned char vs_d[10];

static char *vd_num3(char *p, int n)
{
    *p++ = '0' + (n / 100) % 10; *p++ = '0' + (n / 10) % 10; *p++ = '0' + n % 10;
    return p;
}

static void vd_dump(void)
{
    char ruta[] = RUTA "grabaciones/v000.mhd";
    unsigned int dir, n = 0, hdr[5];
    int f, ok = 1, pg = 0, cam = 0, ceros = 0;
    sceIoMkdir(RUTA "grabaciones", 0777);
    do { vd_num++; if (vd_num > 999) { vd_txt[0] = 0; fb_cadena(vd_txt, "BORRA LOS VOLCADOS", sizeof(vd_txt)); vd_msg_t = 120; return; }
         vd_num3(ruta + sizeof(ruta) - 8, vd_num); } while (hr_existe(ruta));
    f = sceIoOpen(ruta, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f < 0) { fb_cadena(vd_txt, "NO SE PUDO GUARDAR", sizeof(vd_txt)); vd_msg_t = 120; return; }
    hdr[0] = 0x4452484Du; hdr[1] = VD_BASE; hdr[2] = VD_PAG; hdr[3] = vd_have ? 0 : 1; hdr[4] = sceKernelGetSystemTimeLow();
    sceIoWrite(f, hdr, 20);
    for (dir = VD_BASE; dir < VD_FIN; dir += 4096, pg++) {
        const unsigned int *p = (const unsigned int *)dir;
        unsigned int h = 2166136261u, z = 0;
        int k;
        for (k = 0; k < 1024; k++) { h = (h ^ p[k]) * 16777619u; z |= p[k]; }
        if (vd_have && vd_hash[pg] == h) vd_buf[n++] = 2;
        else if (!z) { vd_buf[n++] = 0; ceros++; }
        else {
            vd_buf[n++] = 1;
            for (k = 0; k < 4096; k++) vd_buf[n + k] = ((const unsigned char *)dir)[k];
            n += 4096; cam++;
        }
        vd_hash[pg] = h;
        if (n >= 0x10000) { if (sceIoWrite(f, vd_buf, n) != (int)n) { ok = 0; break; } n = 0; }
    }
    if (ok && n && sceIoWrite(f, vd_buf, n) != (int)n) ok = 0;
    sceIoClose(f);
    if (ok) {
        char *p = vd_txt;
        const char *a = hdr[3] ? "VOLCADO COMPLETO v" : "VOLCADO v";
        while (*a) *p++ = *a++;
        p = vd_num3(p, vd_num);
        *p++ = ' '; p = numero(p, cam * 4); *p++ = 'K'; *p++ = 'B'; *p = 0;
        vd_have = 1;
    } else { fb_cadena(vd_txt, "ERROR AL ESCRIBIR", sizeof(vd_txt)); sceIoRemove(ruta); }
    vd_msg_t = 150;
    (void)ceros;
}

static void vd_tick(void)
{
    if (vd_serie > 0 && --vd_serie_t <= 0) { vd_pedir = 1; vd_serie--; vd_serie_t = 300; }
    if (vd_pedir) { vd_pedir = 0; vd_dump(); }
}

/* ---------- buscador ---------- */
static unsigned int vs_leer(unsigned int a, int t)
{
    if (t == 0) return *(const unsigned char *)a;
    if (t == 1) return *(const unsigned short *)a;
    return *(const unsigned int *)a;
}
static unsigned int vs_valor(void)
{
    unsigned int v = 0; int i;
    for (i = 0; i < 10; i++) {
        unsigned int d = vs_d[i];
        if (v > 429496729u || (v == 429496729u && d > 5)) return 0xFFFFFFFFu;
        v = v * 10 + d;
    }
    return v;
}
static void vs_borra(void) { vs_n = 0; vs_tot = 0; vs_pasadas = 0; }
static void vs_buscar(void)          /* primera pasada: toda la memoria; luego: filtra por el valor */
{
    unsigned int v = vs_valor(), a, paso = vs_tipo == 0 ? 1 : vs_tipo == 1 ? 2 : 4;
    if (vs_pasadas == 0) {
        vs_n = 0; vs_tot = 0;
        for (a = VD_BASE; a < VD_FIN; a += paso) {
            if (vs_leer(a, vs_tipo) == v) { vs_tot++; if (vs_n < VS_MAX) { vs_a[vs_n] = a; vs_v[vs_n] = v; vs_n++; } }
        }
    } else {
        int i, m = 0;
        for (i = 0; i < vs_n; i++) { unsigned int c = vs_leer(vs_a[i], vs_tipo); if (c == v) { vs_a[m] = vs_a[i]; vs_v[m] = c; m++; } }
        vs_n = m; vs_tot = m;
    }
    vs_pasadas++;
}
static void vs_filtra(int cambio)    /* 1 = solo los que cambiaron desde la pasada anterior; 0 = los que siguen igual */
{
    int i, m = 0;
    if (!vs_n) return;
    for (i = 0; i < vs_n; i++) {
        unsigned int c = vs_leer(vs_a[i], vs_tipo);
        if ((c != vs_v[i]) == (cambio != 0)) { vs_a[m] = vs_a[i]; vs_v[m] = c; m++; }
    }
    for (i = 0; i < m; i++) vs_v[i] = vs_leer(vs_a[i], vs_tipo);
    vs_n = m; vs_tot = m; vs_pasadas++;
}
static void vs_guardar(void)
{
    int f, i;
    sceIoMkdir(RUTA "grabaciones", 0777);
    f = sceIoOpen(RUTA "grabaciones/busca.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f < 0) return;
    hr_bn = 0;
    for (i = 0; i < vs_n; i++) {
        hr_bh(vs_a[i], 8); hr_bs(" "); hr_bd(vs_leer(vs_a[i], vs_tipo)); hr_bs("\n");
        if (hr_bn > 400) hr_bflush(f);
    }
    hr_bflush(f);
    sceIoClose(f);
    fb_cadena(vd_txt, "LISTA GUARDADA EN busca.txt", sizeof(vd_txt)); vd_msg_t = 120;
}

static void vs_entrada(unsigned int nuevo)
{
    if (nuevo & PSP_CTRL_CROSS) { vs_on = 0; return; }
    if (nuevo & PSP_CTRL_LTRIGGER) { if (vs_tipo > 0) vs_tipo--; vs_borra(); }
    if (nuevo & PSP_CTRL_RTRIGGER) { if (vs_tipo < 2) vs_tipo++; vs_borra(); }
    if (nuevo & PSP_CTRL_LEFT) { if (vs_dig > 0) vs_dig--; }
    if (nuevo & PSP_CTRL_RIGHT) { if (vs_dig < 9) vs_dig++; }
    if (nuevo & PSP_CTRL_UP) vs_d[vs_dig] = (vs_d[vs_dig] + 1) % 10;
    if (nuevo & PSP_CTRL_DOWN) vs_d[vs_dig] = (vs_d[vs_dig] + 9) % 10;
    if (nuevo & PSP_CTRL_CIRCLE) vs_buscar();
    if (nuevo & PSP_CTRL_SQUARE) vs_filtra(1);
    if (nuevo & PSP_CTRL_TRIANGLE) vs_filtra(0);
    if (nuevo & PSP_CTRL_START) vs_guardar();
    if (nuevo & PSP_CTRL_SELECT) vs_borra();
}

static void vd_hex(char *t, unsigned int v)
{
    int i;
    for (i = 0; i < 8; i++) t[i] = "0123456789ABCDEF"[(v >> (28 - i * 4)) & 15];
    t[8] = 0;
}

static void vs_ui(Lienzo *l)
{
    int i;
    char t[24];
    texto(l, 52, 38, "BUSCADOR DE VALORES", 1, RGB(255,200,70));
    texto(l, 52, 52, vs_tipo == 0 ? "TIPO: 8 BITS  (L/R CAMBIA)" : vs_tipo == 1 ? "TIPO: 16 BITS (L/R CAMBIA)" : "TIPO: 32 BITS (L/R CAMBIA)", 1, RGB(150,200,150));
    texto(l, 52, 68, "VALOR", 1, RGB(235,230,215));
    for (i = 0; i < 10; i++) {
        char c[2];
        c[0] = '0' + vs_d[i]; c[1] = 0;
        if (i == vs_dig) rect(l, 110 + i * 12 - 1, 65, 11, 12, RGB(30,70,110));
        texto(l, 110 + i * 12, 68, c, 1, i == vs_dig ? RGB(255,255,255) : RGB(200,190,175));
    }
    par(l, 52, 84, "ENCONTRADOS ", vs_tot, vs_tot > VS_MAX ? " (MUESTRA 16384)" : "");
    par(l, 300, 84, "PASADAS ", vs_pasadas, "");
    for (i = 0; i < 6 && i < vs_n; i++) {
        vd_hex(t, vs_a[i]);
        texto(l, 60, 100 + i * 12, t, 1, RGB(255,215,120));
        par(l, 150, 100 + i * 12, "", (int)vs_leer(vs_a[i], vs_tipo), "");
    }
    texto(l, 52, 178, "ARR/ABA CAMBIA DIGITO  IZQ/DER MUEVE", 1, RGB(200,190,175));
    texto(l, 52, 190, "CIRCULO BUSCAR POR VALOR  CUADRADO CAMBIO", 1, RGB(200,190,175));
    texto(l, 52, 202, "TRIANGULO IGUAL  START GUARDAR LISTA", 1, RGB(200,190,175));
    texto(l, 52, 214, "SELECT REINICIAR  CRUZ SALIR", 1, RGB(200,190,175));
}

#endif
