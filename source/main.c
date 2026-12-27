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
#define MAX_ANCHORS     8

typedef struct {
    float x, y;
} Vec2;

typedef struct {
    float x, y;
    float vx, vy;
    float size;
} Player;

typedef struct {
    float x, y, w, h;
} Wall;

typedef struct {
    Vec2 anchors[MAX_ANCHORS]; // [0] is pufferfish anchor, rest are wrapped corners
    int count;
    float rest_length;
    bool attached;
} Rope;

// Draw the N64-style pufferfish with red headphones at (cx, cy)
static void drawPufferfishAnchor(float cx, float cy) {
    // 1. Spikes behind the body (warm gold/tan)
    GRRLIB_Circle(cx - 17, cy - 11, 4.0f, 0xD49B2AFF, true);
    GRRLIB_Circle(cx + 17, cy - 11, 4.0f, 0xD49B2AFF, true);
    GRRLIB_Circle(cx - 19, cy + 4,  4.0f, 0xD49B2AFF, true);
    GRRLIB_Circle(cx + 19, cy + 4,  4.0f, 0xD49B2AFF, true);
    GRRLIB_Circle(cx - 11, cy + 16, 4.0f, 0xD49B2AFF, true);
    GRRLIB_Circle(cx + 11, cy + 16, 4.0f, 0xD49B2AFF, true);
    GRRLIB_Circle(cx,      cy - 18, 4.0f, 0xD49B2AFF, true);

    // 2. Round pufferfish body + cream belly
    GRRLIB_Circle(cx, cy, 17.0f, 0xF5BE41FF, true);       // Golden yellow body
    GRRLIB_Circle(cx, cy + 6, 12.0f, 0xFFF3C4FF, true);   // Cream belly

    // 3. Cute happy closed eyes (dark arcs / tiny lines)
    GRRLIB_Line(cx - 8, cy - 2, cx - 5, cy - 5, 0x2B1E10FF);
    GRRLIB_Line(cx - 5, cy - 5, cx - 2, cy - 2, 0x2B1E10FF);
    GRRLIB_Line(cx + 2, cy - 2, cx + 5, cy - 5, 0x2B1E10FF);
    GRRLIB_Line(cx + 5, cy - 5, cx + 8, cy - 2, 0x2B1E10FF);

    // 4. Little smiling mouth
    GRRLIB_Rectangle(cx - 3, cy + 2, 6, 3, 0x8C3B2BFF, true);

    // 5. Red headphones (headband + ear cups)
    GRRLIB_Circle(cx, cy - 3, 19.0f, 0xE62E3DFF, false);
    GRRLIB_Circle(cx, cy - 4, 19.0f, 0xE62E3DFF, false);
    GRRLIB_Circle(cx, cy - 5, 19.0f, 0xE62E3DFF, false);
    // Cover bottom half of headband ring so it's just an arc over the top
    // Left & right chunky red ear cups
    GRRLIB_Rectangle(cx - 22, cy - 7, 7, 13, 0xE62E3DFF, true);
    GRRLIB_Rectangle(cx - 20, cy - 5, 3, 9,  0xFF6B75FF, true); // Highlight
    GRRLIB_Rectangle(cx + 15, cy - 7, 7, 13, 0xE62E3DFF, true);
    GRRLIB_Rectangle(cx + 17, cy - 5, 3, 9,  0xFF6B75FF, true); // Highlight
}

static bool segmentsIntersect(Vec2 a, Vec2 b, Vec2 c, Vec2 d) {
    float s1x = b.x - a.x, s1y = b.y - a.y;
    float s2x = d.x - c.x, s2y = d.y - c.y;
    float denom = (-s2x * s1y + s1x * s2y);
    if (fabsf(denom) < 0.0001f) return false;
    float s = (-s1y * (a.x - c.x) + s1x * (a.y - c.y)) / denom;
    float t = ( s2x * (a.y - c.y) - s2y * (a.x - c.x)) / denom;
    return (s >= 0.01f && s <= 0.99f && t >= 0.01f && t <= 0.99f);
}

static float dist2(Vec2 a, Vec2 b) {
    float dx = b.x - a.x;
    float dy = b.y - a.y;
    return sqrtf(dx * dx + dy * dy);
}

static void updateRopeWrap(Rope *rope, Player *p, Wall w) {
    if (!rope->attached || rope->count < 1) return;

    Vec2 pPos = { p->x, p->y };
    Vec2 topLeft  = { w.x, w.y };
    Vec2 topRight = { w.x + w.w, w.y };
    Vec2 botLeft  = { w.x, w.y + w.h };
    Vec2 botRight = { w.x + w.w, w.y + w.h };

    if (rope->count < MAX_ANCHORS) {
        Vec2 last = rope->anchors[rope->count - 1];
        Vec2 candidates[4] = { topLeft, topRight, botLeft, botRight };
        Vec2 edgeA[4] = { topLeft, topRight, botLeft, topLeft };
        Vec2 edgeB[4] = { botLeft, botRight, botRight, topRight };

        for (int i = 0; i < 4; i++) {
            if (dist2(last, candidates[i]) < 4.0f) continue;
            if (segmentsIntersect(last, pPos, edgeA[i], edgeB[i])) {
                rope->anchors[rope->count++] = candidates[i];
                break;
            }
        }
    }

    if (rope->count >= 2) {
        Vec2 prev = rope->anchors[rope->count - 2];
        bool blocked =
            segmentsIntersect(prev, pPos, topLeft, botLeft) ||
            segmentsIntersect(prev, pPos, topRight, botRight) ||
            segmentsIntersect(prev, pPos, topLeft, topRight) ||
            segmentsIntersect(prev, pPos, botLeft, botRight);
        if (!blocked) {
            rope->count--;
        }
    }
}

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

        if (minOverlap == overlapLeft)       { p->x = w.x - half;       p->vx *= -0.5f; }
        else if (minOverlap == overlapRight) { p->x = w.x + w.w + half; p->vx *= -0.5f; }
        else if (minOverlap == overlapTop)   { p->y = w.y - half;       p->vy *= -0.3f; }
        else                                 { p->y = w.y + w.h + half; p->vy *= -0.5f; }
    }
}

