#ifndef SOKOBANI_INPUT_H
#define SOKOBANI_INPUT_H

/* Bindable actions for play, read from the keyboard through the player's
   key bindings and from a gamepad. Menus keep fixed keys (arrows, Enter,
   Escape); a gamepad drives them by pressing those keys on its behalf. */

#include "settings.h"

#include <stdbool.h>

/* The default key bindings, in raylib key codes. */
void input_defaults(KeyBindings out);

/* A short name for a key such as "W", "Up" or "Tab", or "" for none. */
const char *input_key_name(int key);

/* Keys that cannot be bound because menus and dialogs rely on them. */
bool input_key_reserved(int key);

/* What the action does, for the settings screen. */
const char *input_action_label(Action action);

/* The name of the first key bound to action, or "" if none is. */
const char *input_action_key(const Settings *settings, Action action);

/* Reads the gamepad. Call once per frame before any input is read. In menu
   mode the gamepad presses arrow keys, Enter and Escape (or, with
   start_backs, Start presses Escape so it closes the pause menu); in play
   mode it triggers actions instead. */
void input_update(float dt, bool menu, bool start_backs);

/* True if a bound key or the gamepad triggered action this frame. Moves,
   undo, redo and zoom repeat while held. Never true while Ctrl is down, so
   Ctrl shortcuts do not also trigger the plain key's action. */
bool input_action(const Settings *settings, Action action);

/* True if the gamepad's Start button was pressed in play mode. */
bool input_gamepad_pause(void);

/* True while Shift or the gamepad's left trigger is held, which turns a
   move into a pull. */
bool input_pull_held(void);

/* True once the screen has been touched, which shows the touch controls
   in play. */
bool input_touch_seen(void);

/* True on the frame a gamepad is first seen. */
bool input_gamepad_connected(void);

/* ---- Raw keys ------------------------------------------------------------ */

/* True when key goes down, and again as it repeats while held. */
bool input_key_hit(int key);

/* True while either Ctrl key is held. */
bool input_ctrl_down(void);

/* True while either Shift key is held. */
bool input_shift_down(void);

/* True if Enter, keypad Enter or Space was pressed: the key that activates
   the focused item in a menu. */
bool input_confirm_pressed(void);

#endif
