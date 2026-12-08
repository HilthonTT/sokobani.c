#ifndef SOKOBANI_GAME_H
#define SOKOBANI_GAME_H

#include <stdbool.h>
#include <stddef.h>

enum {
  GAME_MAX_WIDTH = 64,
  GAME_MAX_HEIGHT = 64,
  GAME_MAX_HISTORY = 4096,
  GAME_CELLS = GAME_MAX_WIDTH * GAME_MAX_HEIGHT,
  /* Box colors: plain, the colored ones, then steel. A box only counts on
     a goal of its own color, and no goal takes steel. */
  GAME_COLORS = 5,
  /* The most pulls a level can grant. */
  GAME_MAX_PULLS = 99,
};

/* A move: a step in one of four directions, or the same step pulling the
   box behind the player along instead of walking away from it. Lists of
   moves, such as the solver's, hold pulls too. */
typedef enum {
  DIR_UP,
  DIR_DOWN,
  DIR_LEFT,
  DIR_RIGHT,
  DIR_PULL_UP,
  DIR_PULL_DOWN,
  DIR_PULL_LEFT,
  DIR_PULL_RIGHT,
} Direction;

/* DIR_PULL added to a direction makes it a pull; DIR_MASK takes the
   direction back out. */
enum { DIR_PULL = DIR_PULL_UP, DIR_MASK = 3 };

/* The step dir takes across and down the board, pull or not: -1, 0 or 1. */
int game_dir_dx(Direction dir);

int game_dir_dy(Direction dir);

/* The direction opposite dir, without the pull. */
Direction game_dir_opposite(Direction dir);

typedef enum { MOVE_BLOCKED, MOVE_STEP, MOVE_PUSH, MOVE_PULL } MoveResult;

typedef enum {
  COLOR_PLAIN,
  COLOR_RED,
  COLOR_BLUE,
  COLOR_GREY,
  /* A steel crate is too heavy to slide on ice or to pull, and fills no
     goal: it is there to block, hold plates and fill water. */
  COLOR_STEEL,
} BoxColor;

typedef enum {
  CELL_VOID,
  CELL_WALL,
  CELL_FLOOR,
  CELL_GOAL,
  CELL_BOX,
  CELL_BOX_ON_GOAL,
  CELL_PLAYER,
  CELL_PLAYER_ON_GOAL,
} Cell;

/* What a cell is made of, whatever stands on it. */
typedef enum {
  FLOOR_VOID,
  FLOOR_WALL,
  FLOOR_PLAIN,
  FLOOR_GOAL,
  /* A box pushed onto ice slides on until something stops it. */
  FLOOR_ICE,
  /* Nothing can stand in water. A box pushed in sinks and fills it, leaving
     plain floor. */
  FLOOR_WATER,
  /* Doors are open while every plate holds a box. */
  FLOOR_PLATE,
  FLOOR_DOOR,
} Floor;

/* What the last successful game_move did, for animation. */
typedef struct {
  MoveResult result;
  int box_from_x;
  int box_from_y;
  int box_to_x;
  int box_to_y;
  /* The pushed box slid this many cells past the one it was pushed onto. */
  int slid;
  /* The pushed box sank into water at box_to. */
  bool sank;
  bool coin;
  bool doors_changed;
} GameEvent;

typedef struct {
  int width;
  int height;
  /* A Floor per cell. */
  unsigned char tiles[GAME_MAX_HEIGHT][GAME_MAX_WIDTH];
  /* The color a goal takes. */
  unsigned char goal_color[GAME_MAX_HEIGHT][GAME_MAX_WIDTH];
  /* 0 for no box, otherwise 1 + the box's color. */
  unsigned char boxes[GAME_MAX_HEIGHT][GAME_MAX_WIDTH];
  bool coins[GAME_MAX_HEIGHT][GAME_MAX_WIDTH];
  int player_x;
  int player_y;
  /* Boxes still on the board: a box that sinks is gone. */
  int box_count;
  int goal_count;
  int plate_count;
  int coin_count;
  int coins_taken;
  int pulls_max;
  int pulls_left;
  bool doors_open;
  bool has_ice;
  int moves;
  /* Pushes and pulls: every move that moves a box. */
  int pushes;
  GameEvent last;
  unsigned short history[GAME_MAX_HISTORY];
  int history_start;
  int history_len;
  int redo_len;
} Game;

