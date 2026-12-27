#include <libdragon.h>
#include <GL/gl.h>
#include <GL/glu.h>
#include <GL/gl_integration.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define SCREEN_W 320
#define SCREEN_H 240
#define PI_F     3.14159265f

typedef enum {
    STATE_TITLE = 0,
    STATE_PLAY  = 1,
    STATE_DANCE = 2,
    STATE_WIN   = 3
} GameState;

typedef struct {
    float x, y, z;
    float w, h, d;
    bool  active;
    float cooldown;
} CrtObj;

/* Global state */
static GameState g_state = STATE_TITLE;
static int   g_level = 1;
static float g_time  = 0.0f;
static float g_dance_timer = 0.0f;

/* Selena (Player Cat) */
static float cat_x = 0.0f, cat_y = 0.0f, cat_z = 0.0f;
static float cat_vy = 0.0f;
static float cat_yaw = 0.0f;
static bool  cat_grounded = true;
static float cat_meow_ring = 0.0f;
static float cat_boost = 0.0f;

/* BLUE (Boss Dog) */
static float blue_x = 0.0f, blue_y = 0.0f, blue_z = -10.0f;
static float blue_yaw = 0.0f;
static int   blue_hp = 3;
static int   blue_max_hp = 3;
static float blue_stun = 0.0f;
static float blue_bark_cd = 1.5f;

/* Blonde Lady Goal */
static float lady_x = 0.0f, lady_z = -36.0f;

/* CRT TVs per level */
#define MAX_CRTS 8
static CrtObj g_crts[MAX_CRTS];
static int    g_num_crts = 0;
static int    g_puzzle_crt = 0;

/* Assets */
static sprite_t *spr_crt  = NULL;
static sprite_t *spr_logo = NULL;
static GLuint    tex_crt  = 0;

static wav64_t mus_lvl1, mus_lvl2, mus_lvl3;
static wav64_t sfx_jump, sfx_meow, sfx_bark, sfx_zap;
static int     cur_music = 0;

/* ---------------- Audio Helpers ---------------- */

static void play_level_music(int lvl) {
    if (cur_music == lvl) return;
    mixer_ch_stop(0);
    cur_music = lvl;
    if (lvl == 1)      wav64_play(&mus_lvl1, 0);
    else if (lvl == 2) wav64_play(&mus_lvl2, 0);
    else if (lvl == 3) wav64_play(&mus_lvl3, 0);
}

static void pump_audio(void) {
    if (audio_can_write()) {
        short *buf = audio_write_begin();
        mixer_poll(buf, audio_get_buffer_length());
        audio_write_end();
    }
}

/* ---------------- Level Setup ---------------- */

