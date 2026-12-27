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
    float x, y, w, h;
} Wall;

typedef struct {
    float x, y;
    float rest_length;
    bool attached;
} Rope;

// Push the player cleanly out of a solid wall (AABB collision)
void resolveWallCollision(Player *p, Wall w) {
    float half = p->size / 2.0f;
    float left   = p->x - half;
    float right  = p->x + half;
    float top    = p->y - half;
    float bottom = p->y + half;

    if (right > w.x && left < w.x + w.w && bottom > w.y && top < w.y + w.h) {
        float overlapLeft   = right - w.x;
        float overlapRight  = (w.x + w.w) - left;
        float overlapTop    = bottom - w.y;
        float overlapBottom = (w.y + w.h) - top;

        float minOverlap = fminf(fminf(overlapLeft, overlapRight), fminf(overlapTop, overlapBottom));

        if (minOverlap == overlapLeft)   { p->x = w.x - half;       p->vx *= -0.5f; }
        else if (minOverlap == overlapRight) { p->x = w.x + w.w + half; p->vx *= -0.5f; }
        else if (minOverlap == overlapTop)   { p->y = w.y - half;       p->vy *= -0.3f; }
        else                                 { p->y = w.y + w.h + half; p->vy *= -0.5f; }
    }
}

int main(void) {
    GRRLIB_Init();
    WPAD_Init();

    Player player = { 160.0f, 180.0f, 2.5f, 0.0f, 24.0f };
    Wall wall = { 290.0f, 180.0f, 60.0f, 200.0f }; // Solid dock wall in the middle
    Rope rope = { wall.x + wall.w, wall.y, 140.0f, true }; // Latched to top-right corner

    while (1) {
        WPAD_ScanPads();
        u32 held = WPAD_ButtonsHeld(0);
        u32 down = WPAD_ButtonsDown(0);

        if (down & WPAD_BUTTON_HOME) break;

        if (down & WPAD_BUTTON_B) {
            player.x = 160.0f;
            player.y = 180.0f;
            player.vx = 2.5f;
            player.vy = 0.0f;
        }

        // Hold A to latch onto the wall's nearest top corner!
        if (down & WPAD_BUTTON_A) {
            if (player.x < wall.x + wall.w / 2.0f) {
                rope.x = wall.x;
                rope.y = wall.y;
            } else {
                rope.x = wall.x + wall.w;
                rope.y = wall.y;
            }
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

        // Check solid collision against the wall
        resolveWallCollision(&player, wall);

        // Screen bounds
        if (player.x < player.size / 2.0f) { player.x = player.size / 2.0f; player.vx *= -0.7f; }
        if (player.x > SCREEN_W - player.size / 2.0f) { player.x = SCREEN_W - player.size / 2.0f; player.vx *= -0.7f; }
        if (player.y > SCREEN_H - player.size / 2.0f) { player.y = SCREEN_H - player.size / 2.0f; player.vy *= -0.6f; }
        if (player.y < player.size / 2.0f) { player.y = player.size / 2.0f; player.vy *= -0.5f; }

        // Sunny sky & ocean
        GRRLIB_FillScreen(0x4AB3E8FF);
        GRRLIB_Rectangle(0, SCREEN_H - 40.0f, SCREEN_W, 40.0f, 0x1D6FA5FF, true);

        // Draw solid dock wall
        GRRLIB_Rectangle(wall.x, wall.y, wall.w, wall.h, 0x8B5A2BFF, true);
        GRRLIB_Rectangle(wall.x, wall.y, wall.w, 12.0f, 0xB8860BFF, true); // Top rim

        // Draw elastic fishing line
        if (rope.attached) {
            float dx = player.x - rope.x;
            float dy = player.y - rope.y;
            float dist = sqrtf(dx * dx + dy * dy);
            u32 lineColor = (dist > rope.rest_length + 30.0f) ? 0xFF5C8AFF : 0xFFFFFFFF;
            GRRLIB_Line(rope.x, rope.y, player.x, player.y, lineColor);
        }

        // Bobber anchor on the wall corner
        GRRLIB_Circle(rope.x, rope.y, 10.0f, 0xFFDD33FF, true);
        GRRLIB_Circle(rope.x, rope.y, 5.0f, 0xFF4444FF, true);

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
