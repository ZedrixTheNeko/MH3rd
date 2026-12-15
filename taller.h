/* TALLER DE MODS: carpetas con mod.ini (formato mhp3reload) dentro de mods/. Se activan y apagan al instante desde el menu
   (pestana TALLER), sin copiar ni reinstalar nada: el plugin lee el archivo de la carpeta cuando el juego lo pide.
   - Type="File": Files + Target (ID en hex; archivo de DATA.BIN = ID + 1, igual que los equipos).
   - Type="EquipXX" (GS LS SNS DB HMR HH LNC GL SAXE LBG HBG BOW): un solo archivo; eliges que arma reemplaza.
   - Code / Patch / armaduras: se muestran pero aun no se pueden activar (N/D).
   - Si dos mods tocan el mismo archivo, al activar uno se apaga el otro. Si el archivo no cabe en el hueco del original, avisa.
   El estado se guarda en datos/taller.txt (una linea por mod: carpeta=activo,arma). */
#ifndef TALLER_H
#define TALLER_H

#define PQ_MAX 24
#define PQ_NF 5
typedef struct {
    char dir[24], nom[30], aut[20], nota[30];
    char fil[PQ_NF][16];
    int tgt[PQ_NF];                  /* archivo de DATA.BIN de cada fichero (en armas se calcula con el arma elegida) */
    short dest;                      /* arma elegida dentro de su categoria */
    signed char nf, tipo, cat, on;   /* tipo: 0 archivos, 1 arma, 2 no soportado */
    unsigned char mal;               /* 1: no cabe o el archivo no existe */
    unsigned short uso;              /* % del hueco original que ocupa el archivo mayor */
} Pq;
static Pq pq[PQ_MAX];
static int pq_n = 0;
static const char *tl_msg_t = "";
static int tl_msg_n = 0;
static const char *const PQ_CAT[12] = { "GS", "LS", "SNS", "DB", "HMR", "HH", "LNC", "GL", "SAXE", "LBG", "HBG", "BOW" };

