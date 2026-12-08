#include "ui.h"

#include "assets_data.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

const Color UI_BG_TOP = {84, 104, 116, 255};
const Color UI_BG_BOTTOM = {50, 62, 74, 255};
const Color UI_INK = {58, 64, 82, 255};
const Color UI_INK_MUTED = {124, 130, 152, 255};
const Color UI_WHITE = {250, 251, 255, 255};
const Color UI_ACCENT = {255, 200, 40, 255};
const Color UI_SUCCESS = {38, 186, 120, 255};
const Color UI_SHADOW = {0, 0, 0, 70};

const float TEXT_SMALL = 14.0f;
const float TEXT_BODY = 18.0f;
const float TEXT_BUTTON = 20.0f;
const float TEXT_VALUE = 26.0f;
const float TEXT_TITLE = 32.0f;
const float TEXT_LOGO = 84.0f;

enum {
  DISPLAY_SIZES = 8,
  BODY_SIZES = 4,
  BLOCKERS_MAX = 128,
  /* Rows of transparent-free depth under the raised button textures. */
  BUTTON_DEPTH = 4,
  FANFARE_NOTES = 4,
};

typedef struct {
  const unsigned char *data;
  int size;
} Blob;

#define BLOB(name)                                                             \
  { (name), (int)sizeof(name) }

/* Large sizes are for text on a canvas zoomed up to fill a big window. */
static const int DISPLAY_PX[DISPLAY_SIZES] = {16, 24, 32, 48, 64, 96, 144, 192};
static const int BODY_PX[BODY_SIZES] = {18, 24, 36, 48};

/* The window size the interface is laid out for. A larger window zooms the
   menus and the HUD up to match. */
static const float DESIGN_W = 1024.0f;
static const float DESIGN_H = 768.0f;
static const float SCALE_MAX = 3.0f;

static Font display_fonts[DISPLAY_SIZES];
static Font body_fonts[BODY_SIZES];
static Texture2D sprites;
static Texture2D buttons[UI_COLOR_COUNT];
static Texture2D buttons_pressed[UI_COLOR_COUNT];
static Texture2D field;
static Texture2D icons[ICON_COUNT];

static Sound sounds[SFX_COUNT];
static Sound fanfare[FANFARE_NOTES];
static bool audio_ready = false;
static bool sound_on = true;
static float fanfare_time = -1.0f;
static int fanfare_next = FANFARE_NOTES;

static float game_clock = 0.0f;
static bool input_enabled = true;
static bool pointer = false;
static Rectangle blockers[2][BLOCKERS_MAX];
static int blocker_count[2] = {0, 0};
static int blocker_frame = 0;
static Vector2 last_mouse = {-1.0f, -1.0f};
static bool mouse_moved = false;
static float view_scale = 1.0f;
static bool scaled = false;

static Texture2D load_texture(Blob blob) {
  Image image = LoadImageFromMemory(".png", blob.data, blob.size);
  Texture2D texture = LoadTextureFromImage(image);
  UnloadImage(image);
  SetTextureFilter(texture, TEXTURE_FILTER_BILINEAR);

  return texture;
}

static Sound load_sound(Blob blob, float volume) {
  Wave wave = LoadWaveFromMemory(".ogg", blob.data, blob.size);
  Sound sound = LoadSoundFromWave(wave);
  UnloadWave(wave);
  SetSoundVolume(sound, volume);

  return sound;
}

static void load_font_set(Blob blob, const int *px, int count, Font *out) {
  int codepoints[95];
  for (int c = 32; c < 127; c++) {
    codepoints[c - 32] = c;
  }

  for (int i = 0; i < count; i++) {
    out[i] =
        LoadFontFromMemory(".ttf", blob.data, blob.size, px[i], codepoints, 95);
    SetTextureFilter(out[i].texture, TEXTURE_FILTER_BILINEAR);
  }
}

