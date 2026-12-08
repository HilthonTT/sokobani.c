#include "play.h"

#include "input.h"
#include "menus.h"
#include "progress.h"
#include "solver.h"
#include "ui.h"
#include "web.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
  HUD_TOP = 96,
  HUD_BOTTOM = 84,
  BOARD_MARGIN = 24,
  MAX_TILE = 80,
  MIN_TILE = 4,
  EXPORT_MAX = (GAME_MAX_WIDTH + 1) * GAME_MAX_HEIGHT + 1,
};

static const float MOVE_DURATION = 0.09f;
static const float AUTO_MOVE_DURATION = 0.06f;
static const float BUMP_DURATION = 0.12f;
static const float BUMP_COOLDOWN = 0.18f;
static const float GRAVITY_CELLS = 9.0f;
static const float GRAVITY_PX = 900.0f;
static const float ZOOM_STEP = 1.15f;
static const float ZOOM_MIN = 0.25f;
static const float ZOOM_MAX = 4.0f;
static const float CARD_H = 64.0f;
static const float TOOL_H = 48.0f;
/* The toolbar's distance from the bottom of the window. */
static const float TOOL_BOTTOM = 22.0f;
/* The touch controls: a D-pad of three by three keys and a Pull button. */
static const float PAD_GAP = 6.0f;
static const float PAD_ABOVE_TOOLBAR = 16.0f;
static const float PAD_REPEAT_DELAY = 0.28f;
static const float PAD_REPEAT_RATE = 0.11f;

static const Color COLOR_TARGET = {246, 170, 60, 255};
static const Color COLOR_HINT = {96, 180, 255, 255};
static const Color COLOR_STUCK = {232, 72, 72, 255};
static const Color TINT_STUCK = {255, 150, 150, 255};

/* Regions of assets/sprites/sokobani_spritesheet.png (Kenney Sokoban pack). */
static const Rectangle SPRITE_FLOOR = {192, 528, 64, 64};
static const Rectangle SPRITE_GOAL_MARK = {0, 576, 20, 20};
static const Rectangle SPRITE_DOOR = {384, 448, 64, 64};
static const Rectangle SPRITE_COIN = {128, 568, 28, 28};

/* A box of each color, and the same box on a goal of its color. Steel,
   last, never sits on a goal of its own. */
static const Rectangle SPRITE_BOX[GAME_COLORS] = {{384, 192, 64, 64},
                                                  {128, 0, 64, 64},
                                                  {384, 64, 64, 64},
                                                  {128, 128, 64, 64},
                                                  {0, 128, 64, 64}};
static const Rectangle SPRITE_BOX_DONE[GAME_COLORS] = {{384, 0, 64, 64},
                                                       {0, 320, 64, 64},
                                                       {0, 256, 64, 64},
                                                       {256, 448, 64, 64},
                                                       {0, 128, 64, 64}};

/* The ground, goal floor and walls a level is drawn with. Each pack moves
   through them ten levels at a time, so a chapter of a pack has its own
   look. Ice is always drawn on the warehouse floor, which tints well. */
typedef struct {
  Rectangle floor;
  Rectangle goal_floor;
  Rectangle wall;
} Theme;

static const Theme THEMES[] = {
    /* Warehouse: concrete and red brick. */
    {{192, 528, 64, 64}, {320, 320, 64, 64}, {384, 320, 64, 64}},
    /* Garden: grass and brown brick. */
    {{448, 128, 64, 64}, {64, 320, 64, 64}, {448, 64, 64, 64}},
    /* Quarry: sand and grey stone. */
    {{64, 128, 64, 64}, {320, 192, 64, 64}, {320, 384, 64, 64}},
};

enum {
  THEME_COUNT = sizeof(THEMES) / sizeof(THEMES[0]),
  LEVELS_PER_THEME = 10,
};

static const Color COLOR_ICE = {196, 232, 255, 255};
static const Color COLOR_WATER = {52, 128, 214, 255};
static const Color COLOR_WATER_DEEP = {30, 86, 170, 255};
static const Color COLOR_PLATE = {246, 190, 60, 255};
static const Color COLOR_PLATE_EDGE = {176, 122, 30, 255};

/* Idle frame followed by two walking frames, indexed by Direction. */
static const Rectangle SPRITE_PLAYER[4][3] = {
    {{554, 158, 42, 50}, {546, 350, 42, 50}, {546, 300, 42, 50}},
    {{558, 0, 42, 50}, {554, 208, 42, 50}, {557, 108, 42, 50}},
    {{543, 440, 45, 50}, {543, 490, 45, 50}, {538, 548, 45, 50}},
    {{512, 108, 45, 50}, {493, 548, 45, 50}, {448, 548, 45, 50}},
};

typedef struct {
  float tile;
  float x;
  float y;
  const Theme *theme;
} Board;

static const Theme *level_theme(int level) {
  int pack = levels_pack(level);
  int chapter = (level - levels_pack_first(pack)) / LEVELS_PER_THEME;
  return &THEMES[(pack + chapter) % THEME_COUNT];
}

static float ease_out(float t) {
  return 1.0f - (1.0f - t) * (1.0f - t);
}

