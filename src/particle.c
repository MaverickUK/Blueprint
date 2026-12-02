/* particle.c: the particle pool. Kept packed (a removed particle's slot gets the last one)
 * so updating and drawing are a plain loop over the live ones. */
#include "common.h"
#include "gfx.h"
#include "drawroute.h"
#include "world.h"
#include "settings.h"
#include "particle.h"
#include "effect_rng.h"
#include "screen.h"

typedef struct {
    int x, y, vx, vy;           /* fixed point */
    short life;
    unsigned char type, colour;
    unsigned char resting;      /* stuck or settled: no physics until it dies */
    unsigned char odd;          /* every other one spawned: not drawn with half particles */
} Particle;

/* How each type moves. gravity in fixed px/tick/tick (negative rises); drag multiplies the
 * velocity by drag/256 each tick; bounce is the speed kept off a wall, out of 256, or
 * -1 to stop dead; smoke the percent chance a wall hit turns it to smoke. */
typedef struct { int gravity, drag, bounce, smoke; unsigned char colour; } PType;
static const PType ptypes[P_TYPES] = {
    /* P_SPARK  */ { 20, 252, 150, 35, C_YELLOW},
    /* P_BLOOD  */ { 30, 254,  60,  0, C_LRED},
    /* P_DEBRIS */ { 34, 254,  90,  0, C_WHITE},
    /* P_SMOKE  */ { -3, 240,  -1,  0, C_LCYAN},
    /* P_FIRE   */ { -7, 236,  -1,  0, C_YELLOW},
    /* P_SHELL  */ { 30, 254, 120,  0, C_YELLOW},
    /* P_CHUNK  */ { 34, 254, 100,  0, C_WHITE},
};

static Particle parts[MAX_PARTICLES + 1];    /* and room for the end mark draw_particles wants */
static int count;

/* Four drag coefficients are shared by the seven particle types. Build signed
 * tables once, using the same C integer division as the original integrator.
 * The fallback covers velocities outside the common spawn/acceleration range. */
#define DRAG_LIMIT 2048
static short drag_values[P_TYPES][2 * DRAG_LIMIT];
static const short *drag_for[P_TYPES];
/* For planes.asm's update_particles: each type's gravity, its drag table, and how far its
 * gravity alone moves it in a tick from rest (for smoke and fire stopped in a wall). */
int particle_gravity[P_TYPES];
const short *particle_drag[P_TYPES];
int particle_step[P_TYPES];
static void prepare_drag(void)
{
    int type, previous, speed;
    for (type = 0; type < P_TYPES; type++) {
        for (previous = 0; previous < type; previous++)
            if (ptypes[previous].drag == ptypes[type].drag)
                break;
        if (previous < type) {
            drag_for[type] = drag_for[previous];
        } else {
            for (speed = -DRAG_LIMIT; speed < DRAG_LIMIT; speed++)
                drag_values[type][speed + DRAG_LIMIT] = (short)(speed * ptypes[type].drag / 256);
            drag_for[type] = drag_values[type] + DRAG_LIMIT;
        }
    }
    for (type = 0; type < P_TYPES; type++) {
        particle_gravity[type] = ptypes[type].gravity;
        particle_drag[type] = drag_for[type];
        particle_step[type] = drag_for[type][ptypes[type].gravity];
    }
}
void particles_clear(void)
{
    if (!drag_for[0])
        prepare_drag();
    count = 0;
}

int particle_count(void)
{
    return count;
}

static unsigned spawned;         /* drawing only: see odd */

void particle_spawn(int type, int x, int y, int vx, int vy, int life, int colour)
{
    Particle *p;

    if (count < MAX_PARTICLES)
        p = &parts[count++];
    else
        p = &parts[rnd(MAX_PARTICLES)];     /* full: something old makes way */
    p->x = x;
    p->y = y;
    p->vx = CLAMP(vx, -FIX(7), FIX(7));     /* slower than a tile a tick: none go through walls */
    p->vy = CLAMP(vy, -FIX(7), FIX(7));
    p->life = (short)life;
    p->type = (unsigned char)type;
    p->colour = (unsigned char)(colour ? colour : ptypes[type].colour);
    p->resting = 0;
    p->odd = (unsigned char)(spawned++ & 1);
}

