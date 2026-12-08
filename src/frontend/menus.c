#include "menus.h"

#include "input.h"
#include "launch.h"
#include "play.h"
#include "sprites.h"
#include "textfile.h"
#include "ui.h"
#include "web.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
  GRID_COLS = 6,
  GRID_ROWS = 4,
  GRID_PAGE = GRID_COLS * GRID_ROWS,
  FILES_PAGE = 5,
};

static void screen_title(const char *title, float y) {
  ui_text_shadowed(
      title,
      (ui_screen_width() - ui_text_width(title, TEXT_TITLE, FONT_DISPLAY)) /
          2.0f,
      y, TEXT_TITLE, FONT_DISPLAY, UI_WHITE);
}

/* A "Back" button in the top-left corner. Returns true if it, or Escape,
   was pressed. */
static bool back_button(void) {
  UiButton b = {.label = "Back",
                .icon = ICON_ARROW_LEFT,
                .color = UI_GREY,
                .text_size = 18.0f};
  bool hit = ui_button((Rectangle){24.0f, 20.0f, 132.0f, 52.0f}, &b);

  return hit || IsKeyPressed(KEY_ESCAPE);
}

static void draw_hints(const char *const *keys, const char *const *actions,
                       int count) {
  const float h = 26.0f;
  float total = 0.0f;

  for (int i = 0; i < count; i++) {
    total += ui_keycap_width(keys[i], h) + 8.0f +
             ui_text_width(actions[i], TEXT_BODY, FONT_BODY) + 24.0f;
  }

  total -= 24.0f;
  float x = roundf((ui_screen_width() - total) / 2.0f);
  float y = ui_screen_height() - 44.0f;

  for (int i = 0; i < count; i++) {
    x += ui_keycap(keys[i], x, y, h) + 8.0f;
    ui_text(actions[i], x, y + 3.0f, TEXT_BODY, FONT_BODY,
            ColorAlpha(UI_WHITE, 0.85f));
    x += ui_text_width(actions[i], TEXT_BODY, FONT_BODY) + 24.0f;
  }
}

/* ---- Main menu ---------------------------------------------------------- */

/* A row of tiles under the logo: the player pushing a crate towards a goal,
   on a loop. */
static void draw_scene(float cx, float y, float tile, float time) {
  enum { TILES = 8 };
  const SpriteTheme *theme = &SPRITE_THEMES[0];
  float x0 = roundf(cx - tile * (float)TILES / 2.0f);

  for (int i = 0; i < TILES; i++) {
    Rectangle r = {x0 + (float)i * tile, y, tile, tile};
    if (i == 0 || i == TILES - 1) {
      ui_fill_rounded((Rectangle){r.x + 3.0f, r.y + 6.0f, tile, tile}, 6.0f,
                      UI_SHADOW);
      ui_sprite(theme->wall, r, WHITE);
    } else {
      ui_sprite(i == TILES - 2 ? theme->goal_floor : theme->floor, r, WHITE);
    }
  }

  /* The crate travels from tile 2 to the goal on tile 6, then rests. */
  const float period = 5.0f;
  float t = fmodf(time, period);
  float travel = fminf(t / 3.2f, 1.0f);
  float step = floorf(travel * 4.0f);
  float frac = travel * 4.0f - step;
  float eased = step + (1.0f - (1.0f - frac) * (1.0f - frac));

  if (travel >= 1.0f) {
    eased = 4.0f;
  }

  float box_x = x0 + (2.0f + eased) * tile;
  bool done = travel >= 1.0f;
  ui_fill_rounded((Rectangle){box_x + 4.0f, y + 6.0f, tile - 4.0f, tile - 2.0f},
                  6.0f, UI_SHADOW);
  ui_sprite(done ? SPRITE_BOX_DONE[COLOR_PLAIN] : SPRITE_BOX[COLOR_PLAIN],
            (Rectangle){box_x, y, tile, tile}, WHITE);

  Rectangle src =
      SPRITE_PLAYER[DIR_RIGHT][done || fmodf(t, 0.4f) < 0.2f ? 0 : 1];
  float scale = tile / 64.0f;
  float w = src.width * scale;
  float h = src.height * scale;
  float px = box_x - tile / 2.0f;
  DrawEllipse((int)px, (int)(y + tile / 2.0f + h * 0.42f), w * 0.36f, h * 0.1f,
              UI_SHADOW);
  ui_sprite(src, (Rectangle){px - w / 2.0f, y + tile / 2.0f - h / 2.0f, w, h},
            WHITE);
}

static void draw_logo(float cx, float y) {
  const char *logo = "SOKOBANI";
  float w = ui_text_width(logo, TEXT_LOGO, FONT_DISPLAY);
  float x = roundf(cx - w / 2.0f);
  ui_text(logo, x, y + 7.0f, TEXT_LOGO, FONT_DISPLAY, ColorAlpha(BLACK, 0.25f));
  ui_text(logo, x, y + 4.0f, TEXT_LOGO, FONT_DISPLAY, (Color){38, 48, 60, 255});
  ui_text(logo, x, y, TEXT_LOGO, FONT_DISPLAY, UI_WHITE);
  ui_text_centered("A box-pushing puzzle game", cx, y + TEXT_LOGO + 8.0f,
                   TEXT_BODY + 4.0f, FONT_BODY, ColorAlpha(UI_WHITE, 0.8f));
}

typedef enum {
  MENU_PLAY,
  MENU_LEVELS,
  MENU_CUSTOM,
  MENU_SETTINGS,
  MENU_HELP,
  MENU_QUIT,
  MENU_COUNT,
} MenuItem;

static int first_unsolved(const App *app) {
  for (int i = 0; i < levels_count(); i++) {
    if (!app->solved[i]) {
      return i;
    }
  }

  return 0;
}

static void menu_activate(App *app, MenuItem item) {
  switch (item) {
  case MENU_PLAY:
    if (app->started) {
      app->screen = SCREEN_PLAY;
      app->focus = app->complete ? 0 : -1;
    } else {
      play_load_level(app, first_unsolved(app));
      app_show(app, SCREEN_PLAY);
    }
    break;
  case MENU_LEVELS:
    levels_show(app);
    break;
  case MENU_CUSTOM:
    custom_scan(app);
    app_show(app, SCREEN_CUSTOM);
    break;
  case MENU_SETTINGS:
    app_open_settings(app);
    break;
  case MENU_HELP:
    app_open_overlay(app, OVERLAY_HELP);
    break;
  default:
    app->quit = true;
    break;
  }
}

