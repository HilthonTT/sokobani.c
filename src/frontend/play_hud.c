#include "play_internal.h"

#include "input.h"
#include "menus.h"
#include "play.h"
#include "progress.h"
#include "ui.h"

#include <math.h>
#include <stdio.h>

static const float CARD_H = 64.0f;
static const float PAD_REPEAT_DELAY = 0.28f;
static const float PAD_REPEAT_RATE = 0.11f;

/* ---- HUD ---------------------------------------------------------------- */

static float stat_card_width(const char *label, const char *value) {
  return fmaxf(ui_text_width(label, TEXT_SMALL, FONT_DISPLAY),
               ui_text_width(value, TEXT_VALUE, FONT_DISPLAY)) +
         36.0f;
}

static float draw_stat_card(float x, float y, const char *label,
                            const char *value, Color value_color) {
  float w = stat_card_width(label, value);
  ui_panel((Rectangle){x, y, w, CARD_H}, UI_GREY);
  ui_text(label, x + 18.0f, y + 11.0f, TEXT_SMALL, FONT_DISPLAY, UI_INK_MUTED);
  ui_text(value, x + 18.0f, y + 29.0f, TEXT_VALUE, FONT_DISPLAY, value_color);

  return w;
}

void play_draw_hud(App *app) {
  const Game *game = &app->game;
  const float top = 16.0f;
  const float gap = 10.0f;
  char value[32];

  float x = (float)BOARD_MARGIN;
  UiButton menu = {.icon = ICON_MENU, .color = UI_GREY};

  if (ui_button((Rectangle){x, top, CARD_H, CARD_H}, &menu)) {
    app_open_overlay(app, OVERLAY_PAUSE);
  }

  x += CARD_H + gap;

  int pack = levels_pack(app->level);
  int index = app->level - levels_pack_first(pack);
  snprintf(value, sizeof(value), "%d / %d", index + 1, levels_pack_size(pack));
  char label[LEVELS_NAME_MAX + 8];
  snprintf(label, sizeof(label), "%s", levels_pack_name(pack));

  for (char *c = label; *c != '\0'; c++) {
    if (*c >= 'a' && *c <= 'z') {
      *c = (char)(*c - 'a' + 'A');
    }
  }

  const char *shown = ui_ellipsize(label, TEXT_SMALL, FONT_DISPLAY, 180.0f);
  snprintf(label, sizeof(label), "%s", shown);
  x += draw_stat_card(x, top, label, value, UI_INK) + gap + 4.0f;

  float chip_y = top + 18.0f;
  if (app->solved[app->level]) {
    const float s = 26.0f;
    for (int i = 0; i < 3; i++) {
      ui_icon(i < app->stars[app->level] ? ICON_STAR : ICON_STAR_EMPTY,
              (Rectangle){x, top + (CARD_H - s) / 2.0f, s, s}, WHITE);
      x += s + 2.0f;
    }

    x += 8.0f;
  }

  if (app->solve_job != NULL) {
    x += ui_chip("SOLVING...", x, chip_y, COLOR_TARGET) + 8.0f;
  } else if (app->auto_solving) {
    x += ui_chip("AUTO-PLAY", x, chip_y, COLOR_TARGET) + 8.0f;
  }

  if (app->hint_job != NULL) {
    x += ui_chip("THINKING...", x, chip_y, COLOR_HINT) + 8.0f;
  }

  if (app->dead_count > 0) {
    x += ui_chip("STUCK", x, chip_y, COLOR_STUCK) + 8.0f;
  }

  if (app->settings.instant) {
    ui_chip("INSTANT", x, chip_y, UI_INK_MUTED);
  }

  char moves[16];
  char pushes[16];
  char goals[16];
  snprintf(moves, sizeof(moves), "%d", game->moves);
  snprintf(pushes, sizeof(pushes), "%d", game->pushes);
  snprintf(goals, sizeof(goals), "%d / %d", game_boxes_on_goal(game),
           game->goal_count);
  bool solved = game_is_solved(game);

  float right = ui_screen_width() - (float)BOARD_MARGIN;
  if (game->coin_count > 0) {
    char coins[16];
    snprintf(coins, sizeof(coins), "%d / %d", game->coins_taken,
             game->coin_count);
    right -= stat_card_width("COINS", coins);
    draw_stat_card(right, top, "COINS", coins,
                   game->coins_taken == game->coin_count ? UI_SUCCESS : UI_INK);
    right -= gap;
  }

  if (game->pulls_max > 0) {
    char pulls[16];
    snprintf(pulls, sizeof(pulls), "%d", game->pulls_left);
    right -= stat_card_width("PULLS", pulls);
    draw_stat_card(right, top, "PULLS", pulls,
                   game->pulls_left > 0 ? UI_INK : UI_INK_MUTED);
    right -= gap;
  }

  right -= stat_card_width("PUSHES", pushes);
  draw_stat_card(right, top, "PUSHES", pushes, UI_INK);
  right -= gap + stat_card_width("MOVES", moves);
  draw_stat_card(right, top, "MOVES", moves, UI_INK);
  right -= gap + stat_card_width("BOXES", goals);
  draw_stat_card(right, top, "BOXES", goals, solved ? UI_SUCCESS : UI_INK);

  const char *title = levels_title(app->level);
  if (title != NULL) {
    float cx = ui_screen_width() / 2.0f;
    /* Below the cards, so only the window's width limits it. */
    float avail = ui_screen_width() - 2.0f * (float)BOARD_MARGIN;
    const char *fit = ui_ellipsize(title, TEXT_BODY, FONT_DISPLAY, avail);
    ui_text_centered(fit, cx, top + 74.0f, TEXT_BODY, FONT_DISPLAY,
                     ColorAlpha(UI_WHITE, 0.9f));
  }
}