static void become_smoke(Particle *p)
{
    p->type = P_SMOKE;
    p->vx /= 4;
    p->vy = -rnd(64);
    p->life = (short)(20 + rnd(30));
    p->resting = 0;
}

/* Tile (tx, ty) is in the way along one axis: v is that axis's velocity, w the other's. */
static void hit_wall(Particle *p, int *v, int *w, int tx, int ty)
{
    const PType *t = &ptypes[p->type];

    if (p->type == P_FIRE && EFFECT_RND(4) == 0)
        world_ignite(tx, ty);
    if (t->bounce < 0) {
        *v = 0;
        return;
    }
    if (t->smoke > 0 && rnd(100) < t->smoke) {
        become_smoke(p);
        return;
    }
    if (p->type == P_BLOOD && rnd(2) == 0) {    /* blood mostly sticks where it lands */
        p->resting = 1;
        return;
    }
    *v = -*v * t->bounce / 256;
    *w = *w * 200 / 256;                        /* friction along the wall */
    if (ABS(*v) < 40 && ABS(*w) < 24)
        p->resting = 1;                         /* settled */
}

/* A zero-speed fire or smoke particle only accelerates vertically. If both
 * axis tests still hit its starting solid tile, neither coordinate can move.
 * Query the live solidity grid every tick so a newly broken wall releases it. */
#if defined(__WATCOMC__) && defined(__386__) && FIX_SHIFT == 8 && PARTICLE_ROW == 256 && MAX_MAP_H == 64
static int stopped_cell(int x,int y,int step);
#pragma aux stopped_cell = \
    "lea ecx,[edx+ecx]" "xor ecx,edx" "cmp ecx,2048" "jae outside" \
    "sar eax,11" "cmp eax,256" "jae outside" \
    "sar edx,11" "cmp edx,64" "jae outside" \
    "shl edx,8" "add eax,edx" "cmp byte ptr particle_solid[eax],0" "jne done" \
    "outside:" "mov eax,-1" "done:" \
    parm [eax] [edx] [ecx] value [eax] modify [ecx edx];
#else
static int stopped_cell(int x,int y,int step)
{
    int tx=x>>(FIX_SHIFT+3), ty=y>>(FIX_SHIFT+3);
    if (((y+step)>>(FIX_SHIFT+3))!=ty || (unsigned)tx>=PARTICLE_ROW ||
            (unsigned)ty>=MAX_MAP_H || !particle_solid[ty][tx]) return -1;
    return ty*PARTICLE_ROW+tx;
}
#endif

/* Hitting the same solid tile on both axes consumes two ignition rolls.
 * Ignition only sets a cold tile alight. When it cannot change the tile,
 * compose the two unsigned generator steps without evaluating either roll. */
static void trapped_fire(int tx,int ty);
void particle_trapped_fire(int tx,int ty)       /* for planes.asm's update_particles */
{
    trapped_fire(tx,ty);
}
static void trapped_fire(int tx,int ty)
{
    if (tx>0 && ty>0 && tx<world_w-1 && ty<world_h-1) {
        const Cell *cell=&world[ty][tx];
        if (!cell->fire && (materials[cell->mat].flags & MF_BURNS)) {
            int first=EFFECT_RND(4);
            int second=EFFECT_RND(4);
            if (!first || !second || cell->gas>=GAS_IGNITE) world_ignite(tx,ty);
            return;
        }
    }
    rnd_state=rnd_state*(EFFECT_MULT*EFFECT_MULT)+EFFECT_ADD*(EFFECT_MULT+1u);
}

