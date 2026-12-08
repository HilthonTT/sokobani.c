#include "play_internal.h"

#include "input.h"
#include "play.h"
#include "solver.h"
#include "ui.h"

#include <string.h>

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

  play_clear_hint(app);
  play_start_queue(app, len);
  app->auto_solving = true;
  app->assisted = true;
  app_message(app, TextFormat("Playing solution: %d moves", len));
}

void play_toggle_solver(App *app) {
  if (app->auto_solving || app->solve_job != NULL) {
    play_clear_queue(app);
    app_message(app, "Solution stopped");
    return;
  }

  if (refuse_search(app)) {
    return;
  }

  play_clear_selection(app);
  play_clear_queue(app);
  app->solve_job = start_search(app, &app->game);
}

void play_request_hint(App *app) {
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

  play_clear_selection(app);
  play_clear_queue(app);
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

/* Works out an imported level's par, the fewest pushes that solve it, in
   the background. Built-in levels have theirs in levels_par. */
void play_start_par(App *app, int level) {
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
bool play_par_pending_for(const App *app, int level) {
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
  play_clear_queue(app);
  play_clear_hint(app);
  solver_job_cancel(app->par_job);
  app->par_job = NULL;
  app->par_waiting_count = 0;
}
