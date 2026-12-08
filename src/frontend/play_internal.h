#ifndef SOKOBANI_PLAY_INTERNAL_H
#define SOKOBANI_PLAY_INTERNAL_H

/* Shared between the parts of the play screen: play.c (moves, input and
   the frame), play_board.c (layout and drawing of the board), play_fx.c
   (sparks and confetti), play_search.c (solver, hints and par) and
   play_hud.c (HUD, toolbar, touch controls and dialogs). */

#include "app.h"
#include "sprites.h"

#include <raylib.h>
#include <stdbool.h>

enum {
  HUD_TOP = 96,
  HUD_BOTTOM = 84,
  BOARD_MARGIN = 24,
};

#define TOOL_H 48.0f
/* The toolbar's distance from the bottom of the window. */
#define TOOL_BOTTOM 22.0f
/* The touch controls: a D-pad of three by three keys and a Pull button. */
#define PAD_GAP 6.0f
#define PAD_ABOVE_TOOLBAR 16.0f

#define COLOR_TARGET ((Color){246, 170, 60, 255})
#define COLOR_HINT ((Color){96, 180, 255, 255})
#define COLOR_STUCK ((Color){232, 72, 72, 255})

/* Where the board is drawn, in window pixels. */
typedef struct {
  float tile;
  float x;
  float y;
  const SpriteTheme *theme;
} Board;

typedef enum { PAD_NONE, PAD_BESIDE, PAD_BELOW } PadPlace;

static inline Vector2 cell_vec(int x, int y) {
  return (Vector2){(float)x, (float)y};
}

static inline Rectangle offset_rect(Rectangle r, float dx, float dy) {
  return (Rectangle){r.x + dx, r.y + dy, r.width, r.height};
}

/* ---- play.c -------------------------------------------------------------- */

void play_clear_queue(App *app);

void play_clear_hint(App *app);

void play_clear_selection(App *app);

/* Starts playing the first len moves in app->queue. */
void play_start_queue(App *app, int len);

void play_undo(App *app);

void play_redo(App *app);

/* Takes one step, a pull while Shift or the left trigger is held or the
   Pull button is on, as long as pulls are left. */
void play_step_player(App *app, Direction dir);

void play_next_level(App *app);

/* ---- play_board.c -------------------------------------------------------- */

Board play_layout_board(const App *app);

/* The cell under point, if it is on the board. */
bool play_cell_at(const App *app, const Board *board, Vector2 point, int *x,
                  int *y);

/* The floor cell under the mouse, if no widget is in the way. */
bool play_hover_cell(const App *app, const Board *board, int *x, int *y);

bool play_is_box_cell(Cell cell);

void play_draw_board(const App *app, const Board *board, float time,
                     bool interactive);

/* A filled triangle, whichever way round its points go. */
void play_draw_triangle(Vector2 a, Vector2 b, Vector2 c, Color color);

/* The size of a D-pad key on the scaled canvas. */
float play_pad_key(void);

/* Where the touch controls go, or PAD_NONE before the screen is touched. */
PadPlace play_pad_place(const App *app);

/* The D-pad's square on the scaled canvas. */
Rectangle play_pad_rect(void);

/* ---- play_fx.c ----------------------------------------------------------- */

void play_spawn_goal_burst(App *app, int x, int y, float delay);

void play_spawn_splash(App *app, int x, int y, float delay);

void play_spawn_confetti(App *app);

void play_update_particles(App *app, float dt);

void play_clear_particles(App *app);

void play_draw_sparks(const App *app, const Board *board);

void play_draw_confetti(const App *app);

/* ---- play_search.c ------------------------------------------------------- */

/* Starts the solver, or stops the solution it is playing. */
void play_toggle_solver(App *app);

void play_request_hint(App *app);

void play_start_par(App *app, int level);

bool play_par_pending_for(const App *app, int level);

/* ---- play_hud.c ---------------------------------------------------------- */

void play_draw_hud(App *app);

void play_draw_toolbar(App *app);

void play_draw_touch_controls(App *app, bool input, float dt);

void play_draw_message(const App *app);

void play_draw_complete(App *app, bool interactive);

#endif
