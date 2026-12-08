#include "sprites.h"

const SpriteTheme SPRITE_THEMES[SPRITE_THEME_COUNT] = {
    /* Warehouse: concrete and red brick. */
    {{192, 528, 64, 64}, {320, 320, 64, 64}, {384, 320, 64, 64}},
    /* Garden: grass and brown brick. */
    {{448, 128, 64, 64}, {64, 320, 64, 64}, {448, 64, 64, 64}},
    /* Quarry: sand and grey stone. */
    {{64, 128, 64, 64}, {320, 192, 64, 64}, {320, 384, 64, 64}},
};

const Rectangle SPRITE_FLOOR = {192, 528, 64, 64};
const Rectangle SPRITE_GOAL_MARK = {0, 576, 20, 20};
const Rectangle SPRITE_DOOR = {384, 448, 64, 64};
const Rectangle SPRITE_COIN = {128, 568, 28, 28};

const Rectangle SPRITE_BOX[GAME_COLORS] = {{384, 192, 64, 64},
                                           {128, 0, 64, 64},
                                           {384, 64, 64, 64},
                                           {128, 128, 64, 64},
                                           {0, 128, 64, 64}};
const Rectangle SPRITE_BOX_DONE[GAME_COLORS] = {{384, 0, 64, 64},
                                                {0, 320, 64, 64},
                                                {0, 256, 64, 64},
                                                {256, 448, 64, 64},
                                                {0, 128, 64, 64}};

const Rectangle SPRITE_PLAYER[4][3] = {
    {{554, 158, 42, 50}, {546, 350, 42, 50}, {546, 300, 42, 50}},
    {{558, 0, 42, 50}, {554, 208, 42, 50}, {557, 108, 42, 50}},
    {{543, 440, 45, 50}, {543, 490, 45, 50}, {538, 548, 45, 50}},
    {{512, 108, 45, 50}, {493, 548, 45, 50}, {448, 548, 45, 50}},
};