static void load_sounds(void) {
  InitAudioDevice();
  audio_ready = IsAudioDeviceReady();

  if (!audio_ready) {
    return;
  }

  sounds[SFX_CLICK] = load_sound((Blob)BLOB(ASSET_CLICK_A_OGG), 0.6f);
  sounds[SFX_FOCUS] = load_sound((Blob)BLOB(ASSET_TAP_A_OGG), 0.25f);
  sounds[SFX_PUSH] = load_sound((Blob)BLOB(ASSET_TAP_B_OGG), 0.45f);
  sounds[SFX_GOAL] = load_sound((Blob)BLOB(ASSET_CLICK_B_OGG), 0.7f);
  SetSoundPitch(sounds[SFX_GOAL], 1.25f);
  sounds[SFX_UNDO] = load_sound((Blob)BLOB(ASSET_SWITCH_A_OGG), 0.4f);
  sounds[SFX_TOGGLE] = load_sound((Blob)BLOB(ASSET_SWITCH_B_OGG), 0.55f);
  sounds[SFX_ERROR] = LoadSoundAlias(sounds[SFX_UNDO]);
  SetSoundPitch(sounds[SFX_ERROR], 0.6f);
  SetSoundVolume(sounds[SFX_ERROR], 0.5f);
  sounds[SFX_BUMP] = LoadSoundAlias(sounds[SFX_PUSH]);
  SetSoundPitch(sounds[SFX_BUMP], 0.55f);
  SetSoundVolume(sounds[SFX_BUMP], 0.3f);

  static const float PITCH[FANFARE_NOTES] = {1.0f, 1.26f, 1.5f, 2.0f};
  for (int i = 0; i < FANFARE_NOTES; i++) {
    fanfare[i] = LoadSoundAlias(sounds[SFX_GOAL]);
    SetSoundPitch(fanfare[i], PITCH[i]);
    SetSoundVolume(fanfare[i], 0.6f);
  }
}

void ui_load(void) {
  load_font_set((Blob)BLOB(ASSET_KENNEYFUTURE_TTF), DISPLAY_PX, DISPLAY_SIZES,
                display_fonts);
  load_font_set((Blob)BLOB(ASSET_KENNEYFUTURENARROW_TTF), BODY_PX, BODY_SIZES,
                body_fonts);

  sprites = load_texture((Blob)BLOB(ASSET_SOKOBANI_SPRITESHEET_PNG));
  const Blob raised[UI_COLOR_COUNT] = {
      BLOB(ASSET_BUTTON_GREY_PNG),  BLOB(ASSET_BUTTON_BLUE_PNG),
      BLOB(ASSET_BUTTON_GREEN_PNG), BLOB(ASSET_BUTTON_YELLOW_PNG),
      BLOB(ASSET_BUTTON_RED_PNG),
  };
  const Blob pressed[UI_COLOR_COUNT] = {
      BLOB(ASSET_BUTTON_GREY_PRESSED_PNG),
      BLOB(ASSET_BUTTON_BLUE_PRESSED_PNG),
      BLOB(ASSET_BUTTON_GREEN_PRESSED_PNG),
      BLOB(ASSET_BUTTON_YELLOW_PRESSED_PNG),
      BLOB(ASSET_BUTTON_RED_PRESSED_PNG),
  };
  for (int i = 0; i < UI_COLOR_COUNT; i++) {
    buttons[i] = load_texture(raised[i]);
    buttons_pressed[i] = load_texture(pressed[i]);
  }

  field = load_texture((Blob)BLOB(ASSET_FIELD_PNG));
  icons[ICON_STAR] = load_texture((Blob)BLOB(ASSET_STAR_PNG));
  icons[ICON_STAR_EMPTY] = load_texture((Blob)BLOB(ASSET_STAR_EMPTY_PNG));
  icons[ICON_CHECK] = load_texture((Blob)BLOB(ASSET_ICON_CHECK_PNG));
  icons[ICON_REPEAT] = load_texture((Blob)BLOB(ASSET_ICON_REPEAT_PNG));
  icons[ICON_PLAY] = load_texture((Blob)BLOB(ASSET_ICON_PLAY_PNG));
  icons[ICON_ARROW_LEFT] = load_texture((Blob)BLOB(ASSET_ARROW_LEFT_PNG));
  icons[ICON_ARROW_RIGHT] = load_texture((Blob)BLOB(ASSET_ARROW_RIGHT_PNG));
  load_sounds();
}

void ui_unload(void) {
  if (audio_ready) {
    for (int i = 0; i < FANFARE_NOTES; i++) {
      UnloadSoundAlias(fanfare[i]);
    }

    UnloadSoundAlias(sounds[SFX_ERROR]);
    UnloadSoundAlias(sounds[SFX_BUMP]);
    for (int i = 0; i < SFX_COUNT; i++) {
      if (i != SFX_ERROR && i != SFX_BUMP) {
        UnloadSound(sounds[i]);
      }
    }

    CloseAudioDevice();
  }

  for (int i = 0; i < ICON_COUNT; i++) {
    if (icons[i].id != 0) {
      UnloadTexture(icons[i]);
    }
  }

  UnloadTexture(field);
  for (int i = 0; i < UI_COLOR_COUNT; i++) {
    UnloadTexture(buttons[i]);
    UnloadTexture(buttons_pressed[i]);
  }

  UnloadTexture(sprites);
  for (int i = 0; i < DISPLAY_SIZES; i++) {
    UnloadFont(display_fonts[i]);
  }

  for (int i = 0; i < BODY_SIZES; i++) {
    UnloadFont(body_fonts[i]);
  }
}

