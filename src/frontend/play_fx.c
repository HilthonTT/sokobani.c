#include "play_internal.h"

#include "ui.h"

#include <math.h>
#include <string.h>

static const float GRAVITY_CELLS = 9.0f;
static const float GRAVITY_PX = 900.0f;

static float frand(float lo, float hi) {
  return lo + (hi - lo) * (float)GetRandomValue(0, 10000) / 10000.0f;
}

/* ---- Particles ---------------------------------------------------------- */

static Particle *new_particle(App *app) {
  if (app->particle_count >= PARTICLES_MAX) {
    return NULL;
  }

  Particle *p = &app->particles[app->particle_count++];
  memset(p, 0, sizeof(*p));
  return p;
}

/* A burst of sparks from the box that just reached the goal at (x, y),
   once the push animation has carried it there. */
void play_spawn_goal_burst(App *app, int x, int y, float delay) {
  static const Color COLORS[3] = {
      {255, 200, 40, 255}, {38, 186, 120, 255}, {250, 251, 255, 255}};
  for (int i = 0; i < 18; i++) {
    Particle *p = new_particle(app);
    if (p == NULL) {
      return;
    }

    float angle = frand(0.0f, 2.0f * PI);
    float speed = frand(1.6f, 3.6f);
    p->pos = (Vector2){(float)x + 0.5f, (float)y + 0.5f};
    p->vel = (Vector2){cosf(angle) * speed, sinf(angle) * speed - 1.5f};
    p->delay = delay;
    p->max_life = p->life = frand(0.35f, 0.7f);
    p->size = frand(0.05f, 0.1f);
    p->color = COLORS[i % 3];
  }
}

void play_spawn_confetti(App *app) {
  static const Color COLORS[5] = {{255, 200, 40, 255},
                                  {38, 186, 120, 255},
                                  {64, 160, 255, 255},
                                  {240, 80, 110, 255},
                                  {250, 251, 255, 255}};
  float w = (float)GetScreenWidth();
  float scale = ui_scale();

  for (int i = 0; i < 110; i++) {
    Particle *p = new_particle(app);
    if (p == NULL) {
      return;
    }

    p->confetti = true;
    p->pos = (Vector2){frand(0.0f, w), frand(-80.0f, -10.0f) * scale};
    p->vel =
        (Vector2){frand(-120.0f, 120.0f) * scale, frand(80.0f, 360.0f) * scale};
    p->delay = frand(0.0f, 0.5f);
    p->max_life = p->life = frand(1.8f, 2.8f);
    p->size = frand(7.0f, 13.0f) * scale;
    p->spin = frand(-540.0f, 540.0f);
    p->angle = frand(0.0f, 360.0f);
    p->color = COLORS[i % 5];
  }
}

void play_update_particles(App *app, float dt) {
  int kept = 0;

  for (int i = 0; i < app->particle_count; i++) {
    Particle p = app->particles[i];
    if (p.delay > 0.0f) {
      p.delay -= dt;
    } else {
      p.life -= dt;
      float gravity =
          p.confetti ? GRAVITY_PX * ui_scale() * 0.35f : GRAVITY_CELLS;
      p.vel.y += gravity * dt;
      if (p.confetti) {
        /* Flutter: air drag and a sideways sway. */
        p.vel.x *= 1.0f - 0.8f * dt;
        p.vel.y *= 1.0f - 1.2f * dt;
        p.pos.x += sinf(p.life * 6.0f + p.angle) * 40.0f * dt;
      }

      p.pos.x += p.vel.x * dt;
      p.pos.y += p.vel.y * dt;
      p.angle += p.spin * dt;
    }

    if (p.life > 0.0f) {
      app->particles[kept++] = p;
    }
  }

  app->particle_count = kept;
}

/* Drops the sparks but lets confetti from the last level finish falling. */
void play_clear_particles(App *app) {
  int kept = 0;
  for (int i = 0; i < app->particle_count; i++) {
    if (app->particles[i].confetti) {
      app->particles[kept++] = app->particles[i];
    }
  }

  app->particle_count = kept;
}

/* A burst of spray where a box sank. */
void play_spawn_splash(App *app, int x, int y, float delay) {
  static const Color COLORS[3] = {
      {120, 190, 255, 255}, {52, 128, 214, 255}, {250, 251, 255, 255}};
  for (int i = 0; i < 16; i++) {
    Particle *p = new_particle(app);
    if (p == NULL) {
      return;
    }

    float angle = frand(PI * 1.1f, PI * 1.9f);
    float speed = frand(1.2f, 3.0f);
    p->pos = (Vector2){(float)x + 0.5f, (float)y + 0.6f};
    p->vel = (Vector2){cosf(angle) * speed, sinf(angle) * speed};
    p->delay = delay;
    p->max_life = p->life = frand(0.3f, 0.55f);
    p->size = frand(0.04f, 0.08f);
    p->color = COLORS[i % 3];
  }
}

void play_draw_sparks(const App *app, const Board *board) {
  for (int i = 0; i < app->particle_count; i++) {
    const Particle *p = &app->particles[i];
    if (p->confetti || p->delay > 0.0f) {
      continue;
    }

    float t = p->life / p->max_life;
    Vector2 c = {board->x + p->pos.x * board->tile,
                 board->y + p->pos.y * board->tile};
    DrawCircleV(c, fmaxf(1.5f, p->size * board->tile * (0.4f + 0.6f * t)),
                ColorAlpha(p->color, fminf(1.0f, t * 1.6f)));
  }
}

void play_draw_confetti(const App *app) {
  for (int i = 0; i < app->particle_count; i++) {
    const Particle *p = &app->particles[i];
    if (!p->confetti || p->delay > 0.0f) {
      continue;
    }

    float t = p->life / p->max_life;
    /* Spinning flat pieces: the width shrinks and grows as they turn. */
    float w = p->size * fabsf(cosf(p->angle * DEG2RAD * 0.7f)) + 1.0f;
    DrawRectanglePro((Rectangle){p->pos.x, p->pos.y, w, p->size * 0.6f},
                     (Vector2){w / 2.0f, p->size * 0.3f}, p->angle,
                     ColorAlpha(p->color, fminf(1.0f, t * 2.0f)));
  }
}