void menu_screen(App *app, bool interactive) {
  ui_background();
  float sw = ui_screen_width();
  float sh = ui_screen_height();
  float cx = sw / 2.0f;
  bool roomy = sh >= 700.0f;
  float tile = roomy ? 56.0f : 44.0f;

  float y = roundf(sh * (roomy ? 0.07f : 0.04f));
  draw_logo(cx, y);
  y += TEXT_LOGO + 52.0f;
  draw_scene(cx, y, tile, ui_time());
  y += tile + (roomy ? 40.0f : 24.0f);

  static const char *const LABELS[MENU_COUNT] = {
      "Play", "Select level", "Custom levels", "Settings", "Controls", "Quit",
  };
  static const UiColor COLORS[MENU_COUNT] = {UI_BLUE, UI_GREY, UI_GREY,
                                             UI_GREY, UI_GREY, UI_RED};
  /* A browser tab is closed, not quit. */
  const int menu_count = WEB_BUILD ? MENU_QUIT : MENU_COUNT;
  bool nav = interactive && app_nav(app, menu_count);
  const float button_h = roomy ? 54.0f : 46.0f;
  const float gap = roomy ? 12.0f : 8.0f;

  for (int i = 0; i < menu_count; i++) {
    Rectangle r = {roundf(cx - 170.0f), y, 340.0f, button_h};
    const char *label = LABELS[i];

    if (i == MENU_PLAY && app->started) {
      label = "Continue";
    }

    UiButton b = {.label = label,
                  .color = COLORS[i],
                  .focused = interactive && app->focus == i,
                  .icon = i == MENU_PLAY ? ICON_PLAY : ICON_NONE,
                  .text_size = 22.0f};
    if (ui_hover_entered(r) && app->focus != i) {
      app->focus = i;
      ui_play(SFX_FOCUS);
    }

    if (ui_button(r, &b) || (nav && app->focus == i)) {
      menu_activate(app, (MenuItem)i);
    }

    y += button_h + gap;
  }

  char sound_key[16];
  snprintf(sound_key, sizeof(sound_key), "%s",
           input_action_key(&app->settings, ACTION_SOUND));
  UiButton sound = {.label = app->settings.muted ? "Sound off" : "Sound on",
                    .key = sound_key[0] != '\0' ? sound_key : NULL,
                    .color = UI_GREY,
                    .text_size = 16.0f};
  if (ui_button((Rectangle){24.0f, sh - 70.0f, 172.0f, 48.0f}, &sound)) {
    app->settings.muted = !app->settings.muted;
    app_settings_changed(app);
    ui_play(SFX_TOGGLE);
  }

  const char *credit = "Art, font & sounds by Kenney.nl";
  ui_text(credit, sw - 24.0f - ui_text_width(credit, TEXT_BODY, FONT_BODY),
          sh - 52.0f, TEXT_BODY, FONT_BODY, ColorAlpha(UI_WHITE, 0.6f));

  if (interactive && IsKeyPressed(KEY_ESCAPE) && !WEB_BUILD) {
    app->quit = true;
  }
}

/* ---- Level select ------------------------------------------------------- */

void levels_show(App *app) {
  app->pack = app->started ? levels_pack(app->level) : 0;
  app->page = -1;
  app_show(app, SCREEN_LEVELS);
}

static int solved_in_pack(const App *app, int pack, int *stars) {
  int first = levels_pack_first(pack);
  int count = 0;
  *stars = 0;

  for (int i = 0; i < levels_pack_size(pack); i++) {
    count += app->solved[first + i] ? 1 : 0;
    *stars += app->stars[first + i];
  }

  return count;
}

static void draw_pack_tabs(App *app, float y) {
  const float h = 46.0f;
  const float gap = 8.0f;
  int count = levels_pack_count();
  float widths[LEVELS_PACK_MAX];
  float total = 0.0f;

  for (int i = 0; i < count; i++) {
    const char *name =
        ui_ellipsize(levels_pack_name(i), 16.0f, FONT_DISPLAY, 160.0f);
    widths[i] = ui_text_width(name, 16.0f, FONT_DISPLAY) + 36.0f;
    total += widths[i] + gap;
  }

  total -= gap;
  /* Start from the selected tab if they don't all fit. */
  float avail = ui_screen_width() - 48.0f;
  int start = 0;

  while (start < app->pack && start + 1 < count && total > avail) {
    total -= widths[start] + gap;
    start++;
  }

  float x = roundf((ui_screen_width() - fminf(total, avail)) / 2.0f);
  for (int i = start; i < count; i++) {
    if (x + widths[i] > ui_screen_width() - 24.0f) {
      break;
    }

    UiButton b = {
        .label = ui_ellipsize(levels_pack_name(i), 16.0f, FONT_DISPLAY, 160.0f),
        .color = i == app->pack ? UI_BLUE : UI_GREY,
        .text_size = 16.0f};
    if (ui_button((Rectangle){x, y, widths[i], h}, &b) && i != app->pack) {
      app->pack = i;
      app->page = 0;
      app->focus = 0;
    }

    x += widths[i] + gap;
  }
}

static void levels_keys(App *app, int size, int pages) {
  int page_first = app->page * GRID_PAGE;
  int on_page = size - page_first < GRID_PAGE ? size - page_first : GRID_PAGE;
  int focus = app->focus;

  if (focus < 0 || focus >= on_page) {
    focus = 0;
  }

  int moved = focus;
  if (input_key_hit(KEY_RIGHT) || input_key_hit(KEY_D)) {
    moved++;
  } else if (input_key_hit(KEY_LEFT) || input_key_hit(KEY_A)) {
    moved--;
  } else if (input_key_hit(KEY_DOWN) || input_key_hit(KEY_S)) {
    moved += GRID_COLS;
  } else if (input_key_hit(KEY_UP) || input_key_hit(KEY_W)) {
    moved -= GRID_COLS;
  }

  if (moved != focus || app->focus < 0) {
    if (app->focus >= 0) {
      ui_play(SFX_FOCUS);
    }

    if (moved < 0 && app->page > 0) {
      app->page--;
      moved = GRID_PAGE - 1;
    } else if (moved >= on_page && app->page + 1 < pages) {
      app->page++;
      moved -= GRID_PAGE;

      if (moved < 0) {
        moved = 0;
      }
    }

    int max = size - app->page * GRID_PAGE;
    max = max < GRID_PAGE ? max : GRID_PAGE;

    if (moved < 0) {
      moved = 0;
    } else if (moved >= max) {
      moved = max - 1;
    }

    app->focus = moved;
  }

  if (input_key_hit(KEY_PAGE_DOWN) && app->page + 1 < pages) {
    app->page++;
    app->focus = 0;
  } else if (input_key_hit(KEY_PAGE_UP) && app->page > 0) {
    app->page--;
    app->focus = 0;
  }

  int packs = levels_pack_count();
  if (IsKeyPressed(KEY_RIGHT_BRACKET) || IsKeyPressed(KEY_TAB)) {
    app->pack = (app->pack + 1) % packs;
    app->page = 0;
    app->focus = 0;
  } else if (IsKeyPressed(KEY_LEFT_BRACKET)) {
    app->pack = (app->pack + packs - 1) % packs;
    app->page = 0;
    app->focus = 0;
  }
}

