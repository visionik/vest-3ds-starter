/*
 * Native ARMv6K LLVM Host for Vest 3DS Tunnel Runner (ZERO wasm2c!).
 * Links clang-compiled tunnel3d_llvm.o + verin_rt.c + verin_sys_3ds.c
 * directly with devkitARM + libctru + citro2d + citro3d + tex3ds + ndsp.
 */
#include <3ds.h>
#include <citro2d.h>
#include <citro3d.h>
#include <tex3ds.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "vshader_shbin.h"
#include "tile_t3x.h"
#include "sprites_t3x.h"
#include "verin_rt.h"

/* Native LLVM exports from tunnel3d.ll */
extern void    *verin_machine_new(int32_t fuel_limit, uint8_t fast_mode);
extern void     verin_machine_start(void *m);
extern void     verin_machine_free(void *m);
extern int32_t  verin_machine_step_raw(void *m, int32_t event_id, const VerinVal *args, int32_t nargs);
extern int32_t *verin_buf_ptr_input_buf(void *m);
extern float   *verin_buf_ptr_cmd_buf(void *m);
extern int32_t *verin_buf_ptr_cmd_meta(void *m);

/* ---------------- SD Card High-Score Persistence ---------------- */
#define SAVE_DIR  "sdmc:/3ds/vest_tunnel3d"
#define SAVE_PATH "sdmc:/3ds/vest_tunnel3d/save.bin"

static int32_t save_load_best(void) {
    FILE *f = fopen(SAVE_PATH, "rb");
    if (!f) return 0;
    int32_t best = 0;
    if (fread(&best, sizeof(best), 1, f) != 1 || best < 0) best = 0;
    fclose(f);
    return best;
}

static void save_store_best(int32_t best) {
    mkdir("sdmc:/3ds", 0777);
    mkdir(SAVE_DIR, 0777);
    FILE *f = fopen(SAVE_PATH, "wb");
    if (!f) return;
    fwrite(&best, sizeof(best), 1, f);
    fclose(f);
}

#define DISPLAY_TRANSFER_FLAGS \
    (GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) | \
     GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) | \
     GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO))

typedef struct {
    float pos[3];
    float nrm[3];
    float uv[2];
} Vertex;

static const Vertex kCubeVerts[36] = {
    {{-0.5f,-0.5f, 0.5f},{ 0, 0, 1},{0,0}},{{ 0.5f,-0.5f, 0.5f},{ 0, 0, 1},{1,0}},{{ 0.5f, 0.5f, 0.5f},{ 0, 0, 1},{1,1}},
    {{ 0.5f, 0.5f, 0.5f},{ 0, 0, 1},{1,1}},{{-0.5f, 0.5f, 0.5f},{ 0, 0, 1},{0,1}},{{-0.5f,-0.5f, 0.5f},{ 0, 0, 1},{0,0}},
    {{-0.5f,-0.5f,-0.5f},{ 0, 0,-1},{0,0}},{{-0.5f, 0.5f,-0.5f},{ 0, 0,-1},{0,1}},{{ 0.5f, 0.5f,-0.5f},{ 0, 0,-1},{1,1}},
    {{ 0.5f, 0.5f,-0.5f},{ 0, 0,-1},{1,1}},{{ 0.5f,-0.5f,-0.5f},{ 0, 0,-1},{1,0}},{{-0.5f,-0.5f,-0.5f},{ 0, 0,-1},{0,0}},
    {{ 0.5f,-0.5f,-0.5f},{ 1, 0, 0},{0,0}},{{ 0.5f, 0.5f,-0.5f},{ 1, 0, 0},{0,1}},{{ 0.5f, 0.5f, 0.5f},{ 1, 0, 0},{1,1}},
    {{ 0.5f, 0.5f, 0.5f},{ 1, 0, 0},{1,1}},{{ 0.5f,-0.5f, 0.5f},{ 1, 0, 0},{1,0}},{{ 0.5f,-0.5f,-0.5f},{ 1, 0, 0},{0,0}},
    {{-0.5f,-0.5f,-0.5f},{-1, 0, 0},{0,0}},{{-0.5f,-0.5f, 0.5f},{-1, 0, 0},{1,0}},{{-0.5f, 0.5f, 0.5f},{-1, 0, 0},{1,1}},
    {{-0.5f, 0.5f, 0.5f},{-1, 0, 0},{1,1}},{{-0.5f, 0.5f,-0.5f},{-1, 0, 0},{0,1}},{{-0.5f,-0.5f,-0.5f},{-1, 0, 0},{0,0}},
    {{-0.5f, 0.5f,-0.5f},{ 0, 1, 0},{0,0}},{{-0.5f, 0.5f, 0.5f},{ 0, 1, 0},{0,1}},{{ 0.5f, 0.5f, 0.5f},{ 0, 1, 0},{1,1}},
    {{ 0.5f, 0.5f, 0.5f},{ 0, 1, 0},{1,1}},{{ 0.5f, 0.5f,-0.5f},{ 0, 1, 0},{1,0}},{{-0.5f, 0.5f,-0.5f},{ 0, 1, 0},{0,0}},
    {{-0.5f,-0.5f,-0.5f},{ 0,-1, 0},{0,0}},{{ 0.5f,-0.5f,-0.5f},{ 0,-1, 0},{1,0}},{{ 0.5f,-0.5f, 0.5f},{ 0,-1, 0},{1,1}},
    {{ 0.5f,-0.5f, 0.5f},{ 0,-1, 0},{1,1}},{{-0.5f,-0.5f, 0.5f},{ 0,-1, 0},{0,1}},{{-0.5f,-0.5f,-0.5f},{ 0,-1, 0},{0,0}},
};

