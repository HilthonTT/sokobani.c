#include "app.h"
#include "input.h"
#include "launch.h"
#include "levels.h"
#include "menus.h"
#include "play.h"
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
  app_load_saves(app);
#endif
  app_apply_settings(app);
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
