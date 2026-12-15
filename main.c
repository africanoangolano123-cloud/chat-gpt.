/* Arena Gladiador - versao 4: texturas, formas redondas, arena redonda, casas, torre, movimento, camara e colisoes */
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
typedef struct { float x, z, lx, lz, base, topo; unsigned int cor; } Bloco;
static unsigned int __attribute__((aligned(16))) tex_pedra[64 * 64];
static unsigned int __attribute__((aligned(16))) tex_madeira[64 * 64];
static unsigned int __attribute__((aligned(16))) tex_lisa[8 * 8];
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
            vert(&v[n++], cu[q] * largo * 0.5f, cv[q] * alto * 0.5f, sombra(cor, luz[f]),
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
    Bloco b = { x, z, lx, lz, base, topo, cor };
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

static int na_casa(int i, float x, float z)
{
    return fabsf(x - casas[i][0]) < 4.2f && fabsf(z - casas[i][1]) < 3.6f;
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
        if (!na_casa(i, px, pz)) {       /* o telhado desaparece quando se entra */
            usar_textura(tex_pedra);
            peca(x, 3.0f, z, 4.4f, 0.4f, 3.9f, RGB(150,60,45));
            peca(x, 3.4f, z, 3.2f, 0.5f, 2.6f, RGB(165,70,50));
            peca(x, 3.9f, z, 1.8f, 0.5f, 1.3f, RGB(180,80,55));
            usar_textura(tex_lisa);
        }
    }
    if (!(py > 1.5f && fabsf(px) < 4.5f && fabsf(pz) < 4.5f)) {
        peca(0, 5.0f, 0, 4.4f, 0.4f, 4.4f, RGB(120,45,35));  /* telhado da torre */
        caixa(0, 5.4f, 0, 0.1f, 2.0f, 0.1f, RGB(60,60,60));
        caixa(0.8f, 6.6f, 0, 0.7f, 0.8f, 0.04f, RGB(185,30,30));
    }
    usar_textura(tex_lisa);
    for (i = 0; i < 6; i++) arvore(arvores[i][0], arvores[i][1]);
    for (i = 0; i < 8; i++) palmeira(palmeiras[i][0], palmeiras[i][1]);
    for (i = 0; i < 8; i++) barril(barris[i][0], barris[i][1]);
}

/* perna (ou braco) que roda a partir da anca (ou ombro) */
static void membro(float x, float y, float balanco, float r1, float r2, float comp,
                   unsigned int cima, unsigned int ponta)
{
    ScePspFVector3 p = { x, y, 0 };
    sceGumPushMatrix();
    sceGumTranslate(&p);
    sceGumRotateX(balanco);
    cilindro(0, -comp * 0.55f, 0, r2 * 1.1f, r1, comp * 0.55f, cima);
    cilindro(0, -comp, 0, r2 * 0.8f, r2, comp * 0.45f, cima);
    bola(0, -comp, 0.03f, r2 * 1.1f, r2, ponta);      /* mao ou bota */
    sceGumPopMatrix();
}

static void boneco(float x, float y, float z, float ang, float passo, unsigned int roupa)
{
    ScePspFVector3 pos = { x, y, z };
    const unsigned int pele = RGB(175,120,85), calca = RGB(55,55,50), bota = RGB(35,28,22);
    float b = sinf(passo) * 0.6f;
    usar_textura(tex_lisa);
    sombra_chao(x, y, z, 0.6f);
    usar_textura(tex_lisa);
    sceGumPushMatrix();
    sceGumTranslate(&pos);
    sceGumRotateY(ang);
    membro(-0.16f, 0.90f,  b, 0.15f, 0.10f, 0.82f, calca, bota);
    membro( 0.16f, 0.90f, -b, 0.15f, 0.10f, 0.82f, calca, bota);
    cilindro(0, 0.85f, 0, 0.24f, 0.23f, 0.17f, RGB(60,42,25));      /* cinto */
    cilindro(0, 1.00f, 0, 0.23f, 0.34f, 0.45f, roupa);              /* tronco */
    cilindro(0, 1.45f, 0, 0.34f, 0.12f, 0.13f, roupa);              /* ombros */
    cilindro(0, 1.55f, 0, 0.09f, 0.09f, 0.10f, pele);               /* pescoco */
    bola(0, 1.80f, 0, 0.18f, 0.21f, pele);                          /* cabeca */
    bola(0, 1.90f, -0.04f, 0.20f, 0.15f, RGB(40,28,20));            /* cabelo */
    membro(-0.40f, 1.45f, -b * 0.7f, 0.11f, 0.08f, 0.68f, roupa, pele);
    membro( 0.40f, 1.45f, -0.9f,     0.11f, 0.08f, 0.68f, roupa, pele);  /* braco armado */
    caixa(0.40f, 0.98f, 0.66f, 0.06f, 0.14f, 0.36f, RGB(35,35,38));      /* arma */
    caixa(0.40f, 1.03f, 1.10f, 0.03f, 0.05f, 0.12f, RGB(20,20,22));
    sceGumPopMatrix();
}

