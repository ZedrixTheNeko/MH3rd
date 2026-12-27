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
    sceKernelDcacheWritebackInvalidateRange((void *)a, 4);
    sceKernelIcacheInvalidateRange((void *)a, 4);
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
/* ---------- fila del arma: tablas reales de armas en RAM (28 bytes por arma, 9 tipos de arma cuerpo a cuerpo) ---------- */
/* cada tipo tiene su tabla (direccion sacada del codigo del juego); en mi numeracion la fila empieza 4 bytes antes:
   +6 rareza-1, +8 precio/1.5, +12 indice de filo, +14 ataque, +16 defensa(u8), +17 afinidad(s8), +18/19 elemento, +20/21 estado, +22 ranuras,
   +23 especial (botella hacha espada, disparo lanza pistola, notas cornamusa) */
#define FA_FILO 0x08983060u     /* tabla de filo: 6 x u16 acumulados, 12 bytes por indice */
#define FA_EQ   0x09F4FCE6u     /* arma equipada (u16); un byte antes va el tipo */
#define FA_MAX  240
#define FA_NT   9
static const unsigned char FA_TIPO[FA_NT] = { 5, 6, 7, 8, 12, 13, 14, 16, 17 };            /* 12 = katana */
static const unsigned int FA_BASE[FA_NT] = { 0x08997AA0u, 0x089953B0u, 0x08994054u, 0x0899669Cu, 0x08997138u, 0x08992F0Cu, 0x08995E14u, 0x08994A9Cu, 0x089936ECu };
static const unsigned char FA_NF[FA_NT] = { 92, 95, 94, 97, 86, 72, 78, 83, 86 };            /* filas de cada tabla */
typedef struct { int tipo, id, atq, rar, pre, filo, def, et, ev, st, sv, ran, afi, esp, prop; unsigned char orig[28]; } FilaArma;   /* prop = viene de datos/armas/ (no se guarda en filas.txt) */
#define FA_EXTRA 36                /* filas propias extra por tipo (ids desde el numero original de filas) */
static unsigned int fa_bv[FA_NT];  /* base actual (0 = la original del juego) */
static unsigned char fa_nfv[FA_NT];
static unsigned char fa_copia[FA_NT][(97 + FA_EXTRA) * 28 + 16] __attribute__((aligned(16)));
static int fa_prop = 0, fa_reub = 0, fa_resto_n = 0;   /* propias activadas en archivo / tabla ya reubicada */
static char fa_resto[1400];                              /* lineas de armas propias guardadas mientras la reubicacion esta apagada */
static char fa_pnom[FA_NT][FA_EXTRA][24];               /* nombres de las armas propias (desde los archivos) */
static unsigned int fa_lee_dir = 0;                      /* si no es 0, fa_lee lee de esa direccion (exportador) */
static void fa_armas_inicio(void);
static FilaArma fa_e[FA_MAX], fa_d;
static int fa_n = 0, fa_sel = 0, fa_ini = 0, fa_t = 0, fa_mx[FA_NT][5];       /* maximos observados: elemento, estado, filo, rareza, especial */

static unsigned int fa_basev(int i) { return fa_bv[i] ? fa_bv[i] : FA_BASE[i]; }
static int fa_nf(int i) { return fa_nfv[i] ? fa_nfv[i] : FA_NF[i]; }
static int fa_ti(int tipo) { int i; for (i = 0; i < FA_NT; i++) if (FA_TIPO[i] == tipo) return i; return -1; }
static unsigned int fa_dir(int tipo, int id) { int i = fa_ti(tipo); return fa_basev(i < 0 ? 4 : i) - 4u + (unsigned int)id * 28u; }
static int fa_ok(void)                         /* firma: campo +4 (no editable) de 5 katanas conocidas */
{
    return *(volatile unsigned short *)(fa_dir(12, 2) + 4) == 14 && *(volatile unsigned short *)(fa_dir(12, 10) + 4) == 34 &&
           *(volatile unsigned short *)(fa_dir(12, 40) + 4) == 24 && *(volatile unsigned short *)(fa_dir(12, 5) + 4) == 20 &&
           *(volatile unsigned short *)(fa_dir(12, 35) + 4) == 22;
}
static void ar_codigo(unsigned int a, unsigned int v);
static const unsigned int FA_LUI[FA_NT][4] = {          /* por tipo: direccion del lui de cada uno de los 4 sitios (el addiu va 4 o 8 bytes despues) */
    { 0x0885CC28u, 0x0885D1C0u, 0x0885D488u, 0x0885D758u }, { 0x0885CC50u, 0x0885D1E8u, 0x0885D4ACu, 0x0885D77Cu },
    { 0x0885CC78u, 0x0885D210u, 0x0885D4D0u, 0x0885D7A0u }, { 0x0885CCA0u, 0x0885D238u, 0x0885D4F4u, 0x0885D7C4u },
    { 0x0885CD18u, 0x0885D2B0u, 0x0885D560u, 0x0885D830u }, { 0x0885CD40u, 0x0885D2D8u, 0x0885D584u, 0x0885D854u },
    { 0x0885CD68u, 0x0885D300u, 0x0885D5A8u, 0x0885D878u }, { 0x0885CD90u, 0x0885D328u, 0x0885D5CCu, 0x0885D89Cu },
    { 0x0885CDB8u, 0x0885D350u, 0x0885D5F0u, 0x0885D8C0u } };