#include "pyramid_mesh.h"

#define SFX_SAMPLE_RATE 22050
#define SFX_SAMPLES     2205
#define BGM_SAMPLES     (22050 * 4) /* 4-second looping synthwave arpeggio */

static bool g_audioOk = false;
static bool g_bgmMuted = false;
static int16_t *g_sfxBuf[4] = {NULL, NULL, NULL, NULL};
static ndspWaveBuf g_waveBuf[4];
static int16_t *g_bgmBuf = NULL;
static ndspWaveBuf g_bgmWaveBuf;

static void audio_init(void) {
    if (R_FAILED(ndspInit())) return;
    g_audioOk = true;
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);

    /* Channel 0: SFX */
    ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
    ndspChnSetRate(0, SFX_SAMPLE_RATE);
    ndspChnSetFormat(0, NDSP_FORMAT_MONO_PCM16);

    const float freqs[4] = {523.25f, 783.99f, 220.00f, 1100.0f};
    for (int s = 0; s < 4; s++) {
        g_sfxBuf[s] = (int16_t *)linearAlloc(SFX_SAMPLES * sizeof(int16_t));
        for (int i = 0; i < SFX_SAMPLES; i++) {
            float t = (float)i / (float)SFX_SAMPLE_RATE;
            float frac = (float)i / (float)SFX_SAMPLES;
            float env = 1.0f - frac;
            float f = (s == 3) ? (1100.0f - 780.0f * frac) : freqs[s];
            g_sfxBuf[s][i] = (int16_t)(sinf(2.0f * (float)M_PI * f * t) * env * 15000.0f);
        }
        DSP_FlushDataCache(g_sfxBuf[s], SFX_SAMPLES * sizeof(int16_t));
        memset(&g_waveBuf[s], 0, sizeof(ndspWaveBuf));
        g_waveBuf[s].data_vaddr = g_sfxBuf[s];
        g_waveBuf[s].nsamples = SFX_SAMPLES;
    }

    /* Channel 1: Looping procedural synthwave chiptune BGM */
    ndspChnSetInterp(1, NDSP_INTERP_LINEAR);
    ndspChnSetRate(1, SFX_SAMPLE_RATE);
    ndspChnSetFormat(1, NDSP_FORMAT_MONO_PCM16);
    g_bgmBuf = (int16_t *)linearAlloc(BGM_SAMPLES * sizeof(int16_t));
    if (g_bgmBuf) {
        const float bassNotes[8] = {110.0f, 110.0f, 130.81f, 130.81f, 146.83f, 146.83f, 98.0f, 123.47f};
        const float arpNotes[16] = {
            220.0f, 261.63f, 329.63f, 440.0f, 261.63f, 329.63f, 392.0f, 523.25f,
            293.66f, 349.23f, 440.0f, 587.33f, 196.0f, 246.94f, 293.66f, 392.0f
        };
        for (int i = 0; i < BGM_SAMPLES; i++) {
            float t = (float)i / (float)SFX_SAMPLE_RATE;
            int step16 = (int)(t * 4.0f) & 15;
            int step8  = (int)(t * 2.0f) & 7;
            float beatFrac = fmodf(t * 4.0f, 1.0f);
            float env = 1.0f - beatFrac * 0.75f;
            float bass = (sinf(2.0f * (float)M_PI * bassNotes[step8] * t) > 0.0f) ? 0.35f : -0.35f;
            float arp  = sinf(2.0f * (float)M_PI * arpNotes[step16] * t) * env * 0.55f;
            g_bgmBuf[i] = (int16_t)((bass + arp) * 4200.0f);
        }
        DSP_FlushDataCache(g_bgmBuf, BGM_SAMPLES * sizeof(int16_t));
        memset(&g_bgmWaveBuf, 0, sizeof(ndspWaveBuf));
        g_bgmWaveBuf.data_vaddr = g_bgmBuf;
        g_bgmWaveBuf.nsamples = BGM_SAMPLES;
        g_bgmWaveBuf.looping = true;
        float bgmMix[12] = {0};
        bgmMix[0] = 0.45f; bgmMix[1] = 0.45f;
        ndspChnSetMix(1, bgmMix);
        ndspChnWaveBufAdd(1, &g_bgmWaveBuf);
    }
}