static Vector2 lerp2(Vector2 a, Vector2 b, float t) {
  return (Vector2){a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
}

static Vector2 cell_vec(int x, int y) {
  return (Vector2){(float)x, (float)y};
}

static Rectangle cell_rect(const Board *board, Vector2 cell, float inset) {
  return (Rectangle){board->x + cell.x * board->tile + inset,
                     board->y + cell.y * board->tile + inset,
                     board->tile - 2.0f * inset, board->tile - 2.0f * inset};
}

static Vector2 cell_center(const Board *board, Vector2 cell) {
  return (Vector2){board->x + (cell.x + 0.5f) * board->tile,
                   board->y + (cell.y + 0.5f) * board->tile};
}

static Rectangle offset_rect(Rectangle r, float dx, float dy) {
  return (Rectangle){r.x + dx, r.y + dy, r.width, r.height};
}

static bool ctrl_down(void) {
  return IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
}

static bool shift_down(void) {
  return IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
}

static bool key_hit(int key) {
  return IsKeyPressed(key) || IsKeyPressedRepeat(key);
}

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
static void spawn_goal_burst(App *app, int x, int y, float delay) {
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

static void spawn_confetti(App *app) {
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

static void update_particles(App *app, float dt) {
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
static void clear_particles(App *app) {
  int kept = 0;
  for (int i = 0; i < app->particle_count; i++) {
    if (app->particles[i].confetti) {
      app->particles[kept++] = app->particles[i];
    }
  }

  app->particle_count = kept;
}

/* ---- Board -------------------------------------------------------------- */

/* A D-pad key's size on the scaled canvas. In the browser it is about 46
   CSS pixels, a finger's width, however far the canvas is shrunk to fit:
   a phone shrinks it to about half, while a tablet shows it at full size
   and would lose much of its board to larger keys. */
static float pad_key(void) {
  float px = 64.0f;
#if WEB_BUILD
  int view = web_view_width();
  if (view > 0) {
    px = 46.0f * (float)GetScreenWidth() / (float)view;
  }
#endif
  return roundf(fminf(fmaxf(px / ui_scale(), 56.0f), 88.0f));
}

static float pad_size(void) {
  return 3.0f * pad_key() + 2.0f * PAD_GAP;
}

typedef enum { PAD_NONE, PAD_BESIDE, PAD_BELOW } PadPlace;

/* The room the board has, in window pixels, leaving space for the HUD and
   toolbar and for the touch controls, beside the board or below it. */
static void board_room(PadPlace place, float *w, float *h) {
  float hud = ui_scale();
  float sides = 0.0f;
  float bottom = (float)HUD_BOTTOM;

  if (place == PAD_BESIDE) {
    sides = pad_size() + (float)BOARD_MARGIN;
  } else if (place == PAD_BELOW) {
    bottom = TOOL_H + TOOL_BOTTOM + PAD_ABOVE_TOOLBAR + pad_size() + 8.0f;
  }

  *w =
      (float)GetScreenWidth() - 2.0f * (float)BOARD_MARGIN - 2.0f * sides * hud;
  *h = (float)GetScreenHeight() - (float)HUD_TOP * hud - bottom * hud -
       2.0f * (float)BOARD_MARGIN;
}

static float board_fit(const Game *game, PadPlace place) {
  float w = 0.0f;
  float h = 0.0f;
  board_room(place, &w, &h);
  return fminf(w / (float)game->width, h / (float)game->height);
}

/* Where the touch controls go once the screen has been touched: beside the
   board or below it, whichever leaves the board larger. */
static PadPlace pad_place(const App *app) {
  if (!input_touch_seen()) {
    return PAD_NONE;
  }

  return board_fit(&app->game, PAD_BESIDE) >= board_fit(&app->game, PAD_BELOW)
             ? PAD_BESIDE
             : PAD_BELOW;
}

/* On the scaled canvas: the D-pad sits at the right above the toolbar,
   the Pull button at the left, level with the D-pad's middle row. */
static Rectangle pad_rect(void) {
  float size = pad_size();
  return (Rectangle){ui_screen_width() - (float)BOARD_MARGIN - size,
                     ui_screen_height() - TOOL_H - TOOL_BOTTOM -
                         PAD_ABOVE_TOOLBAR - size,
                     size, size};
}

/* In window pixels: the board is not drawn on the zoomed canvas, but leaves
   room for the HUD and toolbar, which are. */
static Board layout_board(const App *app) {
  const Game *game = &app->game;
  float hud = ui_scale();
  float hud_top = (float)HUD_TOP * hud;
  PadPlace place = pad_place(app);
  float avail_w = 0.0f;
  float avail_h = 0.0f;
  board_room(place, &avail_w, &avail_h);
  float fit =
      fminf(avail_w / (float)game->width, avail_h / (float)game->height);
  /* The largest tile grows with the HUD, so a fullscreen board is not left
     small in the middle of the screen. */
  fit = fminf(fit, (float)MAX_TILE * hud);
  float tile = fmaxf(floorf(fit * app->zoom), (float)MIN_TILE);

  Board board;
  board.theme = level_theme(app->level);
  board.tile = tile;
  board.x =
      floorf(((float)GetScreenWidth() - tile * (float)game->width) / 2.0f +
             app->pan.x);
  board.y = floorf(hud_top + (float)BOARD_MARGIN +
                   (avail_h - tile * (float)game->height) / 2.0f + app->pan.y);
  return board;
}

static bool cell_at(const App *app, const Board *board, Vector2 point, int *x,
                    int *y) {
  float fx = floorf((point.x - board->x) / board->tile);
  float fy = floorf((point.y - board->y) / board->tile);

  if (fx < 0.0f || fy < 0.0f || fx >= (float)app->game.width ||
      fy >= (float)app->game.height) {
    return false;
  }

  *x = (int)fx;
  *y = (int)fy;
  return true;
}

static void draw_sprite_tinted(Rectangle src, Rectangle dest, Color tint) {
  /* Inset the source by half a texel so bilinear filtering does not pick up
     neighbouring sprites in the sheet. */
  src.x += 0.5f;
  src.y += 0.5f;
  src.width -= 1.0f;
  src.height -= 1.0f;
  DrawTexturePro(ui_sprites(), src, dest, (Vector2){0.0f, 0.0f}, 0.0f, tint);
}

static void draw_sprite(Rectangle src, Rectangle dest) {
  draw_sprite_tinted(src, dest, WHITE);
}

static bool is_box_cell(Cell cell) {
  return cell == CELL_BOX || cell == CELL_BOX_ON_GOAL;
}

/* A goal: a diamond for plain boxes, a faint small box of the right color
   (whose pattern tells it apart without color) for colored ones. */
static void draw_goal(const Board *board, int x, int y, int color, float time) {
  draw_sprite(board->theme->goal_floor, cell_rect(board, cell_vec(x, y), 0.0f));
  float pulse = 0.5f + 0.5f * sinf(time * 3.0f + (float)(x + y));
  Vector2 c = cell_center(board, cell_vec(x, y));

  if (color == COLOR_PLAIN) {
    float size = board->tile * (0.3f + 0.04f * pulse);
    draw_sprite(SPRITE_GOAL_MARK,
                (Rectangle){c.x - size / 2.0f, c.y - size / 2.0f, size, size});
    return;
  }

  float size = board->tile * (0.46f + 0.04f * pulse);
  draw_sprite_tinted(
      SPRITE_BOX[color],
      (Rectangle){c.x - size / 2.0f, c.y - size / 2.0f, size, size},
      ColorAlpha(WHITE, 0.6f));
}

static void draw_ice(const Board *board, int x, int y) {
  Rectangle r = cell_rect(board, cell_vec(x, y), 0.0f);
  draw_sprite_tinted(SPRITE_FLOOR, r, COLOR_ICE);
  float t = board->tile;
  float thick = fmaxf(1.0f, t * 0.03f);
  Color shine = ColorAlpha(WHITE, 0.7f);
  DrawLineEx((Vector2){r.x + t * 0.18f, r.y + t * 0.52f},
             (Vector2){r.x + t * 0.48f, r.y + t * 0.22f}, thick, shine);
  DrawLineEx((Vector2){r.x + t * 0.5f, r.y + t * 0.8f},
             (Vector2){r.x + t * 0.8f, r.y + t * 0.5f}, thick, shine);
  DrawLineEx((Vector2){r.x + t * 0.62f, r.y + t * 0.84f},
             (Vector2){r.x + t * 0.84f, r.y + t * 0.62f}, thick,
             ColorAlpha(WHITE, 0.45f));
}

static void draw_water(const Board *board, int x, int y, float time) {
  Rectangle r = cell_rect(board, cell_vec(x, y), 0.0f);
  float t = board->tile;
  DrawRectangleRec(r, COLOR_WATER);
  /* The near edge is in shadow, so the water reads as sunk below the
     floor. */
  DrawRectangleRec((Rectangle){r.x, r.y, r.width, t * 0.14f}, COLOR_WATER_DEEP);

  for (int i = 0; i < 2; i++) {
    float wy = r.y + t * (0.42f + 0.28f * (float)i);
    float phase = time * 2.2f + (float)(x * 3 + y * 5 + i * 2);
    float dx = sinf(phase) * t * 0.08f;
    DrawLineEx((Vector2){r.x + t * 0.2f + dx, wy},
               (Vector2){r.x + t * 0.5f + dx, wy}, fmaxf(1.0f, t * 0.035f),
               ColorAlpha(WHITE, 0.45f));
  }
}

static void draw_plate(const Board *board, int x, int y, bool pressed) {
  draw_sprite(board->theme->floor, cell_rect(board, cell_vec(x, y), 0.0f));
  float t = board->tile;
  Rectangle r = cell_rect(board, cell_vec(x, y), t * 0.2f);
  float radius = t * 0.08f;
  float lift = pressed ? 0.0f : t * 0.05f;
  ui_fill_rounded(r, radius, COLOR_PLATE_EDGE);
  ui_fill_rounded(offset_rect(r, 0.0f, -lift), radius,
                  pressed ? COLOR_PLATE_EDGE : COLOR_PLATE);
}

/* An open door: a frame on the floor where the door slid away. */
static void draw_open_door(const Board *board, int x, int y) {
  draw_sprite(board->theme->floor, cell_rect(board, cell_vec(x, y), 0.0f));
  float t = board->tile;
  ui_stroke_rounded(cell_rect(board, cell_vec(x, y), t * 0.08f), t * 0.08f,
                    fmaxf(1.5f, t * 0.05f), ColorAlpha(UI_INK, 0.35f));
}

static void draw_closed_door(const Board *board, int x, int y) {
  float t = board->tile;
  Rectangle r = cell_rect(board, cell_vec(x, y), t * 0.04f);
  draw_sprite(SPRITE_DOOR, r);
  /* Bars, so a door does not look like the walls around it. */
  for (int i = 1; i <= 3; i++) {
    float bx = r.x + r.width * (float)i / 4.0f;
    DrawLineEx((Vector2){bx, r.y + t * 0.1f},
               (Vector2){bx, r.y + r.height - t * 0.1f}, fmaxf(2.0f, t * 0.07f),
               ColorAlpha(UI_INK, 0.7f));
  }
}

static void draw_coin(const Board *board, int x, int y, float time) {
  float bob = sinf(time * 3.0f + (float)(x * 2 + y)) * board->tile * 0.04f;
  float size = board->tile * 0.44f;
  Vector2 c = cell_center(board, cell_vec(x, y));
  draw_sprite(SPRITE_COIN, (Rectangle){c.x - size / 2.0f,
                                       c.y - size / 2.0f + bob, size, size});
}

/* Soft shadow cast down and to the right by a raised tile. */
static void draw_tile_shadow(const Board *board, Vector2 cell, float inset) {
  Rectangle r = cell_rect(board, cell, inset);
  r = offset_rect(r, board->tile * 0.05f, board->tile * 0.09f);
  ui_fill_rounded(r, board->tile * 0.12f, UI_SHADOW);
}

static void draw_player(const App *app, const Board *board, Vector2 cell,
                        float bob) {
  int frame = 0;
  if (app->anim.active && !app->anim.bump) {
    frame = 1 + app->game.moves % 2;
  }

  Rectangle src = SPRITE_PLAYER[app->facing][frame];
  float scale = board->tile / 64.0f;
  float w = src.width * scale;
  float h = src.height * scale;
  Vector2 c = cell_center(board, cell);
  DrawEllipse((int)c.x, (int)(c.y + h * 0.42f), w * 0.36f, h * 0.1f, UI_SHADOW);
  c.y -= bob * board->tile * 0.05f;
  draw_sprite(src, (Rectangle){c.x - w / 2.0f, c.y - h / 2.0f, w, h});
}

static void draw_targets(const App *app, const Board *board, float time) {
  const Game *game = &app->game;
  float pulse = 0.5f + 0.5f * sinf(time * 5.0f);

  for (int y = 0; y < game->height; y++) {
    for (int x = 0; x < game->width; x++) {
      if (!app->targets[y][x]) {
        continue;
      }

      Rectangle r = cell_rect(board, cell_vec(x, y), board->tile * 0.1f);
      float radius = board->tile * 0.14f;
      ui_fill_rounded(r, radius,
                      ColorAlpha(COLOR_TARGET, 0.2f + 0.12f * pulse));
      ui_stroke_rounded(r, radius, fmaxf(1.5f, board->tile * 0.035f),
                        ColorAlpha(COLOR_TARGET, 0.85f));
      Vector2 c = cell_center(board, cell_vec(x, y));
      DrawCircleV(c, board->tile * 0.07f, ColorAlpha(COLOR_TARGET, 0.9f));
    }
  }
}

static void draw_selection_outline(const App *app, const Board *board,
                                   float time) {
  float pulse = 0.5f + 0.5f * sinf(time * 5.0f);
  Rectangle r =
      cell_rect(board, cell_vec(app->sel_x, app->sel_y), -board->tile * 0.04f);
  ui_stroke_rounded(r, board->tile * 0.16f, fmaxf(2.5f, board->tile * 0.06f),
                    ColorAlpha(COLOR_TARGET, 0.65f + 0.35f * pulse));
}

static bool hover_cell(const App *app, const Board *board, int *x, int *y) {
  if (ui_mouse_on_widget() || !cell_at(app, board, GetMousePosition(), x, y)) {
    return false;
  }

  Cell cell = game_cell(&app->game, *x, *y);

  return cell != CELL_VOID && cell != CELL_WALL;
}

static void draw_hover(const App *app, const Board *board) {
  int x = 0;
  int y = 0;

  if (!hover_cell(app, board, &x, &y)) {
    return;
  }

  Rectangle r = cell_rect(board, cell_vec(x, y), board->tile * 0.05f);
  ui_stroke_rounded(r, board->tile * 0.14f, fmaxf(1.5f, board->tile * 0.03f),
                    ColorAlpha(WHITE, 0.45f));
}

static void draw_sparks(const App *app, const Board *board) {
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

static void draw_confetti(const App *app) {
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

/* Shapes on top of a box so its state does not rely on color alone. */
static void draw_box_marker(const Board *board, Vector2 pos, bool done,
                            bool stuck) {
  Vector2 c = cell_center(board, pos);
  float s = board->tile * 0.42f;

  if (stuck) {
    float h = s * 0.5f;
    float thick = fmaxf(2.5f, board->tile * 0.09f);
    Color ink = {120, 20, 30, 235};
    DrawLineEx((Vector2){c.x - h, c.y - h}, (Vector2){c.x + h, c.y + h}, thick,
               ink);
    DrawLineEx((Vector2){c.x - h, c.y + h}, (Vector2){c.x + h, c.y - h}, thick,
               ink);
  } else if (done) {
    DrawCircleV(c, s * 0.62f, ColorAlpha(UI_INK, 0.55f));
    ui_icon(ICON_CHECK, (Rectangle){c.x - s / 2.0f, c.y - s / 2.0f, s, s},
            WHITE);
  }
}

static void draw_triangle(Vector2 a, Vector2 b, Vector2 c, Color color) {
  /* raylib only fills counter-clockwise triangles; drawing both windings
     fills it whichever way round the points are. */
  DrawTriangle(a, b, c, color);
  DrawTriangle(a, c, b, color);
}

/* An arrow from the hinted box towards the cell it should be pushed to. */
static void draw_hint(const App *app, const Board *board, float time) {
  static const float DIR_X[4] = {0.0f, 0.0f, -1.0f, 1.0f};
  static const float DIR_Y[4] = {-1.0f, 1.0f, 0.0f, 0.0f};
  float pulse = 0.5f + 0.5f * sinf(time * 5.0f);
  float tile = board->tile;
  Rectangle r =
      cell_rect(board, cell_vec(app->hint_x, app->hint_y), -tile * 0.04f);
  ui_stroke_rounded(r, tile * 0.16f, fmaxf(2.5f, tile * 0.06f),
                    ColorAlpha(COLOR_HINT, 0.65f + 0.35f * pulse));

  float dx = DIR_X[app->hint_dir];
  float dy = DIR_Y[app->hint_dir];
  Vector2 c = cell_center(board, cell_vec(app->hint_x, app->hint_y));
  float nudge = tile * 0.08f * pulse;
  Vector2 from = {c.x + dx * (tile * 0.3f + nudge),
                  c.y + dy * (tile * 0.3f + nudge)};
  Vector2 tip = {c.x + dx * (tile * 1.05f + nudge),
                 c.y + dy * (tile * 1.05f + nudge)};
  Vector2 base = {tip.x - dx * tile * 0.32f, tip.y - dy * tile * 0.32f};
  Vector2 side = {-dy * tile * 0.24f, dx * tile * 0.24f};
  Color color = ColorAlpha(COLOR_HINT, 0.95f);

  DrawLineEx(from, base, fmaxf(3.0f, tile * 0.12f), color);
  draw_triangle(tip, (Vector2){base.x + side.x, base.y + side.y},
                (Vector2){base.x - side.x, base.y - side.y}, color);
}

/* True while the animation still shows the box sinking at (x, y), where
   the game already has floor. */
static bool sinking_at(const App *app, int x, int y) {
  return app->anim.active && app->anim.sank && x == app->anim.box_x &&
         y == app->anim.box_y;
}

static void draw_floors(const App *app, const Board *board, float time) {
  const Game *game = &app->game;

  for (int y = 0; y < game->height; y++) {
    for (int x = 0; x < game->width; x++) {
      Rectangle r = cell_rect(board, cell_vec(x, y), 0.0f);

      if (sinking_at(app, x, y)) {
        draw_water(board, x, y, time);
        continue;
      }

      switch (game_floor(game, x, y)) {
      case FLOOR_GOAL:
        draw_goal(board, x, y, game_goal(game, x, y), time);
        break;
      case FLOOR_ICE:
        draw_ice(board, x, y);
        break;
      case FLOOR_WATER:
        draw_water(board, x, y, time);
        break;
      case FLOOR_PLATE:
        draw_plate(board, x, y, game_box(game, x, y) >= 0);
        break;
      case FLOOR_DOOR:
        if (game->doors_open) {
          draw_open_door(board, x, y);
        } else {
          draw_sprite(board->theme->floor, r);
        }
        break;
      case FLOOR_PLAIN:
        draw_sprite(board->theme->floor, r);
        break;
      default:
        break;
      }
    }
  }

  for (int y = 0; y < game->height; y++) {
    for (int x = 0; x < game->width; x++) {
      if (game_coin(game, x, y) && game_box(game, x, y) < 0) {
        draw_coin(board, x, y, time);
      }
    }
  }
}

static bool closed_door(const Game *game, int x, int y) {
  return !game->doors_open && game_floor(game, x, y) == FLOOR_DOOR;
}

/* A box of color at pos (in cells), shrunk and faded by sink as it goes
   under water. */
static void draw_box(const App *app, const Board *board, Vector2 pos, int color,
                     bool done, bool stuck, float sink, float time) {
  Rectangle r = cell_rect(board, pos, board->tile * 0.5f * sink * 0.6f);
  Color tint = stuck ? TINT_STUCK : WHITE;
  draw_sprite_tinted(done ? SPRITE_BOX_DONE[color] : SPRITE_BOX[color], r,
                     ColorAlpha(tint, 1.0f - sink * 0.8f));

  if (app->settings.markers && sink == 0.0f) {
    draw_box_marker(board, pos, done, stuck);
  }

  if (stuck) {
    float pulse = 0.5f + 0.5f * sinf(time * 4.0f);
    ui_stroke_rounded(cell_rect(board, pos, board->tile * 0.04f),
                      board->tile * 0.12f, fmaxf(2.0f, board->tile * 0.05f),
                      ColorAlpha(COLOR_STUCK, 0.55f + 0.45f * pulse));
  }
}

static void draw_board(const App *app, const Board *board, float time,
                       bool interactive) {
  const Game *game = &app->game;
  float k =
      app->anim.active ? ease_out(app->anim.t / app->anim.duration) : 1.0f;

  draw_floors(app, board, time);

  if (app->selected) {
    draw_targets(app, board, time);
  }

  if (interactive) {
    draw_hover(app, board);
  }

  /* Shadows first so no shadow is drawn over a neighbouring wall or box. */
  for (int y = 0; y < game->height; y++) {
    for (int x = 0; x < game->width; x++) {
      Cell cell = game_cell(game, x, y);
      if (cell == CELL_WALL || closed_door(game, x, y)) {
        draw_tile_shadow(board, cell_vec(x, y), 0.0f);
      } else if (is_box_cell(cell)) {
        draw_tile_shadow(board, cell_vec(x, y), board->tile * 0.04f);
      }
    }
  }

  for (int y = 0; y < game->height; y++) {
    for (int x = 0; x < game->width; x++) {
      Cell cell = game_cell(game, x, y);
      if (cell == CELL_WALL) {
        draw_sprite(board->theme->wall, cell_rect(board, cell_vec(x, y), 0.0f));
      } else if (closed_door(game, x, y)) {
        draw_closed_door(board, x, y);
      }

      if (!is_box_cell(cell)) {
        continue;
      }

      Vector2 pos = cell_vec(x, y);
      bool moving = app->anim.active && app->anim.pushed && !app->anim.sank &&
                    x == app->anim.box_x && y == app->anim.box_y;
      if (moving) {
        pos = lerp2(app->anim.box_from, pos, k);
      }

      bool done = cell == CELL_BOX_ON_GOAL && !moving;
      bool stuck = app->dead[y][x] && !moving;
      draw_box(app, board, pos, game_box(game, x, y), done, stuck, 0.0f, time);
    }
  }

  if (app->anim.active && app->anim.sank) {
    /* Slides over the water, then sinks in the last part of the move. */
    Vector2 to = cell_vec(app->anim.box_x, app->anim.box_y);
    float t = app->anim.t / app->anim.duration;
    float sink = fminf(1.0f, fmaxf(0.0f, (t - 0.55f) / 0.45f));
    draw_box(app, board, lerp2(app->anim.box_from, to, fminf(1.0f, k * 1.3f)),
             app->anim.sank_color, false, false, sink, time);
  }

  if (app->selected) {
    draw_selection_outline(app, board, time);
  }

  Vector2 player = cell_vec(game->player_x, game->player_y);
  float bob = 0.0f;

  if (app->anim.active && app->anim.bump) {
    static const float DIR_X[4] = {0.0f, 0.0f, -1.0f, 1.0f};
    static const float DIR_Y[4] = {-1.0f, 1.0f, 0.0f, 0.0f};
    float nudge = 0.14f * sinf(k * PI);
    player.x += DIR_X[app->anim.bump_dir] * nudge;
    player.y += DIR_Y[app->anim.bump_dir] * nudge;
  } else if (app->anim.active) {
    player = lerp2(app->anim.player_from, player, k);
    bob = sinf(k * PI);
  }

  draw_player(app, board, player, bob);

  /* Over the player, who often stands right behind the hinted box. */
  if (app->hint_shown && !app->anim.active) {
    draw_hint(app, board, time);
  }
  draw_sparks(app, board);
}

/* ---- Actions ------------------------------------------------------------ */

static void clear_queue(App *app) {
  app->queue_len = 0;
  app->queue_pos = 0;
  app->auto_solving = false;
  solver_job_cancel(app->solve_job);
  app->solve_job = NULL;
}

static void clear_hint(App *app) {
  solver_job_cancel(app->hint_job);
  app->hint_job = NULL;
  app->hint_shown = false;
}

static const char *const STUCK_MESSAGE =
    "Stuck! A red box can't reach a goal - undo to free it";

/* Rechecks for stuck boxes after the position changed. Returns true if the
   position just became stuck. */
static bool refresh_deadlocks(App *app) {
  bool was_stuck = app->dead_count > 0;
  app->dead_count = game_deadlocks(&app->game, app->dead);

  if (app->dead_count == 0 && strcmp(app->message, STUCK_MESSAGE) == 0) {
    /* Freed: the warning no longer applies. */
    app->message_time = 0.0f;
  }

  return !was_stuck && app->dead_count > 0;
}

static void clear_selection(App *app) {
  app->selected = false;
}

void play_stop(App *app) {
  clear_queue(app);
  clear_selection(app);
  app->anim.active = false;
}

static bool queue_running(const App *app) {
  return app->queue_pos < app->queue_len;
}

static bool level_complete(const App *app) {
  return game_is_solved(&app->game) && !app->anim.active && !queue_running(app);
}

void play_load_level(App *app, int level) {
  const char *err = NULL;
  const char *old_tip = app->started ? levels_tip(app->level) : NULL;
  if (!game_load(&app->game, levels_get(level), &err)) {
    fprintf(stderr, "sokobani: level %d is invalid: %s\n", level + 1, err);
    CloseWindow();
    exit(EXIT_FAILURE);
  }

  app->level = level;
  app->pack = levels_pack(level);
  app->started = true;
  app->facing = DIR_DOWN;
  app->complete = false;
  app->all_done = false;
  app->assisted = false;
  app->new_best = false;
  app->zoom = 1.0f;
  app->pan = (Vector2){0.0f, 0.0f};
  app->pull_on = false;
  app->focus = -1;
  memset(&app->anim, 0, sizeof(app->anim));
  clear_particles(app);
  play_stop(app);
  clear_hint(app);
  app->dead_count = 0;
  refresh_deadlocks(app);

  const char *tip = levels_tip(level);
  if (tip != NULL) {
    app_message(app, tip);
  } else if (old_tip != NULL && strcmp(app->message, old_tip) == 0) {
    /* The last level's tip does not apply here. */
    app->message_time = 0.0f;
  }
}

void play_restart(App *app) {
  if (app->game.moves > 0) {
    ui_play(SFX_UNDO);
  }

  play_load_level(app, app->level);
}

static bool all_solved(const App *app) {
  for (int i = 0; i < levels_count(); i++) {
    if (!app->solved[i]) {
      return false;
    }
  }

  return true;
}

static void step_level(App *app, int delta, bool unsolved_only) {
  int count = levels_count();
  /* Only the other levels: landing back on this one would reload it and
     throw away the moves made in it. */
  for (int i = 1; i < count; i++) {
    int level = ((app->level + delta * i) % count + count) % count;
    if (!unsolved_only || !app->solved[level]) {
      play_load_level(app, level);
      return;
    }
  }

  app_message(app, app->solved[app->level] ? "Every level is solved"
                                           : "Every other level is solved");
}

static void next_level(App *app) {
  play_load_level(app, (app->level + 1) % levels_count());
}

static bool read_direction(const App *app, Direction *dir) {
  static const Action ACTIONS[4] = {ACTION_UP, ACTION_DOWN, ACTION_LEFT,
                                    ACTION_RIGHT};
  for (int d = 0; d < 4; d++) {
    if (input_action(&app->settings, ACTIONS[d])) {
      *dir = (Direction)d;
      return true;
    }
  }

  return false;
}

/* How long a step takes at the chosen animation speed. */
static float scaled_duration(const App *app, float duration) {
  static const float FACTOR[SPEED_COUNT] = {1.7f, 1.0f, 0.55f};
  AnimSpeed speed = app->settings.speed;

  return duration * FACTOR[speed >= 0 && speed < SPEED_COUNT ? speed : 1];
}

/* Walking into a wall or a box that will not move. */
static void bump(App *app, Direction move) {
  Direction dir = (Direction)(move & DIR_MASK);
  app->facing = dir;
  if (app->bump_cooldown > 0.0f) {
    return;
  }

  app->bump_cooldown = BUMP_COOLDOWN;
  ui_play(SFX_BUMP);

  if (!app->settings.instant) {
    app->anim = (Animation){.active = true,
                            .duration = scaled_duration(app, BUMP_DURATION),
                            .bump = true,
                            .bump_dir = dir};
  }
}

/* A burst of spray where a box sank. */
static void spawn_splash(App *app, int x, int y, float delay) {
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

static Direction opposite(Direction dir) {
  static const Direction OPPOSITE[4] = {DIR_DOWN, DIR_UP, DIR_RIGHT, DIR_LEFT};
  return OPPOSITE[dir & DIR_MASK];
}

static bool try_move(App *app, Direction move, float duration) {
  Game *game = &app->game;
  Vector2 from = cell_vec(game->player_x, game->player_y);
  Direction dir = (Direction)(move & DIR_MASK);
  app->facing = dir;

  /* The box a push would move, whose color is needed if it sinks. */
  static const int DX[4] = {0, 0, -1, 1};
  static const int DY[4] = {-1, 1, 0, 0};
  int pushed_color =
      game_box(game, game->player_x + DX[dir], game->player_y + DY[dir]);
  MoveResult result = game_move(game, move);
  if (result == MOVE_BLOCKED) {
    return false;
  }

  const GameEvent *event = &game->last;
  /* A slide takes longer, so the box does not shoot off. */
  float length = duration * (1.0f + 0.45f * (float)event->slid) *
                 (event->sank ? 2.6f : 1.0f);
  float arrive = app->settings.instant ? 0.0f : scaled_duration(app, length);
  clear_hint(app);

  if (result == MOVE_PULL) {
    /* Backing away, the player keeps facing the box. */
    app->facing = opposite(dir);
  }

  if (event->coin) {
    ui_play(SFX_FOCUS);
  }

  if (event->doors_changed) {
    ui_play(SFX_TOGGLE);
  }

  if (result == MOVE_PUSH || result == MOVE_PULL) {
    int bx = event->box_to_x;
    int by = event->box_to_y;
    bool goal = !event->sank && game_cell(game, bx, by) == CELL_BOX_ON_GOAL;
    ui_play(goal ? SFX_GOAL : SFX_PUSH);

    if (goal) {
      spawn_goal_burst(app, bx, by, arrive);
    } else if (event->sank) {
      spawn_splash(app, bx, by, arrive * 0.6f);
    }

    if (refresh_deadlocks(app) && !app->auto_solving) {
      ui_play(SFX_ERROR);
      app_message(app, STUCK_MESSAGE);
    }
  }

  if (app->settings.instant) {
    app->anim.active = false;
    return true;
  }

  app->anim.active = true;
  app->anim.bump = false;
  app->anim.t = 0.0f;
  app->anim.duration = scaled_duration(app, length);
  app->anim.player_from = from;
  app->anim.pushed = result == MOVE_PUSH || result == MOVE_PULL;
  app->anim.sank = false;

  if (app->anim.pushed) {
    app->anim.box_x = event->box_to_x;
    app->anim.box_y = event->box_to_y;
    app->anim.box_from = cell_vec(event->box_from_x, event->box_from_y);
    app->anim.sank = event->sank;
    app->anim.sank_color = pushed_color >= 0 ? pushed_color : 0;
  }

  return true;
}

static void start_queue(App *app, int len) {
  app->queue_pos = 0;
  app->queue_len = len > 0 ? len : 0;
}

static void run_queue(App *app) {
  while (queue_running(app) && !app->anim.active) {
    Direction dir = app->queue[app->queue_pos++];
    if (!try_move(app, dir, AUTO_MOVE_DURATION)) {
      clear_queue(app);
      return;
    }

    if (!app->settings.instant) {
      break;
    }
  }

  if (!queue_running(app)) {
    app->auto_solving = false;
  }
}

/* Says why no search was started, or returns false if one can be. */
static bool refuse_search(App *app) {
  if (game_is_solved(&app->game)) {
    return true;
  }

  if (app->dead_count > 0) {
    ui_play(SFX_ERROR);
    app_message(app, "No way out from here - undo the red box first");
    return true;
  }

  return false;
}

static SolverJob *start_search(App *app, const Game *game) {
  SolverJob *job =
      solver_job_start(game, SOLVER_FAST, QUEUE_MAX, SOLVER_DEFAULT_NODES);
  if (job == NULL) {
    ui_play(SFX_ERROR);
    app_message(app, "Not enough memory to search");
  }

  return job;
}

static void poll_solver(App *app) {
  if (app->solve_job == NULL || !solver_job_done(app->solve_job)) {
    return;
  }

  int len = solver_job_finish(app->solve_job, app->queue);
  app->solve_job = NULL;

  if (len <= 0) {
    ui_play(SFX_ERROR);
    app_message(app, "No solution found from this position");
    return;
  }

  clear_hint(app);
  start_queue(app, len);
  app->auto_solving = true;
  app->assisted = true;
  app_message(app, TextFormat("Playing solution: %d moves", len));
}

static void toggle_solver(App *app) {
  if (app->auto_solving || app->solve_job != NULL) {
    clear_queue(app);
    app_message(app, "Solution stopped");
    return;
  }

  if (refuse_search(app)) {
    return;
  }

  clear_selection(app);
  clear_queue(app);
  app->solve_job = start_search(app, &app->game);
}

static void request_hint(App *app) {
  if (app->hint_job != NULL || refuse_search(app)) {
    return;
  }

  if (app->hint_shown) {
    ui_play(SFX_FOCUS);
    if (!app->hint_pull) {
      app_message(app, "Push the highlighted box the way the arrow points");
    } else if (input_touch_seen()) {
      app_message(app, "Pull the highlighted box the way the arrow points "
                       "(turn on Pull)");
    } else {
      app_message(app, "Pull the highlighted box the way the arrow points "
                       "(hold Shift)");
    }
    return;
  }

  clear_selection(app);
  clear_queue(app);
  app->hint_job = start_search(app, &app->game);
}

/* Shows the first push of the hint search's solution. */
static void poll_hint(App *app) {
  static Direction moves[QUEUE_MAX];
  static Game sim;

  if (app->hint_job == NULL || !solver_job_done(app->hint_job)) {
    return;
  }

  int len = solver_job_finish(app->hint_job, moves);
  app->hint_job = NULL;

  if (len <= 0) {
    ui_play(SFX_ERROR);
    app_message(app, "No hint found from this position");
    return;
  }

  sim = app->game;
  for (int i = 0; i < len; i++) {
    MoveResult result = game_move(&sim, moves[i]);
    if (result == MOVE_PUSH || result == MOVE_PULL) {
      app->hint_shown = true;
      app->hint_x = sim.last.box_from_x;
      app->hint_y = sim.last.box_from_y;
      app->hint_dir = (Direction)(moves[i] & DIR_MASK);
      app->hint_pull = result == MOVE_PULL;
      ui_play(SFX_FOCUS);
      return;
    }
  }
}

static void start_par_search(App *app, int level, SolverMode mode) {
  static Game game;

  if (game_load(&game, levels_get(level), NULL)) {
    app->par_job =
        solver_job_start(&game, mode, QUEUE_MAX, SOLVER_DEFAULT_NODES);
    app->par_level = level;
    app->par_mode = mode;
  }
}

/* The pushes in the par search's solution from the start of the level. */
static void record_par(App *app, int len, const Direction *moves);

static void poll_par(App *app) {
  static Direction moves[QUEUE_MAX];

  if (app->par_job == NULL || !solver_job_done(app->par_job)) {
    return;
  }

  int len = solver_job_finish(app->par_job, moves);
  app->par_job = NULL;
  record_par(app, len, moves);

  if (app->par_job == NULL && app->par_waiting_count > 0) {
    int next = app->par_waiting[0];
    app->par_waiting_count--;
    memmove(app->par_waiting, app->par_waiting + 1,
            (size_t)app->par_waiting_count * sizeof(app->par_waiting[0]));
    start_par_search(app, next, SOLVER_FEWEST_PUSHES);
  }
}

/* Records the par from a finished search's moves, or starts the fast search
   when the fewest-pushes one gave up. */
static void record_par(App *app, int len, const Direction *moves) {
  static Game game;

  /* A level too large to find the fewest pushes for still gets the fast
     search's par, which players may beat. */
  if (len < 0 && app->par_mode == SOLVER_FEWEST_PUSHES) {
    start_par_search(app, app->par_level, SOLVER_FAST);
    return;
  }

  if (len <= 0 || !game_load(&game, levels_get(app->par_level), NULL)) {
    return;
  }

  for (int i = 0; i < len; i++) {
    if (game_move(&game, moves[i]) == MOVE_BLOCKED) {
      return;
    }
  }

  app_record_par(app, app->par_level, game.pushes);
}

/* Works out an imported level's par, the fewest pushes that solve it, in
   the background. Built-in levels have theirs in levels_par. */
static void start_par(App *app, int level) {
  if (app->par_job == NULL) {
    start_par_search(app, level, SOLVER_FEWEST_PUSHES);
    return;
  }

  /* Cancelling the running search would lose its level's par for good,
     since par is only searched for on a first solve. */
  if (app->par_level == level) {
    return;
  }

  for (int i = 0; i < app->par_waiting_count; i++) {
    if (app->par_waiting[i] == level) {
      return;
    }
  }

  if (app->par_waiting_count < PAR_WAITING_MAX) {
    app->par_waiting[app->par_waiting_count++] = level;
  }
}

/* True while the par for level is still being worked out. */
static bool par_pending_for(const App *app, int level) {
  if (app->par_job != NULL && app->par_level == level) {
    return true;
  }

  for (int i = 0; i < app->par_waiting_count; i++) {
    if (app->par_waiting[i] == level) {
      return true;
    }
  }

  return false;
}

void play_poll(App *app) {
  poll_solver(app);
  poll_hint(app);
  poll_par(app);
}

void play_shutdown(App *app) {
  clear_queue(app);
  clear_hint(app);
  solver_job_cancel(app->par_job);
  app->par_job = NULL;
  app->par_waiting_count = 0;
}

static void undo(App *app) {
  play_stop(app);
  if (game_undo(&app->game)) {
    ui_play(SFX_UNDO);
    clear_hint(app);
    refresh_deadlocks(app);
  }
}

static void redo(App *app) {
  play_stop(app);
  if (game_redo(&app->game)) {
    ui_play(SFX_UNDO);
    clear_hint(app);
    refresh_deadlocks(app);
  }
}

static void handle_click(App *app, int x, int y) {
  Game *game = &app->game;
  Cell cell = game_cell(game, x, y);

  if (app->selected && app->targets[y][x]) {
    int len = game_push_path(game, app->sel_x, app->sel_y, x, y, app->queue,
                             QUEUE_MAX);
    clear_selection(app);
    clear_queue(app);
    start_queue(app, len);
    return;
  }

  if (is_box_cell(cell)) {
    bool same = app->selected && app->sel_x == x && app->sel_y == y;
    clear_selection(app);
    clear_queue(app);

    if (same) {
      return;
    }

    game_push_targets(game, x, y, app->targets);
    bool movable = false;

    for (int ty = 0; ty < game->height && !movable; ty++) {
      for (int tx = 0; tx < game->width && !movable; tx++) {
        movable = app->targets[ty][tx];
      }
    }

    if (!movable) {
      ui_play(SFX_ERROR);
      app_message(app, "That box can't be moved right now");
      return;
    }

    ui_play(SFX_FOCUS);
    app->selected = true;
    app->sel_x = x;
    app->sel_y = y;
    return;
  }

  clear_selection(app);
  if (cell == CELL_FLOOR || cell == CELL_GOAL) {
    /* Walking can fail (water, a closed door), which leaves no path. */
    clear_queue(app);
    start_queue(app, game_walk_path(game, x, y, app->queue, QUEUE_MAX));
  }
}

static void export_level(App *app) {
  char buf[EXPORT_MAX];
  if (game_export(&app->game, buf, sizeof(buf))) {
    SetClipboardText(buf);
    app_message(app, "Level copied to clipboard");
  }
}

static void set_zoom(App *app, float zoom) {
  zoom = fminf(fmaxf(zoom, ZOOM_MIN), ZOOM_MAX);
  app->pan.x *= zoom / app->zoom;
  app->pan.y *= zoom / app->zoom;
  app->zoom = zoom;
}

static void update_view(App *app) {
  float wheel = GetMouseWheelMove();
  if (wheel > 0.0f || input_action(&app->settings, ACTION_ZOOM_IN)) {
    set_zoom(app, app->zoom * ZOOM_STEP);
  } else if (wheel < 0.0f || input_action(&app->settings, ACTION_ZOOM_OUT)) {
    set_zoom(app, app->zoom / ZOOM_STEP);
  }

  if (input_action(&app->settings, ACTION_RESET_VIEW)) {
    app->zoom = 1.0f;
    app->pan = (Vector2){0.0f, 0.0f};
  }

  if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
    Vector2 delta = GetMouseDelta();
    app->pan.x += delta.x;
    app->pan.y += delta.y;
  }
}

static bool undo_pressed(const App *app) {
  if (IsMouseButtonPressed(MOUSE_BUTTON_SIDE) ||
      IsMouseButtonPressed(MOUSE_BUTTON_BACK)) {
    return true;
  }

  if (ctrl_down()) {
    return !shift_down() && key_hit(KEY_Z);
  }

  return input_action(&app->settings, ACTION_UNDO);
}

static bool redo_pressed(const App *app) {
  if (IsMouseButtonPressed(MOUSE_BUTTON_EXTRA) ||
      IsMouseButtonPressed(MOUSE_BUTTON_FORWARD)) {
    return true;
  }

  if (ctrl_down()) {
    return (shift_down() && key_hit(KEY_Z)) || key_hit(KEY_R) || key_hit(KEY_Y);
  }

  return input_action(&app->settings, ACTION_REDO);
}

/* Keys that work whether or not the level is complete. Returns true if the
   level changed. */
static bool update_commands(App *app) {
  const Settings *keys = &app->settings;
  int level = app->level;
  bool ctrl = ctrl_down();

  if (input_action(keys, ACTION_INSTANT)) {
    app->settings.instant = !app->settings.instant;
    app_settings_changed(app);
    ui_play(SFX_TOGGLE);
    app_message(app, app->settings.instant ? "Instant moves on"
                                           : "Instant moves off");
  }

  if (ctrl && IsKeyPressed(KEY_C)) {
    export_level(app);
  } else if (ctrl && IsKeyPressed(KEY_RIGHT_BRACKET)) {
    step_level(app, 1, true);
  } else if (ctrl && IsKeyPressed(KEY_LEFT_BRACKET)) {
    step_level(app, -1, true);
  } else if (input_action(keys, ACTION_NEXT)) {
    step_level(app, 1, false);
  } else if (input_action(keys, ACTION_PREV)) {
    step_level(app, -1, false);
  } else if (input_action(keys, ACTION_RESTART)) {
    play_restart(app);
  } else if (redo_pressed(app)) {
    redo(app);
  } else if (undo_pressed(app)) {
    undo(app);
  } else if (input_action(keys, ACTION_SOLVE)) {
    toggle_solver(app);
  } else if (input_action(keys, ACTION_HINT)) {
    request_hint(app);
  }

  return app->level != level || app->screen != SCREEN_PLAY;
}

/* Takes one step, a pull while Shift or the left trigger is held or the
   Pull button is on, as long as pulls are left. */
static void step_player(App *app, Direction dir) {
  if ((input_pull_held() || app->pull_on) && app->game.pulls_left > 0) {
    dir = (Direction)(dir | DIR_PULL);
  }

  play_stop(app);
  if (!try_move(app, dir, MOVE_DURATION)) {
    bump(app, dir);
  }

  if (app->game.pulls_left <= 0) {
    app->pull_on = false;
  }
}

static void update(App *app, float dt) {
  if (app->anim.active) {
    app->anim.t += dt;
    if (app->anim.t >= app->anim.duration) {
      app->anim.active = false;
      app->anim.bump = false;
    }
  }

  update_view(app);
  if (IsKeyPressed(KEY_ESCAPE) || input_gamepad_pause()) {
    app_open_overlay(app, OVERLAY_PAUSE);
    return;
  }

  if (IsKeyPressed(KEY_SLASH) || IsKeyPressed(KEY_F1)) {
    app_open_overlay(app, OVERLAY_HELP);
    return;
  }

  if (update_commands(app) || app->complete) {
    return;
  }

  /* Solved, and waiting for the last move's animation before the dialog
     opens: a move made now would count against the result, or push a box
     back off its goal. Queued moves still play out. */
  if (game_is_solved(&app->game)) {
    run_queue(app);
    return;
  }

  Direction dir;
  if (read_direction(app, &dir)) {
    step_player(app, dir);
    return;
  }

  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !ui_mouse_on_widget()) {
    Board board = layout_board(app);
    int x = 0;
    int y = 0;

    if (cell_at(app, &board, GetMousePosition(), &x, &y)) {
      handle_click(app, x, y);
    } else {
      clear_selection(app);
    }
  }

  run_queue(app);
}

static void check_complete(App *app) {
  if (app->complete && !game_is_solved(&app->game)) {
    /* Undo and redo still work on the completion dialog; once they unsolve
       the level, go back to playing it. */
    app->complete = false;
    app->all_done = false;
    app->focus = -1;
    return;
  }

  if (app->complete || !level_complete(app)) {
    return;
  }

  app->complete = true;
  app->new_best = false;

  if (!app->assisted) {
    bool known = app->solved[app->level];
    int par = levels_par(app->level);
    app_record_solution(app, app->game.moves, app->game.pushes, par,
                        app->game.coins_taken);
    /* The dialog cheers a better result, not a first solve. */
    app->new_best = app->new_best && known;

    if (!known && par == 0) {
      start_par(app, app->level);
    }
  }

  app->all_done = all_solved(app);
  app->focus = 0;
  ui_play_fanfare();
  spawn_confetti(app);
}

/* ---- HUD ---------------------------------------------------------------- */

static float stat_card_width(const char *label, const char *value) {
  return fmaxf(ui_text_width(label, TEXT_SMALL, FONT_DISPLAY),
               ui_text_width(value, TEXT_VALUE, FONT_DISPLAY)) +
         36.0f;
}

static float draw_stat_card(float x, float y, const char *label,
                            const char *value, Color value_color) {
  float w = stat_card_width(label, value);
  ui_panel((Rectangle){x, y, w, CARD_H}, UI_GREY);
  ui_text(label, x + 18.0f, y + 11.0f, TEXT_SMALL, FONT_DISPLAY, UI_INK_MUTED);
  ui_text(value, x + 18.0f, y + 29.0f, TEXT_VALUE, FONT_DISPLAY, value_color);

  return w;
}

static void draw_hud(App *app) {
  const Game *game = &app->game;
  const float top = 16.0f;
  const float gap = 10.0f;
  char value[32];

  float x = (float)BOARD_MARGIN;
  UiButton menu = {.icon = ICON_MENU, .color = UI_GREY};

  if (ui_button((Rectangle){x, top, CARD_H, CARD_H}, &menu)) {
    app_open_overlay(app, OVERLAY_PAUSE);
  }

  x += CARD_H + gap;

  int pack = levels_pack(app->level);
  int index = app->level - levels_pack_first(pack);
  snprintf(value, sizeof(value), "%d / %d", index + 1, levels_pack_size(pack));
  char label[LEVELS_NAME_MAX + 8];
  snprintf(label, sizeof(label), "%s", levels_pack_name(pack));

  for (char *c = label; *c != '\0'; c++) {
    if (*c >= 'a' && *c <= 'z') {
      *c = (char)(*c - 'a' + 'A');
    }
  }

  const char *shown = ui_ellipsize(label, TEXT_SMALL, FONT_DISPLAY, 180.0f);
  snprintf(label, sizeof(label), "%s", shown);
  x += draw_stat_card(x, top, label, value, UI_INK) + gap + 4.0f;

  float chip_y = top + 18.0f;
  if (app->solved[app->level]) {
    const float s = 26.0f;
    for (int i = 0; i < 3; i++) {
      ui_icon(i < app->stars[app->level] ? ICON_STAR : ICON_STAR_EMPTY,
              (Rectangle){x, top + (CARD_H - s) / 2.0f, s, s}, WHITE);
      x += s + 2.0f;
    }

    x += 8.0f;
  }

  if (app->solve_job != NULL) {
    x += ui_chip("SOLVING...", x, chip_y, COLOR_TARGET) + 8.0f;
  } else if (app->auto_solving) {
    x += ui_chip("AUTO-PLAY", x, chip_y, COLOR_TARGET) + 8.0f;
  }

  if (app->hint_job != NULL) {
    x += ui_chip("THINKING...", x, chip_y, COLOR_HINT) + 8.0f;
  }

  if (app->dead_count > 0) {
    x += ui_chip("STUCK", x, chip_y, COLOR_STUCK) + 8.0f;
  }

  if (app->settings.instant) {
    ui_chip("INSTANT", x, chip_y, UI_INK_MUTED);
  }

  char moves[16];
  char pushes[16];
  char goals[16];
  snprintf(moves, sizeof(moves), "%d", game->moves);
  snprintf(pushes, sizeof(pushes), "%d", game->pushes);
  snprintf(goals, sizeof(goals), "%d / %d", game_boxes_on_goal(game),
           game->goal_count);
  bool solved = game_is_solved(game);

  float right = ui_screen_width() - (float)BOARD_MARGIN;
  if (game->coin_count > 0) {
    char coins[16];
    snprintf(coins, sizeof(coins), "%d / %d", game->coins_taken,
             game->coin_count);
    right -= stat_card_width("COINS", coins);
    draw_stat_card(right, top, "COINS", coins,
                   game->coins_taken == game->coin_count ? UI_SUCCESS : UI_INK);
    right -= gap;
  }

  if (game->pulls_max > 0) {
    char pulls[16];
    snprintf(pulls, sizeof(pulls), "%d", game->pulls_left);
    right -= stat_card_width("PULLS", pulls);
    draw_stat_card(right, top, "PULLS", pulls,
                   game->pulls_left > 0 ? UI_INK : UI_INK_MUTED);
    right -= gap;
  }

  right -= stat_card_width("PUSHES", pushes);
  draw_stat_card(right, top, "PUSHES", pushes, UI_INK);
  right -= gap + stat_card_width("MOVES", moves);
  draw_stat_card(right, top, "MOVES", moves, UI_INK);
  right -= gap + stat_card_width("BOXES", goals);
  draw_stat_card(right, top, "BOXES", goals, solved ? UI_SUCCESS : UI_INK);

  const char *title = levels_title(app->level);
  if (title != NULL) {
    float cx = ui_screen_width() / 2.0f;
    /* Below the cards, so only the window's width limits it. */
    float avail = ui_screen_width() - 2.0f * (float)BOARD_MARGIN;
    const char *fit = ui_ellipsize(title, TEXT_BODY, FONT_DISPLAY, avail);
    ui_text_centered(fit, cx, top + 74.0f, TEXT_BODY, FONT_DISPLAY,
                     ColorAlpha(UI_WHITE, 0.9f));
  }
}

typedef enum {
  TOOL_UNDO,
  TOOL_REDO,
  TOOL_RESTART,
  TOOL_HINT,
  TOOL_SOLVE,
  TOOL_HELP,
  TOOL_COUNT,
} Tool;

/* Fills widths with each toolbar button's width and returns the total. */
static float tools_width(const UiButton *tools, float *widths, bool keys,
                         float gap) {
  const float key_h = roundf(16.0f * 1.3f);
  float total = gap * (float)(TOOL_COUNT - 1);

  for (int i = 0; i < TOOL_COUNT; i++) {
    const char *key = tools[i].key;
    widths[i] = ui_text_width(tools[i].label, 16.0f, FONT_DISPLAY) + 36.0f;
    if (keys && key != NULL && key[0] != '\0') {
      widths[i] += ui_keycap_width(key, key_h) + 10.0f;
    }

    total += widths[i];
  }

  return total;
}

/* The key shown on a toolbar button, or NULL for an unbound action. */
static const char *tool_key(const App *app, Action action, char *buf,
                            size_t size) {
  snprintf(buf, size, "%s", input_action_key(&app->settings, action));
  return buf[0] != '\0' ? buf : NULL;
}

static void draw_toolbar(App *app) {
  bool solving = app->auto_solving || app->solve_job != NULL;
  char keys[5][16];
  const UiButton tools[TOOL_COUNT] = {
      {.label = "Undo",
       .key = tool_key(app, ACTION_UNDO, keys[0], sizeof(keys[0])),
       .color = UI_GREY,
       .text_size = 16.0f},
      {.label = "Redo",
       .key = tool_key(app, ACTION_REDO, keys[1], sizeof(keys[1])),
       .color = UI_GREY,
       .text_size = 16.0f},
      {.label = "Restart",
       .key = tool_key(app, ACTION_RESTART, keys[2], sizeof(keys[2])),
       .color = UI_GREY,
       .text_size = 16.0f},
      {.label = "Hint",
       .key = tool_key(app, ACTION_HINT, keys[3], sizeof(keys[3])),
       .color = UI_GREY,
       .text_size = 16.0f},
      {.label = solving ? "Stop" : "Solve",
       .key = tool_key(app, ACTION_SOLVE, keys[4], sizeof(keys[4])),
       .color = solving ? UI_YELLOW : UI_BLUE,
       .text_size = 16.0f},
      {.label = "Controls", .key = "?", .color = UI_GREY, .text_size = 16.0f},
  };
  const float gap = 10.0f;
  float widths[TOOL_COUNT];
  /* A narrow window drops the key caps so every button still fits. */
  bool show_keys = tools_width(tools, widths, true, gap) <=
                   ui_screen_width() - 2.0f * (float)BOARD_MARGIN;
  float total = tools_width(tools, widths, show_keys, gap);

  float x = roundf((ui_screen_width() - total) / 2.0f);
  float y = ui_screen_height() - TOOL_H - TOOL_BOTTOM;

  for (int i = 0; i < TOOL_COUNT; i++) {
    UiButton shown = tools[i];
    if (!show_keys) {
      shown.key = NULL;
    }

    if (ui_button((Rectangle){x, y, widths[i], TOOL_H}, &shown)) {
      switch ((Tool)i) {
      case TOOL_UNDO:
        undo(app);
        break;
      case TOOL_REDO:
        redo(app);
        break;
      case TOOL_RESTART:
        play_restart(app);
        break;
      case TOOL_HINT:
        request_hint(app);
        break;
      case TOOL_SOLVE:
        toggle_solver(app);
        break;
      default:
        app_open_overlay(app, OVERLAY_HELP);
        break;
      }
    }

    x += widths[i] + gap;
  }
}

/* An arrow on a D-pad key, pointing in dir, sunk with the key while it is
   held down. */
static void draw_pad_arrow(Rectangle r, Direction dir, bool down) {
  static const float DIR_X[4] = {0.0f, 0.0f, -1.0f, 1.0f};
  static const float DIR_Y[4] = {-1.0f, 1.0f, 0.0f, 0.0f};
  const float depth = 4.0f;
  float sink = down ? depth : 0.0f;
  Vector2 c = {r.x + r.width / 2.0f, r.y + sink + (r.height - depth) / 2.0f};
  float len = r.width * 0.2f;
  float dx = DIR_X[dir];
  float dy = DIR_Y[dir];
  Vector2 tip = {c.x + dx * len, c.y + dy * len};
  Vector2 a = {c.x - dx * len * 0.6f - dy * len,
               c.y - dy * len * 0.6f + dx * len};
  Vector2 b = {c.x - dx * len * 0.6f + dy * len,
               c.y - dy * len * 0.6f - dx * len};
  draw_triangle(tip, a, b, UI_INK);
}

/* True if a held D-pad key should step again: after a pause, then at a
   steady rate, like a held key. */
static bool pad_repeats(float before, float now) {
  float t0 = before - PAD_REPEAT_DELAY;
  float t1 = now - PAD_REPEAT_DELAY;
  return t1 >= 0.0f && (t0 < 0.0f || floorf(t1 / PAD_REPEAT_RATE) >
                                         floorf(t0 / PAD_REPEAT_RATE));
}

/* The D-pad and, in levels with pulls, the Pull button, for touch
   screens. */
static void draw_touch_controls(App *app, bool input, float dt) {
  if (pad_place(app) == PAD_NONE) {
    return;
  }

  /* Solved, and waiting for the last move's animation, as in update. */
  bool active = input && !app->complete && !game_is_solved(&app->game);
  Rectangle pad = pad_rect();
  static const float COL[4] = {1.0f, 1.0f, 0.0f, 2.0f};
  static const float ROW[4] = {0.0f, 2.0f, 1.0f, 1.0f};
  float k = pad_key();
  bool mouse_down = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
  Vector2 mouse = GetMousePosition();

  for (int d = 0; d < 4; d++) {
    Rectangle r = {pad.x + COL[d] * (k + PAD_GAP),
                   pad.y + ROW[d] * (k + PAD_GAP), k, k};
    UiButton key = {.color = UI_GREY};
    bool pressed = ui_button(r, &key);
    bool held = input && mouse_down && CheckCollisionPointRec(mouse, r);
    float before = app->pad_held[d];
    app->pad_held[d] = held ? before + dt : 0.0f;
    draw_pad_arrow(r, (Direction)d, held);

    if (active &&
        (pressed || (held && pad_repeats(before, app->pad_held[d])))) {
      step_player(app, (Direction)d);
    }
  }

  if (app->game.pulls_max <= 0) {
    return;
  }

  Rectangle r = {(float)BOARD_MARGIN, pad.y + k + PAD_GAP, roundf(k * 1.7f), k};
  UiButton pull = {.label = "Pull",
                   .color = app->pull_on ? UI_YELLOW : UI_GREY,
                   .selected = app->pull_on,
                   .text_size = 20.0f};

  if (ui_button(r, &pull) && active) {
    if (app->pull_on) {
      app->pull_on = false;
      ui_play(SFX_TOGGLE);
    } else if (app->game.pulls_left > 0) {
      app->pull_on = true;
      ui_play(SFX_TOGGLE);
      app_message(app, "Pull on: step away from a box to pull it");
    } else {
      ui_play(SFX_ERROR);
      app_message(app, "No pulls left");
    }
  }
}

static void draw_message(const App *app) {
  if (app->message_time <= 0.0f) {
    return;
  }

  float alpha = fminf(1.0f, app->message_time / 0.4f);
  float cx = ui_screen_width() / 2.0f;
  float w = ui_text_width(app->message, TEXT_BODY, FONT_BODY) + 44.0f;
  float y = ui_screen_height() - (float)HUD_BOTTOM - 52.0f;
  if (pad_place(app) == PAD_BELOW) {
    /* Above the touch controls rather than over them. */
    y = pad_rect().y - TEXT_BODY - 32.0f;
  }

  Rectangle r = {roundf(cx - w / 2.0f), y, w, TEXT_BODY + 20.0f};
  ui_fill_rounded(offset_rect(r, 0.0f, 3.0f), r.height / 2.0f,
                  ColorAlpha(UI_SHADOW, alpha));
  ui_fill_rounded(r, r.height / 2.0f, ColorAlpha(UI_INK, 0.95f * alpha));
  ui_text_centered(app->message, cx, r.y + 10.0f, TEXT_BODY, FONT_BODY,
                   ColorAlpha(UI_WHITE, alpha));
}

/* ---- Dialogs ------------------------------------------------------------ */

static void draw_stat_cells(Rectangle body, float y, const char **labels,
                            const char **values, int count) {
  const float cell_w = 128.0f;
  const float gap = 12.0f;
  float x =
      body.x +
      (body.width - (float)count * cell_w - (float)(count - 1) * gap) / 2.0f;
  for (int i = 0; i < count; i++) {
    Rectangle r = {x, y, cell_w, 68.0f};
    ui_fill_rounded(r, 8.0f, ColorAlpha(UI_INK, 0.1f));
    ui_text_centered(labels[i], r.x + cell_w / 2.0f, r.y + 11.0f, TEXT_SMALL,
                     FONT_DISPLAY, UI_INK_MUTED);
    ui_text_centered(values[i], r.x + cell_w / 2.0f, r.y + 31.0f, TEXT_VALUE,
                     FONT_DISPLAY, UI_INK);
    x += cell_w + gap;
  }
}

static void draw_complete(App *app, bool interactive) {
  const char *title = app->all_done ? "All levels solved!" : "Level complete!";
  /* Taller with the coins line under the note. */
  float height = app->game.coin_count > 0 ? 328.0f : 300.0f;
  Rectangle body =
      ui_dialog(540.0f, height, title, app->all_done ? UI_YELLOW : UI_GREEN);
  float cx = body.x + body.width / 2.0f;
  const ProgressRecord *best =
      progress_find(progress_key(levels_get(app->level)));
  bool par_pending = par_pending_for(app, app->level);
  int earned =
      app->assisted || par_pending
          ? 0
          : progress_stars_for(app->game.pushes, best != NULL ? best->par : 0);

  float star = 44.0f;
  for (int i = -1; i <= 1; i++) {
    float lift = i == 0 ? 10.0f : 0.0f;
    float s = i == 0 ? star * 1.25f : star;
    ui_icon(i + 1 < earned ? ICON_STAR : ICON_STAR_EMPTY,
            (Rectangle){cx + (float)i * star * 1.15f - s / 2.0f,
                        body.y - 64.0f - s * 0.55f - lift, s, s},
            WHITE);
  }

  char moves[16];
  char pushes[16];
  char level[32];
  int pack = levels_pack(app->level);
  snprintf(moves, sizeof(moves), "%d", app->game.moves);
  snprintf(pushes, sizeof(pushes), "%d", app->game.pushes);
  snprintf(level, sizeof(level), "%d / %d",
           app->level - levels_pack_first(pack) + 1, levels_pack_size(pack));
  const char *labels[3] = {"LEVEL", "MOVES", "PUSHES"};
  const char *values[3] = {level, moves, pushes};
  draw_stat_cells(body, body.y + 26.0f, labels, values, 3);

  char note[96];
  if (app->assisted) {
    snprintf(note, sizeof(note), "Solved with the solver, so not recorded");
  } else if (best != NULL && par_pending) {
    snprintf(note, sizeof(note),
             "Best %d moves, %d pushes  -  Working out par...", best->moves,
             best->pushes);
  } else if (best != NULL) {
    snprintf(note, sizeof(note), "%sBest %d moves, %d pushes  -  Par %d pushes",
             app->new_best ? "New best!  " : "", best->moves, best->pushes,
             best->par);
  } else {
    note[0] = '\0';
  }

  ui_text_centered(note, cx, body.y + 108.0f, TEXT_BODY, FONT_BODY,
                   UI_INK_MUTED);

  if (app->game.coin_count > 0) {
    char coins[64];
    int best_coins = best != NULL ? best->coins : 0;
    snprintf(coins, sizeof(coins), "Coins %d / %d%s", app->game.coins_taken,
             app->game.coin_count,
             app->game.coins_taken == app->game.coin_count ? "  -  all found!"
             : best_coins > app->game.coins_taken
                 ? TextFormat("  -  best %d", best_coins)
                 : "");
    ui_text_centered(coins, cx, body.y + 134.0f, TEXT_BODY, FONT_BODY,
                     app->game.coins_taken == app->game.coin_count
                         ? UI_SUCCESS
                         : UI_INK_MUTED);
  }

  bool last = app->level + 1 >= levels_count();
  /* Under an overlay, or on the redraw after a screen change, the keys
     belong to something else. */
  bool nav = interactive && app_nav(app, 3);
  UiButton buttons[3] = {
      {.label = last ? "Play again" : "Next level",
       .key = "Enter",
       .color = UI_GREEN,
       .focused = app->focus == 0,
       .text_size = 18.0f},
      {.label = "Replay",
       .icon = ICON_REPEAT,
       .color = UI_GREY,
       .focused = app->focus == 1,
       .text_size = 18.0f},
      {.label = "Levels",
       .color = UI_GREY,
       .focused = app->focus == 2,
       .text_size = 18.0f},
  };
  const float widths[3] = {220.0f, 140.0f, 116.0f};
  float x =
      body.x + (body.width - widths[0] - widths[1] - widths[2] - 20.0f) / 2.0f;
  float y = body.y + body.height - 84.0f;

  for (int i = 0; i < 3; i++) {
    Rectangle r = {roundf(x), y, widths[i], 56.0f};
    if (ui_hover_entered(r)) {
      app->focus = i;
    }

    bool hit = ui_button(r, &buttons[i]) || (nav && app->focus == i);
    x += widths[i] + 10.0f;

    if (!hit) {
      continue;
    }

    if (i == 0) {
      next_level(app);
    } else if (i == 1) {
      play_restart(app);
    } else {
      levels_show(app);
    }

    return;
  }
}

void pause_overlay(App *app) {
  enum { ITEMS = 6 };
  static const char *const LABELS[ITEMS] = {
      "Resume",   "Restart level", "Select level",
      "Settings", "Controls",      "Main menu",
  };
  static const UiColor COLORS[ITEMS] = {UI_BLUE, UI_GREY, UI_GREY,
                                        UI_GREY, UI_GREY, UI_RED};
  const float button_h = 56.0f;
  const float gap = 12.0f;
  Rectangle body =
      ui_dialog(380.0f, 64.0f + 56.0f + (float)ITEMS * (button_h + gap),
                "Paused", UI_BLUE);
  bool nav = app_nav(app, ITEMS);
  float y = body.y + 26.0f;

  for (int i = 0; i < ITEMS; i++) {
    Rectangle r = {body.x + 40.0f, y, body.width - 80.0f, button_h};
    if (ui_hover_entered(r)) {
      app->focus = i;
    }

    UiButton b = {
        .label = LABELS[i], .color = COLORS[i], .focused = app->focus == i};
    bool hit = ui_button(r, &b) || (nav && app->focus == i);
    y += button_h + gap;

    if (!hit) {
      continue;
    }

    app->overlay = OVERLAY_NONE;
    switch (i) {
    case 0:
      break;
    case 1:
      play_restart(app);
      break;
    case 2:
      play_stop(app);
      levels_show(app);
      break;
    case 3:
      app_open_settings(app);
      break;
    case 4:
      app_open_overlay(app, OVERLAY_HELP);
      break;
    default:
      play_stop(app);
      app_show(app, SCREEN_MENU);
      break;
    }

    return;
  }

  if (IsKeyPressed(KEY_ESCAPE)) {
    app->overlay = OVERLAY_NONE;
  }
}

void play_frame(App *app, float dt, bool interactive) {
  if (interactive) {
    update(app, dt);
  }

  update_particles(app, dt);
  if (app->bump_cooldown > 0.0f) {
    app->bump_cooldown -= dt;
  }

  if (app->screen != SCREEN_PLAY) {
    return;
  }

  check_complete(app);
  if (interactive && !app->complete) {
    Board board = layout_board(app);
    int x = 0;
    int y = 0;

    if (hover_cell(app, &board, &x, &y)) {
      Cell cell = game_cell(&app->game, x, y);
      if ((app->selected && app->targets[y][x]) || is_box_cell(cell) ||
          cell == CELL_FLOOR || cell == CELL_GOAL) {
        ui_request_pointer();
      }
    }
  }

  Board board = layout_board(app);
  ui_background();
  draw_board(app, &board, ui_time(), interactive && !app->complete);
  bool hud_input = interactive && !app->complete;
  ui_begin_scaled();
  ui_set_input(hud_input);
  draw_hud(app);
  draw_toolbar(app);
  draw_touch_controls(app, hud_input, dt);
  draw_message(app);
  ui_set_input(interactive);
  ui_end_scaled();
  draw_confetti(app);
  ui_begin_scaled();

  if (app->complete && app->screen == SCREEN_PLAY) {
    draw_complete(app, interactive);
  }

  ui_end_scaled();
}