void levels_screen(App *app, bool interactive) {
  ui_background();
  float sw = ui_screen_width();
  float sh = ui_screen_height();

  if (app->pack < 0 || app->pack >= levels_pack_count()) {
    app->pack = 0;
  }

  int first = levels_pack_first(app->pack);
  int size = levels_pack_size(app->pack);
  int pages = (size + GRID_PAGE - 1) / GRID_PAGE;

  if (app->page < 0) {
    /* Open on the page holding the current level. */
    int current = app->level - first;
    bool here = app->started && current >= 0 && current < size;
    app->page = here ? current / GRID_PAGE : 0;
    app->focus = here ? current % GRID_PAGE : 0;
  }

  if (app->page >= pages) {
    app->page = pages > 0 ? pages - 1 : 0;
  }

  screen_title("Select level", 28.0f);
  char progress[64];
  int stars = 0;
  int solved_count = solved_in_pack(app, app->pack, &stars);
  snprintf(progress, sizeof(progress), "%d / %d solved, %d / %d stars",
           solved_count, size, stars, 3 * size);
  ui_text(progress, sw - 24.0f - ui_text_width(progress, TEXT_BODY, FONT_BODY),
          38.0f, TEXT_BODY, FONT_BODY, ColorAlpha(UI_WHITE, 0.8f));
  if (interactive && back_button()) {
    app_show(app, SCREEN_MENU);
    return;
  }

  if (!interactive) {
    UiButton b = {.label = "Back", .icon = ICON_ARROW_LEFT, .color = UI_GREY};
    ui_button((Rectangle){24.0f, 20.0f, 132.0f, 52.0f}, &b);
  }

  draw_pack_tabs(app, 96.0f);
  if (interactive) {
    levels_keys(app, size, pages);
  }

  /* Fit the grid between the tabs and the page controls. */
  const float gap = 14.0f;
  float top = 164.0f;
  float bottom = sh - 140.0f;
  float cell = fminf(96.0f, (bottom - top - gap * (float)(GRID_ROWS - 1)) /
                                (float)GRID_ROWS);
  cell = fminf(cell,
               (sw - 48.0f - gap * (float)(GRID_COLS - 1)) / (float)GRID_COLS);
  cell = floorf(cell);
  /* Center a page that does not fill a whole row. */
  int on_page = size - app->page * GRID_PAGE;
  int cols = on_page < GRID_COLS ? (on_page > 0 ? on_page : 1) : GRID_COLS;
  float grid_w = cell * (float)cols + gap * (float)(cols - 1);
  float gx = roundf((sw - grid_w) / 2.0f);
  bool activate = interactive && input_confirm_pressed();

  for (int i = 0; i < GRID_PAGE; i++) {
    int index = app->page * GRID_PAGE + i;
    if (index >= size) {
      break;
    }

    int level = first + index;
    int col = i % GRID_COLS;
    int row = i / GRID_COLS;
    Rectangle r = {gx + (float)col * (cell + gap),
                   top + (float)row * (cell + gap), cell, cell};
    bool solved = app->solved[level];
    bool current = app->started && level == app->level;
    char label[16];
    snprintf(label, sizeof(label), "%d", index + 1);
    UiButton b = {.label = label,
                  .color = solved ? UI_GREEN : (current ? UI_BLUE : UI_GREY),
                  .focused = interactive && app->focus == i,
                  .selected = current,
                  .text_size = cell >= 80.0f ? TEXT_VALUE : TEXT_BUTTON};
    if (ui_hover_entered(r)) {
      app->focus = i;
    }

    bool hit = ui_button(r, &b) || (activate && app->focus == i);
    if (solved) {
      float s = roundf(cell * 0.26f);
      float sx = r.x + (r.width - 3.0f * s) / 2.0f;
      for (int k = 0; k < 3; k++) {
        ui_icon(k < app->stars[level] ? ICON_STAR : ICON_STAR_EMPTY,
                (Rectangle){sx + (float)k * s, r.y + r.height - s * 0.6f, s, s},
                WHITE);
      }
    }

    if (hit) {
      play_load_level(app, level);
      app_show(app, SCREEN_PLAY);
      return;
    }
  }

  float py = sh - 124.0f;
  if (pages > 1) {
    char page[40];
    snprintf(page, sizeof(page), "Page %d / %d", app->page + 1, pages);
    float cx = sw / 2.0f;
    ui_text_centered(page, cx, py + 16.0f, TEXT_BODY, FONT_DISPLAY, UI_WHITE);
    UiButton prev = {.icon = ICON_ARROW_LEFT, .color = UI_BLUE};
    UiButton next = {.icon = ICON_ARROW_RIGHT, .color = UI_BLUE};

    if (app->page > 0 &&
        ui_button((Rectangle){cx - 170.0f, py, 64.0f, 52.0f}, &prev)) {
      app->page--;
      app->focus = 0;
    }

    if (app->page + 1 < pages &&
        ui_button((Rectangle){cx + 106.0f, py, 64.0f, 52.0f}, &next)) {
      app->page++;
      app->focus = 0;
    }
  }

  static const char *const KEYS[] = {"Arrows", "Enter", "Tab", "Esc"};
  static const char *const ACTIONS[] = {"Choose", "Play", "Next pack", "Back"};
  draw_hints(KEYS, ACTIONS, 4);
}

/* ---- Custom levels ------------------------------------------------------ */

static void user_folder(char *out, size_t size) {
  char dir[PATH_MAX_LEN - 16];
  app_data_dir(dir, sizeof(dir));
#if defined(_WIN32)
  snprintf(out, size, "%s\\levels", dir);
#else
  snprintf(out, size, "%s/levels", dir);
#endif
}

static void scan_folder(App *app, const char *folder) {
  if (!DirectoryExists(folder)) {
    return;
  }

  FilePathList list = LoadDirectoryFilesEx(folder, ".xsb;.sok;.txt", false);
  for (unsigned int i = 0; i < list.count && app->file_count < PACK_FILES_MAX;
       i++) {
    char *text = textfile_read(list.paths[i], TEXTFILE_MAX, true);
    if (text == NULL) {
      continue;
    }

    int levels = levels_count_text(text);
    free(text);

    if (levels == 0) {
      continue;
    }

    PackFile *file = &app->files[app->file_count++];
    snprintf(file->path, sizeof(file->path), "%s", list.paths[i]);
    snprintf(file->name, sizeof(file->name), "%s",
             GetFileNameWithoutExt(list.paths[i]));
    file->levels = levels;
  }

  UnloadDirectoryFiles(list);
}

static int compare_files(const void *a, const void *b) {
  return strcmp(((const PackFile *)a)->name, ((const PackFile *)b)->name);
}

void custom_scan(App *app) {
  app->file_count = 0;
  app->file_page = 0;
  user_folder(app->folder, sizeof(app->folder));
  scan_folder(app, "levels");

  if (strcmp(app->folder, "levels") != 0) {
    scan_folder(app, app->folder);
  }

  qsort(app->files, (size_t)app->file_count, sizeof(app->files[0]),
        compare_files);
}

static int loaded_pack(const char *name) {
  for (int i = LEVELS_BUILTIN_PACKS; i < levels_pack_count(); i++) {
    if (strcmp(levels_pack_name(i), name) == 0) {
      return i;
    }
  }

  return -1;
}

static void open_file(App *app, const PackFile *file) {
  char *text = textfile_read(file->path, TEXTFILE_MAX, true);
  if (text == NULL) {
    ui_play(SFX_ERROR);
    app_message(app, "Could not read that file");
    return;
  }

  int first = -1;
  int added = levels_import(text, file->name, &first);
  free(text);

  if (first < 0) {
    ui_play(SFX_ERROR);
    app_message(app, "No levels found in that file");
    return;
  }

  app->pack = levels_pack(first);
  app->page = 0;
  app_show(app, SCREEN_LEVELS);

  if (added > 0) {
    app_message(app, TextFormat("Loaded %d level%s from %s", added,
                                added == 1 ? "" : "s", file->name));
  }
}