typedef enum {
  TOOL_UNDO,
  TOOL_REDO,
  TOOL_RESTART,
  TOOL_HINT,
  TOOL_SOLVE,
  TOOL_HELP,
  TOOL_COUNT,
} Tool;

/* Fills widths with each toolbar button's width and returns the total. */
static float tools_width(const UiButton *tools, float *widths, bool keys,
                         float gap) {
  const float key_h = roundf(16.0f * 1.3f);
  float total = gap * (float)(TOOL_COUNT - 1);

  for (int i = 0; i < TOOL_COUNT; i++) {
    const char *key = tools[i].key;
    widths[i] = ui_text_width(tools[i].label, 16.0f, FONT_DISPLAY) + 36.0f;
    if (keys && key != NULL && key[0] != '\0') {
      widths[i] += ui_keycap_width(key, key_h) + 10.0f;
    }

    total += widths[i];
  }

  return total;
}

/* The key shown on a toolbar button, or NULL for an unbound action. */
static const char *tool_key(const App *app, Action action, char *buf,
                            size_t size) {
  snprintf(buf, size, "%s", input_action_key(&app->settings, action));
  return buf[0] != '\0' ? buf : NULL;
}

void play_draw_toolbar(App *app) {
  bool solving = app->auto_solving || app->solve_job != NULL;
  char keys[5][16];
  const UiButton tools[TOOL_COUNT] = {
      {.label = "Undo",
       .key = tool_key(app, ACTION_UNDO, keys[0], sizeof(keys[0])),
       .color = UI_GREY,
       .text_size = 16.0f},
      {.label = "Redo",
       .key = tool_key(app, ACTION_REDO, keys[1], sizeof(keys[1])),
       .color = UI_GREY,
       .text_size = 16.0f},
      {.label = "Restart",
       .key = tool_key(app, ACTION_RESTART, keys[2], sizeof(keys[2])),
       .color = UI_GREY,
       .text_size = 16.0f},
      {.label = "Hint",
       .key = tool_key(app, ACTION_HINT, keys[3], sizeof(keys[3])),
       .color = UI_GREY,
       .text_size = 16.0f},
      {.label = solving ? "Stop" : "Solve",
       .key = tool_key(app, ACTION_SOLVE, keys[4], sizeof(keys[4])),
       .color = solving ? UI_YELLOW : UI_BLUE,
       .text_size = 16.0f},
      {.label = "Controls", .key = "?", .color = UI_GREY, .text_size = 16.0f},
  };
  const float gap = 10.0f;
  float widths[TOOL_COUNT];
  /* A narrow window drops the key caps so every button still fits. */
  bool show_keys = tools_width(tools, widths, true, gap) <=
                   ui_screen_width() - 2.0f * (float)BOARD_MARGIN;
  float total = tools_width(tools, widths, show_keys, gap);

  float x = roundf((ui_screen_width() - total) / 2.0f);
  float y = ui_screen_height() - TOOL_H - TOOL_BOTTOM;

  for (int i = 0; i < TOOL_COUNT; i++) {
    UiButton shown = tools[i];
    if (!show_keys) {
      shown.key = NULL;
    }

    if (ui_button((Rectangle){x, y, widths[i], TOOL_H}, &shown)) {
      switch ((Tool)i) {
      case TOOL_UNDO:
        play_undo(app);
        break;
      case TOOL_REDO:
        play_redo(app);
        break;
      case TOOL_RESTART:
        play_restart(app);
        break;
      case TOOL_HINT:
        play_request_hint(app);
        break;
      case TOOL_SOLVE:
        play_toggle_solver(app);
        break;
      default:
        app_open_overlay(app, OVERLAY_HELP);
        break;
      }
    }

    x += widths[i] + gap;
  }
}