static unsigned int fa_addiu(int t, int k) { return FA_LUI[t][k] + (k == 1 ? 4u : 8u); }
static int fa_sitio_ok(int t, int k)           /* lui r,hi ; addiu r,r,lo con la direccion de la tabla original */
{
    unsigned int l = *(volatile unsigned int *)FA_LUI[t][k], a = *(volatile unsigned int *)fa_addiu(t, k);
    return (l >> 26) == 0x0Fu && (l & 0xFFFFu) == ((FA_BASE[t] + 0x8000u) >> 16) && (a >> 26) == 9u &&
           (a & 0xFFFFu) == (FA_BASE[t] & 0xFFFFu) && ((a >> 21) & 31u) == ((l >> 16) & 31u);
}
static void fa_reubica(void)                   /* copia cada tabla con filas extra y apunta el juego a la copia (las originales quedan intactas) */
{
    unsigned int n, i, k, t;
    if (fa_reub || !fa_prop) return;
    for (t = 0; t < FA_NT; t++) {
        n = (unsigned int)fa_copia[t];
        if (n < 0x08800000u || n + sizeof(fa_copia[0]) >= 0x0C000000u) return;     /* debe estar en la RAM de usuario */
        for (k = 0; k < 4; k++) if (!fa_sitio_ok((int)t, (int)k)) return;          /* si algo no coincide no se toca nada */
    }
    for (t = 0; t < FA_NT; t++) {
        unsigned char *c = fa_copia[t];
        n = (unsigned int)c;
        for (i = 0; i < FA_NF[t] * 28u; i++) c[i] = *(volatile unsigned char *)(FA_BASE[t] + i);
        for (k = 0; k < FA_EXTRA; k++) for (i = 0; i < 28u; i++) c[(FA_NF[t] + k) * 28u + i] = c[10u * 28u + i];   /* molde: fila 10 del tipo */
        sceKernelDcacheWritebackInvalidateRange((void *)n, sizeof(fa_copia[0]));
        for (k = 0; k < 4; k++) {
            unsigned int la = FA_LUI[t][k], aa = fa_addiu((int)t, (int)k), l = *(volatile unsigned int *)la, a = *(volatile unsigned int *)aa;
            ar_codigo(la, (l & 0xFFFF0000u) | (((n + 0x8000u) >> 16) & 0xFFFFu));
            ar_codigo(aa, (a & 0xFFFF0000u) | (n & 0xFFFFu));
        }
        fa_bv[t] = n; fa_nfv[t] = (unsigned char)(FA_NF[t] + FA_EXTRA);
    }
    fa_reub = 1;
}
static void fa_prop_lee(void)
{
    char c = '0';
    int f = sceIoOpen(RUTA "datos/propias.txt", PSP_O_RDONLY, 0777);
    if (f >= 0) { sceIoRead(f, &c, 1); sceIoClose(f); }
    fa_prop = (c == '1');
}
static void fa_prop_cambia(void)
{
    int f;
    fa_prop = !fa_prop;
    sceIoMkdir(RUTA "datos", 0777);
    f = sceIoOpen(RUTA "datos/propias.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f >= 0) { sceIoWrite(f, fa_prop ? "1" : "0", 1); sceIoClose(f); }
}
static const unsigned int FA_NOM[FA_NT] = { 0x08A63EFAu, 0x08A659C3u, 0x08A67408u, 0x08A68E41u, 0x08A6CC42u, 0x08A6E29Fu, 0x08A6F51Au, 0x08A71FB7u, 0x08A73444u };   /* tabla de nombres de cada tipo (id 0 = "Nada equipado") */
static const char *fa_nombre(int tipo, int id)
{
    const unsigned char *p;
    int i = fa_ti(tipo), k;
    if (i < 0 || id < 0 || id > 200) return 0;
    if (id >= FA_NF[i]) return (id - FA_NF[i] < FA_EXTRA && fa_pnom[i][id - FA_NF[i]][0]) ? fa_pnom[i][id - FA_NF[i]] : "ARMA PROPIA";
    p = (const unsigned char *)FA_NOM[i];
    for (k = 0; k < id; k++) { int n = 0; while (*p && n < 60) { p++; n++; } if (n >= 60) return 0; p++; }
    return (*p >= 32 && *p < 127) ? (const char *)p : 0;
}
/* ---------- NOMBRES de armas propias en el juego ----------
   Los textos del juego son un archivo cargado en RAM (X): una cabecera con el numero de secciones y los desplazamientos de cada una.
   La seccion de nombres de cada tipo es [n desplazamientos u32][0xFFFFFFFF][cadenas]; el juego busca X + desplazamiento_de_seccion
   y luego el desplazamiento del id. Copio cada seccion a memoria del plugin con n+FA_EXTRA entradas (los nombres propios al final)
   y cambio SOLO la entrada de la cabecera para que apunte a la copia. Las secciones originales no se tocan. */
#define NM_MAX 5120
static unsigned char nm_buf[FA_NT][NM_MAX] __attribute__((aligned(16)));
static unsigned int nm_x = 0, nm_da[FA_NT], nm_val[FA_NT], nm_suma = 0;
static int nm_ok = 0, nm_listo = 0;
static unsigned int nm_rd(unsigned int a) { return *(volatile unsigned int *)a; }
static int nm_busca_x(void)
{
    unsigned int x, v0 = FA_NOM[0] - (FA_NF[0] + 1u) * 4u, k;
    for (x = 0x08A00000u; x < 0x08A60000u; x += 4) {
        unsigned int c = nm_rd(x);
        if (c < 8 || c > 255) continue;
        for (k = 0; k < c && k < 160; k++) if (nm_rd(x + 4 + 4 * k) == v0 - x) { nm_x = x; return 1; }
    }
    return 0;
}
static void nm_aplica(void)
{
    int t, j;
    unsigned int suma = 0, k;
    if (!fa_reub) return;
    for (t = 0; t < FA_NT; t++) for (j = 0; j < FA_EXTRA; j++) suma = suma * 31u + (unsigned char)fa_pnom[t][j][0] + (unsigned char)fa_pnom[t][j][1];
    if (nm_listo && suma == nm_suma) {                              /* ya hecho: solo vigilar que la cabecera siga apuntando a la copia */
        for (t = 0; t < FA_NT; t++) if (nm_da[t] && nm_rd(nm_da[t]) != nm_val[t]) { *(volatile unsigned int *)nm_da[t] = nm_val[t]; sceKernelDcacheWritebackInvalidateRange((void *)nm_da[t], 4); }
        return;
    }
    if (!nm_ok) { if (!nm_busca_x()) { nm_listo = 1; nm_suma = suma; return; } nm_ok = 1; }
    for (t = 0; t < FA_NT; t++) {
        unsigned int n = FA_NF[t], T = FA_NOM[t] - (n + 1u) * 4u, rel = T - nm_x, fin = 0xFFFFFFFFu, da = 0, L, i, pos, ne = n + FA_EXTRA;
        unsigned char *b = nm_buf[t];
        if (nm_rd(T + n * 4u) != 0xFFFFFFFFu || nm_rd(T) != (n + 1u) * 4u) continue;
        for (k = 0; k < nm_rd(nm_x) && k < 160; k++) {
            unsigned int v = nm_rd(nm_x + 4 + 4 * k);
            if (v == rel) da = nm_x + 4 + 4 * k;
            else if (v > rel && v < fin) fin = v;
        }
        if (!da || fin == 0xFFFFFFFFu || fin - rel > 6000u) continue;
        L = fin - rel;
        if ((ne + 1u) * 4u + (L - (n + 1u) * 4u) + FA_EXTRA * 24u > NM_MAX) continue;
        for (i = 0; i < n; i++) *(unsigned int *)(b + 4 * i) = nm_rd(T + 4 * i) + FA_EXTRA * 4u;
        *(unsigned int *)(b + 4 * ne) = 0xFFFFFFFFu;
        for (i = 0; i < L - (n + 1u) * 4u; i++) b[(ne + 1u) * 4u + i] = *(volatile unsigned char *)(T + (n + 1u) * 4u + i);
        pos = (ne + 1u) * 4u + (L - (n + 1u) * 4u);
        for (j = 0; j < FA_EXTRA; j++) {
            const char *s = fa_pnom[t][j][0] ? fa_pnom[t][j] : "Arma propia";
            *(unsigned int *)(b + 4 * (n + j)) = pos;
            for (i = 0; s[i] && i < 23; i++) b[pos++] = (unsigned char)s[i];
            b[pos++] = 0;
        }
        sceKernelDcacheWritebackInvalidateRange((void *)b, NM_MAX);
        nm_da[t] = da; nm_val[t] = (unsigned int)b - nm_x;
        *(volatile unsigned int *)da = nm_val[t];
        sceKernelDcacheWritebackInvalidateRange((void *)da, 4);
    }
    nm_listo = 1; nm_suma = suma;
}
static int fa_cl(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static void fa_lee(int tipo, int id, FilaArma *d)
{
    unsigned int a;
    int i = fa_ti(tipo);
    if (i < 0) { tipo = 12; i = 4; }
    id = fa_cl(id, 1, fa_nf(i) - 1);
    a = fa_lee_dir ? fa_lee_dir : fa_dir(tipo, id);
    d->tipo = tipo; d->id = id;
    d->rar = *(volatile unsigned short *)(a + 6);
    d->pre = (int)*(volatile unsigned int *)(a + 8);
    d->filo = *(volatile unsigned char *)(a + 12);
    d->atq = *(volatile unsigned short *)(a + 14);
    d->def = *(volatile unsigned char *)(a + 16);
    d->afi = *(volatile signed char *)(a + 17);
    d->esp = *(volatile unsigned char *)(a + 23);
    d->et = *(volatile unsigned char *)(a + 18); d->ev = *(volatile unsigned char *)(a + 19);
    d->st = *(volatile unsigned char *)(a + 20); d->sv = *(volatile unsigned char *)(a + 21);
    d->ran = *(volatile unsigned char *)(a + 22);
}
static void fa_pon(const FilaArma *d)
{
    unsigned int a = fa_dir(d->tipo, d->id);
    *(volatile unsigned short *)(a + 6) = (unsigned short)d->rar;
    *(volatile unsigned int *)(a + 8) = (unsigned int)d->pre;
    *(volatile unsigned char *)(a + 12) = (unsigned char)d->filo;
    *(volatile unsigned short *)(a + 14) = (unsigned short)d->atq;
    *(volatile unsigned char *)(a + 16) = (unsigned char)d->def;
    *(volatile signed char *)(a + 17) = (signed char)d->afi;
    *(volatile unsigned char *)(a + 23) = (unsigned char)d->esp;
    *(volatile unsigned char *)(a + 18) = (unsigned char)d->et; *(volatile unsigned char *)(a + 19) = (unsigned char)d->ev;
    *(volatile unsigned char *)(a + 20) = (unsigned char)d->st; *(volatile unsigned char *)(a + 21) = (unsigned char)d->sv;
    *(volatile unsigned char *)(a + 22) = (unsigned char)d->ran;
    sceKernelDcacheWritebackInvalidateRange((void *)a, 28);
}
static void fa_limita(FilaArma *d)             /* solo valores que el juego ya usa en alguna arma de ese tipo: no se inventan tipos ni indices */
{
    int i = fa_ti(d->tipo);
    if (i < 0) i = 4;
    d->atq = fa_cl(d->atq, 1, 999); d->et = fa_cl(d->et, 0, fa_mx[i][0]); d->ev = fa_cl(d->ev, 0, 250);
    d->st = fa_cl(d->st, 0, fa_mx[i][1]); d->sv = fa_cl(d->sv, 0, 250); d->ran = fa_cl(d->ran, 0, 3);
    d->filo = fa_cl(d->filo, 0, fa_mx[i][2]); d->def = fa_cl(d->def, 0, 99); d->rar = fa_cl(d->rar, 0, fa_mx[i][3]);
    d->afi = fa_cl(d->afi, -100, 100); d->esp = fa_cl(d->esp, 0, fa_mx[i][4]);
    d->pre = fa_cl(d->pre, 0, 200000);
}
static void fa_guardar(void)
{
    int f, i;
    sceIoMkdir(RUTA "datos", 0777);
    f = sceIoOpen(RUTA "datos/filas.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f < 0) return;
    for (i = 0; i < fa_n; i++) {
        FilaArma *e = &fa_e[i];
        if (e->prop) continue;
        hr_bn = 0;
        hr_bd(e->tipo); hr_bs(" "); hr_bd(e->id); hr_bs(" "); hr_bd(e->atq); hr_bs(" "); hr_bd(e->rar); hr_bs(" "); hr_bd(e->pre); hr_bs(" "); hr_bd(e->filo); hr_bs(" ");
        hr_bd(e->def); hr_bs(" "); hr_bd(e->et); hr_bs(" "); hr_bd(e->ev); hr_bs(" "); hr_bd(e->st); hr_bs(" "); hr_bd(e->sv); hr_bs(" "); hr_bd(e->ran); hr_bs(" "); hr_bd(e->afi + 100); hr_bs(" "); hr_bd(e->esp); hr_bs("\n");
        hr_bflush(f);
    }
    if (!fa_reub && fa_resto_n > 0) sceIoWrite(f, fa_resto, (unsigned int)fa_resto_n);
    sceIoClose(f);
}
static void fa_cargar(void)                     /* lineas de 14 numeros; las de 12 no traen afinidad ni especial, las de 11 ademas son katanas (tipo 12) */
{
    static char b[3800];
    int f = sceIoOpen(RUTA "datos/filas.txt", PSP_O_RDONLY, 0777), r, i = 0, k, n[14], c, j, ls;
    if (f < 0) return;
    r = sceIoRead(f, b, sizeof(b) - 1); sceIoClose(f);
    if (r <= 0) return;
    b[r] = 0;
    fa_resto_n = 0;
    while (b[i] && fa_n < FA_MAX) {
        ls = i;
        for (k = 0; k < 14; k++) n[k] = 0;
        c = 0;
        for (;;) {
            while (b[i] == ' ') i++;
            if (b[i] < '0' || b[i] > '9') break;
            if (c < 14) { for (; b[i] >= '0' && b[i] <= '9'; i++) n[c] = n[c] * 10 + (b[i] - '0'); c++; }
            else { while (b[i] >= '0' && b[i] <= '9') i++; }
        }
        while (b[i] && b[i] != '\n') i++;
        if (b[i]) i++;
        if (c == 11) { for (k = 11; k > 0; k--) n[k] = n[k - 1]; n[0] = 12; c = 12; }
        if (c == 12) { n[12] = (int)*(volatile signed char *)(fa_dir(n[0], n[1] > 0 ? n[1] : 1) + 17) + 100; n[13] = *(volatile unsigned char *)(fa_dir(n[0], n[1] > 0 ? n[1] : 1) + 23); c = 14; }
        if (c == 14 && !fa_reub && fa_ti(n[0]) >= 0 && n[1] >= FA_NF[fa_ti(n[0])] && n[1] < FA_NF[fa_ti(n[0])] + FA_EXTRA) {      /* arma propia con la reubicacion apagada: se conserva el texto */
            int len = i - ls;
            if (len > 0 && fa_resto_n + len + 1 < (int)sizeof(fa_resto)) {
                for (j = 0; j < len; j++) fa_resto[fa_resto_n++] = b[ls + j];
                if (fa_resto[fa_resto_n - 1] != '\n') fa_resto[fa_resto_n++] = '\n';
            }
        }
        if (c == 14 && fa_ti(n[0]) >= 0 && n[1] >= 1 && n[1] < fa_nf(fa_ti(n[0]))) {
            FilaArma *e = &fa_e[fa_n++];
            for (j = 0; j < 28; j++) e->orig[j] = *(volatile unsigned char *)(fa_dir(n[0], n[1]) + j);   /* original, antes de tocar la fila */
            e->prop = 0; e->tipo = n[0]; e->id = n[1]; e->atq = n[2]; e->rar = n[3]; e->pre = n[4]; e->filo = n[5]; e->def = n[6]; e->et = n[7]; e->ev = n[8]; e->st = n[9]; e->sv = n[10]; e->ran = n[11]; e->afi = n[12] - 100; e->esp = n[13];
            fa_limita(e);
        }
    }
}
static void fa_init(void)                       /* una sola vez, cuando la tabla es la esperada */
{
    FilaArma t;
    int ti, id;
    if (fa_ini || !fa_ok()) return;
    fa_prop_lee();
    for (ti = 0; ti < FA_NT; ti++) {
        fa_mx[ti][0] = fa_mx[ti][1] = fa_mx[ti][2] = fa_mx[ti][3] = fa_mx[ti][4] = 0;
        for (id = 1; id < FA_NF[ti]; id++) {
            fa_lee(FA_TIPO[ti], id, &t);
            if (t.et > fa_mx[ti][0]) fa_mx[ti][0] = t.et;
            if (t.st > fa_mx[ti][1]) fa_mx[ti][1] = t.st;
            if (t.filo > fa_mx[ti][2]) fa_mx[ti][2] = t.filo;
            if (t.rar > fa_mx[ti][3]) fa_mx[ti][3] = t.rar;
            if (t.esp > fa_mx[ti][4]) fa_mx[ti][4] = t.esp;
        }
        if (fa_mx[ti][0] > 12) fa_mx[ti][0] = 12;                      /* por si alguna fila trae basura */
        if (fa_mx[ti][1] > 12) fa_mx[ti][1] = 12;
        if (fa_mx[ti][2] > 60) fa_mx[ti][2] = 60;
        if (fa_mx[ti][3] > 11) fa_mx[ti][3] = 11;
        if (fa_mx[ti][4] > 40) fa_mx[ti][4] = 40;
    }
    fa_reubica();
    fa_ini = 1;
    fa_armas_inicio();
    fa_cargar();
}

/* ---------- ARMAS VIVAS: las armas propias suben de nivel con el dano que haces con ellas; cada elemento sube por separado ---------- */
#define VA_MAX 120
#define VA_NV  30
#define VA_NE  15                 /* nivel maximo de cada elemento */
typedef struct { short tipo, id; int nv, xp; short en[8]; int ex[8]; } ArmaViva;
static ArmaViva va_t[VA_MAX];
static int va_n = 0, va_ok = 0, va_sucio = 0, va_aviso_t = 0;
static const char *va_txt = "ARMA VIVA SUBE DE NIVEL!";
static int va_necesita(int nv) { return 40000 + nv * 10000; }       /* dano para pasar de nv a nv+1 */
static int va_necesita_e(int n) { return 30000 + n * 8000; }
static void va_cargar(void)
{
    static char b[9000]; int f, r, i = 0, k, x[20];
    va_ok = 1; va_n = 0;
    f = sceIoOpen(RUTA "datos/vivas.txt", PSP_O_RDONLY, 0777);
    if (f < 0) return;
    r = sceIoRead(f, b, sizeof(b) - 1); sceIoClose(f);
    if (r <= 0) return;
    b[r] = 0;
    while (b[i] && va_n < VA_MAX) {
        for (k = 0; k < 20; k++) x[k] = 0;
        for (k = 0; k < 20; k++) {
            while (b[i] == ' ') i++;
            if (b[i] < '0' || b[i] > '9') break;
            for (; b[i] >= '0' && b[i] <= '9'; i++) if (x[k] < 100000000) x[k] = x[k] * 10 + (b[i] - '0');
        }
        while (b[i] && b[i] != '\n') i++;
        if (b[i]) i++;
        if (k < 4) { if (!b[i]) break; continue; }
        va_t[va_n].tipo = (short)x[0]; va_t[va_n].id = (short)x[1]; va_t[va_n].nv = x[2] > VA_NV ? VA_NV : x[2]; va_t[va_n].xp = x[3];
        for (k = 0; k < 8; k++) { va_t[va_n].en[k] = (short)(x[4 + k] > VA_NE ? VA_NE : x[4 + k]); va_t[va_n].ex[k] = x[12 + k]; }
        va_n++;
    }
}
static void va_guardar(void)
{
    int f, i, k;
    sceIoMkdir(RUTA "datos", 0777);
    f = sceIoOpen(RUTA "datos/vivas.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f < 0) return;
    for (i = 0; i < va_n; i++) {
        hr_bn = 0; hr_bd(va_t[i].tipo); hr_bs(" "); hr_bd(va_t[i].id); hr_bs(" "); hr_bd(va_t[i].nv); hr_bs(" "); hr_bd(va_t[i].xp);
        for (k = 0; k < 8; k++) { hr_bs(" "); hr_bd(va_t[i].en[k]); }
        for (k = 0; k < 8; k++) { hr_bs(" "); hr_bd(va_t[i].ex[k]); }
        hr_bs("\n"); hr_bflush(f);
    }
    sceIoClose(f);
    va_sucio = 0;
}
static ArmaViva *va_busca(int tipo, int id, int crear)
{
    int i, k;
    if (!va_ok) va_cargar();
    for (i = 0; i < va_n; i++) if (va_t[i].tipo == tipo && va_t[i].id == id) return &va_t[i];
    if (!crear || va_n >= VA_MAX) return 0;
    va_t[va_n].tipo = (short)tipo; va_t[va_n].id = (short)id; va_t[va_n].nv = 0; va_t[va_n].xp = 0;
    for (k = 0; k < 8; k++) { va_t[va_n].en[k] = 0; va_t[va_n].ex[k] = 0; }
    return &va_t[va_n++];
}
static int va_nivel(int tipo, int id) { ArmaViva *a = va_busca(tipo, id, 0); return a ? a->nv : 0; }
static void va_aplica(void)                     /* escribe en la tabla las stats subidas de cada arma propia con nivel */
{
    int i;
    for (i = 0; i < fa_n; i++) {
        FilaArma w;
        ArmaViva *a;
        int nv, ne = 0;
        if (!fa_e[i].prop) continue;
        a = va_busca(fa_e[i].tipo, fa_e[i].id, 0);
        if (!a) continue;
        nv = a->nv;
        w = fa_e[i];
        if (w.et > 0 && w.et < 8) ne = a->en[w.et];
        if (nv <= 0 && ne <= 0) continue;
        w.atq += nv * 3;
        w.afi += nv < 20 ? nv : 20;
        w.filo += nv / 8;
        w.pre += nv * (w.pre / 15 + 100);                  /* valen mas al subir de nivel */
        if (w.et) w.ev += nv / 2 + ne * 2;                 /* el elemento sube con su propio nivel */
        fa_limita(&w);
        fa_pon(&w);
    }
}
static void va_golpe(int dmg)                   /* xp para el arma propia equipada y para su elemento actual */
{
    int tipo = *(volatile unsigned char *)(FA_EQ - 1), id = *(volatile unsigned short *)FA_EQ, i, el = 0, hay = 0;
    ArmaViva *a;
    if (dmg <= 0 || !fa_ini) return;
    for (i = 0; i < fa_n; i++) if (fa_e[i].prop && fa_e[i].tipo == tipo && fa_e[i].id == id) { hay = 1; el = fa_e[i].et; }
    if (!hay) return;
    a = va_busca(tipo, id, 1);
    if (!a) return;
    if (a->nv < VA_NV) {
        a->xp += dmg; va_sucio = 1;
        while (a->nv < VA_NV && a->xp >= va_necesita(a->nv)) {
            a->xp -= va_necesita(a->nv);
            a->nv++;
            va_txt = "ARMA VIVA SUBE DE NIVEL!"; va_aviso_t = 150;
            va_aplica();
            va_guardar();
        }
    }
    if (el > 0 && el < 8 && a->en[el] < VA_NE) {
        a->ex[el] += dmg; va_sucio = 1;
        while (a->en[el] < VA_NE && a->ex[el] >= va_necesita_e(a->en[el])) {
            a->ex[el] -= va_necesita_e(a->en[el]);
            a->en[el]++;
            va_txt = "EL ELEMENTO DEL ARMA SUBE!"; va_aviso_t = 150;
            va_aplica();
            va_guardar();
        }
    }
}
static void fa_aplica(void)                     /* cada 3 s reescribe las filas editadas (por si el juego recarga la tabla) */
{
    int i;
    if (++fa_t < 180) return;
    fa_t = 0;
    if (!fa_ini) { fa_init(); if (!fa_ini) { fa_t = 120; return; } }
    if (!fa_ok()) return;                                           /* otra version o tabla cambiada: no escribir */
    for (i = 0; i < fa_n; i++) fa_pon(&fa_e[i]);
    va_aplica();
    nm_aplica();
    if (va_sucio) va_guardar();
}
static void fa_abre(void)
{
    int tipo, id;
    fa_init();
    if (!fa_ini) return;
    tipo = *(volatile unsigned char *)(FA_EQ - 1);
    id = *(volatile unsigned short *)FA_EQ;
    if (fa_ti(tipo) < 0) { tipo = 12; id = 10; }
    fa_lee(tipo, id, &fa_d);
    fa_sel = 1;
}
static void fa_aplicar_ui(void)
{
    int i, j;
    FilaArma *e = 0;
    fa_limita(&fa_d);
    for (i = 0; i < fa_n; i++) if (fa_e[i].tipo == fa_d.tipo && fa_e[i].id == fa_d.id) e = &fa_e[i];
    if (!e) {
        if (fa_n >= FA_MAX) { vs_aviso("LLENO: RESTAURA ALGUNA"); return; }
        e = &fa_e[fa_n++];
        for (j = 0; j < 28; j++) e->orig[j] = *(volatile unsigned char *)(fa_dir(fa_d.tipo, fa_d.id) + j);
    }
    e->prop = 0; e->tipo = fa_d.tipo; e->id = fa_d.id; e->atq = fa_d.atq; e->rar = fa_d.rar; e->pre = fa_d.pre; e->filo = fa_d.filo; e->def = fa_d.def;
    e->et = fa_d.et; e->ev = fa_d.ev; e->st = fa_d.st; e->sv = fa_d.sv; e->ran = fa_d.ran; e->afi = fa_d.afi; e->esp = fa_d.esp;
    fa_pon(e);
    fa_guardar();
    vs_aviso("APLICADO Y GUARDADO");
}
static void fa_restaura(void)
{
    int i, j;
    for (i = 0; i < fa_n; i++) if (fa_e[i].tipo == fa_d.tipo && fa_e[i].id == fa_d.id) {
        unsigned int a = fa_dir(fa_d.tipo, fa_d.id);
        for (j = 0; j < 28; j++) *(volatile unsigned char *)(a + j) = fa_e[i].orig[j];
        sceKernelDcacheWritebackInvalidateRange((void *)a, 28);
        for (j = i; j + 1 < fa_n; j++) fa_e[j] = fa_e[j + 1];
        fa_n--;
        fa_guardar();
        fa_lee(fa_d.tipo, fa_d.id, &fa_d);
        vs_aviso("ARMA ORIGINAL RESTAURADA");
        return;
    }
    vs_aviso("ESTA ARMA NO TIENE CAMBIOS");
}
static int fa_base_atq(int tipo, int id)        /* ataque original del arma (antes de editarla) */
{
    int i;
    for (i = 0; i < fa_n; i++) if (fa_e[i].tipo == tipo && fa_e[i].id == id) return *(unsigned short *)(fa_e[i].orig + 14);
    return *(volatile unsigned short *)(fa_dir(tipo, id) + 14);
}
static int fa_mult100(void)                      /* dano real automatico: ataque editado / ataque original (x100) del arma equipada */
{
    int i, id, tipo, b, m;
    if (!fa_ini || fa_n == 0) return 100;
    tipo = *(volatile unsigned char *)(FA_EQ - 1);
    id = *(volatile unsigned short *)FA_EQ;
    for (i = 0; i < fa_n; i++) if (fa_e[i].tipo == tipo && fa_e[i].id == id) {
        b = *(unsigned short *)(fa_e[i].orig + 14);
        if (b <= 0) return 100;
        m = fa_e[i].atq * 100 / b;
        return m < 100 ? 100 : m > 20000 ? 20000 : m;
    }
    return 100;
}
static void ar_aplica(void);
static void tr_aplica(void)                    /* se llama cada cuadro: las direcciones congeladas se reescriben */
{
    int i;
    for (i = 0; i < tr_n; i++) if (tr_t[i].on) vs_poke(tr_t[i].a, tr_t[i].t, tr_t[i].v);
    ar_aplica();
    fa_aplica();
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
    else if (ar_sel == 3) { int v = id, ti = fa_ti(*(volatile unsigned char *)(AR_ID - 1)); ar_flecha(nuevo, &v, 1, ti >= 0 ? FA_NF[ti] - 1 : id, 1); if (v != id) vs_poke(AR_ID, 1, (unsigned int)v); }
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

static int *fa_campo(int s)
{
    FilaArma *d = &fa_d;
    return s == 0 ? &d->id : s == 1 ? &d->atq : s == 2 ? &d->afi : s == 3 ? &d->et : s == 4 ? &d->ev : s == 5 ? &d->st : s == 6 ? &d->sv : s == 7 ? &d->ran : s == 8 ? &d->filo : s == 9 ? &d->def : s == 10 ? &d->rar : s == 11 ? &d->pre : &d->esp;
}
static void fa_entrada(unsigned int nuevo)
{
    int *c, antes, pq, gr;
    if (nuevo & PSP_CTRL_CROSS) { vs_on = 0; return; }
    if (!fa_ini) return;
    if ((nuevo & PSP_CTRL_UP) && fa_sel > 0) fa_sel--;
    if ((nuevo & PSP_CTRL_DOWN) && fa_sel < 12) fa_sel++;
    if (fa_sel == 0) {                                          /* fila 1: IZQ/DER = arma, L/R = tipo de arma */
        int ti = fa_ti(fa_d.tipo), id = fa_d.id;
        if (nuevo & PSP_CTRL_LEFT) id--;
        if (nuevo & PSP_CTRL_RIGHT) id++;
        if (nuevo & PSP_CTRL_LTRIGGER) ti = (ti + FA_NT - 1) % FA_NT;
        if (nuevo & PSP_CTRL_RTRIGGER) ti = (ti + 1) % FA_NT;
        if (ti != fa_ti(fa_d.tipo) || id != fa_d.id) fa_lee(FA_TIPO[ti], id, &fa_d);
    } else {
        c = fa_campo(fa_sel); antes = *c;
        pq = fa_sel == 11 ? 100 : fa_sel == 2 ? 5 : 1; gr = fa_sel == 11 ? 1000 : 10;
        if (nuevo & PSP_CTRL_LEFT) *c -= pq;
        if (nuevo & PSP_CTRL_RIGHT) *c += pq;
        if (nuevo & PSP_CTRL_LTRIGGER) *c -= gr;
        if (nuevo & PSP_CTRL_RTRIGGER) *c += gr;
        if (*c != antes) fa_limita(&fa_d);
    }
    if (nuevo & PSP_CTRL_SELECT) { int t = *(volatile unsigned char *)(FA_EQ - 1), id = *(volatile unsigned short *)FA_EQ; if (fa_ti(t) >= 0) fa_lee(t, id, &fa_d); }
    if (nuevo & PSP_CTRL_TRIANGLE) fa_lee(fa_d.tipo, fa_d.id, &fa_d);
    if (nuevo & PSP_CTRL_CIRCLE) fa_aplicar_ui();
    if (nuevo & PSP_CTRL_SQUARE) fa_restaura();
    if (nuevo & PSP_CTRL_START) {
        int i = fa_ti(fa_d.tipo);
        if (i >= 0 && fa_d.id >= 1 && fa_d.id < fa_nf(i)) {
            *(volatile unsigned char *)(FA_EQ - 1) = (unsigned char)fa_d.tipo;
            *(volatile unsigned short *)FA_EQ = (unsigned short)fa_d.id;
            sceKernelDcacheWritebackInvalidateRange((void *)(FA_EQ - 1), 4);
            vs_aviso("EQUIPADA: ABRE Y CIERRA EL EQUIPO");
        }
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
    if (vs_vista == 5) { fa_entrada(nuevo); return; }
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
static const char *fa_net(int n, int est)
{
    static char t[12];
    if (n == 0) return "NADA";
    if (!est) { if (n == 1) return "FUEGO"; if (n == 2) return "AGUA"; if (n == 3) return "TRUENO"; if (n == 4) return "DRAGON"; if (n == 5) return "HIELO?"; }
    else { if (n == 1) return "VENENO"; if (n == 2) return "PARALISIS?"; if (n == 3) return "SUENO?"; }
    t[0] = 'T'; t[1] = 'I'; t[2] = 'P'; t[3] = 'O'; t[4] = ' '; vd_dec(t + 5, (unsigned int)n);
    return t;
}
static void fa_num(char *t, int v)               /* numero con signo */
{
    if (v < 0) { t[0] = '-'; vd_dec(t + 1, (unsigned int)(-v)); } else vd_dec(t, (unsigned int)v);
}
static const char *fa_esp_nom(int tipo)
{
    return tipo == 13 ? "BOTELLA" : tipo == 14 ? "DISPARO" : tipo == 17 ? "NOTAS" : "ESPECIAL (NO USA)";
}
static void fa_ui(Lienzo *l)
{
    static const char *ET[12] = { "TIPO / ARMA", "ATAQUE", "AFINIDAD %", "ELEMENTO", "VALOR ELEMENTO", "ESTADO", "VALOR ESTADO", "RANURAS", "FILO (INDICE)", "DEFENSA +", "RAREZA", "PRECIO" };
    static const unsigned int FC[6] = { RGB(220,50,50), RGB(240,130,30), RGB(240,220,50), RGB(90,200,70), RGB(70,120,235), RGB(240,240,240) };
    FilaArma o, *d = &fa_d;
    int v[13], w[13], i, y, k, p = 0;
    char t[16];
    const char *nm;
    unsigned int a;
    texto(l, 52, 26, "FORJA: FILA DEL ARMA (PREVIA)", 1, RGB(255,200,70));
    if (!fa_ini) {
        texto(l, 52, 60, "TABLA DE ARMAS NO RECONOCIDA", 1, RGB(230,110,110));
        texto(l, 52, 76, "ENTRA A LA PARTIDA Y VUELVE A ABRIR", 1, RGB(200,190,175));
        texto(l, 52, 92, "CRUZ: SALIR", 1, RGB(200,190,175));
        return;
    }
    fa_lee(d->tipo, d->id, &o);
    v[0] = d->id; v[1] = d->atq; v[2] = d->afi; v[3] = d->et; v[4] = d->ev; v[5] = d->st; v[6] = d->sv; v[7] = d->ran; v[8] = d->filo; v[9] = d->def; v[10] = d->rar + 1; v[11] = d->pre * 3 / 2; v[12] = d->esp;
    w[0] = o.id; w[1] = o.atq; w[2] = o.afi; w[3] = o.et; w[4] = o.ev; w[5] = o.st; w[6] = o.sv; w[7] = o.ran; w[8] = o.filo; w[9] = o.def; w[10] = o.rar + 1; w[11] = o.pre * 3 / 2; w[12] = o.esp;
    nm = fa_nombre(d->tipo, d->id);
    texto(l, 52, 38, nm ? nm : "(SIN NOMBRE)", 1, RGB(150,200,150));
    for (i = 0; i < 13; i++) {
        unsigned int col = v[i] != w[i] ? RGB(255,215,60) : RGB(235,230,215);
        y = 52 + i * 11;
        if (i == fa_sel) rect(l, 50, y - 2, 214, 11, RGB(30,70,110));
        texto(l, 54, y, i == 12 ? fa_esp_nom(d->tipo) : ET[i], 1, i == fa_sel ? RGB(255,255,255) : RGB(200,190,175));
        if (i == 0) { vd_dec(t, (unsigned int)d->tipo); texto(l, 156, y, t, 1, RGB(235,230,215)); vd_dec(t, (unsigned int)d->id); texto(l, 190, y, t, 1, col); }
        else if (i == 3) texto(l, 156, y, fa_net(v[i], 0), 1, col);
        else if (i == 5) texto(l, 156, y, fa_net(v[i], 1), 1, col);
        else { fa_num(t, v[i]); texto(l, 156, y, t, 1, col); }
    }
    /* vista previa: como quedaria el arma */
    rect(l, 272, 52, 160, 150, RGB(18,22,30));
    texto(l, 278, 56, "ATAQUE", 1, RGB(120,160,220));
    vd_dec(t, (unsigned int)d->atq); texto(l, 340, 56, t, 2, d->atq != o.atq ? RGB(255,215,60) : RGB(255,255,255));
    texto(l, 278, 78, "FILO", 1, RGB(120,160,220));
    rect(l, 277, 90, 132, 10, RGB(0,0,0));
    a = FA_FILO + (unsigned int)d->filo * 12u;
    for (k = 0; k < 6; k++) {
        int c = *(volatile unsigned short *)(a + k * 2), x1 = c * 130 / 400;
        if (x1 > 130) x1 = 130;
        if (x1 > p) { rect(l, 278 + p, 91, x1 - p, 8, FC[k]); p = x1; }
    }
    texto(l, 278, 106, "RANURA", 1, RGB(120,160,220));
    for (k = 0; k < 3; k++) texto(l, 340 + k * 14, 106, k < d->ran ? "O" : "-", 1, RGB(235,230,215));
    texto(l, 278, 120, "AFINIDAD", 1, RGB(120,160,220)); fa_num(t, d->afi); texto(l, 348, 120, t, 1, RGB(235,230,215)); texto(l, 380, 120, "%", 1, RGB(235,230,215));
    texto(l, 278, 134, fa_net(d->et, 0), 1, RGB(235,230,215));
    if (d->et) { vd_dec(t, (unsigned int)d->ev); texto(l, 350, 134, t, 1, RGB(235,230,215)); }
    texto(l, 278, 148, fa_net(d->st, 1), 1, RGB(235,230,215));
    if (d->st) { vd_dec(t, (unsigned int)d->sv); texto(l, 350, 148, t, 1, RGB(235,230,215)); }
    texto(l, 278, 162, "RARO-", 1, RGB(120,160,220)); vd_dec(t, (unsigned int)d->rar + 1); texto(l, 326, 162, t, 1, RGB(235,230,215));
    texto(l, 360, 162, "DEF+", 1, RGB(120,160,220)); vd_dec(t, (unsigned int)d->def); texto(l, 396, 162, t, 1, RGB(235,230,215));
    texto(l, 278, 174, "AMARILLO = CAMBIO SIN APLICAR", 1, RGB(255,215,60));
    {
        int b = fa_base_atq(d->tipo, d->id), m = b > 0 ? d->atq * 100 / b : 100;
        if (m < 100) m = 100;
        if (m > 20000) m = 20000;
        texto(l, 278, 188, "DANO REAL X", 1, RGB(120,160,220));
        vd_dec(t, (unsigned int)(m / 100)); texto(l, 356, 188, t, 1, RGB(255,255,255));
        t[0] = '.'; t[1] = (char)('0' + (m / 10) % 10); t[2] = (char)('0' + m % 10); t[3] = 0;
        texto(l, 356 + 9 * (m >= 10000 ? 3 : m >= 1000 ? 2 : 1), 188, t, 1, RGB(255,255,255));
    }
    texto(l, 52, 210, "ARRIBA/ABAJO FILA  IZQ/DER +-1  L/R +-10 (FILA 1: TIPO)", 1, RGB(200,190,175));
    texto(l, 52, 222, "CIRCULO: APLICAR  TRIANGULO: DESHACER", 1, RGB(200,190,175));
    texto(l, 52, 234, "CUADRADO: RESTAURAR  SELECT: EQUIPADA  START: EQUIPAR ESTA", 1, RGB(200,190,175));
    texto(l, 52, 246, fa_reub ? "ARMAS PROPIAS: ID DESDE EL ULTIMO+1 (20 POR TIPO)" : "CRUZ: SALIR (NADA SE APLICA SIN CIRCULO)", 1, RGB(150,200,150));
}
static void vs_ui(Lienzo *l)
{
    int i;
    char t[16];
    if (vs_vista == 4) { ar_ui(l); return; }
    if (vs_vista == 5) { fa_ui(l); return; }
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
