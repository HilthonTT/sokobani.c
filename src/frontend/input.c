#include "input.h"

#include <math.h>
#include <raylib.h>
#include <stdio.h>
#include <string.h>

enum {
  NAV_UP,
  NAV_DOWN,
  NAV_LEFT,
  NAV_RIGHT,
  NAV_ACCEPT,
  NAV_BACK,
  NAV_COUNT,
  GAMEPADS = 4,
};

/* raylib's AutomationEventType, which raylib.h does not expose. */
enum { EVENT_KEY_UP = 1, EVENT_KEY_DOWN = 2 };

static const float REPEAT_DELAY = 0.28f;
static const float REPEAT_RATE = 0.11f;
static const float STICK_DEADZONE = 0.5f;

static const char *const LABELS[ACTION_COUNT] = {
    "Move up",      "Move down",  "Move left",      "Move right",
    "Undo",         "Redo",       "Restart level",  "Hint",
    "Solve",        "Next level", "Previous level", "Instant moves",
    "Sound on/off", "Zoom in",    "Zoom out",       "Reset view",
};

static bool pad_fire[ACTION_COUNT];
static bool pad_pause;
static bool pad_seen;
static bool pad_connected;
static bool touch_seen;
/* How long each direction or repeating button has been held. */
static float held[ACTION_COUNT];
static bool nav_down[NAV_COUNT];

void input_defaults(KeyBindings out) {
  const KeyBindings defaults = {
      [ACTION_UP] = {KEY_UP, KEY_W, KEY_K},
      [ACTION_DOWN] = {KEY_DOWN, KEY_S, KEY_J},
      [ACTION_LEFT] = {KEY_LEFT, KEY_A, KEY_H},
      [ACTION_RIGHT] = {KEY_RIGHT, KEY_D, KEY_L},
      [ACTION_UNDO] = {KEY_Z, KEY_U, KEY_BACKSPACE},
      [ACTION_REDO] = {KEY_Y},
      [ACTION_RESTART] = {KEY_R},
      [ACTION_HINT] = {KEY_G},
      [ACTION_SOLVE] = {KEY_TAB},
      [ACTION_NEXT] = {KEY_N, KEY_RIGHT_BRACKET},
      [ACTION_PREV] = {KEY_P, KEY_LEFT_BRACKET},
      [ACTION_INSTANT] = {KEY_I},
      [ACTION_SOUND] = {KEY_M},
      [ACTION_ZOOM_IN] = {KEY_EQUAL, KEY_KP_ADD},
      [ACTION_ZOOM_OUT] = {KEY_MINUS, KEY_KP_SUBTRACT},
      [ACTION_RESET_VIEW] = {KEY_ZERO, KEY_KP_0},
  };
  memcpy(out, defaults, sizeof(KeyBindings));
}

const char *input_key_name(int key) {
  static char buf[16];
  static const struct {
    int key;
    const char *name;
  } NAMES[] = {
      {KEY_UP, "Up"},
      {KEY_DOWN, "Down"},
      {KEY_LEFT, "Left"},
      {KEY_RIGHT, "Right"},
      {KEY_SPACE, "Space"},
      {KEY_TAB, "Tab"},
      {KEY_BACKSPACE, "Bksp"},
      {KEY_DELETE, "Del"},
      {KEY_INSERT, "Ins"},
      {KEY_HOME, "Home"},
      {KEY_END, "End"},
      {KEY_PAGE_UP, "PgUp"},
      {KEY_PAGE_DOWN, "PgDn"},
      {KEY_LEFT_SHIFT, "Shift"},
      {KEY_RIGHT_SHIFT, "RShift"},
      {KEY_LEFT_ALT, "Alt"},
      {KEY_RIGHT_ALT, "AltGr"},
      {KEY_CAPS_LOCK, "Caps"},
      {KEY_KP_ADD, "Num+"},
      {KEY_KP_SUBTRACT, "Num-"},
      {KEY_KP_MULTIPLY, "Num*"},
      {KEY_KP_DIVIDE, "Num/"},
      {KEY_KP_DECIMAL, "Num."},
      {KEY_APOSTROPHE, "'"},
      {KEY_COMMA, ","},
      {KEY_MINUS, "-"},
      {KEY_PERIOD, "."},
      {KEY_SEMICOLON, ";"},
      {KEY_EQUAL, "="},
      {KEY_LEFT_BRACKET, "["},
      {KEY_RIGHT_BRACKET, "]"},
      {KEY_BACKSLASH, "\\"},
      {KEY_GRAVE, "`"},
  };

  if (key <= 0) {
    return "";
  }

  for (size_t i = 0; i < sizeof(NAMES) / sizeof(NAMES[0]); i++) {
    if (NAMES[i].key == key) {
      return NAMES[i].name;
    }
  }

  if ((key >= KEY_A && key <= KEY_Z) || (key >= KEY_ZERO && key <= KEY_NINE)) {
    snprintf(buf, sizeof(buf), "%c", (char)key);
  } else if (key >= KEY_KP_0 && key <= KEY_KP_9) {
    snprintf(buf, sizeof(buf), "Num%d", key - KEY_KP_0);
  } else if (key >= KEY_F1 && key <= KEY_F12) {
    snprintf(buf, sizeof(buf), "F%d", key - KEY_F1 + 1);
  } else {
    snprintf(buf, sizeof(buf), "#%d", key);
  }

  return buf;
}

