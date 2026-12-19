// Battle Zone Football PSP - fluxo de arranque
// Capa -> Menu -> "Pressione X" -> Selecao de animes -> Carregamento -> Jogo (provisorio)

#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspgu.h>
#include <math.h>

PSP_MODULE_INFO("BattleZone", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#define BUF_W 512
#define SCR_W 480
#define SCR_H 272

// ---------------------------------------------------------------
// Imagens embutidas no EBOOT (geradas por convert_assets.py)
// ---------------------------------------------------------------
#define INCBIN(sym, file)                \
    __asm__(".pushsection .rodata\n"     \
            ".balign 64\n"               \
            ".global " #sym "\n"         \
            #sym ":\n"                   \
            ".incbin \"" file "\"\n"     \
            ".popsection\n");            \
    extern const unsigned char sym[]

INCBIN(img_capa,    "assets/capa.raw");
INCBIN(img_loading, "assets/capa_loading.raw");
INCBIN(img_menu,    "assets/menu.raw");
INCBIN(img_selecao, "assets/selecao_animes.raw");
INCBIN(img_start,   "assets/start.raw");

// ---------------------------------------------------------------
// Callback de saida (botao HOME)
// ---------------------------------------------------------------
static int exit_callback(int arg1, int arg2, void *common)
{
    sceKernelExitGame();
    return 0;
}

static int callback_thread(SceSize args, void *argp)
{
    int cbid = sceKernelCreateCallback("Exit Callback", exit_callback, NULL);
    sceKernelRegisterExitCallback(cbid);
    sceKernelSleepThreadCB();
    return 0;
}

static void setup_callbacks(void)
{
    int thid = sceKernelCreateThread("update_thread", callback_thread, 0x11, 0xFA0, 0, 0);
    if (thid >= 0)
        sceKernelStartThread(thid, 0, 0);
}

// ---------------------------------------------------------------
// Graficos (GU)
// ---------------------------------------------------------------
static unsigned int __attribute__((aligned(16))) list[262144];

typedef struct { float u, v; float x, y, z; } TVertex;
typedef struct { unsigned int c; float x, y, z; } CVertex;

#define RGBA(r, g, b, a) (((unsigned)(a) << 24) | ((unsigned)(b) << 16) | ((unsigned)(g) << 8) | (unsigned)(r))

static void init_gu(void)
{
    sceGuInit();
    sceGuStart(GU_DIRECT, list);
    sceGuDrawBuffer(GU_PSM_8888, (void *)0, BUF_W);
    sceGuDispBuffer(SCR_W, SCR_H, (void *)0x88000, BUF_W);
    sceGuDepthBuffer((void *)0x110000, BUF_W);
    sceGuOffset(2048 - (SCR_W / 2), 2048 - (SCR_H / 2));
    sceGuViewport(2048, 2048, SCR_W, SCR_H);
    sceGuDepthRange(65535, 0);
    sceGuScissor(0, 0, SCR_W, SCR_H);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuFrontFace(GU_CW);
    sceGuShadeModel(GU_SMOOTH);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuDisable(GU_ALPHA_TEST);
    sceGuDisable(GU_CULL_FACE);
    sceGuDisable(GU_LIGHTING);
    sceGuDisable(GU_CLIP_PLANES);
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
}

static void frame_begin(void)
{
    sceGuStart(GU_DIRECT, list);
    sceGuClearColor(0xff000000);
    sceGuClear(GU_COLOR_BUFFER_BIT);
}

static void frame_end(void)
{
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuSwapBuffers();
}

static void draw_image(const unsigned char *img)
{
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(GU_PSM_8888, 0, 0, 0);
    sceGuTexImage(0, 512, 512, 512, img);
    sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGBA);
    sceGuTexFilter(GU_LINEAR, GU_LINEAR);
    sceGuTexScale(1.0f, 1.0f);
    sceGuTexOffset(0.0f, 0.0f);
    sceGuTexWrap(GU_CLAMP, GU_CLAMP);
    sceGuAmbientColor(0xffffffff);
    sceGuTexFlush();
    sceGuTexSync();

    TVertex *v = (TVertex *)sceGuGetMemory(2 * sizeof(TVertex));
    v[0].u = 0.0f;           v[0].v = 0.0f;
    v[0].x = 0.0f;           v[0].y = 0.0f;           v[0].z = 0.0f;
    v[1].u = 480.0f / 512.0f; v[1].v = 272.0f / 512.0f;
    v[1].x = 480.0f;         v[1].y = 272.0f;         v[1].z = 0.0f;
    sceGuDrawArray(GU_SPRITES, GU_TEXTURE_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_2D, 2, 0, v);
}