static void draw_file_row(Rectangle r, const PackFile *file, bool focused,
                          bool *hit) {
  int pack = loaded_pack(file->name);
  UiButton b = {.label = "", .color = UI_GREY, .focused = focused};
  *hit = ui_button(r, &b);
  bool down = CheckCollisionPointRec(GetMousePosition(), r) &&
              IsMouseButtonDown(MOUSE_BUTTON_LEFT);
  float y = r.y + (down ? 4.0f : 0.0f);
  float face_h = r.height - 4.0f;

  char count[32];
  snprintf(count, sizeof(count), "%d level%s", file->levels,
           file->levels == 1 ? "" : "s");
  float count_w = ui_text_width(count, TEXT_BODY, FONT_BODY);
  float right = r.x + r.width - 20.0f;

  if (pack >= 0) {
    ui_icon(ICON_CHECK,
            (Rectangle){right - 22.0f, y + face_h / 2.0f - 10.0f, 22.0f, 20.0f},
            UI_SUCCESS);
    right -= 34.0f;
  }

  ui_text(count, right - count_w, y + (face_h - TEXT_BODY) / 2.0f, TEXT_BODY,
          FONT_BODY, UI_INK_MUTED);
  const char *name = ui_ellipsize(file->name, TEXT_BUTTON, FONT_DISPLAY,
                                  right - count_w - r.x - 44.0f);
  ui_text(name, r.x + 20.0f, y + (face_h - TEXT_BUTTON) / 2.0f, TEXT_BUTTON,
          FONT_DISPLAY, UI_INK);
}

typedef enum {
  CUSTOM_PASTE = FILES_PAGE,
  CUSTOM_FOLDER,
  CUSTOM_REFRESH,
} CustomItem;

static void custom_action(App *app, int item) {
  if (item == CUSTOM_PASTE) {
    app_paste(app, false);
  } else if (item == CUSTOM_FOLDER && WEB_BUILD) {
    /* A web page cannot open a folder, but it can ask for a file. */
    web_choose_file();
  } else if (item == CUSTOM_FOLDER) {
    if (app->opening) {
      return;
    }

    MakeDirectory(app->folder);
    if (launch_open_folder(app->folder)) {
      app->opening = true;
      app_message(app, "Opening the levels folder...");
    } else {
      SetClipboardText(app->folder);
      ui_play(SFX_ERROR);
      app_message(app, "No file manager found - folder path copied");
    }
  } else if (item == CUSTOM_REFRESH) {
    custom_scan(app);
    app_message(app, TextFormat("Found %d level file%s", app->file_count,
                                app->file_count == 1 ? "" : "s"));
  }
}

void custom_screen(App *app, bool interactive) {
  ui_background();
  float sw = ui_screen_width();
  float sh = ui_screen_height();
  screen_title("Custom levels", 28.0f);

  if (interactive && back_button()) {
    app_show(app, SCREEN_MENU);
    return;
  }

  if (!interactive) {
    UiButton b = {.label = "Back", .icon = ICON_ARROW_LEFT, .color = UI_GREY};
    ui_button((Rectangle){24.0f, 20.0f, 132.0f, 52.0f}, &b);
  }

  int pages = (app->file_count + FILES_PAGE - 1) / FILES_PAGE;
  if (app->file_page >= pages) {
    app->file_page = pages > 0 ? pages - 1 : 0;
  }

  int first = app->file_page * FILES_PAGE;
  int shown = app->file_count - first < FILES_PAGE ? app->file_count - first
                                                   : FILES_PAGE;
  const float row_h = 60.0f;
  const float row_gap = 10.0f;
  float pw = fminf(640.0f, sw - 48.0f);
  float px = roundf((sw - pw) / 2.0f);
  float top = 104.0f;
  float list_h = (float)FILES_PAGE * (row_h + row_gap) - row_gap;
  Rectangle panel = {px - 16.0f, top - 16.0f, pw + 32.0f, list_h + 32.0f};
  ui_fill_rounded(panel, 14.0f, ColorAlpha(BLACK, 0.18f));

  /* Focus runs over the file rows on this page, then the action buttons;
     map it onto one list for the arrow keys. */
  int items[FILES_PAGE + 3];
  int count = 0;

  for (int i = 0; i < shown; i++) {
    items[count++] = i;
  }

  items[count++] = CUSTOM_PASTE;
  items[count++] = CUSTOM_FOLDER;
  items[count++] = CUSTOM_REFRESH;
  int pos = 0;

  for (int i = 0; i < count; i++) {
    if (items[i] == app->focus) {
      pos = i;
    }
  }

  int nav_focus = app->focus < 0 ? -1 : pos;
  int saved = app->focus;
  app->focus = nav_focus;
  bool activate = interactive && app_nav(app, count);
  app->focus = app->focus < 0 ? saved : items[app->focus];

  for (int i = 0; i < shown; i++) {
    Rectangle r = {px, top + (float)i * (row_h + row_gap), pw, row_h};
    bool hit = false;

    if (ui_hover_entered(r)) {
      app->focus = i;
    }

    draw_file_row(r, &app->files[first + i], interactive && app->focus == i,
                  &hit);
    if (hit || (activate && app->focus == i)) {
      open_file(app, &app->files[first + i]);
      return;
    }
  }

  if (app->file_count == 0) {
    float cy = top + list_h / 2.0f;
    ui_text_centered("No level files yet", sw / 2.0f, cy - 34.0f, TEXT_BUTTON,
                     FONT_DISPLAY, UI_WHITE);
    ui_text_centered("Add .xsb, .sok or .txt files to a levels folder,",
                     sw / 2.0f, cy + 2.0f, TEXT_BODY, FONT_BODY,
                     ColorAlpha(UI_WHITE, 0.8f));
    ui_text_centered("drop them on this window, or paste them.", sw / 2.0f,
                     cy + 26.0f, TEXT_BODY, FONT_BODY,
                     ColorAlpha(UI_WHITE, 0.8f));
  }

  float y = panel.y + panel.height + 18.0f;
  if (pages > 1) {
    UiButton prev = {.icon = ICON_ARROW_LEFT, .color = UI_BLUE};
    UiButton next = {.icon = ICON_ARROW_RIGHT, .color = UI_BLUE};
    char page[40];
    snprintf(page, sizeof(page), "%d / %d", app->file_page + 1, pages);
    ui_text_centered(page, sw / 2.0f, y + 14.0f, TEXT_BODY, FONT_DISPLAY,
                     UI_WHITE);
    if (app->file_page > 0 &&
        ui_button((Rectangle){sw / 2.0f - 110.0f, y, 56.0f, 48.0f}, &prev)) {
      app->file_page--;
    }

    if (app->file_page + 1 < pages &&
        ui_button((Rectangle){sw / 2.0f + 54.0f, y, 56.0f, 48.0f}, &next)) {
      app->file_page++;
    }

    y += 60.0f;
  }

  const char *where = WEB_BUILD
                          ? "Files you open are kept in this browser"
                          : TextFormat("Folders: ./levels and %s", app->folder);
  ui_text_centered(ui_ellipsize(where, TEXT_BODY, FONT_BODY, sw - 48.0f),
                   sw / 2.0f, y, TEXT_BODY, FONT_BODY,
                   ColorAlpha(UI_WHITE, 0.75f));
  y += 36.0f;

  static const char *const LABELS[3] = {"Paste levels", "Open folder",
                                        "Refresh"};
  static const char *const KEYS[3] = {"Ctrl+V", NULL, NULL};
  static const UiColor COLORS[3] = {UI_BLUE, UI_GREY, UI_GREY};
  const float widths[3] = {250.0f, 190.0f, 150.0f};
  float total = widths[0] + widths[1] + widths[2] + 20.0f;
  float x = roundf((sw - total) / 2.0f);

  for (int i = 0; i < 3; i++) {
    int item = CUSTOM_PASTE + i;
    Rectangle r = {x, y, widths[i], 54.0f};

    if (ui_hover_entered(r)) {
      app->focus = item;
    }

    bool busy = item == CUSTOM_FOLDER && app->opening;
    const char *label = LABELS[i];
    if (busy) {
      label = "Opening...";
    } else if (item == CUSTOM_FOLDER && WEB_BUILD) {
      label = "Open file";
    }

    UiButton b = {.label = label,
                  .key = KEYS[i],
                  .color = COLORS[i],
                  .focused = interactive && app->focus == item,
                  .text_size = 18.0f};
    if (ui_button(r, &b) || (activate && app->focus == item)) {
      custom_action(app, item);
    }

    x += widths[i] + 10.0f;
  }

  if (sh - y > 120.0f) {
    static const char *const HINT_KEYS[] = {"Arrows", "Enter", "Esc"};
    static const char *const HINT_ACTIONS[] = {"Choose", "Open", "Back"};
    draw_hints(HINT_KEYS, HINT_ACTIONS, 3);
  }
}

