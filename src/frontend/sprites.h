#ifndef SOKOBANI_SPRITES_H
#define SOKOBANI_SPRITES_H

/* Regions of assets/sprites/sokobani_spritesheet.png (Kenney Sokoban pack),
   drawn with ui_sprite. */

#include "game.h"

#include <raylib.h>

/* The ground, goal floor and walls a level is drawn with. */
typedef struct {
  Rectangle floor;
  Rectangle goal_floor;
  Rectangle wall;
} SpriteTheme;

enum { SPRITE_THEME_COUNT = 3 };

/* Warehouse, garden and quarry; the warehouse comes first. */
extern const SpriteTheme SPRITE_THEMES[SPRITE_THEME_COUNT];

/* The warehouse floor, which tints well, so ice is drawn with it. */
extern const Rectangle SPRITE_FLOOR;
extern const Rectangle SPRITE_GOAL_MARK;
extern const Rectangle SPRITE_DOOR;
extern const Rectangle SPRITE_COIN;

/* A box of each color, and the same box on a goal of its color. Steel,
   last, never sits on a goal of its own. */
extern const Rectangle SPRITE_BOX[GAME_COLORS];
extern const Rectangle SPRITE_BOX_DONE[GAME_COLORS];

/* Idle frame followed by two walking frames, indexed by Direction. */
extern const Rectangle SPRITE_PLAYER[4][3];

#endif
