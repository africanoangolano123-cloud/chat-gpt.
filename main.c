/* Arena Gladiador - versao 8: personagem e armas, tetos fixos, texturas, formas redondas, arena redonda, casas, torre, movimento, camara e colisoes */
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspgu.h>
#include <pspgum.h>
#include <math.h>

PSP_MODULE_INFO("ArenaGladiador", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#define ARENA 32.0f   /* raio da arena */
#define RAIO  0.45f   /* raio do jogador */
#define DEGRAU 0.45f  /* altura que se sobe sem saltar */
#define RGB(r,g,b) (0xFF000000u | ((b) << 16) | ((g) << 8) | (r))

static unsigned int __attribute__((aligned(16))) lista[786432];
static volatile int sair = 0;

typedef struct { unsigned int cor; float x, y, z; } Vertice;
/* bloco solido: centro (x,z), meias larguras, altura da base e do topo */
typedef struct { float x, z, lx, lz, base, topo; unsigned int cor; int tipo; } Bloco;
static int mapa = 1, tipo_atual = 0, uv_face = 0;   /* mapa 0 = arena, 1 = armazem */
enum { T_NADA, T_CAIXA, T_CONTENTOR };
static unsigned int __attribute__((aligned(16))) tex_pedra[64 * 64];
static unsigned int __attribute__((aligned(16))) tex_madeira[64 * 64];
static unsigned int __attribute__((aligned(16))) tex_lisa[8 * 8];
static unsigned int __attribute__((aligned(16))) tex_chapa[64 * 64];
static unsigned int __attribute__((aligned(16))) tex_caixa[64 * 64];
#define FORMATO (GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D)

typedef struct { float u, v; unsigned int cor; float x, y, z; } VerticeTex;

static unsigned int sombra(unsigned int c, float f)
{
    int r = (int)((c & 255) * f), g = (int)(((c >> 8) & 255) * f), b = (int)(((c >> 16) & 255) * f);
    return RGB(r, g, b);
}

static void usar_textura(const unsigned int *t)
{
    int lado = (t == tex_lisa) ? 8 : 64;
    sceGuTexImage(0, lado, lado, lado, t);
}

static void vert(VerticeTex *p, float u, float v, unsigned int cor, float x, float y, float z)
{
    p->u = u; p->v = v; p->cor = cor; p->x = x; p->y = y; p->z = z;
}

/* Caixa com base em y, centro (x,z) e meias larguras (lx,lz) */
static void caixa(float x, float y, float z, float lx, float h, float lz, unsigned int cor)
{
    static const unsigned char faces[6][4] = {
        {4,5,7,6}, {0,1,3,2}, {1,3,7,5}, {0,2,6,4}, {2,3,7,6}, {0,1,5,4}
    };
    static const float luz[6] = { 1.0f, 0.45f, 0.85f, 0.65f, 0.75f, 0.55f };
    static const int ordem[6] = { 0,1,2, 0,2,3 };
    static const int cu[4] = { 0,1,1,0 }, cv[4] = { 0,0,1,1 };
    VerticeTex *v = (VerticeTex *)sceGuGetMemory(36 * sizeof(VerticeTex));
    int f, i, n = 0;

    for (f = 0; f < 6; f++) {
        float largo = (f < 2) ? 2 * lx : (f < 4) ? 2 * lz : 2 * lx;
        float alto  = (f < 2) ? 2 * lz : h;
        for (i = 0; i < 6; i++) {
            int q = ordem[i], k = faces[f][q];
            vert(&v[n++], uv_face ? cu[q] : cu[q] * largo * 0.5f, uv_face ? cv[q] : cv[q] * alto * 0.5f, sombra(cor, luz[f]),
                 x + ((k & 1) ? lx : -lx), y + ((k & 4) ? h : 0), z + ((k & 2) ? lz : -lz));
        }
    }
    sceGumDrawArray(GU_TRIANGLES, FORMATO, 36, 0, v);
}

/* cilindro/cone de 8 lados, da altura y ate y+h, com raio r1 em baixo e r2 em cima */
static void cilindro(float x, float y, float z, float r1, float r2, float h, unsigned int cor)
{
    VerticeTex *v = (VerticeTex *)sceGuGetMemory(8 * 9 * sizeof(VerticeTex));
    int i, n = 0;
    for (i = 0; i < 8; i++) {
        float a = i * GU_PI / 4, b = (i + 1) * GU_PI / 4;
        float ax = sinf(a), az = cosf(a), bx = sinf(b), bz = cosf(b);
        unsigned int ca = sombra(cor, 0.7f + 0.3f * sinf(a + 0.8f));
        unsigned int cb = sombra(cor, 0.7f + 0.3f * sinf(b + 0.8f));
        vert(&v[n++], i * 0.25f, 0, ca, x + ax * r1, y, z + az * r1);
        vert(&v[n++], (i + 1) * 0.25f, 0, cb, x + bx * r1, y, z + bz * r1);
        vert(&v[n++], (i + 1) * 0.25f, h * 0.5f, cb, x + bx * r2, y + h, z + bz * r2);
        vert(&v[n++], i * 0.25f, 0, ca, x + ax * r1, y, z + az * r1);
        vert(&v[n++], (i + 1) * 0.25f, h * 0.5f, cb, x + bx * r2, y + h, z + bz * r2);
        vert(&v[n++], i * 0.25f, h * 0.5f, ca, x + ax * r2, y + h, z + az * r2);
        vert(&v[n++], 0, 0, cor, x, y + h, z);                 /* tampa */
        vert(&v[n++], 1, 0, cor, x + ax * r2, y + h, z + az * r2);
        vert(&v[n++], 1, 1, cor, x + bx * r2, y + h, z + bz * r2);
    }
    sceGumDrawArray(GU_TRIANGLES, FORMATO, n, 0, v);
}

/* elipsoide de malha triangular: formas arredondadas sem blocos */
static void elipse(float x, float y, float z, float rx, float ry, float rz, unsigned int cor)
{
    const int bandas = 10, fatias = 16;
    VerticeTex *v = (VerticeTex *)sceGuGetMemory(bandas * fatias * 6 * sizeof(VerticeTex));
    int i, j, n = 0;
    for (i = 0; i < bandas; i++) {
        float p1 = -GU_PI * 0.5f + GU_PI * i / bandas;
        float p2 = -GU_PI * 0.5f + GU_PI * (i + 1) / bandas;
        for (j = 0; j < fatias; j++) {
            float a1 = 2.0f * GU_PI * j / fatias;
            float a2 = 2.0f * GU_PI * (j + 1) / fatias;
            float x1 = cosf(p1) * sinf(a1), z1 = cosf(p1) * cosf(a1);
            float x2 = cosf(p1) * sinf(a2), z2 = cosf(p1) * cosf(a2);
            float x3 = cosf(p2) * sinf(a2), z3 = cosf(p2) * cosf(a2);
            float x4 = cosf(p2) * sinf(a1), z4 = cosf(p2) * cosf(a1);
            unsigned int c1 = sombra(cor, 0.76f + 0.20f * cosf(p1));
            unsigned int c2 = sombra(cor, 0.76f + 0.20f * cosf(p2));
            vert(&v[n++], 0, 0, c1, x + x1 * rx, y + sinf(p1) * ry, z + z1 * rz);
            vert(&v[n++], 0, 0, c1, x + x2 * rx, y + sinf(p1) * ry, z + z2 * rz);
            vert(&v[n++], 0, 0, c2, x + x3 * rx, y + sinf(p2) * ry, z + z3 * rz);
            vert(&v[n++], 0, 0, c1, x + x1 * rx, y + sinf(p1) * ry, z + z1 * rz);
            vert(&v[n++], 0, 0, c2, x + x3 * rx, y + sinf(p2) * ry, z + z3 * rz);
            vert(&v[n++], 0, 0, c2, x + x4 * rx, y + sinf(p2) * ry, z + z4 * rz);
        }
    }
    sceGumDrawArray(GU_TRIANGLES, FORMATO, n, 0, v);
}

/* bola achatada ou alongada */
static void bola(float x, float y, float z, float r, float ry, unsigned int cor)
{
    elipse(x, y, z, r, ry, r, cor);
}

/* mancha escura no chao */
static void sombra_chao(float x, float y, float z, float r)
{
    VerticeTex *v = (VerticeTex *)sceGuGetMemory(8 * 3 * sizeof(VerticeTex));
    int i, n = 0;
    for (i = 0; i < 8; i++) {
        float a = i * GU_PI / 4, b = (i + 1) * GU_PI / 4;
        vert(&v[n++], 0, 0, 0x70000000u, x, y + 0.03f, z);
        vert(&v[n++], 0, 0, 0x20000000u, x + sinf(a) * r, y + 0.03f, z + cosf(a) * r);
        vert(&v[n++], 0, 0, 0x20000000u, x + sinf(b) * r, y + 0.03f, z + cosf(b) * r);
    }
    usar_textura(tex_lisa);
    sceGuEnable(GU_BLEND);
    sceGuDepthMask(GU_TRUE);
    sceGumDrawArray(GU_TRIANGLES, FORMATO, n, 0, v);
    sceGuDepthMask(GU_FALSE);
    sceGuDisable(GU_BLEND);
}

/* divide pecas grandes: a PSP falha com triangulos muito grandes */
static void peca(float x, float y, float z, float lx, float h, float lz, unsigned int cor)
{
    int i, j, nx = (int)(lx / 1.3f) + 1, nz = (int)(lz / 1.3f) + 1;
    for (i = 0; i < nx; i++)
        for (j = 0; j < nz; j++)
            caixa(x - lx + (2 * i + 1) * lx / nx, y, z - lz + (2 * j + 1) * lz / nz,
                  lx / nx, h, lz / nz, cor);
}

/* textura de areia gerada pelo proprio jogo (sem ficheiros) */
static unsigned int __attribute__((aligned(16))) areia[64 * 64];

#define MAX_BLOCOS 220
static Bloco blocos[MAX_BLOCOS];
static int n_blocos = 0;

/* casas: centro x, z e lado da porta (+1 = direita, -1 = esquerda) */
static const float casas[4][3] = {
    {-17, -10, 1}, {-17, 10, 1}, {17, -10, -1}, {17, 10, -1}
};
static const float arvores[6][2] = {
    {-8, -18}, {8, 18}, {-25, 0}, {25, 0}, {9, -19}, {-9, 19}
};

static const float barris[8][2] = {
    {-7, 5}, {-6, 5.6f}, {7, -5}, {6, -5.6f}, {-20, -18}, {20, 18}, {13, -17}, {-13, 17}
};
static const float palmeiras[8][2] = {
    {-11, -25}, {11, -25}, {-11, 25}, {11, 25}, {-27, -9}, {27, -9}, {-27, 9}, {27, 9}
};

static void solido(float x, float z, float lx, float lz, float base, float topo, unsigned int cor)
{
    Bloco b = { x, z, lx, lz, base, topo, cor, tipo_atual };
    if (n_blocos < MAX_BLOCOS) blocos[n_blocos++] = b;
}

/* ===== MAPA: mude aqui para mover casas, caixas, etc. ===== */
static void criar_mapa(void)
{
    int i, s;
    const unsigned int pedra = RGB(150,135,110), madeira = RGB(150,105,55);

    for (i = 0; i < 4; i++) {  /* casas com porta */
        float x = casas[i][0], z = casas[i][1], d = casas[i][2];
        unsigned int c = (i & 1) ? RGB(195,170,130) : RGB(170,180,165);
        solido(x, z - 3.3f, 4.0f, 0.2f, 0, 3, c);
        solido(x, z + 3.3f, 4.0f, 0.2f, 0, 3, c);
        solido(x - d * 3.8f, z, 0.2f, 3.1f, 0, 3, c);
        solido(x + d * 3.8f, z - 2.1f, 0.2f, 1.0f, 0, 3, c);
        solido(x + d * 3.8f, z + 2.1f, 0.2f, 1.0f, 0, 3, c);
        solido(x + d * 3.8f, z, 0.2f, 1.1f, 2.4f, 3, c);     /* cima da porta */
        solido(x - d * 2.6f, z - 2.2f, 0.7f, 0.7f, 0, 1.0f, madeira);
    }

    solido(0, 0, 4.0f, 4.0f, 0, 2.0f, pedra);                 /* torre central */
    for (i = 1; i <= 4; i++) {                                /* escadas */
        float d = 4.0f + (4 - i) * 0.7f + 0.35f;
        solido(0,  d, 1.6f, 0.35f, 0, i * 0.4f, RGB(125,112,92));
        solido(0, -d, 1.6f, 0.35f, 0, i * 0.4f, RGB(125,112,92));
    }
    for (i = -1; i <= 1; i += 2)
        for (s = -1; s <= 1; s += 2)
            solido(i * 3.6f, s * 3.6f, 0.3f, 0.3f, 2.0f, 5.0f, madeira);

    /* caixas: baixas (da para saltar) e pilhas altas */
    {
        static const float c[][3] = {
            {-9,-3,1.0f}, {-9,-1.3f,2.0f}, {9,3,1.0f}, {9,1.3f,2.0f},
            {-5,13,1.0f}, {5,-13,1.0f}, {12,-1,1.0f}, {-12,1,1.0f},
            {3,21,1.0f}, {-3,-21,1.0f}
        };
        for (i = 0; i < 10; i++)
            solido(c[i][0], c[i][1], 0.8f, 0.8f, 0, c[i][2], madeira);
    }
    solido(-10, -13, 3.0f, 1.2f, 0, 2.4f, RGB(50,95,160));    /* contentores */
    solido( 10,  13, 3.0f, 1.2f, 0, 2.4f, RGB(165,55,45));
    solido( 14,  21, 1.2f, 3.0f, 0, 2.4f, RGB(50,95,160));
    solido(-14, -21, 1.2f, 3.0f, 0, 2.4f, RGB(165,55,45));
    solido( 0,  15, 2.5f, 0.4f, 0, 1.0f, pedra);              /* barreiras */
    solido( 0, -15, 2.5f, 0.4f, 0, 1.0f, pedra);

    for (i = 0; i < 6; i++)                                   /* troncos */
        solido(arvores[i][0], arvores[i][1], 0.35f, 0.35f, 0, 2.6f, 0);
    for (i = 0; i < 8; i++) {
        solido(barris[i][0], barris[i][1], 0.45f, 0.45f, 0, 1.0f, 0);
        solido(palmeiras[i][0], palmeiras[i][1], 0.3f, 0.3f, 0, 4.0f, 0);
    }
}



static void criar_textura(void)
{
    int i, j;
    static int grosso[8][8];
    unsigned int r = 12345;
#define ACASO (r = r * 1103515245u + 12345u, (r >> 16) & 255)
    for (i = 0; i < 8; i++)
        for (j = 0; j < 8; j++) grosso[i][j] = ACASO;
    for (j = 0; j < 64; j++) {
        for (i = 0; i < 64; i++) {
            int gx = i / 8, gy = j / 8, fx = i % 8, fy = j % 8;
            int a = grosso[gy][gx] * (8 - fx) + grosso[gy][(gx + 1) % 8] * fx;
            int b = grosso[(gy + 1) % 8][gx] * (8 - fx) + grosso[(gy + 1) % 8][(gx + 1) % 8] * fx;
            int manchas = (a * (8 - fy) + b * fy) / 64;      /* terra mais escura */
            int grao = ACASO;
            int v = 185 + manchas / 6 + grao / 9;            /* graos */
            if (grao > 250) v -= 75;                         /* pedrinhas */
            if (v > 255) v = 255;
            areia[j * 64 + i] = RGB(v, v, v);
        }
    }
    for (j = 0; j < 64; j++) {
        for (i = 0; i < 64; i++) {
            int fiada = j / 16, ic = (i + (fiada & 1) * 16) % 64;
            int v = 195 + ((ic / 32 + fiada * 3) % 4) * 14 + ACASO / 10;  /* blocos */
            if (j % 16 < 2 || ic % 32 < 2) v = 130;                       /* juntas */
            if (v > 255) v = 255;
            tex_pedra[j * 64 + i] = RGB(v, v, v);
            v = 210 + ((i / 16) % 2) * 20 + ACASO / 14 - ((j + (i / 16) * 7) % 9 == 0) * 35;
            if (i % 16 < 2 || j < 6 || j > 57) v = 140;                   /* tabuas e aros */
            if (v > 255) v = 255;
            tex_madeira[j * 64 + i] = RGB(v, v, v);
        }
    }
    for (j = 0; j < 64; j++) {
        for (i = 0; i < 64; i++) {
            static const int onda[8] = { 250, 255, 235, 205, 170, 160, 185, 225 };
            int v = onda[i % 8] - ACASO / 16;                /* chapa ondulada */
            int d = i - j, borda = i < 6 || i > 57 || j < 6 || j > 57;
            if (v > 255) v = 255;
            tex_chapa[j * 64 + i] = RGB(v, v, v);
            v = 195 + ACASO / 8 - ((i / 11) % 2) * 18 - (i % 11 == 0) * 60;  /* tabuas */
            if (borda || (d > -5 && d < 5)) v = 225 + ACASO / 12;             /* moldura */
            if (i == 6 || i == 57 || j == 6 || j == 57) v = 100;
            if (i < 2 || i > 61 || j < 2 || j > 61) v = 90;
            if (v > 255) v = 255;
            tex_caixa[j * 64 + i] = RGB(v, v, v);
        }
    }
    for (i = 0; i < 64; i++) tex_lisa[i] = RGB(255, 255, 255);
    sceKernelDcacheWritebackAll();
}

static void chao(void)
{
    int i, j, k;
    static const int dx[6] = {0,1,1, 0,1,0}, dz[6] = {0,0,1, 0,1,1};
    usar_textura(areia);
    for (i = -18; i < 18; i++) {
        for (j = -18; j < 18; j++) {
            VerticeTex *v;
            int r2 = i * i + j * j;
            unsigned int cor;
            if (r2 > 340) continue;
            cor = RGB(215, 175, 115);        /* areia */
            if (r2 > 30 && r2 < 42) cor = RGB(150,125,90);    /* anel no chao */
            if (r2 > 265) cor = RGB(95, 150, 65); /* relva fora */
            v = (VerticeTex *)sceGuGetMemory(6 * sizeof(VerticeTex));
            for (k = 0; k < 6; k++) {
                v[k].u = ((i & 1) + dx[k]) * 0.5f;
                v[k].v = ((j & 1) + dz[k]) * 0.5f;
                v[k].cor = cor;
                v[k].x = (i + dx[k]) * 2.0f;
                v[k].y = 0;
                v[k].z = (j + dz[k]) * 2.0f;
            }
            sceGumDrawArray(GU_TRIANGLES,
                GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 6, 0, v);
        }
    }
}

static void rodar_para(float a)
{
    ScePspFVector3 p = { sinf(a) * ARENA, 0, cosf(a) * ARENA };
    sceGumLoadIdentity();
    sceGumTranslate(&p);
    sceGumRotateY(a);   /* z local aponta para fora da arena */
}

static void arena(void)
{
    int i;
    for (i = 0; i < 64; i++) {
        unsigned int c = (i & 1) ? RGB(135,118,95) : RGB(152,134,108);
        rodar_para(i * GU_PI / 32.0f);
        peca(0, 0, 0.5f, 1.6f, 3.0f, 0.5f, c);                /* muro */
        peca(0, 0, 2.5f, 1.75f, 4.5f, 1.2f, RGB(105,95,82));  /* bancadas */
        if (i % 2 == 0)                                       /* ameias */
            caixa(0, 3.0f, 0.3f, 0.8f, 0.6f, 0.3f, c);
        if (i % 8 == 4) {                                     /* bandeiras */
            caixa(0, 1.0f, -0.05f, 0.7f, 2.8f, 0.05f, RGB(185,30,30));
            caixa(0, 2.3f, -0.12f, 0.3f, 0.6f, 0.03f, RGB(235,190,50));
        }
        if (i % 16 == 8) {                                    /* torres */
            peca(0, 0, 1.0f, 1.5f, 7.5f, 1.5f, RGB(140,122,98));
            peca(0, 7.5f, 1.0f, 2.0f, 0.5f, 2.0f, RGB(95,60,40));
            caixa(0, 8.0f, 1.0f, 1.0f, 1.2f, 1.0f, RGB(150,45,35));
        }
        if (i % 32 == 0) {                                    /* 2 entradas */
            caixa(0, 0, -0.1f, 1.8f, 3.6f, 0.1f, RGB(40,30,25));
            caixa(-2.4f, 0, -0.3f, 0.6f, 5.0f, 0.5f, RGB(110,80,55));
            caixa( 2.4f, 0, -0.3f, 0.6f, 5.0f, 0.5f, RGB(110,80,55));
            caixa(0, 4.2f, -0.3f, 3.0f, 1.0f, 0.5f, RGB(185,30,30));
        }
    }
    sceGumLoadIdentity();
}

static void arvore(float x, float z)
{
    sombra_chao(x, 0, z, 1.9f);
    cilindro(x, 0, z, 0.38f, 0.25f, 2.8f, RGB(110,80,50));
    bola(x, 3.3f, z, 1.6f, 1.1f, RGB(50,120,45));
    bola(x + 0.8f, 3.9f, z + 0.3f, 1.0f, 0.8f, RGB(70,140,50));
    bola(x - 0.7f, 4.1f, z - 0.4f, 0.9f, 0.7f, RGB(80,155,60));
}

static void palmeira(float x, float z)
{
    int i, n = 0;
    VerticeTex *v;
    float cx = x + 0.6f, cy = 5.4f;
    sombra_chao(x, 0, z, 1.3f);
    for (i = 0; i < 6; i++)                     /* tronco curvo em aneis */
        cilindro(x + i * i * 0.017f, i * 0.9f, z, 0.30f - i * 0.02f, 0.22f - i * 0.015f,
                 0.95f, RGB(140,110,70));
    v = (VerticeTex *)sceGuGetMemory(7 * 6 * sizeof(VerticeTex));
    for (i = 0; i < 7; i++) {                   /* folhas */
        float a = i * GU_PI * 2 / 7, dx = sinf(a), dz = cosf(a);
        unsigned int c = RGB(45, 125 + (i & 1) * 30, 45);
        float mx = cx + dx * 1.3f, mz = z + dz * 1.3f;
        float px = cx + dx * 2.6f, pz = z + dz * 2.6f;
        vert(&v[n++], 0, 0, c, cx, cy, z);
        vert(&v[n++], 0, 0, c, mx - dz * 0.5f, cy + 0.4f, mz + dx * 0.5f);
        vert(&v[n++], 0, 0, c, px, cy - 0.9f, pz);
        vert(&v[n++], 0, 0, c, cx, cy, z);
        vert(&v[n++], 0, 0, sombra(c, 0.7f), px, cy - 0.9f, pz);
        vert(&v[n++], 0, 0, sombra(c, 0.7f), mx + dz * 0.5f, cy + 0.4f, mz - dx * 0.5f);
    }
    sceGumDrawArray(GU_TRIANGLES, FORMATO, n, 0, v);
}

static void barril(float x, float z)
{
    sombra_chao(x, 0, z, 0.75f);
    usar_textura(tex_madeira);
    cilindro(x, 0.0f, z, 0.40f, 0.50f, 0.5f, RGB(160,110,60));
    cilindro(x, 0.5f, z, 0.50f, 0.40f, 0.5f, RGB(160,110,60));
    usar_textura(tex_lisa);
    cilindro(x, 0.18f, z, 0.47f, 0.49f, 0.08f, RGB(70,70,75));
    cilindro(x, 0.74f, z, 0.49f, 0.47f, 0.08f, RGB(70,70,75));
}

static void montanhas(void)
{
    int i;
    for (i = 0; i < 14; i++) {
        float a = i * GU_PI / 7 + 0.2f, h = 14.0f + (i * 5 % 7) * 2.0f;
        float x = sinf(a) * 60, z = cosf(a) * 60;
        cilindro(x, 0, z, 16, 9, h * 0.5f, RGB(70,115,90));
        cilindro(x, h * 0.5f, z, 9, 0.5f, h * 0.5f, RGB(95,130,120));
    }
}

static void cenario(float px, float py, float pz)
{
    int i, s;
    chao();
    usar_textura(tex_lisa);
    montanhas();
    usar_textura(tex_pedra);
    arena();
    for (i = 0; i < n_blocos; i++) {
        const Bloco *b = &blocos[i];
        if (!b->cor) continue;            /* barris e troncos: desenhados a parte */
        usar_textura(b->lx == 3.0f || b->lz == 3.0f ? tex_lisa :
                     (b->cor == RGB(150,105,55) ? tex_madeira : tex_pedra));
        peca(b->x, b->base, b->z, b->lx, b->topo - b->base, b->lz, b->cor);
        if (b->topo - b->base < 1.5f && b->lx == 0.8f)      /* tampa da caixa */
            caixa(b->x, b->topo, b->z, 0.85f, 0.08f, 0.85f, RGB(105,70,35));
        if (b->lx == 3.0f || b->lz == 3.0f)                 /* aro do contentor */
            peca(b->x, b->topo, b->z, b->lx, 0.12f, b->lz, RGB(60,60,65));
    }
    usar_textura(tex_lisa);
    for (i = 0; i < 4; i++) {
        float x = casas[i][0], z = casas[i][1], d = casas[i][2];
        for (s = -1; s <= 1; s += 2) {                      /* janelas */
            caixa(x - 2.0f, 1.2f, z + s * 3.52f, 0.7f, 1.0f, 0.03f, RGB(60,110,150));
            caixa(x + 2.0f, 1.2f, z + s * 3.52f, 0.7f, 1.0f, 0.03f, RGB(60,110,150));
        }
        caixa(x + d * 4.05f, 0, z - 1.2f, 0.06f, 2.4f, 0.1f, RGB(90,55,30));
        caixa(x + d * 4.05f, 0, z + 1.2f, 0.06f, 2.4f, 0.1f, RGB(90,55,30));
        {
            usar_textura(tex_pedra);
            peca(x, 3.0f, z, 4.4f, 0.4f, 3.9f, RGB(150,60,45));
            peca(x, 3.4f, z, 3.2f, 0.5f, 2.6f, RGB(165,70,50));
            peca(x, 3.9f, z, 1.8f, 0.5f, 1.3f, RGB(180,80,55));
            usar_textura(tex_lisa);
        }
    }
    {
        peca(0, 5.0f, 0, 4.4f, 0.4f, 4.4f, RGB(120,45,35));  /* telhado da torre */
        caixa(0, 5.4f, 0, 0.1f, 2.0f, 0.1f, RGB(60,60,60));
        caixa(0.8f, 6.6f, 0, 0.7f, 0.8f, 0.04f, RGB(185,30,30));
    }
    usar_textura(tex_lisa);
    for (i = 0; i < 6; i++) arvore(arvores[i][0], arvores[i][1]);
    for (i = 0; i < 8; i++) palmeira(palmeiras[i][0], palmeiras[i][1]);
    for (i = 0; i < 8; i++) barril(barris[i][0], barris[i][1]);
}

/* ================= MAPA 2: ARMAZEM ================= */
#define LARG 18.0f   /* metade da largura */
#define COMP 26.0f   /* metade do comprimento */

static void monte(float x, float z, int altura)   /* pilha de caixas */
{
    int i;
    tipo_atual = T_CAIXA;
    for (i = 0; i < altura; i++)
        solido(x, z, 0.6f, 0.6f, i * 1.1f, (i + 1) * 1.1f, RGB(160,122,85));
}

static void contentor(float x, float z, float lx, float lz, unsigned int cor)
{
    tipo_atual = T_CONTENTOR;
    solido(x, z, lx, lz, 0, 2.0f, cor);
}

/* mude aqui o mapa: cada linha do lado de ca tem um espelho do lado de la */
static void criar_armazem(void)
{
    int s;
    const unsigned int azul = RGB(75,135,165), laranja = RGB(185,85,50);
    for (s = -1; s <= 1; s += 2) {
        contentor(-s * 12.0f, s * 15.0f, 6.0f, 1.3f, azul);    /* fila junto a parede */
        contentor(-s *  2.0f, s * 15.0f, 4.0f, 1.3f, azul);
        contentor(-s *  2.0f, s * 11.2f, 1.3f, 2.5f, azul);    /* braco para o centro */
        monte(-s * 7.0f, s * 13.0f, 1);                        /* degraus para subir */
        monte( s * 2.6f, s * 16.9f, 1);
        monte(-s * 14.0f, s * 15.0f, 3);
        monte(-s * 2.0f, s * 10.0f, 3);
        monte(-s * 9.0f, s * 6.0f, 2);
        monte(-s * 7.8f, s * 6.0f, 1);
        monte( s * 8.0f, s * 9.0f, 1);
        monte( s * 9.2f, s * 9.0f, 2);
        monte( s * 13.0f, s * 3.0f, 2);
        monte( s * 5.0f, s * 4.5f, 2);
        monte( s * 6.2f, s * 4.5f, 2);
        monte( s * 12.0f, s * 19.0f, 1);
    }
    tipo_atual = T_CONTENTOR;   /* contentor laranja aberto: da para atravessar */
    solido(0, -1.3f, 3.2f, 0.1f, 0, 2.4f, laranja);
    solido(0,  1.3f, 3.2f, 0.1f, 0, 2.4f, laranja);
    solido(0, 0, 3.2f, 1.4f, 2.25f, 2.45f, laranja);
    tipo_atual = T_NADA;
}

/* quadrilatero dividido em pedacos, com textura */
static void painel(const float *a, const float *b, const float *c, const float *d,
                   int nu, int nv, float ru, float rv, unsigned int cor)
{
    int i, j, k, n = 0;
    static const int du[6] = {0,1,1, 0,1,0}, dv[6] = {0,0,1, 0,1,1};
    VerticeTex *v = (VerticeTex *)sceGuGetMemory(nu * nv * 6 * sizeof(VerticeTex));
    for (i = 0; i < nu; i++)
        for (j = 0; j < nv; j++)
            for (k = 0; k < 6; k++) {
                float u = (float)(i + du[k]) / nu, w = (float)(j + dv[k]) / nv, p[3];
                int e;
                for (e = 0; e < 3; e++)
                    p[e] = (a[e] * (1 - u) + b[e] * u) * (1 - w) + (d[e] * (1 - u) + c[e] * u) * w;
                vert(&v[n++], u * ru, w * rv, cor, p[0], p[1], p[2]);
            }
    sceGumDrawArray(GU_TRIANGLES, FORMATO, n, 0, v);
}

static void parede(float x0, float z0, float x1, float z1, float y0, float y1, int n, unsigned int cor)
{
    float a[3] = { x0, y0, z0 }, b[3] = { x1, y0, z1 }, c[3] = { x1, y1, z1 }, d[3] = { x0, y1, z0 };
    int nv = (int)((y1 - y0) / 2.0f) + 1;
    float comprimento = fabsf(x1 - x0) + fabsf(z1 - z0);
    painel(a, b, c, d, n, nv, comprimento * 0.5f, (y1 - y0) * 0.5f, cor);
}

static void desenhar_armazem(void)
{
    int i, j, s;
    const unsigned int viga = RGB(95,62,45);
    usar_textura(areia);                                   /* chao de cimento */
    for (i = 0; i < 6; i++)
        for (j = 0; j < 8; j++) {
            float x = -LARG + i * 6, z = -COMP + j * 6.5f;
            float a[3] = { x, 0, z }, b[3] = { x + 6, 0, z }, c[3] = { x + 6, 0, z + 6.5f }, d[3] = { x, 0, z + 6.5f };
            painel(a, b, c, d, 3, 3, 2, 2, RGB(128,124,118));
        }
    usar_textura(tex_lisa);                                /* zonas amarelas */
    for (s = -1; s <= 1; s += 2)
        for (i = 0; i < 6; i++) {
            float x = s * 11.0f, z = s * 4.0f + i * 0.8f - 2.0f;
            float a[3] = { x - 2, 0.02f, z }, b[3] = { x + 2, 0.02f, z + 0.5f };
            float c[3] = { x + 2, 0.02f, z + 0.9f }, d[3] = { x - 2, 0.02f, z + 0.4f };
            painel(a, b, c, d, 2, 1, 1, 1, RGB(190,155,45));
        }

    usar_textura(tex_chapa);
    for (s = -1; s <= 1; s += 2) {
        parede(s * LARG, -COMP, s * LARG, COMP, 0, 1.8f, 24, RGB(135,88,52));
        parede(s * LARG, -COMP, s * LARG, COMP, 1.8f, 8, 24, s < 0 ? RGB(160,162,155) : RGB(140,142,136));
        parede(-LARG, s * COMP, LARG, s * COMP, 0, 1.8f, 16, RGB(125,82,48));
        parede(-LARG, s * COMP, LARG, s * COMP, 1.8f, 8, 16, RGB(150,152,146));
        {   /* triangulo de cima e telhado */
            float a[3] = { -LARG, 8, s * COMP }, b[3] = { LARG, 8, s * COMP }, c[3] = { 0, 11, s * COMP };
            float e[3] = { s * LARG, 8, -COMP }, f[3] = { s * LARG, 8, COMP };
            float g[3] = { 0, 11, COMP }, h[3] = { 0, 11, -COMP };
            painel(a, b, c, c, 12, 2, 18, 1.5f, RGB(140,142,136));
            painel(e, f, g, h, 20, 6, 26, 9, RGB(118,110,94));
        }
        /* portao de enrolar em cada topo */
        parede(-4, s * (COMP - 0.06f), 4, s * (COMP - 0.06f), 0, 4.2f, 4, RGB(75,75,72));
        parede(-3.4f, s * (COMP - 0.12f), 3.4f, s * (COMP - 0.12f), 0, 3.6f, 1, RGB(195,195,190));
    }

    usar_textura(tex_lisa);
    for (s = -1; s <= 1; s += 2) {
        for (i = -3; i <= 3; i++)                              /* pilares */
            caixa(s * (LARG - 0.2f), 0, i * 8.0f, 0.2f, 8, 0.25f, viga);
        for (i = -3; i <= 2; i++) {                            /* janelas */
            float z = i * 8.0f + 4.0f;
            caixa(s * (LARG - 0.05f), 5.4f, z, 0.04f, 1.5f, 3.0f, RGB(225,232,235));
            caixa(s * (LARG - 0.1f), 5.4f, z, 0.04f, 1.5f, 0.08f, viga);
        }
        for (i = -1; i <= 1; i += 2)
            caixa(i * 9.0f, 5.4f, s * (COMP - 0.05f), 3.0f, 1.4f, 0.04f, RGB(225,232,235));
        for (i = -2; i <= 2; i++)                              /* faixa amarela do portao */
            caixa(i * 1.6f, 4.2f, s * (COMP - 0.1f), 0.4f, 0.25f, 0.06f, RGB(215,175,40));
    }
    for (i = -3; i <= 3; i++) {                                /* vigas do tecto */
        float z = i * 8.0f, a[3], b[3], c[3], d[3];
        peca(0, 7.85f, z, LARG, 0.25f, 0.12f, viga);
        caixa(0, 8, z, 0.12f, 3.0f, 0.12f, viga);
        for (s = -1; s <= 1; s += 2) {
            a[0] = s * LARG; a[1] = 7.7f;  a[2] = z;  b[0] = 0; b[1] = 10.7f; b[2] = z;
            c[0] = 0;        c[1] = 10.98f; c[2] = z; d[0] = s * LARG; d[1] = 7.98f; d[2] = z;
            painel(a, b, c, d, 6, 1, 1, 1, viga);
        }
    }
    for (i = -2; i <= 2; i++)                                  /* lampadas */
        for (s = -1; s <= 1; s += 2)
            caixa(s * 8.0f, 7.4f, i * 9.0f, 0.2f, 0.15f, 1.4f, RGB(255,255,235));
    caixa(LARG - 0.3f, 1.0f, 12, 0.1f, 1.3f, 0.7f, RGB(185,40,35));     /* extintores */
    caixa(-LARG + 0.3f, 0, -20, 0.1f, 2.3f, 0.7f, RGB(215,170,35));     /* porta amarela */

    for (i = 0; i < n_blocos; i++) {                           /* caixas e contentores */
        const Bloco *b = &blocos[i];
        float h = b->topo - b->base;
        if (b->tipo == T_CAIXA) {
            usar_textura(tex_caixa);
            sombra_chao(b->x, b->base, b->z, 1.0f);
            usar_textura(tex_caixa);
            uv_face = 1;
            caixa(b->x, b->base, b->z, b->lx, h, b->lz, b->cor);
            uv_face = 0;
        } else {
            usar_textura(tex_chapa);
            peca(b->x, b->base, b->z, b->lx, h, b->lz, b->cor);
            if (b->lz > 0.5f) {                                /* aro de cima */
                usar_textura(tex_lisa);
                for (s = -1; s <= 1; s += 2) {
                    peca(b->x + s * (b->lx - 0.08f), b->topo, b->z, 0.08f, 0.04f, b->lz, sombra(b->cor, 0.55f));
                    peca(b->x, b->topo, b->z + s * (b->lz - 0.08f), b->lx, 0.04f, 0.08f, sombra(b->cor, 0.55f));
                }
            }
        }
    }
    usar_textura(tex_lisa);
}

static void mira(void)   /* cruz no centro do ecra */
{
    typedef struct { unsigned int cor; short x, y, z; } V2;
    static const short p[8][2] = {
        {230,136},{236,136}, {244,136},{250,136}, {240,126},{240,132}, {240,140},{240,146}
    };
    V2 *v = (V2 *)sceGuGetMemory(8 * sizeof(V2));
    int i;
    for (i = 0; i < 8; i++) { v[i].cor = 0xFFFFFFFFu; v[i].x = p[i][0]; v[i].y = p[i][1]; v[i].z = 0; }
    sceGuDisable(GU_TEXTURE_2D);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuDrawArray(GU_LINES, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 8, 0, v);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuEnable(GU_TEXTURE_2D);
}

/* ===== armas: 0 = maos, 1 = fuzil, 2 = submetralhadora, 3 = pistola ===== */
#define N_ARMAS 4
#define MAX_ITENS 12
typedef struct { int tipo; float x, y, z; } Item;
static Item itens[MAX_ITENS];
static int tem[N_ARMAS], arma_na_mao;

static void repor_armas(float z)          /* z = linha onde o jogador comeca */
{
    int i;
    for (i = 0; i < MAX_ITENS; i++) itens[i].tipo = 0;
    tem[0] = 1; tem[1] = 1; tem[2] = 0; tem[3] = 1;
    arma_na_mao = 1;
    itens[0].tipo = 2; itens[0].x = -1.8f; itens[0].y = 0; itens[0].z = z - 3.0f;
}

/* arma ao longo do eixo z, com o punho na origem */
static void desenhar_arma(int tipo)
{
    const unsigned int preto = RGB(28,28,32), metal = RGB(70,72,80), mad = RGB(130,85,45);
    usar_textura(tex_lisa);
    if (tipo == 1) {                                        /* fuzil */
        caixa(0, -0.02f, 0.10f, 0.035f, 0.11f, 0.22f, metal);
        caixa(0, -0.05f, -0.22f, 0.03f, 0.12f, 0.12f, mad);
        caixa(0,  0.01f, 0.42f, 0.03f, 0.06f, 0.12f, mad);
        caixa(0,  0.04f, 0.65f, 0.015f, 0.03f, 0.13f, preto);
        caixa(0, -0.20f, 0.18f, 0.025f, 0.19f, 0.05f, preto);
    } else if (tipo == 2) {                                 /* submetralhadora */
        caixa(0, -0.02f, 0.10f, 0.04f, 0.12f, 0.18f, preto);
        caixa(0,  0.03f, 0.35f, 0.02f, 0.04f, 0.08f, metal);
        caixa(0, -0.23f, 0.14f, 0.025f, 0.22f, 0.035f, metal);
        caixa(0,  0.02f, -0.15f, 0.015f, 0.04f, 0.08f, metal);
    } else if (tipo == 3) {                                 /* pistola */
        caixa(0,  0.00f, 0.08f, 0.025f, 0.07f, 0.13f, metal);
        caixa(0, -0.12f, 0.00f, 0.022f, 0.13f, 0.04f, preto);
    }
}

/* membros articulados com volumes arredondados */
static void membro(float x, float y, float raiz, float dentro, float dobra,
                   float r1, float r2, float comp,
                   unsigned int cima, unsigned int baixo, int pe, unsigned int ponta)
{
    ScePspFVector3 p = { x, y, 0 }, meio = { 0, -comp * 0.5f, 0 };
    sceGumPushMatrix();
    sceGumTranslate(&p);
    sceGumRotateY(dentro);
    sceGumRotateX(raiz);
    elipse(0, -comp * 0.24f, 0, r1 * 0.92f, comp * 0.29f, r1 * 0.92f, cima);
    cilindro(0, -comp * 0.5f, 0, r1 * 0.82f, r1, comp * 0.5f, cima);
    sceGumTranslate(&meio);
    sceGumRotateX(dobra);
    elipse(0, -comp * 0.08f, 0, r2 * 1.12f, r2 * 1.15f, r2 * 1.12f, baixo);
    cilindro(0, -comp * 0.5f, 0, r2, (r1 + r2) * 0.42f, comp * 0.5f, baixo);
    if (pe) {
        elipse(0, -comp * 0.5f - 0.075f, 0.09f, 0.095f, 0.075f, 0.17f, ponta);
        elipse(0, -comp * 0.5f - 0.105f, 0.12f, 0.087f, 0.025f, 0.145f, RGB(45,45,48));
    } else {
        elipse(0, -comp * 0.5f, 0.025f, r2 * 1.30f, r2 * 1.05f, r2 * 1.20f, ponta);
        elipse(0, -comp * 0.5f - 0.015f, 0.09f, r2 * 0.85f, r2 * 0.62f, r2 * 0.45f, ponta);
    }
    sceGumPopMatrix();
}

static void boneco(float x, float y, float z, float ang, float passo, int arma, unsigned int casaco)
{
    ScePspFVector3 pos = { x, y, z };
    const unsigned int pele = RGB(150,100,70), pele_luz = RGB(180,125,90);
    const unsigned int calca = RGB(38,40,48), botas = RGB(65,55,45);
    const unsigned int escuro = RGB(35,38,45), branco = RGB(225,220,205);
    const unsigned int cabelo = RGB(28,22,18), metal = RGB(105,112,120);
    float b = sinf(passo) * 0.65f, c = cosf(passo);
    float je = passo != 0 && c < 0 ? -c * 1.0f : 0.05f;
    float jd = passo != 0 && c > 0 ?  c * 1.0f : 0.05f;
    usar_textura(tex_lisa);
    sombra_chao(x, y, z, 0.5f);
    sceGumPushMatrix();
    sceGumTranslate(&pos);
    sceGumRotateY(ang);

    /* pernas, joelhos e botas */
    membro( 0.115f, 0.88f,  b, 0, je, 0.115f, 0.075f, 0.82f, calca, calca, 1, botas);
    membro(-0.115f, 0.88f, -b, 0, jd, 0.115f, 0.075f, 0.82f, calca, calca, 1, botas);
    elipse(0, 0.88f, 0, 0.205f, 0.16f, 0.135f, calca);              /* anca */
    elipse(0, 0.99f, 0, 0.205f, 0.19f, 0.13f, escuro);              /* cintura */
    elipse(0, 1.13f, 0, 0.255f, 0.245f, 0.145f, casaco);            /* tronco */
    elipse(0, 1.30f, 0, 0.285f, 0.145f, 0.155f, casaco);            /* peito */
    elipse(0, 1.43f, 0, 0.285f, 0.095f, 0.14f, escuro);             /* ombros */
    elipse(0, 1.00f, 0.135f, 0.19f, 0.045f, 0.025f, RGB(80,65,45)); /* cinto */
    elipse(0, 1.00f, 0.162f, 0.045f, 0.045f, 0.018f, metal);       /* fivela */
    elipse(0, 1.19f, 0.145f, 0.018f, 0.17f, 0.012f, branco);       /* costura */
    elipse(0, 1.19f, -0.145f, 0.16f, 0.035f, 0.012f, escuro);      /* detalhe costas */

    /* pescoço, cabeça, orelhas e cabelo */
    elipse(0, 1.52f, 0, 0.075f, 0.12f, 0.075f, pele);
    elipse(0, 1.69f, 0.015f, 0.132f, 0.165f, 0.125f, pele);
    elipse(-0.132f, 1.69f, 0.005f, 0.035f, 0.055f, 0.035f, pele_luz);
    elipse( 0.132f, 1.69f, 0.005f, 0.035f, 0.055f, 0.035f, pele_luz);
    elipse(0, 1.805f, -0.015f, 0.137f, 0.075f, 0.13f, cabelo);    /* cabelo */
    elipse(0, 1.755f, 0.105f, 0.105f, 0.045f, 0.045f, cabelo);    /* linha do cabelo */
    elipse(-0.047f, 1.705f, 0.132f, 0.016f, 0.012f, 0.009f, RGB(20,18,16));
    elipse( 0.047f, 1.705f, 0.132f, 0.016f, 0.012f, 0.009f, RGB(20,18,16));
    elipse(0, 1.675f, 0.142f, 0.018f, 0.027f, 0.018f, pele_luz); /* nariz */
    elipse(0, 1.625f, 0.125f, 0.035f, 0.009f, 0.008f, RGB(75,35,30)); /* boca */

    /* braços articulados e ombreiras */
    elipse( 0.285f, 1.42f, 0, 0.105f, 0.12f, 0.11f, casaco);
    elipse(-0.285f, 1.42f, 0, 0.105f, 0.12f, 0.11f, casaco);
    if (arma == 1 || arma == 2) {
        membro( 0.27f, 1.43f, -0.55f, -0.55f, -0.95f, 0.09f, 0.058f, 0.62f, casaco, escuro, 0, pele);
        membro(-0.27f, 1.43f,  0.10f,  0.20f, -1.45f, 0.09f, 0.058f, 0.62f, casaco, escuro, 0, pele);
    } else if (arma == 3) {
        membro( 0.27f, 1.43f, b * 0.7f, 0, -0.25f, 0.09f, 0.058f, 0.62f, casaco, escuro, 0, pele);
        membro(-0.27f, 1.43f, -0.45f, 0.15f, -0.95f, 0.09f, 0.058f, 0.62f, casaco, escuro, 0, pele);
    } else {
        membro( 0.28f, 1.43f, b * 0.8f, 0, -0.30f, 0.09f, 0.058f, 0.62f, casaco, escuro, 0, pele);
        membro(-0.28f, 1.43f, -b * 0.8f, 0, -0.30f, 0.09f, 0.058f, 0.62f, casaco, escuro, 0, pele);
    }

    /* equipamento do peito */
    elipse(0.17f, 1.20f, 0.12f, 0.055f, 0.075f, 0.035f, RGB(65,75,55));
    elipse(-0.17f, 1.20f, 0.12f, 0.055f, 0.075f, 0.035f, RGB(65,75,55));
    elipse(0, 1.37f, 0.12f, 0.09f, 0.045f, 0.025f, metal);

    if (arma) {
        ScePspFVector3 mao = { arma == 3 ? -0.23f : -0.15f, 1.10f, arma == 3 ? 0.42f : 0.24f };
        sceGumTranslate(&mao);
        if (arma != 3) sceGumRotateY(0.22f);
        desenhar_arma(arma);
    }
    sceGumPopMatrix();
}

static void desenhar_itens(float giro)
{
    int i;
    for (i = 0; i < MAX_ITENS; i++) {
        ScePspFVector3 p = { itens[i].x, itens[i].y + 0.35f, itens[i].z };
        if (!itens[i].tipo) continue;
        usar_textura(tex_lisa);
        sombra_chao(itens[i].x, itens[i].y, itens[i].z, 0.45f);
        sceGumPushMatrix();
        sceGumTranslate(&p);
        sceGumRotateY(giro);
        desenhar_arma(itens[i].tipo);
        sceGumPopMatrix();
    }
}

static int item_perto(float x, float y, float z)
{
    int i;
    for (i = 0; i < MAX_ITENS; i++)
        if (itens[i].tipo && fabsf(itens[i].y - y) < 1.0f &&
            (itens[i].x - x) * (itens[i].x - x) + (itens[i].z - z) * (itens[i].z - z) < 1.7f)
            return i;
    return -1;
}

/* ---- desenho 2D: retangulos no ecra ---- */
static void rect(int x, int y, int w, int h, unsigned int cor)
{
    typedef struct { unsigned int cor; short x, y, z; } V2;
    V2 *v = (V2 *)sceGuGetMemory(2 * sizeof(V2));
    v[0].cor = v[1].cor = cor;
    v[0].x = x; v[0].y = y; v[1].x = x + w; v[1].y = y + h; v[0].z = v[1].z = 0;
    sceGuDrawArray(GU_SPRITES, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, v);
}

/* Logotipo BATTLE ZONE em bitmap 5x7, desenhado sem ficheiros externos. */
static void desenhar_logo(void)
{
    static const unsigned char glifos[9][7] = {
        {30,17,17,30,17,17,30}, /* B */
        {14,17,17,31,17,17,17}, /* A */
        {31,4,4,4,4,4,4},       /* T */
        {16,16,16,16,16,16,31},/* L */
        {31,16,16,30,16,16,31},/* E */
        {31,1,2,4,8,16,31},     /* Z */
        {14,17,17,17,17,17,14},/* O */
        {17,17,17,31,17,17,17},/* N */
        {0,0,0,0,0,0,0}         /* espaco */
    };
    static const unsigned char texto[11] = {0,1,2,2,3,4,8,5,6,7,4}; /* BATTLE ZONE */
    int i, r, c, x = 177;
    sceGuDisable(GU_TEXTURE_2D);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuEnable(GU_BLEND);
    rect(169, 7, 142, 23, 0xA0000000u);
    for (i = 0; i < 11; i++) {
        int g = texto[i];
        for (r = 0; r < 7; r++)
            for (c = 0; c < 5; c++)
                if (glifos[g][r] & (1 << (4 - c)))
                    rect(x + c * 2, 14 + r * 2, 2, 2,
                         (i < 6) ? RGB(245,205,75) : 0xFFFFFFFFu);
        x += 12;
    }
    sceGuDisable(GU_BLEND);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuEnable(GU_TEXTURE_2D);
}

static void icone(int tipo, int x, int y, unsigned int c)   /* 56 x 28 */
{
    if (tipo == 0) {                                   /* punho */
        rect(x + 18, y + 8, 20, 16, c);
        rect(x + 18, y + 3, 4, 6, c); rect(x + 23, y + 3, 4, 6, c);
        rect(x + 28, y + 3, 4, 6, c); rect(x + 33, y + 3, 4, 6, c);
    } else if (tipo == 1) {
        rect(x + 2, y + 10, 14, 9, c); rect(x + 14, y + 8, 26, 8, c);
        rect(x + 40, y + 10, 14, 3, c); rect(x + 26, y + 16, 6, 11, c); rect(x + 16, y + 16, 5, 7, c);
    } else if (tipo == 2) {
        rect(x + 8, y + 9, 8, 3, c); rect(x + 14, y + 8, 24, 9, c);
        rect(x + 38, y + 10, 9, 3, c); rect(x + 27, y + 17, 5, 11, c); rect(x + 17, y + 17, 5, 7, c);
    } else {
        rect(x + 17, y + 8, 24, 7, c); rect(x + 18, y + 15, 8, 11, c);
    }
}

static void interface_armas(int menu, int sel, int perto_item)
{
    int i;
    sceGuDisable(GU_TEXTURE_2D);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuEnable(GU_BLEND);
    rect(408, 8, 64, 36, 0x90000000u);                 /* arma actual */
    icone(arma_na_mao, 412, 12, 0xFFFFFFFFu);
    if (perto_item >= 0 && !menu) {                    /* seta: apanhar */
        rect(208, 222, 64, 40, 0x90000000u);
        icone(itens[perto_item].tipo, 212, 232, RGB(255,220,60));
        rect(237, 226, 6, 6, RGB(255,220,60));
    }
    if (menu) {
        for (i = 0; i < N_ARMAS; i++) {
            int x = 108 + i * 68;
            rect(x, 214, 62, 40, i == sel ? 0xD000B4FFu : 0x90000000u);
            icone(i, x + 3, 220, tem[i] ? 0xFFFFFFFFu : 0x50FFFFFFu);
        }
    }
    sceGuDisable(GU_BLEND);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuEnable(GU_TEXTURE_2D);
}

static int toca(const Bloco *b, float x, float z, float r)
{
    return fabsf(x - b->x) < b->lx + r && fabsf(z - b->z) < b->lz + r;
}

/* 1 se o jogador, com os pes na altura y, nao pode estar em (x,z) */
static int bloqueado(float x, float y, float z, float ox, float oz)
{
    int i;
    if (mapa == 0 && x * x + z * z > (ARENA - 0.6f) * (ARENA - 0.6f)) return 1;
    if (mapa == 1 && (fabsf(x) > LARG - 0.8f || fabsf(z) > COMP - 0.6f)) return 1;
    for (i = 0; i < n_blocos; i++) {
        const Bloco *b = &blocos[i];
        if (toca(b, x, z, RAIO) && b->topo > y + DEGRAU && b->base < y + 1.8f) return 1;
    }
    return y < 1.8f && (x - ox) * (x - ox) + (z - oz) * (z - oz) < 4 * RAIO * RAIO;
}

/* altura do apoio por baixo do jogador */
static float apoio(float x, float y, float z)
{
    int i;
    float h = 0;
    for (i = 0; i < n_blocos; i++) {
        const Bloco *b = &blocos[i];
        if (toca(b, x, z, RAIO) && b->topo <= y + DEGRAU && b->topo > h) h = b->topo;
    }
    return h;
}

static int camara_tapada(float x, float y, float z)
{
    int i;
    for (i = 0; i < 4 && mapa == 0; i++)                      /* telhados */
        if (fabsf(x - casas[i][0]) < 4.5f && fabsf(z - casas[i][1]) < 4.0f &&
            y > 2.8f && y < 4.5f) return 1;
    if (mapa == 0 && fabsf(x) < 4.5f && fabsf(z) < 4.5f && y > 4.8f && y < 5.5f) return 1;
    if (mapa == 0 && x * x + z * z > (ARENA - 0.3f) * (ARENA - 0.3f)) return 1;
    if (mapa == 1 && (fabsf(x) > LARG - 0.5f || fabsf(z) > COMP - 0.4f || y > 7.4f)) return 1;
    for (i = 0; i < n_blocos; i++) {
        const Bloco *b = &blocos[i];
        if (toca(b, x, z, 0.3f) && y > b->base - 0.2f && y < b->topo + 0.2f) return 1;
    }
    return 0;
}

static int ao_sair(int a, int b, void *c) { sair = 1; return 0; }

static int thread_callbacks(SceSize args, void *argp)
{
    int id = sceKernelCreateCallback("sair", ao_sair, NULL);
    sceKernelRegisterExitCallback(id);
    sceKernelSleepThreadCB();
    return 0;
}

static void iniciar_graficos(void)
{
    sceGuInit();
    sceGuStart(GU_DIRECT, lista);
    sceGuDrawBuffer(GU_PSM_8888, (void *)0, 512);
    sceGuDispBuffer(480, 272, (void *)0x88000, 512);
    sceGuDepthBuffer((void *)0x110000, 512);
    sceGuOffset(2048 - 240, 2048 - 136);
    sceGuViewport(2048, 2048, 480, 272);
    sceGuDepthRange(65535, 0);
    sceGuScissor(0, 0, 480, 272);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuDepthFunc(GU_GEQUAL);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuEnable(GU_CLIP_PLANES);
    sceGuShadeModel(GU_SMOOTH);
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(GU_PSM_8888, 0, 0, 0);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuTexFilter(GU_LINEAR, GU_LINEAR);
    sceGuTexWrap(GU_REPEAT, GU_REPEAT);
    sceGuTexScale(1.0f, 1.0f);
    sceGuTexOffset(0.0f, 0.0f);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGuEnable(GU_FOG);
    sceGuFog(35.0f, 110.0f, RGB(150,195,230));  /* nevoeiro da profundidade */
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
}

int main(void)
{
    float passo = 0, x = 0, y = 0, z = 22, vy = 0, ang = GU_PI, cam = GU_PI;
    float ox = 1.8f, oz = z - 8.0f;
    int start_antes = 0, antes = 0, menu = 0, sel = 1;
    float giro = 0, ang_bot = GU_PI, passo_bot = 0;
    int vida_jogador = 100, vida_bot = 100, espera_ataque_bot = 0, espera_ataque_jogador = 0;
    int bot_vivo = 1, bot_respawn = 0;
    SceCtrlData pad;
    float perto = 5.0f, incl = 0.0f;
    int th = sceKernelCreateThread("callbacks", thread_callbacks, 0x11, 0x1000, 0, 0);

    if (th >= 0) sceKernelStartThread(th, 0, 0);
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    criar_armazem();
    criar_textura();
    repor_armas(22);
    iniciar_graficos();

    while (!sair) {
        float ax, az, frente, lado, nx, nz;
        sceCtrlReadBufferPositive(&pad, 1);

        if ((pad.Buttons & PSP_CTRL_START) && !start_antes) {   /* troca de mapa */
            mapa = !mapa;
            n_blocos = 0;
            tipo_atual = T_NADA;
            if (mapa) criar_armazem(); else criar_mapa();
            x = 0; y = 0; vy = 0; cam = GU_PI; incl = 0;
            z = mapa ? 22 : 24;
            oz = z - 8.0f;
            repor_armas(z);
            ox = 1.8f; oz = z - 8.0f; ang_bot = 0; vida_jogador = 100; vida_bot = 100; bot_vivo = 1; bot_respawn = 0;
            espera_ataque_bot = espera_ataque_jogador = 0;
            menu = 0;
        }
        start_antes = (pad.Buttons & PSP_CTRL_START) != 0;

        {                                  /* armas: L + setas, cima, baixo */
            int novo = pad.Buttons & ~antes, k;
            antes = pad.Buttons;
            if (pad.Buttons & PSP_CTRL_LTRIGGER) {
                if (!menu) { menu = 1; sel = arma_na_mao; }
                if (novo & (PSP_CTRL_LEFT | PSP_CTRL_RIGHT)) {
                    int d = (novo & PSP_CTRL_RIGHT) ? 1 : N_ARMAS - 1;
                    do sel = (sel + d) % N_ARMAS; while (!tem[sel]);
                }
            } else {
                if (menu) { menu = 0; arma_na_mao = sel; }
                if ((novo & PSP_CTRL_DOWN) && arma_na_mao) {          /* largar */
                    for (k = 0; k < MAX_ITENS && itens[k].tipo; k++) ;
                    if (k < MAX_ITENS) {
                        float lx = x + sinf(ang) * 1.0f, lz = z + cosf(ang) * 1.0f;
                        if (bloqueado(lx, y, lz, ox, oz)) { lx = x; lz = z; }
                        itens[k].tipo = arma_na_mao;
                        itens[k].x = lx; itens[k].z = lz; itens[k].y = apoio(lx, y, lz);
                        tem[arma_na_mao] = 0;
                        arma_na_mao = 0;
                    }
                }
                if (novo & PSP_CTRL_UP) {                             /* apanhar */
                    k = item_perto(x, y, z);
                    if (k >= 0 && !tem[itens[k].tipo]) {
                        arma_na_mao = itens[k].tipo;
                        tem[arma_na_mao] = 1;
                        itens[k].tipo = 0;
                    }
                }
            }
        }

        /* camera: quadrado/bola; triangulo olha para cima; X ataca; R salta */
        if (pad.Buttons & PSP_CTRL_SQUARE) cam += 0.045f;
        if (pad.Buttons & PSP_CTRL_CIRCLE) cam -= 0.045f;
        if ((pad.Buttons & PSP_CTRL_TRIANGLE) && incl < 1.0f) incl += 0.03f;
        ax = (pad.Lx - 128) / 128.0f;
        az = (pad.Ly - 128) / 128.0f;
        if (fabsf(ax) < 0.25f) ax = 0;  /* zona morta */
        if (fabsf(az) < 0.25f) az = 0;

        frente = -az;
        lado = ax;
        nx = (sinf(cam) * frente - cosf(cam) * lado) * 0.14f;
        nz = (cosf(cam) * frente + sinf(cam) * lado) * 0.14f;
        if (nx != 0 || nz != 0) passo += 0.22f;
        else passo = 0;
        if (nx != 0 || nz != 0) {          /* o corpo vira-se, suavemente, para onde anda */
            float alvo_ang = atan2f(nx, nz);
            ang += atan2f(sinf(alvo_ang - ang), cosf(alvo_ang - ang)) * 0.22f;
        }
        if (!bloqueado(x + nx, y, z, ox, oz)) x += nx;  /* eixos separados: */
        if (!bloqueado(x, y, z + nz, ox, oz)) z += nz;  /* desliza na parede */
        {
            float h = apoio(x, y, z);
            if ((pad.Buttons & PSP_CTRL_RTRIGGER) && y <= h + 0.01f) vy = 0.18f;
            vy -= 0.012f;                                /* gravidade */
            y += vy;
            h = apoio(x, y > h ? y : h, z);
            if (y <= h) { y = h; vy = 0; }
        }

        /* IA do adversario: persegue, vira-se e ataca; ambos têm vida */
        if (bot_vivo) {
            float dx = x - ox, dzb = z - oz;
            float dist = sqrtf(dx * dx + dzb * dzb);
            if (dist > 1.25f) {
                float vel = 0.060f;
                float bx = (dx / (dist > 0.001f ? dist : 1.0f)) * vel;
                float bz = (dzb / (dist > 0.001f ? dist : 1.0f)) * vel;
                if (!bloqueado(ox + bx, 0, oz, x, z)) ox += bx;
                if (!bloqueado(ox, 0, oz + bz, x, z)) oz += bz;
                passo_bot += 0.18f;
            } else {
                if (espera_ataque_bot <= 0) {
                    vida_jogador -= 8;
                    if (vida_jogador < 0) vida_jogador = 0;
                    espera_ataque_bot = 42;
                }
                passo_bot = 0;
            }
            if (dist > 0.05f) ang_bot = atan2f(dx, dzb);
        }
        if (!bot_vivo) {
            bot_respawn++;
            if (bot_respawn >= 180) {
                ox = x + 1.8f; oz = z - 8.0f;
                if (bloqueado(ox, 0, oz, x, z)) { ox = x - 1.8f; oz = z - 8.0f; }
                vida_bot = 100; bot_vivo = 1; bot_respawn = 0;
                espera_ataque_bot = 30;
            }
        }
        if (espera_ataque_bot > 0) espera_ataque_bot--;
        if (espera_ataque_jogador > 0) espera_ataque_jogador--;
        /* X ataca: arma de fogo atinge a distancia; punhos exigem proximidade */
        if ((pad.Buttons & PSP_CTRL_CROSS) && espera_ataque_jogador <= 0 && bot_vivo) {
            float dx = ox - x, dzb = oz - z;
            float dist = sqrtf(dx * dx + dzb * dzb);
            float frente_x = sinf(ang), frente_z = cosf(ang);
            float proj = dx * frente_x + dzb * frente_z;
            float lateral = fabsf(dx * frente_z - dzb * frente_x);
            float alcance = arma_na_mao == 0 ? 1.65f : 10.0f;
            if (dist <= alcance && proj > 0 && lateral < (arma_na_mao == 0 ? 0.8f : 1.6f)) {
                vida_bot -= arma_na_mao == 0 ? 12 : (arma_na_mao == 3 ? 24 : 18);
                if (vida_bot <= 0) { vida_bot = 0; bot_vivo = 0; }
            }
            espera_ataque_jogador = arma_na_mao == 0 ? 22 : 12;
        }
        sceGuStart(GU_DIRECT, lista);
        sceGuClearColor(RGB(150,195,230));
        sceGuClearDepth(0);
        sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);

        sceGumMatrixMode(GU_PROJECTION);
        sceGumLoadIdentity();
        sceGumPerspective(65.0f, 16.0f / 9.0f, 0.5f, 150.0f);

        sceGumMatrixMode(GU_VIEW);
        sceGumLoadIdentity();
        {
            float fx = sinf(cam), fz = cosf(cam), rx = -cosf(cam), rz = sinf(cam);
            float ex = x, ey = y + 1.7f, ez = z, teto = 100.0f;
            int i;
            for (i = 0; i < 4 && mapa == 0; i++)
                if (y < 2.0f && fabsf(x - casas[i][0]) < 4.2f && fabsf(z - casas[i][1]) < 3.6f)
                    teto = 2.15f;                              /* dentro de casa */
            if (mapa == 0 && y > 1.5f && fabsf(x) < 4.4f && fabsf(z) < 4.4f) teto = 4.6f;
            if (mapa == 1 && y < 1.5f && fabsf(x) < 3.2f && fabsf(z) < 1.3f) teto = 2.0f;
            perto = 0;
            for (i = 1; i <= 20; i++) {       /* afasta-se ate 3 m, se nao houver parede */
                float t = i / 20.0f, d = 3.4f * t, lado = 0.65f * t;
                float tx = x - fx * d + rx * lado, tz = z - fz * d + rz * lado;
                float ty = y + 1.7f + t * (0.50f - incl * 1.4f);
                if (ty > teto) ty = teto;
                if (camara_tapada(tx, ty, tz)) break;
                ex = tx; ey = ty; ez = tz; perto = d;
            }
            ey += (3.4f - perto) * 0.25f;       /* junto a parede, a camara sobe */
            if (ey > teto) ey = teto;
            {
                ScePspFVector3 olho = { ex, ey, ez };
                ScePspFVector3 alvo = { x + fx * 4 + rx * 0.65f, y + 1.45f + incl * 2.6f - (3.4f - perto) * 0.3f,
                                        z + fz * 4 + rz * 0.65f };
                ScePspFVector3 cima = { 0, 1, 0 };
                sceGumLookAt(&olho, &alvo, &cima);
            }
        }

        sceGumMatrixMode(GU_MODEL);
        sceGumLoadIdentity();

        if (mapa == 1) {
            sceGuFog(25.0f, 90.0f, RGB(110,110,108));
            desenhar_armazem();
        } else {
            sceGuFog(35.0f, 110.0f, RGB(150,195,230));
            cenario(x, y, z);
        }
        giro += 0.04f;
        desenhar_itens(giro);
        if (perto > 0.8f)                /* camara colada: nao tapa o ecra */
            boneco(x, y, z, ang, passo, arma_na_mao, RGB(205,208,214));
        /* O adversario permanece visivel quando derrotado e regressa apos alguns segundos. */
        boneco(ox, 0, oz, ang_bot, bot_vivo ? passo_bot : 0.0f, 1,
               bot_vivo ? RGB(165,45,40) : RGB(75,75,78));
        mira();
        interface_armas(menu, sel, item_perto(x, y, z));
        desenhar_logo();
        /* barras de vida do jogador e do adversario */
        sceGuDisable(GU_TEXTURE_2D); sceGuDisable(GU_DEPTH_TEST); sceGuEnable(GU_BLEND);
        rect(12, 12, 104, 10, 0xB0000000u); rect(14, 14, vida_jogador, 6, RGB(45,220,75));
        rect(364, 12, 104, 10, 0xB0000000u); if (bot_vivo) rect(366, 14, vida_bot, 6, RGB(220,55,45));
        if (!vida_jogador) { rect(170, 120, 140, 28, 0xD0000000u); rect(176, 126, 128, 16, RGB(180,35,35)); }
        sceGuDisable(GU_BLEND); sceGuEnable(GU_DEPTH_TEST); sceGuEnable(GU_TEXTURE_2D);

        sceGuFinish();
        sceGuSync(0, 0);
        sceDisplayWaitVblankStart();
        sceGuSwapBuffers();
    }

    sceGuTerm();
    sceKernelExitGame();
    return 0;
}