/* ---- Controls ----------------------------------------------------------- */

/* ---- Settings ---------------------------------------------------------- */

typedef enum {
  ROW_VOLUME,
  ROW_SOUND,
  ROW_SPEED,
  ROW_INSTANT,
  ROW_MARKERS,
  ROW_FULLSCREEN,
  ROW_COUNT,
} SettingsRow;

enum {
  TAB_GENERAL,
  TAB_KEYS,
  KEY_ROWS = (ACTION_COUNT + 1) / 2,
  KEY_SLOTS = ACTION_COUNT * SETTINGS_KEYS,
  /* Focus index of the reset button on the keys tab. */
  FOCUS_RESET = KEY_SLOTS,
  VOLUME_STEP = 10,
};

static const char *const SPEED_LABELS[SPEED_COUNT] = {"Slow", "Normal", "Fast"};

static void settings_back(App *app) {
  app->rebind_action = -1;
  if (app->settings_back == SCREEN_PLAY && app->started) {
    app->screen = SCREEN_PLAY;
    app_open_overlay(app, OVERLAY_PAUSE);
  } else {
    app_show(app, app->settings_back == SCREEN_SETTINGS ? SCREEN_MENU
                                                        : app->settings_back);
  }
}

static void set_volume(App *app, int volume) {
  volume = volume < 0 ? 0 : volume;
  volume = volume > SETTINGS_VOLUME_MAX ? SETTINGS_VOLUME_MAX : volume;
  if (volume != app->settings.volume) {
    app->settings.volume = volume;
    app->settings.muted = volume == 0;
    app_settings_changed(app);
  }
}

/* Changes a setting by one step: +1 or -1, or 0 to toggle. */
static void change_setting(App *app, SettingsRow row, int step) {
  Settings *s = &app->settings;

  switch (row) {
  case ROW_VOLUME:
    set_volume(app, s->volume + (step < 0 ? -VOLUME_STEP : VOLUME_STEP));
    ui_play(SFX_FOCUS);
    return;
  case ROW_SOUND:
    s->muted = !s->muted;
    break;
  case ROW_SPEED: {
    int speed = (int)s->speed + (step == 0 ? 1 : step);
    speed = step == 0 ? speed % SPEED_COUNT : speed;
    if (speed < 0 || speed >= SPEED_COUNT) {
      return;
    }

    s->speed = (AnimSpeed)speed;
    break;
  }
  case ROW_INSTANT:
    s->instant = !s->instant;
    break;
  case ROW_MARKERS:
    s->markers = !s->markers;
    break;
  default:
    app_toggle_fullscreen(app);
    ui_play(SFX_TOGGLE);
    return;
  }

  app_settings_changed(app);
  ui_play(SFX_TOGGLE);
}

static void draw_tabs(App *app, float y) {
  static const char *const TABS[2] = {"General", "Keys"};
  const float w = 168.0f;
  const float gap = 10.0f;
  float x = roundf((ui_screen_width() - 2.0f * w - gap) / 2.0f);

  for (int i = 0; i < 2; i++) {
    UiButton b = {.label = TABS[i],
                  .color = app->settings_tab == i ? UI_BLUE : UI_GREY,
                  .text_size = 16.0f};
    if (ui_button((Rectangle){x, y, w, 46.0f}, &b) && app->settings_tab != i) {
      app->settings_tab = i;
      app->focus = 0;
      app->rebind_action = -1;
    }

    x += w + gap;
  }
}

/* An on/off switch. Returns true if clicked. */
static bool draw_toggle(Rectangle r, bool on) {
  UiButton b = {.label = on ? "On" : "Off",
                .color = on ? UI_GREEN : UI_GREY,
                .text_size = 16.0f};
  return ui_button(r, &b);
}

static void draw_volume(App *app, Rectangle r, bool interactive) {
  Rectangle track = {r.x, r.y + r.height / 2.0f - 5.0f, r.width - 64.0f, 10.0f};
  float t = (float)app->settings.volume / (float)SETTINGS_VOLUME_MAX;
  Rectangle hit = {track.x - 8.0f, r.y, track.width + 16.0f, r.height};

  if (interactive && IsMouseButtonDown(MOUSE_BUTTON_LEFT) &&
      CheckCollisionPointRec(GetMousePosition(), hit)) {
    float v = (GetMousePosition().x - track.x) / track.width;
    v = fminf(fmaxf(v, 0.0f), 1.0f);
    set_volume(app, (int)roundf(v * (float)SETTINGS_VOLUME_MAX));
    t = (float)app->settings.volume / (float)SETTINGS_VOLUME_MAX;
  }

  if (interactive && CheckCollisionPointRec(GetMousePosition(), hit)) {
    ui_request_pointer();
  }

  ui_fill_rounded(track, 5.0f, ColorAlpha(UI_INK, 0.18f));
  ui_fill_rounded((Rectangle){track.x, track.y, track.width * t, track.height},
                  5.0f, (Color){28, 159, 215, 255});
  Vector2 knob = {track.x + track.width * t, track.y + track.height / 2.0f};
  DrawCircleV((Vector2){knob.x, knob.y + 2.0f}, 13.0f, UI_SHADOW);
  DrawCircleV(knob, 12.0f, UI_WHITE);
  DrawCircleV(knob, 6.0f, (Color){28, 159, 215, 255});

  char value[16];
  snprintf(value, sizeof(value), "%d%%", app->settings.volume);
  ui_text(value, track.x + track.width + 20.0f, r.y + r.height / 2.0f - 10.0f,
          TEXT_BUTTON, FONT_DISPLAY, UI_INK);
}