static void start_level(int lvl) {
    g_level = lvl;
    g_state = STATE_PLAY;
    cat_x = 0.0f; cat_y = 0.0f; cat_z = 6.0f;
    cat_vy = 0.0f; cat_yaw = 180.0f;
    cat_grounded = true;
    cat_meow_ring = 0.0f;
    cat_boost = 0.0f;
    blue_stun = 0.0f;
    blue_bark_cd = 1.2f;

    memset(g_crts, 0, sizeof(g_crts));

    if (lvl == 1) {
        /* Level 1: Platforming over CRT TVs + Meow at CRTs to zap BLUE (3 HP) */
        blue_max_hp = 3; blue_hp = 3;
        blue_x = 0.0f; blue_y = 0.0f; blue_z = -14.0f;
        lady_x = 0.0f; lady_z = -34.0f;
        g_num_crts = 5;
        CrtObj l1[5] = {
            { -2.2f, 0.9f, -2.0f,  1.8f, 1.8f, 1.6f, true, 0.0f },
            {  2.2f, 0.9f, -8.0f,  1.8f, 1.8f, 1.6f, true, 0.0f },
            { -2.0f, 1.1f, -15.0f, 2.0f, 2.2f, 1.8f, true, 0.0f },
            {  2.0f, 1.1f, -22.0f, 2.0f, 2.2f, 1.8f, true, 0.0f },
            {  0.0f, 1.0f, -28.0f, 2.4f, 2.0f, 1.8f, true, 0.0f }
        };
        memcpy(g_crts, l1, sizeof(l1));
    } else if (lvl == 2) {
        /* Level 2: Skateboard + Sunglasses Arena Puzzle/Fight (4 HP) */
        blue_max_hp = 4; blue_hp = 4;
        blue_x = 0.0f; blue_y = 0.0f; blue_z = -6.0f;
        lady_x = 0.0f; lady_z = -20.0f;
        g_num_crts = 4;
        g_puzzle_crt = 0;
        CrtObj l2[4] = {
            { -7.5f, 1.0f, -1.0f,  2.0f, 2.0f, 1.8f, true,  0.0f },
            {  7.5f, 1.0f, -1.0f,  2.0f, 2.0f, 1.8f, false, 0.0f },
            { -7.5f, 1.0f, -13.0f, 2.0f, 2.0f, 1.8f, false, 0.0f },
            {  7.5f, 1.0f, -13.0f, 2.0f, 2.0f, 1.8f, false, 0.0f }
        };
        memcpy(g_crts, l2, sizeof(l2));
    } else {
        /* Level 3: Disco Race vs BLUE (5 HP stamina bar) */
        blue_max_hp = 5; blue_hp = 5;
        blue_x = 2.6f; blue_y = 0.0f; blue_z = 4.0f;
        lady_x = 0.0f; lady_z = -72.0f;
        g_num_crts = 7;
        for (int i = 0; i < 7; i++) {
            g_crts[i].x = (i % 2 == 0) ? -2.2f : 2.2f;
            g_crts[i].y = 0.9f;
            g_crts[i].z = -6.0f - i * 9.0f;
            g_crts[i].w = 2.0f; g_crts[i].h = 1.8f; g_crts[i].d = 1.6f;
            g_crts[i].active = true;
            g_crts[i].cooldown = 0.0f;
        }
    }
    play_level_music(lvl);
}

/* ---------------- 3D Drawing Primitives ---------------- */

static void draw_box_colored(float sx, float sy, float sz, float r, float g, float b) {
    float hx = sx * 0.5f, hy = sy * 0.5f, hz = sz * 0.5f;
    glBegin(GL_QUADS);
    /* Front (+Z) */
    glColor3f(r, g, b);
    glVertex3f(-hx, -hy,  hz); glVertex3f( hx, -hy,  hz);
    glVertex3f( hx,  hy,  hz); glVertex3f(-hx,  hy,  hz);
    /* Back (-Z) */
    glColor3f(r * 0.75f, g * 0.75f, b * 0.75f);
    glVertex3f( hx, -hy, -hz); glVertex3f(-hx, -hy, -hz);
    glVertex3f(-hx,  hy, -hz); glVertex3f( hx,  hy, -hz);
    /* Top (+Y) */
    glColor3f(r * 1.0f, g * 1.0f, b * 1.0f);
    glVertex3f(-hx,  hy,  hz); glVertex3f( hx,  hy,  hz);
    glVertex3f( hx,  hy, -hz); glVertex3f(-hx,  hy, -hz);
    /* Bottom (-Y) */
    glColor3f(r * 0.5f, g * 0.5f, b * 0.5f);
    glVertex3f(-hx, -hy, -hz); glVertex3f( hx, -hy, -hz);
    glVertex3f( hx, -hy,  hz); glVertex3f(-hx, -hy,  hz);
    /* Left (-X) */
    glColor3f(r * 0.68f, g * 0.68f, b * 0.68f);
    glVertex3f(-hx, -hy, -hz); glVertex3f(-hx, -hy,  hz);
    glVertex3f(-hx,  hy,  hz); glVertex3f(-hx,  hy, -hz);
    /* Right (+X) */
    glColor3f(r * 0.85f, g * 0.85f, b * 0.85f);
    glVertex3f( hx, -hy,  hz); glVertex3f( hx, -hy, -hz);
    glVertex3f( hx,  hy, -hz); glVertex3f( hx,  hy,  hz);
    glEnd();
}

