/* MENU UNICO: un solo punto de entrada (SELECT + ARRIBA) con categorias segun la situacion (pueblo / caceria).
   Cada opcion abre algo que ya existe: pestanas del menu de ajustes, herramientas de TOOLS, explorador, etc. */
#ifndef MENU_H
#define MENU_H

static void elem_cicla(void);

enum { MU_PEST, MU_CAZA, MU_HR, MU_LISTA, MU_EXPL, MU_ELEM, MU_GRAB };
#define MU_PUEBLO 1
#define MU_CACERIA 2
#define MU_AMBOS 3

typedef struct { unsigned char cat, donde, acc; short arg; const char *nom, *desc; } MuItem;

static const char *const MU_CAT[4] = { "EQUIPO", "TIENDAS", "CAZADOR", "HERRAMIENTAS" };
static const char *const MU_CAT_D[4] = { "ARMAS, ELEMENTOS Y MAESTRIA", "COMPRAR CON GZ Y EN CAZA", "AJUSTES, GREMIO Y DIFICULTAD", "ARCHIVOS, MODS Y DEPURACION" };

static const MuItem MU_IT[] = {
    { 0, MU_PUEBLO,  MU_HR,   10, "ARMERIA",             "ELIGE, EDITA, COMPRA Y EQUIPA ARMAS" },
    { 0, MU_PUEBLO,  MU_HR,    7, "ARMAS PROPIAS (GZ)",  "COMPRA Y EQUIPA TUS ARMAS PROPIAS" },
    { 0, MU_PUEBLO,  MU_ELEM,  0, "ELEMENTO DEL ARMA",   "CAMBIA EL ELEMENTO DEL ARMA EQUIPADA" },
    { 0, MU_PUEBLO,  MU_PEST,  8, "MAESTRIA DE ARMA",    "NIVEL Y EXPERIENCIA POR TIPO DE ARMA" },
    { 1, MU_PUEBLO,  MU_HR,    6, "TIENDA GZ",           "OBJETOS Y ARMAS CON GZ. TRIANGULO: CATALOGO" },
    { 1, MU_CACERIA, MU_CAZA,  3, "TIENDA DE CAZA",      "COMPRA DURANTE LA MISION" },
    { 2, MU_CACERIA, MU_CAZA,  0, "ESTADO Y PODERES",    "ESTADO DEL CAZADOR Y PODERES" },
    { 2, MU_CACERIA, MU_CAZA,  2, "AJUSTES DE CAZA",     "AJUSTES RAPIDOS DURANTE LA MISION" },
    { 2, MU_CACERIA, MU_CAZA,  4, "CAMARA",              "AJUSTES DE CAMARA" },
    { 2, MU_PUEBLO,  MU_HR,    8, "DIFICULTAD",          "ELIGE LA DIFICULTAD DE LAS CACERIAS" },
    { 2, MU_PUEBLO,  MU_PEST,  2, "GREMIO",              "CLASE Y HABILIDADES" },
    { 2, MU_PUEBLO,  MU_PEST,  4, "PODERES",             "PODERES DEL CAZADOR" },
    { 2, MU_PUEBLO,  MU_PEST,  5, "LOGROS",              "LOGROS DESBLOQUEADOS" },
    { 2, MU_PUEBLO,  MU_PEST,  0, "INTERFAZ (HUD)",      "QUE SE MUESTRA EN PANTALLA" },
    { 2, MU_PUEBLO,  MU_PEST,  1, "AJUSTES DE CAZA",     "OPCIONES DE LA CACERIA" },
    { 3, MU_AMBOS,   MU_EXPL,  0, "EXPLORADOR DE ARCHIVOS", "NAVEGA POR LOS ARCHIVOS. SELECT CIERRA" },
    { 3, MU_AMBOS,   MU_GRAB,  0, "GRABADORA",           "ACTIVA O DETIENE LA GRABADORA (REC)" },
    { 3, MU_PUEBLO,  MU_PEST,  9, "TALLER DE MODS",      "MODS DE ARCHIVOS Y TALLER" },
    { 3, MU_PUEBLO,  MU_PEST,  7, "MODS (TRUCOS)",       "AJUSTES CON TRUCOS CWCHEAT" },
    { 3, MU_PUEBLO,  MU_PEST,  6, "ENVIOS",              "TRANSFERLINK ENTRE JUGADORES" },
    { 3, MU_PUEBLO,  MU_PEST,  3, "DEPURAR",             "OPCIONES DE DEPURACION" },
    { 3, MU_PUEBLO,  MU_LISTA, 0, "TODAS LAS HERRAMIENTAS", "EXTRACTOR, VOLCADOR, BAUL DE PRUEBA Y MAS" },
};
#define MU_N ((int)(sizeof(MU_IT) / sizeof(MU_IT[0])))

static int mu_on = 0, mu_nivel = 0, mu_cat = 0, mu_cur = 0, mu_vuelve = 0;

static int mu_visible(const MuItem *m) { return (m->donde & (est.en_caza ? MU_CACERIA : MU_PUEBLO)) != 0; }
static int mu_cuenta(int cat) { int i, n = 0; for (i = 0; i < MU_N; i++) if (MU_IT[i].cat == cat && mu_visible(&MU_IT[i])) n++; return n; }
/* k-esimo elemento visible de una categoria */
static const MuItem *mu_item(int cat, int k)
{
    int i, n = 0;
    for (i = 0; i < MU_N; i++) if (MU_IT[i].cat == cat && mu_visible(&MU_IT[i])) { if (n == k) return &MU_IT[i]; n++; }
    return 0;
}
/* categoria visible numero k */
static int mu_cat_vis(int k)
{
    int c, n = 0;
    for (c = 0; c < 4; c++) if (mu_cuenta(c)) { if (n == k) return c; n++; }
    return -1;
}
static int mu_ncat(void) { int c, n = 0; for (c = 0; c < 4; c++) if (mu_cuenta(c)) n++; return n; }

