/* Arena Gladiador - versao 10: campo de treino, tetos fixos, texturas, formas redondas, arena redonda, casas, torre, movimento, camara e colisoes */
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspgu.h>
#include <pspgum.h>
#include <math.h>
#include "weapon_models.h"
#include "character_models.h"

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
static int mapa = 2, tipo_atual = 0, uv_face = 0;   /* mapa 0 = arena, 1 = armazem */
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

/* bola achatada ou alongada: raio r, meia altura ry */
static void bola(float x, float y, float z, float r, float ry, unsigned int cor)
{
    static const float anel[5] = { 0.0f, 0.7f, 1.0f, 0.7f, 0.0f };
    static const float alt[5]  = { -1.0f, -0.7f, 0.0f, 0.7f, 1.0f };
    int i;
    for (i = 0; i < 4; i++)
        cilindro(x, y + alt[i] * ry, z, r * anel[i], r * anel[i + 1],
                 (alt[i + 1] - alt[i]) * ry, sombra(cor, 0.7f + 0.1f * i));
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
#define N_ARMAS 6     /* 4 = cacadeira, 5 = sniper */
#define MAX_ITENS 12
typedef struct { int tipo; float x, y, z; } Item;
static Item itens[MAX_ITENS];
static int tem[N_ARMAS], arma_na_mao;

static void repor_armas(float z)          /* z = linha onde o jogador comeca */
{
    int i;
    for (i = 0; i < MAX_ITENS; i++) itens[i].tipo = 0;
    tem[0] = tem[3] = 1; tem[1] = tem[2] = tem[4] = tem[5] = 0;
    arma_na_mao = 3;
    itens[0].tipo = 2; itens[0].x = -1.8f; itens[0].y = 0; itens[0].z = z - 3.0f;
}

/* arma ao longo do eixo z, com o punho na origem */
static void desenhar_arma(int tipo)
{
    if (bz_weapon_draw(tipo)) return;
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
    } else if (tipo == 4) {                                 /* cacadeira */
        caixa(0,  0.00f, 0.15f, 0.035f, 0.08f, 0.20f, preto);
        caixa(0,  0.03f, 0.55f, 0.022f, 0.035f, 0.22f, metal);
        caixa(0, -0.04f, 0.48f, 0.030f, 0.05f, 0.10f, mad);
        caixa(0, -0.07f, -0.20f, 0.030f, 0.12f, 0.15f, mad);
    } else if (tipo == 5) {                                 /* sniper */
        const unsigned int verde = RGB(70,90,60);
        caixa(0, -0.02f, 0.08f, 0.035f, 0.10f, 0.28f, verde);
        caixa(0,  0.03f, 0.66f, 0.014f, 0.028f, 0.32f, preto);
        caixa(0,  0.12f, 0.10f, 0.028f, 0.055f, 0.15f, preto);
        caixa(0, -0.07f, -0.32f, 0.030f, 0.13f, 0.13f, verde);
    }
}

/* superficie lisa feita de aneis ovais: o corpo sem blocos.
   frente = cor da parte virada para a frente, nos aneis de0..ate */
#define LADOS 12
static void corpo(int n, const float *y, const float *rx, const float *rz, const float *dz,
                  unsigned int cor, unsigned int frente, int de, int ate)
{
    static float se[LADOS + 1], co[LADOS + 1];
    static int pronto = 0;
    VerticeTex *v = (VerticeTex *)sceGuGetMemory((n - 1) * LADOS * 6 * sizeof(VerticeTex));
    int i, j, k, m = 0;
    static const int di[6] = {0,0,1, 0,1,1}, dj[6] = {0,1,1, 0,1,0};
    if (!pronto) {
        for (j = 0; j <= LADOS; j++) { se[j] = sinf(j * 2 * GU_PI / LADOS); co[j] = cosf(j * 2 * GU_PI / LADOS); }
        pronto = 1;
    }
    for (i = 0; i < n - 1; i++)
        for (j = 0; j < LADOS; j++) {
            int da_frente = i >= de && i < ate && co[j] + co[j + 1] > 1.4f;
            unsigned int base = da_frente ? frente : cor;
            for (k = 0; k < 6; k++) {
                int a = i + di[k], b = j + dj[k];
                float luz = 0.72f + 0.20f * co[b] - 0.14f * se[b] + (a == n - 1 ? 0.08f : 0);
                vert(&v[m++], 0, 0, sombra(base, luz > 1 ? 1 : luz),
                     se[b] * rx[a], y[a], co[b] * rz[a] + (dz ? dz[a] : 0));
            }
        }
    sceGumDrawArray(GU_TRIANGLES, FORMATO, m, 0, v);
}

static void parte(float comp, float r1, float rm, float r2, unsigned int cor)
{
    float y[4] = { 0.02f, -comp * 0.3f, -comp * 0.7f, -comp - 0.02f };
    float r[4] = { r1, rm, (rm + r2) * 0.5f, r2 };
    corpo(4, y, r, r, 0, cor, cor, 0, 0);
}

static void tenis_pe(float y0, unsigned int cor)
{
    float y[4] = { y0 - 0.085f, y0 - 0.06f, y0 - 0.01f, y0 + 0.04f };
    float rx[4] = { 0.070f, 0.078f, 0.066f, 0.052f }, rz[4] = { 0.140f, 0.150f, 0.105f, 0.058f };
    float dz[4] = { 0.045f, 0.045f, 0.022f, 0.0f };
    corpo(4, y, rx, rz, dz, cor, cor, 0, 0);
}

static void perna(float x, float alto, float anca, float joelho,
                  unsigned int calca, unsigned int tenis)
{
    ScePspFVector3 p = { x, alto, 0 }, meio = { 0, -0.41f, 0 };
    sceGumPushMatrix();
    sceGumTranslate(&p);
    sceGumRotateX(anca);
    parte(0.41f, 0.098f, 0.090f, 0.066f, calca);
    sceGumTranslate(&meio);
    sceGumRotateX(joelho);
    parte(0.39f, 0.068f, 0.070f, 0.046f, calca);
    tenis_pe(-0.39f, tenis);
    sceGumPopMatrix();
}

static void braco(float x, float raiz, float dentro, float dobra,
                  unsigned int manga, unsigned int pele)
{
    ScePspFVector3 p = { x, 1.42f, 0 }, meio = { 0, -0.29f, 0 };
    sceGumPushMatrix();
    sceGumTranslate(&p);
    sceGumRotateY(dentro);
    sceGumRotateX(raiz);
    parte(0.29f, 0.072f, 0.064f, 0.048f, manga);
    sceGumTranslate(&meio);
    sceGumRotateX(dobra);
    parte(0.27f, 0.050f, 0.052f, 0.034f, manga);
    bola(0, -0.31f, 0, 0.042f, 0.055f, pele);
    sceGumPopMatrix();
}

/* soco: temporizador e braco alternado do jogador */
static int soco_t = 0, soco_lado = 0;

