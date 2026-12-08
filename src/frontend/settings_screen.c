#include "menus.h"

#include "input.h"
#include "ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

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

  ui_screen_title("Settings", 28.0f);
  /* While a key is being rebound, a click anywhere only cancels that. */
  bool input = interactive && !rebinding;
  if (ui_back_button(input) && input) {
    settings_back(app);
    return;
  }

  if (input && IsKeyPressed(KEY_TAB)) {
    app->settings_tab = 1 - app->settings_tab;
    app->focus = 0;
    ui_play(SFX_FOCUS);
  }

  draw_tabs(app, 96.0f);
  if (app->settings_tab == TAB_KEYS) {
    keys_tab(app, input || (interactive && app->rebind_action >= 0), 168.0f);
    static const char *const KEYS[] = {"Enter", "Del", "Tab", "Esc"};
    static const char *const ACTIONS[] = {"Change key", "Clear", "General",
                                          "Back"};
    if (app->rebind_action >= 0) {
      static const char *const WAIT_KEYS[] = {"Any key", "Esc"};
      static const char *const WAIT_ACTIONS[] = {"Bind it", "Cancel"};
      ui_key_hints(WAIT_KEYS, WAIT_ACTIONS, 2);
    } else {
      ui_key_hints(KEYS, ACTIONS, 4);
    }
  } else {
    general_tab(app, input, 168.0f);
    static const char *const KEYS[] = {"Arrows", "Enter", "Tab", "Esc"};
    static const char *const ACTIONS[] = {"Choose and change", "Toggle", "Keys",
                                          "Back"};
    ui_key_hints(KEYS, ACTIONS, 4);
  }
}
