#include "game.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

/* A history entry packs one move into 16 bits. */
enum {
  HISTORY_DIR_MASK = 0x3,
  HISTORY_PUSH = 0x4,
  HISTORY_PULL = 0x8,
  HISTORY_COIN = 0x10,
  HISTORY_SANK = 0x20,
  HISTORY_SLID_SHIFT = 6,
  HISTORY_SLID_MASK = 0x3F,
  HISTORY_COLOR_SHIFT = 12,
  HISTORY_COLOR_MASK = 0x7,
};

_Static_assert(GAME_MAX_WIDTH - 2 <= HISTORY_SLID_MASK &&
                   GAME_MAX_HEIGHT - 2 <= HISTORY_SLID_MASK,
               "a slide must fit in a history entry");
_Static_assert(GAME_COLORS - 1 <= HISTORY_COLOR_MASK,
               "a box color must fit in a history entry");

static const int DX[] = {0, 0, -1, 1};
static const int DY[] = {-1, 1, 0, 0};

enum { NO_DIST = 0xFFFF };

int game_dir_dx(Direction dir) {
  return DX[dir & DIR_MASK];
}

int game_dir_dy(Direction dir) {
  return DY[dir & DIR_MASK];
}

Direction game_dir_opposite(Direction dir) {
  static const Direction OPPOSITE[4] = {DIR_DOWN, DIR_UP, DIR_RIGHT, DIR_LEFT};
  return OPPOSITE[dir & DIR_MASK];
}

static bool in_bounds(const Game *game, int x, int y) {
  return x >= 0 && y >= 0 && x < game->width && y < game->height;
}

static bool is_wall(const Game *game, int x, int y) {
  return !in_bounds(game, x, y) || game->tiles[y][x] == FLOOR_WALL ||
         game->tiles[y][x] == FLOOR_VOID;
}

static bool door_closed(const Game *game, bool doors_open, int x, int y) {
  return !doors_open && game->tiles[y][x] == FLOOR_DOOR;
}

/* True if the player could step onto (x, y), boxes as in boxes. */
static bool player_free(const Game *game, const unsigned char *boxes,
                        bool doors_open, int x, int y) {
  return !is_wall(game, x, y) && game->tiles[y][x] != FLOOR_WATER &&
         !door_closed(game, doors_open, x, y) &&
         boxes[y * GAME_MAX_WIDTH + x] == 0;
}

/* True if a box could be pushed onto (x, y). Water takes it. */
static bool box_free(const Game *game, const unsigned char *boxes,
                     bool doors_open, int x, int y) {
  return !is_wall(game, x, y) && !door_closed(game, doors_open, x, y) &&
         boxes[y * GAME_MAX_WIDTH + x] == 0;
}

static bool plates_held(const Game *game, const unsigned char *boxes) {
  if (game->plate_count == 0) {
    return false;
  }

  for (int y = 0; y < game->height; y++) {
    for (int x = 0; x < game->width; x++) {
      if (game->tiles[y][x] == FLOOR_PLATE &&
          boxes[y * GAME_MAX_WIDTH + x] == 0) {
        return false;
      }
    }
  }

  return true;
}

static bool update_doors(Game *game) {
  bool open = plates_held(game, &game->boxes[0][0]);
  bool changed = open != game->doors_open;
  game->doors_open = open;

  return changed;
}

_Static_assert(GAME_MAX_WIDTH == 64 && GAME_MAX_HEIGHT == 64,
               "update the size in game_load's error message");

static bool set_error(const char **err, const char *msg) {
  if (err != NULL) {
    *err = msg;
  }

  return false;
}

static bool mark_interior(Game *game) {
  static int stack[GAME_CELLS];
  bool seen[GAME_MAX_HEIGHT][GAME_MAX_WIDTH];
  int top = 0;

  memset(seen, 0, sizeof(seen));
  seen[game->player_y][game->player_x] = true;
  stack[top++] = game->player_y * GAME_MAX_WIDTH + game->player_x;

  while (top > 0) {
    int pos = stack[--top];
    int x = pos % GAME_MAX_WIDTH;
    int y = pos / GAME_MAX_WIDTH;

    for (int d = 0; d < 4; d++) {
      int nx = x + DX[d];
      int ny = y + DY[d];

      if (!in_bounds(game, nx, ny) || game->tiles[ny][nx] == FLOOR_VOID) {
        return false;
      }

      if (game->tiles[ny][nx] == FLOOR_WALL || seen[ny][nx]) {
        continue;
      }

      seen[ny][nx] = true;
      stack[top++] = ny * GAME_MAX_WIDTH + nx;
    }
  }

  for (int y = 0; y < game->height; y++) {
    for (int x = 0; x < game->width; x++) {
      if (game->tiles[y][x] != FLOOR_WALL && !seen[y][x]) {
        game->tiles[y][x] = FLOOR_VOID;
        game->boxes[y][x] = 0;
        game->coins[y][x] = false;
      }
    }
  }

  return true;
}

