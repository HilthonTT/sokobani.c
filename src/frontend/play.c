#include "play.h"

#include "input.h"
#include "play_internal.h"
#include "solver.h"
#include "ui.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { EXPORT_MAX = (GAME_MAX_WIDTH + 1) * GAME_MAX_HEIGHT + 1 };

static const float MOVE_DURATION = 0.09f;
static const float AUTO_MOVE_DURATION = 0.06f;
static const float BUMP_DURATION = 0.12f;
static const float BUMP_COOLDOWN = 0.18f;
static const float ZOOM_STEP = 1.15f;
static const float ZOOM_MIN = 0.25f;
static const float ZOOM_MAX = 4.0f;

/* ---- Actions ------------------------------------------------------------ */

void play_clear_queue(App *app) {
  app->queue_len = 0;
  app->queue_pos = 0;
  app->auto_solving = false;
  solver_job_cancel(app->solve_job);
  app->solve_job = NULL;
}

void play_clear_hint(App *app) {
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

void play_clear_selection(App *app) {
  app->selected = false;
}

void play_stop(App *app) {
  play_clear_queue(app);
  play_clear_selection(app);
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
  play_clear_particles(app);
  play_stop(app);
  play_clear_hint(app);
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

void play_next_level(App *app) {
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

static bool try_move(App *app, Direction move, float duration) {
  Game *game = &app->game;
  Vector2 from = cell_vec(game->player_x, game->player_y);
  Direction dir = (Direction)(move & DIR_MASK);
  app->facing = dir;

  /* The box a push would move, whose color is needed if it sinks. */
  int pushed_color = game_box(game, game->player_x + game_dir_dx(dir),
                              game->player_y + game_dir_dy(dir));
  MoveResult result = game_move(game, move);
  if (result == MOVE_BLOCKED) {
    return false;
  }

  const GameEvent *event = &game->last;
  /* A slide takes longer, so the box does not shoot off. */
  float length = duration * (1.0f + 0.45f * (float)event->slid) *
                 (event->sank ? 2.6f : 1.0f);
  float arrive = app->settings.instant ? 0.0f : scaled_duration(app, length);
  play_clear_hint(app);

  if (result == MOVE_PULL) {
    /* Backing away, the player keeps facing the box. */
    app->facing = game_dir_opposite(dir);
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
      play_spawn_goal_burst(app, bx, by, arrive);
    } else if (event->sank) {
      play_spawn_splash(app, bx, by, arrive * 0.6f);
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

void play_start_queue(App *app, int len) {
  app->queue_pos = 0;
  app->queue_len = len > 0 ? len : 0;
}

static void run_queue(App *app) {
  while (queue_running(app) && !app->anim.active) {
    Direction dir = app->queue[app->queue_pos++];
    if (!try_move(app, dir, AUTO_MOVE_DURATION)) {
      play_clear_queue(app);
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

void play_undo(App *app) {
  play_stop(app);
  if (game_undo(&app->game)) {
    ui_play(SFX_UNDO);
    play_clear_hint(app);
    refresh_deadlocks(app);
  }
}

void play_redo(App *app) {
  play_stop(app);
  if (game_redo(&app->game)) {
    ui_play(SFX_UNDO);
    play_clear_hint(app);
    refresh_deadlocks(app);
  }
}

static void handle_click(App *app, int x, int y) {
  Game *game = &app->game;
  Cell cell = game_cell(game, x, y);

  if (app->selected && app->targets[y][x]) {
    int len = game_push_path(game, app->sel_x, app->sel_y, x, y, app->queue,
                             QUEUE_MAX);
    play_clear_selection(app);
    play_clear_queue(app);
    play_start_queue(app, len);
    return;
  }

  if (play_is_box_cell(cell)) {
    bool same = app->selected && app->sel_x == x && app->sel_y == y;
    play_clear_selection(app);
    play_clear_queue(app);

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

  play_clear_selection(app);
  if (cell == CELL_FLOOR || cell == CELL_GOAL) {
    /* Walking can fail (water, a closed door), which leaves no path. */
    play_clear_queue(app);
    play_start_queue(app, game_walk_path(game, x, y, app->queue, QUEUE_MAX));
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

  if (input_ctrl_down()) {
    return !input_shift_down() && input_key_hit(KEY_Z);
  }

  return input_action(&app->settings, ACTION_UNDO);
}

static bool redo_pressed(const App *app) {
  if (IsMouseButtonPressed(MOUSE_BUTTON_EXTRA) ||
      IsMouseButtonPressed(MOUSE_BUTTON_FORWARD)) {
    return true;
  }

  if (input_ctrl_down()) {
    return (input_shift_down() && input_key_hit(KEY_Z)) ||
           input_key_hit(KEY_R) || input_key_hit(KEY_Y);
  }

  return input_action(&app->settings, ACTION_REDO);
}

/* Keys that work whether or not the level is complete. Returns true if the
   level changed. */
static bool update_commands(App *app) {
  const Settings *keys = &app->settings;
  int level = app->level;
  bool ctrl = input_ctrl_down();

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
    play_redo(app);
  } else if (undo_pressed(app)) {
    play_undo(app);
  } else if (input_action(keys, ACTION_SOLVE)) {
    play_toggle_solver(app);
  } else if (input_action(keys, ACTION_HINT)) {
    play_request_hint(app);
  }

  return app->level != level || app->screen != SCREEN_PLAY;
}

/* Takes one step, a pull while Shift or the left trigger is held or the
   Pull button is on, as long as pulls are left. */
void play_step_player(App *app, Direction dir) {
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
    play_step_player(app, dir);
    return;
  }

  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !ui_mouse_on_widget()) {
    Board board = play_layout_board(app);
    int x = 0;
    int y = 0;

    if (play_cell_at(app, &board, GetMousePosition(), &x, &y)) {
      handle_click(app, x, y);
    } else {
      play_clear_selection(app);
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
      play_start_par(app, app->level);
    }
  }

  app->all_done = all_solved(app);
  app->focus = 0;
  ui_play_fanfare();
  play_spawn_confetti(app);
}

void play_frame(App *app, float dt, bool interactive) {
  if (interactive) {
    update(app, dt);
  }

  play_update_particles(app, dt);
  if (app->bump_cooldown > 0.0f) {
    app->bump_cooldown -= dt;
  }

  if (app->screen != SCREEN_PLAY) {
    return;
  }

  check_complete(app);
  if (interactive && !app->complete) {
    Board board = play_layout_board(app);
    int x = 0;
    int y = 0;

    if (play_hover_cell(app, &board, &x, &y)) {
      Cell cell = game_cell(&app->game, x, y);
      if ((app->selected && app->targets[y][x]) || play_is_box_cell(cell) ||
          cell == CELL_FLOOR || cell == CELL_GOAL) {
        ui_request_pointer();
      }
    }
  }

  Board board = play_layout_board(app);
  ui_background();
  play_draw_board(app, &board, ui_time(), interactive && !app->complete);
  bool hud_input = interactive && !app->complete;
  ui_begin_scaled();
  ui_set_input(hud_input);
  play_draw_hud(app);
  play_draw_toolbar(app);
  play_draw_touch_controls(app, hud_input, dt);
  play_draw_message(app);
  ui_set_input(interactive);
  ui_end_scaled();
  play_draw_confetti(app);
  ui_begin_scaled();

  if (app->complete && app->screen == SCREEN_PLAY) {
    play_draw_complete(app, interactive);
  }

  ui_end_scaled();
}