static void fill_rect(float x, float y, float w, float h, unsigned int color)
{
    sceGuDisable(GU_TEXTURE_2D);
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);

    CVertex *v = (CVertex *)sceGuGetMemory(2 * sizeof(CVertex));
    v[0].c = color; v[0].x = x;     v[0].y = y;     v[0].z = 0.0f;
    v[1].c = color; v[1].x = x + w; v[1].y = y + h; v[1].z = 0.0f;
    sceGuDrawArray(GU_SPRITES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D, 2, 0, v);
}

static void frame_rect(float x, float y, float w, float h, float t, unsigned int c)
{
    fill_rect(x, y, w, t, c);
    fill_rect(x, y + h - t, w, t, c);
    fill_rect(x, y + t, t, h - 2 * t, c);
    fill_rect(x + w - t, y + t, t, h - 2 * t, c);
}

// ---------------------------------------------------------------
// Estados do jogo
// ---------------------------------------------------------------
enum { ST_COVER, ST_MENU, ST_START, ST_SELECT, ST_LOADING, ST_GAME };

static int state = ST_COVER;
static int next_state = -1;
static int fade = 255;       // 255 = tudo preto, 0 = imagem normal
static int state_time = 0;

static int menu_sel = 0;     // 0 Jogar, 1 Torneio, 2 Configuracoes, 3 Sair
static int menu_flash = 0;   // aviso "ainda nao disponivel"
static int team = 0;         // 0 Black Clover, 1 Solo Leveling

static float px = 240, py = 136; // jogador (ecra provisorio do jogo)

// Posicao dos botoes do menu.png (ajusta aqui se o realce nao encaixar)
#define BTN_X 338.0f
#define BTN_W 134.0f
#define BTN_H 26.0f
static const float btn_y[4] = { 140.0f, 171.0f, 199.0f, 228.0f };

static void goto_state(int s)
{
    if (next_state < 0)
        next_state = s;
}

static void update_fade(void)
{
    if (next_state >= 0) {
        fade += 24;
        if (fade >= 255) {
            fade = 255;
            state = next_state;
            next_state = -1;
            state_time = 0;
        }
    } else if (fade > 0) {
        fade -= 16;
        if (fade < 0)
            fade = 0;
    }
}

static void draw_game(void)
{
    // campo provisorio
    fill_rect(0, 0, 480, 272, RGBA(40, 130, 50, 255));
    unsigned int w = RGBA(255, 255, 255, 255);
    frame_rect(12, 12, 456, 248, 2, w);
    fill_rect(239, 12, 2, 248, w);
    frame_rect(204, 100, 72, 72, 2, w);
    frame_rect(12, 84, 40, 104, 2, w);
    frame_rect(428, 84, 40, 104, 2, w);
    // bola
    fill_rect(236, 132, 8, 8, w);
    // jogador na cor da equipa escolhida
    unsigned int cor = (team == 0) ? RGBA(255, 200, 0, 255) : RGBA(150, 60, 255, 255);
    fill_rect(px - 7, py - 7, 14, 14, cor);
}