static int goal_color_of(char c) {
  switch (c) {
  case '.':
  case '*':
  case '+':
    return COLOR_PLAIN;
  case 'r':
    return COLOR_RED;
  case 'b':
    return COLOR_BLUE;
  case 'g':
    return COLOR_GREY;
  default:
    return -1;
  }
}

static int box_color_of(char c) {
  switch (c) {
  case '$':
  case '*':
    return COLOR_PLAIN;
  case 'R':
    return COLOR_RED;
  case 'B':
    return COLOR_BLUE;
  case 'G':
    return COLOR_GREY;
  case 'S':
    return COLOR_STEEL;
  default:
    return -1;
  }
}

/* The floor a character stands for, besides goals. */
static int floor_of(char c) {
  switch (c) {
  case '#':
    return FLOOR_WALL;
  case '=':
    return FLOOR_ICE;
  case '~':
    return FLOOR_WATER;
  case '^':
    return FLOOR_PLATE;
  case '|':
    return FLOOR_DOOR;
  case ' ':
  case '-':
  case '_':
  case '$':
  case '@':
  case 'R':
  case 'B':
  case 'G':
  case 'S':
  case 'o':
    return FLOOR_PLAIN;
  default:
    return -1;
  }
}

/* Reads one character of the main grid. Returns false if it is unknown. */
static bool load_cell(Game *game, int x, int y, char c, int *players) {
  int goal = goal_color_of(c);
  int box = box_color_of(c);

  if (goal >= 0) {
    game->tiles[y][x] = FLOOR_GOAL;
    game->goal_color[y][x] = (unsigned char)goal;
  } else {
    int floor = floor_of(c);
    if (floor < 0) {
      return false;
    }

    game->tiles[y][x] = (unsigned char)floor;
  }

  if (box >= 0) {
    game->boxes[y][x] = (unsigned char)(box + 1);
  }

  if (c == '@' || c == '+') {
    game->player_x = x;
    game->player_y = y;
    (*players)++;
  }

  game->coins[y][x] = c == 'o';

  return true;
}

/* Reads one character of the "Floor:" grid, which only changes the floor
   under a cell of the main grid. */
static bool load_floor(Game *game, int x, int y, char c, const char **err) {
  if (c == ' ' || c == '-' || c == '_' || c == '#') {
    return true;
  }

  if (x >= game->width || y >= game->height ||
      game->tiles[y][x] == FLOOR_WALL) {
    return set_error(err, "the floor grid does not fit the level");
  }

  int goal = goal_color_of(c);
  if (goal >= 0 && c != '*' && c != '+') {
    game->tiles[y][x] = FLOOR_GOAL;
    game->goal_color[y][x] = (unsigned char)goal;
  } else if (c == 'o') {
    game->tiles[y][x] = FLOOR_PLAIN;
    game->coins[y][x] = true;
  } else if (c == '=' || c == '~' || c == '^' || c == '|') {
    game->tiles[y][x] = (unsigned char)floor_of(c);
  } else {
    return set_error(err, "the floor grid contains an unknown character");
  }

  return true;
}

static bool line_starts(const char *line, size_t len, const char *prefix) {
  size_t n = strlen(prefix);
  if (len < n) {
    return false;
  }

  for (size_t i = 0; i < n; i++) {
    if (tolower((unsigned char)line[i]) != prefix[i]) {
      return false;
    }
  }

  return true;
}

/* Reads "Pulls: N". */
static bool load_pulls(Game *game, const char *line, size_t len) {
  size_t i = strlen("pulls:");
  while (i < len && line[i] == ' ') {
    i++;
  }

  if (i == len) {
    return false;
  }

  int value = 0;
  for (; i < len; i++) {
    if (!isdigit((unsigned char)line[i])) {
      return false;
    }

    value = value * 10 + (line[i] - '0');
    if (value > GAME_MAX_PULLS) {
      return false;
    }
  }

  game->pulls_max = value;
  return true;
}

/* Checks the counts of boxes and goals of each color, and sets the totals.
   With water or plates a level may hold spare boxes. */
static bool check_counts(Game *game, const char **err) {
  int boxes[GAME_COLORS] = {0};
  int goals[GAME_COLORS] = {0};
  bool water = false;
  int doors = 0;

  for (int y = 0; y < game->height; y++) {
    for (int x = 0; x < game->width; x++) {
      int tile = game->tiles[y][x];
      bool occupied = game->boxes[y][x] != 0 ||
                      (x == game->player_x && y == game->player_y);

      if (tile == FLOOR_GOAL) {
        goals[game->goal_color[y][x]]++;
      } else if (tile == FLOOR_WATER) {
        if (occupied) {
          return set_error(err, "a box or the player stands in water");
        }

        water = true;
      } else if (tile == FLOOR_PLATE) {
        game->plate_count++;
      } else if (tile == FLOOR_DOOR) {
        doors++;
      } else if (tile == FLOOR_ICE) {
        game->has_ice = true;
      }

      if (game->boxes[y][x] != 0) {
        boxes[game->boxes[y][x] - 1]++;
      }

      if (game->coins[y][x]) {
        if (tile != FLOOR_PLAIN) {
          return set_error(err, "a coin lies on something other than floor");
        }

        if (x == game->player_x && y == game->player_y) {
          game->coins[y][x] = false;
        } else {
          game->coin_count++;
        }
      }
    }
  }

  bool spares = water || game->plate_count > 0;
  for (int c = 0; c < GAME_COLORS; c++) {
    game->box_count += boxes[c];
    game->goal_count += goals[c];

    if (c == COLOR_STEEL) {
      continue;
    }

    if (spares ? boxes[c] < goals[c] : boxes[c] != goals[c]) {
      return set_error(err, spares ? "there are fewer boxes than goals"
                                   : "number of boxes and goals differ");
    }
  }

  if (game->box_count == 0) {
    return set_error(err, "level has no boxes");
  }

  if (game->goal_count == 0) {
    return set_error(err, "level has no goals");
  }

  if (doors > 0 && game->plate_count == 0) {
    return set_error(err, "level has doors but no plates to open them");
  }

  return true;
}

