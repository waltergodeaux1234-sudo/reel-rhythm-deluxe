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

    // Two mossy ground platforms
    Platform plats[2] = {
        { 0.0f,   360.0f, 220.0f, 120.0f }, // Left starting platform
        { 420.0f, 270.0f, 220.0f, 210.0f }  // Higher right platform
    };

    // Bouncy trampoline platform centered in the gap
    Platform bounce_pad = { 282.0f, 375.0f, 76.0f, 16.0f };
    int bounce_timer = 0;

    // 5 collectible musical notes (respawn endlessly once all 5 are grabbed!)
    const int NUM_NOTES = 5;
    Note notes[5] = {
        { 155.0f, 315.0f, false }, // Left platform
        { 320.0f, 290.0f, false }, // Above bounce pad
        { 320.0f, 145.0f, false }, // Below gold hook anchor
        { 465.0f, 220.0f, false }, // Right platform low
        { 565.0f, 210.0f, false }  // Right platform far
    };
    int notes_collected = 0;
    int wave_flash = 0;
    int beat_hit_flash = 0;

    // High-up hook anchor between the two platforms
    float anchor_x = 320.0f;
    float anchor_y = 65.0f;

    // Player state
    float px = 80.0f, py = 280.0f;
    float vx = 0.0f, vy = 0.0f;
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
        if (bounce_timer > 0) bounce_timer--;
        if (wave_flash > 0) wave_flash--;
        if (beat_hit_flash > 0) beat_hit_flash--;

        // Rhythm beat window (every 20 frames)
        int beat_phase = frame % 20;
        bool on_beat = (beat_phase < 6 || beat_phase > 14);
        bool beat_toggle = ((frame / 20) % 2 == 0);

        if (pressed & WPAD_BUTTON_HOME) break;

        // Horizontal movement (D-Pad Left / Right)
        vx = 0.0f;
        if (held & WPAD_BUTTON_RIGHT) { vx =  4.2f; facing =  1; }
        if (held & WPAD_BUTTON_LEFT)  { vx = -4.2f; facing = -1; }

        // Jump (A or 2 button)
        if ((pressed & (WPAD_BUTTON_A | WPAD_BUTTON_2)) && on_ground) {
            vy = -11.0f;
            on_ground = false;
        }

        // Toggle hook onto the high-up anchor (B or 1 button)
        if (pressed & (WPAD_BUTTON_B | WPAD_BUTTON_1)) hooked = !hooked;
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
        for (int i = 0; i < 2; i++) {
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
        for (int i = 0; i < 2; i++) {
            Platform p = plats[i];
            if (px + player_w > p.x && px < p.x + p.w) {
                if (prev_y + player_h <= p.y + 8.0f && py + player_h >= p.y && vy >= 0.0f) {
                    py = p.y - player_h;
                    vy = 0.0f;
                    on_ground = true;
                }
            }
        }

        // 3. Bouncy middle platform collision
        if (px + player_w > bounce_pad.x && px < bounce_pad.x + bounce_pad.w) {
            if (prev_y + player_h <= bounce_pad.y + 8.0f && py + player_h >= bounce_pad.y && vy >= 0.0f) {
                py = bounce_pad.y - player_h;
                vy = -17.5f;
                on_ground = false;
                hooked = false;
                bounce_timer = 10;
            }
        }

        // 4. Collectible musical notes check (endless rhythm waves!)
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

        // Respawn all 5 notes when the wave is cleared
        if (notes_collected >= NUM_NOTES) {
            notes_collected = 0;
            wave_flash = 18;
            for (int i = 0; i < NUM_NOTES; i++) {
                notes[i].collected = false;
            }
        }

        // Respawn on left platform if you fall into the water
        if (py > 480.0f) {
            px = 80.0f;
            py = 280.0f;
            vy = 0.0f;
            hooked = false;
        }

        if (px < 0.0f)   px = 0.0f;
        if (px > 604.0f) px = 604.0f;

        // --- DRAW SCENE ---
        if (wave_flash > 0 && ((wave_flash / 4) % 2 == 0)) {
            GRRLIB_FillScreen(0xFFD54FFF); // Gold flash on full note wave!
        } else if (beat_hit_flash > 0) {
            GRRLIB_FillScreen(0x80D8FFFF); // Subtle bright pulse on-beat!
        } else {
            GRRLIB_FillScreen(0x66CCFFFF);
        }

        // Ocean strip at bottom
        GRRLIB_Rectangle(0, 420, 640, 60, 0x1E88E5FF, 1);

        // Draw mossy ground platforms
        for (int i = 0; i < 2; i++) {
            Platform p = plats[i];
            GRRLIB_Rectangle(p.x, p.y, p.w, p.h, 0x795548FF, 1);
            GRRLIB_Rectangle(p.x, p.y, p.w, 16,  0x4CAF50FF, 1);
            GRRLIB_Rectangle(p.x, p.y, p.w, 5,   0x81C784FF, 1);
        }

        // Draw bouncy middle platform (pulses gently on the beat too!)
        float squish = (bounce_timer > 0) ? 7.0f : (on_beat ? 2.0f : 0.0f);
        GRRLIB_Rectangle(bounce_pad.x, bounce_pad.y + squish, bounce_pad.w, bounce_pad.h - squish, 0xFF4081FF, 1);
        GRRLIB_Rectangle(bounce_pad.x + 6, bounce_pad.y + squish + 2, bounce_pad.w - 12, 4, 0xFFEB3BFF, 1);

        // High-up hook anchor target block with pulsing rhythm ring
        if (on_beat) {
            GRRLIB_Circle(anchor_x, anchor_y, 24, 0xFFEB3BFF, 0);
        }
        GRRLIB_Rectangle(anchor_x - 14, anchor_y - 14, 28, 28, 0xFFD54FFF, 1);
        GRRLIB_Rectangle(anchor_x - 8,  anchor_y - 8,  16, 16, 0xFFFFFFFF, 1);

        // Beat-bounce offset
        float bob = beat_toggle ? -5.0f : 5.0f;

        // Draw collectible musical notes
        for (int i = 0; i < NUM_NOTES; i++) {
            if (!notes[i].collected) {
                float ny = notes[i].y + bob;
                if (on_beat) {
                    GRRLIB_Circle(notes[i].x, ny, 16, 0xFFFFFFFF, 0);
                }
                if (tex_notes && tex_notes->w > 0 && tex_notes->h > 0) {
                    GRRLIB_DrawImg(notes[i].x - 16.0f, ny - 16.0f, tex_notes, 0,
                                   32.0f / tex_notes->w, 32.0f / tex_notes->h, 0xFFFFFFFF);
                } else {
                    GRRLIB_Circle(notes[i].x, ny, 11, 0xFFEB3BFF, 1);
                    GRRLIB_Circle(notes[i].x, ny, 6,  0xFF4081FF, 1);
                }
            }
        }

        // HUD: 5 note slots in top-left corner (pulses with beat)
        for (int i = 0; i < NUM_NOTES; i++) {
            u32 col = (i < notes_collected) ? 0xFFEB3BFF : 0x00000066;
            float r = (on_beat && i < notes_collected) ? 11.0f : 9.0f;
            GRRLIB_Circle(26 + i * 26, 26, r, col, 1);
            GRRLIB_Circle(26 + i * 26, 26, r, 0xFFFFFFFF, 0);
        }

        // Draw pufferfish
        GRRLIB_texImg *cur_puffer = beat_toggle ? tex_puffer : tex_bounce;
        float rod_tip_x = (facing == 1) ? (px + player_w + 10.0f) : (px - 10.0f);
        float rod_tip_y = py + 12.0f;
        float fish_x = hooked ? anchor_x : (rod_tip_x + (facing * 32.0f));
        float fish_y = hooked ? anchor_y : (rod_tip_y + 38.0f + (beat_toggle ? -3.0f : 3.0f));

        GRRLIB_Line(rod_tip_x, rod_tip_y, fish_x, fish_y - 14.0f, 0xFFFFFFFF);

        if (cur_puffer && cur_puffer->w > 0 && cur_puffer->h > 0) {
            GRRLIB_DrawImg(fish_x - 24.0f, fish_y - 24.0f, cur_puffer, 0,
                           48.0f / cur_puffer->w, 48.0f / cur_puffer->h, 0xFFFFFFFF);
        } else {
            GRRLIB_Circle(fish_x, fish_y, 18, 0xFFD54FFF, 1);
            GRRLIB_Rectangle(fish_x - 18, fish_y - 18, 36, 8, 0xE53935FF, 1);
        }

        // Draw player
        GRRLIB_texImg *cur_player = tex_idle;
        if (!on_ground || hooked) {
            cur_player = tex_jump;
        } else if (vx != 0.0f) {
            cur_player = ((frame / 8) % 2 == 0) ? tex_run1 : tex_run2;
        }

        if (cur_player && cur_player->w > 0 && cur_player->h > 0) {
            float sx = (player_w / cur_player->w) * facing;
            float sy = player_h / cur_player->h;
            float dx = (facing == 1) ? px : (px + player_w);
            GRRLIB_DrawImg(dx, py, cur_player, 0, sx, sy, 0xFFFFFFFF);
        } else {
            GRRLIB_Rectangle(px, py, player_w, player_h, 0xFF7043FF, 1);
            GRRLIB_Rectangle(px + 6, py + 4, player_w - 12, 14, 0xFFE0B2FF, 1);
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