static void draw_crt_tv(const CrtObj *tv) {
    glPushMatrix();
    glTranslatef(tv->x, tv->y, tv->z);

    /* Main dark gray plastic shell */
    float glow = (tv->active && tv->cooldown <= 0.0f) ? (0.85f + 0.15f * sinf(g_time * 8.0f)) : 0.45f;
    draw_box_colored(tv->w, tv->h, tv->d, 0.32f, 0.34f, 0.40f);

    /* Rear cathode tube bulge */
    glPushMatrix();
    glTranslatef(0.0f, 0.0f, -tv->d * 0.62f);
    draw_box_colored(tv->w * 0.58f, tv->h * 0.58f, tv->d * 0.45f, 0.22f, 0.24f, 0.28f);
    glPopMatrix();

    /* Textured CRT Glass Front (+Z) */
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, tex_crt);
    float hx = tv->w * 0.46f, hy = tv->h * 0.46f, fz = tv->d * 0.51f;
    glBegin(GL_QUADS);
    if (tv->active && tv->cooldown <= 0.0f) glColor3f(glow, 1.0f, glow);
    else                                    glColor3f(0.45f, 0.45f, 0.55f);
    glTexCoord2f(0.0f, 1.0f); glVertex3f(-hx, -hy, fz);
    glTexCoord2f(1.0f, 1.0f); glVertex3f( hx, -hy, fz);
    glTexCoord2f(1.0f, 0.0f); glVertex3f( hx,  hy, fz);
    glTexCoord2f(0.0f, 0.0f); glVertex3f(-hx,  hy, fz);
    glEnd();
    glDisable(GL_TEXTURE_2D);

    /* Beacon ring above active puzzle/booster CRT */
    if (tv->active && tv->cooldown <= 0.0f && (g_level == 2 || g_level == 3)) {
        glPushMatrix();
        glTranslatef(0.0f, tv->h * 0.75f + sinf(g_time * 7.0f) * 0.25f, 0.0f);
        glRotatef(g_time * 120.0f, 0.0f, 1.0f, 0.0f);
        draw_box_colored(0.55f, 0.55f, 0.55f, 1.0f, 0.92f, 0.15f);
        glPopMatrix();
    }

    glPopMatrix();
}