void ui_begin_frame(float dt) {
  game_clock += dt;
  blocker_frame = 1 - blocker_frame;
  blocker_count[blocker_frame] = 0;
  input_enabled = true;
  pointer = false;
  Vector2 mouse = GetMousePosition();
  mouse_moved = mouse.x != last_mouse.x || mouse.y != last_mouse.y;
  last_mouse = mouse;

  if (fanfare_next < FANFARE_NOTES) {
    fanfare_time += dt;
    while (fanfare_next < FANFARE_NOTES &&
           fanfare_time >= 0.09f * (float)fanfare_next) {
      if (audio_ready && sound_on) {
        PlaySound(fanfare[fanfare_next]);
      }

      fanfare_next++;
    }
  }
}

float ui_time(void) {
  return game_clock;
}

void ui_set_input(bool enabled) {
  input_enabled = enabled;
}

/* Blockers are kept in window pixels, so a widget drawn on the zoomed
   canvas still blocks clicks on the board, which is not zoomed. */
static void add_blocker(Rectangle r) {
  int f = blocker_frame;
  if (blocker_count[f] < BLOCKERS_MAX) {
    blockers[f][blocker_count[f]++] =
        (Rectangle){r.x * view_scale, r.y * view_scale, r.width * view_scale,
                    r.height * view_scale};
  }
}

bool ui_mouse_on_widget(void) {
  Vector2 mouse = GetMousePosition();
  mouse.x *= view_scale;
  mouse.y *= view_scale;
  int f = 1 - blocker_frame;

  for (int i = 0; i < blocker_count[f]; i++) {
    if (CheckCollisionPointRec(mouse, blockers[f][i])) {
      return true;
    }
  }

  return false;
}

bool ui_wants_pointer(void) {
  return pointer;
}

void ui_request_pointer(void) {
  pointer = true;
}

/* ---- Scaling ------------------------------------------------------------- */

float ui_scale(void) {
  float s = fminf((float)GetScreenWidth() / DESIGN_W,
                  (float)GetScreenHeight() / DESIGN_H);

  return fminf(fmaxf(s, 1.0f), SCALE_MAX);
}

void ui_begin_scaled(void) {
  if (scaled) {
    return;
  }

  scaled = true;
  view_scale = ui_scale();
  if (view_scale > 1.0f) {
    BeginMode2D((Camera2D){.zoom = view_scale});
    SetMouseScale(1.0f / view_scale, 1.0f / view_scale);
  }
}

void ui_end_scaled(void) {
  if (!scaled) {
    return;
  }

  if (view_scale > 1.0f) {
    EndMode2D();
    SetMouseScale(1.0f, 1.0f);
  }

  scaled = false;
  view_scale = 1.0f;
}

float ui_screen_width(void) {
  return (float)GetScreenWidth() / view_scale;
}

float ui_screen_height(void) {
  return (float)GetScreenHeight() / view_scale;
}

/* ---- Text ---------------------------------------------------------------- */

/* The smallest loaded font at least as large as size, so text is only ever
   scaled down. */
static Font font_for(float size, UiFont font) {
  size *= view_scale;
  const int *px = font == FONT_BODY ? BODY_PX : DISPLAY_PX;
  Font *set = font == FONT_BODY ? body_fonts : display_fonts;
  int count = font == FONT_BODY ? BODY_SIZES : DISPLAY_SIZES;

  for (int i = 0; i < count; i++) {
    if ((float)px[i] >= size) {
      return set[i];
    }
  }

  return set[count - 1];
}

static float spacing(float size, UiFont font) {
  return font == FONT_DISPLAY ? size * 0.04f : 0.0f;
}

float ui_text_width(const char *text, float size, UiFont font) {
  return MeasureTextEx(font_for(size, font), text, size, spacing(size, font)).x;
}

void ui_text(const char *text, float x, float y, float size, UiFont font,
             Color color) {
  DrawTextEx(font_for(size, font), text, (Vector2){roundf(x), roundf(y)}, size,
             spacing(size, font), color);
}

