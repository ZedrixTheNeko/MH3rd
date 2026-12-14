/* Registro de lecturas del juego (IoFileMgrForUser): sirve para saber como lee data.bin
   y mas adelante redirigir esas lecturas a archivos nuestros. Se vuelca al abrir el explorador
   en grabaciones/io.txt (ultimos IO_MAX eventos). */
#ifndef IO_H
#define IO_H

#define NID_IOPEN   0x109F50BC
#define NID_IOREAD  0x6A638D83
#define NID_ILSEEK  0x27EB27B8
#define NID_ICLOSE  0x810C4BC3
#define NID_IREADA  0xA0B5A7C2
#define NID_ILSEEKA 0x1B385D8F

#define IO_MAX 2048
#define IO_FD 16
typedef struct { unsigned char op, slot; unsigned int a, b, c; } IoEv;
static IoEv io_ev[IO_MAX];
static unsigned int io_n = 0;
static int io_fd[IO_FD];
static char io_nom[IO_FD][56];
static unsigned int io_pos[IO_FD];
static int io_sig = 0;
static unsigned char io_dat[IO_FD];      /* 1 si es DATA.BIN */
static unsigned int io_dpos[256];         /* ultimas posiciones leidas de DATA.BIN (para saber que arma carga el juego) */
static unsigned int io_dn = 0;


/* cola para la grabadora v2: cada lectura/apertura se anota y grabadora() la vuelca como registros 6..9 */
#define IOQ_MAX 256
typedef struct { unsigned char op, slot, dat, fl; unsigned int pos, buf, size, ret; char nom[40]; } IoQ;
static IoQ io_q[IOQ_MAX];
static unsigned int io_qw = 0, io_qr = 0;
static int io_rec = 0;

static void io_qpush(int op, int slot, unsigned int pos, unsigned int buf, unsigned int size, unsigned int ret, const char *nom)
{
    IoQ *e;
    int i;
    if (!io_rec) return;
    if (io_qw - io_qr >= IOQ_MAX) io_qr = io_qw - IOQ_MAX + 1;
    e = &io_q[io_qw % IOQ_MAX];
    e->op = op; e->slot = slot; e->dat = io_dat[slot]; e->fl = 0;
    e->pos = pos; e->buf = buf; e->size = size; e->ret = ret;
    e->nom[0] = 0;
    if (nom) { for (i = 0; nom[i] && i < 39; i++) e->nom[i] = nom[i]; e->nom[i] = 0; }
    io_qw++;
}

static int io_slot(int fd)
{
    int i;
    for (i = 0; i < IO_FD; i++) if (io_fd[i] == fd && io_nom[i][0]) return i;
    io_sig = (io_sig + 1) % IO_FD;
    io_fd[io_sig] = fd; io_nom[io_sig][0] = 0; io_pos[io_sig] = 0;
    return io_sig;
}

static void io_log(int op, int slot, unsigned int a, unsigned int b, unsigned int c)
{
    IoEv *e = &io_ev[io_n % IO_MAX];
    e->op = op; e->slot = slot; e->a = a; e->b = b; e->c = c;
    io_n++;
}

static int hook_iopen(const char *p, int fl, int mode)
{
    int fd = sceIoOpen(p, fl, mode), s, i;
    if (fd >= 0 && p) {
        s = io_slot(fd);
        for (i = 0; p[i] && i < 55; i++) io_nom[s][i] = p[i];
        io_nom[s][i] = 0;
        io_pos[s] = 0;
        {   /* termina en DATA.BIN: carga el indice y los mods */
            int n = i;
            io_dat[s] = n >= 8 && p[n-8]=='D' && p[n-7]=='A' && p[n-6]=='T' && p[n-5]=='A' && p[n-4]=='.' &&
                        p[n-3]=='B' && p[n-2]=='I' && p[n-1]=='N';
            if (io_dat[s]) mods_cargar();
        }
        io_log('O', s, fl, 0, fd);
        io_qpush('O', s, fl, 0, 0, fd, p);
    }
    return fd;
}

static SceOff hook_ilseek(int fd, SceOff off, int wh)
{
    SceOff r = sceIoLseek(fd, off, wh);
    int s = io_slot(fd);
    io_pos[s] = (unsigned int)r;
    io_log('S', s, (unsigned int)off, wh, (unsigned int)r);
    return r;
}

static int hook_iread(int fd, void *d, unsigned int sz)
{
    int r = sceIoRead(fd, d, sz), s = io_slot(fd);
    io_log('R', s, io_pos[s], sz, r);
    io_qpush('R', s, io_pos[s], (unsigned int)d, sz, r, 0);
    if (io_dat[s]) io_dpos[io_dn++ & 255] = io_pos[s];
    if (r > 0 && io_dat[s] && mod_n > 0) mods_aplicar(s, io_pos[s], (unsigned char *)d, r);
    if (r > 0) io_pos[s] += r;
    return r;
}

static int hook_ireada(int fd, void *d, unsigned int sz)
{
    int r = sceIoReadAsync(fd, d, sz), s = io_slot(fd);
    io_log('A', s, io_pos[s], sz, r);
    io_qpush('A', s, io_pos[s], (unsigned int)d, sz, r, 0);
    if (io_dat[s]) io_dpos[io_dn++ & 255] = io_pos[s];
    io_pos[s] += sz;
    return r;
}

static int hook_ilseeka(int fd, SceOff off, int wh)
{
    int r = sceIoLseekAsync(fd, off, wh), s = io_slot(fd);
    if (wh == 0) io_pos[s] = (unsigned int)off;
    else if (wh == 1) io_pos[s] += (unsigned int)off;
    io_log('T', s, (unsigned int)off, wh, io_pos[s]);
    return r;
}

static int hook_iclose(int fd)
{
    int s = io_slot(fd);
    io_log('C', s, 0, 0, 0);
    io_qpush('C', s, 0, 0, 0, 0, 0);
    io_nom[s][0] = 0;
    return sceIoClose(fd);
}

static char io_txt[8192];
static int io_tn;
static int io_f;

static void io_c(char c) { if (io_tn >= (int)sizeof(io_txt)) { sceIoWrite(io_f, io_txt, io_tn); io_tn = 0; } io_txt[io_tn++] = c; }
static void io_h(unsigned int v) { int i; for (i = 28; i >= 0; i -= 4) io_c("0123456789ABCDEF"[(v >> i) & 15]); }
static void io_s(const char *s) { while (*s) io_c(*s++); }

/* ultimos eventos: operacion, archivo, posicion, tamano pedido, resultado */
static void io_volcar(void)
{
    unsigned int i, ini = io_n > IO_MAX ? io_n - IO_MAX : 0;
    if (!io_n) return;
    io_f = sceIoOpen(RUTA "grabaciones/" "io.txt", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (io_f < 0) return;
    io_tn = 0;
    io_s("op archivo pos/off tam/whence ret\n");
    for (i = ini; i < io_n; i++) {
        IoEv *e = &io_ev[i % IO_MAX];
        io_c(e->op); io_c(' ');
        io_s(io_nom[e->slot][0] ? io_nom[e->slot] : "?"); io_c(' ');
        io_h(e->a); io_c(' '); io_h(e->b); io_c(' '); io_h(e->c); io_c('\n');
    }
    if (io_tn) sceIoWrite(io_f, io_txt, io_tn);
    sceIoClose(io_f);
}

#endif
