/*
 * Native ARMv6K LLVM Pure-2D Host for Vest 3DS Star Catcher 2D (ZERO wasm2c!).
 * Renders both Top (400x240) and Bottom (320x240) screens via hardware citro2d,
 * with ndsp SFX + looping BGM and SD card high-score persistence.
 */
#include <3ds.h>
#include <citro2d.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "sprites_t3x.h"
#include "verin_rt.h"

/* Native LLVM exports from arcade2d.ll */
extern void    *verin_machine_new(int32_t fuel_limit, uint8_t fast_mode);
extern void     verin_machine_start(void *m);
extern void     verin_machine_free(void *m);
extern int32_t  verin_machine_step_raw(void *m, int32_t event_id, const VerinVal *args, int32_t nargs);
extern int32_t *verin_buf_ptr_input_buf(void *m);
extern float   *verin_buf_ptr_cmd_buf(void *m);
extern int32_t *verin_buf_ptr_cmd_meta(void *m);

/* ---------------- SD Card Persistence ---------------- */
#define SAVE_DIR  "sdmc:/3ds/vest_arcade2d"
#define SAVE_PATH "sdmc:/3ds/vest_arcade2d/save.bin"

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

/* ---------------- ndsp SFX + Chiptune BGM ---------------- */
#define SFX_SAMPLE_RATE 22050
#define SFX_SAMPLES     2205
#define BGM_SAMPLES     (22050 * 4)

static bool g_audioOk = false;
static bool g_bgmMuted = false;
static int16_t *g_sfxBuf[3] = {NULL, NULL, NULL};
static ndspWaveBuf g_waveBuf[3];
static int16_t *g_bgmBuf = NULL;
static ndspWaveBuf g_bgmWaveBuf;

static void audio_init(void) {
    if (R_FAILED(ndspInit())) return;
    g_audioOk = true;
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
    ndspChnSetRate(0, SFX_SAMPLE_RATE);
    ndspChnSetFormat(0, NDSP_FORMAT_MONO_PCM16);

    const float freqs[3] = {587.33f, 880.00f, 196.00f}; /* D5 start, A5 star, G3 meteor */
    for (int s = 0; s < 3; s++) {
        g_sfxBuf[s] = (int16_t *)linearAlloc(SFX_SAMPLES * sizeof(int16_t));
        for (int i = 0; i < SFX_SAMPLES; i++) {
            float t = (float)i / (float)SFX_SAMPLE_RATE;
            float env = 1.0f - ((float)i / (float)SFX_SAMPLES);
            g_sfxBuf[s][i] = (int16_t)(sinf(2.0f * (float)M_PI * freqs[s] * t) * env * 14000.0f);
        }
        DSP_FlushDataCache(g_sfxBuf[s], SFX_SAMPLES * sizeof(int16_t));
        memset(&g_waveBuf[s], 0, sizeof(ndspWaveBuf));
        g_waveBuf[s].data_vaddr = g_sfxBuf[s];
        g_waveBuf[s].nsamples = SFX_SAMPLES;
    }

    ndspChnSetInterp(1, NDSP_INTERP_LINEAR);
    ndspChnSetRate(1, SFX_SAMPLE_RATE);
    ndspChnSetFormat(1, NDSP_FORMAT_MONO_PCM16);
    g_bgmBuf = (int16_t *)linearAlloc(BGM_SAMPLES * sizeof(int16_t));
    if (g_bgmBuf) {
        const float melody[16] = {
            523.25f, 659.25f, 783.99f, 659.25f, 587.33f, 739.99f, 880.00f, 739.99f,
            493.88f, 659.25f, 783.99f, 659.25f, 440.00f, 523.25f, 659.25f, 523.25f
        };
        for (int i = 0; i < BGM_SAMPLES; i++) {
            float t = (float)i / (float)SFX_SAMPLE_RATE;
            int step = (int)(t * 4.0f) & 15;
            float env = 1.0f - fmodf(t * 4.0f, 1.0f) * 0.7f;
            float lead = sinf(2.0f * (float)M_PI * melody[step] * t) * env * 0.55f;
            float bass = (sinf(2.0f * (float)M_PI * (melody[step] * 0.25f) * t) > 0.0f) ? 0.25f : -0.25f;
            g_bgmBuf[i] = (int16_t)((lead + bass) * 3800.0f);
        }
        DSP_FlushDataCache(g_bgmBuf, BGM_SAMPLES * sizeof(int16_t));
        memset(&g_bgmWaveBuf, 0, sizeof(ndspWaveBuf));
        g_bgmWaveBuf.data_vaddr = g_bgmBuf;
        g_bgmWaveBuf.nsamples = BGM_SAMPLES;
        g_bgmWaveBuf.looping = true;
        float mix[12] = {0};
        mix[0] = 0.42f; mix[1] = 0.42f;
        ndspChnSetMix(1, mix);
        ndspChnWaveBufAdd(1, &g_bgmWaveBuf);
    }
}