static void update_one(Particle *p)
{
    const PType *t = &ptypes[p->type];
    const short *drag = drag_for[p->type];
    int vx = p->vx, vy = p->vy + t->gravity;
    int nx, ny, tx, ty, next_ty, px, py;

    if (!(p->vx | p->vy) && (p->type==P_SMOKE || p->type==P_FIRE)) {
        int cell=stopped_cell(p->x,p->y,drag[t->gravity]);
        if (cell>=0) {
            if (p->type==P_FIRE) trapped_fire(cell%PARTICLE_ROW,cell/PARTICLE_ROW);
            return;
        }
    }

    if ((unsigned)(vx + DRAG_LIMIT) < 2 * DRAG_LIMIT &&
        (unsigned)(vy + DRAG_LIMIT) < 2 * DRAG_LIMIT) {
        p->vx = drag[vx];
        p->vy = drag[vy];
    } else {
        p->vx = vx * t->drag / 256;
        p->vy = vy * t->drag / 256;
    }

    nx = p->x + p->vx;
    tx = nx >> (FIX_SHIFT + 3);
    ty = p->y >> (FIX_SHIFT + 3);
    if ((unsigned)tx < PARTICLE_ROW && (unsigned)ty < MAX_MAP_H && !particle_solid[ty][tx]) {
        p->x = nx;
        ny = p->y + p->vy;
        next_ty = ny >> (FIX_SHIFT + 3);
        /* Both axis tests land on the same open tile when Y stays in this row. */
        if (ty == next_ty || ((unsigned)next_ty < MAX_MAP_H && !particle_solid[next_ty][tx]))
            p->y = ny;
        else
            hit_wall(p, &p->vy, &p->vx, tx, next_ty);
    } else {
        if ((p->type==P_SMOKE || p->type==P_FIRE) &&
                tx==(p->x>>(FIX_SHIFT+3)) && ty==((p->y+p->vy)>>(FIX_SHIFT+3))) {
            p->vx=p->vy=0;
            if(p->type==P_FIRE) trapped_fire(tx,ty);
            return;
        }
        hit_wall(p, &p->vx, &p->vy, tx, ty);
        /* A collision may change type and either velocity. */
        ny = p->y + p->vy;
        tx = p->x >> (FIX_SHIFT + 3);
        next_ty = ny >> (FIX_SHIFT + 3);
        if ((unsigned)tx >= PARTICLE_ROW || (unsigned)next_ty >= MAX_MAP_H || particle_solid[next_ty][tx])
            hit_wall(p, &p->vy, &p->vx, tx, next_ty);
        else
            p->y = ny;
    }

    if (p->type == P_FIRE) {                    /* fire lights the gas it passes through */
        px = UNFIX(p->x) >> 3;
        py = UNFIX(p->y) >> 3;
        if (px > 0 && py > 0 && px < world_w && py < world_h
                && world[py][px].gas >= GAS_IGNITE)
            world_ignite(px, py);
    }
}

#if defined(__WATCOMC__) && defined(__386__) && FIX_SHIFT == 8 && PARTICLE_ROW == 256 && MAX_MAP_H == 64
/* planes.asm: it moves the particles that take nothing but arithmetic, and returns the
 * first one that takes more, with *left 0 if it's dying (or the end mark) and untouched,
 * 1 if its life is already counted down and update_one should move it. */
extern Particle *update_particles(Particle *first, int *left);
#pragma aux update_particles "*" parm [esi] [ebx] value [eax] modify [eax ebx ecx edx esi edi];

void particles_update(void)
{
    Particle *p = parts;
    int counted;

    for (;;) {
        parts[count].life = 1;                  /* the end mark: the loop stops at it */
        p = update_particles(p, &counted);
        if (counted) {                          /* into a wall, or very fast */
            update_one(p++);
            continue;
        }
        if (p == parts + count)
            break;
        /* Dying: as below. */
        if (--p->life <= 0) {
            if (p->type == P_FIRE && rnd(2) == 0) {
                become_smoke(p);
            } else {
                *p = parts[--count];            /* this slot gets the last; look at it again */
                continue;
            }
        }
        if (!p->resting)
            update_one(p);
        else if ((p->life & 7) == 0 && !WORLD_SOLID_PX(UNFIX(p->x), UNFIX(p->y) + 1)
                 && p->type != P_BLOOD)
            p->resting = 0;                     /* the floor went: fall again */
        p++;
    }
}
#else
void particles_update(void)
{
    int i = 0;
    Particle *p;

    while (i < count) {
        p = &parts[i];
        if (--p->life <= 0) {
            if (p->type == P_FIRE && rnd(2) == 0) {
                become_smoke(p);
            } else {
                *p = parts[--count];            /* this slot gets the last; look at it again */
                continue;
            }
        }
        if (!p->resting)
            update_one(p);
        else if ((p->life & 7) == 0 && !WORLD_SOLID_PX(UNFIX(p->x), UNFIX(p->y) + 1)
                 && p->type != P_BLOOD)
            p->resting = 0;                     /* the floor went: fall again */
        i++;
    }
}
#endif