/* pose: 0 de pe, 1 agachado, 2 no ar */
static void boneco(float x, float y, float z, float ang, float passo, int arma,
                   unsigned int casaco, int caido, int pose, int costas, int soco,
                   int personagem, int impacto)
{
    ScePspFVector3 pos = { x, y, z };
    const unsigned int pele = RGB(168,116,82), calca = RGB(36,38,46), tenis = RGB(236,236,232);
    const unsigned int escuro = RGB(32,34,44), branco = RGB(228,230,234);
    float anda = passo != 0 ? 1.0f : 0.0f;
    float b = sinf(passo) * 0.75f * anda, c = cosf(passo);
    float je = anda && c < 0 ? -c * 1.25f : 0.08f, jd = anda && c > 0 ? c * 1.25f : 0.08f;
    float anca_e = b - 0.12f * anda, anca_d = -b - 0.12f * anda, alto = 0.86f, tronco = 0.20f * anda;
    float golpe = soco > 0 ? sinf((10 - soco) * GU_PI / 10.0f) : 0.0f;

    tronco += golpe * 0.10f;                                  /* impulso do tronco no soco */
    if (pose == 1) {                                           /* agachado */
        alto = 0.58f; tronco = 0.35f;
        anca_e = -1.10f + b * 0.35f; anca_d = -1.10f - b * 0.35f;
        je = jd = 1.85f;
    } else if (pose == 2) {                                    /* salto */
        anca_e = -0.9f; je = 1.5f; anca_d = -0.2f; jd = 0.9f; tronco = 0.15f;
    }
    usar_textura(tex_lisa);
    sombra_chao(x, y, z, 0.45f);
    usar_textura(tex_lisa);
    sceGumPushMatrix();
    sceGumTranslate(&pos);
    sceGumRotateY(ang);
    if (caido) {
        ScePspFVector3 h = { 0, 0.2f, 0 };
        sceGumTranslate(&h);
        sceGumRotateX(-GU_PI / 2);
    }
    /* Os GLB importados ainda nao trazem clips de ossos: animamos o corpo
       inteiro aqui, ANTES do desenho, para a corrida, salto e soco serem visiveis. */
    if (!caido) {
        float fase = passo;
        float balan = (fase != 0.0f) ? fabsf(sinf(fase * 2.0f)) * 0.045f : 0.0f;
        float inclina = soco > 0 ? sinf((10 - soco) * GU_PI / 10.0f) * 0.13f : 0.0f;
        float lateral = soco > 0 ? (soco_lado ? -1.0f : 1.0f) * sinf((10 - soco) * GU_PI / 10.0f) * 0.055f : 0.0f;
        float recuo = impacto > 0 ? sinf(impacto * GU_PI / 8.0f) : 0.0f;
        ScePspFVector3 anim = { lateral, balan + (pose == 2 ? 0.035f : 0.0f), -recuo * 0.055f };
        sceGumTranslate(&anim);
        sceGumRotateZ((passo != 0.0f ? sinf(fase) * 0.045f : 0.0f) + recuo * 0.07f);
        sceGumRotateX(inclina + (pose == 2 ? -0.08f : 0.0f) - recuo * 0.12f);
    }
    if (bz_character_draw(personagem, passo, pose, soco, soco_lado)) {
        if (arma) {
            ScePspFVector3 mao = { arma == 3 ? -0.20f : -0.13f, 1.10f, arma == 3 ? 0.40f : 0.24f };
            sceGumPushMatrix(); sceGumTranslate(&mao);
            if (arma != 3) sceGumRotateY(0.22f);
            desenhar_arma(arma); sceGumPopMatrix();
        }
        if (costas) {
            ScePspFVector3 q = { 0.02f, 1.16f, -0.19f };
            sceGumPushMatrix(); sceGumTranslate(&q); sceGumRotateY(GU_PI / 2);
            sceGumRotateX(-1.0f); desenhar_arma(costas); sceGumPopMatrix();
        }
        sceGumPopMatrix();
        return;
    }
    perna( 0.095f, alto, anca_e, je, calca, tenis);
    perna(-0.095f, alto, anca_d, jd, calca, tenis);

    {   /* tronco, cabeca e bracos inclinam-se juntos */
        ScePspFVector3 anca = { 0, alto, 0 }, volta = { 0, -0.86f, 0 };
        static const float ty[8]  = { 0.83f,0.93f,1.03f,1.16f,1.29f,1.40f,1.47f,1.53f };
        static const float trx[8] = { 0.150f,0.158f,0.148f,0.175f,0.208f,0.220f,0.165f,0.060f };
        static const float trz[8] = { 0.105f,0.112f,0.100f,0.122f,0.135f,0.122f,0.095f,0.055f };
        static const float gy[3]  = { 0.83f,0.90f,0.975f };
        static const float grx[3] = { 0.156f,0.165f,0.155f }, grz[3] = { 0.112f,0.120f,0.108f };
        static const float cy[9]  = { 1.51f,1.57f,1.615f,1.66f,1.71f,1.755f,1.80f,1.845f,1.87f };
        static const float crx[9] = { 0.052f,0.082f,0.112f,0.128f,0.132f,0.130f,0.114f,0.080f,0.010f };
        static const float crz[9] = { 0.052f,0.085f,0.118f,0.135f,0.140f,0.138f,0.122f,0.086f,0.010f };
        sceGumPushMatrix();
        sceGumTranslate(&anca);
        sceGumRotateX(tronco);
        sceGumTranslate(&volta);
        corpo(8, ty, trx, trz, 0, casaco, escuro, 0, 6);       /* casaco aberto */
        corpo(3, gy, grx, grz, 0, escuro, escuro, 0, 0);       /* barra */
        caixa( 0.052f, 0.98f, 0.118f, 0.009f, 0.40f, 0.014f, RGB(235,140,40));  /* debrum */
        caixa(-0.052f, 0.98f, 0.118f, 0.009f, 0.40f, 0.014f, RGB(235,140,40));
        caixa(0, 1.25f, -0.128f, 0.11f, 0.035f, 0.012f, branco);
        corpo(9, cy, crx, crz, 0, escuro, pele, 1, 6);         /* capuz com a cara */
        caixa(-0.038f, 1.685f, 0.134f, 0.016f, 0.013f, 0.006f, RGB(25,18,14));
        caixa( 0.038f, 1.685f, 0.134f, 0.016f, 0.013f, 0.006f, RGB(25,18,14));
        bola(0, 1.63f, 0.128f, 0.028f, 0.018f, sombra(pele, 0.8f));
        bola( 0.215f, 1.41f, 0, 0.085f, 0.085f, casaco);
        bola(-0.215f, 1.41f, 0, 0.085f, 0.085f, casaco);

        if (arma == 1 || arma == 2 || arma >= 4) {             /* duas maos */
            braco( 0.235f, -0.55f, -0.60f, -0.95f, escuro, pele);
            braco(-0.235f,  0.10f,  0.20f, -1.45f, escuro, pele);
        } else if (arma == 3) {
            braco( 0.235f,  b * 0.7f, 0, -0.35f, escuro, pele);
            braco(-0.235f, -0.45f, 0.15f, -0.95f, escuro, pele);
        } else if (soco > 0) {
            /* soco frontal alternado: um braco estende, o outro protege */
            if (soco_lado) {
                braco( 0.245f, -0.45f - golpe * 0.90f, 0.0f, -1.05f + golpe * 0.93f, escuro, pele);
                braco(-0.245f, -0.45f, 0.0f, -1.05f, escuro, pele);
            } else {
                braco( 0.245f, -0.45f, 0.0f, -1.05f, escuro, pele);
                braco(-0.245f, -0.45f - golpe * 0.90f, 0.0f, -1.05f + golpe * 0.93f, escuro, pele);
            }
        } else {
            braco( 0.245f,  b * 0.9f, 0.0f, -0.45f - anda * 0.6f, escuro, pele);
            braco(-0.245f, -b * 0.9f, 0.0f, -0.45f - anda * 0.6f, escuro, pele);
        }
        if (arma) {
            ScePspFVector3 mao = { arma == 3 ? -0.20f : -0.13f, 1.10f, arma == 3 ? 0.40f : 0.24f };
            sceGumPushMatrix();
            sceGumTranslate(&mao);
            if (arma != 3) sceGumRotateY(0.22f);
            desenhar_arma(arma);
            sceGumPopMatrix();
        }
        if (costas) {                                          /* arma nas costas */
            ScePspFVector3 q = { 0.02f, 1.16f, -0.19f };
            sceGumTranslate(&q);
            sceGumRotateY(GU_PI / 2);
            sceGumRotateX(-1.0f);
            desenhar_arma(costas);
        }
        sceGumPopMatrix();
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
    } else if (tipo == 3) {
        rect(x + 17, y + 8, 24, 7, c); rect(x + 18, y + 15, 8, 11, c);
    } else if (tipo == 4) {
        rect(x + 2, y + 12, 16, 8, c); rect(x + 16, y + 9, 14, 8, c);
        rect(x + 30, y + 10, 24, 3, c); rect(x + 30, y + 14, 14, 5, c);
    } else {
        rect(x + 2, y + 12, 14, 9, c); rect(x + 14, y + 10, 24, 8, c);
        rect(x + 38, y + 11, 18, 3, c); rect(x + 20, y + 3, 16, 5, c); rect(x + 26, y + 18, 5, 7, c);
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
    if (mapa == 2 && (fabsf(x) > 12.4f || fabsf(z) > 30.4f)) return 1;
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
    if (mapa == 2 && (fabsf(x) > 12.6f || fabsf(z) > 30.6f || y > 5.3f)) return 1;
    for (i = 0; i < n_blocos; i++) {
        const Bloco *b = &blocos[i];
        if (toca(b, x, z, 0.3f) && y > b->base - 0.2f && y < b->topo + 0.2f) return 1;
    }
    return 0;
}

/* ============ MAPA 3: CAMPO DE TREINO ============ */
#define T_LARG 13.0f
#define T_COMP 31.0f
static const float bau_pos[3][2] = { {3.5f, 26.0f}, {3.5f, 23.0f}, {-5.0f, 21.0f} };

static void criar_bau(void)
{
    tipo_atual = T_NADA;
    solido(bau_pos[mapa][0], bau_pos[mapa][1], 1.3f, 0.45f, 0, 0.85f, 0);
}

static void desenhar_bau(void)
{
    float x = bau_pos[mapa][0], z = bau_pos[mapa][1];
    usar_textura(tex_madeira);
    caixa(x, 0.55f, z, 1.4f, 0.18f, 0.5f, RGB(150,95,55));
    caixa(x - 1.2f, 0, z, 0.1f, 0.55f, 0.4f, RGB(110,70,40));
    caixa(x + 1.2f, 0, z, 0.1f, 0.55f, 0.4f, RGB(110,70,40));
    usar_textura(tex_lisa);
    caixa(x - 0.6f, 0.73f, z, 0.5f, 0.16f, 0.25f, RGB(120,140,100));
    caixa(x + 0.65f, 0.73f, z, 0.5f, 0.16f, 0.25f, RGB(120,140,100));
    caixa(x - 0.6f, 0.89f, z, 0.45f, 0.04f, 0.05f, RGB(40,40,45));
    caixa(x + 0.65f, 0.89f, z, 0.45f, 0.04f, 0.05f, RGB(235,190,50));
}

static const float t_caixas[8][3] = {   /* x, z, altura */
    {-7,6,1.0f}, {-5.8f,6,1.0f}, {6,-2,1.0f}, {7.2f,-2,2.0f},
    {-6,-12,1.0f}, {0,-7,1.0f}, {5,-20,1.0f}, {-8,-24,2.0f}
};
static const float t_pneus[6][2] = { {8,8}, {-9,-4}, {3,-14}, {4.2f,-14}, {-3,-22}, {9,-26} };

static void criar_treino(void)
{
    int i;
    for (i = 0; i < 8; i++)
        solido(t_caixas[i][0], t_caixas[i][1], 0.6f, 0.6f, 0, t_caixas[i][2], 0);
    for (i = 0; i < 6; i++)
        solido(t_pneus[i][0], t_pneus[i][1], 0.55f, 0.55f, 0, 0.9f, 0);
    solido(-10.5f, 14, 2.5f, 0.3f, 0, 6, 0);        /* parede entre sala e corredor */
    solido( 10.5f, 14, 2.5f, 0.3f, 0, 6, 0);
    for (i = -3; i <= 0; i++) {                     /* colunas */
        solido(-12.6f, i * 9.0f + 4.0f, 0.4f, 0.4f, 0, 6, 0);
        solido( 12.6f, i * 9.0f + 4.0f, 0.4f, 0.4f, 0, 6, 0);
    }
}

static void desenhar_treino(void)
{
    int i, k, s;
    const unsigned int betao = RGB(170,170,166), viga = RGB(75,78,82);
    usar_textura(areia);
    for (i = 0; i < 4; i++)                                  /* corredor */
        for (k = 0; k < 7; k++) {
            float x = -T_LARG + i * 6.5f, z = -T_COMP + k * 45.0f / 7;
            float a[3] = { x,0,z }, b[3] = { x+6.5f,0,z }, c[3] = { x+6.5f,0,z+45.0f/7 }, d[3] = { x,0,z+45.0f/7 };
            painel(a, b, c, d, 3, 3, 2, 2, RGB(132,132,130));
        }
    for (i = 0; i < 4; i++) {                                /* sala de madeira */
        float x = -T_LARG + i * 6.5f;
        float a[3] = { x,0,14 }, b[3] = { x+6.5f,0,14 }, c[3] = { x+6.5f,0,T_COMP }, d[3] = { x,0,T_COMP };
        usar_textura(tex_madeira);
        painel(a, b, c, d, 3, 8, 3, 8, RGB(188,118,62));
    }
    usar_textura(tex_lisa);
    for (i = -2; i <= 2; i++)                                /* linhas das pistas */
        for (k = 0; k < 9; k++) {
            float x = i * 4.6f, z = -T_COMP + 1 + k * 5.0f;
            float a[3] = { x-0.08f,0.02f,z }, b[3] = { x+0.08f,0.02f,z }, c[3] = { x+0.08f,0.02f,z+3 }, d[3] = { x-0.08f,0.02f,z+3 };
            painel(a, b, c, d, 1, 2, 1, 1, i ? RGB(225,225,220) : RGB(220,175,45));
        }
    for (s = -1; s <= 1; s += 2) {
        usar_textura(tex_lisa);
        parede(s * T_LARG, -T_COMP, s * T_LARG, 14, 0, 6, 20, s < 0 ? betao : sombra(betao, 0.85f));
        usar_textura(tex_madeira);
        parede(s * T_LARG, 14, s * T_LARG, T_COMP, 0, 4, 8, RGB(185,115,60));
        usar_textura(tex_lisa);
        parede(s * T_LARG, 14, s * T_LARG, T_COMP, 4, 6, 8, RGB(200,200,194));
        for (i = -3; i <= 0; i++) {                          /* colunas e janelas verdes */
            caixa(s * 12.7f, 0, i * 9.0f + 4.0f, 0.3f, 6, 0.4f, sombra(betao, 0.7f));
            caixa(s * 12.95f, 3.4f, i * 9.0f - 0.5f, 0.04f, 1.6f, 3.4f, RGB(120,185,165));
            for (k = -1; k <= 1; k++)
                caixa(s * 12.9f, 3.4f, i * 9.0f - 0.5f + k * 1.7f, 0.04f, 1.6f, 0.07f, viga);
        }
        for (i = 0; i < 3; i++)                              /* portas azuis da sala */
            caixa(s * 12.93f, 0, 17.0f + i * 5.0f, 0.05f, 2.4f, 0.8f, RGB(80,130,160));
    }
    usar_textura(tex_lisa);
    parede(-T_LARG, -T_COMP, T_LARG, -T_COMP, 0, 6, 12, sombra(betao, 0.9f));
    usar_textura(tex_madeira);
    parede(-T_LARG, T_COMP, T_LARG, T_COMP, 0, 4, 12, RGB(185,115,60));
    usar_textura(tex_lisa);
    parede(-T_LARG, T_COMP, T_LARG, T_COMP, 4, 6, 12, RGB(200,200,194));
    for (s = -1; s <= 1; s += 2)
        parede(s * 13.0f, 14, s * 8.0f, 14, 0, 6, 3, sombra(betao, 0.95f));
    {   /* tecto */
        float a[3] = { -13,6,-31 }, b[3] = { 13,6,-31 }, c[3] = { 13,6,31 }, d[3] = { -13,6,31 };
        painel(a, b, c, d, 8, 18, 1, 1, RGB(150,152,150));
    }
    for (i = -5; i <= 5; i++) peca(0, 5.6f, i * 5.6f, 13, 0.4f, 0.14f, viga);
    for (i = -5; i <= 5; i++)
        for (s = -1; s <= 1; s += 2)
            caixa(s * 4.5f, 5.55f, i * 5.6f + 2.8f, 0.25f, 0.08f, 1.0f, RGB(255,255,245));
    for (i = -2; i <= 2; i++)                                /* alvos ao fundo */
        caixa(i * 4.6f, 1.6f, -30.9f, 0.9f, 1.3f, 0.05f, RGB(70,140,200));
    for (i = 0; i < 8; i++) {                                /* caixas verdes */
        float h = t_caixas[i][2];
        usar_textura(tex_caixa);
        uv_face = 1;
        for (k = 0; k < (int)h; k++)
            caixa(t_caixas[i][0], k * 1.0f, t_caixas[i][1], 0.6f, 1.0f, 0.6f, RGB(130,145,90));
        uv_face = 0;
    }
    usar_textura(tex_lisa);
    for (i = 0; i < 6; i++)                                  /* pneus */
        for (k = 0; k < 3; k++) {
            cilindro(t_pneus[i][0], k * 0.3f, t_pneus[i][1], 0.55f, 0.55f, 0.26f, RGB(38,38,40));
            cilindro(t_pneus[i][0], k * 0.3f + 0.26f, t_pneus[i][1], 0.28f, 0.28f, 0.012f, RGB(12,12,12));
        }
}

/* ---- letras 3x5 ---- */
static void texto(const char *t, int x, int y, int e, unsigned int cor)
{
    static const unsigned short l[26] = {
        025755,065656,034443,065556,074647,074644,034553,055755,072227,011152,055655,044447,057755,
        065555,025552,065644,025573,065655,034216,072222,055557,055552,055775,055255,055222,071247 };
    int k;
    for (; *t; t++, x += 4 * e) {
        if (*t < 'A' || *t > 'Z') continue;
        for (k = 0; k < 15; k++)
            if (l[*t - 'A'] & (1 << (14 - k))) rect(x + (k % 3) * e, y + (k / 3) * e, e, e, cor);
    }
}

/* ===================== COMBATE E BOT ===================== */
#define VIDA_MAX 200
#define PARA_GANHAR 5
static const int dano[N_ARMAS]    = { 35, 22, 14, 30, 70, 110 };
static const int espera[N_ARMAS]  = { 24,  9,  5, 18, 40,  60 };    /* quadros entre tiros */
static const int carrega[N_ARMAS] = {  0, 30, 35, 12,  6,   5 };    /* balas no carregador */

typedef struct {
    float x, z, ang, passo;
    int vida, espera, balas, recarga, viu, morto, impacto;
} Bot;
static Bot bot;
static int vida, mun[N_ARMAS], tiro_espera, recarga, pontos, pontos_bot, fim_ronda, fim_jogo, dor;
static float inicio_z = 22;
static float rasto_a[2][3], rasto_b[2][3];
static int ult_dano, ult_t;
static int rasto_t[2];

static unsigned int semente = 7;
static float sorte(void)
{
    semente = semente * 1103515245u + 12345u;
    return ((semente >> 16) & 1023) / 1023.0f;
}

/* ha alguma coisa solida neste ponto? */
static int ponto_solido(float x, float y, float z)
{
    int i;
    if (y < 0) return 1;
    if (mapa == 1 && (fabsf(x) > LARG || fabsf(z) > COMP)) return 1;
    if (mapa == 2 && (fabsf(x) > T_LARG || fabsf(z) > T_COMP || y > 6)) return 1;
    if (mapa == 0 && x * x + z * z > ARENA * ARENA) return 1;
    for (i = 0; i < n_blocos; i++) {
        const Bloco *b = &blocos[i];
        if (y >= b->base && y <= b->topo && toca(b, x, z, 0)) return 1;
    }
    return 0;
}

static int ve(float ax, float ay, float az, float bx, float by, float bz)
{
    float dx = bx - ax, dy = by - ay, dz = bz - az;
    int i, n = (int)(sqrtf(dx * dx + dy * dy + dz * dz) / 0.3f) + 1;
    for (i = 1; i < n; i++) {
        float t = (float)i / n;
        if (ponto_solido(ax + dx * t, ay + dy * t, az + dz * t)) return 0;
    }
    return 1;
}

/* ---- caminho do bot: grelha de meio metro ---- */
#define G 128
static unsigned char livre[G * G];
static short origem[G * G], fila[G * G];

static void criar_grelha(void)
{
    int i, j;
    for (i = 0; i < G; i++)
        for (j = 0; j < G; j++)
            livre[i * G + j] = !bloqueado((i - G / 2) * 0.5f, 0, (j - G / 2) * 0.5f, 999, 999);
}

static int celula(float v)
{
    int c = (int)floorf(v * 2 + 0.5f) + G / 2;
    return c < 1 ? 1 : c > G - 2 ? G - 2 : c;
}

/* devolve o proximo ponto do caminho mais curto ate (tx,tz) */
static void caminho(float tx, float tz, float *px, float *pz)
{
    static const int viz[4] = { G, -G, 1, -1 };
    int ini = celula(bot.x) * G + celula(bot.z), alvo = celula(tx) * G + celula(tz);
    int h = 0, t = 0, k, melhor = ini, dist = 1 << 30;
    for (k = 0; k < G * G; k++) origem[k] = -1;
    origem[ini] = ini;
    fila[t++] = ini;
    while (h < t) {
        int c = fila[h++];
        int di = c / G - alvo / G, dj = c % G - alvo % G, d = di * di + dj * dj;
        if (d < dist) { dist = d; melhor = c; }
        if (!d) break;
        for (k = 0; k < 4; k++) {
            int v = c + viz[k];
            if (v < 0 || v >= G * G || origem[v] >= 0 || !livre[v]) continue;
            origem[v] = c;
            fila[t++] = v;
        }
    }
    while (melhor != ini && origem[melhor] != ini) melhor = origem[melhor];
    *px = (melhor / G - G / 2) * 0.5f;
    *pz = (melhor % G - G / 2) * 0.5f;
}

static void nova_ronda(float *x, float *y, float *z, float *cam, float *ang)
{
    int i;
    *x = 0; *y = 0; *z = inicio_z; *cam = GU_PI; *ang = GU_PI;
    bot.x = 0; bot.z = -inicio_z; bot.ang = 0; bot.passo = 0;
    bot.vida = vida = VIDA_MAX;
    bot.balas = 30; bot.recarga = bot.espera = bot.viu = bot.morto = bot.impacto = 0;
    for (i = 0; i < N_ARMAS; i++) mun[i] = carrega[i];
    recarga = tiro_espera = fim_ronda = dor = 0;
    rasto_t[0] = rasto_t[1] = 0;
    repor_armas(inicio_z);
}

static void novo_jogo(float z, float *x, float *y, float *pz, float *cam, float *ang)
{
    inicio_z = z;
    pontos = pontos_bot = fim_jogo = 0;
    criar_grelha();
    nova_ronda(x, y, pz, cam, ang);
}

static void marcar_rasto(int quem, float ax, float ay, float az, float bx, float by, float bz)
{
    rasto_a[quem][0] = ax; rasto_a[quem][1] = ay; rasto_a[quem][2] = az;
    rasto_b[quem][0] = bx; rasto_b[quem][1] = by; rasto_b[quem][2] = bz;
    rasto_t[quem] = 3;
}

/* tiro do jogador: do olho da camara para a mira */
static void disparar(float x, float y, float z, float ang, const float *olho, const float *alvo, float perto)
{
    float dx = alvo[0] - olho[0], dy = alvo[1] - olho[1], dz = alvo[2] - olho[2];
    float n = sqrtf(dx * dx + dy * dy + dz * dz), t, px = x, py = y + 1.2f, pz = z;
    float alcance = arma_na_mao ? 60.0f : 0;
    int acertou = 0;
    dx /= n; dy /= n; dz /= n;

    if (!arma_na_mao) {                                        /* soco: sem pontapes */
        soco_t = 10;
        soco_lado = !soco_lado;
        {
            float dx = bot.x - x, dz = bot.z - z, d = hypotf(dx, dz);
            float a_frente = dx * sinf(ang) + dz * cosf(ang);
            /* o soco so acerta a frente do jogador e nao atravessa paredes */
            if (!bot.morto && d < 1.55f && a_frente > 0.15f && y < 1.5f &&
                ve(x, y + 1.0f, z, bot.x, 1.0f, bot.z)) acertou = 1;
        }
    } else {
        /* ajuda na mira: se o inimigo estiver quase na cruz, o tiro vai para ele */
        float ex = bot.x - olho[0], ey = 1.2f - olho[1], ez = bot.z - olho[2];
        float m = sqrtf(ex * ex + ey * ey + ez * ez);
        if (!bot.morto && (ex * dx + ey * dy + ez * dz) / m > 0.99f &&
            ve(x, y + 1.5f, z, bot.x, 1.2f, bot.z)) {
            dx = ex / m; dy = ey / m; dz = ez / m;
        }
        for (t = perto + 0.5f; t < alcance; t += 0.25f) {
            px = olho[0] + dx * t; py = olho[1] + dy * t; pz = olho[2] + dz * t;
            if (py > 0 && py < 1.9f && hypotf(px - bot.x, pz - bot.z) < 0.5f) { acertou = 1; break; }
            if (ponto_solido(px, py, pz)) break;
        }
        marcar_rasto(0, x + sinf(atan2f(px - x, pz - z)) * 0.9f, y + 1.15f,
                        z + cosf(atan2f(px - x, pz - z)) * 0.9f, px, py, pz);
    }
    if (acertou && !bot.morto) {
        bot.vida -= dano[arma_na_mao];
        if (!arma_na_mao) {
            bot.ang = atan2f(x - bot.x, z - bot.z);
            bot.impacto = 7; /* pequeno recuo e interrupcao apos receber soco */
        }
        ult_dano = dano[arma_na_mao]; ult_t = 25;
    }
}

/* bot dificil: procura, ve, reage depressa, desvia-se e dispara */
static float alvo_alto = 1.3f;     /* mais baixo se te agachares */

static void pensar_bot(float x, float y, float z)
{
    float dx = x - bot.x, dz = z - bot.z, d = hypotf(dx, dz), mx = 0, mz = 0;
    int visivel = ve(bot.x, 1.6f, bot.z, x, y + alvo_alto, z);
    static int quadro = 0, lado = 1;
    static float wx, wz;
    quadro++;

    if (bot.espera) bot.espera--;
    if (bot.recarga && !--bot.recarga) bot.balas = 30;

    /* Reacao ao soco: o bot recua por alguns quadros antes de retomar a IA. */
    if (bot.impacto > 0) {
        bot.impacto--;
        mx = -sinf(bot.ang) * 0.12f;
        mz = -cosf(bot.ang) * 0.12f;
        if (!bloqueado(bot.x + mx, 0, bot.z, 999, 999)) bot.x += mx;
        if (!bloqueado(bot.x, 0, bot.z + mz, 999, 999)) bot.z += mz;
        bot.passo = 0.0f;
        return;
    }

    if (visivel) {
        bot.viu++;
        bot.ang = atan2f(dx, dz);
        if (quadro % 45 == 0) lado = sorte() < 0.5f ? -1 : 1;
        mx = cosf(bot.ang) * lado * 0.08f;                   /* desvia-se */
        mz = -sinf(bot.ang) * lado * 0.08f;
        if (!ve(bot.x + mx * 6, 1.6f, bot.z + mz * 6, x, y + 1.3f, z)) {
            lado = -lado; mx = mz = 0;                       /* nao te perde de vista */
        }
        if (d > 13.0f) { mx += dx / d * 0.07f; mz += dz / d * 0.07f; }
        if (d < 5.0f)  { mx -= dx / d * 0.07f; mz -= dz / d * 0.07f; }
        if (bot.viu > 18 && !bot.espera && !bot.recarga) {   /* reage em 0,3 s */
            float chance = 0.75f - d * 0.012f;
            int acerta = sorte() < chance;
            float erro = acerta ? 0 : (sorte() < 0.5f ? -1.0f : 1.0f);
            marcar_rasto(1, bot.x + sinf(bot.ang) * 0.9f, 1.15f, bot.z + cosf(bot.ang) * 0.9f,
                         x + erro, y + 1.2f, z);
            if (acerta) { vida -= 16; dor = 8; }
            bot.espera = 11;
            if (!--bot.balas) bot.recarga = 80;
        }
    } else {
        float tx, tz, l;
        if (bot.viu > 30) bot.viu = 30;
        if (bot.viu) bot.viu--;
        if (quadro % 8 == 0 || hypotf(wx - bot.x, wz - bot.z) < 0.2f) caminho(x, z, &wx, &wz);
        tx = wx - bot.x; tz = wz - bot.z; l = hypotf(tx, tz);
        if (l > 0.05f && d > 1.5f) {
            mx = tx / l * 0.11f; mz = tz / l * 0.11f;
            bot.ang = atan2f(mx, mz);
        }
    }
    if (!bloqueado(bot.x + mx, 0, bot.z, x, z) || y > 1.8f) {
        if (!bloqueado(bot.x + mx, 0, bot.z, 999, 999)) bot.x += mx;
    }
    if (!bloqueado(bot.x, 0, bot.z + mz, x, z) || y > 1.8f) {
        if (!bloqueado(bot.x, 0, bot.z + mz, 999, 999)) bot.z += mz;
    }
    if (mx != 0 || mz != 0) bot.passo += 0.2f;
    else bot.passo = 0;
}

static void desenhar_rastos(void)
{
    int q, i;
    usar_textura(tex_lisa);
    for (q = 0; q < 2; q++) {
        if (!rasto_t[q]) continue;
        rasto_t[q]--;
        caixa(rasto_a[q][0], rasto_a[q][1] - 0.08f, rasto_a[q][2], 0.09f, 0.16f, 0.09f,
              RGB(255,230,90));                                /* clarao */
        for (i = 1; i < 14; i++) {
            float t = i / 14.0f;
            caixa(rasto_a[q][0] + (rasto_b[q][0] - rasto_a[q][0]) * t,
                  rasto_a[q][1] + (rasto_b[q][1] - rasto_a[q][1]) * t,
                  rasto_a[q][2] + (rasto_b[q][2] - rasto_a[q][2]) * t,
                  0.02f, 0.03f, 0.02f, RGB(255,215,110));
        }
    }
}

static void numero(int n, int x, int y, unsigned int cor)     /* digitos 3x5 */
{
    static const unsigned short f[10] = { 075557, 026227, 071747, 071717, 055711,
                                          074717, 074757, 071111, 075757, 075717 };
    int casas_n = n > 99 ? 3 : n > 9 ? 2 : 1, i, k;
    for (i = casas_n - 1; i >= 0; i--, n /= 10)
        for (k = 0; k < 15; k++)
            if (f[n % 10] & (1 << (14 - k)))
                rect(x + i * 12 + (k % 3) * 3, y + (k / 3) * 3, 3, 3, cor);
}

static void interface_jogo(void)
{
    int i;
    sceGuDisable(GU_TEXTURE_2D);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuEnable(GU_BLEND);
    if (dor) {                                                 /* levaste um tiro */
        dor--;
        rect(0, 0, 480, 6, 0xA00000FFu); rect(0, 266, 480, 6, 0xA00000FFu);
        rect(0, 0, 6, 272, 0xA00000FFu); rect(474, 0, 6, 272, 0xA00000FFu);
    }
    rect(186, 6, 108, 24, 0x90000000u);                        /* pontos */
    numero(pontos, 200, 10, RGB(90,190,255));
    numero(pontos_bot, 268, 10, RGB(255,120,60));
    rect(238, 14, 4, 4, 0xFFFFFFFFu); rect(238, 22, 4, 4, 0xFFFFFFFFu);
    rect(160, 258, 160, 8, 0x90000000u);                       /* a tua vida */
    if (vida > 0) rect(160, 258, vida * 160 / VIDA_MAX, 8, vida > 70 ? 0xFFFFFFFFu : 0xFF3030E0u);
    rect(190, 33, 100, 4, 0x90000000u);                        /* vida do bot */
    if (bot.vida > 0) rect(190, 33, bot.vida / 2, 4, 0xFF3050E0u);
    if (arma_na_mao) {                                         /* balas */
        rect(408, 46, 64, 22, 0x90000000u);
        numero(mun[arma_na_mao], 428, 50, recarga ? RGB(255,200,60) : 0xFFFFFFFFu);
    }
    if (fim_jogo) {                                            /* verde: ganhaste */
        rect(160, 96, 160, 60, pontos > pontos_bot ? 0xD0309030u : 0xD02020B0u);
        numero(pontos, 196, 118, 0xFFFFFFFFu);
        numero(pontos_bot, 268, 118, 0xFFFFFFFFu);
        rect(234, 124, 12, 3, 0xFFFFFFFFu);
    }
    sceGuDisable(GU_BLEND);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuEnable(GU_TEXTURE_2D);
}

static const char *nomes[N_ARMAS] = { "PUNHOS", "FUZIL", "SUBMETRA", "PISTOLA", "CACADEIRA", "SNIPER" };
static int num_dano, num_t, caveira_t, poder_t, poder_espera;

static void menu_bau(int sel)
{
    int i;
    sceGuDisable(GU_TEXTURE_2D);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuEnable(GU_BLEND);
    rect(40, 30, 400, 208, 0xE8201C1Au);
    texto("ARMAS", 200, 38, 3, 0xFFFFFFFFu);
    texto("AS TUAS", 52, 60, 2, 0xFF30C8FFu);
    for (i = 1; i < N_ARMAS; i++)                          /* em cima: as que tens */
        if (tem[i]) icone(i, 60 + i * 62, 54, 0xFFFFFFFFu);
    for (i = 1; i < N_ARMAS; i++) {                        /* cartoes */
        int x = 52 + (i - 1) * 76;
        rect(x, 90, 70, 58, i == sel ? 0xFF00A8F0u : 0xFF3A3430u);
        rect(x + 2, 92, 66, 54, 0xFF2A2522u);
        icone(i, x + 7, 100, 0xFFFFFFFFu);
        texto(nomes[i], x + 4, 134, 1, i == sel ? 0xFF30C8FFu : 0xFFC0C0C0u);
    }
    texto(nomes[sel], 52, 160, 3, 0xFF30C8FFu);
    texto("DANO", 52, 182, 2, 0xFFD0D0D0u);
    texto("CADENCIA", 52, 196, 2, 0xFFD0D0D0u);
    texto("BALAS", 52, 210, 2, 0xFFD0D0D0u);
    rect(130, 183, dano[sel] * 2, 6, 0xFFFFFFFFu);
    rect(130, 197, 240 - espera[sel] * 4 > 8 ? 240 - espera[sel] * 4 : 8, 6, 0xFFFFFFFFu);
    rect(130, 211, carrega[sel] * 6, 6, 0xFFFFFFFFu);
    texto("X ESCOLHER   BOLA SAIR", 260, 226, 2, 0xFF909090u);
    sceGuDisable(GU_BLEND);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuEnable(GU_TEXTURE_2D);
}

static void luneta(void)                                   /* mira 2x */
{
    int y;
    sceGuDisable(GU_TEXTURE_2D);
    sceGuDisable(GU_DEPTH_TEST);
    for (y = 0; y < 272; y += 2) {
        int dy = y + 1 - 136, q = 112 * 112 - dy * dy;
        int m = q > 0 ? (int)sqrtf((float)q) : 0;
        rect(0, y, 240 - m, 2, 0xFF101010u);
        rect(240 + m, y, 240 - m, 2, 0xFF101010u);
        if (m) { rect(240 - m, y, 5, 2, 0xFF35302Eu); rect(235 + m, y, 5, 2, 0xFF35302Eu); }
    }
    rect(128, 135, 80, 1, 0xFF000000u); rect(272, 135, 80, 1, 0xFF000000u);
    rect(240, 168, 1, 80, 0xFF000000u);
    rect(238, 134, 5, 5, 0xFF60FF30u);
    texto("X", 412, 250, 3, 0xFFFFFFFFu);
    numero(2, 398, 250, 0xFFFFFFFFu);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuEnable(GU_TEXTURE_2D);
}

static void interface_extra(int perto_bau, int perto_item)
{
    sceGuDisable(GU_TEXTURE_2D);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuEnable(GU_BLEND);
    if (num_t) {                                           /* numero do dano */
        num_t--;
        numero(num_dano, 254, 96 + num_t, RGB(255,230,40));
    }
    if (caveira_t) {                                       /* eliminaste */
        caveira_t--;
        rect(226, 42, 28, 20, 0xFF2020D0u); rect(232, 62, 16, 8, 0xFF2020D0u);
        rect(231, 49, 6, 7, 0xFFFFFFFFu); rect(243, 49, 6, 7, 0xFFFFFFFFu);
    }
    rect(8, 232, 66, 30, 0x90000000u);                     /* poder */
    texto("PODER", 14, 236, 2, poder_t ? RGB(90,200,255) : 0xFFFFFFFFu);
    rect(14, 251, poder_t ? poder_t * 54 / 300 : (900 - poder_espera) * 54 / 900, 5,
         poder_t ? RGB(90,200,255) : poder_espera ? 0xFF808080u : 0xFF40E060u);
    if (perto_bau) texto("SELECT ABRIR", 192, 208, 2, RGB(255,220,60));
    else if (perto_item >= 0) texto("SELECT APANHAR", 184, 208, 2, RGB(255,220,60));
    sceGuDisable(GU_BLEND);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuEnable(GU_TEXTURE_2D);
}

static void brilho(float x, float y, float z, float giro)   /* aura do poder */
{
    int i;
    usar_textura(tex_lisa);
    for (i = 0; i < 12; i++) {
        float a = giro * 4 + i * 0.9f, h = fmodf(i * 0.17f + giro * 1.3f, 1.9f);
        caixa(x + sinf(a) * 0.42f, y + h, z + cosf(a) * 0.42f, 0.025f, 0.22f, 0.025f,
              RGB(80, 190, 255));
    }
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
    float ox, oz;
    int start_antes = 0, antes = 0, menu = 0, sel = 1;
    int agachado = 0, mira2x = 0, no_ar = 0, nas_costas = 0;
    static const float comeco[3] = { 24, 22, 24 };
    float giro = 0;  /* adversario (parado nesta versao) */
    SceCtrlData pad;
    float perto = 5.0f, incl = 0.0f;
    int th = sceKernelCreateThread("callbacks", thread_callbacks, 0x11, 0x1000, 0, 0);

    if (th >= 0) sceKernelStartThread(th, 0, 0);
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    criar_treino();
    criar_bau();
    criar_textura();
    /* Fixa a pasta de trabalho para encontrar os modelos no PPSSPP/PSP. */
    sceIoChdir("ms0:/PSP/GAME/Arena");
    bz_weapons_init();
    bz_characters_init();
    novo_jogo(comeco[mapa], &x, &y, &z, &cam, &ang);
    iniciar_graficos();

    while (!sair) {
        float ax, az, frente, lado, nx, nz;
        sceCtrlReadBufferPositive(&pad, 1);

        if ((pad.Buttons & PSP_CTRL_START) && !start_antes) {   /* troca de mapa */
            mapa = (mapa + 1) % 3;
            n_blocos = 0;
            tipo_atual = T_NADA;
            if (mapa == 1) criar_armazem(); else if (mapa == 2) criar_treino(); else criar_mapa();
            criar_bau();
            vy = 0; incl = 0; menu = 0;
            novo_jogo(comeco[mapa], &x, &y, &z, &cam, &ang);
            agachado = mira2x = 0;
        }
        start_antes = (pad.Buttons & PSP_CTRL_START) != 0;

        if (fim_ronda && !--fim_ronda) {
            if (fim_jogo) { pontos = pontos_bot = fim_jogo = 0; }
            vy = 0; incl = 0;
            nova_ronda(&x, &y, &z, &cam, &ang);
        }
        ox = bot.morto ? 999 : bot.x;
        oz = bot.morto ? 999 : bot.z;

        int perto_bau = hypotf(bau_pos[mapa][0] - x, bau_pos[mapa][1] - z) < 2.2f && y < 1;
        {                          /* SELECT: mesa / apanhar / largar; setas: accoes */
            int novo = pad.Buttons & ~antes, k;
            antes = pad.Buttons;
            if (menu) {
                if (novo & PSP_CTRL_LEFT)  sel = sel > 1 ? sel - 1 : N_ARMAS - 1;
                if (novo & PSP_CTRL_RIGHT) sel = sel < N_ARMAS - 1 ? sel + 1 : 1;
                if (novo & PSP_CTRL_CROSS) {                          /* escolher */
                    tem[sel] = 1; arma_na_mao = sel; mun[sel] = carrega[sel];
                    recarga = 0; menu = 0;
                }
                if (novo & (PSP_CTRL_CIRCLE | PSP_CTRL_SELECT)) menu = 0;
                pad.Buttons = 0; pad.Lx = pad.Ly = 128;       /* parado no menu */
                antes |= PSP_CTRL_CROSS;
            } else if (vida > 0) {
                if (novo & PSP_CTRL_UP && !no_ar) { vy = 0.18f; agachado = 0; }
                if (novo & PSP_CTRL_DOWN) agachado = !agachado;
                if (novo & PSP_CTRL_LEFT) {                           /* trocar de arma */
                    do arma_na_mao = (arma_na_mao + 1) % N_ARMAS; while (!tem[arma_na_mao]);
                    recarga = 0;
                }
                if (novo & PSP_CTRL_RIGHT && !poder_espera) { poder_t = 300; poder_espera = 900; }
                if (novo & PSP_CTRL_LTRIGGER) mira2x = !mira2x;
                if (novo & PSP_CTRL_SELECT) {
                    k = item_perto(x, y, z);
                    if (perto_bau) { menu = 1; sel = arma_na_mao ? arma_na_mao : 1; mira2x = 0; }
                    else if (k >= 0 && !tem[itens[k].tipo]) {
                        arma_na_mao = itens[k].tipo; tem[arma_na_mao] = 1;
                        itens[k].tipo = 0; recarga = 0;
                    } else if (arma_na_mao) {
                        for (k = 0; k < MAX_ITENS && itens[k].tipo; k++) ;
                        if (k < MAX_ITENS) {
                            float lx = x + sinf(ang), lz = z + cosf(ang);
                            if (bloqueado(lx, y, lz, ox, oz)) { lx = x; lz = z; }
                            itens[k].tipo = arma_na_mao;
                            itens[k].x = lx; itens[k].z = lz; itens[k].y = apoio(lx, y, lz);
                            tem[arma_na_mao] = 0; arma_na_mao = 0; recarga = 0;
                        }
                    }
                }
            }
            if (!arma_na_mao || vida <= 0) mira2x = 0;
            nas_costas = 0;
            for (k = N_ARMAS - 1; k > 0; k--)
                if (tem[k] && k != arma_na_mao && k != 3) nas_costas = k;
            if (poder_t) poder_t--;
            if (poder_espera) poder_espera--;
            if (soco_t) soco_t--;
        }

        /* quadrado/bola rodam, triangulo/X olham cima/baixo; analogico move;
           R dispara; seta direita salta */
        if (pad.Buttons & PSP_CTRL_SQUARE) cam += mira2x ? 0.015f : (pad.Buttons & PSP_CTRL_RTRIGGER) ? 0.025f : 0.045f;
        if (pad.Buttons & PSP_CTRL_CIRCLE) cam -= mira2x ? 0.015f : (pad.Buttons & PSP_CTRL_RTRIGGER) ? 0.025f : 0.045f;
        if ((pad.Buttons & PSP_CTRL_TRIANGLE) && incl < 1.0f) incl += mira2x ? 0.012f : 0.03f;
        if ((pad.Buttons & PSP_CTRL_CROSS) && incl > -1.0f) incl -= mira2x ? 0.012f : 0.03f;
        ax = (pad.Lx - 128) / 128.0f;
        az = (pad.Ly - 128) / 128.0f;
        if (fabsf(ax) < 0.25f) ax = 0;  /* zona morta */
        if (fabsf(az) < 0.25f) az = 0;
        if (vida <= 0) ax = az = 0;

        frente = -az;
        lado = ax;
        {
            float vel = agachado ? 0.07f : poder_t ? 0.22f : 0.15f;
            if (mira2x) vel = 0.06f;
            nx = (sinf(cam) * frente - cosf(cam) * lado) * vel;
            nz = (cosf(cam) * frente + sinf(cam) * lado) * vel;
        }
        if (nx != 0 || nz != 0) passo += 0.08f + hypotf(nx, nz) * 1.1f;
        else passo = 0;
        if (nx != 0 || nz != 0) {          /* o corpo vira-se, suavemente, para onde anda */
            float alvo_ang = atan2f(nx, nz);
            ang += atan2f(sinf(alvo_ang - ang), cosf(alvo_ang - ang)) * 0.22f;
        }
        if (!bloqueado(x + nx, y, z, ox, oz)) x += nx;  /* eixos separados: */
        if (!bloqueado(x, y, z + nz, ox, oz)) z += nz;  /* desliza na parede */
        {
            float h = apoio(x, y, z);
                        vy -= 0.012f;                                /* gravidade */
            y += vy;
            h = apoio(x, y > h ? y : h, z);
            if (y <= h) { y = h; vy = 0; }
            no_ar = y > h + 0.05f;
        }

        sceGuStart(GU_DIRECT, lista);
        sceGuClearColor(RGB(150,195,230));
        sceGuClearDepth(0);
        sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);

        sceGumMatrixMode(GU_PROJECTION);
        sceGumLoadIdentity();
        sceGumPerspective(mira2x ? 34.0f : 65.0f, 16.0f / 9.0f, mira2x ? 0.3f : 0.5f, 150.0f);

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
            for (i = 1; i <= 20 && !mira2x; i++) {   /* afasta-se se nao houver parede */
                float t = i / 20.0f, d = 3.4f * t, lado = 0.65f * t;
                float tx = x - fx * d + rx * lado, tz = z - fz * d + rz * lado;
                float ty = y + (agachado ? 1.3f : 1.7f) + t * (0.50f - incl * 1.4f);
                if (ty > teto) ty = teto;
                if (camara_tapada(tx, ty, tz)) break;
                ex = tx; ey = ty; ez = tz; perto = d;
            }
            ey += (3.4f - perto) * 0.25f;       /* junto a parede, a camara sobe */
            if (ey > teto) ey = teto;
            {
                float o[3] = { ex, ey, ez };
                float a[3] = { x + fx * 4 + rx * 0.65f, y + 1.45f + incl * 2.6f - (3.4f - perto) * 0.3f,
                               z + fz * 4 + rz * 0.65f };
                if (mira2x) {                         /* pelos olhos */
                    o[0] = ex = x; o[1] = ey = y + (agachado ? 1.15f : 1.65f); o[2] = ez = z;
                    a[0] = x + fx * 4; a[1] = ey + incl * 2.4f; a[2] = z + fz * 4;
                }
                alvo_alto = agachado ? 0.8f : 1.3f;
                if (tiro_espera) tiro_espera--;
                if (recarga && !--recarga) mun[arma_na_mao] = carrega[arma_na_mao];
                if ((pad.Buttons & PSP_CTRL_RTRIGGER) && !menu && !fim_ronda) {
                    ang = cam;                                /* vira-se para disparar */
                    if (!tiro_espera && !recarga) {
                        disparar(x, y, z, ang, o, a, perto);
                        tiro_espera = espera[arma_na_mao];
                        if (arma_na_mao && !--mun[arma_na_mao]) recarga = 80;
                    }
                }
                if (arma_na_mao && !mun[arma_na_mao] && !recarga) recarga = 80;
                ScePspFVector3 olho = { ex, ey, ez };
                ScePspFVector3 alvo = { a[0], a[1], a[2] };
                ScePspFVector3 cima = { 0, 1, 0 };
                sceGumLookAt(&olho, &alvo, &cima);
            }
        }

        sceGumMatrixMode(GU_MODEL);
        sceGumLoadIdentity();

        if (mapa == 2) {
            sceGuFog(30.0f, 100.0f, RGB(140,142,142));
            desenhar_treino();
        } else if (mapa == 1) {
            sceGuFog(25.0f, 90.0f, RGB(110,110,108));
            desenhar_armazem();
        } else {
            sceGuFog(35.0f, 110.0f, RGB(150,195,230));
            cenario(x, y, z);
        }
        giro += 0.04f;
        desenhar_bau();
        desenhar_itens(giro);
        if (poder_t) brilho(x, y, z, giro);
        if (!fim_ronda && !menu) {
            pensar_bot(x, y, z);
            if (bot.vida <= 0) { bot.morto = 1; pontos++; fim_ronda = 120; caveira_t = 90; }
            else if (vida <= 0) { pontos_bot++; fim_ronda = 120; }
            if (fim_ronda && (pontos >= PARA_GANHAR || pontos_bot >= PARA_GANHAR)) {
                fim_jogo = 1; fim_ronda = 300;
            }
        }
        if (perto > 0.8f && !mira2x)     /* camara colada: nao tapa o ecra */
            boneco(x, y, z, ang, passo, arma_na_mao, RGB(214,218,226), vida <= 0,
                   no_ar ? 2 : agachado, nas_costas, soco_t, 0, 0);
        boneco(bot.x, 0, bot.z, bot.ang, bot.passo, 1, RGB(178,48,42), bot.morto, 0, 0, 0, 2, bot.impacto);
        desenhar_rastos();
        if (ult_t) { num_dano = ult_dano; num_t = ult_t; ult_t = 0; }
        if (mira2x) luneta(); else mira();
        interface_armas(0, 0, -1);
        interface_jogo();
        interface_extra(perto_bau && !menu, item_perto(x, y, z));
        if (menu) menu_bau(sel);

        sceGuFinish();
        sceGuSync(0, 0);
        sceDisplayWaitVblankStart();
        sceGuSwapBuffers();
    }

    bz_characters_shutdown();
    bz_weapons_shutdown();
    sceGuTerm();
    sceKernelExitGame();
    return 0;
}