static void draw_selena(float x, float y, float z, float yaw, bool skateboard, bool sunglasses) {
    glPushMatrix();
    glTranslatef(x, y, z);
    glRotatef(yaw, 0.0f, 1.0f, 0.0f);

    if (skateboard) {
        /* 3D Skateboard Deck + 4 Wheels */
        glPushMatrix();
        glTranslatef(0.0f, 0.22f, 0.0f);
        draw_box_colored(0.95f, 0.12f, 2.2f, 0.95f, 0.22f, 0.45f);
        glPopMatrix();
        float wx[2] = {-0.38f, 0.38f}, wz[2] = {-0.72f, 0.72f};
        for (int i = 0; i < 2; i++) {
            for (int j = 0; j < 2; j++) {
                glPushMatrix();
                glTranslatef(wx[i], 0.10f, wz[j]);
                draw_box_colored(0.16f, 0.20f, 0.20f, 0.95f, 0.90f, 0.20f);
                glPopMatrix();
            }
        }
        glTranslatef(0.0f, 0.28f, 0.0f);
    }

    /* Body */
    glPushMatrix();
    glTranslatef(0.0f, 0.65f, 0.0f);
    draw_box_colored(0.85f, 0.65f, 1.35f, 0.95f, 0.68f, 0.36f);
    glPopMatrix();

    /* Head */
    glPushMatrix();
    glTranslatef(0.0f, 1.15f, 0.68f);
    draw_box_colored(0.72f, 0.62f, 0.66f, 0.98f, 0.75f, 0.44f);
    /* Ears */
    glPushMatrix(); glTranslatef(-0.24f, 0.42f, 0.0f); draw_box_colored(0.18f, 0.28f, 0.16f, 0.85f, 0.52f, 0.28f); glPopMatrix();
    glPushMatrix(); glTranslatef( 0.24f, 0.42f, 0.0f); draw_box_colored(0.18f, 0.28f, 0.16f, 0.85f, 0.52f, 0.28f); glPopMatrix();
    if (sunglasses) {
        /* Cool dark shades for Level 2 skateboarding! */
        glPushMatrix(); glTranslatef(-0.17f, 0.06f, 0.35f); draw_box_colored(0.26f, 0.16f, 0.08f, 0.08f, 0.08f, 0.12f); glPopMatrix();
        glPushMatrix(); glTranslatef( 0.17f, 0.06f, 0.35f); draw_box_colored(0.26f, 0.16f, 0.08f, 0.08f, 0.08f, 0.12f); glPopMatrix();
        glPushMatrix(); glTranslatef( 0.00f, 0.08f, 0.35f); draw_box_colored(0.14f, 0.06f, 0.08f, 0.90f, 0.90f, 0.95f); glPopMatrix();
    }
    glPopMatrix();

    /* Wagging Tail */
    glPushMatrix();
    glTranslatef(sinf(g_time * 6.0f) * 0.18f, 1.05f, -0.78f);
    draw_box_colored(0.18f, 0.75f, 0.18f, 0.88f, 0.58f, 0.28f);
    glPopMatrix();

    /* 4 Legs */
    float lx[2] = {-0.26f, 0.26f}, lz[2] = {0.42f, -0.42f};
    for (int i = 0; i < 2; i++) {
        for (int j = 0; j < 2; j++) {
            glPushMatrix();
            glTranslatef(lx[i], 0.22f, lz[j]);
            draw_box_colored(0.22f, 0.44f, 0.22f, 0.90f, 0.62f, 0.32f);
            glPopMatrix();
        }
    }
    glPopMatrix();

    /* Sonic Meow Wave Ring */
    if (cat_meow_ring > 0.0f) {
        float rad = (1.0f - cat_meow_ring) * 5.2f + 0.8f;
        glPushMatrix();
        glTranslatef(x, y + 0.9f, z);
        glBegin(GL_LINE_LOOP);
        glColor3f(0.35f, 1.0f, 0.95f);
        for (int i = 0; i < 16; i++) {
            float a = (float)i * (2.0f * PI_F / 16.0f);
            glVertex3f(cosf(a) * rad, 0.0f, sinf(a) * rad);
        }
        glEnd();
        glPopMatrix();
    }
}

static void draw_blue_boss(void) {
    if (blue_hp <= 0 && g_level != 3) return;
    glPushMatrix();
    float hop = (blue_stun > 0.0f) ? 0.0f : fabsf(sinf(g_time * 9.0f)) * 0.55f;
    glTranslatef(blue_x, blue_y + hop, blue_z);
    glRotatef(blue_yaw, 0.0f, 1.0f, 0.0f);

    float cr = (blue_stun > 0.0f) ? 0.95f : 0.18f;
    float cg = (blue_stun > 0.0f) ? 0.30f : 0.52f;
    float cb = (blue_stun > 0.0f) ? 0.30f : 0.98f;

    /* Body */
    glPushMatrix(); glTranslatef(0.0f, 0.78f, 0.0f); draw_box_colored(1.1f, 0.85f, 1.65f, cr, cg, cb); glPopMatrix();
    /* Head + White Snout */
    glPushMatrix(); glTranslatef(0.0f, 1.35f, 0.82f); draw_box_colored(0.88f, 0.78f, 0.82f, cr + 0.05f, cg + 0.08f, cb); glPopMatrix();
    glPushMatrix(); glTranslatef(0.0f, 1.22f, 1.32f); draw_box_colored(0.48f, 0.36f, 0.42f, 0.92f, 0.95f, 1.0f); glPopMatrix();
    /* Floppy Ears */
    glPushMatrix(); glTranslatef(-0.52f, 1.30f, 0.72f); draw_box_colored(0.20f, 0.62f, 0.34f, 0.10f, 0.32f, 0.78f); glPopMatrix();
    glPushMatrix(); glTranslatef( 0.52f, 1.30f, 0.72f); draw_box_colored(0.20f, 0.62f, 0.34f, 0.10f, 0.32f, 0.78f); glPopMatrix();
    /* Frantic Tail */
    glPushMatrix(); glTranslatef(sinf(g_time * 22.0f) * 0.35f, 1.18f, -0.95f); draw_box_colored(0.20f, 0.65f, 0.20f, 0.35f, 0.72f, 1.0f); glPopMatrix();
    glPopMatrix();
}