/* An arrow on a D-pad key, pointing in dir, sunk with the key while it is
   held down. */
static void draw_pad_arrow(Rectangle r, Direction dir, bool down) {
  const float depth = 4.0f;
  float sink = down ? depth : 0.0f;
  Vector2 c = {r.x + r.width / 2.0f, r.y + sink + (r.height - depth) / 2.0f};
  float len = r.width * 0.2f;
  float dx = (float)game_dir_dx(dir);
  float dy = (float)game_dir_dy(dir);
  Vector2 tip = {c.x + dx * len, c.y + dy * len};
  Vector2 a = {c.x - dx * len * 0.6f - dy * len,
               c.y - dy * len * 0.6f + dx * len};
  Vector2 b = {c.x - dx * len * 0.6f + dy * len,
               c.y - dy * len * 0.6f - dx * len};
  play_draw_triangle(tip, a, b, UI_INK);
}

/* True if a held D-pad key should step again: after a pause, then at a
   steady rate, like a held key. */
static bool pad_repeats(float before, float now) {
  float t0 = before - PAD_REPEAT_DELAY;
  float t1 = now - PAD_REPEAT_DELAY;
  return t1 >= 0.0f && (t0 < 0.0f || floorf(t1 / PAD_REPEAT_RATE) >
                                         floorf(t0 / PAD_REPEAT_RATE));
}

/* The D-pad and, in levels with pulls, the Pull button, for touch
   screens. */
void play_draw_touch_controls(App *app, bool input, float dt) {
  if (play_pad_place(app) == PAD_NONE) {
    return;
  }

  /* Solved, and waiting for the last move's animation, as in update. */
  bool active = input && !app->complete && !game_is_solved(&app->game);
  Rectangle pad = play_pad_rect();
  static const float COL[4] = {1.0f, 1.0f, 0.0f, 2.0f};
  static const float ROW[4] = {0.0f, 2.0f, 1.0f, 1.0f};
  float k = play_pad_key();
  bool mouse_down = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
  Vector2 mouse = GetMousePosition();

  for (int d = 0; d < 4; d++) {
    Rectangle r = {pad.x + COL[d] * (k + PAD_GAP),
                   pad.y + ROW[d] * (k + PAD_GAP), k, k};
    UiButton key = {.color = UI_GREY};
    bool pressed = ui_button(r, &key);
    bool held = input && mouse_down && CheckCollisionPointRec(mouse, r);
    float before = app->pad_held[d];
    app->pad_held[d] = held ? before + dt : 0.0f;
    draw_pad_arrow(r, (Direction)d, held);

    if (active &&
        (pressed || (held && pad_repeats(before, app->pad_held[d])))) {
      play_step_player(app, (Direction)d);
    }
  }

  if (app->game.pulls_max <= 0) {
    return;
  }

  Rectangle r = {(float)BOARD_MARGIN, pad.y + k + PAD_GAP, roundf(k * 1.7f), k};
  UiButton pull = {.label = "Pull",
                   .color = app->pull_on ? UI_YELLOW : UI_GREY,
                   .selected = app->pull_on,
                   .text_size = 20.0f};

  if (ui_button(r, &pull) && active) {
    if (app->pull_on) {
      app->pull_on = false;
      ui_play(SFX_TOGGLE);
    } else if (app->game.pulls_left > 0) {
      app->pull_on = true;
      ui_play(SFX_TOGGLE);
      app_message(app, "Pull on: step away from a box to pull it");
    } else {
      ui_play(SFX_ERROR);
      app_message(app, "No pulls left");
    }
  }
}