static void audio_toggle_bgm(void) {
    if (!g_audioOk) return;
    g_bgmMuted = !g_bgmMuted;
    float bgmMix[12] = {0};
    bgmMix[0] = g_bgmMuted ? 0.0f : 0.45f;
    bgmMix[1] = g_bgmMuted ? 0.0f : 0.45f;
    ndspChnSetMix(1, bgmMix);
}

static void audio_play_sfx(int sfx_id, float volume) {
    if (!g_audioOk || sfx_id < 1 || sfx_id > 4) return;
    float mix[12] = {0};
    mix[0] = volume;
    mix[1] = volume;
    ndspChnSetMix(0, mix);
    ndspChnWaveBufClear(0);
    ndspChnWaveBufAdd(0, &g_waveBuf[sfx_id - 1]);
}

static void audio_fini(void) {
    if (!g_audioOk) return;
    ndspExit();
    for (int s = 0; s < 4; s++) {
        if (g_sfxBuf[s]) linearFree(g_sfxBuf[s]);
    }
    if (g_bgmBuf) linearFree(g_bgmBuf);
}

static DVLB_s *g_dvlb = NULL;
static shaderProgram_s g_program;
static int g_uProj, g_uModelView, g_uTint, g_uFog;
static void *g_vboAll = NULL;
static C3D_Tex g_tileTex;
static bool g_tileTexOk = false;
static C2D_SpriteSheet g_spriteSheet = NULL;
static C2D_Sprite g_badgeSprite;
static C2D_TextBuf g_textBuf = NULL;

static void scene_init(void) {
    g_dvlb = DVLB_ParseFile((u32 *)vshader_shbin, vshader_shbin_size);
    shaderProgramInit(&g_program);
    shaderProgramSetVsh(&g_program, &g_dvlb->DVLE[0]);

    g_uProj      = shaderInstanceGetUniformLocation(g_program.vertexShader, "projection");
    g_uModelView = shaderInstanceGetUniformLocation(g_program.vertexShader, "modelView");
    g_uTint      = shaderInstanceGetUniformLocation(g_program.vertexShader, "tintColor");
    g_uFog       = shaderInstanceGetUniformLocation(g_program.vertexShader, "fogColor");

    size_t totalVerts = 36 + kPyramidVerts_count;
    g_vboAll = linearAlloc(totalVerts * sizeof(Vertex));
    memcpy(g_vboAll, kCubeVerts, 36 * sizeof(Vertex));
    memcpy((Vertex *)g_vboAll + 36, kPyramidVerts, kPyramidVerts_count * sizeof(Vertex));

    Tex3DS_Texture t3x = Tex3DS_TextureImport(tile_t3x, tile_t3x_size, &g_tileTex, NULL, false);
    if (t3x) {
        Tex3DS_TextureFree(t3x);
        C3D_TexSetFilter(&g_tileTex, GPU_LINEAR, GPU_LINEAR);
        C3D_TexSetWrap(&g_tileTex, GPU_REPEAT, GPU_REPEAT);
        g_tileTexOk = true;
    }

    g_spriteSheet = C2D_SpriteSheetLoadFromMem(sprites_t3x, sprites_t3x_size);
    if (g_spriteSheet) {
        C2D_SpriteFromSheet(&g_badgeSprite, g_spriteSheet, 0);
        C2D_SpriteSetCenter(&g_badgeSprite, 0.5f, 0.5f);
        C2D_SpriteSetPos(&g_badgeSprite, 32.0f, 32.0f);
    }

    g_textBuf = C2D_TextBufNew(512);
}