bool game_load(Game *game, const char *level, const char **err) {
  int players = 0;
  int y = 0;
  bool floor_grid = false;
  int floor_y = 0;

  memset(game, 0, sizeof(*game));

  for (const char *line = level; *line != '\0';) {
    size_t len = strcspn(line, "\n");
    const char *next = line[len] == '\0' ? line + len : line + len + 1;

    if (len == 0) {
      line = next;
      continue;
    }

    if (memchr(line, ':', len) != NULL) {
      if (line_starts(line, len, "floor:")) {
        floor_grid = true;
      } else if (!line_starts(line, len, "pulls:") ||
                 !load_pulls(game, line, len)) {
        return set_error(err, "level contains an unknown line");
      }

      line = next;
      continue;
    }

    int row = floor_grid ? floor_y : y;
    if (len > GAME_MAX_WIDTH || row >= GAME_MAX_HEIGHT) {
      return set_error(err, "level is larger than 64x64");
    }

    for (size_t i = 0; i < len; i++) {
      int x = (int)i;

      if (floor_grid) {
        if (!load_floor(game, x, row, line[i], err)) {
          return false;
        }
      } else if (!load_cell(game, x, row, line[i], &players)) {
        return set_error(err, "level contains an unknown character");
      }
    }

    if (floor_grid) {
      floor_y++;
    } else {
      if ((int)len > game->width) {
        game->width = (int)len;
      }

      y++;
      game->height = y;
    }

    line = next;
  }

  if (players != 1) {
    return set_error(err, "level must contain exactly one player");
  }

  if (!mark_interior(game)) {
    return set_error(err, "level is not enclosed by walls");
  }

  if (!check_counts(game, err)) {
    return false;
  }

  game->pulls_left = game->pulls_max;
  update_doors(game);

  return true;
}

static void history_push(Game *game, unsigned short entry) {
  if (game->history_len == GAME_MAX_HISTORY) {
    game->history_start = (game->history_start + 1) % GAME_MAX_HISTORY;
    game->history_len--;
  }

  int index = (game->history_start + game->history_len) % GAME_MAX_HISTORY;
  game->history[index] = entry;
  game->history_len++;
  game->redo_len = 0;
}

static bool take_coin(Game *game) {
  int x = game->player_x;
  int y = game->player_y;
  if (!game->coins[y][x]) {
    return false;
  }

  game->coins[y][x] = false;
  game->coins_taken++;

  return true;
}

static MoveResult pull(Game *game, int dir, GameEvent *event,
                       unsigned short *entry) {
  const unsigned char *boxes = &game->boxes[0][0];
  int px = game->player_x;
  int py = game->player_y;
  int nx = px + DX[dir];
  int ny = py + DY[dir];
  int bx = px - DX[dir];
  int by = py - DY[dir];

  if (game->pulls_left <= 0 || !in_bounds(game, bx, by) ||
      game->boxes[by][bx] == 0 || game->boxes[by][bx] - 1 == COLOR_STEEL ||
      !player_free(game, boxes, game->doors_open, nx, ny)) {
    return MOVE_BLOCKED;
  }

  game->boxes[py][px] = game->boxes[by][bx];
  game->boxes[by][bx] = 0;
  game->player_x = nx;
  game->player_y = ny;
  game->pulls_left--;
  game->pushes++;
  game->moves++;

  *event = (GameEvent){.result = MOVE_PULL,
                       .box_from_x = bx,
                       .box_from_y = by,
                       .box_to_x = px,
                       .box_to_y = py};
  event->coin = take_coin(game);
  *entry =
      (unsigned short)(dir | HISTORY_PULL | (event->coin ? HISTORY_COIN : 0));

  return MOVE_PULL;
}

/* Moves the player one cell, pushing or pulling a box if the move calls
   for it, and fills in event and entry, the move's history entry. Records
   no history itself. */