static int toca(const Bloco *b, float x, float z, float r)
{
    return fabsf(x - b->x) < b->lx + r && fabsf(z - b->z) < b->lz + r;
}

/* 1 se o jogador, com os pes na altura y, nao pode estar em (x,z) */
static int bloqueado(float x, float y, float z, float ox, float oz)
{
    int i;
    if (x * x + z * z > (ARENA - 0.6f) * (ARENA - 0.6f)) return 1;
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
    if (x * x + z * z > (ARENA - 0.3f) * (ARENA - 0.3f)) return 1;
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
    float passo = 0, x = 0, y = 0, z = 24, vy = 0, ang = GU_PI, cam = GU_PI;
    const float ox = 0, oz = -24;  /* adversario (parado nesta versao) */
    SceCtrlData pad;
    int th = sceKernelCreateThread("callbacks", thread_callbacks, 0x11, 0x1000, 0, 0);

    if (th >= 0) sceKernelStartThread(th, 0, 0);
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    criar_mapa();
    criar_textura();
    iniciar_graficos();

    while (!sair) {
        float ax, az, frente, lado, nx, nz;
        sceCtrlReadBufferPositive(&pad, 1);

        /* L e R rodam a camara; analogico move; X salta */
        if (pad.Buttons & PSP_CTRL_LTRIGGER) cam += 0.045f;
        if (pad.Buttons & PSP_CTRL_RTRIGGER) cam -= 0.045f;
        ax = (pad.Lx - 128) / 128.0f;
        az = (pad.Ly - 128) / 128.0f;
        if (fabsf(ax) < 0.25f) ax = 0;  /* zona morta */
        if (fabsf(az) < 0.25f) az = 0;

        frente = -az;
        lado = ax;
        nx = (sinf(cam) * frente - cosf(cam) * lado) * 0.14f;
        nz = (cosf(cam) * frente + sinf(cam) * lado) * 0.14f;
        if (nx != 0 || nz != 0) { ang = atan2f(nx, nz); passo += 0.22f; }
        else passo = 0;
        if (!bloqueado(x + nx, y, z, ox, oz)) x += nx;  /* eixos separados: */
        if (!bloqueado(x, y, z + nz, ox, oz)) z += nz;  /* desliza na parede */
        {
            float h = apoio(x, y, z);
            if ((pad.Buttons & PSP_CTRL_CROSS) && y <= h + 0.01f) vy = 0.18f;
            vy -= 0.012f;                                /* gravidade */
            y += vy;
            h = apoio(x, y > h ? y : h, z);
            if (y <= h) { y = h; vy = 0; }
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
            float ex = x, ey = y + 1.6f, ez = z;
            int i;
            for (i = 1; i <= 20; i++) {  /* a camara aproxima-se se houver parede */
                float d = i * 0.28f;
                float tx = x - sinf(cam) * d, ty = y + 1.6f + i * 0.11f, tz = z - cosf(cam) * d;
                if (camara_tapada(tx, ty, tz)) break;
                ex = tx; ey = ty; ez = tz;
            }
            if (ex == x && ez == z) { ex -= sinf(cam) * 0.1f; ez -= cosf(cam) * 0.1f; }
            ScePspFVector3 olho = { ex, ey, ez };
            ScePspFVector3 alvo = { x + sinf(cam), y + 1.4f, z + cosf(cam) };
            ScePspFVector3 cima = { 0, 1, 0 };
            sceGumLookAt(&olho, &alvo, &cima);
        }

        sceGumMatrixMode(GU_MODEL);
        sceGumLoadIdentity();

        cenario(x, y, z);
        boneco(x, y, z, ang, passo, RGB(70,95,60));
        boneco(ox, 0, oz, 0, 0, RGB(140,50,40));

        sceGuFinish();
        sceGuSync(0, 0);
        sceDisplayWaitVblankStart();
        sceGuSwapBuffers();
    }

    sceGuTerm();
    sceKernelExitGame();
    return 0;
}