static void general_tab(App *app, bool interactive, float top) {
  static const char *const LABELS[ROW_COUNT] = {
      "Volume",        "Sound",       "Animation speed",
      "Instant moves", "Box markers", "Fullscreen",
  };
  static const char *const NOTES[ROW_COUNT] = {
      NULL, NULL, NULL, "Skip move animations", "Shapes as well as colors",
      NULL,
  };
  float sw = ui_screen_width();
  float sh = ui_screen_height();
  float w = fminf(620.0f, sw - 48.0f);
  float x = roundf((sw - w) / 2.0f);
  float row_h = fminf(62.0f, (sh - top - 70.0f) / (float)ROW_COUNT);
  float y = top;

  if (interactive) {
    if (input_key_hit(KEY_DOWN) || input_key_hit(KEY_S)) {
      app->focus = (app->focus + 1) % ROW_COUNT;
      ui_play(SFX_FOCUS);
    } else if (input_key_hit(KEY_UP) || input_key_hit(KEY_W)) {
      app->focus = (app->focus + ROW_COUNT - 1) % ROW_COUNT;
      ui_play(SFX_FOCUS);
    } else if (input_key_hit(KEY_RIGHT) || input_key_hit(KEY_D)) {
      change_setting(app, (SettingsRow)app->focus,
                     app->focus == ROW_VOLUME || app->focus == ROW_SPEED ? 1
                                                                         : 0);
    } else if (input_key_hit(KEY_LEFT) || input_key_hit(KEY_A)) {
      change_setting(app, (SettingsRow)app->focus,
                     app->focus == ROW_VOLUME || app->focus == ROW_SPEED ? -1
                                                                         : 0);
    } else if (input_confirm_pressed()) {
      change_setting(app, (SettingsRow)app->focus, 0);
    }
  }

  for (int i = 0; i < ROW_COUNT; i++) {
    Rectangle row = {x, y, w, row_h - 8.0f};
    if (interactive && ui_hover_entered(row)) {
      app->focus = i;
    }

    ui_panel(row, UI_GREY);
    if (interactive && app->focus == i) {
      ui_stroke_rounded((Rectangle){row.x - 4.0f, row.y - 4.0f,
                                    row.width + 8.0f, row.height + 10.0f},
                        12.0f, 3.0f, UI_ACCENT);
    }

    float text_y =
        row.y + row.height / 2.0f - (NOTES[i] != NULL ? 18.0f : 10.0f);
    ui_text(LABELS[i], row.x + 20.0f, text_y, 18.0f, FONT_DISPLAY, UI_INK);
    if (NOTES[i] != NULL) {
      ui_text(NOTES[i], row.x + 20.0f, text_y + 22.0f, TEXT_BODY, FONT_BODY,
              UI_INK_MUTED);
    }

    float cw = 300.0f;
    Rectangle control = {row.x + row.width - cw - 16.0f, row.y + 8.0f, cw,
                         row.height - 18.0f};
    const Settings *set = &app->settings;

    switch ((SettingsRow)i) {
    case ROW_VOLUME:
      draw_volume(app, control, interactive);
      break;
    case ROW_SPEED: {
      float bw = (cw - 12.0f) / 3.0f;
      for (int k = 0; k < SPEED_COUNT; k++) {
        UiButton b = {.label = SPEED_LABELS[k],
                      .color = (int)set->speed == k ? UI_BLUE : UI_GREY,
                      .text_size = 15.0f};
        Rectangle r = {control.x + (float)k * (bw + 6.0f), control.y, bw,
                       control.height};
        if (ui_button(r, &b) && (int)set->speed != k) {
          app->settings.speed = (AnimSpeed)k;
          app_settings_changed(app);
        }
      }
      break;
    }
    default: {
      bool on = i == ROW_SOUND     ? !set->muted
                : i == ROW_INSTANT ? set->instant
                : i == ROW_MARKERS ? set->markers
                                   : set->fullscreen;
      Rectangle r = {control.x + control.width - 120.0f, control.y, 120.0f,
                     control.height};
      if (draw_toggle(r, on)) {
        app->focus = i;
        change_setting(app, (SettingsRow)i, 0);
      }
      break;
    }
    }

    y += row_h;
  }
}

static void keys_nav(App *app) {
  int focus = app->focus < 0 ? 0 : app->focus;
  int action = focus / SETTINGS_KEYS;
  int slot = focus % SETTINGS_KEYS;
  int moved = focus;

  if (focus == FOCUS_RESET) {
    if (input_key_hit(KEY_UP) || input_key_hit(KEY_W)) {
      moved = (KEY_ROWS - 1) * SETTINGS_KEYS;
    }
  } else if (input_key_hit(KEY_DOWN) || input_key_hit(KEY_S)) {
    bool last = action == KEY_ROWS - 1 || action == ACTION_COUNT - 1;
    moved = last ? FOCUS_RESET : focus + SETTINGS_KEYS;
  } else if (input_key_hit(KEY_UP) || input_key_hit(KEY_W)) {
    moved = action % KEY_ROWS == 0 ? focus : focus - SETTINGS_KEYS;
  } else if (input_key_hit(KEY_RIGHT) || input_key_hit(KEY_D)) {
    if (slot + 1 < SETTINGS_KEYS) {
      moved = focus + 1;
    } else if (action + KEY_ROWS < ACTION_COUNT) {
      moved = (action + KEY_ROWS) * SETTINGS_KEYS;
    }
  } else if (input_key_hit(KEY_LEFT) || input_key_hit(KEY_A)) {
    if (slot > 0) {
      moved = focus - 1;
    } else if (action >= KEY_ROWS) {
      moved = (action - KEY_ROWS) * SETTINGS_KEYS + SETTINGS_KEYS - 1;
    }
  }

  if (moved != app->focus) {
    app->focus = moved;
    ui_play(SFX_FOCUS);
  }
}

static void reset_keys(App *app) {
  KeyBindings keys;
  input_defaults(keys);
  memcpy(app->settings.keys, keys, sizeof(KeyBindings));
  app_settings_changed(app);
  ui_play(SFX_TOGGLE);
  app_message(app, "Keys reset to the defaults");
}

/* Takes the next key press for the binding waiting for one. */
static void read_rebind(App *app) {
  int key = GetKeyPressed();
  if (key == 0) {
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      app->rebind_action = -1;
    }

    return;
  }

  if (key == KEY_ESCAPE) {
    app->rebind_action = -1;
    return;
  }

  if (input_key_reserved(key)) {
    ui_play(SFX_ERROR);
    app_message(app,
                TextFormat("%s is used by the menus", input_key_name(key)));
    return;
  }

  int before = settings_action_for(&app->settings, key);
  settings_bind(&app->settings, (Action)app->rebind_action, app->rebind_slot,
                key);
  if (before >= 0 && before != app->rebind_action) {
    app_message(app, TextFormat("%s moved from %s", input_key_name(key),
                                input_action_label((Action)before)));
  }

  app->rebind_action = -1;
  app_settings_changed(app);
  ui_play(SFX_TOGGLE);
}