void play_draw_message(const App *app) {
  if (app->message_time <= 0.0f) {
    return;
  }

  float alpha = fminf(1.0f, app->message_time / 0.4f);
  float cx = ui_screen_width() / 2.0f;
  float w = ui_text_width(app->message, TEXT_BODY, FONT_BODY) + 44.0f;
  float y = ui_screen_height() - (float)HUD_BOTTOM - 52.0f;
  if (play_pad_place(app) == PAD_BELOW) {
    /* Above the touch controls rather than over them. */
    y = play_pad_rect().y - TEXT_BODY - 32.0f;
  }

  Rectangle r = {roundf(cx - w / 2.0f), y, w, TEXT_BODY + 20.0f};
  ui_fill_rounded(offset_rect(r, 0.0f, 3.0f), r.height / 2.0f,
                  ColorAlpha(UI_SHADOW, alpha));
  ui_fill_rounded(r, r.height / 2.0f, ColorAlpha(UI_INK, 0.95f * alpha));
  ui_text_centered(app->message, cx, r.y + 10.0f, TEXT_BODY, FONT_BODY,
                   ColorAlpha(UI_WHITE, alpha));
}

/* ---- Dialogs ------------------------------------------------------------ */

static void draw_stat_cells(Rectangle body, float y, const char **labels,
                            const char **values, int count) {
  const float cell_w = 128.0f;
  const float gap = 12.0f;
  float x =
      body.x +
      (body.width - (float)count * cell_w - (float)(count - 1) * gap) / 2.0f;
  for (int i = 0; i < count; i++) {
    Rectangle r = {x, y, cell_w, 68.0f};
    ui_fill_rounded(r, 8.0f, ColorAlpha(UI_INK, 0.1f));
    ui_text_centered(labels[i], r.x + cell_w / 2.0f, r.y + 11.0f, TEXT_SMALL,
                     FONT_DISPLAY, UI_INK_MUTED);
    ui_text_centered(values[i], r.x + cell_w / 2.0f, r.y + 31.0f, TEXT_VALUE,
                     FONT_DISPLAY, UI_INK);
    x += cell_w + gap;
  }
}

