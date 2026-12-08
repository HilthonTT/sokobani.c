#ifndef SOKOBANI_UI_H
#define SOKOBANI_UI_H

/* Assets, text, widgets and sound shared by every screen. Widgets are
   immediate mode: a call draws the widget and reports whether it was
   clicked this frame. */

#include <raylib.h>
#include <stdbool.h>

typedef enum {
  UI_GREY,
  UI_BLUE,
  UI_GREEN,
  UI_YELLOW,
  UI_RED,
  UI_COLOR_COUNT,
} UiColor;

typedef enum {
  FONT_DISPLAY, /* Kenney Future: titles, buttons, numbers */
  FONT_BODY,    /* Kenney Future Narrow: descriptions and small print */
} UiFont;

typedef enum {
  ICON_NONE,
  ICON_STAR,
  ICON_STAR_EMPTY,
  ICON_CHECK,
  ICON_REPEAT,
  ICON_PLAY,
  ICON_ARROW_LEFT,
  ICON_ARROW_RIGHT,
  ICON_MENU, /* drawn, not a texture */
  ICON_COUNT,
} UiIcon;

typedef enum {
  SFX_CLICK,
  SFX_FOCUS,
  SFX_PUSH,
  SFX_GOAL,
  SFX_UNDO,
  SFX_TOGGLE,
  SFX_ERROR,
  SFX_BUMP,
  SFX_COUNT,
} UiSound;

extern const Color UI_BG_TOP;
extern const Color UI_BG_BOTTOM;
extern const Color UI_INK;
extern const Color UI_INK_MUTED;
extern const Color UI_WHITE;
extern const Color UI_ACCENT;
extern const Color UI_SUCCESS;
extern const Color UI_SHADOW;

extern const float TEXT_SMALL;
extern const float TEXT_BODY;
extern const float TEXT_BUTTON;
extern const float TEXT_VALUE;
extern const float TEXT_TITLE;
extern const float TEXT_LOGO;

void ui_load(void);

void ui_unload(void);

/* Call once per frame before any widget. */
void ui_begin_frame(float dt);

/* Seconds of game time, the sum of every frame's dt, for animations. */
float ui_time(void);

/* Widgets drawn while input is disabled show no hover and ignore clicks,
   for screens under an overlay. */
void ui_set_input(bool enabled);

/* True if the mouse is over a widget drawn last frame, so a click there is
   not also a click on the board. */
bool ui_mouse_on_widget(void);

/* True if a widget wants the pointing-hand cursor this frame. */
bool ui_wants_pointer(void);

void ui_request_pointer(void);

/* ---- Scaling ------------------------------------------------------------- */

/* How much a window larger than the design size zooms the interface: 1 up
   to 1024x768, growing with the window so menus fill a fullscreen display
   instead of sitting small in its middle. */
float ui_scale(void);

/* Draws what follows on a zoomed canvas ui_screen_width() x
   ui_screen_height() logical pixels in size, with the mouse scaled to
   match. Text picks a font size for the zoom so it stays sharp. */
void ui_begin_scaled(void);

void ui_end_scaled(void);

/* The size of the canvas being drawn on: the window, or the zoomed canvas
   between ui_begin_scaled and ui_end_scaled. */
float ui_screen_width(void);

float ui_screen_height(void);

/* ---- Text ---------------------------------------------------------------- */

float ui_text_width(const char *text, float size, UiFont font);

void ui_text(const char *text, float x, float y, float size, UiFont font,
             Color color);

void ui_text_centered(const char *text, float cx, float y, float size,
                      UiFont font, Color color);

/* Text with a one-pixel drop shadow, for light text on colored widgets. */
void ui_text_shadowed(const char *text, float x, float y, float size,
                      UiFont font, Color color);

/* Shortens text with "..." to fit max_width. Returns a static buffer. */
const char *ui_ellipsize(const char *text, float size, UiFont font,
                         float max_width);

/* ---- Drawing ------------------------------------------------------------- */

/* Draws the region src of the sprite sheet, one of those in sprites.h,
   stretched over dest and tinted. */
void ui_sprite(Rectangle src, Rectangle dest, Color tint);

void ui_icon(UiIcon icon, Rectangle dest, Color tint);

void ui_fill_rounded(Rectangle r, float radius, Color color);

void ui_stroke_rounded(Rectangle r, float radius, float thick, Color color);

void ui_background(void);

/* Light 9-slice panel with a raised edge. */
void ui_panel(Rectangle r, UiColor color);

/* A modal panel centered on screen over a dimmed backdrop, with a colored
   title bar. Returns the panel's body below the title bar. */
Rectangle ui_dialog(float width, float height, const char *title,
                    UiColor color);

/* A small rounded label such as "SOLVED". Returns its width. */
float ui_chip(const char *label, float x, float y, Color color);

/* A key cap of height h. Returns its width. */
float ui_keycap(const char *label, float x, float y, float h);

float ui_keycap_width(const char *label, float h);

/* ---- Buttons ------------------------------------------------------------- */

typedef struct {
  const char *label;
  const char *key; /* optional key cap drawn before the label */
  UiIcon icon;     /* optional icon drawn before the label */
  UiColor color;
  bool focused; /* keyboard focus ring */
  bool selected;
  float text_size; /* 0 for TEXT_BUTTON */
} UiButton;

/* Draws the button and returns true if it was clicked this frame. */
bool ui_button(Rectangle r, const UiButton *button);

/* True if the mouse moved onto r this frame, so menus can move their
   keyboard focus to follow it. */
bool ui_hover_entered(Rectangle r);

/* ---- Screens ----------------------------------------------------------- */

/* A screen's title, centered at the top. */
void ui_screen_title(const char *title, float y);

/* A "Back" button in the top-left corner. Returns true if it was clicked,
   or with escape set if Escape was pressed. */
bool ui_back_button(bool escape);

/* A row of key caps along the bottom of the screen, each followed by what
   its key does. */
void ui_key_hints(const char *const *keys, const char *const *actions,
                  int count);

/* ---- Sound --------------------------------------------------------------- */

void ui_play(UiSound sound);

/* A short rising jingle for a solved level. */
void ui_play_fanfare(void);

void ui_set_sound(bool enabled);

bool ui_sound_enabled(void);

/* Master volume from 0 to 1. */
void ui_set_volume(float volume);

#endif
