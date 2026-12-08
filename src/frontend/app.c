#include "app.h"

#include "input.h"
#include "play.h"
#include "progress.h"
#include "ui.h"
#include "web.h"

#include <raylib.h>
#include <stdio.h>
#include <stdlib.h>

static const float MESSAGE_DURATION = 2.5f;

void app_message(App *app, const char *text) {
  snprintf(app->message, sizeof(app->message), "%s", text);
  app->message_time = MESSAGE_DURATION;
}

/* The per-user data folder, such as ~/.local/share/sokobani. */
static void data_dir(char *out, size_t size) {
#if WEB_BUILD
  /* Mounted over the browser's storage by web_init. */
  snprintf(out, size, "/sokobani");
#elif defined(_WIN32)
  const char *base = getenv("APPDATA");
  snprintf(out, size, "%s\\sokobani", base != NULL ? base : ".");
#else
  const char *xdg = getenv("XDG_DATA_HOME");
  const char *home = getenv("HOME");

  if (xdg != NULL && xdg[0] != '\0') {
    snprintf(out, size, "%s/sokobani", xdg);
  } else {
#if defined(__APPLE__)
    snprintf(out, size, "%s/Library/Application Support/sokobani",
             home != NULL ? home : ".");
#else
    snprintf(out, size, "%s/.local/share/sokobani", home != NULL ? home : ".");
#endif
  }
#endif
}

void app_data_path(char *out, size_t size, const char *name) {
  char dir[PATH_MAX_LEN];
  data_dir(dir, sizeof(dir));
#if defined(_WIN32)
  snprintf(out, size, "%s\\%s", dir, name);
#else
  snprintf(out, size, "%s/%s", dir, name);
#endif
}

/* Makes the data folder for a save to path. Returns false if saving is
   off, which an empty path means. */
static bool prepare_save(const char *path) {
  if (path[0] == '\0') {
    return false;
  }

  char dir[PATH_MAX_LEN];
  data_dir(dir, sizeof(dir));
  MakeDirectory(dir);
  return true;
}

/* Keeps a good save in the browser's storage, or says that it failed. */
static void finish_save(App *app, bool saved, const char *failure) {
  if (saved) {
    web_persist();
  } else {
    app_message(app, failure);
  }
}

/* Turns saving off for a file this version cannot read, rather than
   overwrite it. */
static void refuse_file(char *path, const char *kind) {
  fprintf(stderr,
          "sokobani: %s is not a %s file this version can read; "
          "%s will not be saved\n",
          path, kind, kind);
  path[0] = '\0';
}

static void sync_level(App *app, int level) {
  const ProgressRecord *record = progress_find(progress_key(levels_get(level)));
  app->solved[level] = record != NULL;
  app->stars[level] = (unsigned char)progress_stars(record);
}

/* Lowers a built-in level's stored par to the known fewest pushes. Earlier
   versions stored the solver's first solution, which was sometimes longer.
   Returns true if the record changed. */
static bool fix_builtin_par(int level) {
  int par = levels_par(level);
  uint64_t key = progress_key(levels_get(level));
  const ProgressRecord *record = progress_find(key);

  if (par <= 0 || record == NULL || record->par <= par) {
    return false;
  }

  progress_record(key, record->moves, record->pushes, par);
  return true;
}

static void save_progress(App *app) {
  if (prepare_save(app->progress_path)) {
    finish_save(app, progress_save(app->progress_path),
                "Could not save your progress");
  }
}

void app_sync_progress(App *app) {
  bool changed = false;
  for (int i = app->synced; i < levels_count(); i++) {
    changed = fix_builtin_par(i) || changed;
    sync_level(app, i);
  }

  app->synced = levels_count();

  if (changed) {
    save_progress(app);
  }
}

void app_record_solution(App *app, int moves, int pushes, int par, int coins) {
  uint64_t key = progress_key(levels_get(app->level));
  app->new_best = progress_record(key, moves, pushes, par);
  bool more_coins = progress_record_coins(key, coins);
  sync_level(app, app->level);

  if (app->new_best || more_coins) {
    save_progress(app);
  }
}

void app_record_par(App *app, int level, int par) {
  uint64_t key = progress_key(levels_get(level));
  const ProgressRecord *record = progress_find(key);
  if (record == NULL || par <= 0 || par >= record->par) {
    return;
  }

  progress_record(key, record->moves, record->pushes, par);
  sync_level(app, level);
  save_progress(app);
}

void app_load_saves(App *app) {
  app_data_path(app->progress_path, sizeof(app->progress_path), "progress.txt");
  if (!progress_load(app->progress_path)) {
    refuse_file(app->progress_path, "progress");
  }

  app_data_path(app->settings_path, sizeof(app->settings_path), "settings.txt");
  if (!settings_load(&app->settings, app->settings_path)) {
    refuse_file(app->settings_path, "settings");
  }
}

void app_apply_settings(const App *app) {
  ui_set_sound(!app->settings.muted);
  ui_set_volume((float)app->settings.volume / (float)SETTINGS_VOLUME_MAX);
}

void app_settings_changed(App *app) {
  app_apply_settings(app);
  if (prepare_save(app->settings_path)) {
    finish_save(app, settings_save(&app->settings, app->settings_path),
                "Could not save your settings");
  }
}

void app_toggle_fullscreen(App *app) {
  ToggleBorderlessWindowed();
  app->settings.fullscreen = IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE);
  app_settings_changed(app);
}

void app_open_settings(App *app) {
  app->settings_back = app->screen;
  app->overlay = OVERLAY_NONE;
  app->rebind_action = -1;
  app_show(app, SCREEN_SETTINGS);
}

void app_show(App *app, Screen screen) {
  app->screen = screen;
  app->overlay = OVERLAY_NONE;
  app->focus = screen == SCREEN_PLAY ? -1 : 0;
}

void app_open_overlay(App *app, Overlay overlay) {
  app->overlay = overlay;
  app->focus = 0;

  if (overlay == OVERLAY_PAUSE) {
    play_stop(app);
  }
}

void app_import(App *app, const char *text, const char *name) {
  int first = -1;
  int added = levels_import(text, name, &first);

  if (first < 0) {
    ui_play(SFX_ERROR);
    app_message(app, "No levels found");
    return;
  }

  play_load_level(app, first);
  app_show(app, SCREEN_PLAY);

  if (added == 0) {
    app_message(app, "Those levels are already loaded");
  } else {
    app_message(
        app, TextFormat("Imported %d level%s", added, added == 1 ? "" : "s"));
  }
}

void app_paste(App *app, bool from_key) {
  if (!WEB_BUILD) {
    app_import(app, GetClipboardText(), "Clipboard");
  } else if (!from_key) {
    /* Ctrl+V reaches the browser build as a paste event, so only a button
       has to ask for the clipboard. */
    web_request_paste();
  }
}

bool app_nav(App *app, int count) {
  int focus = app->focus;
  if (input_key_hit(KEY_DOWN) || input_key_hit(KEY_RIGHT) ||
      input_key_hit(KEY_S) || input_key_hit(KEY_D)) {
    focus = focus < 0 ? 0 : (focus + 1) % count;
  } else if (input_key_hit(KEY_UP) || input_key_hit(KEY_LEFT) ||
             input_key_hit(KEY_W) || input_key_hit(KEY_A)) {
    focus = focus <= 0 ? count - 1 : focus - 1;
  }

  if (focus != app->focus) {
    app->focus = focus;
    ui_play(SFX_FOCUS);
  }

  if (input_confirm_pressed()) {
    if (app->focus < 0) {
      app->focus = 0;
    }

    return true;
  }

  return false;
}