void play_draw_complete(App *app, bool interactive) {
  const char *title = app->all_done ? "All levels solved!" : "Level complete!";
  /* Taller with the coins line under the note. */
  float height = app->game.coin_count > 0 ? 328.0f : 300.0f;
  Rectangle body =
      ui_dialog(540.0f, height, title, app->all_done ? UI_YELLOW : UI_GREEN);
  float cx = body.x + body.width / 2.0f;
  const ProgressRecord *best =
      progress_find(progress_key(levels_get(app->level)));
  bool par_pending = play_par_pending_for(app, app->level);
  int earned =
      app->assisted || par_pending
          ? 0
          : progress_stars_for(app->game.pushes, best != NULL ? best->par : 0);

  float star = 44.0f;
  for (int i = -1; i <= 1; i++) {
    float lift = i == 0 ? 10.0f : 0.0f;
    float s = i == 0 ? star * 1.25f : star;
    ui_icon(i + 1 < earned ? ICON_STAR : ICON_STAR_EMPTY,
            (Rectangle){cx + (float)i * star * 1.15f - s / 2.0f,
                        body.y - 64.0f - s * 0.55f - lift, s, s},
            WHITE);
  }

  char moves[16];
  char pushes[16];
  char level[32];
  int pack = levels_pack(app->level);
  snprintf(moves, sizeof(moves), "%d", app->game.moves);
  snprintf(pushes, sizeof(pushes), "%d", app->game.pushes);
  snprintf(level, sizeof(level), "%d / %d",
           app->level - levels_pack_first(pack) + 1, levels_pack_size(pack));
  const char *labels[3] = {"LEVEL", "MOVES", "PUSHES"};
  const char *values[3] = {level, moves, pushes};
  draw_stat_cells(body, body.y + 26.0f, labels, values, 3);

  char note[96];
  if (app->assisted) {
    snprintf(note, sizeof(note), "Solved with the solver, so not recorded");
  } else if (best != NULL && par_pending) {
    snprintf(note, sizeof(note),
             "Best %d moves, %d pushes  -  Working out par...", best->moves,
             best->pushes);
  } else if (best != NULL) {
    snprintf(note, sizeof(note), "%sBest %d moves, %d pushes  -  Par %d pushes",
             app->new_best ? "New best!  " : "", best->moves, best->pushes,
             best->par);
  } else {
    note[0] = '\0';
  }

  ui_text_centered(note, cx, body.y + 108.0f, TEXT_BODY, FONT_BODY,
                   UI_INK_MUTED);

  if (app->game.coin_count > 0) {
    char coins[64];
    int best_coins = best != NULL ? best->coins : 0;
    snprintf(coins, sizeof(coins), "Coins %d / %d%s", app->game.coins_taken,
             app->game.coin_count,
             app->game.coins_taken == app->game.coin_count ? "  -  all found!"
             : best_coins > app->game.coins_taken
                 ? TextFormat("  -  best %d", best_coins)
                 : "");
    ui_text_centered(coins, cx, body.y + 134.0f, TEXT_BODY, FONT_BODY,
                     app->game.coins_taken == app->game.coin_count
                         ? UI_SUCCESS
                         : UI_INK_MUTED);
  }

  bool last = app->level + 1 >= levels_count();
  /* Under an overlay, or on the redraw after a screen change, the keys
     belong to something else. */
  bool nav = interactive && app_nav(app, 3);
  UiButton buttons[3] = {
      {.label = last ? "Play again" : "Next level",
       .key = "Enter",
       .color = UI_GREEN,
       .focused = app->focus == 0,
       .text_size = 18.0f},
      {.label = "Replay",
       .icon = ICON_REPEAT,
       .color = UI_GREY,
       .focused = app->focus == 1,
       .text_size = 18.0f},
      {.label = "Levels",
       .color = UI_GREY,
       .focused = app->focus == 2,
       .text_size = 18.0f},
  };
  const float widths[3] = {220.0f, 140.0f, 116.0f};
  float x =
      body.x + (body.width - widths[0] - widths[1] - widths[2] - 20.0f) / 2.0f;
  float y = body.y + body.height - 84.0f;

  for (int i = 0; i < 3; i++) {
    Rectangle r = {roundf(x), y, widths[i], 56.0f};
    if (ui_hover_entered(r)) {
      app->focus = i;
    }

    bool hit = ui_button(r, &buttons[i]) || (nav && app->focus == i);
    x += widths[i] + 10.0f;

    if (!hit) {
      continue;
    }

    if (i == 0) {
      play_next_level(app);
    } else if (i == 1) {
      play_restart(app);
    } else {
      levels_show(app);
    }

    return;
  }
}

void pause_overlay(App *app) {
  enum { ITEMS = 6 };
  static const char *const LABELS[ITEMS] = {
      "Resume",   "Restart level", "Select level",
      "Settings", "Controls",      "Main menu",
  };
  static const UiColor COLORS[ITEMS] = {UI_BLUE, UI_GREY, UI_GREY,
                                        UI_GREY, UI_GREY, UI_RED};
  const float button_h = 56.0f;
  const float gap = 12.0f;
  Rectangle body =
      ui_dialog(380.0f, 64.0f + 56.0f + (float)ITEMS * (button_h + gap),
                "Paused", UI_BLUE);
  bool nav = app_nav(app, ITEMS);
  float y = body.y + 26.0f;

  for (int i = 0; i < ITEMS; i++) {
    Rectangle r = {body.x + 40.0f, y, body.width - 80.0f, button_h};
    if (ui_hover_entered(r)) {
      app->focus = i;
    }

    UiButton b = {
        .label = LABELS[i], .color = COLORS[i], .focused = app->focus == i};
    bool hit = ui_button(r, &b) || (nav && app->focus == i);
    y += button_h + gap;

    if (!hit) {
      continue;
    }

    app->overlay = OVERLAY_NONE;
    switch (i) {
    case 0:
      break;
    case 1:
      play_restart(app);
      break;
    case 2:
      play_stop(app);
      levels_show(app);
      break;
    case 3:
      app_open_settings(app);
      break;
    case 4:
      app_open_overlay(app, OVERLAY_HELP);
      break;
    default:
      play_stop(app);
      app_show(app, SCREEN_MENU);
      break;
    }

    return;
  }

  if (IsKeyPressed(KEY_ESCAPE)) {
    app->overlay = OVERLAY_NONE;
  }
}
