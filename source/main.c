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

    // High-up hook anchor between the two platforms
    float anchor_x = 320.0f;
    float anchor_y = 65.0f;

    // Player state
    float px = 60.0f, py = 280.0f;
    float vx = 0.0f, vy = 0.0f;
    int facing = 1;
    bool on_ground = false;
    bool hooked = false;
    int frame = 0;

    const float player_w = 40.0f;
    const float player_h = 64.0f;

    while (1) {
        WPAD_ScanPads();
        u32 pressed = WPAD_ButtonsDown(0);
        u32 held    = WPAD_ButtonsHeld(0);
        frame++;

        if (pressed & WPAD_BUTTON_HOME) break;

        // Horizontal movement
        vx = 0.0f;
        if (held & WPAD_BUTTON_RIGHT) { vx =  4.0f; facing =  1; }
        if (held & WPAD_BUTTON_LEFT)  { vx = -4.0f; facing = -1; }

        // Jump
        if ((pressed & WPAD_BUTTON_A) && on_ground) {
            vy = -10.5f;
            on_ground = false;
        }

        // Toggle hook onto the high-up anchor
        if (pressed & WPAD_BUTTON_B) hooked = !hooked;
        if (hooked) {
            float dx = anchor_x - px;
            float dy = anchor_y - py;
            px += dx * 0.06f;
            py += dy * 0.06f;
            vy *= 0.85f;
        }

        // Gravity & movement
        float prev_y = py;
        vy += 0.55f;
        px += vx;
        py += vy;

        // Platform landing collisions
        on_ground = false;
        for (int i = 0; i < 2; i++) {
            Platform p = plats[i];
            bool overlap_x = (px + player_w > p.x) && (px < p.x + p.w);
            bool landed_y  = (prev_y + player_h <= p.y + 8.0f) && (py + player_h >= p.y) && (vy >= 0.0f);
            if (overlap_x && landed_y) {
                py = p.y - player_h;
                vy = 0.0f;
                on_ground = true;
            }
        }

        // Respawn on left platform if you fall into the water
        if (py > 480.0f) {
            px = 60.0f;
            py = 280.0f;
            vy = 0.0f;
            hooked = false;
        }

        if (px < 0.0f)   px = 0.0f;
        if (px > 590.0f) px = 590.0f;

        // --- DRAW SCENE ---
        GRRLIB_FillScreen(0x66CCFFFF); // Bright sky blue

        // Ocean strip at bottom
        GRRLIB_Rectangle(0, 420, 640, 60, 0x1E88E5FF, 1);

        // Draw mossy ground platforms
        for (int i = 0; i < 2; i++) {
            Platform p = plats[i];
            GRRLIB_Rectangle(p.x, p.y, p.w, p.h, 0x795548FF, 1);       // Dirt/rock base
            GRRLIB_Rectangle(p.x, p.y, p.w, 16,  0x4CAF50FF, 1);       // Green moss top
            GRRLIB_Rectangle(p.x, p.y, p.w, 5,   0x81C784FF, 1);       // Lighter moss highlight
        }

        // High-up hook anchor target block (gold/yellow)
        GRRLIB_Rectangle(anchor_x - 14, anchor_y - 14, 28, 28, 0xFFD54FFF, 1);
        GRRLIB_Rectangle(anchor_x - 8,  anchor_y - 8,  16, 16, 0xFFFFFFFF, 1);

        // Beat-bounce toggle every 20 frames for the pufferfish
        bool beat = ((frame / 20) % 2 == 0);
        GRRLIB_texImg *cur_puffer = beat ? tex_puffer : tex_bounce;

        // Rod tip position
        float rod_tip_x = (facing == 1) ? (px + 48.0f) : (px - 10.0f);
        float rod_tip_y = py + 6.0f;

        // Keep the fish on the hook (hangs from line, or locks onto the high anchor)
        float fish_x = hooked ? anchor_x : (rod_tip_x + (facing * 32.0f));
        float fish_y = hooked ? anchor_y : (rod_tip_y + 42.0f + (beat ? -3.0f : 3.0f));

        // Fishing line
        GRRLIB_Line(rod_tip_x, rod_tip_y, fish_x, fish_y - 20.0f, 0xFFFFFFFF);

        // Pufferfish + floating notes
        GRRLIB_DrawImg(fish_x - 32.0f, fish_y - 32.0f, cur_puffer, 0, 0.5f, 0.5f, 0xFFFFFFFF);
        if (beat) {
            GRRLIB_DrawImg(fish_x + 18.0f, fish_y - 46.0f, tex_notes, 0, 0.35f, 0.35f, 0xFFFFFFFF);
        }

        // Rainbow hook on top of the pufferfish's red headphones
        GRRLIB_DrawImg(fish_x - 16.0f, fish_y - 38.0f, tex_hook, 0, 0.45f, 0.45f, 0xFFFFFFFF);

        // Pick player sprite
        GRRLIB_texImg *cur_player = tex_idle;
        if (!on_ground || hooked) {
            cur_player = tex_jump;
        } else if (vx != 0.0f) {
            cur_player = ((frame / 8) % 2 == 0) ? tex_run1 : tex_run2;
        }

        float scale_x = 0.5f * facing;
        float draw_x  = (facing == 1) ? px : px + (cur_player->w * 0.5f);
        GRRLIB_DrawImg(draw_x, py, cur_player, 0, scale_x, 0.5f, 0xFFFFFFFF);

        GRRLIB_Render();
    }

    GRRLIB_FreeTexture(tex_idle);
    GRRLIB_FreeTexture(tex_run1);
    GRRLIB_FreeTexture(tex_run2);
    GRRLIB_FreeTexture(tex_jump);
    GRRLIB_FreeTexture(tex_puffer);
    GRRLIB_FreeTexture(tex_bounce);
    GRRLIB_FreeTexture(tex_hook);
    GRRLIB_FreeTexture(tex_notes);
    GRRLIB_Exit();
    return 0;
}