static void audio_play_sfx(int sfx_id, float volume) {
    if (!g_audioOk || sfx_id < 1 || sfx_id > 3) return;
    float mix[12] = {0};
    mix[0] = volume; mix[1] = volume;
    ndspChnSetMix(0, mix);
    ndspChnWaveBufClear(0);
    ndspChnWaveBufAdd(0, &g_waveBuf[sfx_id - 1]);
}

static void audio_toggle_bgm(void) {
    if (!g_audioOk) return;
    g_bgmMuted = !g_bgmMuted;
    float mix[12] = {0};
    mix[0] = g_bgmMuted ? 0.0f : 0.42f;
    mix[1] = g_bgmMuted ? 0.0f : 0.42f;
    ndspChnSetMix(1, mix);
}

static void audio_fini(void) {
    if (!g_audioOk) return;
    ndspExit();
    for (int s = 0; s < 3; s++) if (g_sfxBuf[s]) linearFree(g_sfxBuf[s]);
    if (g_bgmBuf) linearFree(g_bgmBuf);
}

/* ---------------- citro2d Rendering Helpers ---------------- */
static u32 find_clear_c2d(const float *cmds, int count, int target_screen) {
    for (int i = 0; i < count; ) {
        int op = (int)cmds[i];
        if (op == 1) {
            if ((int)cmds[i + 1] == target_screen) {
                return C2D_Color32((u8)(cmds[i + 2] * 255.0f), (u8)(cmds[i + 3] * 255.0f), (u8)(cmds[i + 4] * 255.0f), 255);
            }
            i += 5;
        }
        else if (op == 4) { i += 9; }
        else if (op == 7) { i += 4; }
        else { break; }
    }
    return C2D_Color32(14, 18, 34, 255);
}

static void draw_screen_rects(const float *cmds, int count, int target_screen) {
    for (int i = 0; i < count; ) {
        int op = (int)cmds[i];
        if (op == 1) { i += 5; }
        else if (op == 4) {
            if ((int)cmds[i + 1] == target_screen) {
                u32 col = C2D_Color32((u8)(cmds[i + 6] * 255.0f), (u8)(cmds[i + 7] * 255.0f), (u8)(cmds[i + 8] * 255.0f), 255);
                C2D_DrawRectSolid(cmds[i + 2], cmds[i + 3], 0.0f, cmds[i + 4], cmds[i + 5], col);
            }
            i += 9;
        }
        else if (op == 7) { i += 4; }
        else { break; }
    }
}