static int pq_min(char c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int pq_igual(const char *a, const char *b)       /* sin distinguir mayusculas; b entera */
{
    while (*b) { if (pq_min(*a) != pq_min(*b)) return 0; a++; b++; }
    return 1;
}
static void pq_copia(char *d, const char *s, int max)
{
    int i = 0;
    while (s[i] && i < max - 1) { d[i] = s[i]; i++; }
    d[i] = 0;
}
static int pq_hex(const char *s)                          /* hasta 4 cifras hex; -1 si no hay */
{
    int n = 0, i = 0;
    while (i < 4) {
        char c = s[i];
        int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (v < 0) break;
        n = n * 16 + v; i++;
    }
    return i ? n : -1;
}

/* valor de "clave=valor" dentro de [sec] (sin comillas); 0 si no esta */
static int pq_ini(const char *b, int n, const char *sec, const char *clave, char *out, int max)
{
    int i = 0, dentro = 0;
    out[0] = 0;
    while (i < n) {
        const char *ln = b + i;
        int len = 0, k;
        while (i + len < n && ln[len] != '\n') len++;
        i += len + 1;
        if (ln[0] == '[') {
            k = 1;
            while (k < len && ln[k] != ']') k++;
            { char t[24]; int j; for (j = 0; j < k - 1 && j < 23; j++) t[j] = ln[1 + j]; t[j] = 0; dentro = pq_igual(t, sec) && largo(t) == largo(sec); }
            continue;
        }
        if (!dentro) continue;
        k = 0;
        while (clave[k] && k < len && pq_min(ln[k]) == pq_min(clave[k])) k++;
        if (clave[k]) continue;
        while (k < len && ln[k] == ' ') k++;
        if (k >= len || ln[k] != '=') continue;
        k++;
        while (k < len && ln[k] == ' ') k++;
        if (k < len && ln[k] == '"') k++;
        { int j = 0; while (k < len && ln[k] != '"' && ln[k] != '\r' && j < max - 1) out[j++] = ln[k++]; out[j] = 0; }
        return 1;
    }
    return 0;
}

static int pq_tgt(const Pq *p, int i)                   /* archivo de DATA.BIN del fichero i */
{
    if (p->tipo == 1) return i == 0 ? (int)EQ_CATS[p->cat].v[p->dest].id + 1 : -1;
    return p->tgt[i];
}

static int pq_tam(const char *ruta)
{
    SceIoStat st;
    if (sceIoGetstat(ruta, &st) < 0) return -1;
    return (int)st.st_size;
}
static void pq_ruta(char *d, const Pq *p, int i)
{
    const char *r = RUTA "mods/";
    int j = 0, k;
    while (r[j]) { d[j] = r[j]; j++; }
    for (k = 0; p->dir[k]; k++) d[j++] = p->dir[k];
    d[j++] = '/';
    for (k = 0; p->fil[i][k]; k++) d[j++] = p->fil[i][k];
    d[j] = 0;
}

/* mide cuanto ocupa cada fichero frente al hueco del original */
static void pq_medir(Pq *p)
{
    int i;
    p->mal = 0; p->uso = 0;
    if (p->tipo > 1) return;
    for (i = 0; i < p->nf; i++) {
        Mod t;
        int n = pq_tgt(p, i), sz;
        unsigned int cap;
        pq_ruta(t.nom, p, i);
        sz = pq_tam(t.nom);
        if (sz < 0 || n < 0 || n >= mh_cnt) { p->mal = 1; continue; }
        t.n = n; t.size = (unsigned int)sz; t.mal = 0;
        mod_util(&t);
        cap = (mh_idx[n] - (unsigned int)mh_inicio(n)) * 2048u;
        if (t.mal) p->mal = 1;
        if (cap) { unsigned int u = t.size * 100u / cap; if (u > 999) u = 999; if (u > p->uso) p->uso = (unsigned short)u; }
    }
}

static void taller_guardar(void)
{
    static char b[PQ_MAX * 40];
    int i, n = 0, f;
    for (i = 0; i < pq_n; i++) {
        int k = 0;
        while (pq[i].dir[k]) b[n++] = pq[i].dir[k++];
        b[n++] = '=';
        b[n++] = pq[i].on ? '1' : '0';
        b[n++] = ',';
        { char t[12]; char *q = numero(t, pq[i].dest); int j; for (j = 0; t + j < q; j++) b[n++] = t[j]; }
        b[n++] = '\n';
    }
    f = sceIoOpen(RUTA "datos/" "taller.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f >= 0) { sceIoWrite(f, b, n); sceIoClose(f); }
}

static void taller_estado(void)
{
    static char b[PQ_MAX * 40 + 8];
    int f = sceIoOpen(RUTA "datos/" "taller.txt", PSP_O_RDONLY, 0777), n, i = 0;
    if (f < 0) return;
    n = sceIoRead(f, b, sizeof(b) - 1); sceIoClose(f);
    if (n <= 0) return;
    b[n] = 0;
    while (i < n) {
        char *ln = b + i;
        int len = 0, k, j;
        while (i + len < n && ln[len] != '\n') len++;
        i += len + 1;
        for (k = 0; k < len && ln[k] != '='; k++) ;
        if (k >= len) continue;
        for (j = 0; j < pq_n; j++) {
            int t = 0;
            while (t < k && pq[j].dir[t] == ln[t]) t++;
            if (t == k && !pq[j].dir[t]) {
                int v = 0, q = k + 3;
                pq[j].on = ln[k + 1] == '1';
                while (q < len && ln[q] >= '0' && ln[q] <= '9') { v = v * 10 + ln[q] - '0'; q++; }
                if (pq[j].tipo == 1 && v >= 0 && v < EQ_CATS[pq[j].cat].n) pq[j].dest = (short)v;
                if (pq[j].tipo == 2) pq[j].on = 0;
                break;
            }
        }
    }
}

/* lee mods/<carpeta>/mod.ini de cada carpeta */
static void taller_cargar(void)
{
    static char b[1536];
    int d, k;
    SceIoDirent e;
    pq_n = 0;
    if (!mh_cnt) mh_init();
    d = sceIoDopen(RUTA "mods/");
    if (d < 0) return;
    for (;;) {
        Pq *p;
        char ruta[120], v[96], tipo[24];
        int f, n, j;
        { char *z = (char *)&e; for (j = 0; j < (int)sizeof(e); j++) z[j] = 0; }
        if (sceIoDread(d, &e) <= 0) break;
        if (!(e.d_stat.st_mode & 0x1000) || e.d_name[0] == '.' || pq_n >= PQ_MAX) continue;
        for (k = 0; e.d_name[k]; k++) ;
        if (k > 22) continue;
        p = &pq[pq_n];
        { char *z = (char *)p; for (j = 0; j < (int)sizeof(*p); j++) z[j] = 0; }
        pq_copia(p->dir, e.d_name, 24);
        { const char *r = RUTA "mods/"; j = 0; while (r[j]) { ruta[j] = r[j]; j++; } for (k = 0; p->dir[k]; k++) ruta[j++] = p->dir[k]; ruta[j] = 0; }
        { const char *s = "/mod.ini"; for (k = 0; s[k]; k++) ruta[j + k] = s[k]; ruta[j + k] = 0; }
        f = sceIoOpen(ruta, PSP_O_RDONLY, 0777);
        if (f < 0) continue;
        n = sceIoRead(f, b, sizeof(b) - 1); sceIoClose(f);
        if (n <= 0) continue;
        b[n] = 0;
        if (!pq_ini(b, n, "MOD INFO", "Name", p->nom, sizeof(p->nom))) pq_copia(p->nom, p->dir, sizeof(p->nom));
        if (!pq_ini(b, n, "Author", "Name", p->aut, sizeof(p->aut))) pq_copia(p->aut, "?", sizeof(p->aut));
        pq_ini(b, n, "MOD INFO", "Type", tipo, sizeof(tipo));
        if (!pq_ini(b, n, "MOD INFO", "FilesHD", v, sizeof(v)) || !v[0]) pq_ini(b, n, "MOD INFO", "Files", v, sizeof(v));
        { int i = 0, q = 0;                                   /* ficheros separados por ; */
          while (v[q] && p->nf < PQ_NF) {
              int c = 0;
              while (v[q] && v[q] != ';' && c < 15) p->fil[p->nf][c++] = v[q++];
              p->fil[p->nf][c] = 0;
              while (v[q] && v[q] != ';') q++;
              if (v[q] == ';') q++;
              if (c) p->nf++;
              i++;
          } }
        p->tipo = 2; p->dest = 1;
        if (pq_igual(tipo, "File") && p->nf > 0) {
            char t[64]; int q = 0, i = 0;
            if (!pq_ini(b, n, "MOD INFO", "TargetHD", t, sizeof(t)) || !t[0]) pq_ini(b, n, "MOD INFO", "Target", t, sizeof(t));
            while (t[q] && i < p->nf) {
                p->tgt[i] = pq_hex(t + q);
                if (p->tgt[i] >= 0) p->tgt[i]++;
                i++;
                while (t[q] && t[q] != ';') q++;
                if (t[q] == ';') q++;
            }
            if (i >= p->nf) p->tipo = 0;
            else pq_copia(p->nota, "FALTA TARGET", sizeof(p->nota));
        } else if (pq_igual(tipo, "Equip") && p->nf == 1) {
            for (j = 0; j < 12; j++) if (pq_igual(tipo + 5, PQ_CAT[j]) && !tipo[5 + largo(PQ_CAT[j])]) break;
            if (j < 12) { p->tipo = 1; p->cat = (signed char)j; }
            else pq_copia(p->nota, "ARMADURAS: PRONTO", sizeof(p->nota));
        } else if (pq_igual(tipo, "Equip")) pq_copia(p->nota, "ARMADURAS: PRONTO", sizeof(p->nota));
        else pq_copia(p->nota, "CODIGO: NO SOPORTADO", sizeof(p->nota));
        pq_n++;
    }
    sceIoDclose(d);
    taller_estado();
    for (k = 0; k < pq_n; k++) pq_medir(&pq[k]);
}

/* mods.h la llama al final de mods_scan: mete los ficheros de los mods activos en la lista de reemplazos */
static void taller_aplicar(void)
{
    int i, j;
    for (i = 0; i < pq_n; i++) {
        Pq *p = &pq[i];
        if (!p->on || p->tipo > 1) continue;
        for (j = 0; j < p->nf; j++) {
            int n = pq_tgt(p, j);
            Mod *m;
            if (n < 0 || n >= mh_cnt || mod_n >= MOD_MAX) continue;
            m = &mods[mod_n];
            m->n = n; m->mal = 0;
            pq_ruta(m->nom, p, j);
            m->size = (unsigned int)(pq_tam(m->nom) < 0 ? 0 : pq_tam(m->nom));
            if (!m->size) continue;
            mod_util(m);
            if (m->mal) mod_mal++;
            mod_n++;
        }
    }
}

static void taller_msg(const char *m) { tl_msg_t = m; tl_msg_n = 120; }

/* ◄ ► cambian el arma, TRIANGULO salta de 10 en 10, CIRCULO activa o apaga */
static void taller_entrada(unsigned int nuevo, int fila)
{
    Pq *p;
    int i, j, a;
    if (fila < 0 || fila >= pq_n) return;
    p = &pq[fila];
    if (p->tipo == 1 && (nuevo & (PSP_CTRL_LEFT | PSP_CTRL_RIGHT | PSP_CTRL_TRIANGLE))) {
        int c = EQ_CATS[p->cat].n, paso = (nuevo & PSP_CTRL_LEFT) ? -1 : (nuevo & PSP_CTRL_TRIANGLE) ? 10 : 1;
        p->dest = (short)(((p->dest + paso) % c + c) % c);
        pq_medir(p);
        if (p->on) { taller_guardar(); mods_scan(); }
        else taller_guardar();
        return;
    }
    if (!(nuevo & PSP_CTRL_CIRCLE)) return;
    if (p->tipo > 1) { taller_msg(p->nota[0] ? p->nota : "NO SE PUEDE ACTIVAR"); return; }
    if (p->on) { p->on = 0; taller_msg("APAGADO"); }
    else {
        if (p->mal) { taller_msg(p->uso > 100 ? "NO CABE EN EL HUECO" : "FALTA UN ARCHIVO"); return; }
        p->on = 1;
        taller_msg("ACTIVADO. SE APLICA AL RECARGAR");
        for (i = 0; i < pq_n; i++) {                           /* dos mods en el mismo archivo: se queda el nuevo */
            if (i == fila || !pq[i].on || pq[i].tipo > 1) continue;
            for (a = 0; a < p->nf; a++)
                for (j = 0; j < pq[i].nf; j++)
                    if (pq_tgt(p, a) == pq_tgt(&pq[i], j)) { pq[i].on = 0; taller_msg("CHOCABAN: APAGUE EL OTRO"); a = PQ_NF; break; }
        }
    }
    taller_guardar();
    mods_scan();
}

static void taller_tab(Lienzo *l, Estado *e, int onda)
{
    int i, top, c = e->cursor;
    unsigned int dorado = RGB(255,200,90);
    if (tl_msg_n > 0) tl_msg_n--;
    if (!pq_n) {
        centrado(l, 100, "NO HAY MODS TODAVIA", 1, dorado);
        centrado(l, 116, "COPIA CARPETAS CON MOD.INI A LA CARPETA MODS", 1, RGB(215,208,195));
        centrado(l, 130, "FORMATO MHP3RELOAD: ARMAS Y ARCHIVOS", 1, RGB(215,208,195));
        centrado(l, 150, "ARMADURAS Y CODIGO LLEGARAN DESPUES", 1, RGB(160,150,135));
        return;
    }
    if (c >= pq_n) c = pq_n - 1;
    top = c - 3; if (top > pq_n - 8) top = pq_n - 8; if (top < 0) top = 0;
    for (i = top; i < top + 8 && i < pq_n; i++) {
        Pq *p = &pq[i];
        int y = 78 + (i - top) * 14, sel = i == c;
        const char *s = p->tipo > 1 ? "N/D" : p->on ? (p->mal ? "ERROR" : "SI") : "NO";
        unsigned int col = sel ? RGB(255,255,225) : RGB(180,170,155);
        unsigned int sc = p->tipo > 1 ? RGB(130,120,110) : p->on ? (p->mal ? RGB(255,150,60) : RGB(120,235,120)) : RGB(235,90,70);
        if (sel) { rect(l, 74, y - 3, 318, 13, RGB(60,14,10)); rect(l, 74, y - 3, 3, 13, RGB(255,150,40)); }
        icono(l, 80, y - 1, p->tipo == 1 ? I_ESPADA : p->tipo == 0 ? I_REINICIO : I_RAYO, 1, sel ? RGB(255,220,100) : RGB(150,125,70));
        if (sel) trazo(l, 95, y + 1, p->nom, 1, RGB(30,8,6));
        texto(l, 94, y, p->nom, 1, p->tipo > 1 ? RGB(125,115,105) : col);
        if (p->tipo < 2) rect(l, 336, y - 2, 46, 11, p->on ? (p->mal ? RGB(70,40,14) : RGB(22,64,26)) : RGB(64,22,18));
        texto(l, 359 - largo(s) * 3, y, s, 1, sc);
    }
    rect(l, 396, 78, 3, 108, RGB(50,40,34));
    if (pq_n > 8) rect(l, 396, 78 + top * 108 / pq_n, 3, 108 * 8 / pq_n, RGB(220,170,70));
    {
        Pq *p = &pq[c];
        char t[48], *q;
        if (p->tipo == 1) {
            const EqCat *k = &EQ_CATS[p->cat];
            texto(l, 82, 190, "<", 1, (e->reloj & 8) ? dorado : RGB(150,125,70));
            texto(l, 388, 190, ">", 1, (e->reloj & 8) ? dorado : RGB(150,125,70));
            centrado(l, 190, k->v[p->dest].nom, 1, dorado);
            centrado(l, 202, k->nom, 1, RGB(160,150,135));
        } else if (p->tipo == 0) {
            q = t; q = numero(q, p->nf); *q++ = ' '; *q++ = 'A'; *q++ = 'R'; *q++ = 'C'; *q++ = 'H'; *q++ = 'I'; *q++ = 'V'; *q++ = 'O'; *q++ = 'S'; *q++ = ' '; *q++ = 'E'; *q++ = 'N'; *q++ = ' '; *q++ = 'D'; *q++ = 'A'; *q++ = 'T'; *q++ = 'A'; *q = 0;
            centrado(l, 190, t, 1, dorado);
            q = t; *q++ = 'N'; *q++ = 'O'; *q++ = '.'; *q++ = ' '; q = numero(q, p->tgt[0]); *q = 0;
            centrado(l, 202, t, 1, RGB(160,150,135));
        } else centrado(l, 190, p->nota, 1, RGB(235,150,90));
        if (p->tipo < 2) {
            q = t; *q++ = 'U'; *q++ = 'S'; *q++ = 'A'; *q++ = ' '; q = numero(q, p->uso); *q++ = '%'; *q++ = ' '; *q++ = 'D'; *q++ = 'E'; *q++ = 'L'; *q++ = ' '; *q++ = 'H'; *q++ = 'U'; *q++ = 'E'; *q++ = 'C'; *q++ = 'O'; *q = 0;
            texto(l, 82, 214, t, 1, p->mal ? RGB(255,150,60) : RGB(160,150,135));
        }
        { char a[30] = "POR "; int j = 4, k; for (k = 0; p->aut[k] && j < 28; k++) a[j++] = p->aut[k]; a[j] = 0; texto(l, 330 - (largo(a) > 9 ? (largo(a) - 9) * 6 : 0), 214, a, 1, RGB(160,150,135)); }
    }
    if (tl_msg_n > 0) centrado(l, 224, tl_msg_t, 1, (e->reloj & 4) ? dorado : RGB(255,235,170));
    else centrado(l, 224, "CIRCULO: ACTIVAR   <>: ARMA   TRIANGULO: +10", 1, RGB(110,100,90));
    (void)onda;
}

#endif