static void draw_blonde_lady(bool dancing) {
    glPushMatrix();
    float bounce = dancing ? fabsf(sinf(g_time * 10.0f)) * 0.45f : 0.0f;
    float spin   = dancing ? (g_time * 180.0f) : 0.0f;
    glTranslatef(lady_x, bounce, lady_z);
    glRotatef(spin, 0.0f, 1.0f, 0.0f);

    /* Bright Dress */
    glPushMatrix(); glTranslatef(0.0f, 1.15f, 0.0f); draw_box_colored(1.1f, 1.65f, 0.85f, 0.95f, 0.28f, 0.62f); glPopMatrix();
    /* Head */
    glPushMatrix(); glTranslatef(0.0f, 2.35f, 0.0f); draw_box_colored(0.70f, 0.70f, 0.70f, 1.0f, 0.84f, 0.70f); glPopMatrix();
    /* Blonde Hair */
    glPushMatrix(); glTranslatef(0.0f, 2.55f, -0.08f); draw_box_colored(0.84f, 0.62f, 0.84f, 0.98f, 0.86f, 0.22f); glPopMatrix();
    glPushMatrix(); glTranslatef(0.0f, 2.10f, -0.35f); draw_box_colored(0.82f, 0.95f, 0.28f, 0.96f, 0.82f, 0.18f); glPopMatrix();
    /* Arms holding Selena when dancing! */
    float arm_y = dancing ? 1.75f : 1.35f;
    glPushMatrix(); glTranslatef(-0.72f, arm_y, dancing ? 0.45f : 0.0f); draw_box_colored(0.28f, 0.28f, 0.85f, 1.0f, 0.84f, 0.70f); glPopMatrix();
    glPushMatrix(); glTranslatef( 0.72f, arm_y, dancing ? 0.45f : 0.0f); draw_box_colored(0.28f, 0.28f, 0.85f, 1.0f, 0.84f, 0.70f); glPopMatrix();

    if (dancing) {
        draw_selena(0.0f, 1.45f, 0.85f, 0.0f, false, (g_level == 2));
    }
    glPopMatrix();
}

static void draw_floor(void) {
    int z_min = (g_level == 3) ? -40 : -20;
    int z_max = 6;
    int x_half = (g_level == 3) ? 4 : 6;
    float tile = 2.5f;

    glBegin(GL_QUADS);
    for (int gz = z_min; gz < z_max; gz++) {
        for (int gx = -x_half; gx < x_half; gx++) {
            bool odd = ((gx + gz) & 1) != 0;
            if (g_level == 1) {
                if (odd) glColor3f(0.28f, 0.24f, 0.40f);
                else     glColor3f(0.18f, 0.22f, 0.34f);
            } else if (g_level == 2) {
                if (odd) glColor3f(0.32f, 0.28f, 0.28f);
                else     glColor3f(0.22f, 0.19f, 0.20f);
            } else {
                /* Flashing Disco Floor! */
                int phase = ((int)(g_time * 4.0f) + gx + gz) & 3;
                if (phase == 0)      glColor3f(0.95f, 0.20f, 0.75f);
                else if (phase == 1) glColor3f(0.15f, 0.85f, 0.95f);
                else if (phase == 2) glColor3f(0.98f, 0.88f, 0.18f);
                else                 glColor3f(0.45f, 0.20f, 0.90f);
            }
            float x0 = gx * tile, x1 = x0 + tile;
            float z0 = gz * tile, z1 = z0 + tile;
            glVertex3f(x0, 0.0f, z1);
            glVertex3f(x1, 0.0f, z1);
            glVertex3f(x1, 0.0f, z0);
            glVertex3f(x0, 0.0f, z0);
        }
    }
    glEnd();
}