void ui_text_centered(const char *text, float cx, float y, float size,
                      UiFont font, Color color) {
  ui_text(text, cx - ui_text_width(text, size, font) / 2.0f, y, size, font,
          color);
}

void ui_text_shadowed(const char *text, float x, float y, float size,
                      UiFont font, Color color) {
  float offset = fmaxf(1.0f, roundf(size / 16.0f));
  ui_text(text, x, y + offset, size, font,
          ColorAlpha(BLACK, 0.25f * (float)color.a / 255.0f));
  ui_text(text, x, y, size, font, color);
}

const char *ui_ellipsize(const char *text, float size, UiFont font,
                         float max_width) {
  static char buf[128];
  snprintf(buf, sizeof(buf), "%s", text);

  if (ui_text_width(buf, size, font) <= max_width) {
    return buf;
  }

  size_t len = strlen(buf);
  if (len > sizeof(buf) - 4) {
    len = sizeof(buf) - 4;
  }

  while (len > 0) {
    len--;
    /* Never cut a UTF-8 character in two. */
    while (len > 0 && ((unsigned char)buf[len] & 0xC0) == 0x80) {
      len--;
    }

    memcpy(buf + len, "...", 4);

    if (ui_text_width(buf, size, font) <= max_width) {
      return buf;
    }
  }

  return "";
}

/* ---- Drawing ------------------------------------------------------------- */

void ui_sprite(Rectangle src, Rectangle dest, Color tint) {
  /* Inset the source by half a texel so bilinear filtering does not pick up
     neighbouring sprites in the sheet. */
  src.x += 0.5f;
  src.y += 0.5f;
  src.width -= 1.0f;
  src.height -= 1.0f;
  DrawTexturePro(sprites, src, dest, (Vector2){0.0f, 0.0f}, 0.0f, tint);
}

static void draw_menu_icon(Rectangle dest, Color tint) {
  float bar = roundf(dest.height * 0.16f);
  float gap = (dest.height - 3.0f * bar) / 2.0f;

  for (int i = 0; i < 3; i++) {
    Rectangle r = {dest.x, roundf(dest.y + (float)i * (bar + gap)), dest.width,
                   bar};
    ui_fill_rounded(r, bar / 2.0f, tint);
  }
}

void ui_icon(UiIcon icon, Rectangle dest, Color tint) {
  if (icon == ICON_MENU) {
    draw_menu_icon(dest, tint);
    return;
  }

  if (icon <= ICON_NONE || icon >= ICON_COUNT) {
    return;
  }

  Texture2D t = icons[icon];
  /* Fit inside dest, keeping the aspect ratio. */
  float scale =
      fminf(dest.width / (float)t.width, dest.height / (float)t.height);
  float w = (float)t.width * scale;
  float h = (float)t.height * scale;
  Rectangle fit = {dest.x + (dest.width - w) / 2.0f,
                   dest.y + (dest.height - h) / 2.0f, w, h};
  DrawTexturePro(t, (Rectangle){0, 0, (float)t.width, (float)t.height}, fit,
                 (Vector2){0, 0}, 0.0f, tint);
}

/* raylib takes a roundness relative to the shorter side; these take a corner
   radius in pixels instead. */
static float roundness(Rectangle r, float radius) {
  float side = fminf(r.width, r.height);

  return side > 0.0f ? fminf(1.0f, 2.0f * radius / side) : 0.0f;
}

void ui_fill_rounded(Rectangle r, float radius, Color color) {
  DrawRectangleRounded(r, roundness(r, radius), 8, color);
}

void ui_stroke_rounded(Rectangle r, float radius, float thick, Color color) {
  DrawRectangleRoundedLinesEx(r, roundness(r, radius), 8, thick, color);
}

void ui_background(void) {
  DrawRectangleGradientV(0, 0, (int)ceilf(ui_screen_width()),
                         (int)ceilf(ui_screen_height()), UI_BG_TOP,
                         UI_BG_BOTTOM);
}

static void nine_slice(Texture2D t, Rectangle dest, int top, int bottom,
                       Color tint) {
  NPatchInfo info = {
      .source = {0, 0, (float)t.width, (float)t.height},
      .left = 12,
      .top = top,
      .right = 12,
      .bottom = bottom,
      .layout = NPATCH_NINE_PATCH,
  };
  DrawTextureNPatch(t, info, dest, (Vector2){0, 0}, 0.0f, tint);
}

