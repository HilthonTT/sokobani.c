#include "menus.h"

#include "input.h"
#include "ui.h"

#include <math.h>
#include <stdio.h>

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
