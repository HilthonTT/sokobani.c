#include "menus.h"

#include "input.h"
#include "play.h"
#include "sprites.h"
#include "ui.h"
#include "web.h"

#include <math.h>
#include <stdio.h>

enum {
  GRID_COLS = 6,
  GRID_ROWS = 4,
  GRID_PAGE = GRID_COLS * GRID_ROWS,
};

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

  ui_screen_title("Select level", 28.0f);
  char progress[64];
  int stars = 0;
  int solved_count = solved_in_pack(app, app->pack, &stars);
  snprintf(progress, sizeof(progress), "%d / %d solved, %d / %d stars",
           solved_count, size, stars, 3 * size);
  ui_text(progress, sw - 24.0f - ui_text_width(progress, TEXT_BODY, FONT_BODY),
          38.0f, TEXT_BODY, FONT_BODY, ColorAlpha(UI_WHITE, 0.8f));
  if (ui_back_button(interactive)) {
    app_show(app, SCREEN_MENU);
    return;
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
  ui_key_hints(KEYS, ACTIONS, 4);
}