void ui_panel(Rectangle r, UiColor color) {
  ui_fill_rounded((Rectangle){r.x + 2.0f, r.y + 6.0f, r.width, r.height}, 8.0f,
                  UI_SHADOW);
  nine_slice(buttons[color], r, 12, 16, WHITE);
}

Rectangle ui_dialog(float width, float height, const char *title,
                    UiColor color) {
  float sw = ui_screen_width();
  float sh = ui_screen_height();
  DrawRectangle(0, 0, (int)ceilf(sw), (int)ceilf(sh), ColorAlpha(BLACK, 0.5f));
  Rectangle panel = {floorf((sw - width) / 2.0f), floorf((sh - height) / 2.0f),
                     width, height};
  ui_fill_rounded((Rectangle){panel.x, panel.y + 10.0f, width, height}, 10.0f,
                  ColorAlpha(BLACK, 0.3f));
  nine_slice(buttons[UI_GREY], panel, 12, 16, WHITE);

  const float bar_h = 64.0f;
  Rectangle bar = {panel.x, panel.y, width, bar_h};
  nine_slice(buttons[color], bar, 12, 16, WHITE);
  Color ink = color == UI_YELLOW ? UI_INK : UI_WHITE;
  float tw = ui_text_width(title, TEXT_TITLE, FONT_DISPLAY);
  float ty = bar.y + (bar_h - (float)BUTTON_DEPTH - TEXT_TITLE) / 2.0f;

  if (color == UI_YELLOW) {
    ui_text(title, bar.x + (width - tw) / 2.0f, ty, TEXT_TITLE, FONT_DISPLAY,
            ink);
  } else {
    ui_text_shadowed(title, bar.x + (width - tw) / 2.0f, ty, TEXT_TITLE,
                     FONT_DISPLAY, ink);
  }

  return (Rectangle){panel.x, panel.y + bar_h, width, height - bar_h};
}

float ui_chip(const char *label, float x, float y, Color color) {
  float w = ui_text_width(label, TEXT_SMALL, FONT_DISPLAY) + 24.0f;
  Rectangle r = {x, y, w, TEXT_SMALL + 14.0f};
  ui_fill_rounded((Rectangle){r.x, r.y + 3.0f, r.width, r.height},
                  r.height / 2.0f, ColorBrightness(color, -0.35f));
  ui_fill_rounded(r, r.height / 2.0f, color);
  ui_text_shadowed(label, x + 12.0f, y + 7.0f, TEXT_SMALL, FONT_DISPLAY,
                   UI_WHITE);
  return w;
}

float ui_keycap_width(const char *label, float h) {
  float size = roundf(h * 0.5f);

  return fmaxf(h, ui_text_width(label, size, FONT_DISPLAY) + h * 0.6f);
}

float ui_keycap(const char *label, float x, float y, float h) {
  float w = ui_keycap_width(label, h);
  float size = roundf(h * 0.5f);
  Rectangle r = {x, y, w, h};
  NPatchInfo info = {
      .source = {0, 0, (float)field.width, (float)field.height},
      .left = 8,
      .top = 8,
      .right = 8,
      .bottom = 8,
      .layout = NPATCH_NINE_PATCH,
  };
  ui_fill_rounded((Rectangle){x, y + 3.0f, w, h}, 5.0f,
                  ColorAlpha(UI_INK, 0.35f));
  DrawTextureNPatch(field, info, r, (Vector2){0, 0}, 0.0f, WHITE);
  ui_text_centered(label, x + w / 2.0f, y + (h - size) / 2.0f + 1.0f, size,
                   FONT_DISPLAY, UI_INK);
  return w;
}

/* ---- Buttons ------------------------------------------------------------- */

bool ui_hover_entered(Rectangle r) {
  return input_enabled && mouse_moved &&
         CheckCollisionPointRec(GetMousePosition(), r);
}