static MoveResult step(Game *game, Direction move, GameEvent *event,
                       unsigned short *entry) {
  int dir = (int)move & DIR_MASK;
  const unsigned char *boxes = &game->boxes[0][0];
  bool open = game->doors_open;
  int nx = game->player_x + DX[dir];
  int ny = game->player_y + DY[dir];

  /* A pull with no box to pull is an ordinary step. */
  if (((int)move & DIR_PULL) != 0 && pull(game, dir, event, entry) != 0) {
    event->doors_changed = update_doors(game);
    return MOVE_PULL;
  }

  if (is_wall(game, nx, ny) || game->tiles[ny][nx] == FLOOR_WATER ||
      door_closed(game, open, nx, ny)) {
    return MOVE_BLOCKED;
  }

  *event = (GameEvent){.result = MOVE_STEP};
  unsigned flags = 0;

  if (game->boxes[ny][nx] != 0) {
    int tx = nx + DX[dir];
    int ty = ny + DY[dir];
    if (!box_free(game, boxes, open, tx, ty)) {
      return MOVE_BLOCKED;
    }

    int color = game->boxes[ny][nx] - 1;
    int slid = 0;
    bool sank = game->tiles[ty][tx] == FLOOR_WATER;
    game->boxes[ny][nx] = 0;

    while (!sank && color != COLOR_STEEL && game->tiles[ty][tx] == FLOOR_ICE &&
           box_free(game, boxes, open, tx + DX[dir], ty + DY[dir])) {
      tx += DX[dir];
      ty += DY[dir];
      slid++;
      sank = game->tiles[ty][tx] == FLOOR_WATER;
    }

    if (sank) {
      game->tiles[ty][tx] = FLOOR_PLAIN;
      game->box_count--;
      flags |= HISTORY_SANK | ((unsigned)color << HISTORY_COLOR_SHIFT);
    } else {
      game->boxes[ty][tx] = (unsigned char)(color + 1);
    }

    game->pushes++;
    flags |= HISTORY_PUSH | ((unsigned)slid << HISTORY_SLID_SHIFT);
    *event = (GameEvent){.result = MOVE_PUSH,
                         .box_from_x = nx,
                         .box_from_y = ny,
                         .box_to_x = tx,
                         .box_to_y = ty,
                         .slid = slid,
                         .sank = sank};
  }

  game->player_x = nx;
  game->player_y = ny;
  game->moves++;

  if (take_coin(game)) {
    event->coin = true;
    flags |= HISTORY_COIN;
  }

  event->doors_changed = update_doors(game);
  *entry = (unsigned short)((unsigned)dir | flags);

  return event->result;
}

MoveResult game_move(Game *game, Direction dir) {
  GameEvent event = {0};
  unsigned short entry = 0;
  MoveResult result = step(game, dir, &event, &entry);

  if (result != MOVE_BLOCKED) {
    history_push(game, entry);
    game->last = event;
  }

  return result;
}

bool game_undo(Game *game) {
  if (game->history_len == 0) {
    return false;
  }

  game->history_len--;
  game->redo_len++;
  int index = (game->history_start + game->history_len) % GAME_MAX_HISTORY;
  unsigned entry = game->history[index];
  int dir = (int)(entry & HISTORY_DIR_MASK);
  int x = game->player_x;
  int y = game->player_y;
  int px = x - DX[dir];
  int py = y - DY[dir];

  if (entry & HISTORY_PULL) {
    game->boxes[py - DY[dir]][px - DX[dir]] = game->boxes[py][px];
    game->boxes[py][px] = 0;
    game->pulls_left++;
    game->pushes--;
  } else if (entry & HISTORY_PUSH) {
    int slid = (int)((entry >> HISTORY_SLID_SHIFT) & HISTORY_SLID_MASK);
    int fx = x + DX[dir] * (slid + 1);
    int fy = y + DY[dir] * (slid + 1);

    if (entry & HISTORY_SANK) {
      int color = (int)((entry >> HISTORY_COLOR_SHIFT) & HISTORY_COLOR_MASK);
      game->tiles[fy][fx] = FLOOR_WATER;
      game->boxes[y][x] = (unsigned char)(color + 1);
      game->box_count++;
    } else {
      game->boxes[y][x] = game->boxes[fy][fx];
      game->boxes[fy][fx] = 0;
    }

    game->pushes--;
  }

  if (entry & HISTORY_COIN) {
    game->coins[y][x] = true;
    game->coins_taken--;
  }

  game->player_x = px;
  game->player_y = py;
  game->moves--;
  update_doors(game);

  return true;
}

bool game_redo(Game *game) {
  if (game->redo_len == 0) {
    return false;
  }

  int index = (game->history_start + game->history_len) % GAME_MAX_HISTORY;
  unsigned entry = game->history[index];
  int move = (int)(entry & HISTORY_DIR_MASK) |
             ((entry & HISTORY_PULL) != 0 ? DIR_PULL : 0);
  GameEvent event = {0};
  unsigned short replayed = 0;

  if (step(game, (Direction)move, &event, &replayed) == MOVE_BLOCKED) {
    game->redo_len = 0;
    return false;
  }

  game->last = event;
  game->history_len++;
  game->redo_len--;

  return true;
}

static bool box_on_goal(const Game *game, int x, int y) {
  return game->boxes[y][x] != 0 && game->tiles[y][x] == FLOOR_GOAL &&
         game->boxes[y][x] - 1 == game->goal_color[y][x];
}