static void keys_tab(App *app, bool interactive, float top) {
  float sw = ui_screen_width();
  float sh = ui_screen_height();
  const float col_gap = 28.0f;
  float col_w = fminf(450.0f, (sw - 48.0f - col_gap) / 2.0f);
  /* Narrow windows give the labels room by narrowing the key slots. */
  float slot_w = fminf(66.0f, fmaxf(50.0f, (col_w - 164.0f) / 3.0f - 6.0f));
  float label_w = col_w - (float)SETTINGS_KEYS * (slot_w + 6.0f) - 10.0f;
  float row_h = fminf(44.0f, (sh - top - 176.0f) / (float)KEY_ROWS);
  float x0 = roundf((sw - 2.0f * col_w - col_gap) / 2.0f);

  if (interactive && app->rebind_action < 0) {
    keys_nav(app);
    bool enter = input_confirm_pressed();

    if (enter && app->focus == FOCUS_RESET) {
      reset_keys(app);
    } else if (enter && app->focus >= 0 && app->focus < KEY_SLOTS) {
      app->rebind_action = app->focus / SETTINGS_KEYS;
      app->rebind_slot = app->focus % SETTINGS_KEYS;
    } else if ((IsKeyPressed(KEY_DELETE) || IsKeyPressed(KEY_BACKSPACE)) &&
               app->focus >= 0 && app->focus < KEY_SLOTS) {
      settings_bind(&app->settings, (Action)(app->focus / SETTINGS_KEYS),
                    app->focus % SETTINGS_KEYS, 0);
      app_settings_changed(app);
      ui_play(SFX_UNDO);
    }
  }

  for (int a = 0; a < ACTION_COUNT; a++) {
    float x = x0 + (a < KEY_ROWS ? 0.0f : col_w + col_gap);
    float y = top + (float)(a % KEY_ROWS) * row_h;
    ui_text(ui_ellipsize(input_action_label((Action)a), TEXT_BODY, FONT_BODY,
                         label_w),
            x + 4.0f, y + row_h / 2.0f - 11.0f, TEXT_BODY, FONT_BODY, UI_WHITE);

    for (int slot = 0; slot < SETTINGS_KEYS; slot++) {
      int index = a * SETTINGS_KEYS + slot;
      bool waiting = app->rebind_action == a && app->rebind_slot == slot;
      const char *name = input_key_name(app->settings.keys[a][slot]);
      Rectangle r = {x + col_w -
                         (float)(SETTINGS_KEYS - slot) * (slot_w + 6.0f),
                     y + 3.0f, slot_w, row_h - 8.0f};
      UiButton b = {.label = waiting ? "..." : name,
                    .color = waiting ? UI_YELLOW : UI_GREY,
                    .focused = interactive && app->focus == index,
                    .text_size = 14.0f};
      if (interactive && ui_hover_entered(r)) {
        app->focus = index;
      }

      if (ui_button(r, &b) && interactive && app->rebind_action < 0) {
        app->focus = index;
        app->rebind_action = a;
        app->rebind_slot = slot;
      }
    }
  }

  float y = top + (float)KEY_ROWS * row_h + 12.0f;
  UiButton reset = {.label = "Reset keys",
                    .icon = ICON_REPEAT,
                    .color = UI_GREY,
                    .focused = interactive && app->focus == FOCUS_RESET,
                    .text_size = 16.0f};
  Rectangle rr = {roundf(sw / 2.0f - 100.0f), y, 200.0f, 46.0f};
  if (interactive && ui_hover_entered(rr)) {
    app->focus = FOCUS_RESET;
  }

  if (ui_button(rr, &reset) && interactive) {
    reset_keys(app);
  }

  static const char *const PAD[2] = {
      "Gamepad: D-pad or stick move, B undo, X redo, Y hint",
      "RT solve, LB/RB previous/next level, Select restart, Start pause",
  };
  for (int i = 0; i < 2; i++) {
    ui_text_centered(ui_ellipsize(PAD[i], TEXT_BODY, FONT_BODY, sw - 48.0f),
                     sw / 2.0f, y + 56.0f + 22.0f * (float)i, TEXT_BODY,
                     FONT_BODY, ColorAlpha(UI_WHITE, 0.75f));
  }
}

void settings_screen(App *app, bool interactive) {
  ui_background();
  bool rebinding = app->rebind_action >= 0;

  if (interactive && rebinding) {
    read_rebind(app);
  }

  screen_title("Settings", 28.0f);
  if (interactive && !rebinding && back_button()) {
    settings_back(app);
    return;
  }

  if (!interactive || rebinding) {
    UiButton b = {.label = "Back", .icon = ICON_ARROW_LEFT, .color = UI_GREY};
    ui_button((Rectangle){24.0f, 20.0f, 132.0f, 52.0f}, &b);
  }

  if (interactive && !rebinding && IsKeyPressed(KEY_TAB)) {
    app->settings_tab = 1 - app->settings_tab;
    app->focus = 0;
    ui_play(SFX_FOCUS);
  }

  draw_tabs(app, 96.0f);
  bool input = interactive && !rebinding;
  if (app->settings_tab == TAB_KEYS) {
    keys_tab(app, input || (interactive && app->rebind_action >= 0), 168.0f);
    static const char *const KEYS[] = {"Enter", "Del", "Tab", "Esc"};
    static const char *const ACTIONS[] = {"Change key", "Clear", "General",
                                          "Back"};
    if (app->rebind_action >= 0) {
      static const char *const WAIT_KEYS[] = {"Any key", "Esc"};
      static const char *const WAIT_ACTIONS[] = {"Bind it", "Cancel"};
      draw_hints(WAIT_KEYS, WAIT_ACTIONS, 2);
    } else {
      draw_hints(KEYS, ACTIONS, 4);
    }
  } else {
    general_tab(app, input, 168.0f);
    static const char *const KEYS[] = {"Arrows", "Enter", "Tab", "Esc"};
    static const char *const ACTIONS[] = {"Choose and change", "Toggle", "Keys",
                                          "Back"};
    draw_hints(KEYS, ACTIONS, 4);
  }
}

typedef struct {
  const char *keys[2];
  const char *action;
} HelpRow;

typedef struct {
  const char *title;
  const HelpRow *rows;
  int count;
} HelpSection;

static const float CAP_H = 26.0f;
static const float ROW_H = 34.0f;

static float help_keys_width(const HelpRow *row) {
  float w = 0.0f;
  for (int k = 0; k < 2 && row->keys[k] != NULL; k++) {
    w += ui_keycap_width(row->keys[k], CAP_H) + 6.0f;
  }

  return w;
}

static float help_column_height(const HelpSection *sections, int count) {
  float h = 0.0f;
  for (int s = 0; s < count; s++) {
    h += 28.0f + ROW_H * (float)sections[s].count;
    if (s + 1 < count) {
      h += 12.0f;
    }
  }

  return h;
}

static float help_column_width(const HelpSection *sections, int count,
                               float *keys_w) {
  float action_w = 0.0f;
  *keys_w = 0.0f;
  for (int s = 0; s < count; s++) {
    for (int i = 0; i < sections[s].count; i++) {
      *keys_w = fmaxf(*keys_w, help_keys_width(&sections[s].rows[i]));
      action_w = fmaxf(action_w, ui_text_width(sections[s].rows[i].action,
                                               TEXT_BODY, FONT_BODY));
    }
  }

  return *keys_w + 10.0f + action_w;
}

