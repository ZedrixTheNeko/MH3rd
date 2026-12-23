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
#define VS_MAX  32768

static unsigned int vd_hash[VD_PAG];
static int vd_have = 0, vd_num = 0, vd_pedir = 0, vd_serie = 0, vd_serie_t = 0, vd_msg_t = 0;
static unsigned char vd_buf[0x10000 + 4100];
static char vd_txt[48];

static unsigned int vs_a[VS_MAX], vs_v[VS_MAX];
static int vs_n = 0, vs_on = 0, vs_vista = 1, vs_tipo = 2, vs_dig = 9, vs_tot = 0, vs_pasadas = 0, vs_zona = 0, vs_cur = 0, vs_ed = 0;
static unsigned char vs_d[10];
typedef struct { unsigned int a, v; unsigned char t, on; char nom[16]; } Truco;
static Truco tr_t[32];
static int tr_n = 0, tr_cur = 0;
static const char *VS_ZN[5] = { "TODA LA MEMORIA", "JUGADOR (09640000)", "PARTIDA: DINERO/BOLSA (09FAC000)", "MONSTRUOS (0A3A0000)", "CAMARA (09F4E000)" };
static const unsigned int VS_ZA[5] = { 0x08800000u, 0x09640000u, 0x09FAC000u, 0x0A3A0000u, 0x09F4E000u };
static const unsigned int VS_ZB[5] = { 0x0C000000u, 0x09660000u, 0x09FB4000u, 0x0A3B0000u, 0x09F4F000u };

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

static void tr_aplica(void);
static void vd_tick(void)
{
    tr_aplica();
    if (vd_serie > 0 && --vd_serie_t <= 0) { vd_pedir = 1; vd_serie--; vd_serie_t = 300; }
    if (vd_pedir) { vd_pedir = 0; vd_dump(); }
}