int game_boxes_on_goal(const Game *game) {
  int count = 0;
  for (int y = 0; y < game->height; y++) {
    for (int x = 0; x < game->width; x++) {
      if (box_on_goal(game, x, y)) {
        count++;
      }
    }
  }

  return count;
}

bool game_is_solved(const Game *game) {
  return game->goal_count > 0 && game_boxes_on_goal(game) == game->goal_count;
}

Cell game_cell(const Game *game, int x, int y) {
  if (!in_bounds(game, x, y)) {
    return CELL_VOID;
  }

  bool goal = game->tiles[y][x] == FLOOR_GOAL;
  if (x == game->player_x && y == game->player_y) {
    return goal ? CELL_PLAYER_ON_GOAL : CELL_PLAYER;
  }

  if (game->boxes[y][x] != 0) {
    return box_on_goal(game, x, y) ? CELL_BOX_ON_GOAL : CELL_BOX;
  }

  switch (game->tiles[y][x]) {
  case FLOOR_VOID:
    return CELL_VOID;
  case FLOOR_WALL:
    return CELL_WALL;
  case FLOOR_GOAL:
    return CELL_GOAL;
  default:
    return CELL_FLOOR;
  }
}

Floor game_floor(const Game *game, int x, int y) {
  return in_bounds(game, x, y) ? (Floor)game->tiles[y][x] : FLOOR_VOID;
}

int game_box(const Game *game, int x, int y) {
  return in_bounds(game, x, y) ? game->boxes[y][x] - 1 : -1;
}

int game_goal(const Game *game, int x, int y) {
  return in_bounds(game, x, y) && game->tiles[y][x] == FLOOR_GOAL
             ? game->goal_color[y][x]
             : -1;
}

bool game_coin(const Game *game, int x, int y) {
  return in_bounds(game, x, y) && game->coins[y][x];
}

enum {
  CELLS = GAME_CELLS,
  FROM_NONE = -1,
  FROM_START = 4,
  NODES = CELLS * 4,
  NODE_UNSEEN = -2,
  NODE_START = -1,
};

static int cell_index(int x, int y) {
  return y * GAME_MAX_WIDTH + x;
}

static int cell_step(Direction dir) {
  return DY[dir] * GAME_MAX_WIDTH + DX[dir];
}

/* Breadth-first search for the player from (sx, sy). from[i] is the direction
   used to enter cell i, FROM_START for the start and FROM_NONE if
   unreachable. */
static void reach(const Game *game, const unsigned char *boxes, bool doors_open,
                  int sx, int sy, signed char from[CELLS]) {
  int queue[CELLS];
  int head = 0;
  int tail = 0;

  memset(from, FROM_NONE, CELLS);
  from[cell_index(sx, sy)] = FROM_START;
  queue[tail++] = cell_index(sx, sy);

  while (head < tail) {
    int pos = queue[head++];
    int x = pos % GAME_MAX_WIDTH;
    int y = pos / GAME_MAX_WIDTH;

    for (int d = 0; d < 4; d++) {
      int nx = x + DX[d];
      int ny = y + DY[d];

      if (!player_free(game, boxes, doors_open, nx, ny)) {
        continue;
      }

      int next = cell_index(nx, ny);
      if (from[next] != FROM_NONE) {
        continue;
      }

      from[next] = (signed char)d;
      queue[tail++] = next;
    }
  }
}

static int trace(const signed char from[CELLS], int target, Direction *out,
                 int max) {
  if (from[target] == FROM_NONE) {
    return -1;
  }

  int count = 0;
  for (int i = target; from[i] != FROM_START;
       i -= cell_step((Direction)from[i])) {
    count++;
  }

  if (count > max) {
    return -1;
  }

  int k = count;
  for (int i = target; from[i] != FROM_START;
       i -= cell_step((Direction)from[i])) {
    out[--k] = (Direction)from[i];
  }

  return count;
}

int game_walk_path(const Game *game, int x, int y, Direction *out, int max) {
  bool here = x == game->player_x && y == game->player_y;
  if (!here && !player_free(game, &game->boxes[0][0], game->doors_open, x, y)) {
    return -1;
  }

  signed char from[CELLS];
  reach(game, &game->boxes[0][0], game->doors_open, game->player_x,
        game->player_y, from);

  return trace(from, cell_index(x, y), out, max);
}

/* Walks to (x, y) and makes move there. Returns the move count, or -1 if
   the move does not give want. */
static int append_move(Game *game, int x, int y, Direction move,
                       MoveResult want, Direction *out, int max) {
  int walk = game_walk_path(game, x, y, out, max);
  if (walk < 0 || walk >= max) {
    return -1;
  }

  GameEvent event;
  unsigned short entry = 0;
  for (int k = 0; k < walk; k++) {
    step(game, out[k], &event, &entry);
  }

  if (step(game, move, &event, &entry) != want) {
    return -1;
  }

  out[walk] = move;

  return walk + 1;
}