bool input_key_reserved(int key) {
  return key == KEY_ESCAPE || key == KEY_ENTER || key == KEY_KP_ENTER ||
         key == KEY_F1 || key == KEY_F11 || key == KEY_SLASH ||
         key == KEY_LEFT_CONTROL || key == KEY_RIGHT_CONTROL ||
         key == KEY_LEFT_SUPER || key == KEY_RIGHT_SUPER;
}

const char *input_action_label(Action action) {
  return action >= 0 && action < ACTION_COUNT ? LABELS[action] : "";
}

const char *input_action_key(const Settings *settings, Action action) {
  for (int s = 0; s < SETTINGS_KEYS; s++) {
    if (settings->keys[action][s] != 0) {
      return input_key_name(settings->keys[action][s]);
    }
  }

  return "";
}

static bool repeats(Action action) {
  return action <= ACTION_REDO || action == ACTION_ZOOM_IN ||
         action == ACTION_ZOOM_OUT;
}

static int find_gamepad(void) {
  for (int i = 0; i < GAMEPADS; i++) {
    if (IsGamepadAvailable(i)) {
      return i;
    }
  }

  return -1;
}

/* The gamepad button for each action, -1 for none. */
static int pad_button(Action action) {
  switch (action) {
  case ACTION_UP:
    return GAMEPAD_BUTTON_LEFT_FACE_UP;
  case ACTION_DOWN:
    return GAMEPAD_BUTTON_LEFT_FACE_DOWN;
  case ACTION_LEFT:
    return GAMEPAD_BUTTON_LEFT_FACE_LEFT;
  case ACTION_RIGHT:
    return GAMEPAD_BUTTON_LEFT_FACE_RIGHT;
  case ACTION_UNDO:
    return GAMEPAD_BUTTON_RIGHT_FACE_RIGHT;
  case ACTION_REDO:
    return GAMEPAD_BUTTON_RIGHT_FACE_LEFT;
  case ACTION_HINT:
    return GAMEPAD_BUTTON_RIGHT_FACE_UP;
  case ACTION_SOLVE:
    return GAMEPAD_BUTTON_RIGHT_TRIGGER_2;
  case ACTION_RESTART:
    return GAMEPAD_BUTTON_MIDDLE_LEFT;
  case ACTION_NEXT:
    return GAMEPAD_BUTTON_RIGHT_TRIGGER_1;
  case ACTION_PREV:
    return GAMEPAD_BUTTON_LEFT_TRIGGER_1;
  default:
    return -1;
  }
}

/* The D-pad or the left stick held in a direction (0-3: up, down, left,
   right) or button down. */
static bool pad_held(int pad, Action action) {
  int button = pad_button(action);
  if (button >= 0 && IsGamepadButtonDown(pad, button)) {
    return true;
  }

  float x = GetGamepadAxisMovement(pad, GAMEPAD_AXIS_LEFT_X);
  float y = GetGamepadAxisMovement(pad, GAMEPAD_AXIS_LEFT_Y);

  switch (action) {
  case ACTION_UP:
    return y < -STICK_DEADZONE && -y >= fabsf(x);
  case ACTION_DOWN:
    return y > STICK_DEADZONE && y >= fabsf(x);
  case ACTION_LEFT:
    return x < -STICK_DEADZONE && -x > fabsf(y);
  case ACTION_RIGHT:
    return x > STICK_DEADZONE && x > fabsf(y);
  default:
    return false;
  }
}

