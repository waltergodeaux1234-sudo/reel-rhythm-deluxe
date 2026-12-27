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

    // Bouncy trampoline platform in the middle gap
    Platform bounce_pad = { 270.0f, 355.0f, 100.0f, 18.0f };
    int bounce_timer = 0;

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
        if (hooked) {
            float dx = anchor_x - px;
            float dy = anchor_y - py;
            px += dx * 0.06f;
            py += dy * 0.06f;
            vy *= 0.85f;
        }

        // Horizontal move + solid wall collision
        float prev_x = px;
        px += vx;
        for (int i = 0; i < 2; i++) {
            Platform p = plats[i];
            bool overlap_y = (py + player_h > p.y + 6.0f) && (py < p.y + p.h);
            bool overlap_x = (px + player_w > p.x) && (px < p.x + p.w);
            if (overlap_x && overlap_y) {
                if (prev_x + player_w <= p.x + 2.0f) {
                    px = p.x - player_w;
                } else if (prev_x >= p.x + p.w - 2.0f) {
                    px = p.x + p.w;
                }
            }
        }

        // Gravity & vertical move + platform landing collision
        float prev_y = py;
        vy += 0.55f;
        py += vy;

        on_ground = false;
        for (int i = 0; i < 2; i++) {
            Platform p = plats[i];
            bool overlap_x = (px + player_w > p.x) && (px < p.x + p.w);
            bool landed_y  = (prev_y + player_h <= p.y + 10.0f) && (py + player_h >= p.y) && (vy >= 0.0f);
            if (overlap_x && landed_y) {
                py = p.y - player_h;
                vy = 0.0f;
                on_ground = true;
            }
        }

        // Bouncy middle platform collision (super launch!)
        {
            bool overlap_x = (px + player_w > bounce_pad.x) && (px < bounce_pad.x + bounce_pad.w);
            bool landed_y  = (prev_y + player_h <= bounce_pad.y + 12.0f) && (py + player_h >= bounce_pad.y) && (vy >= 0.0f);
            if (overlap_x && landed_y) {
                py = bounce_pad.y - player_h;
                vy = -17.5f;   // Big super-bounce!
                on_ground = false;
                hooked = false;
                bounce_timer = 10;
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
        GRRLIB_FillScreen(0x66CCFFFF);

        // Ocean strip at bottom
        GRRLIB_Rectangle(0, 420, 640, 60, 0x1E88E5FF, 1);

        // Draw mossy ground platforms
        for (int i = 0; i < 2; i++) {
            Platform p = plats[i];
            GRRLIB_Rectangle(p.x, p.y, p.w, p.h, 0x795548FF, 1);
            GRRLIB_Rectangle(p.x, p.y, p.w, 16,  0x4CAF50FF, 1);
            GRRLIB_Rectangle(p.x, p.y, p.w, 5,   0x81C784FF, 1);
        }

        // Draw bouncy middle platform (squishes when hit!)
        float squish = (bounce_timer > 0) ? 7.0f : 0.0f;
        GRRLIB_Rectangle(bounce_pad.x, bounce_pad.y + squish, bounce_pad.w, bounce_pad.h - squish, 0xFF4081FF, 1);
        GRRLIB_Rectangle(bounce_pad.x + 6, bounce_pad.y + squish + 2, bounce_pad.w - 12, 5, 0xFFEB3BFF, 1);

        // High-up hook anchor target block (gold/yellow)
        GRRLIB_Rectangle(anchor_x - 14, anchor_y - 14, 28, 28, 0xFFD54FFF, 1);
        GRRLIB_Rectangle(anchor_x - 8,  anchor_y - 8,  16, 16, 0xFFFFFFFF, 1);

        // Beat-bounce toggle
        bool beat = ((frame / 20) % 2 == 0);
        GRRLIB_texImg *cur_puffer = beat ? tex_puffer : tex_bounce;

        // Rod tip position
        float rod_tip_x = (facing == 1) ? (px + player_w + 10.0f) : (px - 10.0f);
        float rod_tip_y = py + 12.0f;

        // Fish hangs from line, or locks onto the high anchor while swinging
        float fish_x = hooked ? anchor_x : (rod_tip_x + (facing * 32.0f));
        float fish_y = hooked ? anchor_y : (rod_tip_y + 38.0f + (beat ? -3.0f : 3.0f));

        // Fishing line
        GRRLIB_Line(rod_tip_x, rod_tip_y, fish_x, fish_y - 14.0f, 0xFFFFFFFF);

        // Draw pufferfish (or yellow circle fallback with red headphones if texture failed)
        if (cur_puffer && cur_puffer->w > 0 && cur_puffer->h > 0) {
            GRRLIB_DrawImg(fish_x - 24.0f, fish_y - 24.0f, cur_puffer, 0,
                           48.0f / cur_puffer->w, 48.0f / cur_puffer->h, 0xFFFFFFFF);
        } else {
            GRRLIB_Circle(fish_x, fish_y, 18, 0xFFD54FFF, 1);
            GRRLIB_Rectangle(fish_x - 18, fish_y - 18, 36, 8, 0xE53935FF, 1);
        }

        // Draw player (or colorful sprite fallback if texture failed)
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
