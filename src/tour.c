/* tour.c: the scripted walks. See tour.h. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "common.h"
#include "world.h"
#include "body.h"
#include "game.h"
#include "tour.h"

#define MAX_STEPS 200

typedef struct {
    int ticks;
    char keys[12];
    int aim_x, aim_y;
} Step;

static Step steps[MAX_STEPS];
static int step_count, step, step_tick;

int tour_load(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[128];
    Step *s;

    if (f == 0)
        return 0;
    step_count = step = step_tick = 0;
    while (fgets(line, sizeof line, f) != 0 && step_count < MAX_STEPS) {
        s = &steps[step_count];
        if (line[0] == ';')
            continue;
        if (sscanf(line, "%d %11s %d %d", &s->ticks, s->keys, &s->aim_x, &s->aim_y) == 4)
            step_count++;
    }
    fclose(f);
    return step_count > 0;
}

/* Nothing solid between, checked every 4 px. */
static int in_sight(int x0, int y0, int dx, int dy)
{
    int n = MAX(ABS(dx), ABS(dy)) / 4, i;

    for (i = 1; i < n; i++)
        if (world_solid_px(x0 + dx * i / n, y0 + dy * i / n))
            return 0;
    return 1;
}

/* The nearest enemy on screen and in sight, as an aim from the player's shoulder; 0 if none. */
static int nearest_enemy(int *ax, int *ay)
{
    int i, dx, dy, d, best = -1;
    const Body *b;

    for (i = 1; i < MAX_BODIES; i++) {
        b = &bodies[i];
        if (!b->active || b->team == player->team)
            continue;
        dx = UNFIX(b->x) - UNFIX(player->x);
        dy = UNFIX(SHOULDER_Y(b)) - 2 - UNFIX(SHOULDER_Y(player));    /* the head: over desks */
        if (dx < -150 || dx > 150 || dy < -95 || dy > 95)
            continue;
        d = ABS(dx) + ABS(dy);
        if (!in_sight(UNFIX(player->x), UNFIX(SHOULDER_Y(player)), dx, dy))
            continue;
        if (best < 0 || d < best) {
            best = d;
            *ax = dx;
            *ay = dy;
        }
    }
    return best >= 0;
}

int tour_input(Input *in)
{
    const Step *s;
    const char *k;
    int first, ax, ay;

    memset(in, 0, sizeof *in);
    while (step < step_count && step_tick >= steps[step].ticks) {
        step++;
        step_tick = 0;
    }
    if (step >= step_count)
        return 0;
    s = &steps[step];
    first = step_tick == 0;
    step_tick++;
    for (k = s->keys; *k; k++) {
        switch (*k) {
        case 'L': in->left = 1; break;
        case 'R': in->right = 1; break;
        case 'J': in->jump = 1; in->jump_hit = first; break;
        case 'F': in->fire = 1; break;
        case 'S': in->shield = 1; break;
        case 'D': in->crouch = 1; break;
        default:
            if (*k >= '1' && *k <= '8' && first)
                in->weapon = *k - '0';
        }
    }
    ax = s->aim_x;
    ay = s->aim_y;
    if (strchr(s->keys, 'A') != 0 && !nearest_enemy(&ax, &ay) && strchr(s->keys, 'F') != 0)
        in->fire = 0;                           /* no one to shoot at: hold fire */
    in->have_mouse = 1;
    in->mouse_x = CLAMP(UNFIX(player->x) + ax - cam_x, 0, SCREEN_W - 1);
    in->mouse_y = CLAMP(UNFIX(SHOULDER_Y(player)) + ay - cam_y, 0, SCREEN_H - 1);
    return 1;
}