/* Fires on the press, then repeatedly while held for repeating actions. */
static bool held_fires(Action action, bool down, float dt) {
  if (!down) {
    held[action] = 0.0f;
    return false;
  }

  float before = held[action];
  held[action] += dt;

  if (before == 0.0f) {
    return true;
  }

  if (!repeats(action) || held[action] < REPEAT_DELAY) {
    return false;
  }

  /* One repeat each time the held time crosses a multiple of the rate. */
  int was = (int)((before - REPEAT_DELAY) / REPEAT_RATE);
  int now = (int)((held[action] - REPEAT_DELAY) / REPEAT_RATE);
  return before < REPEAT_DELAY || now > was;
}

static void send_key(int key, bool down) {
  AutomationEvent event = {
      0, down ? EVENT_KEY_DOWN : EVENT_KEY_UP, {key, 0, 0, 0}};
  PlayAutomationEvent(event);
}

/* Presses the menu keys for the gamepad. A key pressed one frame is
   released the next, so each press reads as a fresh key press. */
static void drive_menus(int pad, float dt, bool start_backs) {
  static const int KEYS[NAV_COUNT] = {KEY_UP,    KEY_DOWN,  KEY_LEFT,
                                      KEY_RIGHT, KEY_ENTER, KEY_ESCAPE};
  bool fire[NAV_COUNT] = {false};

  if (pad >= 0) {
    for (int d = 0; d < 4; d++) {
      fire[d] = held_fires((Action)d, pad_held(pad, (Action)d), dt);
    }

    bool start = IsGamepadButtonPressed(pad, GAMEPAD_BUTTON_MIDDLE_RIGHT);
    fire[NAV_ACCEPT] =
        IsGamepadButtonPressed(pad, GAMEPAD_BUTTON_RIGHT_FACE_DOWN) ||
        (start && !start_backs);
    fire[NAV_BACK] =
        IsGamepadButtonPressed(pad, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT) ||
        (start && start_backs);
  }

  for (int i = 0; i < NAV_COUNT; i++) {
    if (nav_down[i]) {
      send_key(KEYS[i], false);
      nav_down[i] = false;
    } else if (fire[i]) {
      send_key(KEYS[i], true);
      nav_down[i] = true;
    }
  }
}

void input_update(float dt, bool menu, bool start_backs) {
  int pad = find_gamepad();
  memset(pad_fire, 0, sizeof(pad_fire));
  pad_pause = false;
  pad_connected = pad >= 0 && !pad_seen;
  pad_seen = pad >= 0;
  if (GetTouchPointCount() > 0) {
    touch_seen = true;
  }

  if (menu || pad < 0) {
    drive_menus(pad, dt, start_backs);
    if (pad < 0) {
      memset(held, 0, sizeof(held));
    } else {
      /* Menus use only the directions, but the other buttons' timers must
         still see a release, or the next press back in play is lost. */
      for (int a = 4; a < ACTION_COUNT; a++) {
        (void)held_fires((Action)a, pad_held(pad, (Action)a), dt);
      }
    }

    return;
  }

  /* Release any menu key still down from the last frame. */
  drive_menus(-1, dt, false);

  for (int a = 0; a < ACTION_COUNT; a++) {
    pad_fire[a] = held_fires((Action)a, pad_held(pad, (Action)a), dt);
  }

  pad_pause = IsGamepadButtonPressed(pad, GAMEPAD_BUTTON_MIDDLE_RIGHT);
}

bool input_action(const Settings *settings, Action action) {
  if (action < 0 || action >= ACTION_COUNT) {
    return false;
  }

  if (pad_fire[action]) {
    return true;
  }

  if (input_ctrl_down()) {
    return false;
  }

  for (int s = 0; s < SETTINGS_KEYS; s++) {
    int key = settings->keys[action][s];
    if (key == 0) {
      continue;
    }

    if (IsKeyPressed(key) || (repeats(action) && IsKeyPressedRepeat(key))) {
      return true;
    }
  }

  return false;
}

bool input_gamepad_pause(void) {
  return pad_pause;
}

bool input_touch_seen(void) {
  return touch_seen;
}

bool input_gamepad_connected(void) {
  return pad_connected;
}

bool input_pull_held(void) {
  if (input_shift_down()) {
    return true;
  }

  int pad = find_gamepad();
  return pad >= 0 && IsGamepadButtonDown(pad, GAMEPAD_BUTTON_LEFT_TRIGGER_2);
}

bool input_key_hit(int key) {
  return IsKeyPressed(key) || IsKeyPressedRepeat(key);
}

bool input_ctrl_down(void) {
  return IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
}

bool input_shift_down(void) {
  return IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
}

bool input_confirm_pressed(void) {
  return IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) ||
         IsKeyPressed(KEY_SPACE);
}