/* ---------------- Gameplay Update ---------------- */

static void update_play(joypad_inputs_t pad, joypad_buttons_t pressed, float dt) {
    float sx = (fabsf((float)pad.stick_x) > 10.0f) ? ((float)pad.stick_x / 80.0f) : 0.0f;
    float sy = (fabsf((float)pad.stick_y) > 10.0f) ? ((float)pad.stick_y / 80.0f) : 0.0f;
    if (pad.btn.d_left)  sx = -1.0f;
    if (pad.btn.d_right) sx =  1.0f;
    if (pad.btn.d_up)    sy =  1.0f;
    if (pad.btn.d_down)  sy = -1.0f;

    float speed = (g_level == 2) ? 11.5f : ((g_level == 3) ? (12.5f + cat_boost * 8.0f) : 8.5f);
    if (g_level == 3) sy = (sy < -0.2f) ? 0.35f : 1.0f; /* Auto-forward disco race! */

    if (fabsf(sx) > 0.05f || fabsf(sy) > 0.05f) {
        cat_x += sx * speed * dt;
        cat_z -= sy * speed * dt;
        cat_yaw = atan2f(sx, -sy) * (180.0f / PI_F);
    }

    float bound_x = (g_level == 3) ? 7.5f : 11.5f;
    if (cat_x < -bound_x) cat_x = -bound_x;
    if (cat_x >  bound_x) cat_x =  bound_x;
    if (cat_z >  9.0f)    cat_z =  9.0f;

    /* Button A: Jump */
    if (pressed.a && cat_grounded) {
        cat_vy = (g_level == 2) ? 12.2f : 11.0f;
        cat_grounded = false;
        wav64_play(&sfx_jump, 1);
    }

    /* Gravity + CRT TV Landing / Platforming Collision */
    cat_vy -= 28.0f * dt;
    cat_y  += cat_vy * dt;
    float floor_y = 0.0f;

    for (int i = 0; i < g_num_crts; i++) {
        CrtObj *tv = &g_crts[i];
        if (tv->cooldown > 0.0f) tv->cooldown -= dt;
        float dx = fabsf(cat_x - tv->x);
        float dz = fabsf(cat_z - tv->z);
        if (dx < tv->w * 0.62f && dz < tv->d * 0.62f) {
            float top = tv->y + tv->h * 0.5f;
            if (cat_y >= top - 0.65f && cat_vy <= 0.0f) {
                floor_y = top;
            } else if (cat_y < top - 0.65f) {
                /* Bump back if running into CRT front without jumping */
                cat_z = tv->z + tv->d * 0.68f;
            }
        }
    }

    if (cat_y <= floor_y) {
        cat_y = floor_y;
        cat_vy = 0.0f;
        cat_grounded = true;
    }

    if (cat_meow_ring > 0.0f) cat_meow_ring -= dt * 2.2f;
    if (cat_boost > 0.0f)     cat_boost     -= dt;

    /* Button B: Meow! Interacts with CRTs & damages BLUE boss */
    if (pressed.b) {
        cat_meow_ring = 1.0f;
        wav64_play(&sfx_meow, 2);

        for (int i = 0; i < g_num_crts; i++) {
            CrtObj *tv = &g_crts[i];
            float d = hypotf(cat_x - tv->x, cat_z - tv->z);
            if (d < 4.8f && tv->active && tv->cooldown <= 0.0f) {
                wav64_play(&sfx_zap, 3);
                tv->cooldown = 2.5f;

                if (g_level == 1) {
                    /* Level 1: Charging a CRT zaps BLUE if he's within 9 units */
                    if (blue_hp > 0 && hypotf(blue_x - tv->x, blue_z - tv->z) < 9.5f) {
                        blue_hp--;
                        blue_stun = 1.8f;
                    }
                } else if (g_level == 2) {
                    /* Level 2: Puzzle CRT lights up one at a time -> blasts BLUE! */
                    tv->active = false;
                    g_puzzle_crt = (g_puzzle_crt + 1) % g_num_crts;
                    g_crts[g_puzzle_crt].active = true;
                    if (blue_hp > 0) {
                        blue_hp--;
                        blue_stun = 2.0f;
                    }
                } else {
                    /* Level 3: Booster CRT gives disco speed boost + hits BLUE stamina */
                    cat_boost = 1.8f;
                    if (blue_hp > 0) {
                        blue_hp--;
                        blue_stun = 1.4f;
                    }
                }
            }
        }
    }

    /* Update BLUE Boss AI */
    if (blue_stun > 0.0f) {
        blue_stun -= dt;
    } else if (blue_hp > 0 || g_level == 3) {
        blue_bark_cd -= dt;
        if (blue_bark_cd <= 0.0f) {
            wav64_play(&sfx_bark, 4);
            blue_bark_cd = 1.6f;
        }
        if (g_level == 1) {
            /* Patrols & circles around Selena */
            float ang = g_time * 2.1f;
            float tx = cat_x + cosf(ang) * 4.2f;
            float tz = cat_z + sinf(ang) * 4.2f;
            blue_x += (tx - blue_x) * dt * 2.0f;
            blue_z += (tz - blue_z) * dt * 2.0f;
            blue_yaw = atan2f(cat_x - blue_x, cat_z - blue_z) * (180.0f / PI_F);
        } else if (g_level == 2) {
            /* Lunges toward skating Selena */
            float dx = cat_x - blue_x, dz = cat_z - blue_z;
            float len = hypotf(dx, dz) + 0.001f;
            blue_x += (dx / len) * 5.2f * dt;
            blue_z += (dz / len) * 5.2f * dt;
            blue_yaw = atan2f(dx, dz) * (180.0f / PI_F);
        } else {
            /* Races forward down the disco track! */
            float b_spd = (blue_hp > 0) ? 10.8f : 7.5f;
            blue_z -= b_spd * dt;
            blue_x = sinf(g_time * 2.4f) * 3.2f;
            blue_yaw = 180.0f;
            if (blue_z <= lady_z) {
                /* BLUE reached finish first: reset race! */
                start_level(3);
                return;
            }
        }
    }

    /* Goal Check: Reach Blonde Lady (once BLUE is defeated on L1/L2, or first to finish on L3) */
    bool can_win = (g_level == 3) ? (cat_z <= lady_z + 2.5f) : (blue_hp <= 0 && hypotf(cat_x - lady_x, cat_z - lady_z) < 3.2f);
    if (can_win) {
        g_state = STATE_DANCE;
        g_dance_timer = 4.0f;
        wav64_play(&sfx_meow, 2);
    }
}

/* ---------------- Main ---------------- */

int main(void) {
    display_init(RESOLUTION_320x240, DEPTH_16_BPP, 3, GAMMA_NONE, FILTERS_RESAMPLE_ANTIALIAS);
    dfs_init(DFS_DEFAULT_LOCATION);
    rdpq_init();
    gl_init();
    joypad_init();

    audio_init(22050, 4);
    mixer_init(8);

    /* Load Sprites & Audio from ROM (DragonFS) */
    spr_crt  = sprite_load("rom:/crt.sprite");
    spr_logo = sprite_load("rom:/logo.sprite");