static void bind_3d_pipeline(void) {
    C3D_BindProgram(&g_program);
    C3D_AttrInfo *attr = C3D_GetAttrInfo();
    AttrInfo_Init(attr);
    AttrInfo_AddLoader(attr, 0, GPU_FLOAT, 3);
    AttrInfo_AddLoader(attr, 1, GPU_FLOAT, 3);
    AttrInfo_AddLoader(attr, 2, GPU_FLOAT, 2);

    C3D_BufInfo *buf = C3D_GetBufInfo();
    BufInfo_Init(buf);
    BufInfo_Add(buf, g_vboAll, sizeof(Vertex), 3, 0x210);

    C3D_TexEnv *env = C3D_GetTexEnv(0);
    C3D_TexEnvInit(env);
    if (g_tileTexOk) {
        C3D_TexBind(0, &g_tileTex);
        C3D_TexEnvSrc(env, C3D_Both, GPU_TEXTURE0, GPU_PRIMARY_COLOR, 0);
        C3D_TexEnvFunc(env, C3D_Both, GPU_MODULATE);
    } else {
        C3D_TexEnvSrc(env, C3D_Both, GPU_PRIMARY_COLOR, 0, 0);
        C3D_TexEnvFunc(env, C3D_Both, GPU_REPLACE);
    }
    C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);
    C3D_CullFace(GPU_CULL_NONE);
}

static void render_eye(const float *cmds, int count, float iod) {
    float eye_x = 0.0f, eye_y = 0.9f, eye_z = 3.4f;
    float fov_rad = 52.0f * (float)M_PI / 180.0f;
    float near_z = 0.1f, far_z = 45.0f;

    for (int i = 0; i < count; ) {
        int op = (int)cmds[i];
        if (op == 1) { i += 5; }
        else if (op == 2) {
            eye_x = cmds[i + 1]; eye_y = cmds[i + 2]; eye_z = cmds[i + 3];
            fov_rad = cmds[i + 7] * (float)M_PI / 180.0f;
            near_z = cmds[i + 8]; far_z = cmds[i + 9];
            iod *= cmds[i + 10];
            i += 11;
        }
        else if (op == 4) { i += 9; }
        else if (op == 7) { i += 4; }
        else if (op == 8) { i += 16; }
        else { break; }
    }

    C3D_Mtx proj;
    Mtx_PerspStereoTilt(&proj, fov_rad, C3D_AspectRatioTop, near_z, far_z, iod, 2.0f, false);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, g_uProj, &proj);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, g_uFog, 0.04f, 0.07f, 0.14f, 1.0f);

    for (int i = 0; i < count; ) {
        int op = (int)cmds[i];
        if (op == 1) { i += 5; }
        else if (op == 2) { i += 11; }
        else if (op == 4) { i += 9; }
        else if (op == 7) { i += 4; }
        else if (op == 8) {
            int mesh_id = (int)cmds[i + 1];
            C3D_Mtx mv;
            Mtx_Identity(&mv);
            Mtx_Translate(&mv, cmds[i + 3] - eye_x, cmds[i + 4] - eye_y * 0.45f, cmds[i + 5] - eye_z, true);
            Mtx_RotateX(&mv, cmds[i + 6], true);
            Mtx_RotateY(&mv, cmds[i + 7], true);
            Mtx_RotateZ(&mv, cmds[i + 8], true);
            Mtx_Scale(&mv, cmds[i + 9], cmds[i + 10], cmds[i + 11]);
            C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, g_uModelView, &mv);
            C3D_FVUnifSet(GPU_VERTEX_SHADER, g_uTint, cmds[i + 12], cmds[i + 13], cmds[i + 14], cmds[i + 15]);
            if (mesh_id == 1) C3D_DrawArrays(GPU_TRIANGLES, 36, kPyramidVerts_count);
            else C3D_DrawArrays(GPU_TRIANGLES, 0, 36);
            i += 16;
        } else { break; }
    }
}