/* ---------- buscador estilo Cheat Engine ---------- */
static unsigned int vs_leer(unsigned int a, int t)
{
    if (t == 0) return *(const volatile unsigned char *)a;
    if (t == 1) return *(const volatile unsigned short *)a;
    return *(const volatile unsigned int *)a;
}
static void vs_poke(unsigned int a, int t, unsigned int v)
{
    if (a < VD_BASE || a >= VD_FIN) return;
    if (t == 0) *(volatile unsigned char *)a = (unsigned char)v;
    else if (t == 1) *(volatile unsigned short *)a = (unsigned short)v;
    else *(volatile unsigned int *)a = v;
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
static void vs_set(unsigned int v) { int i; for (i = 9; i >= 0; i--) { vs_d[i] = (unsigned char)(v % 10); v /= 10; } }
static unsigned int vs_paso(void) { return vs_tipo == 0 ? 1 : vs_tipo == 1 ? 2 : 4; }
static void vs_borra(void) { vs_n = 0; vs_tot = 0; vs_pasadas = 0; vs_cur = 0; }
static void vs_aviso(const char *t) { fb_cadena(vd_txt, t, sizeof(vd_txt)); vd_msg_t = 120; }

static void vs_primera(int desconocido)           /* primera pasada dentro de la zona elegida */
{
    unsigned int v = vs_valor(), a, paso = vs_paso(), a0 = VS_ZA[vs_zona], a1 = VS_ZB[vs_zona];
    if (desconocido && (a1 - a0) / paso > VS_MAX) { vs_aviso("ZONA MUY GRANDE: ELIGE UNA MAS CHICA"); return; }
    vs_n = 0; vs_tot = 0; vs_cur = 0;
    for (a = a0; a < a1; a += paso) {
        unsigned int c = vs_leer(a, vs_tipo);
        if (desconocido || c == v) { vs_tot++; if (vs_n < VS_MAX) { vs_a[vs_n] = a; vs_v[vs_n] = c; vs_n++; } }
    }
    vs_pasadas = 1;
}
/* modo: 0 igual que antes, 1 cambio, 2 subio, 3 bajo, 4 igual al valor escrito */
static void vs_filtra(int modo)
{
    int i, m = 0;
    unsigned int v = vs_valor();
    if (!vs_n) return;
    for (i = 0; i < vs_n; i++) {
        unsigned int c = vs_leer(vs_a[i], vs_tipo), o = vs_v[i];
        int ok = modo == 0 ? c == o : modo == 1 ? c != o : modo == 2 ? c > o : modo == 3 ? c < o : c == v;
        if (ok) { vs_a[m] = vs_a[i]; vs_v[m] = c; m++; }
    }
    vs_n = m; vs_tot = m; vs_pasadas++; vs_cur = 0;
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
    vs_aviso("LISTA GUARDADA EN busca.txt");
}

/* ---------- trucos: direcciones marcadas, editables y congeladas ---------- */
static void tr_nombre(Truco *t, const char *n) { fb_cadena(t->nom, n, sizeof(t->nom)); }
static void tr_anade(unsigned int a, int tipo, unsigned int v, const char *nom)
{
    int i;
    for (i = 0; i < tr_n; i++) if (tr_t[i].a == a && tr_t[i].t == tipo) { vs_aviso("YA ESTA EN LA LISTA"); return; }
    if (tr_n >= 32) { vs_aviso("LISTA LLENA (32)"); return; }
    tr_t[tr_n].a = a; tr_t[tr_n].t = (unsigned char)tipo; tr_t[tr_n].v = v; tr_t[tr_n].on = 0;
    tr_nombre(&tr_t[tr_n], nom);
    tr_n++;
}
static void tr_presets(void)
{
    tr_anade(0x09649B16u, 1, *(volatile short *)0x09649B16, "VIDA");
    tr_anade(0x09649B56u, 1, *(volatile short *)0x09649B56, "VIDA ROJA");
    tr_anade(0x09649B58u, 1, *(volatile short *)0x09649B58, "VIDA MAXIMA");
    tr_anade(0x0964A49Au, 1, *(volatile short *)0x0964A49A, "AGUANTE MAXIMO");
    tr_anade(0x0964ACF6u, 1, *(volatile short *)0x0964ACF6, "FILO");
    tr_anade(0x09FAC8D4u, 2, *(volatile unsigned int *)0x09FAC8D4, "DINERO");
    tr_anade(0x096499A6u, 0, *(volatile unsigned char *)0x096499A6, "ZONA");
    tr_anade(0x09649DF0u, 2, *(volatile unsigned int *)0x09649DF0, "AGUANTE(FLOAT)");
    tr_anade(0x0964A594u, 2, *(volatile unsigned int *)0x0964A594, "VELOCIDAD(FLOAT)");
}
static void tr_guardar(void)
{
    int f, i;
    sceIoMkdir(RUTA "datos", 0777);
    f = sceIoOpen(RUTA "datos/trucos.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f < 0) { vs_aviso("NO SE PUDO GUARDAR"); return; }
    hr_bn = 0;
    for (i = 0; i < tr_n; i++) {
        hr_bh(tr_t[i].a, 8); hr_bs(" "); hr_bd(tr_t[i].t); hr_bs(" "); hr_bd(tr_t[i].v); hr_bs(" "); hr_bd(tr_t[i].on); hr_bs(" "); hr_bs(tr_t[i].nom); hr_bs("\n");
        hr_bflush(f);
    }
    sceIoClose(f);
    vs_aviso("TRUCOS GUARDADOS (datos/trucos.txt)");
}
static void tr_cargar(void)
{
    static char b[2400];
    int f = sceIoOpen(RUTA "datos/trucos.txt", PSP_O_RDONLY, 0777), r, i = 0;
    if (f < 0) { vs_aviso("NO HAY datos/trucos.txt"); return; }
    r = sceIoRead(f, b, sizeof(b) - 1); sceIoClose(f);
    if (r <= 0) return;
    b[r] = 0; tr_n = 0;
    while (i < r && tr_n < 32) {
        unsigned int a = 0, t = 0, v = 0, on = 0; int k;
        for (; b[i] && b[i] != ' ' && b[i] != '\n'; i++) a = a * 16 + (b[i] <= '9' ? b[i] - '0' : (b[i] | 32) - 'a' + 10);
        i++; for (; b[i] >= '0' && b[i] <= '9'; i++) t = t * 10 + (b[i] - '0');
        i++; for (; b[i] >= '0' && b[i] <= '9'; i++) v = v * 10 + (b[i] - '0');
        i++; for (; b[i] >= '0' && b[i] <= '9'; i++) on = on * 10 + (b[i] - '0');
        i++;
        tr_t[tr_n].a = a; tr_t[tr_n].t = (unsigned char)(t > 2 ? 2 : t); tr_t[tr_n].v = v; tr_t[tr_n].on = (unsigned char)on;
        for (k = 0; b[i] && b[i] != '\n' && k < 15; i++) tr_t[tr_n].nom[k++] = b[i];
        tr_t[tr_n].nom[k] = 0;
        while (b[i] && b[i] != '\n') i++;
        i++;
        if (a) tr_n++;
    }
    vs_aviso("TRUCOS CARGADOS");
}
static void ar_aplica(void);
static void tr_aplica(void)                    /* se llama cada cuadro: las direcciones congeladas se reescriben */
{
    int i;
    for (i = 0; i < tr_n; i++) if (tr_t[i].on) vs_poke(tr_t[i].a, tr_t[i].t, tr_t[i].v);
    ar_aplica();
}

/* ---------- editor de arma: ataque (parche del truco Attack), arma equipada y su nombre ---------- */
#define AR_ID   0x09F4FCE6u     /* arma equipada (u16): 10 hierro, 27 Azuros, 41 Lumina, 35 Fuste (katanas) */
#define AR_DANO 0x09649BA2u     /* ataque que muestra el juego en mision (u16) */
#define AR_P1   0x088AD964u     /* truco "Attack": estas dos instrucciones dejan pasar el valor sin tope de 750 */
#define AR_P2   0x088AD96Cu
#define AR_NOM0 0x08A6CCECu     /* tabla de nombres (Katana de hierro = id 10) */
static int ar_modo = 0, ar_fijo = 300, ar_sel = 0, ar_txt = 0, ar_pos = 0, ar_toque = 0;
static int ar_dm = 3, ar_dm_on = 0, ar_nom_on = 0, ar_nom_id = 0, ar_cargado = 0, ar_t = 0;
static char ar_buf[40], ar_nom_txt[40];
static const char *AR_MN[6] = { "NORMAL", "X2", "X4", "X8", "X32", "FIJO" };
static const char AR_CH[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.+-'";
static void ar_codigo(unsigned int a, unsigned int v)
{
    volatile unsigned int *p = (volatile unsigned int *)a;
    if (*p == v) return;
    *p = v;
    sceKernelDcacheWritebackInvalidateRange((void *)a, 4);
    sceKernelIcacheInvalidateRange((void *)a, 4);
}
static unsigned char *ar_nombre(int id);
static int ar_len(unsigned char *p);
static void ar_guardar(void)
{
    int f, i;
    sceIoMkdir(RUTA "datos", 0777);
    f = sceIoOpen(RUTA "datos/arma.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f < 0) return;
    hr_bn = 0;
    hr_bd(ar_modo); hr_bs(" "); hr_bd(ar_fijo); hr_bs(" "); hr_bd(ar_dm); hr_bs(" "); hr_bd(ar_dm_on); hr_bs(" "); hr_bd(ar_nom_on); hr_bs(" "); hr_bd(ar_nom_id); hr_bs("\n");
    for (i = 0; ar_nom_txt[i]; i++) { char c[2]; c[0] = ar_nom_txt[i]; c[1] = 0; hr_bs(c); }
    hr_bs("\n");
    hr_bflush(f);
    sceIoClose(f);
}
static void ar_cargar(void)
{
    static char b[160];
    int f = sceIoOpen(RUTA "datos/arma.txt", PSP_O_RDONLY, 0777), r, i = 0, k, n[6];
    ar_cargado = 1;
    if (f < 0) return;
    r = sceIoRead(f, b, sizeof(b) - 1); sceIoClose(f);
    if (r <= 0) return;
    b[r] = 0;
    for (k = 0; k < 6; k++) { n[k] = 0; while (b[i] == ' ') i++; for (; b[i] >= '0' && b[i] <= '9'; i++) n[k] = n[k] * 10 + (b[i] - '0'); }
    while (b[i] && b[i] != '\n') i++;
    if (b[i]) i++;
    for (k = 0; b[i] && b[i] != '\n' && k < 38; i++) ar_nom_txt[k++] = b[i];
    ar_nom_txt[k] = 0;
    ar_modo = n[0] > 5 ? 0 : n[0]; ar_fijo = n[1] < 1 || n[1] > 9999 ? 300 : n[1];
    ar_dm = n[2] < 1 || n[2] > 50 ? 3 : n[2]; ar_dm_on = n[3] ? 1 : 0; ar_nom_on = n[4] ? 1 : 0; ar_nom_id = n[5];
}
static void ar_pon_nombre(void)
{
    unsigned char *nm;
    int c, n;
    if (!ar_nom_on || !ar_nom_txt[0]) return;
    nm = ar_nombre(ar_nom_id);
    if (!nm) return;
    n = ar_len(nm);
    for (c = 0; ar_nom_txt[c]; c++) ;
    if (c != n) return;                                           /* otro largo: no tocar la tabla */
    for (c = 0; c < n; c++) nm[c] = (unsigned char)ar_nom_txt[c];
}
static void ar_aplica(void)
{
    unsigned int w1 = *(volatile unsigned int *)AR_P1, v1, v2;
    if (!ar_cargado) ar_cargar();
    if (++ar_t >= 120) { ar_t = 0; ar_pon_nombre(); }
    if (ar_modo == 0 && !ar_toque) return;
    if (w1 != 0x14400003u && w1 != 0) return;                       /* firma: no tocar si el codigo no es el esperado */
    if (ar_modo == 0) { v1 = 0x14400003u; v2 = 0x240302EEu; }
    else {
        v1 = 0;
        v2 = ar_modo == 1 ? 0x00031840u : ar_modo == 2 ? 0x00031880u : ar_modo == 3 ? 0x000318C0u : ar_modo == 4 ? 0x00031940u : (0x24030000u | (unsigned int)ar_fijo);
    }
    ar_codigo(AR_P2, v2); ar_codigo(AR_P1, v1);
    ar_toque = ar_modo != 0;
}
static unsigned char *ar_nombre(int id)
{
    unsigned char *p = (unsigned char *)AR_NOM0;
    int i, idx = id - 10;
    if (idx < 0 || idx > 300) return 0;
    for (i = 0; i < idx; i++) { while (*p) p++; p++; }
    return (*p >= 32 && *p < 127) ? p : 0;
}
static int ar_len(unsigned char *p) { int n = 0; while (p[n] && n < 38) n++; return n; }
static void ar_flecha(unsigned int nuevo, int *v, int lo, int hi, int paso)
{
    if ((nuevo & PSP_CTRL_LEFT) && *v - paso >= lo) *v -= paso;
    if ((nuevo & PSP_CTRL_RIGHT) && *v + paso <= hi) *v += paso;
}
static void ar_entrada(unsigned int nuevo)
{
    int id = *(volatile unsigned short *)AR_ID;
    unsigned char *nm = ar_nombre(id);
    if (ar_txt) {
        int n = nm ? ar_len(nm) : 0, c;
        if (!nm) { ar_txt = 0; return; }
        if (nuevo & PSP_CTRL_CROSS) { ar_txt = 0; return; }
        if ((nuevo & PSP_CTRL_LEFT) && ar_pos > 0) ar_pos--;
        if ((nuevo & PSP_CTRL_RIGHT) && ar_pos + 1 < n) ar_pos++;
        if (nuevo & (PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER)) {      /* L/R: cambia mayuscula <-> minuscula */
            char *q = &ar_buf[ar_pos];
            if (*q >= 'a' && *q <= 'z') *q -= 32; else if (*q >= 'A' && *q <= 'Z') *q += 32;
        }
        if (nuevo & (PSP_CTRL_UP | PSP_CTRL_DOWN)) {
            int tot = (int)sizeof(AR_CH) - 1, k = 0;
            for (c = 0; c < tot; c++) if (AR_CH[c] == ar_buf[ar_pos]) k = c;
            k = (nuevo & PSP_CTRL_UP) ? (k + 1) % tot : (k + tot - 1) % tot;
            ar_buf[ar_pos] = AR_CH[k];
        }
        if (nuevo & PSP_CTRL_CIRCLE) {                              /* se escribe con el mismo largo: no se mueve el resto de la tabla */
            for (c = 0; c < n; c++) nm[c] = (unsigned char)ar_buf[c];
            sceKernelDcacheWritebackInvalidateRange((void *)nm, n);
            for (c = 0; c < n; c++) ar_nom_txt[c] = ar_buf[c];
            ar_nom_txt[n] = 0; ar_nom_id = id; ar_nom_on = 1; ar_guardar();
            ar_txt = 0; vs_aviso("NOMBRE CAMBIADO Y GUARDADO");
        }
        return;
    }
    if (nuevo & PSP_CTRL_CROSS) { ar_guardar(); vs_on = 0; return; }
    if ((nuevo & PSP_CTRL_UP) && ar_sel > 0) ar_sel--;
    if ((nuevo & PSP_CTRL_DOWN) && ar_sel < 6) ar_sel++;
    if (ar_sel == 0) ar_flecha(nuevo, &ar_modo, 0, 5, 1);
    else if (ar_sel == 1) { ar_flecha(nuevo, &ar_fijo, 1, 9999, 1); if (nuevo & PSP_CTRL_LTRIGGER) { ar_fijo -= 50; if (ar_fijo < 1) ar_fijo = 1; } if (nuevo & PSP_CTRL_RTRIGGER) { ar_fijo += 50; if (ar_fijo > 9999) ar_fijo = 9999; } }
    else if (ar_sel == 2) { ar_flecha(nuevo, &ar_dm, 1, 50, 1); if (nuevo & PSP_CTRL_CIRCLE) { ar_dm_on = !ar_dm_on; ar_guardar(); } }
    else if (ar_sel == 3) { int v = id; ar_flecha(nuevo, &v, 0, 600, 1); if (v != id) vs_poke(AR_ID, 1, (unsigned int)v); }
    else if (ar_sel == 4) {
        if ((nuevo & PSP_CTRL_CIRCLE) && nm) {
            int n = ar_len(nm), c;
            for (c = 0; c < n; c++) ar_buf[c] = (char)(nm[c] >= 32 && nm[c] < 127 ? nm[c] : '?');
            ar_buf[n] = 0; ar_pos = 0; ar_txt = 1;
        }
    } else if (ar_sel == 5) {
        if (nuevo & PSP_CTRL_CIRCLE) { ar_nom_on = !ar_nom_on; if (!ar_nom_txt[0]) ar_nom_on = 0; ar_guardar(); }
    } else {
        int v = *(volatile unsigned short *)AR_DANO;
        ar_flecha(nuevo, &v, 0, 9999, 1);
        if (v != *(volatile unsigned short *)AR_DANO) vs_poke(AR_DANO, 1, (unsigned int)v);
    }
}

/* ---------- entrada ---------- */
static void vs_digitos(unsigned int nuevo)
{
    if (nuevo & PSP_CTRL_LEFT) { if (vs_dig > 0) vs_dig--; }
    if (nuevo & PSP_CTRL_RIGHT) { if (vs_dig < 9) vs_dig++; }
    if (nuevo & PSP_CTRL_UP) vs_d[vs_dig] = (vs_d[vs_dig] + 1) % 10;
    if (nuevo & PSP_CTRL_DOWN) vs_d[vs_dig] = (vs_d[vs_dig] + 9) % 10;
}
static void vs_entrada(unsigned int nuevo)
{
    if (vs_vista == 4) { ar_entrada(nuevo); return; }
    if (vs_vista == 1) {                                          /* BUSCAR */
        if (nuevo & PSP_CTRL_CROSS) { vs_on = 0; return; }
        if (nuevo & PSP_CTRL_LTRIGGER) { if (vs_tipo > 0) vs_tipo--; vs_borra(); }
        if (nuevo & PSP_CTRL_RTRIGGER) { if (vs_tipo < 2) vs_tipo++; vs_borra(); }
        if (nuevo & PSP_CTRL_SELECT) { vs_zona = (vs_zona + 1) % 5; vs_borra(); }
        vs_digitos(nuevo);
        if (nuevo & PSP_CTRL_CIRCLE) { if (vs_pasadas) vs_filtra(4); else vs_primera(0); }
        if (nuevo & PSP_CTRL_SQUARE) vs_filtra(1);
        if (nuevo & PSP_CTRL_TRIANGLE) { if (vs_pasadas) vs_filtra(0); else vs_primera(1); }
        if (nuevo & PSP_CTRL_START) { vs_vista = 2; vs_ed = 0; }
        return;
    }
    if (vs_vista == 2) {                                          /* RESULTADOS */
        if (vs_ed) {
            if (nuevo & PSP_CTRL_CROSS) { vs_ed = 0; return; }
            vs_digitos(nuevo);
            if ((nuevo & PSP_CTRL_CIRCLE) && vs_cur < vs_n) {
                vs_poke(vs_a[vs_cur], vs_tipo, vs_valor()); vs_v[vs_cur] = vs_leer(vs_a[vs_cur], vs_tipo);
                vs_ed = 0; vs_aviso("VALOR ESCRITO");
            }
            return;
        }
        if (nuevo & PSP_CTRL_CROSS) { vs_vista = 1; return; }
        if ((nuevo & PSP_CTRL_UP) && vs_cur > 0) vs_cur--;
        if ((nuevo & PSP_CTRL_DOWN) && vs_cur + 1 < vs_n) vs_cur++;
        if (nuevo & PSP_CTRL_LEFT) { vs_cur -= 8; if (vs_cur < 0) vs_cur = 0; }
        if (nuevo & PSP_CTRL_RIGHT) { vs_cur += 8; if (vs_cur >= vs_n) vs_cur = vs_n ? vs_n - 1 : 0; }
        if (nuevo & PSP_CTRL_LTRIGGER) vs_filtra(3);
        if (nuevo & PSP_CTRL_RTRIGGER) vs_filtra(2);
        if ((nuevo & PSP_CTRL_SQUARE) && vs_cur < vs_n) { vs_set(vs_leer(vs_a[vs_cur], vs_tipo)); vs_dig = 9; vs_ed = 1; }
        if ((nuevo & PSP_CTRL_CIRCLE) && vs_cur < vs_n) { tr_anade(vs_a[vs_cur], vs_tipo, vs_leer(vs_a[vs_cur], vs_tipo), "BUSCADA"); }
        if ((nuevo & PSP_CTRL_TRIANGLE) && vs_cur < vs_n) { int k; for (k = vs_cur; k + 1 < vs_n; k++) { vs_a[k] = vs_a[k + 1]; vs_v[k] = vs_v[k + 1]; } vs_n--; vs_tot = vs_n; if (vs_cur >= vs_n && vs_cur) vs_cur--; }
        if (nuevo & PSP_CTRL_START) vs_guardar();
        if (nuevo & PSP_CTRL_SELECT) { vs_vista = 3; vs_ed = 0; }
        return;
    }
    /* MIS DIRECCIONES (trucos) */
    if (vs_ed) {
        if (nuevo & PSP_CTRL_CROSS) { vs_ed = 0; return; }
        vs_digitos(nuevo);
        if ((nuevo & PSP_CTRL_CIRCLE) && tr_cur < tr_n) {
            tr_t[tr_cur].v = vs_valor(); vs_poke(tr_t[tr_cur].a, tr_t[tr_cur].t, tr_t[tr_cur].v);
            vs_ed = 0; vs_aviso("VALOR ESCRITO");
        }
        return;
    }
    if (nuevo & PSP_CTRL_CROSS) { vs_vista = 1; return; }
    if ((nuevo & PSP_CTRL_UP) && tr_cur > 0) tr_cur--;
    if ((nuevo & PSP_CTRL_DOWN) && tr_cur + 1 < tr_n) tr_cur++;
    if ((nuevo & PSP_CTRL_CIRCLE) && tr_cur < tr_n) {
        Truco *t = &tr_t[tr_cur];
        if (!t->on) t->v = vs_leer(t->a, t->t);
        t->on = !t->on;
    }
    if ((nuevo & PSP_CTRL_SQUARE) && tr_cur < tr_n) { vs_set(tr_t[tr_cur].v); vs_dig = 9; vs_ed = 1; }
    if ((nuevo & PSP_CTRL_TRIANGLE) && tr_cur < tr_n) { int k; for (k = tr_cur; k + 1 < tr_n; k++) tr_t[k] = tr_t[k + 1]; tr_n--; if (tr_cur >= tr_n && tr_cur) tr_cur--; }
    if (nuevo & PSP_CTRL_LTRIGGER) tr_presets();
    if (nuevo & PSP_CTRL_RTRIGGER) tr_cargar();
    if (nuevo & PSP_CTRL_START) tr_guardar();
    if (nuevo & PSP_CTRL_SELECT) vs_vista = 1;
}

/* ---------- pantalla ---------- */
static void vd_hex(char *t, unsigned int v)
{
    int i;
    for (i = 0; i < 8; i++) t[i] = "0123456789ABCDEF"[(v >> (28 - i * 4)) & 15];
    t[8] = 0;
}
static void vd_dec(char *t, unsigned int v)
{
    char r[12]; int k = 0, n = 0;
    if (!v) r[k++] = '0';
    while (v) { r[k++] = '0' + v % 10; v /= 10; }
    while (k) t[n++] = r[--k];
    t[n] = 0;
}
static void vs_digitos_ui(Lienzo *l, int y)
{
    int i;
    for (i = 0; i < 10; i++) {
        char c[2];
        c[0] = '0' + vs_d[i]; c[1] = 0;
        if (i == vs_dig) rect(l, 110 + i * 12 - 1, y - 3, 11, 12, RGB(30,70,110));
        texto(l, 110 + i * 12, y, c, 1, i == vs_dig ? RGB(255,255,255) : RGB(200,190,175));
    }
}
static void vs_fila(Lienzo *l, int y, int sel, unsigned int a, int t, unsigned int v, const char *extra)
{
    char h[12], d[14];
    vd_hex(h, a); vd_dec(d, v);
    if (sel) rect(l, 50, y - 2, 380, 12, RGB(30,70,110));
    texto(l, 56, y, h, 1, RGB(255,215,120));
    texto(l, 130, y, t == 0 ? "8" : t == 1 ? "16" : "32", 1, RGB(150,200,150));
    texto(l, 160, y, d, 1, sel ? RGB(255,255,255) : RGB(220,215,200));
    if (extra) texto(l, 260, y, extra, 1, RGB(255,170,100));
}
static void ar_ui(Lienzo *l)
{
    int id = *(volatile unsigned short *)AR_ID, i, y;
    unsigned char *nm = ar_nombre(id);
    char t[16];
    static const char *ET[7] = { "ATAQUE (PARCHE)", "VALOR FIJO", "DANO REAL", "ARMA EQUIPADA (ID)", "NOMBRE DEL ARMA", "NOMBRE PROPIO", "ATAQUE MOSTRADO" };
    texto(l, 52, 34, "EDITOR DE ARMA", 1, RGB(255,200,70));
    if (ar_txt) {
        texto(l, 52, 56, "ESCRIBE EL NOMBRE (MISMO LARGO)", 1, RGB(235,230,215));
        for (i = 0; ar_buf[i]; i++) {
            char c[2]; c[0] = ar_buf[i]; c[1] = 0;
            if (i == ar_pos) rect(l, 52 + i * 9 - 1, 78, 9, 12, RGB(30,70,110));
            texto(l, 52 + i * 9, 80, c, 1, c[0] >= 'a' && c[0] <= 'z' ? RGB(110,220,255) : i == ar_pos ? RGB(255,255,255) : RGB(220,215,200));
        }
        texto(l, 52, 104, "AZUL = MINUSCULA  BLANCO = MAYUSCULA", 1, RGB(110,220,255));
        texto(l, 52, 124, "ARRIBA/ABAJO: LETRA  IZQ/DER: POSICION", 1, RGB(200,190,175));
        texto(l, 52, 138, "L/R: MAYUSCULA O MINUSCULA", 1, RGB(200,190,175));
        texto(l, 52, 152, "CIRCULO: GUARDAR  CRUZ: CANCELAR", 1, RGB(200,190,175));
        return;
    }
    for (i = 0; i < 7; i++) {
        y = 52 + i * 18;
        if (i == ar_sel) rect(l, 50, y - 3, 380, 15, RGB(30,70,110));
        texto(l, 56, y, ET[i], 1, i == ar_sel ? RGB(255,255,255) : RGB(200,190,175));
        if (i == 0) texto(l, 250, y, AR_MN[ar_modo], 1, RGB(255,215,120));
        else if (i == 1) { vd_dec(t, ar_fijo); texto(l, 250, y, t, 1, ar_modo == 5 ? RGB(255,215,120) : RGB(120,120,120)); }
        else if (i == 2) { vd_dec(t, ar_dm); texto(l, 250, y, "X", 1, RGB(255,215,120)); texto(l, 262, y, t, 1, RGB(255,215,120)); texto(l, 310, y, ar_dm_on ? "ON" : "OFF", 1, ar_dm_on ? RGB(110,230,110) : RGB(230,110,110)); }
        else if (i == 3) { vd_dec(t, id); texto(l, 250, y, t, 1, RGB(255,215,120)); }
        else if (i == 4) texto(l, 250, y, nm ? (const char *)nm : "(SOLO KATANAS)", 1, RGB(255,215,120));
        else if (i == 5) texto(l, 250, y, ar_nom_on ? "ON" : "OFF", 1, ar_nom_on ? RGB(110,230,110) : RGB(230,110,110));
        else { vd_dec(t, *(volatile unsigned short *)AR_DANO); texto(l, 250, y, t, 1, RGB(255,215,120)); }
    }
    texto(l, 52, 184, ar_sel == 0 ? "X2/X4/X8/X32/FIJO: PARCHE DEL TRUCO ATTACK (SOLO CAMBIA EL NUMERO MOSTRADO)" : ar_sel == 2 ? "IZQ/DER: MULTIPLICADOR  CIRCULO: ON/OFF  (DANO QUE SI HACES)" : ar_sel == 3 ? "CAMBIA EL ARMA: ENTRA Y SAL DE LA MISION" : ar_sel == 4 ? "CIRCULO: EDITAR EL NOMBRE" : ar_sel == 5 ? "CIRCULO: ON/OFF  VUELVE A PONER TU NOMBRE AL ABRIR" : "SE PRUEBA EN MISION", 1, RGB(150,200,150));
    texto(l, 52, 198, "ARRIBA/ABAJO MOVER  CRUZ: SALIR Y GUARDAR", 1, RGB(200,190,175));
}
static void vs_ui(Lienzo *l)
{
    int i;
    char t[16];
    if (vs_vista == 4) { ar_ui(l); return; }
    if (vs_vista == 1) {
        texto(l, 52, 36, "BUSCADOR DE VALORES (COMO CHEAT ENGINE)", 1, RGB(255,200,70));
        texto(l, 52, 50, vs_tipo == 0 ? "TIPO 8 BITS" : vs_tipo == 1 ? "TIPO 16 BITS" : "TIPO 32 BITS", 1, RGB(150,200,150));
        texto(l, 150, 50, VS_ZN[vs_zona], 1, RGB(150,200,150));
        texto(l, 52, 68, "VALOR", 1, RGB(235,230,215));
        vs_digitos_ui(l, 68);
        par(l, 52, 86, "ENCONTRADOS ", vs_tot, vs_tot > VS_MAX ? " (MUESTRA 32768)" : "");
        par(l, 300, 86, "PASADAS ", vs_pasadas, "");
        for (i = 0; i < 4 && i < vs_n; i++) vs_fila(l, 102 + i * 12, 0, vs_a[i], vs_tipo, vs_leer(vs_a[i], vs_tipo), 0);
        texto(l, 52, 156, "L/R TIPO  SELECT ZONA  FLECHAS ESCRIBEN EL VALOR", 1, RGB(200,190,175));
        texto(l, 52, 168, vs_pasadas ? "CIRCULO: AHORA ES ESTE VALOR" : "CIRCULO: BUSCAR ESTE VALOR EN LA ZONA", 1, RGB(200,190,175));
        texto(l, 52, 180, vs_pasadas ? "TRIANGULO: SIGUE IGUAL  CUADRADO: CAMBIO" : "TRIANGULO: VALOR DESCONOCIDO (ZONA CHICA)", 1, RGB(200,190,175));
        texto(l, 52, 192, "START: RESULTADOS Y EDITAR  CRUZ: SALIR", 1, RGB(200,190,175));
        texto(l, 52, 206, "EJ: BUSCA 170, USA UN OBJETO, ESCRIBE 190 Y CIRCULO", 1, RGB(150,200,150));
        return;
    }
    if (vs_vista == 2) {
        int ini = vs_cur - vs_cur % 8;
        par(l, 52, 36, "RESULTADOS ", vs_tot, vs_tipo == 0 ? "  (8 BITS)" : vs_tipo == 1 ? "  (16 BITS)" : "  (32 BITS)");
        if (vs_ed) {
            texto(l, 52, 52, "ESCRIBIR VALOR", 1, RGB(255,200,70));
            vs_digitos_ui(l, 52);
            if (vs_cur < vs_n) { vd_hex(t, vs_a[vs_cur]); texto(l, 52, 68, t, 1, RGB(255,215,120)); }
            texto(l, 52, 90, "FLECHAS: DIGITOS  CIRCULO: ESCRIBIR  CRUZ: ATRAS", 1, RGB(200,190,175));
            return;
        }
        for (i = 0; i < 8 && ini + i < vs_n; i++) {
            char v0[14];
            vd_dec(v0, vs_v[ini + i]);
            vs_fila(l, 52 + i * 12, ini + i == vs_cur, vs_a[ini + i], vs_tipo, vs_leer(vs_a[ini + i], vs_tipo), v0);
        }
        texto(l, 52, 152, "COLUMNA NARANJA = VALOR DE LA PASADA ANTERIOR", 1, RGB(255,170,100));
        texto(l, 52, 166, "L BAJO  R SUBIO  CUADRADO EDITAR  CIRCULO MARCAR", 1, RGB(200,190,175));
        texto(l, 52, 178, "TRIANGULO QUITAR  IZQ/DER PAGINA  START GUARDAR", 1, RGB(200,190,175));
        texto(l, 52, 190, "SELECT: MIS DIRECCIONES  CRUZ: ATRAS", 1, RGB(200,190,175));
        return;
    }
    {
        int ini = tr_cur - tr_cur % 8;
        par(l, 52, 36, "MIS DIRECCIONES ", tr_n, " DE 32");
        if (vs_ed) {
            texto(l, 52, 52, "ESCRIBIR VALOR", 1, RGB(255,200,70));
            vs_digitos_ui(l, 52);
            texto(l, 52, 90, "FLECHAS: DIGITOS  CIRCULO: ESCRIBIR  CRUZ: ATRAS", 1, RGB(200,190,175));
            return;
        }
        for (i = 0; i < 8 && ini + i < tr_n; i++) {
            Truco *q = &tr_t[ini + i];
            vs_fila(l, 52 + i * 12, ini + i == tr_cur, q->a, q->t, q->on ? q->v : vs_leer(q->a, q->t), 0);
            texto(l, 250, 52 + i * 12, q->nom, 1, RGB(255,170,100));
            texto(l, 380, 52 + i * 12, q->on ? "FIJO" : "", 1, RGB(110,230,110));
        }
        texto(l, 52, 152, "CIRCULO: FIJAR / SOLTAR (SE REESCRIBE CADA CUADRO)", 1, RGB(200,190,175));
        texto(l, 52, 164, "CUADRADO: EDITAR VALOR  TRIANGULO: BORRAR", 1, RGB(200,190,175));
        texto(l, 52, 176, "L: AGREGAR DIRECCIONES CONOCIDAS (VIDA, FILO...)", 1, RGB(200,190,175));
        texto(l, 52, 188, "R: CARGAR  START: GUARDAR (datos/trucos.txt)", 1, RGB(200,190,175));
        texto(l, 52, 200, "SELECT: VOLVER A BUSCAR  CRUZ: ATRAS", 1, RGB(200,190,175));
    }
}

#endif
