#include <grrlib.h>
#include <wiiuse/wpad.h>
#include <asndlib.h>
#include <tremor/ivorbisfile.h>
#include <ogc/lwp.h>
#include <fat.h>
#include <stdio.h>
#include <unistd.h>
#include <math.h>
#include <stdlib.h>

// Auto-generated headers from data/*.png
#include "player_idle_png.h"
#include "player_run1_png.h"
#include "player_run2_png.h"
#include "player_jump_png.h"
#include "puffer_png.h"
#include "puffer_bounce_png.h"
#include "hook_png.h"
#include "notes_png.h"
#include <string.h>

#define MUSIC_PATH "sd:/apps/reel-rhythm-deluxe/music.ogg"

// --- OGG Music Thread ---
static OggVorbis_File g_vf;
static int g_ogg_open = 0;
static volatile int g_ogg_stop = 0;
static volatile int g_music_on = 1;
static lwp_t g_ogg_thread = LWP_THREAD_NULL;
static u8 g_ogg_stack[16384];
static char g_ogg_buf[2][4096];

static void *ogg_thread_func(void *arg) {
    (void)arg;
    int buf_idx = 0;
    int current_section = 0;
    vorbis_info *vi = ov_info(&g_vf, -1);
    int rate = vi ? (int)vi->rate : 44100;
    int fmt = (vi && vi->channels == 1) ? VOICE_MONO_16BIT : VOICE_STEREO_16BIT;

    while (!g_ogg_stop) {
        if (ASND_StatusVoice(0) == SND_UNUSED || ASND_StatusVoice(0) == SND_WAITING) {
            long total = 0;
            while (total < (long)sizeof(g_ogg_buf[0]) && !g_ogg_stop) {
                long ret = ov_read(&g_vf, g_ogg_buf[buf_idx] + total,
                                   (int)(sizeof(g_ogg_buf[0]) - total), &current_section);
                if (ret == 0) {
                    ov_raw_seek(&g_vf, 0);
                } else if (ret > 0) {
                    total += ret;
                } else {
                    break;
                }
            }
            if (total > 0 && !g_ogg_stop) {
                int vol = g_music_on ? 255 : 0;
                DCFlushRange(g_ogg_buf[buf_idx], (u32)total);
                if (ASND_StatusVoice(0) == SND_UNUSED) {
                    ASND_SetVoice(0, fmt, rate, 0, g_ogg_buf[buf_idx], (int)total, vol, vol, NULL);
                } else {
                    ASND_AddVoice(0, g_ogg_buf[buf_idx], (int)total);
                }
                buf_idx ^= 1;
            }
        } else {
            usleep(2000);
        }
    }
    return NULL;
}

static void start_ogg_music(const char *path) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return;
    if (ov_open(fp, &g_vf, NULL, 0) < 0) {
        fclose(fp);
        return;
    }
    g_ogg_open = 1;
    g_ogg_stop = 0;
    LWP_CreateThread(&g_ogg_thread, ogg_thread_func, NULL, g_ogg_stack, sizeof(g_ogg_stack), 64);
}

static void stop_ogg_music(void) {
    if (!g_ogg_open) return;
    g_ogg_stop = 1;
    if (g_ogg_thread != LWP_THREAD_NULL) {
        LWP_JoinThread(g_ogg_thread, NULL);
        g_ogg_thread = LWP_THREAD_NULL;
    }
    ASND_StopVoice(0);
    ov_clear(&g_vf);
    g_ogg_open = 0;
}

typedef struct {
    float x, y, w, h;
} Platform;

typedef struct {
    float x, y;
    bool collected;
} Note;

typedef struct {
    float x, y;
} Anchor;