bool ui_button(Rectangle r, const UiButton *button) {
  bool hover = input_enabled && CheckCollisionPointRec(GetMousePosition(), r);
  bool down = hover && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
  bool clicked = hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
  add_blocker(r);

  if (hover) {
    pointer = true;
  }

  if (button->focused || (hover && !down)) {
    Rectangle ring = {r.x - 4.0f, r.y - 4.0f, r.width + 8.0f, r.height + 8.0f};
    ui_stroke_rounded(ring, 10.0f, 3.0f,
                      button->focused ? UI_ACCENT : ColorAlpha(WHITE, 0.7f));
  }

  float sink = down ? (float)BUTTON_DEPTH : 0.0f;
  if (down) {
    Rectangle face = {r.x, r.y + sink, r.width, r.height - sink};
    nine_slice(buttons_pressed[button->color], face, 12, 12, WHITE);
  } else {
    ui_fill_rounded((Rectangle){r.x + 1.0f, r.y + 4.0f, r.width, r.height},
                    6.0f, ColorAlpha(BLACK, 0.18f));
    nine_slice(buttons[button->color], r, 12, 16, WHITE);
  }

  if (button->selected) {
    Rectangle inner = {r.x + 3.0f, r.y + 3.0f + sink, r.width - 6.0f,
                       r.height - 6.0f - (float)BUTTON_DEPTH};
    ui_stroke_rounded(inner, 5.0f, 2.0f, ColorAlpha(WHITE, 0.85f));
  }

  bool light = button->color == UI_GREY || button->color == UI_YELLOW;
  Color ink = light ? UI_INK : UI_WHITE;
  float size = button->text_size > 0.0f ? button->text_size : TEXT_BUTTON;
  float face_h = r.height - (float)BUTTON_DEPTH;
  float cy = r.y + sink + face_h / 2.0f;

  float icon_w = button->icon != ICON_NONE ? size * 1.1f : 0.0f;
  float key_h = roundf(size * 1.3f);
  float key_w =
      button->key != NULL ? ui_keycap_width(button->key, key_h) : 0.0f;
  float label_w = button->label != NULL && button->label[0] != '\0'
                      ? ui_text_width(button->label, size, FONT_DISPLAY)
                      : 0.0f;
  float gap = 10.0f;
  float total = icon_w + key_w + label_w;
  int parts = (icon_w > 0.0f) + (key_w > 0.0f) + (label_w > 0.0f);

  if (parts > 1) {
    total += gap * (float)(parts - 1);
  }

  float x = roundf(r.x + (r.width - total) / 2.0f);

  if (icon_w > 0.0f) {
    Rectangle dest = {x, cy - icon_w / 2.0f, icon_w, icon_w};
    if (button->icon == ICON_MENU) {
      dest = (Rectangle){x + icon_w * 0.1f, cy - icon_w * 0.36f, icon_w * 0.8f,
                         icon_w * 0.72f};
    }

    ui_icon(button->icon, dest, light ? UI_INK : WHITE);
    x += icon_w + gap;
  }

  if (key_w > 0.0f) {
    ui_keycap(button->key, x, roundf(cy - key_h / 2.0f - 1.0f), key_h);
    x += key_w + gap;
  }

  if (label_w > 0.0f) {
    float ty = roundf(cy - size / 2.0f);
    if (light) {
      ui_text(button->label, x, ty, size, FONT_DISPLAY, ink);
    } else {
      ui_text_shadowed(button->label, x, ty, size, FONT_DISPLAY, ink);
    }
  }

  if (clicked) {
    ui_play(SFX_CLICK);
  }

  return clicked;
}

/* ---- Screens ----------------------------------------------------------- */

void ui_screen_title(const char *title, float y) {
  ui_text_shadowed(
      title,
      (ui_screen_width() - ui_text_width(title, TEXT_TITLE, FONT_DISPLAY)) /
          2.0f,
      y, TEXT_TITLE, FONT_DISPLAY, UI_WHITE);
}

bool ui_back_button(bool escape) {
  UiButton b = {.label = "Back",
                .icon = ICON_ARROW_LEFT,
                .color = UI_GREY,
                .text_size = 18.0f};
  bool hit = ui_button((Rectangle){24.0f, 20.0f, 132.0f, 52.0f}, &b);

  return hit || (escape && IsKeyPressed(KEY_ESCAPE));
}

void ui_key_hints(const char *const *keys, const char *const *actions,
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

/* ---- Sound --------------------------------------------------------------- */

void ui_play(UiSound sound) {
  if (audio_ready && sound_on && sound >= 0 && sound < SFX_COUNT) {
    PlaySound(sounds[sound]);
  }
}

void ui_play_fanfare(void) {
  fanfare_time = 0.0f;
  fanfare_next = 0;
}

void ui_set_sound(bool enabled) {
  sound_on = enabled;
}

bool ui_sound_enabled(void) {
  return sound_on;
}

void ui_set_volume(float volume) {
  if (audio_ready) {
    SetMasterVolume(fminf(fmaxf(volume, 0.0f), 1.0f));
  }
}