static u32 find_clear_color(const float *cmds, int count, int target_screen, bool abgr_for_c2d) {
    for (int i = 0; i < count; ) {
        int op = (int)cmds[i];
        if (op == 1) {
            if ((int)cmds[i + 1] == target_screen) {
                u32 r = (u32)(cmds[i + 2] * 255.0f) & 0xFF;
                u32 g = (u32)(cmds[i + 3] * 255.0f) & 0xFF;
                u32 b = (u32)(cmds[i + 4] * 255.0f) & 0xFF;
                return abgr_for_c2d ? C2D_Color32(r, g, b, 255) : ((r << 24) | (g << 16) | (b << 8) | 0xFF);
            }
            i += 5;
        }
        else if (op == 2) { i += 11; }
        else if (op == 4) { i += 9; }
        else if (op == 7) { i += 4; }
        else if (op == 8) { i += 16; }
        else { break; }
    }
    return abgr_for_c2d ? C2D_Color32(25, 30, 41, 255) : 0x141C2EFF;
}

static void render_bottom_c2d(C3D_RenderTarget *bottomTarget, const float *cmds, int count, int state_id, int score, int best, int combo, int wave, int boss_hp, int frame, float slider) {
    C2D_TargetClear(bottomTarget, find_clear_color(cmds, count, 1, true));
    C2D_SceneBegin(bottomTarget);

    for (int i = 0; i < count; ) {
        int op = (int)cmds[i];
        if (op == 1) { i += 5; }
        else if (op == 2) { i += 11; }
        else if (op == 4) {
            if ((int)cmds[i + 1] == 1) {
                u32 col = C2D_Color32((u8)(cmds[i + 6] * 255.0f), (u8)(cmds[i + 7] * 255.0f), (u8)(cmds[i + 8] * 255.0f), 255);
                C2D_DrawRectSolid(cmds[i + 2], cmds[i + 3], 0.0f, cmds[i + 4], cmds[i + 5], col);
            }
            i += 9;
        }
        else if (op == 7) { i += 4; }
        else if (op == 8) { i += 16; }
        else { break; }
    }

    if (g_spriteSheet) {
        C2D_SpriteSetRotation(&g_badgeSprite, (float)frame * 0.03f);
        C2D_DrawSprite(&g_badgeSprite);
    }

    C2D_TextBufClear(g_textBuf);
    C2D_Text tHeader, tStats, tL, tC, tR;
    const char *state_name = (state_id == 0) ? "TITLE (Tap/A)" : (state_id == 1 ? (boss_hp > 0 ? "BOSS WAVE" : "PLAYING") : (state_id == 2 ? "PAUSED" : "GAME OVER (A)"));
    char statsBuf[160];
    snprintf(statsBuf, sizeof(statsBuf), "State: %s  Wave %d  x%d\nScore:%d Best:%d A:Laser Y:BGM", state_name, wave, combo, score, best);

    C2D_TextParse(&tHeader, g_textBuf, "Vest Tunnel Runner (Native ARMv6K)");
    C2D_TextParse(&tStats,  g_textBuf, statsBuf);
    C2D_TextParse(&tL,      g_textBuf, "LEFT");
    C2D_TextParse(&tC,      g_textBuf, "CENTER");
    C2D_TextParse(&tR,      g_textBuf, "RIGHT");
    C2D_TextOptimize(&tHeader);
    C2D_TextOptimize(&tStats);
    C2D_TextOptimize(&tL);
    C2D_TextOptimize(&tC);
    C2D_TextOptimize(&tR);

    u32 white = C2D_Color32(238, 244, 252, 255);
    u32 muted = C2D_Color32(168, 182, 200, 255);
    C2D_DrawText(&tHeader, C2D_WithColor, 54.0f, 18.0f, 0.5f, 0.50f, 0.50f, white);
    C2D_DrawText(&tStats,  C2D_WithColor, 18.0f, 64.0f, 0.5f, 0.46f, 0.46f, muted);
    C2D_DrawText(&tL,      C2D_WithColor, 40.0f, 172.0f, 0.5f, 0.52f, 0.52f, white);
    C2D_DrawText(&tC,      C2D_WithColor, 134.0f, 172.0f, 0.5f, 0.52f, 0.52f, white);
    C2D_DrawText(&tR,      C2D_WithColor, 240.0f, 172.0f, 0.5f, 0.52f, 0.52f, white);
}