int game_append_push(Game *game, int bx, int by, Direction dir, Direction *out,
                     int max) {
  return append_move(game, bx - DX[dir], by - DY[dir], dir, MOVE_PUSH, out,
                     max);
}

int game_append_pull(Game *game, int bx, int by, Direction dir, Direction *out,
                     int max) {
  return append_move(game, bx + DX[dir], by + DY[dir],
                     (Direction)((int)dir | DIR_PULL), MOVE_PULL, out, max);
}

/* Where a box of color at (x, y) pushed in dir comes to rest, with the
   boxes in boxes (not counting it) and the doors as given. Returns false if
   it cannot move. */
static bool slide(const Game *game, const unsigned char *boxes, bool doors_open,
                  int color, int x, int y, int dir, int *out_x, int *out_y,
                  bool *sank) {
  int tx = x + DX[dir];
  int ty = y + DY[dir];
  if (!box_free(game, boxes, doors_open, tx, ty)) {
    return false;
  }

  *sank = game->tiles[ty][tx] == FLOOR_WATER;
  while (!*sank && color != COLOR_STEEL && game->tiles[ty][tx] == FLOOR_ICE &&
         box_free(game, boxes, doors_open, tx + DX[dir], ty + DY[dir])) {
    tx += DX[dir];
    ty += DY[dir];
    *sank = game->tiles[ty][tx] == FLOOR_WATER;
  }

  *out_x = tx;
  *out_y = ty;

  return true;
}

/* Breadth-first search over the positions of one box. Node (cell * 4 + dir)
   means the box was just pushed in dir and came to rest on cell; player[]
   holds where the player then stands. parent[] holds the previous node,
   NODE_START or NODE_UNSEEN. Returns the first node that reaches the target
   cell, or -1. */
static int push_search(const Game *game, int bx, int by, int target,
                       int parent[NODES], GameMask targets) {
  static unsigned char boxes[GAME_MAX_HEIGHT][GAME_MAX_WIDTH];
  static int player[NODES];
  int queue[NODES];
  int head = 0;
  int tail = 0;
  int current = NODE_START;
  int box = cell_index(bx, by);
  int px = game->player_x;
  int py = game->player_y;
  unsigned char color = game->boxes[by][bx];

  memcpy(boxes, game->boxes, sizeof(boxes));
  boxes[by][bx] = 0;

  for (int i = 0; i < NODES; i++) {
    parent[i] = NODE_UNSEEN;
  }

  for (;;) {
    int x = box % GAME_MAX_WIDTH;
    int y = box / GAME_MAX_WIDTH;
    signed char from[CELLS];
    boxes[y][x] = color;
    bool open = plates_held(game, &boxes[0][0]);
    reach(game, &boxes[0][0], open, px, py, from);
    boxes[y][x] = 0;

    for (int d = 0; d < 4; d++) {
      int behind = box - cell_step((Direction)d);
      int tx = 0;
      int ty = 0;
      bool sank = false;

      if (from[behind] == FROM_NONE ||
          !slide(game, &boxes[0][0], open, color - 1, x, y, d, &tx, &ty,
                 &sank)) {
        continue;
      }

      int node = cell_index(tx, ty) * 4 + d;
      if (parent[node] != NODE_UNSEEN) {
        continue;
      }

      parent[node] = current;
      player[node] = box;

      if (!sank) {
        queue[tail++] = node;
      }

      if (targets != NULL) {
        targets[ty][tx] = true;
      }

      if (cell_index(tx, ty) == target) {
        return node;
      }
    }

    if (head == tail) {
      return -1;
    }

    current = queue[head++];
    box = current / 4;
    px = player[current] % GAME_MAX_WIDTH;
    py = player[current] / GAME_MAX_WIDTH;
  }
}

bool game_push_targets(const Game *game, int bx, int by, GameMask targets) {
  static int parent[NODES];
  memset(targets, 0, sizeof(GameMask));

  if (!in_bounds(game, bx, by) || game->boxes[by][bx] == 0) {
    return false;
  }

  push_search(game, bx, by, -1, parent, targets);
  targets[by][bx] = false;

  return true;
}

int game_push_path(const Game *game, int bx, int by, int x, int y,
                   Direction *out, int max) {
  static int parent[NODES];
  static int chain[NODES];
  static Game sim;
  int count = 0;

  if (!in_bounds(game, bx, by) || game->boxes[by][bx] == 0 ||
      !in_bounds(game, x, y)) {
    return -1;
  }

  if (bx == x && by == y) {
    return 0;
  }

  int node = push_search(game, bx, by, cell_index(x, y), parent, NULL);
  if (node < 0) {
    return -1;
  }

  for (int n = node; n != NODE_START; n = parent[n]) {
    chain[count++] = n;
  }

  sim = *game;
  int len = 0;

  for (int i = count - 1; i >= 0; i--) {
    Direction dir = (Direction)(chain[i] % 4);
    int added = game_append_push(&sim, bx, by, dir, out + len, max - len);

    if (added < 0) {
      return -1;
    }

    len += added;
    bx = chain[i] / 4 % GAME_MAX_WIDTH;
    by = chain[i] / 4 / GAME_MAX_WIDTH;
  }

  return len;
}