int main(void) {
    gfxInitDefault();
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    C2D_Prepare();
    audio_init();

    C3D_RenderTarget *topTarget    = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    C3D_RenderTarget *bottomTarget = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    C2D_TextBuf textBuf = C2D_TextBufNew(512);

    C2D_SpriteSheet sheet = C2D_SpriteSheetLoadFromMem(sprites_t3x, sprites_t3x_size);
    C2D_Sprite badge;
    if (sheet) {
        C2D_SpriteFromSheet(&badge, sheet, 0);
        C2D_SpriteSetCenter(&badge, 0.5f, 0.5f);
        C2D_SpriteSetPos(&badge, 32.0f, 32.0f);
    }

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

        input_buf[0] = (int32_t)kHeld;
        input_buf[1] = (int32_t)kDown;
        input_buf[2] = (int32_t)kUp;
        input_buf[3] = (int32_t)cpad.dx;
        input_buf[4] = (int32_t)cpad.dy;
        input_buf[5] = (int32_t)touch.px;
        input_buf[6] = (int32_t)touch.py;
        input_buf[7] = (kHeld & KEY_TOUCH) ? 1 : 0;
        input_buf[8] = 0;
        input_buf[9] = 16667;

        verin_machine_step_raw(machine, 0, NULL, 0);

        int cmd_count = cmd_meta[0];
        int frame     = cmd_meta[1];
        int state_id  = cmd_meta[2];
        int score     = cmd_meta[3];
        if (score > saved_best) {
            saved_best = score;
            save_store_best(saved_best);
        }

        for (int i = 0; i < cmd_count; ) {
            int op = (int)cmd_buf[i];
            if (op == 1) { i += 5; }
            else if (op == 4) { i += 9; }
            else if (op == 7) { audio_play_sfx((int)cmd_buf[i + 1], cmd_buf[i + 2]); i += 4; }
            else { break; }
        }

        C2D_TextBufClear(textBuf);
        C2D_Text tBanner, tHeader, tStats, tHint;
        const char *state_name = (state_id == 0) ? "TITLE (Tap/A)" : (state_id == 1 ? "PLAYING" : (state_id == 2 ? "PAUSED" : "GAME OVER (A)"));
        char statsBuf[128];
        snprintf(statsBuf, sizeof(statsBuf), "State: %s\nScore: %d   Best: %d   Y: BGM", state_name, score, saved_best);
        C2D_TextParse(&tBanner, textBuf, (state_id == 0) ? "STAR CATCHER 2D - PRESS A OR TAP" : (state_id == 3 ? "GAME OVER - PRESS A OR TAP" : ""));
        C2D_TextParse(&tHeader, textBuf, "Vest Star Catcher 2D (Native)");
        C2D_TextParse(&tStats,  textBuf, statsBuf);
        C2D_TextParse(&tHint,   textBuf, "Drag bar, D-Pad, or Circle Pad");
        C2D_TextOptimize(&tBanner);
        C2D_TextOptimize(&tHeader);
        C2D_TextOptimize(&tStats);
        C2D_TextOptimize(&tHint);

        u32 white = C2D_Color32(238, 244, 252, 255);
        u32 muted = C2D_Color32(168, 182, 200, 255);

        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        {
            /* Top screen: 400x240 pure citro2d gameplay */
            C2D_TargetClear(topTarget, find_clear_c2d(cmd_buf, cmd_count, 0));
            C2D_SceneBegin(topTarget);
            draw_screen_rects(cmd_buf, cmd_count, 0);
            if (state_id == 0 || state_id == 3) {
                C2D_DrawText(&tBanner, C2D_WithColor | C2D_AlignCenter, 200.0f, 108.0f, 0.5f, 0.56f, 0.56f, white);
            }

            /* Bottom screen: 320x240 touch slider & HUD */
            C2D_TargetClear(bottomTarget, find_clear_c2d(cmd_buf, cmd_count, 1));
            C2D_SceneBegin(bottomTarget);
            draw_screen_rects(cmd_buf, cmd_count, 1);
            if (sheet) {
                C2D_SpriteSetRotation(&badge, (float)frame * 0.03f);
                C2D_DrawSprite(&badge);
            }
            C2D_DrawText(&tHeader, C2D_WithColor, 54.0f, 18.0f, 0.5f, 0.52f, 0.52f, white);
            C2D_DrawText(&tStats,  C2D_WithColor, 18.0f, 66.0f, 0.5f, 0.48f, 0.48f, muted);
            C2D_DrawText(&tHint,   C2D_WithColor, 44.0f, 214.0f, 0.5f, 0.44f, 0.44f, muted);
        }
        C3D_FrameEnd(0);
    }

    verin_machine_free(machine);
    audio_fini();
    if (sheet) C2D_SpriteSheetFree(sheet);
    C2D_TextBufDelete(textBuf);
    C2D_Fini();
    C3D_Fini();
    gfxExit();
    return 0;
}