typedef bool GameMask[GAME_MAX_HEIGHT][GAME_MAX_WIDTH];

/* Loads a level in XSB notation. Besides the usual "#", " ", ".", "$", "*",
   "@" and "+":

     R B G   red, blue and grey boxes      r b g   goals for them
     S       steel crate
     =       ice                           ~       water
     ^       pressure plate                |       door
     o       coin

   A level can also hold a line "Pulls: N", granting N pulls, and a
   "Floor:" line followed by a second grid that gives the floor under the
   boxes and player of the first one, where a single character cannot say
   both. Each color needs as many boxes as goals; with water or plates on
   the board there may be more boxes than goals. Steel crates need no
   goals. */
bool game_load(Game *game, const char *level, const char **err);

MoveResult game_move(Game *game, Direction dir);

bool game_undo(Game *game);

bool game_redo(Game *game);

bool game_is_solved(const Game *game);

/* Goals holding a box of their own color. */
int game_boxes_on_goal(const Game *game);

Cell game_cell(const Game *game, int x, int y);

Floor game_floor(const Game *game, int x, int y);

/* The color of the box at (x, y), or -1 if there is none. */
int game_box(const Game *game, int x, int y);

/* The color of the goal at (x, y), or -1 if it is not a goal. */
int game_goal(const Game *game, int x, int y);

bool game_coin(const Game *game, int x, int y);

/* Shortest walk to (x, y) without pushing anything. Writes the moves to out
   and returns their count, or -1 if the cell is unreachable or the path is
   longer than max. */
int game_walk_path(const Game *game, int x, int y, Direction *out, int max);

/* Marks every cell the box at (bx, by) can be pushed to, leaving the other
   boxes where they are. Returns false if there is no box at (bx, by). */
bool game_push_targets(const Game *game, int bx, int by, GameMask targets);

/* Moves (walks and pushes) that bring the box at (bx, by) to (x, y) with the
   fewest pushes. Same return convention as game_walk_path. */
int game_push_path(const Game *game, int bx, int by, int x, int y,
                   Direction *out, int max);

/* Walks behind the box at (bx, by) and pushes it once in dir, applying the
   moves to game without recording history. Writes the moves to out and
   returns their count, or -1 if the push is impossible or needs more than
   max moves. */
int game_append_push(Game *game, int bx, int by, Direction dir, Direction *out,
                     int max);

/* As game_append_push, but walks to the side of the box that dir points to
   and pulls it one cell in dir. */
int game_append_pull(Game *game, int bx, int by, Direction dir, Direction *out,
                     int max);

/* The fewest box moves that could bring a box from each cell to (gx, gy),
   ignoring every other box and allowing for slides on ice, filled water,
   open doors and pulls: a lower bound, never too high. Cells that can never
   reach it get 0xFFFF. dist is indexed by y * GAME_MAX_WIDTH + x. */
void game_box_distances(const Game *game, int gx, int gy,
                        unsigned short dist[GAME_CELLS]);

/* Marks every box that is off goal and can never reach one: it sits where
   no push leads to a goal of its color, or it is frozen against walls and
   other boxes, and too few boxes of its color are left free to fill that
   color's goals. Any marked box means the level can no longer be solved.
   Returns the number of marked boxes. Reports no false alarms, but can miss
   deadlocks that need more than local reasoning, and reports none while
   pulls are left. */
int game_deadlocks(const Game *game, GameMask dead);

/* Writes the current position as a level game_load reads back. Returns
   false if size is too small. */
bool game_export(const Game *game, char *buf, size_t size);

#endif
