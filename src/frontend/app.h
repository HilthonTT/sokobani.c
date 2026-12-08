#ifndef SOKOBANI_APP_H
#define SOKOBANI_APP_H

#include "game.h"
#include "levels.h"
#include "settings.h"
#include "solver.h"

#include <raylib.h>
#include <stdbool.h>
#include <stddef.h>

enum {
  QUEUE_MAX = 8192,
  PACK_FILES_MAX = 64,
  PATH_MAX_LEN = 512,
  PARTICLES_MAX = 384,
  PAR_WAITING_MAX = 16,
};

typedef enum {
  SCREEN_MENU,
  SCREEN_LEVELS,
  SCREEN_CUSTOM,
  SCREEN_SETTINGS,
  SCREEN_PLAY,
} Screen;

typedef enum {
  OVERLAY_NONE,
  OVERLAY_PAUSE,
  OVERLAY_HELP,
} Overlay;

typedef struct {
  bool active;
  float t;
  float duration;
  Vector2 player_from;
  bool pushed;
  int box_x;
  int box_y;
  Vector2 box_from;
  /* The box sank into the water at (box_x, box_y), and is gone from the
     game: it is drawn sinking until the animation ends. */
  bool sank;
  int sank_color;
  /* Walked into a wall: the player nudges towards it and back. */
  bool bump;
  Direction bump_dir;
} Animation;

/* A spark from a box landing on a goal, in board cells, or a piece of
   confetti for a solved level, in window pixels. */
typedef struct {
  Vector2 pos;
  Vector2 vel;
  float delay;
  float life;
  float max_life;
  float size;
  float spin;
  float angle;
  Color color;
  bool confetti;
} Particle;

/* An XSB file found in a levels folder. */
typedef struct {
  char path[PATH_MAX_LEN];
  char name[LEVELS_NAME_MAX];
  int levels;
} PackFile;

typedef struct {
  Screen screen;
  Overlay overlay;
  /* Keyboard focus in the current screen or overlay, -1 for none. */
  int focus;
  bool quit;
  bool started;
  /* Saved progress for each loaded level, kept in step with progress.h by
     app_sync_progress. */
  bool solved[LEVELS_MAX];
  unsigned char stars[LEVELS_MAX];
  int synced;
  /* Where progress is saved, empty to not save it. */
  char progress_path[PATH_MAX_LEN];
  Settings settings;
  /* Where settings are saved, empty to not save them. */
  char settings_path[PATH_MAX_LEN];

  /* Playing */
  Game game;
  int level;
  Direction facing;
  Animation anim;
  bool complete;
  bool all_done;
  /* The solver played moves in this attempt, so it is not recorded. */
  bool assisted;
  bool new_best;
  Direction queue[QUEUE_MAX];
  int queue_len;
  int queue_pos;
  bool auto_solving;
  /* Background searches: the full solution for Tab, the next push for a
     hint, and the par for a level just solved for the first time. */
  SolverJob *solve_job;
  SolverJob *hint_job;
  SolverJob *par_job;
  int par_level;
  SolverMode par_mode;
  /* Levels solved while another par search was running, searched next. */
  int par_waiting[PAR_WAITING_MAX];
  int par_waiting_count;
  bool hint_shown;
  int hint_x;
  int hint_y;
  Direction hint_dir;
  bool hint_pull;
  /* The touch controls' Pull button is on: moves pull while pulls last. */
  bool pull_on;
  /* How long each touch D-pad arrow has been held, for repeats. */
  float pad_held[4];
  /* Boxes that can no longer reach a goal. */
  GameMask dead;
  int dead_count;
  bool selected;
  int sel_x;
  int sel_y;
  GameMask targets;
  float zoom;
  Vector2 pan;
  Particle particles[PARTICLES_MAX];
  int particle_count;
  float bump_cooldown;

  /* Level select */
  int pack;
  int page;

  /* Settings */
  Screen settings_back;
  int settings_tab;
  /* The binding waiting for a key press, or -1. */
  int rebind_action;
  int rebind_slot;

  /* Custom levels */
  PackFile files[PACK_FILES_MAX];
  int file_count;
  int file_page;
  char folder[PATH_MAX_LEN];
  /* The levels folder is being opened in the file manager. */
  bool opening;

  char message[96];
  float message_time;
} App;

void app_message(App *app, const char *text);

/* The path of the file or folder name in the per-user data folder, such
   as ~/.local/share/sokobani. */
void app_data_path(char *out, size_t size, const char *name);

/* Sets where progress and settings are saved and loads them. A file this
   version cannot read is left alone, and that kind is not saved. */
void app_load_saves(App *app);

/* Applies the sound settings. */
void app_apply_settings(const App *app);

/* Reads saved progress for levels loaded since the last call. */
void app_sync_progress(App *app);

/* Records a solution of the current level and saves progress. */
void app_record_solution(App *app, int moves, int pushes, int par, int coins);

/* Lowers the stored par of level to par if that is fewer pushes, and saves
   progress. */
void app_record_par(App *app, int level, int par);

/* Saves the settings and applies sound and volume. */
void app_settings_changed(App *app);

void app_toggle_fullscreen(App *app);

/* Opens the settings screen; Back returns to the current screen. */
void app_open_settings(App *app);

/* Switches screen and resets keyboard focus. */
void app_show(App *app, Screen screen);

void app_open_overlay(App *app, Overlay overlay);

/* Imports XSB text into the pack named name and starts its first level. */
void app_import(App *app, const char *text, const char *name);

/* Imports levels from the clipboard. from_key is set for Ctrl+V, which the
   browser build gets as a paste event instead. */
void app_paste(App *app, bool from_key);

/* Arrow-key and Enter navigation over count stacked items. Returns true if
   the focused item was activated. */
bool app_nav(App *app, int count);

#endif
