#include "play_internal.h"

#include "input.h"
#include "ui.h"
#include "web.h"

#include <math.h>

enum {
  MAX_TILE = 80,
  MIN_TILE = 4,
};

static const Color TINT_STUCK = {255, 150, 150, 255};
static const Color COLOR_ICE = {196, 232, 255, 255};
static const Color COLOR_WATER = {52, 128, 214, 255};
static const Color COLOR_WATER_DEEP = {30, 86, 170, 255};
static const Color COLOR_PLATE = {246, 190, 60, 255};
static const Color COLOR_PLATE_EDGE = {176, 122, 30, 255};

/* Each pack moves through the sprite themes ten levels at a time, so a
   chapter of a pack has its own look. */
enum { LEVELS_PER_THEME = 10 };

static const SpriteTheme *level_theme(int level) {
  int pack = levels_pack(level);
  int chapter = (level - levels_pack_first(pack)) / LEVELS_PER_THEME;
  return &SPRITE_THEMES[(pack + chapter) % SPRITE_THEME_COUNT];
}

static float ease_out(float t) {
  return 1.0f - (1.0f - t) * (1.0f - t);
}

static Vector2 lerp2(Vector2 a, Vector2 b, float t) {
  return (Vector2){a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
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

/* ---- Board -------------------------------------------------------------- */

/* A D-pad key's size on the scaled canvas. In the browser it is about 46
   CSS pixels, a finger's width, however far the canvas is shrunk to fit:
   a phone shrinks it to about half, while a tablet shows it at full size
   and would lose much of its board to larger keys. */
float play_pad_key(void) {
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
  return 3.0f * play_pad_key() + 2.0f * PAD_GAP;
}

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
PadPlace play_pad_place(const App *app) {
  if (!input_touch_seen()) {
    return PAD_NONE;
  }

  return board_fit(&app->game, PAD_BESIDE) >= board_fit(&app->game, PAD_BELOW)
             ? PAD_BESIDE
             : PAD_BELOW;
}

/* On the scaled canvas: the D-pad sits at the right above the toolbar,
   the Pull button at the left, level with the D-pad's middle row. */
Rectangle play_pad_rect(void) {
  float size = pad_size();
  return (Rectangle){ui_screen_width() - (float)BOARD_MARGIN - size,
                     ui_screen_height() - TOOL_H - TOOL_BOTTOM -
                         PAD_ABOVE_TOOLBAR - size,
                     size, size};
}

/* In window pixels: the board is not drawn on the zoomed canvas, but leaves
   room for the HUD and toolbar, which are. */
Board play_layout_board(const App *app) {
  const Game *game = &app->game;
  float hud = ui_scale();
  float hud_top = (float)HUD_TOP * hud;
  PadPlace place = play_pad_place(app);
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

bool play_cell_at(const App *app, const Board *board, Vector2 point, int *x,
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

bool play_is_box_cell(Cell cell) {
  return cell == CELL_BOX || cell == CELL_BOX_ON_GOAL;
}

/* A goal: a diamond for plain boxes, a faint small box of the right color
   (whose pattern tells it apart without color) for colored ones. */
static void draw_goal(const Board *board, int x, int y, int color, float time) {
  ui_sprite(board->theme->goal_floor, cell_rect(board, cell_vec(x, y), 0.0f),
            WHITE);
  float pulse = 0.5f + 0.5f * sinf(time * 3.0f + (float)(x + y));
  Vector2 c = cell_center(board, cell_vec(x, y));

  if (color == COLOR_PLAIN) {
    float size = board->tile * (0.3f + 0.04f * pulse);
    ui_sprite(SPRITE_GOAL_MARK,
              (Rectangle){c.x - size / 2.0f, c.y - size / 2.0f, size, size},
              WHITE);
    return;
  }

  float size = board->tile * (0.46f + 0.04f * pulse);
  ui_sprite(SPRITE_BOX[color],
            (Rectangle){c.x - size / 2.0f, c.y - size / 2.0f, size, size},
            ColorAlpha(WHITE, 0.6f));
}

static void draw_ice(const Board *board, int x, int y) {
  Rectangle r = cell_rect(board, cell_vec(x, y), 0.0f);
  ui_sprite(SPRITE_FLOOR, r, COLOR_ICE);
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
  ui_sprite(board->theme->floor, cell_rect(board, cell_vec(x, y), 0.0f), WHITE);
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
  ui_sprite(board->theme->floor, cell_rect(board, cell_vec(x, y), 0.0f), WHITE);
  float t = board->tile;
  ui_stroke_rounded(cell_rect(board, cell_vec(x, y), t * 0.08f), t * 0.08f,
                    fmaxf(1.5f, t * 0.05f), ColorAlpha(UI_INK, 0.35f));
}

static void draw_closed_door(const Board *board, int x, int y) {
  float t = board->tile;
  Rectangle r = cell_rect(board, cell_vec(x, y), t * 0.04f);
  ui_sprite(SPRITE_DOOR, r, WHITE);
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
  ui_sprite(SPRITE_COIN,
            (Rectangle){c.x - size / 2.0f, c.y - size / 2.0f + bob, size, size},
            WHITE);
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
  ui_sprite(src, (Rectangle){c.x - w / 2.0f, c.y - h / 2.0f, w, h}, WHITE);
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

bool play_hover_cell(const App *app, const Board *board, int *x, int *y) {
  if (ui_mouse_on_widget() ||
      !play_cell_at(app, board, GetMousePosition(), x, y)) {
    return false;
  }

  Cell cell = game_cell(&app->game, *x, *y);

  return cell != CELL_VOID && cell != CELL_WALL;
}

static void draw_hover(const App *app, const Board *board) {
  int x = 0;
  int y = 0;

  if (!play_hover_cell(app, board, &x, &y)) {
    return;
  }

  Rectangle r = cell_rect(board, cell_vec(x, y), board->tile * 0.05f);
  ui_stroke_rounded(r, board->tile * 0.14f, fmaxf(1.5f, board->tile * 0.03f),
                    ColorAlpha(WHITE, 0.45f));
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

void play_draw_triangle(Vector2 a, Vector2 b, Vector2 c, Color color) {
  /* raylib only fills counter-clockwise triangles; drawing both windings
     fills it whichever way round the points are. */
  DrawTriangle(a, b, c, color);
  DrawTriangle(a, c, b, color);
}

/* An arrow from the hinted box towards the cell it should be pushed to. */
static void draw_hint(const App *app, const Board *board, float time) {
  float pulse = 0.5f + 0.5f * sinf(time * 5.0f);
  float tile = board->tile;
  Rectangle r =
      cell_rect(board, cell_vec(app->hint_x, app->hint_y), -tile * 0.04f);
  ui_stroke_rounded(r, tile * 0.16f, fmaxf(2.5f, tile * 0.06f),
                    ColorAlpha(COLOR_HINT, 0.65f + 0.35f * pulse));

  float dx = (float)game_dir_dx(app->hint_dir);
  float dy = (float)game_dir_dy(app->hint_dir);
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
  play_draw_triangle(tip, (Vector2){base.x + side.x, base.y + side.y},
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
          ui_sprite(board->theme->floor, r, WHITE);
        }
        break;
      case FLOOR_PLAIN:
        ui_sprite(board->theme->floor, r, WHITE);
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
  ui_sprite(done ? SPRITE_BOX_DONE[color] : SPRITE_BOX[color], r,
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

void play_draw_board(const App *app, const Board *board, float time,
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
      } else if (play_is_box_cell(cell)) {
        draw_tile_shadow(board, cell_vec(x, y), board->tile * 0.04f);
      }
    }
  }

  for (int y = 0; y < game->height; y++) {
    for (int x = 0; x < game->width; x++) {
      Cell cell = game_cell(game, x, y);
      if (cell == CELL_WALL) {
        ui_sprite(board->theme->wall, cell_rect(board, cell_vec(x, y), 0.0f),
                  WHITE);
      } else if (closed_door(game, x, y)) {
        draw_closed_door(board, x, y);
      }

      if (!play_is_box_cell(cell)) {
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
    float nudge = 0.14f * sinf(k * PI);
    player.x += (float)game_dir_dx(app->anim.bump_dir) * nudge;
    player.y += (float)game_dir_dy(app->anim.bump_dir) * nudge;
  } else if (app->anim.active) {
    player = lerp2(app->anim.player_from, player, k);
    bob = sinf(k * PI);
  }

  draw_player(app, board, player, bob);

  /* Over the player, who often stands right behind the hinted box. */
  if (app->hint_shown && !app->anim.active) {
    draw_hint(app, board, time);
  }
  play_draw_sparks(app, board);
}