/* A pixel at (x, y), known to be on the screen: written, and its cell marked, as gfx_pixel
 * would, without its call and its clipping. There are hundreds of particles a frame. */
#define PUT(x, y, c) (direct_drawing ? live_pixel(x,y,c) : (void)(gfx_fb[(y) * SCREEN_W + (x)] = (unsigned char)(c), SCREEN_MARK(x, y)))

/* Fuse each particle's small footprint into one to four plane-word merges. The
 * bounds cover eight scanlines per band. They only schedule restoration/comparison. */
#if defined(__WATCOMC__) && defined(__386__) && STRIDE == 42 && SCREEN_W == 320 && SCREEN_H == 200
/* Interior sprites have eight alignments in a four-plane word. The kernels
 * below carry their pixel masks as immediates and combine each touched word
 * once. Edge pixels and uncommon large chunks use the clipped C path. */
/* planes.asm's draw_particles does the loop: it knows this file's Particle, the tables
 * below, and what each type looks like (the stamps in its table, in the order smoke new
 * and old, fire new and old, a red point, a point, a pair and a square of the particle's
 * colour). stamp_marks is the damage a stamp does, by how far it reaches sideways (0, 1 to
 * the right, 1 both ways) and its column; particle_rows the plane words of lines 1 to 198. */
RowDamage stamp_marks[3][328];
PlaneWord *particle_rows[198];
typedef struct { int camx8, shift1, camy1, flicker, half; } ParticleView;
extern const Particle *draw_particles(const Particle *first, const ParticleView *view);
#pragma aux draw_particles "*" parm [esi] [ebx] value [eax] modify [eax ebx ecx edx esi edi];
static void init_stamp_marks(void)
{
    int i;
    if (stamp_marks[0][0]) return;
    for(i=0;i<328;i++) {
        unsigned short m=(unsigned short)(1u<<(i>>5));
        stamp_marks[0][i]=m;
        stamp_marks[1][i]=m | (1u<<((i+1)>>5));
        stamp_marks[2][i]=stamp_marks[1][i] | (1u<<(MAX(0,i-1)>>5));
    }
    for(i=0;i<198;i++) particle_rows[i]=canvas[i+1];
}
#endif

/* One particle into the plane words, wherever it is: clipped at the screen's edges. */
static void planar_particle(const Particle *p,int camx,int camy,int frame)
{
    static const unsigned bit[8]={0x80808080U,0x40404040U,0x20202020U,0x10101010U,0x08080808U,0x04040404U,0x02020202U,0x01010101U};
    extern PlaneWord live_colors[16];
    int x,y,byte,sub,lo,hi,first_y,last_y,shift=camx&7;
    RowDamage damage;
    unsigned c,m,pair,side;
    PlaneWord *d;
    {
        if(settings.half_particles && p->odd)return;
        x=UNFIX(p->x)-camx;y=UNFIX(p->y)-camy;
        if((unsigned)x>=320 || (unsigned)y>=200)return;
        byte=(x+shift)>>3;sub=(x+shift)&7;m=bit[sub];d=canvas[y]+byte;
        lo=hi=byte;first_y=last_y=y;
        c=live_colors[p->colour];
        switch(p->type){
        case P_SMOKE:
            c=live_colors[p->life>25?C_LCYAN:C_LBLUE];pair=0;
            if(x>0){
                if(sub)pair|=bit[sub-1];
                else{lo=byte-1;side=bit[7];d[-1]=(d[-1]&~side)|(c&side);}
            }
            if(x<319){
                if(sub<7)pair|=bit[sub+1];
                else{hi=byte+1;side=bit[0];d[1]=(d[1]&~side)|(c&side);}
            }
            *d=(*d&~pair)|(c&pair);
            if(y>0){d[-STRIDE]=(d[-STRIDE]&~m)|(c&m);first_y=y-1;}
            if(y<199){d[STRIDE]=(d[STRIDE]&~m)|(c&m);last_y=y+1;}
            break;
        case P_CHUNK:
            if(p->life>=30 || !(frame&2))live_box(x-1,y-3,4,4,p->colour);
            return;
        case P_DEBRIS: case P_SHELL:
            if(p->type==P_DEBRIS && p->life<30 && (frame&2))return;
            pair=m;side=0;
            if(x<319){
                if(sub<7)pair|=bit[sub+1];
                else{side=bit[0];hi++;}
            }
            *d=(*d&~pair)|(c&pair);
            if(side)d[1]=(d[1]&~side)|(c&side);
            if(p->type==P_DEBRIS && y<199){
                d[STRIDE]=(d[STRIDE]&~pair)|(c&pair);
                if(side)d[STRIDE+1]=(d[STRIDE+1]&~side)|(c&side);
                last_y=y+1;
            }
            break;
        case P_FIRE:
            c=live_colors[p->life>14?C_YELLOW:C_LRED];
            if(p->life>10 && y){d[-STRIDE]=(d[-STRIDE]&~m)|(c&m);first_y=y-1;}
            *d=(*d&~m)|(c&m);break;
        default:
            if(p->type==P_SPARK && p->life<=8)c=live_colors[C_LRED];
            *d=(*d&~m)|(c&m);break;
        }
        damage=DAMAGE_RANGE(lo,hi+1);
        live_dirty[y] |= damage;
        if (first_y!=y) live_dirty[first_y] |= damage;
        if (last_y!=y) live_dirty[last_y] |= damage;
    }
}

