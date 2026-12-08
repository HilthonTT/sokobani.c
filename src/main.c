#include "app.h"
#include "input.h"
#include "launch.h"
#include "levels.h"
#include "menus.h"
#include "play.h"
#include "progress.h"
#include "settings.h"
#include "textfile.h"
#include "ui.h"
#include "web.h"

#include <raylib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef SOKOBANI_CAPTURE
#include "capture.h"
#endif

#if WEB_BUILD
#include <emscripten.h>
#endif

enum {
  WINDOW_WIDTH = 1024,
  WINDOW_HEIGHT = 768,
  MIN_WIDTH = 800,
  MIN_HEIGHT = 600,
};

static const float MESSAGE_DURATION = 2.5f;

void app_message(App *app, const char *text) {
  snprintf(app->message, sizeof(app->message), "%s", text);
  app->message_time = MESSAGE_DURATION;
}

void app_data_dir(char *out, size_t size) {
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

static void save_progress(App *app);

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

static void save_progress(App *app) {
  if (app->progress_path[0] == '\0') {
    return;
  }

  char dir[PATH_MAX_LEN];
  app_data_dir(dir, sizeof(dir));
  MakeDirectory(dir);

  if (progress_save(app->progress_path)) {
    web_persist();
  } else {
    app_message(app, "Could not save your progress");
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

#ifndef SOKOBANI_CAPTURE
static void load_progress(App *app) {
  char dir[PATH_MAX_LEN - 16];
  app_data_dir(dir, sizeof(dir));
#if defined(_WIN32)
  snprintf(app->progress_path, sizeof(app->progress_path), "%s\\progress.txt",
           dir);
#else
  snprintf(app->progress_path, sizeof(app->progress_path), "%s/progress.txt",
           dir);
#endif

  if (!progress_load(app->progress_path)) {
    fprintf(stderr,
            "sokobani: %s is not a progress file this version can read; "
            "progress will not be saved\n",
            app->progress_path);
    app->progress_path[0] = '\0';
  }
}

static void load_settings(App *app) {
  char dir[PATH_MAX_LEN - 16];
  app_data_dir(dir, sizeof(dir));
#if defined(_WIN32)
  snprintf(app->settings_path, sizeof(app->settings_path), "%s\\settings.txt",
           dir);
#else
  snprintf(app->settings_path, sizeof(app->settings_path), "%s/settings.txt",
           dir);
#endif

  if (!settings_load(&app->settings, app->settings_path)) {
    fprintf(stderr,
            "sokobani: %s is not a settings file this version can read; "
            "settings will not be saved\n",
            app->settings_path);
    app->settings_path[0] = '\0';
  }
}
#endif

static void apply_settings(const App *app) {
  ui_set_sound(!app->settings.muted);
  ui_set_volume((float)app->settings.volume / (float)SETTINGS_VOLUME_MAX);
}

void app_settings_changed(App *app) {
  apply_settings(app);
  if (app->settings_path[0] == '\0') {
    return;
  }

  char dir[PATH_MAX_LEN];
  app_data_dir(dir, sizeof(dir));
  MakeDirectory(dir);

  if (settings_save(&app->settings, app->settings_path)) {
    web_persist();
  } else {
    app_message(app, "Could not save your settings");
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

/* Imports text pasted or picked in the browser. */
static void import_from_browser(App *app) {
  char name[64];
  char *text = web_take_import(name, sizeof(name));
  if (text == NULL) {
    return;
  }

  if (text[0] == '\0' && strcmp(name, "Clipboard") == 0) {
    ui_play(SFX_ERROR);
    app_message(app, "Could not read the clipboard - press Ctrl+V instead");
  } else {
    app_import(app, text, name);
  }

  free(text);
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

static void import_dropped_files(App *app) {
  FilePathList files = LoadDroppedFiles();
  for (unsigned int i = 0; i < files.count; i++) {
    char *text = textfile_read(files.paths[i], TEXTFILE_MAX, true);
    if (text == NULL) {
      ui_play(SFX_ERROR);
      app_message(app, "Could not read that file");
      continue;
    }

    app_import(app, text, GetFileNameWithoutExt(files.paths[i]));
    free(text);
  }

  UnloadDroppedFiles(files);
}

static void update_global(App *app) {
  if (input_gamepad_connected()) {
    app_message(app, "Controller connected");
  }

  /* While a key is being rebound, every key press belongs to that. */
  if (app->rebind_action >= 0) {
    return;
  }

  if (IsKeyPressed(KEY_F11)) {
    app_toggle_fullscreen(app);
  }

  if (input_action(&app->settings, ACTION_SOUND)) {
    app->settings.muted = !app->settings.muted;
    app_settings_changed(app);
    ui_play(SFX_TOGGLE);
    app_message(app, app->settings.muted ? "Sound off" : "Sound on");
  }

  /* Handled here alone, on every screen: an import switches to the play
     screen, which would otherwise see the same key press this frame. */
  if (input_ctrl_down() && IsKeyPressed(KEY_V) &&
      app->overlay == OVERLAY_NONE) {
    app_paste(app, true);
  }

  if (IsFileDropped()) {
    import_dropped_files(app);
  }

  import_from_browser(app);
}

/* Picks up the result of opening the levels folder in the background. */
static void poll_launch(App *app) {
  LaunchState state = launch_poll();
  if (state == LAUNCH_RUNNING) {
    return;
  }

  if (state == LAUNCH_FAILED) {
    SetClipboardText(app->folder);
    ui_play(SFX_ERROR);
    app_message(app, "Could not open the folder - its path is copied");
  }

  app->opening = false;
}

static void draw_screen(App *app, float dt, bool interactive) {
  ui_set_input(interactive);
  /* The menus are laid out for the design size and zoomed to fill a larger
     window. The play screen sizes its board itself and zooms only its HUD. */
  if (app->screen != SCREEN_PLAY) {
    ui_begin_scaled();
  }

  switch (app->screen) {
  case SCREEN_MENU:
    menu_screen(app, interactive);
    break;
  case SCREEN_LEVELS:
    levels_screen(app, interactive);
    break;
  case SCREEN_CUSTOM:
    custom_screen(app, interactive);
    break;
  case SCREEN_SETTINGS:
    settings_screen(app, interactive);
    break;
  default:
    play_frame(app, dt, interactive);
    break;
  }

  ui_end_scaled();
}

/* The screen gets input only if no overlay was open when the frame began;
   an overlay opened during the frame starts taking input on the next one, so
   the key that opened it does not also close it. */
static void frame(App *app, float dt) {
  /* The gamepad works the menus and dialogs through their keys, and plays
     through actions. */
  bool menu = app->screen != SCREEN_PLAY || app->overlay != OVERLAY_NONE ||
              app->complete;
  input_update(dt, menu, app->overlay == OVERLAY_PAUSE);
  ui_begin_frame(dt);
  play_poll(app);
  poll_launch(app);
  app_sync_progress(app);
  if (app->message_time > 0.0f) {
    app->message_time -= dt;
  }

  Overlay overlay = app->overlay;
  bool interactive = overlay == OVERLAY_NONE;

  if (interactive) {
    update_global(app);
  }

  BeginDrawing();
  ClearBackground(UI_BG_BOTTOM);
  Screen screen = app->screen;
  draw_screen(app, dt, interactive);

  if (app->screen != screen) {
    /* The screen changed part way through drawing; draw the new one so the
       frame is not left half-drawn. */
    draw_screen(app, 0.0f, false);
  }

  ui_set_input(true);
  ui_begin_scaled();
  if (app->screen != SCREEN_PLAY && app->message_time > 0.0f) {
    /* Screens other than play show messages at the bottom too. */
    float alpha = app->message_time < 0.4f ? app->message_time / 0.4f : 1.0f;
    float w = ui_text_width(app->message, TEXT_BODY, FONT_BODY) + 44.0f;
    Rectangle r = {(ui_screen_width() - w) / 2.0f, ui_screen_height() - 100.0f,
                   w, TEXT_BODY + 20.0f};
    ui_fill_rounded(r, r.height / 2.0f, ColorAlpha(UI_INK, 0.95f * alpha));
    ui_text_centered(app->message, ui_screen_width() / 2.0f, r.y + 10.0f,
                     TEXT_BODY, FONT_BODY, ColorAlpha(UI_WHITE, alpha));
  }

  if (overlay != OVERLAY_NONE && app->overlay == overlay) {
    if (overlay == OVERLAY_PAUSE) {
      pause_overlay(app);
    } else {
      help_overlay(app);
    }
  }

  ui_end_scaled();
#ifdef SOKOBANI_CAPTURE
  capture_frame();
#endif
  EndDrawing();
  SetMouseCursor(ui_wants_pointer() ? MOUSE_CURSOR_POINTING_HAND
                                    : MOUSE_CURSOR_DEFAULT);
}

/* Loads the saved progress and settings and opens the first screen: level
   if it is not -1, and then the levels in the file at import_path if it is
   not NULL. Returns false if that file cannot be read. */
static bool start(App *app, int level, const char *import_path) {
#ifndef SOKOBANI_CAPTURE
  /* Capture builds record the README media from a fresh start and leave the
     player's progress alone. */
  load_progress(app);
  load_settings(app);
#endif
  apply_settings(app);
  /* A browser only allows fullscreen in answer to a key press or click. */
  if (app->settings.fullscreen && !WEB_BUILD) {
    ToggleBorderlessWindowed();
  }

  app_sync_progress(app);

  app_show(app, SCREEN_MENU);
  if (level >= 0) {
    play_load_level(app, level);
    app_show(app, SCREEN_PLAY);
  }

  if (import_path != NULL) {
    /* Not regular_only, so a pipe such as <(cmd) can be played. */
    char *text = textfile_read(import_path, TEXTFILE_MAX, false);
    if (text == NULL) {
      fprintf(stderr, "sokobani: cannot read %s\n", import_path);
      return false;
    }

    app_import(app, text, GetFileNameWithoutExt(import_path));
    free(text);
  }

  return true;
}

#if WEB_BUILD
/* One frame of the browser build, which waits for the saved files to load
   from the browser's storage before it starts. */
/* Fits the canvas to the browser window. A window smaller than the game's
   minimum size, such as a phone's, gets a canvas drawn at the minimum size
   or larger, with the window's shape, and shrunk to fit by the browser, so
   none of the game is cut off; raylib's touch positions and GLFW's mouse
   positions both allow for that shrinking. The size goes to raylib through
   GLFW, which otherwise goes on scaling mouse positions by the window size
   it last knew. Fullscreen is left to GLFW, which sizes the canvas to the
   screen itself. */
static void sync_window_size(void) {
  static int synced_w = 0;
  static int synced_h = 0;
  static int synced_view_w = 0;
  static int synced_view_h = 0;

  if (IsWindowFullscreen() || IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE)) {
    synced_view_w = 0;
    synced_view_h = 0;
    return;
  }

  /* raylib's own resize handler also sets the canvas to this size. */
  int view_w = web_view_width();
  int view_h = web_view_height();

  if (view_w <= 0 || view_h <= 0) {
    return;
  }

  const double min_w = MIN_WIDTH;
  const double min_h = MIN_HEIGHT;
  double zoom = 1.0;
  if (zoom * view_w < min_w) {
    zoom = min_w / view_w;
  }
  if (zoom * view_h < min_h) {
    zoom = min_h / view_h;
  }

  int w = (int)(view_w * zoom + 0.5);
  int h = (int)(view_h * zoom + 0.5);

  if (w == synced_w && h == synced_h && view_w == synced_view_w &&
      view_h == synced_view_h && w == GetScreenWidth() &&
      h == GetScreenHeight()) {
    return;
  }

  SetWindowSize(w, h);
  /* After SetWindowSize, which clears the canvas's CSS size. */
  web_show_canvas(view_w, view_h);
  synced_w = w;
  synced_h = h;
  synced_view_w = view_w;
  synced_view_h = view_h;
}

static void web_frame(void *arg) {
  static bool started = false;
  App *app = arg;

  sync_window_size();

  if (!started) {
    if (!web_storage_is_ready()) {
      BeginDrawing();
      ClearBackground(UI_BG_BOTTOM);
      EndDrawing();
      return;
    }

    start(app, -1, NULL);
    started = true;
  }

  frame(app, GetFrameTime());
}
#endif

static void usage(FILE *stream) {
  fprintf(stream,
          "usage: sokobani [LEVEL | FILE.xsb]\n"
          "Push every box onto a goal. With no arguments the game opens on\n"
          "its menu. LEVEL (1-%d) starts that level; a FILE is read as XSB\n"
          "levels and play starts at its first level.\n",
          levels_count());
}

int main(int argc, char **argv) {
  static App app;
  int level = -1;
  KeyBindings keys;

  input_defaults(keys);
  settings_reset(&app.settings, &keys[0][0]);
  app.rebind_action = -1;
  const char *import_path = NULL;

  int args = argc;
#ifdef SOKOBANI_CAPTURE
  const char *script = NULL;

  if (argc >= 3 && strcmp(argv[1], "--capture") == 0) {
    script = argv[2];
    argv += 2;
    args -= 2;
  }
#endif
  if (args > 2) {
    usage(stderr);
    return EXIT_FAILURE;
  }

  if (args == 2) {
    if (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
      usage(stdout);
      return EXIT_SUCCESS;
    }

    char *end = NULL;
    long n = strtol(argv[1], &end, 10);

    if (end != argv[1] && *end == '\0') {
      if (n < 1 || n > levels_count()) {
        usage(stderr);
        return EXIT_FAILURE;
      }

      level = (int)n - 1;
    } else {
      import_path = argv[1];
    }
  }

  SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);
  SetTraceLogLevel(LOG_ERROR);
  InitWindow(WINDOW_WIDTH, WINDOW_HEIGHT, "Sokobani");
  /* In a browser the window can be smaller than this, and sync_window_size
     scales the canvas down to fit it instead. */
  if (!WEB_BUILD) {
    SetWindowMinSize(MIN_WIDTH, MIN_HEIGHT);
  }
  SetTargetFPS(60);
  SetExitKey(KEY_NULL);
  ui_load();

#if WEB_BUILD
  /* The browser runs the frames; main returns, and the game keeps going. */
  (void)level;
  (void)import_path;
  web_init();
  emscripten_set_main_loop_arg(web_frame, &app, 0, true);
  return EXIT_SUCCESS;
#else
  if (!start(&app, level, import_path)) {
    ui_unload();
    CloseWindow();
    return EXIT_FAILURE;
  }

#ifdef SOKOBANI_CAPTURE
  if (script != NULL && !capture_start(script)) {
    ui_unload();
    CloseWindow();
    return EXIT_FAILURE;
  }
#endif
  while (!WindowShouldClose() && !app.quit) {
    float dt = GetFrameTime();
#ifdef SOKOBANI_CAPTURE
    if (!capture_step(&dt)) {
      break;
    }
#endif
    frame(&app, dt);
  }

  play_shutdown(&app);
  ui_unload();
  CloseWindow();
  levels_free();

  return EXIT_SUCCESS;
#endif
}
