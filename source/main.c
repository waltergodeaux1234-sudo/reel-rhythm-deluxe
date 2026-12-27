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

int main(void) {
    GRRLIB_Init();
    WPAD_Init();

    // Load textures from embedded PNGs
    GRRLIB_texImg *tex_idle   = GRRLIB_LoadTexture(player_idle_png);
    GRRLIB_texImg *tex_run1   = GRRLIB_LoadTexture(player_run1_png);
    GRRLIB_texImg *tex_run2   = GRRLIB_LoadTexture(player_run2_png);
    GRRLIB_texImg *tex_jump   = GRRLIB_LoadTexture(player_jump_png);
    GRRLIB_texImg *tex_puffer = GRRLIB_LoadTexture(puffer_png);
    GRRLIB_texImg *tex_bounce = GRRLIB_LoadTexture(puffer_bounce_png);
    GRRLIB_texImg *tex_hook   = GRRLIB_LoadTexture(hook_png);
    GRRLIB_texImg *tex_notes  = GRRLIB_LoadTexture(notes_png);

    // Basic beginner level player state
    float px = 120.0f, py = 260.0f;
    float vx = 0.0f, vy = 0.0f;
    int facing = 1; // 1 = right, -1 = left
    bool on_ground = false;

    // Pufferfish anchor position (Level 1 center-right)
    float anchor_x = 420.0f;
    float anchor_y = 140.0f;
    bool hooked = false;
    int frame = 0;

    const int ground_y = 360;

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

        // Hook / Swing toggle toward the pufferfish
        if (pressed & WPAD_BUTTON_B) hooked = !hooked;
        if (hooked) {
            float dx = anchor_x - px;
            float dy = anchor_y - py;
            px += dx * 0.06f;
            py += dy * 0.06f;
            vy *= 0.85f;
        }

        // Gravity & movement
        vy += 0.55f;
        px += vx;
        py += vy;

        // Floor collision
        if (py >= ground_y - 64) {
            py = ground_y - 64;
            vy = 0.0f;
            on_ground = true;
        }
        if (px < 20)  px = 20;
        if (px > 580) px = 580;

        // --- DRAW SCENE ---
        GRRLIB_FillScreen(0x66CCFFFF);

        // Ocean strip & beginner wooden dock
        GRRLIB_Rectangle(0, ground_y + 20, 640, 120, 0x1E88E5FF, 1);
        GRRLIB_Rectangle(0, ground_y, 640, 28, 0x8D5524FF, 1);
        GRRLIB_Rectangle(0, ground_y, 640, 6,  0xC68642FF, 1);

        // Beat-bounce toggle every 20 frames for the pufferfish
        bool beat = ((frame / 20) % 2 == 0);
        GRRLIB_texImg *cur_puffer = beat ? tex_puffer : tex_bounce;

        // Rod tip position based on facing direction
        float rod_tip_x = (facing == 1) ? (px + 48.0f) : (px - 10.0f);
        float rod_tip_y = py + 6.0f;

        // Keep the fish on the hook (hangs from line, or locks to anchor while swinging)
        float fish_x = hooked ? anchor_x : (rod_tip_x + (facing * 32.0f));
        float fish_y = hooked ? anchor_y : (rod_tip_y + 42.0f + (beat ? -3.0f : 3.0f));

        // Always draw the fishing line connecting the rod tip to the hook
        GRRLIB_Line(rod_tip_x, rod_tip_y, fish_x, fish_y - 20.0f, 0xFFFFFFFF);

        // Draw the pufferfish
        GRRLIB_DrawImg(fish_x - 32.0f, fish_y - 32.0f, cur_puffer, 0, 0.5f, 0.5f, 0xFFFFFFFF);
        if (beat) {
            GRRLIB_DrawImg(fish_x + 18.0f, fish_y - 46.0f, tex_notes, 0, 0.35f, 0.35f, 0xFFFFFFFF);
        }

        // Draw the rainbow hook right on top of the fish's red headphones
        GRRLIB_DrawImg(fish_x - 16.0f, fish_y - 38.0f, tex_hook, 0, 0.45f, 0.45f, 0xFFFFFFFF);

        // Pick player animation sprite
        GRRLIB_texImg *cur_player = tex_idle;
        if (!on_ground || hooked) {
            cur_player = tex_jump;
        } else if (vx != 0.0f) {
            cur_player = ((frame / 8) % 2 == 0) ? tex_run1 : tex_run2;
        }

        // Draw player (flip horizontally when facing left)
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