int main(void) {
    gfxInitDefault();
    gfxSet3D(true);
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    C2D_Prepare();
    audio_init();

    C3D_RenderTarget *targetLeft   = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
    C3D_RenderTarget *targetRight  = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
    C3D_RenderTarget *targetBottom = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    C3D_RenderTargetSetOutput(targetLeft, GFX_TOP, GFX_LEFT, DISPLAY_TRANSFER_FLAGS);
    C3D_RenderTargetSetOutput(targetRight, GFX_TOP, GFX_RIGHT, DISPLAY_TRANSFER_FLAGS);

    scene_init();

    /* Direct native ARMv6K Vest machine (ZERO wasm2c!) */
    void *machine = verin_machine_new(1000000, 1);
    verin_machine_start(machine);

    int32_t *input_buf = verin_buf_ptr_input_buf(machine);
    float   *cmd_buf   = verin_buf_ptr_cmd_buf(machine);
    int32_t *cmd_meta  = verin_buf_ptr_cmd_meta(machine);

    int32_t saved_best = save_load_best();
    input_buf[12] = saved_best;

    while (aptMainLoop()) {
        hidScanInput();
        u32 kHeld = hidKeysHeld();
        u32 kDown = hidKeysDown();
        u32 kUp   = hidKeysUp();
        if (kDown & KEY_SELECT) break;
        if (kDown & KEY_Y) audio_toggle_bgm();

        circlePosition cpad;
        hidCircleRead(&cpad);
        touchPosition touch;
        hidTouchRead(&touch);
        float slider = osGet3DSliderState();

        input_buf[0] = (int32_t)kHeld;
        input_buf[1] = (int32_t)kDown;
        input_buf[2] = (int32_t)kUp;
        input_buf[3] = (int32_t)cpad.dx;
        input_buf[4] = (int32_t)cpad.dy;
        input_buf[5] = (int32_t)touch.px;
        input_buf[6] = (int32_t)touch.py;
        input_buf[7] = (kHeld & KEY_TOUCH) ? 1 : 0;
        input_buf[8] = (int32_t)(slider * 1000.0f);
        input_buf[9] = 16667;

        verin_machine_step_raw(machine, 0, NULL, 0);

        int cmd_count = cmd_meta[0];
        int frame     = cmd_meta[1];
        int state_id  = cmd_meta[2];
        int score     = cmd_meta[3];
        int combo     = cmd_meta[4] > 0 ? cmd_meta[4] : 1;
        int wave      = cmd_meta[5] > 0 ? cmd_meta[5] : 1;
        int boss_hp   = cmd_meta[7];
        if (score > saved_best) {
            saved_best = score;
            save_store_best(saved_best);
        }

        for (int i = 0; i < cmd_count; ) {
            int op = (int)cmd_buf[i];
            if (op == 1) { i += 5; }
            else if (op == 2) { i += 11; }
            else if (op == 4) { i += 9; }
            else if (op == 7) { audio_play_sfx((int)cmd_buf[i + 1], cmd_buf[i + 2]); i += 4; }
            else if (op == 8) { i += 16; }
            else { break; }
        }

        u32 clear_col = find_clear_color(cmd_buf, cmd_count, 0, false);
        float iod = slider / 3.0f;

        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        {
            bind_3d_pipeline();
            C3D_RenderTargetClear(targetLeft, C3D_CLEAR_ALL, clear_col, 0);
            C3D_FrameDrawOn(targetLeft);
            render_eye(cmd_buf, cmd_count, -iod);

            if (iod > 0.0f) {
                C3D_RenderTargetClear(targetRight, C3D_CLEAR_ALL, clear_col, 0);
                C3D_FrameDrawOn(targetRight);
                render_eye(cmd_buf, cmd_count, +iod);
            }

            C2D_Prepare();
            render_bottom_c2d(targetBottom, cmd_buf, cmd_count, state_id, score, saved_best, combo, wave, boss_hp, frame, slider);
        }
        C3D_FrameEnd(0);
    }

    verin_machine_free(machine);
    audio_fini();
    if (g_spriteSheet) C2D_SpriteSheetFree(g_spriteSheet);
    if (g_tileTexOk) C3D_TexDelete(&g_tileTex);
    C2D_TextBufDelete(g_textBuf);
    linearFree(g_vboAll);
    shaderProgramFree(&g_program);
    DVLB_Free(g_dvlb);
    C2D_Fini();
    C3D_Fini();
    gfxExit();
    return 0;
}