static bool open_cell(const Game *game, int x, int y) {
  return !is_wall(game, x, y);
}

/* Pulls a box backwards from every source at once, filling dist with the
   fewest box moves from each cell to the nearest source. Water, doors and
   plates count as floor, and pulls are allowed if the level grants any, so
   the result never overstates what is needed. */
static void box_distances(const Game *game, const int *sources, int count,
                          unsigned short dist[CELLS]) {
  static int queue[CELLS];
  int head = 0;
  int tail = 0;

  for (int i = 0; i < CELLS; i++) {
    dist[i] = NO_DIST;
  }

  for (int i = 0; i < count; i++) {
    dist[sources[i]] = 0;
    queue[tail++] = sources[i];
  }

  while (head < tail) {
    int pos = queue[head++];
    int tx = pos % GAME_MAX_WIDTH;
    int ty = pos / GAME_MAX_WIDTH;
    unsigned short next = (unsigned short)(dist[pos] + 1);

    for (int d = 0; d < 4; d++) {
      /* Pushed in d from (x, y), a box can come to rest on (tx, ty) if
         every cell it crosses on the way is ice. */
      for (int k = 1;; k++) {
        int x = tx - DX[d] * k;
        int y = ty - DY[d] * k;
        if (!open_cell(game, x, y)) {
          break;
        }

        if (open_cell(game, x - DX[d], y - DY[d]) &&
            dist[cell_index(x, y)] == NO_DIST) {
          dist[cell_index(x, y)] = next;
          queue[tail++] = cell_index(x, y);
        }

        if (game->tiles[y][x] != FLOOR_ICE) {
          break;
        }
      }

      /* Pulled in d from (x, y): the player backs from (tx, ty) onward. */
      int x = tx - DX[d];
      int y = ty - DY[d];
      if (game->pulls_max > 0 && open_cell(game, x, y) &&
          open_cell(game, tx + DX[d], ty + DY[d]) &&
          dist[cell_index(x, y)] == NO_DIST) {
        dist[cell_index(x, y)] = next;
        queue[tail++] = cell_index(x, y);
      }
    }
  }
}

void game_box_distances(const Game *game, int gx, int gy,
                        unsigned short dist[GAME_CELLS]) {
  int source = cell_index(gx, gy);
  box_distances(game, &source, 1, dist);
}

bool game_export(const Game *game, char *buf, size_t size) {
  static const char BOXES[GAME_COLORS] = {'$', 'R', 'B', 'G', 'S'};
  /* No goal takes steel. */
  static const char GOALS[GAME_COLORS] = {'.', 'r', 'b', 'g', '.'};
  static const char FLOORS[] = {' ', '#', ' ', '.', '=', '~', '^', '|'};
  static char under[GAME_MAX_HEIGHT][GAME_MAX_WIDTH];
  size_t len = 0;
  bool layered = false;

  for (int pass = 0; pass < 2; pass++) {
    if (pass == 1) {
      if (!layered) {
        break;
      }

      if (len + 8 >= size) {
        return false;
      }

      memcpy(buf + len, "Floor:\n", 7);
      len += 7;
    }

    for (int y = 0; y < game->height; y++) {
      int end = game->width;
      while (end > 0 && game->tiles[y][end - 1] == FLOOR_VOID) {
        end--;
      }

      for (int x = 0; x < end; x++) {
        int tile = game->tiles[y][x];
        char floor = FLOORS[tile];
        if (tile == FLOOR_GOAL) {
          floor = GOALS[game->goal_color[y][x]];
        } else if (game->coins[y][x]) {
          floor = 'o';
        }
        bool player = x == game->player_x && y == game->player_y;
        int box = game->boxes[y][x];
        char c = floor;

        if (pass == 0) {
          under[y][x] = ' ';
          if (player || box != 0) {
            if (player) {
              c = floor == '.' ? '+' : '@';
            } else if (box == 1 && floor == '.') {
              c = '*';
            } else {
              c = BOXES[box - 1];
            }

            bool plain = floor == ' ' || (floor == '.' && (player || box == 1));
            if (!plain) {
              under[y][x] = floor;
              layered = true;
            }
          }
        } else {
          c = under[y][x];
          if (tile == FLOOR_WALL) {
            c = '#';
          }
        }

        if (len + 1 >= size) {
          return false;
        }

        buf[len++] = c;
      }

      /* Spaces at the end of a floor line say nothing. */
      while (pass == 1 && len > 0 && buf[len - 1] == ' ') {
        len--;
      }

      if (len + 1 >= size) {
        return false;
      }

      buf[len++] = '\n';
    }
  }

  if (game->pulls_max > 0) {
    char line[24];
    int n = snprintf(line, sizeof(line), "Pulls: %d\n", game->pulls_left);
    if (n < 0 || len + (size_t)n >= size) {
      return false;
    }

    memcpy(buf + len, line, (size_t)n);
    len += (size_t)n;
  }

  buf[len] = '\0';

  return true;
}

enum { FREEZE_BUDGET = 4096 };