int main(void) {
    GRRLIB_Init();
    WPAD_Init();

    Player player = { 160.0f, 180.0f, 2.5f, 0.0f, 24.0f };
    Wall wall = { 290.0f, 180.0f, 60.0f, 200.0f };
    Rope rope;
    rope.anchors[0] = (Vec2){ wall.x + wall.w / 2.0f, 90.0f };
    rope.count = 1;
    rope.rest_length = 150.0f;
    rope.attached = true;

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
            rope.count = 1;
        }

        if (down & WPAD_BUTTON_A) {
            rope.anchors[0] = (Vec2){ wall.x + wall.w / 2.0f, 90.0f };
            rope.count = 1;
            float d = dist2(rope.anchors[0], (Vec2){ player.x, player.y });
            rope.rest_length = fmaxf(MIN_ROPE_LEN, fminf(d * 0.85f, MAX_ROPE_LEN));
            rope.attached = true;
        } else if (!(held & WPAD_BUTTON_A)) {
            rope.attached = false;
            rope.count = 1;
        }

        if (held & WPAD_BUTTON_UP)   rope.rest_length -= REEL_SPEED;
        if (held & WPAD_BUTTON_DOWN) rope.rest_length += REEL_SPEED;
        if (rope.rest_length < MIN_ROPE_LEN) rope.rest_length = MIN_ROPE_LEN;
        if (rope.rest_length > MAX_ROPE_LEN) rope.rest_length = MAX_ROPE_LEN;

        if (held & WPAD_BUTTON_LEFT)  player.vx -= PUMP_FORCE;
        if (held & WPAD_BUTTON_RIGHT) player.vx += PUMP_FORCE;

        player.vy += GRAVITY;

        updateRopeWrap(&rope, &player, wall);

        if (rope.attached) {
            float used_len = 0.0f;
            for (int i = 0; i < rope.count - 1; i++) {
                used_len += dist2(rope.anchors[i], rope.anchors[i + 1]);
            }
            float active_rest = fmaxf(20.0f, rope.rest_length - used_len);

            Vec2 pivot = rope.anchors[rope.count - 1];
            float dx = player.x - pivot.x;
            float dy = player.y - pivot.y;
            float dist = sqrtf(dx * dx + dy * dy);

            if (dist > active_rest && dist > 0.001f) {
                float stretch = dist - active_rest;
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

        resolveWallCollision(&player, wall);

        if (player.x < player.size / 2.0f) { player.x = player.size / 2.0f; player.vx *= -0.7f; }
        if (player.x > SCREEN_W - player.size / 2.0f) { player.x = SCREEN_W - player.size / 2.0f; player.vx *= -0.7f; }
        if (player.y > SCREEN_H - player.size / 2.0f) { player.y = SCREEN_H - player.size / 2.0f; player.vy *= -0.6f; }
        if (player.y < player.size / 2.0f) { player.y = player.size / 2.0f; player.vy *= -0.5f; }

        // Sunny sky & ocean
        GRRLIB_FillScreen(0x4AB3E8FF);
        GRRLIB_Rectangle(0, SCREEN_H - 40.0f, SCREEN_W, 40.0f, 0x1D6FA5FF, true);

        // Draw solid dock wall
        GRRLIB_Rectangle(wall.x, wall.y, wall.w, wall.h, 0x8B5A2BFF, true);
        GRRLIB_Rectangle(wall.x, wall.y, wall.w, 12.0f, 0xB8860BFF, true);

        // Draw all wrapped rope segments
        if (rope.attached) {
            for (int i = 0; i < rope.count - 1; i++) {
                GRRLIB_Line(rope.anchors[i].x, rope.anchors[i].y,
                            rope.anchors[i + 1].x, rope.anchors[i + 1].y, 0xFFFFFFFF);
            }
            Vec2 pivot = rope.anchors[rope.count - 1];
            float d = dist2(pivot, (Vec2){ player.x, player.y });
            u32 lineColor = (d > 100.0f) ? 0xFF5C8AFF : 0xFFFFFFFF;
            GRRLIB_Line(pivot.x, pivot.y, player.x, player.y, lineColor);

            for (int i = 1; i < rope.count; i++) {
                GRRLIB_Circle(rope.anchors[i].x, rope.anchors[i].y, 4.0f, 0xFFFF00FF, true);
            }
        }

        // Draw the Pufferfish with red headphones instead of the old bobber!
        drawPufferfishAnchor(rope.anchors[0].x, rope.anchors[0].y);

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