static void draw_help_column(const HelpSection *sections, int count, float x,
                             float y, float keys_w) {
  for (int s = 0; s < count; s++) {
    ui_text(sections[s].title, x, y, TEXT_SMALL, FONT_DISPLAY,
            (Color){28, 159, 215, 255});
    y += 28.0f;

    for (int i = 0; i < sections[s].count; i++) {
      const HelpRow *row = &sections[s].rows[i];
      float kx = x;

      for (int k = 0; k < 2 && row->keys[k] != NULL; k++) {
        kx += ui_keycap(row->keys[k], kx, y, CAP_H) + 6.0f;
      }

      ui_text(row->action, x + keys_w + 10.0f, y + 3.0f, TEXT_BODY, FONT_BODY,
              UI_INK);
      y += ROW_H;
    }

    y += 12.0f;
  }
}

/* Names of the keys bound to actions, for the help rows. */
static char key_names[32][16];
static int key_name_count;

/* The name of the nth key bound to action, or NULL. */
static const char *bound_key(const App *app, Action action, int n) {
  int seen = 0;
  for (int slot = 0; slot < SETTINGS_KEYS; slot++) {
    int key = app->settings.keys[action][slot];
    if (key == 0 || seen++ != n) {
      continue;
    }

    if (key_name_count >= 32) {
      return NULL;
    }

    char *buf = key_names[key_name_count++];
    snprintf(buf, sizeof(key_names[0]), "%s", input_key_name(key));
    return buf;
  }

  return NULL;
}

/* The move keys of one slot as "Arrows" or a run of letters such as
   "WASD", or NULL if they are neither. */
static const char *move_keys(const App *app, int slot) {
  static const Action ORDER[4] = {ACTION_UP, ACTION_LEFT, ACTION_DOWN,
                                  ACTION_RIGHT};
  static const int ARROWS[4] = {KEY_UP, KEY_LEFT, KEY_DOWN, KEY_RIGHT};
  bool arrows = true;
  bool letters = true;

  if (key_name_count >= 32) {
    return NULL;
  }

  char *buf = key_names[key_name_count];
  for (int i = 0; i < 4; i++) {
    int key = app->settings.keys[ORDER[i]][slot];
    arrows = arrows && key == ARROWS[i];
    letters = letters && key >= KEY_A && key <= KEY_Z;
    buf[i] = (char)key;
  }

  if (arrows) {
    key_name_count++;
    return "Arrows";
  }

  if (!letters) {
    return NULL;
  }

  buf[4] = '\0';
  key_name_count++;
  return buf;
}

/* A row for an action: its first two keys, or "-" if it has none. */
static HelpRow action_row(const App *app, Action action, const char *text) {
  HelpRow row = {{bound_key(app, action, 0), NULL}, text};
  if (row.keys[0] == NULL) {
    row.keys[0] = "None";
  } else {
    row.keys[1] = bound_key(app, action, 1);
  }

  return row;
}

void help_overlay(App *app) {
  key_name_count = 0;
  const char *move_a = move_keys(app, 0);
  const char *move_b = move_keys(app, 1);
  HelpRow move_row = {{move_a != NULL ? move_a : "None", move_b}, "Move"};
  if (move_a == NULL && move_b != NULL) {
    move_row.keys[0] = move_b;
    move_row.keys[1] = NULL;
  }

  /* On a touch screen, the rows for the mouse and Shift show the taps and
     the Pull button that stand in for them. */
  bool touch = input_touch_seen();
  const HelpRow MOVE[] = {
      move_row,
      {{touch ? "Tap" : "Click", NULL}, "Walk to a cell"},
      {{touch ? "Tap box" : "Click box", NULL}, "Pick where to push it"},
      touch ? (HelpRow){{"Pull", "Move"}, "Pull, in levels with pulls"}
            : (HelpRow){{"Shift", "Move"}, "Pull, in levels with pulls"},
  };
  HelpRow next = {
      {bound_key(app, ACTION_NEXT, 0), bound_key(app, ACTION_PREV, 0)},
      "Next or previous level"};
  if (next.keys[0] == NULL) {
    next.keys[0] = next.keys[1] != NULL ? next.keys[1] : "None";
    next.keys[1] = NULL;
  }

  const HelpRow LEVELS[] = {
      next,
      {{"Ctrl", "]"}, "Next unsolved level"},
      action_row(app, ACTION_HINT, "Show a hint"),
      action_row(app, ACTION_SOLVE, "Solve it for me"),
      {{"Ctrl", "V"}, "Paste XSB levels"},
      {{"Ctrl", "C"}, "Copy level as XSB"},
  };
  const HelpRow HISTORY[] = {
      action_row(app, ACTION_UNDO, "Undo"),
      action_row(app, ACTION_REDO, "Redo"),
      action_row(app, ACTION_RESTART, "Restart level"),
  };
  const HelpRow VIEW[] = {
      {{"Wheel", NULL}, "Zoom"},
      {{"Right drag", NULL}, "Pan"},
      action_row(app, ACTION_RESET_VIEW, "Reset view"),
      action_row(app, ACTION_INSTANT, "Instant moves"),
      action_row(app, ACTION_SOUND, "Sound on or off"),
      {{"F11", NULL}, "Fullscreen"},
  };
  const HelpSection LEFT[] = {
      {"MOVE", MOVE, 4},
      {"LEVELS", LEVELS, 6},
  };
  const HelpSection RIGHT[] = {
      {"UNDO", HISTORY, 3},
      {"VIEW", VIEW, 6},
  };
  float left_keys = 0.0f;
  float right_keys = 0.0f;
  float left_w = help_column_width(LEFT, 2, &left_keys);
  float right_w = help_column_width(RIGHT, 2, &right_keys);
  /* Tighten the spacing in a small window. */
  float pad = 36.0f;
  float col_gap = 44.0f;

  if (2.0f * pad + left_w + col_gap + right_w > ui_screen_width() - 40.0f) {
    pad = 24.0f;
    col_gap = 24.0f;
  }

  float body_h =
      fmaxf(help_column_height(LEFT, 2), help_column_height(RIGHT, 2));
  Rectangle body =
      ui_dialog(2.0f * pad + left_w + col_gap + right_w,
                64.0f + 26.0f + body_h + 90.0f, "Controls", UI_BLUE);
  float y = body.y + 26.0f;
  draw_help_column(LEFT, 2, body.x + pad, y, left_keys);
  draw_help_column(RIGHT, 2, body.x + pad + left_w + col_gap, y, right_keys);

  UiButton close = {.label = "Close",
                    .key = "Esc",
                    .color = UI_BLUE,
                    .focused = true,
                    .text_size = 18.0f};
  Rectangle r = {roundf(body.x + body.width / 2.0f - 90.0f),
                 body.y + body.height - 80.0f, 180.0f, 54.0f};
  bool closing = ui_button(r, &close) || IsKeyPressed(KEY_ESCAPE) ||
                 IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SLASH) ||
                 IsKeyPressed(KEY_F1);
  if (closing) {
    app->overlay = OVERLAY_NONE;
    app->focus = app->screen == SCREEN_PLAY && !app->complete ? -1 : 0;
  }
}