typedef struct {
  const Game *game;
  /* Cells from which a box of each color can still reach one of its
     goals. */
  bool live[GAME_COLORS][CELLS];
  /* Colors with more boxes than goals, whose boxes may be pushed anywhere
     out of the way. */
  bool spare[GAME_COLORS];
  /* Boxes on the current freeze check's path, which count as walls. */
  bool solid[CELLS];
  int budget;
} Freeze;

static bool freeze_wall(const Freeze *f, int x, int y) {
  return is_wall(f->game, x, y) || f->solid[cell_index(x, y)];
}

static bool frozen(Freeze *f, int x, int y);

/* True if the box at (x, y) cannot move along the axis (dx, dy). */
static bool axis_blocked(Freeze *f, int x, int y, int dx, int dy) {
  int ax = x - dx;
  int ay = y - dy;
  int bx = x + dx;
  int by = y + dy;
  int w = f->game->width;
  int h = f->game->height;

  /* The edge of the board blocks like a wall. is_wall checks this too, but
     the check here keeps every index below visibly in range, which the
     static analyzer cannot otherwise follow through the recursion. */
  if (ax < 0 || ay < 0 || ax >= w || ay >= h || bx < 0 || by < 0 || bx >= w ||
      by >= h) {
    return true;
  }

  if (freeze_wall(f, ax, ay) || freeze_wall(f, bx, by)) {
    return true;
  }

  /* Either push along this axis lands the box where it can never reach a
     goal, so it may as well be blocked. On ice a push can carry it further,
     so this only holds without, and a spare box may go anywhere. */
  int color = f->game->boxes[y][x] - 1;
  const bool *live = f->live[color];
  if (!f->game->has_ice && !f->spare[color] && !live[cell_index(ax, ay)] &&
      !live[cell_index(bx, by)]) {
    return true;
  }

  return (f->game->boxes[ay][ax] != 0 && frozen(f, ax, ay)) ||
         (f->game->boxes[by][bx] != 0 && frozen(f, bx, by));
}

/* True if the box at (x, y) can never be pushed again. Runs out of budget
   as "not frozen", so a large tangle of boxes is never wrongly reported. */
static bool frozen(Freeze *f, int x, int y) {
  if (f->budget-- <= 0) {
    return false;
  }

  f->solid[cell_index(x, y)] = true;
  bool result = axis_blocked(f, x, y, 1, 0) && axis_blocked(f, x, y, 0, 1);
  f->solid[cell_index(x, y)] = false;

  return result;
}

static void live_squares(const Game *game, int color, bool live[CELLS]) {
  static int sources[CELLS];
  static unsigned short dist[CELLS];
  int count = 0;

  for (int y = 0; y < game->height; y++) {
    for (int x = 0; x < game->width; x++) {
      if (game->tiles[y][x] == FLOOR_GOAL && game->goal_color[y][x] == color) {
        sources[count++] = cell_index(x, y);
      }
    }
  }

  box_distances(game, sources, count, dist);
  for (int i = 0; i < CELLS; i++) {
    live[i] = dist[i] != NO_DIST;
  }
}

int game_deadlocks(const Game *game, GameMask dead) {
  static Freeze f;
  int boxes[GAME_COLORS] = {0};
  int goals[GAME_COLORS] = {0};
  int stuck[GAME_COLORS] = {0};
  bool used[GAME_COLORS] = {false};
  int count = 0;

  memset(dead, 0, sizeof(GameMask));

  /* A pull can free almost any box. */
  if (game->pulls_left > 0) {
    return 0;
  }

  for (int y = 0; y < game->height; y++) {
    for (int x = 0; x < game->width; x++) {
      if (game->tiles[y][x] == FLOOR_GOAL) {
        goals[game->goal_color[y][x]]++;
      }

      if (game->boxes[y][x] != 0) {
        used[game->boxes[y][x] - 1] = true;
        boxes[game->boxes[y][x] - 1]++;
      }
    }
  }

  f.game = game;
  memset(f.solid, 0, sizeof(f.solid));
  for (int c = 0; c < GAME_COLORS; c++) {
    f.spare[c] = boxes[c] > goals[c];
    if (used[c]) {
      live_squares(game, c, f.live[c]);
    }
  }

  for (int y = 0; y < game->height; y++) {
    for (int x = 0; x < game->width; x++) {
      if (game->boxes[y][x] == 0 || box_on_goal(game, x, y)) {
        continue;
      }

      int color = game->boxes[y][x] - 1;
      f.budget = FREEZE_BUDGET;
      if (!f.live[color][cell_index(x, y)] || frozen(&f, x, y)) {
        dead[y][x] = true;
        stuck[color]++;
      }
    }
  }

  /* Spare boxes may be stuck, as long as enough are left for the goals. */
  for (int y = 0; y < game->height; y++) {
    for (int x = 0; x < game->width; x++) {
      if (!dead[y][x]) {
        continue;
      }

      int color = game->boxes[y][x] - 1;
      if (boxes[color] - stuck[color] >= goals[color]) {
        dead[y][x] = false;
      } else {
        count++;
      }
    }
  }

  return count;
}