int main(void) {
    GRRLIB_Init();
    WPAD_Init();
    fatInitDefault();

    ASND_Init();
    ASND_Pause(0);
    start_ogg_music(MUSIC_PATH);

    GRRLIB_texImg *tex_idle   = GRRLIB_LoadTexture(player_idle_png);
    GRRLIB_texImg *tex_run1   = GRRLIB_LoadTexture(player_run1_png);
    GRRLIB_texImg *tex_run2   = GRRLIB_LoadTexture(player_run2_png);
    GRRLIB_texImg *tex_jump   = GRRLIB_LoadTexture(player_jump_png);
    GRRLIB_texImg *tex_puffer = GRRLIB_LoadTexture(puffer_png);
    GRRLIB_texImg *tex_bounce = GRRLIB_LoadTexture(puffer_bounce_png);
    GRRLIB_texImg *tex_hook   = GRRLIB_LoadTexture(hook_png);
    GRRLIB_texImg *tex_notes  = GRRLIB_LoadTexture(notes_png);

    // Repeating 2000px segment x 23 = 46,000px (~3 minutes at 4.2 px/frame @ 60fps!)
    const int SEG_LEN = 2000;
    const int NUM_SEGS = 23;
    const float WORLD_W = (float)(SEG_LEN * NUM_SEGS);
    const int FRAMES_PER_BEAT = 30; // 120 BPM at 60 FPS

    const int SEG_PLATS = 6;
    Platform base_plats[6] = {
        { 0.0f,    360.0f, 240.0f, 120.0f },
        { 420.0f,  290.0f, 220.0f, 190.0f },
        { 780.0f,  330.0f, 190.0f, 150.0f },
        { 1110.0f, 250.0f, 180.0f, 230.0f },
        { 1440.0f, 340.0f, 210.0f, 140.0f },
        { 1760.0f, 270.0f, 240.0f, 210.0f }
    };

    const int SEG_BOUNCE = 1;
    Platform base_bounce[3] = {
        { 282.0f,  375.0f, 76.0f, 16.0f },
        { 1005.0f, 365.0f, 76.0f, 16.0f },
        { 1668.0f, 375.0f, 76.0f, 16.0f }
    };
    int bounce_timers[3] = { 0, 0, 0 };

    const int SEG_ANCHORS = 2;
    Anchor base_anchors[2] = {
        { 320.0f,  65.0f },
        { 1360.0f, 75.0f }
    };
    int active_seg_anchor = 0;
    float anchor_x = 320.0f;
    float anchor_y = 65.0f;

    const int TOTAL_NOTES = 30;
const float CHECKPOINT_X = 23000.0f;
const int SEG_NOTES = 10;
    Note notes[10] = {
        { 165.0f,  315.0f, false },
        { 320.0f,  290.0f, false },
        { 320.0f,  145.0f, false },
        { 530.0f,  240.0f, false },
        { 875.0f,  280.0f, false },
        { 1043.0f, 220.0f, false },
        { 1200.0f, 200.0f, false },
        { 1360.0f, 150.0f, false },
        { 1545.0f, 290.0f, false },
        { 1880.0f, 215.0f, false }
    };
    int notes_collected = 0;
    int total_notes_collected = 0;
    bool checkpoint_reached = false;
    bool note_taken[30];
    for (int i = 0; i < 30; i++) note_taken[i] = false;
    int last_seg = 0;
    bool game_won = false;
    int wave_flash = 0;
    int beat_hit_flash = 0;

    float px = 40.0f, py = 280.0f;
    float vx = 4.2f, vy = 0.0f;
    float cam_x = 0.0f;
    bool on_ground = false;
    bool hooked = false;
    int frame = 0;

    const float player_w = 36.0f;
    const float player_h = 56.0f;

    while (1) {
        WPAD_ScanPads();
        u32 pressed = WPAD_ButtonsDown(0);
        frame++;
        for (int i = 0; i < SEG_BOUNCE; i++) {
            if (bounce_timers[i] > 0) bounce_timers[i]--;
        }
        if (wave_flash > 0) wave_flash--;
            if (!checkpoint_reached && px >= CHECKPOINT_X) {
        checkpoint_reached = true;
        wave_flash = 18;
    }
    if (game_won && (WPAD_ButtonsDown(0) & WPAD_BUTTON_A)) {
        game_won = false;
        checkpoint_reached = false;
        total_notes_collected = 0;
        for (int i = 0; i < 30; i++) note_taken[i] = false;
        px = 40.0f; py = 280.0f; vx = 4.2f; vy = 0.0f;
        hooked = false; cam_x = 0.0f; last_seg = 0;
    }
        if (!checkpoint_reached && px >= 23000.0f) {
        checkpoint_reached = true;
        wave_flash = 18;
    }
    if (game_won && (WPAD_ButtonsDown(0) & WPAD_BUTTON_A)) {
        game_won = false;
        checkpoint_reached = false;
        total_notes_collected = 0;
        for (int i = 0; i < 30; i++) note_taken[i] = false;
        px = 40.0f; py = 280.0f; vx = 4.2f; vy = 0.0f;
        hooked = false; cam_x = 0.0f; last_seg = 0;
    }
    if (beat_hit_flash > 0) beat_hit_flash--;

        int beat_phase = frame % FRAMES_PER_BEAT;
        bool on_beat = (beat_phase < 7 || beat_phase > 23);
        bool beat_toggle = ((frame / FRAMES_PER_BEAT) % 2 == 0);

        if (pressed & WPAD_BUTTON_HOME) break;

        if (pressed & (WPAD_BUTTON_PLUS | WPAD_BUTTON_MINUS)) {
            g_music_on = !g_music_on;
        }

        // Auto-walk right
        vx = 4.2f;

        // Current repeating 2000px segment
        int cur_seg = (int)(px / SEG_LEN);
        if (cur_seg != last_seg) {
            last_seg = cur_seg;
            for (int i = 0; i < SEG_NOTES; i++) notes[i].collected = false;
        }

        // Jump (A or 2)
        if ((pressed & (WPAD_BUTTON_A | WPAD_BUTTON_2)) && on_ground) {
            vy = -11.5f;
            on_ground = false;
        }

        // Spider-Man swing toggle (B or 1)
        if (pressed & (WPAD_BUTTON_B | WPAD_BUTTON_1)) {
            if (!hooked) {
                float best_dist = 999999.0f;
                for (int s = cur_seg; s <= cur_seg + 1 && s < NUM_SEGS; s++) {
                    for (int i = 0; i < SEG_ANCHORS; i++) {
                        float ax = (float)(s * SEG_LEN) + base_anchors[i].x;
                        float d = fabsf(ax - px);
                        if (d < best_dist) {
                            best_dist = d;
                            anchor_x = ax;
                            anchor_y = base_anchors[i].y;
                            active_seg_anchor = i;
                        }
                    }
                }
                hooked = true;
            } else {
                hooked = false;
            }
        }

        float hook_dx = 0.0f;
        float hook_dy = 0.0f;
        if (hooked) {
            hook_dx = (anchor_x - px) * 0.055f;
            hook_dy = (anchor_y - py) * 0.055f;
            vy *= 0.85f;
        }

        // 1. Horizontal move + solid wall collision
        float prev_x = px;
        px += vx + hook_dx;
        for (int s = (cur_seg > 0 ? cur_seg - 1 : 0); s <= cur_seg + 1 && s < NUM_SEGS; s++) {
            float ox = (float)(s * SEG_LEN);
            for (int i = 0; i < SEG_PLATS; i++) {
                Platform p = base_plats[i];
                p.x += ox;
                if (py + player_h > p.y + 4.0f && py < p.y + p.h) {
                    if (px + player_w > p.x && px < p.x + p.w) {
                        float prev_center = prev_x + (player_w * 0.5f);
                        float plat_center = p.x + (p.w * 0.5f);
                        if (prev_center < plat_center) px = p.x - player_w;
                        else px = p.x + p.w;
                    }
                }
            }
        }

        // 2. Gravity & vertical move + platform landing collision
        float prev_y = py;
        vy += 0.55f;
        py += vy + hook_dy;

        on_ground = false;
        for (int s = (cur_seg > 0 ? cur_seg - 1 : 0); s <= cur_seg + 1 && s < NUM_SEGS; s++) {
            float ox = (float)(s * SEG_LEN);
            for (int i = 0; i < SEG_PLATS; i++) {
                Platform p = base_plats[i];
                p.x += ox;
                if (px + player_w > p.x && px < p.x + p.w) {
                    if (prev_y + player_h <= p.y + 8.0f && py + player_h >= p.y && vy >= 0.0f) {
                        py = p.y - player_h;
                        vy = 0.0f;
                        on_ground = true;
                    }
                }
            }
        }

        // 3. Bouncy trampoline pads
        for (int s = (cur_seg > 0 ? cur_seg - 1 : 0); s <= cur_seg + 1 && s < NUM_SEGS; s++) {
            float ox = (float)(s * SEG_LEN);
            for (int i = 0; i < SEG_BOUNCE; i++) {
                Platform bp = base_bounce[i];
                bp.x += ox;
                if (px + player_w > bp.x && px < bp.x + bp.w) {
                    if (prev_y + player_h <= bp.y + 8.0f && py + player_h >= bp.y && vy >= 0.0f) {
                        py = bp.y - player_h;
                        vy = -17.5f;
                        on_ground = false;
                        hooked = false;
                        bounce_timers[i] = 10;
                    }
                }
            }
        }

        // 4. Collectible musical notes
        float p_cx = px + (player_w * 0.5f);
        float p_cy = py + (player_h * 0.5f);
        float cur_ox = (float)(cur_seg * SEG_LEN);
        for (int i = 0; i < SEG_NOTES; i++) {
            if (!notes[i].collected) {
                float nx = cur_ox + notes[i].x;
                float dx = p_cx - nx;
                float dy = p_cy - notes[i].y;
                if ((dx * dx + dy * dy) < (48.0f * 48.0f)) {
                    notes[i].collected = true;
                    notes_collected++;
                    if (on_beat) beat_hit_flash = 10;
                }
            }
        }

        if (notes_collected >= SEG_NOTES) {
            notes_collected = 0;
            wave_flash = 18;
        }

        // Respawn in current segment if falling in water, or loop at 3 min end
        if (py > 480.0f) {
        px = checkpoint_reached ? 23000.0f : (cur_ox + 40.0f);
        py = 280.0f;
        vy = 0.0f;
        hooked = false;
    } else if (px > WORLD_W - player_w) {
        game_won = true;
        wave_flash = 24;
        vx = 0.0f;
        vy = 0.0f;
        hooked = false;
    }

        float target_cam = px - 160.0f;
        if (target_cam < 0.0f) target_cam = 0.0f;
        if (target_cam > WORLD_W - 640.0f) target_cam = WORLD_W - 640.0f;
        cam_x += (target_cam - cam_x) * 0.16f;

        // --- DRAW SCENE ---
        if (wave_flash > 0 && ((wave_flash / 4) % 2 == 0)) {
            GRRLIB_FillScreen(0xFFD54FFF);
        } else if (beat_hit_flash > 0) {
            GRRLIB_FillScreen(0x80D8FFFF);
        } else {
            GRRLIB_FillScreen(0x66CCFFFF);
        }

        for (int i = 0; i < 6; i++) {
            float cx = fmodf((i * 380.0f) - (cam_x * 0.3f) + 6400.0f, 760.0f) - 60.0f;
            float cy = (i % 2 == 0) ? 75.0f : 120.0f;
            GRRLIB_Circle(cx,      cy,     22, 0xFFFFFFBB, 1);
            GRRLIB_Circle(cx + 22, cy - 6, 26, 0xFFFFFFBB, 1);
            GRRLIB_Circle(cx + 46, cy,     20, 0xFFFFFFBB, 1);
        }

        GRRLIB_Rectangle(0, 420, 640, 60, 0x1E88E5FF, 1);

        float bob = beat_toggle ? -5.0f : 5.0f;

        for (int s = (cur_seg > 0 ? cur_seg - 1 : 0); s <= cur_seg + 1 && s < NUM_SEGS; s++) {
            float ox = (float)(s * SEG_LEN);

            for (int i = 0; i < SEG_PLATS; i++) {
                float sx = ox + base_plats[i].x - cam_x;
                if (sx + base_plats[i].w < 0 || sx > 640) continue;
                GRRLIB_Rectangle(sx, base_plats[i].y, base_plats[i].w, base_plats[i].h, 0x795548FF, 1);
                GRRLIB_Rectangle(sx, base_plats[i].y, base_plats[i].w, 16,  0x4CAF50FF, 1);
                GRRLIB_Rectangle(sx, base_plats[i].y, base_plats[i].w, 5,   0x81C784FF, 1);
            }

            for (int i = 0; i < SEG_BOUNCE; i++) {
                float sx = ox + base_bounce[i].x - cam_x;
                if (sx + base_bounce[i].w < 0 || sx > 640) continue;
                float squish = (bounce_timers[i] > 0) ? 7.0f : (on_beat ? 2.0f : 0.0f);
                GRRLIB_Rectangle(sx, base_bounce[i].y + squish, base_bounce[i].w, base_bounce[i].h - squish, 0xFF4081FF, 1);
                GRRLIB_Rectangle(sx + 6, base_bounce[i].y + squish + 2, base_bounce[i].w - 12, 4, 0xFFEB3BFF, 1);
            }

            for (int i = 0; i < SEG_ANCHORS; i++) {
                float sx = ox + base_anchors[i].x - cam_x;
                if (sx < -40 || sx > 680) continue;
                float sy = base_anchors[i].y;
                if (on_beat) GRRLIB_Circle(sx, sy, 26, 0xFFEB3BFF, 0);
                GRRLIB_Rectangle(sx - 14, sy - 14, 28, 28, 0xFFD54FFF, 1);
                GRRLIB_Rectangle(sx - 8,  sy - 8,  16, 16, 0xFFFFFFFF, 1);
            }

            if (s == cur_seg) {
                for (int i = 0; i < SEG_NOTES; i++) {
                    if (!notes[i].collected) {
                        float sx = ox + notes[i].x - cam_x;
                        float ny = notes[i].y + bob;
                        if (on_beat) GRRLIB_Circle(sx, ny, 16, 0xFFFFFFFF, 0);
                        if (tex_notes && tex_notes->w > 0 && tex_notes->h > 0) {
                            GRRLIB_DrawImg(sx - 16.0f, ny - 16.0f, tex_notes, 0,
                                           32.0f / tex_notes->w, 32.0f / tex_notes->h, 0xFFFFFFFF);
                        } else {
                            GRRLIB_Circle(sx, ny, 11, 0xFFEB3BFF, 1);
                            GRRLIB_Circle(sx, ny, 6,  0xFF4081FF, 1);
                        }
                    }
                }
            }
        }

        GRRLIB_texImg *cur_puffer = beat_toggle ? tex_puffer : tex_bounce;
        float spx = px - cam_x;
        float rod_tip_x = spx + player_w + 10.0f;
        float rod_tip_y = py + 12.0f;
        float fish_x = hooked ? (anchor_x - cam_x) : (rod_tip_x + 32.0f);
        float fish_y = hooked ? anchor_y : (rod_tip_y + 38.0f + (beat_toggle ? -3.0f : 3.0f));

        GRRLIB_Line(rod_tip_x, rod_tip_y, fish_x, fish_y - 14.0f, 0xFFFFFFFF);

        if (cur_puffer && cur_puffer->w > 0 && cur_puffer->h > 0) {
            GRRLIB_DrawImg(fish_x - 24.0f, fish_y - 24.0f, cur_puffer, 0,
                           48.0f / cur_puffer->w, 48.0f / cur_puffer->h, 0xFFFFFFFF);
        } else {
            GRRLIB_Circle(fish_x, fish_y, 18, 0xFFD54FFF, 1);
            GRRLIB_Rectangle(fish_x - 18, fish_y - 18, 36, 8, 0xE53935FF, 1);
        }

        GRRLIB_texImg *cur_player = tex_idle;
        if (!on_ground || hooked) cur_player = tex_jump;
        else cur_player = ((frame / 8) % 2 == 0) ? tex_run1 : tex_run2;

        if (cur_player && cur_player->w > 0 && cur_player->h > 0) {
            float sx = player_w / cur_player->w;
            float sy = player_h / cur_player->h;
            GRRLIB_DrawImg(spx, py, cur_player, 0, sx, sy, 0xFFFFFFFF);
        } else {
            GRRLIB_Rectangle(spx, py, player_w, player_h, 0xFF7043FF, 1);
            GRRLIB_Rectangle(spx + 6, py + 4, player_w - 12, 14, 0xFFE0B2FF, 1);
        }

        // HUD TOP-LEFT: Artwork icon + 10 pulsing note slots
        float hud_scale = on_beat ? 1.15f : 1.0f;
        if (tex_notes && tex_notes->w > 0 && tex_notes->h > 0) {
            float sz = 28.0f * hud_scale;
            GRRLIB_DrawImg(24.0f - sz * 0.5f, 24.0f - sz * 0.5f, tex_notes, 0,
                           sz / tex_notes->w, sz / tex_notes->h, 0xFFFFFFFF);
        } else {
            GRRLIB_Circle(24, 24, 12.0f * hud_scale, 0xFFEB3BFF, 1);
            GRRLIB_Circle(24, 24, 6.0f * hud_scale,  0xFF4081FF, 1);
        }

        for (int i = 0; i < SEG_NOTES; i++) {
            u32 col = (i < notes_collected) ? 0xFFEB3BFF : 0x00000066;
            float r = (on_beat && i < notes_collected) ? 9.5f : 8.0f;
            GRRLIB_Circle(54 + i * 22, 24, r, col, 1);
            GRRLIB_Circle(54 + i * 22, 24, r, 0xFFFFFFFF, 0);
        }

        // HUD TOP-RIGHT: Mute status dot (green = ON, red = MUTED)
        u32 mute_col = !g_ogg_open ? 0xFFEB3BFF : (g_music_on ? 0x4CAF50FF : 0xE53935FF);
        GRRLIB_Circle(614, 24, 9, mute_col, 1);
        GRRLIB_Circle(614, 24, 9, 0xFFFFFFFF, 0);

        
    // GLOBAL 30 NOTES (equally spaced across 46,000 px world)
    for (int i = 0; i < 30; i++) {
        if (note_taken[i]) continue;
        float nx = 800.0f + i * 1500.0f;
        float ny = 220.0f + (i % 3) * 28.0f;
        float dx = (px + player_w * 0.5f) - nx;
        float dy = (py + player_h * 0.5f) - ny;
        if (dx * dx + dy * dy < 38.0f * 38.0f) {
            note_taken[i] = true;
            total_notes_collected++;
            beat_hit_flash = 6;
            continue;
        }
        float nsx = nx - cam_x;
        if (nsx >= -32.0f && nsx <= 672.0f) {
            if (tex_notes && tex_notes->w > 0 && tex_notes->h > 0) {
                float sz = on_beat ? 32.0f : 26.0f;
                GRRLIB_DrawImg(nsx - sz * 0.5f, ny - sz * 0.5f, tex_notes, 0,
                               sz / tex_notes->w, sz / tex_notes->h, 0xFFFFFFFF);
            } else {
                GRRLIB_Circle(nsx, ny, on_beat ? 12.0f : 9.0f, 0xFFEB3BFF, 1);
            }
        }
    }

    // WIN SCREEN OVERLAY
    if (game_won) {
        GRRLIB_Rectangle(120, 120, 400, 220, 0x000000DD, 1);
        GRRLIB_Rectangle(124, 124, 392, 212, 0xFFEB3BFF, 0);
        // Progress bar representing notes collected out of 30
        float bar_w = (320.0f * total_notes_collected) / 30.0f;
        GRRLIB_Rectangle(160, 230, 320, 22, 0x333333FF, 1);
        GRRLIB_Rectangle(160, 230, bar_w, 22, 0x00E676FF, 1);
        // Show glowing note icon above bar
        if (tex_notes && tex_notes->w > 0 && tex_notes->h > 0) {
            GRRLIB_DrawImg(296, 150, tex_notes, 0, 48.0f / tex_notes->w, 48.0f / tex_notes->h, 0xFFFFFFFF);
        }
    }

    GRRLIB_Render();
    }

    stop_ogg_music();
    ASND_End();

    if (tex_idle)   GRRLIB_FreeTexture(tex_idle);
    if (tex_run1)   GRRLIB_FreeTexture(tex_run1);
    if (tex_run2)   GRRLIB_FreeTexture(tex_run2);
    if (tex_jump)   GRRLIB_FreeTexture(tex_jump);
    if (tex_puffer) GRRLIB_FreeTexture(tex_puffer);
    if (tex_bounce) GRRLIB_FreeTexture(tex_bounce);
    if (tex_hook)   GRRLIB_FreeTexture(tex_hook);
    if (tex_notes)  GRRLIB_FreeTexture(tex_notes);
    GRRLIB_Exit();
    return 0;
}