static void planar_particles(int camx,int camy,int frame)
{
    const Particle *p,*end=parts+count;
#if defined(__WATCOMC__) && defined(__386__) && STRIDE == 42 && SCREEN_W == 320 && SCREEN_H == 200
    ParticleView view;

    init_stamp_marks();
    view.camx8=camx-(camx&7);
    view.shift1=(camx&7)+1;
    view.camy1=camy+1;
    view.flicker=frame&2;
    view.half=settings.half_particles;
    parts[count].type=P_TYPES;                  /* the end mark */
    parts[count].odd=0;
    for(p=parts;;p++){
        p=draw_particles(p,&view);              /* all it can; then the one it left */
        if(p==end)break;
        planar_particle(p,camx,camy,frame);
    }
#else
    for(p=parts;p<end;p++)planar_particle(p,camx,camy,frame);
#endif
}


void particles_draw(int camx, int camy, int frame)
{
    int i, sx, sy, c, inside, half = settings.half_particles;
    const Particle *p;

    if(direct_drawing){planar_particles(camx,camy,frame);return;}
    for (i = 0; i < count; i++) {
        p = &parts[i];
        if (p->odd && half)
            continue;
        sx = UNFIX(p->x) - camx;
        sy = UNFIX(p->y) - camy;
        if ((unsigned)sx >= SCREEN_W || (unsigned)sy >= SCREEN_H)
            continue;
        inside = sx >= 1 && sy >= 1 && sx < SCREEN_W - 1 && sy < SCREEN_H - 1;  /* and round it */
        switch (p->type) {
        case P_SMOKE:                           /* a little cross, like a plotted point */
            c = p->life > 25 ? C_LCYAN : C_LBLUE;
            if (inside) {
                PUT(sx - 1, sy, c);
                PUT(sx + 1, sy, c);
                PUT(sx, sy - 1, c);
                PUT(sx, sy + 1, c);
                break;
            }
            gfx_pixel(sx - 1, sy, c);
            gfx_pixel(sx + 1, sy, c);
            gfx_pixel(sx, sy - 1, c);
            gfx_pixel(sx, sy + 1, c);
            break;
        case P_FIRE:
            c = p->life > 14 ? C_YELLOW : C_LRED;
            PUT(sx, sy, c);
            if (p->life > 10 && sy >= 1)        /* gfx_pixel would draw nothing above the top */
                PUT(sx, sy - 1, c);
            break;
        case P_DEBRIS:
            if (p->life < 30 && (frame & 2))
                break;                          /* flickers out */
            gfx_rect(sx, sy, 2, 2, p->colour);
            break;
        case P_CHUNK:                           /* drawn sitting on its point */
            if (p->life < 30 && (frame & 2))
                break;
            gfx_box(sx - 1, sy - 3, 4, 4, p->colour);
            break;
        case P_SHELL:
            gfx_rect(sx, sy, 2, 1, p->colour);
            break;
        case P_SPARK:
            PUT(sx, sy, p->life > 8 ? p->colour : C_LRED);
            break;
        default:
            PUT(sx, sy, p->colour);
            break;
        }
    }
}

extern unsigned long logic_crc(const void *,unsigned);
unsigned long logic_particle_snapshot(void)
{
    return logic_crc(parts,count*sizeof parts[0]);
}