static void mu_abre(void) { mu_on = 1; mu_nivel = 0; mu_cur = 0; mu_cat = 0; }

static void mu_ejecuta(const MuItem *m)
{
    int k;
    mu_on = 0;
    switch (m->acc) {
    case MU_PEST:
        est.menu = 1; est.menu_caza = 0; est.cursor = est.pag = 0; arma_reescanear();
        est.pestana = m->arg; if (m->arg == 9) mods_cargar();
        break;
    case MU_CAZA:
        est.menu = 1; est.menu_caza = est.en_caza; est.cursor = 0; est.pag = m->arg; arma_reescanear();
        break;
    case MU_HR:
    case MU_LISTA:
        hr_on = 1; hr_abrir();
        if (m->acc == MU_HR) {
            for (k = 0; k < hr_nh; k++) if (hr_h[k].tipo == m->arg) break;
            if (k < hr_nh) {
                hr_cur = k; hr_vista = 1; hr_op = 0;
                if (m->arg == 10) am_abre();
                mu_vuelve = 1;
            }
        }
        break;
    case MU_EXPL: fb_on = 1; fb_abrir(); break;
    case MU_ELEM: elem_cicla(); break;
    case MU_GRAB: est.grabar = !est.grabar; if (!est.grabar) msg_t = 0; break;
    }
}

static void mu_entrada(unsigned int nuevo)
{
    if (mu_nivel == 0) {
        int n = mu_ncat();
        if (n == 0) { mu_on = 0; return; }
        if (nuevo & PSP_CTRL_UP) mu_cur = (mu_cur + n - 1) % n;
        if (nuevo & PSP_CTRL_DOWN) mu_cur = (mu_cur + 1) % n;
        if (nuevo & PSP_CTRL_CIRCLE) { mu_cat = mu_cat_vis(mu_cur); mu_nivel = 1; mu_cur = 0; }
        if (nuevo & PSP_CTRL_CROSS) mu_on = 0;
        return;
    }
    {
        int n = mu_cuenta(mu_cat);
        if (n == 0) { mu_nivel = 0; mu_cur = 0; return; }
        if (nuevo & PSP_CTRL_UP) mu_cur = (mu_cur + n - 1) % n;
        if (nuevo & PSP_CTRL_DOWN) mu_cur = (mu_cur + 1) % n;
        if (nuevo & PSP_CTRL_CIRCLE) { const MuItem *m = mu_item(mu_cat, mu_cur); if (m) mu_ejecuta(m); }
        if (nuevo & PSP_CTRL_CROSS) {
            int k, n2 = mu_ncat();
            mu_nivel = 0; mu_cur = 0;
            for (k = 0; k < n2; k++) if (mu_cat_vis(k) == mu_cat) mu_cur = k;
        }
    }
}

static void mu_ui(Lienzo *l)
{
    int i, n;
    rect(l, 0, 0, 480, 272, RGB(10, 8, 14));
    rect(l, 40, 18, 400, 236, RGB(30, 20, 22));
    rect(l, 42, 20, 396, 232, RGB(18, 14, 18));
    rect(l, 40, 18, 400, 3, RGB(255, 200, 90));
    centrado(l, 26, "MENU", 2, RGB(255, 200, 90));
    texto(l, 52, 46, est.en_caza ? "EN CACERIA" : "EN EL PUEBLO", 1, RGB(150, 200, 150));
    par(l, 340, 46, "GZ ", gz, "");
    if (mu_nivel == 0) {
        n = mu_ncat();
        for (i = 0; i < n; i++) {
            int y = 70 + i * 24, sel = i == mu_cur, c = mu_cat_vis(i);
            if (sel) { rect(l, 50, y - 5, 380, 20, RGB(70, 50, 20)); rect(l, 50, y - 5, 4, 20, RGB(255, 200, 90)); }
            texto(l, 64, y, MU_CAT[c], 2, sel ? RGB(255, 255, 255) : RGB(190, 180, 165));
            if (sel) texto(l, 52, 190, MU_CAT_D[c], 1, RGB(150, 200, 150));
        }
        centrado(l, 240, "CIRCULO ENTRAR  CRUZ CERRAR", 1, RGB(200, 190, 175));
    } else {
        n = mu_cuenta(mu_cat);
        texto(l, 52, 60, MU_CAT[mu_cat], 1, RGB(255, 170, 100));
        for (i = 0; i < n && i < 9; i++) {
            const MuItem *m = mu_item(mu_cat, i);
            int y = 78 + i * 15, sel = i == mu_cur;
            if (sel) { rect(l, 50, y - 3, 380, 14, RGB(70, 50, 20)); rect(l, 50, y - 3, 4, 14, RGB(255, 200, 90)); }
            texto(l, 60, y, m->nom, 1, sel ? RGB(255, 255, 255) : RGB(190, 180, 165));
        }
        { const MuItem *m = mu_item(mu_cat, mu_cur); if (m) texto(l, 52, 222, m->desc, 1, RGB(150, 200, 150)); }
        centrado(l, 240, "CIRCULO ABRIR  CRUZ ATRAS", 1, RGB(200, 190, 175));
    }
}

#endif
