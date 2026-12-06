/* TransferLink: codigos para pasar objetos y zenny entre jugadores.
   Solo funciones puras (sin PSP), se prueban en el PC. */
#ifndef ENLACE_H
#define ENLACE_H

static const char CRK[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";

typedef struct {
    int serie, usos, id, n, zen;      /* serie 16 bits, usos 1..9, objeto, cantidad, zenny */
    unsigned int dest;                /* huella (24 bits) del nombre del destinatario */
    char de[16];                      /* remitente, MAYUSCULAS, hasta 12 letras */
    unsigned int llave;               /* identifica el codigo en usados.bin */
} Enlace;

static unsigned int tl_hash(const unsigned char *s, int n, unsigned int seed)
{
    unsigned int h = seed ^ 2166136261u;
    int i;
    for (i = 0; i < n; i++) { h ^= s[i]; h *= 16777619u; }
    return h;
}

/* huella del nombre: solo letras y numeros, sin importar mayusculas */
static unsigned int tl_hnombre(const char *s)
{
    unsigned char t[24];
    int n = 0;
    for (; *s && n < 20; s++) {
        unsigned char c = (unsigned char)*s;
        if (c >= 'a' && c <= 'z') c -= 32;
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) t[n++] = c;
    }
    return tl_hash(t, n, 0x5A17) & 0xFFFFFF;
}

static unsigned int tl_suma(const unsigned char *b, int n)
{
    unsigned int h = tl_hash(b, n, 0x4D48);
    return (h ^ (h >> 16)) & 0xFFFF;
}

/* escribe el codigo en out (con fin 0) y devuelve su largo */
static int tl_codificar(char *out, const Enlace *e)
{
    unsigned char b[40];
    int n = 0, i, k = 0, bits = 0;
    unsigned int acc = 0, cs;
    int ln = 0;
    while (e->de[ln] && ln < 12) ln++;
    b[n++] = e->serie >> 8; b[n++] = e->serie;
    b[n++] = e->usos;
    b[n++] = e->id >> 8; b[n++] = e->id;
    b[n++] = e->n;
    b[n++] = e->zen >> 16; b[n++] = e->zen >> 8; b[n++] = e->zen;
    b[n++] = e->dest >> 16; b[n++] = e->dest >> 8; b[n++] = e->dest;
    b[n++] = ln;
    for (i = 0; i < ln; i++) b[n++] = (unsigned char)e->de[i];
    cs = tl_suma(b, n);
    b[n++] = cs >> 8; b[n++] = cs;
    for (i = 0; i < n; i++) {
        acc = (acc << 8) | b[i];
        bits += 8;
        while (bits >= 5) {
            out[k++] = CRK[(acc >> (bits - 5)) & 31];
            bits -= 5;
        }
        acc &= (1u << bits) - 1;
    }
    if (bits > 0) out[k++] = CRK[(acc << (5 - bits)) & 31];
    out[k] = 0;
    return k;
}

static int tl_valor(char c)
{
    int i;
    if (c >= 'a' && c <= 'z') c -= 32;
    if (c == 'O') c = '0';
    if (c == 'I' || c == 'L') c = '1';
    for (i = 0; i < 32; i++) if (CRK[i] == c) return i;
    return -1;
}

/* 0 = bien, 1 = formato raro, 2 = comprobacion mala (error al escribir) */
static int tl_decodificar(const char *s, Enlace *e)
{
    unsigned char b[48];
    int n = 0, bits = 0, i, ln, nch = 0;
    unsigned int acc = 0, cs;
    for (; *s; s++) {
        int v;
        if (*s == ' ' || *s == '-' || *s == '.' || *s == ',') continue;
        v = tl_valor(*s);
        if (v < 0) return 1;
        nch++;
        acc = (acc << 5) | v;
        bits += 5;
        if (bits >= 8) {
            if (n >= 47) return 1;
            b[n++] = (acc >> (bits - 8)) & 255;
            bits -= 8;
            acc &= (1u << bits) - 1;
        }
    }
    if (nch < 20 || n < 15) return 1;
    ln = b[12];
    if (ln > 12 || n != 13 + ln + 2) return 1;
    cs = tl_suma(b, n - 2);
    if (cs != (unsigned int)((b[n - 2] << 8) | b[n - 1])) return 2;
    e->serie = (b[0] << 8) | b[1];
    e->usos = b[2];
    e->id = (b[3] << 8) | b[4];
    e->n = b[5];
    e->zen = (b[6] << 16) | (b[7] << 8) | b[8];
    e->dest = ((unsigned int)b[9] << 16) | (b[10] << 8) | b[11];
    for (i = 0; i < ln; i++) e->de[i] = (b[13 + i] >= 32 && b[13 + i] < 127) ? b[13 + i] : '?';
    e->de[ln] = 0;
    e->llave = tl_hash(b, n - 2, 0x1F2E);
    if (e->usos < 1 || e->usos > 9) return 1;
    return 0;
}

#endif