int main(void)
{
    setup_callbacks();
    init_gu();

    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    sceKernelDcacheWritebackAll();

    SceCtrlData pad;
    unsigned int old = 0;

    while (1) {
        sceCtrlPeekBufferPositive(&pad, 1);
        unsigned int pressed = pad.Buttons & ~old;
        old = pad.Buttons;
        if (next_state >= 0)
            pressed = 0; // ignora botoes durante a transicao

        state_time++;
        if (menu_flash > 0)
            menu_flash--;

        int pulse = 150 + (int)(90.0f * sinf(state_time * 0.18f));

        frame_begin();

        switch (state) {
        case ST_COVER:
            draw_image(img_capa);
            if (pressed & (PSP_CTRL_START | PSP_CTRL_CROSS) || state_time > 240)
                goto_state(ST_MENU);
            break;

        case ST_MENU:
            draw_image(img_menu);
            if (pressed & PSP_CTRL_DOWN)
                menu_sel = (menu_sel + 1) % 4;
            if (pressed & PSP_CTRL_UP)
                menu_sel = (menu_sel + 3) % 4;
            if (pressed & PSP_CTRL_CROSS) {
                if (menu_sel == 0)
                    goto_state(ST_START);
                else if (menu_sel == 3)
                    sceKernelExitGame();
                else
                    menu_flash = 30; // Torneio/Configuracoes: ainda nao existem
            }
            {
                unsigned int c = (menu_flash > 0) ? RGBA(255, 40, 40, 230)
                                                  : RGBA(255, 255, 255, pulse);
                frame_rect(BTN_X, btn_y[menu_sel], BTN_W, BTN_H, 3, c);
            }
            break;

        case ST_START:
            draw_image(img_start);
            if (pressed & PSP_CTRL_CROSS)
                goto_state(ST_SELECT);
            if (pressed & PSP_CTRL_TRIANGLE)
                goto_state(ST_MENU);
            break;

        case ST_SELECT:
            draw_image(img_selecao);
            if (pressed & PSP_CTRL_LEFT)
                team = 0;
            if (pressed & PSP_CTRL_RIGHT)
                team = 1;
            if (pressed & PSP_CTRL_CROSS)
                goto_state(ST_LOADING);
            if (pressed & PSP_CTRL_TRIANGLE)
                goto_state(ST_START);
            // escurece o lado nao escolhido e destaca o escolhido
            if (team == 0) {
                fill_rect(240, 0, 240, 246, RGBA(0, 0, 0, 150));
                frame_rect(2, 2, 236, 242, 3, RGBA(255, 255, 255, pulse));
            } else {
                fill_rect(0, 0, 240, 246, RGBA(0, 0, 0, 150));
                frame_rect(242, 2, 236, 242, 3, RGBA(255, 255, 255, pulse));
            }
            break;

        case ST_LOADING:
            draw_image(img_loading);
            {
                float prog = state_time / 180.0f; // ~3 segundos
                if (prog > 1.0f)
                    prog = 1.0f;
                fill_rect(58, 234, 364, 12, RGBA(0, 0, 0, 200));
                fill_rect(60, 236, 360.0f * prog, 8, RGBA(0, 200, 255, 255));
                if (prog >= 1.0f)
                    goto_state(ST_GAME);
            }
            break;

        case ST_GAME:
            if (pad.Buttons & PSP_CTRL_LEFT)  px -= 2;
            if (pad.Buttons & PSP_CTRL_RIGHT) px += 2;
            if (pad.Buttons & PSP_CTRL_UP)    py -= 2;
            if (pad.Buttons & PSP_CTRL_DOWN)  py += 2;
            if (pad.Lx < 100 || pad.Lx > 156) px += (pad.Lx - 128) / 64.0f;
            if (pad.Ly < 100 || pad.Ly > 156) py += (pad.Ly - 128) / 64.0f;
            if (px < 20) px = 20;
            if (px > 460) px = 460;
            if (py < 20) py = 20;
            if (py > 252) py = 252;
            if (pressed & PSP_CTRL_TRIANGLE)
                goto_state(ST_MENU);
            draw_game();
            break;
        }

        update_fade();
        if (fade > 0)
            fill_rect(0, 0, 480, 272, RGBA(0, 0, 0, fade));

        frame_end();
    }

    return 0;
}
