#include <grrlib.h>
#include <stdlib.h>
#include <math.h>
#include <wiiuse/wpad.h>

#define SCREEN_W 640.0f
#define SCREEN_H 480.0f

#define GRAVITY         0.35f
#define SPRING_K        0.045f
#define DAMPING         0.985f
#define PUMP_FORCE      0.25f
#define REEL_SPEED      2.5f
#define MIN_ROPE_LEN    40.0f
#define MAX_ROPE_LEN    320.0f

typedef struct {
    float x, y;
    float vx, vy;
    float size;
} Player;

typedef struct {
    float x, y;
    float rest_length;
    bool attached;
} Rope;

int main(void) {
    GRRLIB_Init();
    WPAD_Init();

    Player player = { 180.0f, 200.0f, 2.5f, 0.0f, 24.0f };
    Rope rope = { SCREEN_W / 2.0f, 120.0f, 140.0f, true };

    while (1) {
        WPAD_ScanPads();
        u32 held = WPAD_ButtonsHeld(0);
        u32 down = WPAD_ButtonsDown(0);

        if (down & WPAD_BUTTON_HOME) break;

        if (down & WPAD_BUTTON_B) {
            player.x = 180.0f;
            player.y = 200.0f;
            player.vx = 2.5f;
            player.vy = 0.0f;
        }

        if (down & WPAD_BUTTON_A) {
            float dx = player.x - rope.x;
            float dy = player.y - rope.y;
            float dist = sqrtf(dx * dx + dy * dy);
            rope.rest_length = fmaxf(MIN_ROPE_LEN, fminf(dist * 0.85f, MAX_ROPE_LEN));
            rope.attached = true;
        } else if (!(held & WPAD_BUTTON_A)) {
            rope.attached = false;
        }

        if (held & WPAD_BUTTON_UP)   rope.rest_length -= REEL_SPEED;
        if (held & WPAD_BUTTON_DOWN) rope.rest_length += REEL_SPEED;
        if (rope.rest_length < MIN_ROPE_LEN) rope.rest_length = MIN_ROPE_LEN;
        if (rope.rest_length > MAX_ROPE_LEN) rope.rest_length = MAX_ROPE_LEN;

        if (held & WPAD_BUTTON_LEFT)  player.vx -= PUMP_FORCE;
        if (held & WPAD_BUTTON_RIGHT) player.vx += PUMP_FORCE;

        player.vy += GRAVITY;

        if (rope.attached) {
            float dx = player.x - rope.x;
            float dy = player.y - rope.y;
            float dist = sqrtf(dx * dx + dy * dy);

            if (dist > rope.rest_length && dist > 0.001f) {
                float stretch = dist - rope.rest_length;
                float nx = dx / dist;
                float ny = dy / dist;

                float force = stretch * SPRING_K;
                player.vx -= nx * force;
                player.vy -= ny * force;

                player.vx *= DAMPING;
                player.vy *= DAMPING;
            }
        }

        player.x += player.vx;
        player.y += player.vy;

        if (player.x < player.size) { player.x = player.size; player.vx *= -0.7f; }
        if (player.x > SCREEN_W - player.size) { player.x = SCREEN_W - player.size; player.vx *= -0.7f; }
        if (player.y > SCREEN_H - player.size) { player.y = SCREEN_H - player.size; player.vy *= -0.6f; }
        if (player.y < player.size) { player.y = player.size; player.vy *= -0.5f; }

        // Sunny ocean-sky background
        GRRLIB_FillScreen(0x4AB3E8FF);

        // Simple ocean strip at the bottom
        GRRLIB_Rectangle(0, SCREEN_H - 40.0f, SCREEN_W, 40.0f, 0x1D6FA5FF, true);

        // Elastic fishing line (turns bright coral-pink when stretched!)
        if (rope.attached) {
            float dx = player.x - rope.x;
            float dy = player.y - rope.y;
            float dist = sqrtf(dx * dx + dy * dy);
            u32 lineColor = (dist > rope.rest_length + 30.0f) ? 0xFF5C8AFF : 0xFFFFFFFF;
            GRRLIB_Line(rope.x, rope.y, player.x, player.y, lineColor);
        }

        // Bobber anchor node
        GRRLIB_Circle(rope.x, rope.y, 12.0f, 0xFFDD33FF, true);
        GRRLIB_Circle(rope.x, rope.y, 6.0f, 0xFF4444FF, true);

        // Player square
        GRRLIB_Rectangle(
            player.x - player.size / 2.0f,
            player.y - player.size / 2.0f,
            player.size,
            player.size,
            0x223344FF,
            true
        );

        GRRLIB_Render();
    }

    GRRLIB_Exit();
    return 0;
}
