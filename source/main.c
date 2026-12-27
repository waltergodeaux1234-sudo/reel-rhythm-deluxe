#include <grrlib.h>
#include <wiiuse/wpad.h>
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

    GRRLIB_texImg *tex_idle   = GRRLIB_LoadTexture(player_idle_png);
    GRRLIB_texImg *tex_run1   = GRRLIB_LoadTexture(player_run1_png);
    GRRLIB_texImg *tex_run2   = GRRLIB_LoadTexture(player_run2_png);
    GRRLIB_texImg *tex_jump   = GRRLIB_LoadTexture(player_jump_png);
    GRRLIB_texImg *tex_puffer = GRRLIB_LoadTexture(puffer_png);
    GRRLIB_texImg *tex_bounce = GRRLIB_LoadTexture(puffer_bounce_png);
    GRRLIB_texImg *tex_hook   = GRRLIB_LoadTexture(hook_png);
    GRRLIB_texImg *tex_notes  = GRRLIB_LoadTexture(notes_png);

    const float WORLD_W = 2000.0f;

    // 6 mossy ground platforms across the scrolling stage
    const int NUM_PLATS = 6;
    Platform plats[6] = {
        { 0.0f,    360.0f, 220.0f, 120.0f }, // 1. Starting platform
        { 420.0f,  270.0f, 220.0f, 210.0f }, // 2. Higher ledge
        { 780.0f,  320.0f, 190.0f, 160.0f }, // 3. Mid bridge
        { 1110.0f, 230.0f, 180.0f, 250.0f }, // 4. High lookout
        { 1440.0f, 340.0f, 210.0f, 140.0f }, // 5. Low dock
        { 1760.0f, 260.0f, 240.0f, 220.0f }  // 6. Far cliff
    };

    // 3 bouncy trampoline pads in the gaps
    const int NUM_BOUNCE = 3;
    Platform bounce_pads[3] = {
        { 282.0f,  375.0f, 76.0f, 16.0f },
        { 1005.0f, 365.0f, 76.0f, 16.0f },
        { 1668.0f, 375.0f, 76.0f, 16.0f }
    };
    int bounce_timers[3] = { 0, 0, 0 };

    // 2 high-up gold hook anchors
    const int NUM_ANCHORS = 2;
    Anchor anchors[2] = {
        { 320.0f,  65.0f },
        { 1360.0f, 75.0f }
    };
    int active_anchor = 0;

    // 10 collectible musical notes (respawn endlessly once all 10 are grabbed!)
    const int NUM_NOTES = 10;
    Note notes[10] = {
        { 155.0f,  315.0f, false },
        { 320.0f,  290.0f, false },
        { 320.0f,  145.0f, false },
        { 530.0f,  220.0f, false },
        { 875.0f,  270.0f, false },
        { 1043.0f, 210.0f, false },
        { 1200.0f, 180.0f, false },
        { 1360.0f, 150.0f, false },
        { 1545.0f, 290.0f, false },
        { 1880.0f, 200.0f, false }
    };
    int notes_collected = 0;
    int wave_flash = 0;
    int beat_hit_flash = 0;

    // Player state
    float px = 80.0f, py = 280.0f;
    float vx = 0.0f, vy = 0.0f;
    float cam_x = 0.0f;
    int facing = 1;
    bool on_ground = false;
    bool hooked = false;
    int frame = 0;

    const float player_w = 36.0f;
    const float player_h = 56.0f;

    while (1) {
        WPAD_ScanPads();
        u32 pressed = WPAD_ButtonsDown(0);
        u32 held    = WPAD_ButtonsHeld(0);
        frame++;
        for (int i = 0; i < NUM_BOUNCE; i++) {
            if (bounce_timers[i] > 0) bounce_timers[i]--;
        }
        if (wave_flash > 0) wave_flash--;
        if (beat_hit_flash > 0) beat_hit_flash--;

        // Rhythm beat window (every 20 frames)
        int beat_phase = frame % 20;
        bool on_beat = (beat_phase < 6 || beat_phase > 14);
        bool beat_toggle = ((frame / 20) % 2 == 0);

        if (pressed & WPAD_BUTTON_HOME) break;

        // Horizontal movement (D-Pad Left / Right)
        vx = 0.0f;
        if (held & WPAD_BUTTON_RIGHT) { vx =  4.5f; facing =  1; }
        if (held & WPAD_BUTTON_LEFT)  { vx = -4.5f; facing = -1; }

        // Jump (A or 2 button)
        if ((pressed & (WPAD_BUTTON_A | WPAD_BUTTON_2)) && on_ground) {
            vy = -11.5f;
            on_ground = false;
        }

        // Toggle hook onto the nearest high-up anchor (B or 1 button)
        if (pressed & (WPAD_BUTTON_B | WPAD_BUTTON_1)) {
            if (!hooked) {
                float best_dist = 999999.0f;
                for (int i = 0; i < NUM_ANCHORS; i++) {
                    float d = fabsf(anchors[i].x - px);
                    if (d < best_dist) {
                        best_dist = d;
                        active_anchor = i;
                    }
                }
                hooked = true;
            } else {
                hooked = false;
            }
        }

        float anchor_x = anchors[active_anchor].x;
        float anchor_y = anchors[active_anchor].y;
        float hook_dx = 0.0f;
        float hook_dy = 0.0f;
        if (hooked) {
            hook_dx = (anchor_x - px) * 0.06f;
            hook_dy = (anchor_y - py) * 0.06f;
            vy *= 0.85f;
        }

        // 1. Horizontal move + solid wall collision
        float prev_x = px;
        px += vx + hook_dx;
        for (int i = 0; i < NUM_PLATS; i++) {
            Platform p = plats[i];
            if (py + player_h > p.y + 4.0f && py < p.y + p.h) {
                if (px + player_w > p.x && px < p.x + p.w) {
                    float prev_center = prev_x + (player_w * 0.5f);
                    float plat_center = p.x + (p.w * 0.5f);
                    if (prev_center < plat_center) {
                        px = p.x - player_w;
                    } else {
                        px = p.x + p.w;
                    }
                }
            }
        }

        // 2. Gravity & vertical move + platform landing collision
        float prev_y = py;
        vy += 0.55f;
        py += vy + hook_dy;

        on_ground = false;
        for (int i = 0; i < NUM_PLATS; i++) {
            Platform p = plats[i];
            if (px + player_w > p.x && px < p.x + p.w) {
                if (prev_y + player_h <= p.y + 8.0f && py + player_h >= p.y && vy >= 0.0f) {
                    py = p.y - player_h;
                    vy = 0.0f;
                    on_ground = true;
                }
            }
        }

        // 3. Bouncy trampoline pads collision
        for (int i = 0; i < NUM_BOUNCE; i++) {
            Platform bp = bounce_pads[i];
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

        // 4. Collectible musical notes check
        float p_cx = px + (player_w * 0.5f);
        float p_cy = py + (player_h * 0.5f);
        for (int i = 0; i < NUM_NOTES; i++) {
            if (!notes[i].collected) {
                float dx = p_cx - notes[i].x;
                float dy = p_cy - notes[i].y;
                if ((dx * dx + dy * dy) < (30.0f * 30.0f)) {
                    notes[i].collected = true;
                    notes_collected++;
                    if (on_beat) beat_hit_flash = 10;
                }
            }
        }

        // Respawn all 10 notes when the wave is cleared
        if (notes_collected >= NUM_NOTES) {
            notes_collected = 0;
            wave_flash = 18;
            for (int i = 0; i < NUM_NOTES; i++) {
                notes[i].collected = false;
            }
        }

        // Respawn on starting platform if you fall into the water
        if (py > 480.0f) {
            px = 80.0f;
            py = 280.0f;
            vy = 0.0f;
            hooked = false;
        }

        // World bounds
        if (px < 0.0f) px = 0.0f;
        if (px > WORLD_W - player_w) px = WORLD_W - player_w;

        // Smooth scrolling camera centered on player
        float target_cam = px - 260.0f;
        if (target_cam < 0.0f) target_cam = 0.0f;
        if (target_cam > WORLD_W - 640.0f) target_cam = WORLD_W - 640.0f;
        cam_x += (target_cam - cam_x) * 0.14f;

        // --- DRAW SCENE ---
        if (wave_flash > 0 && ((wave_flash / 4) % 2 == 0)) {
            GRRLIB_FillScreen(0xFFD54FFF);
        } else if (beat_hit_flash > 0) {
            GRRLIB_FillScreen(0x80D8FFFF);
        } else {
            GRRLIB_FillScreen(0x66CCFFFF);
        }

        // Decorative scrolling clouds in background
        for (int i = 0; i < 6; i++) {
            float cx = (i * 380.0f) - (cam_x * 0.3f) + 60.0f;
            float cy = (i % 2 == 0) ? 75.0f : 120.0f;
            GRRLIB_Circle(cx,      cy,     22, 0xFFFFFFBB, 1);
            GRRLIB_Circle(cx + 22, cy - 6, 26, 0xFFFFFFBB, 1);
            GRRLIB_Circle(cx + 46, cy,     20, 0xFFFFFFBB, 1);
        }

        // Ocean strip at bottom
        GRRLIB_Rectangle(0, 420, 640, 60, 0x1E88E5FF, 1);

        // Draw mossy ground platforms (offset by cam_x)
        for (int i = 0; i < NUM_PLATS; i++) {
            Platform p = plats[i];
            float sx = p.x - cam_x;
            GRRLIB_Rectangle(sx, p.y, p.w, p.h, 0x795548FF, 1);
            GRRLIB_Rectangle(sx, p.y, p.w, 16,  0x4CAF50FF, 1);
            GRRLIB_Rectangle(sx, p.y, p.w, 5,   0x81C784FF, 1);
        }

        // Draw bouncy trampoline pads
        for (int i = 0; i < NUM_BOUNCE; i++) {
            Platform bp = bounce_pads[i];
            float sx = bp.x - cam_x;
            float squish = (bounce_timers[i] > 0) ? 7.0f : (on_beat ? 2.0f : 0.0f);
            GRRLIB_Rectangle(sx, bp.y + squish, bp.w, bp.h - squish, 0xFF4081FF, 1);
            GRRLIB_Rectangle(sx + 6, bp.y + squish + 2, bp.w - 12, 4, 0xFFEB3BFF, 1);
        }

        // Draw high-up gold hook anchors with pulsing rhythm rings
        for (int i = 0; i < NUM_ANCHORS; i++) {
            float sx = anchors[i].x - cam_x;
            float sy = anchors[i].y;
            if (on_beat) {
                GRRLIB_Circle(sx, sy, 24, 0xFFEB3BFF, 0);
            }
            GRRLIB_Rectangle(sx - 14, sy - 14, 28, 28, 0xFFD54FFF, 1);
            GRRLIB_Rectangle(sx - 8,  sy - 8,  16, 16, 0xFFFFFFFF, 1);
        }

        // Beat-bounce offset
        float bob = beat_toggle ? -5.0f : 5.0f;

        // Draw collectible musical notes
        for (int i = 0; i < NUM_NOTES; i++) {
            if (!notes[i].collected) {
                float sx = notes[i].x - cam_x;
                float ny = notes[i].y + bob;
                if (on_beat) {
                    GRRLIB_Circle(sx, ny, 16, 0xFFFFFFFF, 0);
                }
                if (tex_notes && tex_notes->w > 0 && tex_notes->h > 0) {
                    GRRLIB_DrawImg(sx - 16.0f, ny - 16.0f, tex_notes, 0,
                                   32.0f / tex_notes->w, 32.0f / tex_notes->h, 0xFFFFFFFF);
                } else {
                    GRRLIB_Circle(sx, ny, 11, 0xFFEB3BFF, 1);
                    GRRLIB_Circle(sx, ny, 6,  0xFF4081FF, 1);
                }
            }
        }

        // Draw pufferfish (offset by cam_x)
        GRRLIB_texImg *cur_puffer = beat_toggle ? tex_puffer : tex_bounce;
        float spx = px - cam_x;
        float rod_tip_x = (facing == 1) ? (spx + player_w + 10.0f) : (spx - 10.0f);
        float rod_tip_y = py + 12.0f;
        float fish_x = hooked ? (anchor_x - cam_x) : (rod_tip_x + (facing * 32.0f));
        float fish_y = hooked ? anchor_y : (rod_tip_y + 38.0f + (beat_toggle ? -3.0f : 3.0f));

        GRRLIB_Line(rod_tip_x, rod_tip_y, fish_x, fish_y - 14.0f, 0xFFFFFFFF);

        if (cur_puffer && cur_puffer->w > 0 && cur_puffer->h > 0) {
            GRRLIB_DrawImg(fish_x - 24.0f, fish_y - 24.0f, cur_puffer, 0,
                           48.0f / cur_puffer->w, 48.0f / cur_puffer->h, 0xFFFFFFFF);
        } else {
            GRRLIB_Circle(fish_x, fish_y, 18, 0xFFD54FFF, 1);
            GRRLIB_Rectangle(fish_x - 18, fish_y - 18, 36, 8, 0xE53935FF, 1);
        }

        // Draw player (offset by cam_x)
        GRRLIB_texImg *cur_player = tex_idle;
        if (!on_ground || hooked) {
            cur_player = tex_jump;
        } else if (vx != 0.0f) {
            cur_player = ((frame / 8) % 2 == 0) ? tex_run1 : tex_run2;
        }

        if (cur_player && cur_player->w > 0 && cur_player->h > 0) {
            float sx = (player_w / cur_player->w) * facing;
            float sy = player_h / cur_player->h;
            float dx = (facing == 1) ? spx : (spx + player_w);
            GRRLIB_DrawImg(dx, py, cur_player, 0, sx, sy, 0xFFFFFFFF);
        } else {
            GRRLIB_Rectangle(spx, py, player_w, player_h, 0xFF7043FF, 1);
            GRRLIB_Rectangle(spx + 6, py + 4, player_w - 12, 14, 0xFFE0B2FF, 1);
        }

        // HUD: 10 note slots in top-left corner (fixed on screen, pulses with beat)
        for (int i = 0; i < NUM_NOTES; i++) {
            u32 col = (i < notes_collected) ? 0xFFEB3BFF : 0x00000066;
            float r = (on_beat && i < notes_collected) ? 9.5f : 8.0f;
            GRRLIB_Circle(22 + i * 22, 24, r, col, 1);
            GRRLIB_Circle(22 + i * 22, 24, r, 0xFFFFFFFF, 0);
        }

        GRRLIB_Render();
    }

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
