#include "solver.h"

#include <limits.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum {
  W = GAME_MAX_WIDTH,
  CELLS = GAME_CELLS,
  MAX_BOXES = 64,
  NO_DIST = 0xFFFF,
  MAX_STATE_BYTES = 64 * 1024 * 1024,
  /* Positions expanded between checks of the cancel flag. */
  CANCEL_INTERVAL = 256,
  /* Matching cost of a box that can never reach a goal. Above any real
     total, so a sum including it means the position is dead. */
  UNREACHABLE = 1 << 20,
  /* Steps a freeze check may take, so a large tangle of boxes is treated
     as not frozen rather than searched at length. */
  FREEZE_BUDGET = 4096,
  /* An estimate never reaches this; it is the low part of a heap key. */
  ESTIMATE_RANGE = 1 << 20,
  /* A box in a state is its color above its cell, or BOX_GONE once it has
     sunk. Sorting puts sunk boxes last. */
  BOX_CELL_BITS = 12,
  BOX_CELL_MASK = (1 << BOX_CELL_BITS) - 1,
  BOX_GONE = 0xFFFF,
  /* A push_dir with this bit was a pull. */
  MOVE_WAS_PULL = 4,
};

_Static_assert(CELLS <= 1 << BOX_CELL_BITS, "a cell must fit in a box code");

static const int STEP[4] = {-W, W, -1, 1};

typedef struct SolverRun Solver;

struct SolverRun {
  int box_count;
  int weight;
  bool wall[CELLS];
  bool ice[CELLS];
  bool plate[CELLS];
  bool door[CELLS];
  /* The goal's color, or -1. */
  int goal_color[CELLS];
  bool has_ice;
  bool has_pulls;
  /* Water at the start, and its bit among a state's filled-water words. */
  int water_count;
  int water_cells[CELLS];
  int water_bit[CELLS];
  int plate_count;
  int plate_cells[CELLS];

  int goal_count;
  int goal_cells[MAX_BOXES];
  int goal_colors[MAX_BOXES];
  int goals_of[GAME_COLORS];
  /* Box moves from each cell to each goal in turn, and to the nearest goal
     of each color, ignoring other boxes. NO_DIST where none gets there. */
  uint16_t goal_dist[MAX_BOXES][CELLS];
  uint16_t dist[GAME_COLORS][CELLS];

  /* A state is box_count box codes, then water_words of filled water, then
     the pulls left if the level grants any: key_len words in all. */
  int water_words;
  int key_len;

  int count;
  int limit;
  uint16_t *keys;
  uint16_t *player;
  int *parent;
  uint16_t *push_from;
  unsigned char *push_dir;
  int *cost;
  int *estimate;

  int *table;
  size_t mask;

  /* Open positions, ordered by key. heap_pos[node] is the node's index in
     the heap, or -1 once it has been taken out. */
  int *heap;
  int64_t *heap_key;
  int *heap_pos;
  int heap_len;

  const atomic_bool *cancel;
  /* Scratch space, kept here rather than in statics so searches can run on
     several threads at once. occupied holds 1 + the color of each box. */
  unsigned char occupied[CELLS];
  bool water[CELLS];
  bool doors_open;
  bool seen[CELLS];
  bool region[CELLS];
  bool solid[CELLS];
  int freeze_budget;
  int left_of[GAME_COLORS];
  int match_cost[MAX_BOXES + 1][MAX_BOXES + 1];
  int match_u[MAX_BOXES + 1];
  int match_v[MAX_BOXES + 1];
  int match_p[MAX_BOXES + 1];
  int match_way[MAX_BOXES + 1];
  int match_min[MAX_BOXES + 1];
  bool match_used[MAX_BOXES + 1];
  Game sim;

  /* The position searched from, and where the search has got to. */
  Game start;
  int expanded;
  bool finished;
  /* Already solved at the start, so the answer is no moves. */
  bool trivial;
  /* The solved node once finished, or -1 if there is none. */
  int node;
};

static int box_cell(uint16_t code) {
  return code & BOX_CELL_MASK;
}

static int box_color(uint16_t code) {
  return code >> BOX_CELL_BITS;
}

static uint16_t box_code(int color, int cell) {
  return (uint16_t)((color << BOX_CELL_BITS) | cell);
}

static bool door_closed(const Solver *s, int cell) {
  return s->door[cell] && !s->doors_open;
}

static bool player_can_enter(const Solver *s, int cell) {
  return !s->wall[cell] && s->occupied[cell] == 0 && !s->water[cell] &&
         !door_closed(s, cell);
}

static bool box_can_enter(const Solver *s, int cell) {
  return !s->wall[cell] && s->occupied[cell] == 0 && !door_closed(s, cell);
}

static bool plates_held(const Solver *s) {
  if (s->plate_count == 0) {
    return false;
  }

  for (int i = 0; i < s->plate_count; i++) {
    if (s->occupied[s->plate_cells[i]] == 0) {
      return false;
    }
  }

  return true;
}

/* Flood fill for the player from start, with the boxes, water and doors in
   the scratch state. Returns the smallest reachable cell. */
static int reach(const Solver *s, int start, bool seen[CELLS]) {
  int queue[CELLS];
  int head = 0;
  int tail = 0;
  int min = start;

  memset(seen, 0, CELLS);
  seen[start] = true;
  queue[tail++] = start;

  while (head < tail) {
    int pos = queue[head++];
    if (pos < min) {
      min = pos;
    }

    for (int d = 0; d < 4; d++) {
      int next = pos + STEP[d];
      if (seen[next] || !player_can_enter(s, next)) {
        continue;
      }

      seen[next] = true;
      queue[tail++] = next;
    }
  }

  return min;
}

/* The cell that names the player's region. Standing in a closed door, the
   player can leave but not come back, so that position is its own
   region. */
static uint16_t region_of(Solver *s, int player, bool seen[CELLS]) {
  int min = reach(s, player, seen);
  return (uint16_t)(door_closed(s, player) ? player : min);
}

static void compute_distances(Solver *s, const Game *game) {
  s->goal_count = 0;
  for (int c = 0; c < GAME_COLORS; c++) {
    s->goals_of[c] = 0;
    for (int i = 0; i < CELLS; i++) {
      s->dist[c][i] = NO_DIST;
    }
  }

  for (int cell = 0; cell < CELLS && s->goal_count < MAX_BOXES; cell++) {
    if (s->goal_color[cell] < 0) {
      continue;
    }

    int color = s->goal_color[cell];
    int g = s->goal_count++;
    s->goal_cells[g] = cell;
    s->goal_colors[g] = color;
    s->goals_of[color]++;

    uint16_t *dist = s->goal_dist[g];
    game_box_distances(game, cell % W, cell / W, dist);

    for (int i = 0; i < CELLS; i++) {
      if (dist[i] < s->dist[color][i]) {
        s->dist[color][i] = dist[i];
      }
    }
  }
}

static bool frozen(Solver *s, int cell);

static bool freeze_wall(const Solver *s, int cell) {
  return s->wall[cell] || s->solid[cell];
}

/* True if the box at cell cannot move along the axis step. */
static bool axis_blocked(Solver *s, int cell, int step) {
  int a = cell - step;
  int b = cell + step;

  if (freeze_wall(s, a) || freeze_wall(s, b)) {
    return true;
  }

  /* Either push along this axis lands the box where it can never reach a
     goal, so it may as well be blocked. On ice a push can carry it
     further, so this only holds without, and a spare box (such as steel,
     which no goal takes) may be pushed anywhere out of the way. */
  int color = s->occupied[cell] - 1;
  const uint16_t *dist = s->dist[color];
  if (!s->has_ice && s->left_of[color] <= s->goals_of[color] &&
      dist[a] == NO_DIST && dist[b] == NO_DIST) {
    return true;
  }

  return (s->occupied[a] != 0 && frozen(s, a)) ||
         (s->occupied[b] != 0 && frozen(s, b));
}

/* True if the box at cell can never be pushed again, given the boxes in
   s->occupied. Boxes on the current check's path count as walls. Runs out
   of budget as "not frozen", so it never reports a false deadlock. */
static bool frozen(Solver *s, int cell) {
  if (s->freeze_budget-- <= 0) {
    return false;
  }

  s->solid[cell] = true;
  bool result = axis_blocked(s, cell, 1) && axis_blocked(s, cell, W);
  s->solid[cell] = false;

  return result;
}

static bool on_own_goal(const Solver *s, int cell) {
  return s->occupied[cell] != 0 && s->goal_color[cell] == s->occupied[cell] - 1;
}

/* True if a box that can never move again sits off its goal after a box
   came to rest on cell, and its color has no box to spare. Only the moved
   box and its neighbours can have become stuck. */
static bool freeze_deadlock(Solver *s, int cell) {
  for (int d = -1; d < 4; d++) {
    int box = d < 0 ? cell : cell + STEP[d];
    if (s->occupied[box] == 0 || on_own_goal(s, box)) {
      continue;
    }

    int color = s->occupied[box] - 1;
    if (s->left_of[color] > s->goals_of[color]) {
      continue;
    }

    s->freeze_budget = FREEZE_BUDGET;
    if (frozen(s, box)) {
      return true;
    }
  }

  return false;
}

/* Fewest box moves to bring a box of the right color to every goal,
   ignoring how the boxes get in each other's way: a minimum cost
   assignment, found with the Hungarian method. Spare boxes go to dummy
   goals that cost nothing. Returns -1 if no assignment exists. */
static int match_boxes(Solver *s, const uint16_t *boxes, int n) {
  int *u = s->match_u;
  int *v = s->match_v;
  int *p = s->match_p;
  int *way = s->match_way;
  int *min = s->match_min;
  bool *used = s->match_used;

  for (int i = 1; i <= n; i++) {
    int cell = box_cell(boxes[i - 1]);
    int color = box_color(boxes[i - 1]);

    for (int j = 1; j <= n; j++) {
      int cost = 0;
      if (j <= s->goal_count) {
        uint16_t d = s->goal_colors[j - 1] == color ? s->goal_dist[j - 1][cell]
                                                    : (uint16_t)NO_DIST;
        cost = d == NO_DIST ? UNREACHABLE : d;
      }

      s->match_cost[i][j] = cost;
    }
  }

  for (int j = 0; j <= n; j++) {
    u[j] = 0;
    v[j] = 0;
    p[j] = 0;
    way[j] = 0;
  }

  for (int i = 1; i <= n; i++) {
    int j0 = 0;
    p[0] = i;

    for (int j = 0; j <= n; j++) {
      min[j] = INT_MAX;
      used[j] = false;
    }

    do {
      used[j0] = true;
      int i0 = p[j0];
      int delta = INT_MAX;
      int j1 = 0;

      for (int j = 1; j <= n; j++) {
        if (used[j]) {
          continue;
        }

        int cur = s->match_cost[i0][j] - u[i0] - v[j];
        if (cur < min[j]) {
          min[j] = cur;
          way[j] = j0;
        }

        if (min[j] < delta) {
          delta = min[j];
          j1 = j;
        }
      }

      for (int j = 0; j <= n; j++) {
        if (used[j]) {
          u[p[j]] += delta;
          v[j] -= delta;
        } else {
          min[j] -= delta;
        }
      }

      j0 = j1;
    } while (p[j0] != 0);

    do {
      int j1 = way[j0];
      p[j0] = p[j1];
      j0 = j1;
    } while (j0 != 0);
  }

  int total = 0;
  for (int j = 1; j <= n; j++) {
    int c = s->match_cost[p[j]][j];
    if (c >= UNREACHABLE) {
      return -1;
    }

    total += c;
  }

  return total;
}

/* A lower bound on the box moves still needed, or -1 if the boxes can
   never fill every goal. It never drops by more than one per move, which
   keeps a search for the fewest pushes exact: a move shifts one box along
   one step of the distances, and a box that sinks could have gone to a
   dummy goal before. */
static int estimate(Solver *s, const uint16_t *boxes) {
  int left[GAME_COLORS] = {0};
  int n = 0;

  /* Sunk boxes sort last. */
  while (n < s->box_count && boxes[n] != BOX_GONE) {
    left[box_color(boxes[n])]++;
    n++;
  }

  for (int c = 0; c < GAME_COLORS; c++) {
    if (left[c] < s->goals_of[c]) {
      return -1;
    }
  }

  return match_boxes(s, boxes, n);
}

static uint16_t *node_key_words(const Solver *s, int node) {
  return s->keys + (size_t)node * (size_t)s->key_len;
}

static size_t hash_state(const Solver *s, const uint16_t *key,
                         uint16_t player) {
  uint64_t h = 1469598103934665603u;
  for (int i = 0; i < s->key_len; i++) {
    h = (h ^ key[i]) * 1099511628211u;
  }

  h = (h ^ player) * 1099511628211u;

  return (size_t)(h ^ (h >> 29));
}

/* Returns the node holding this state, creating it if needed. Sets *added
   when a new node was created, and returns -1 when the node limit is
   reached. */
static int intern(Solver *s, const uint16_t *key, uint16_t player,
                  bool *added) {
  size_t size = (size_t)s->key_len * sizeof(key[0]);
  size_t slot = hash_state(s, key, player) & s->mask;

  *added = false;
  while (s->table[slot] != 0) {
    int node = s->table[slot] - 1;
    if (s->player[node] == player &&
        memcmp(node_key_words(s, node), key, size) == 0) {
      return node;
    }

    slot = (slot + 1) & s->mask;
  }

  if (s->count == s->limit) {
    return -1;
  }

  int node = s->count++;
  memcpy(node_key_words(s, node), key, size);
  s->player[node] = player;
  s->table[slot] = node + 1;

  *added = true;
  return node;
}

static void heap_place(Solver *s, int i, int node, int64_t key) {
  s->heap[i] = node;
  s->heap_key[i] = key;
  s->heap_pos[node] = i;
}

/* Moves the node towards the top of the heap from index i until its parent
   has a smaller key. */
static void heap_sift_up(Solver *s, int i, int node, int64_t key) {
  while (i > 0) {
    int up = (i - 1) / 2;
    if (s->heap_key[up] <= key) {
      break;
    }

    heap_place(s, i, s->heap[up], s->heap_key[up]);
    i = up;
  }

  heap_place(s, i, node, key);
}

static void heap_push(Solver *s, int node, int64_t key) {
  heap_sift_up(s, s->heap_len++, node, key);
}

static int heap_pop(Solver *s) {
  int top = s->heap[0];
  int node = s->heap[--s->heap_len];
  int64_t key = s->heap_key[s->heap_len];
  int i = 0;

  for (;;) {
    int child = 2 * i + 1;
    if (child >= s->heap_len) {
      break;
    }

    if (child + 1 < s->heap_len &&
        s->heap_key[child + 1] < s->heap_key[child]) {
      child++;
    }

    if (key <= s->heap_key[child]) {
      break;
    }

    heap_place(s, i, s->heap[child], s->heap_key[child]);
    i = child;
  }

  if (s->heap_len > 0) {
    heap_place(s, i, node, key);
  }

  s->heap_pos[top] = -1;
  return top;
}

/* Orders the search: lowest cost plus weighted estimate first, and among
   equals the one closer to done. */
static int64_t node_key(const Solver *s, int node) {
  int64_t f = (int64_t)s->cost[node] + (int64_t)s->weight * s->estimate[node];
  return f * ESTIMATE_RANGE + s->estimate[node];
}

static void sort_boxes(uint16_t *boxes, int count) {
  for (int i = 1; i < count; i++) {
    uint16_t value = boxes[i];
    int j = i - 1;

    while (j >= 0 && boxes[j] > value) {
      boxes[j + 1] = boxes[j];
      j--;
    }

    boxes[j + 1] = value;
  }
}

static bool solver_init(Solver *s, const Game *game, SolverMode mode,
                        int node_limit) {
  s->box_count = game->box_count;
  /* With weight 1 and an estimate that never overshoots, the first solved
     position taken from the heap has the fewest pushes. Weight 2 leans on
     the estimate to finish sooner. */
  s->weight = mode == SOLVER_FEWEST_PUSHES ? 1 : 2;
  s->has_ice = game->has_ice;
  s->has_pulls = game->pulls_max > 0;

  for (int y = 0; y < GAME_MAX_HEIGHT; y++) {
    for (int x = 0; x < W; x++) {
      int cell = y * W + x;
      Floor floor = game_floor(game, x, y);
      s->wall[cell] = floor == FLOOR_VOID || floor == FLOOR_WALL;
      s->ice[cell] = floor == FLOOR_ICE;
      s->plate[cell] = floor == FLOOR_PLATE;
      s->door[cell] = floor == FLOOR_DOOR;
      s->goal_color[cell] = game_goal(game, x, y);

      if (floor == FLOOR_WATER) {
        s->water_bit[cell] = s->water_count;
        s->water_cells[s->water_count++] = cell;
      }

      if (floor == FLOOR_PLATE) {
        s->plate_cells[s->plate_count++] = cell;
      }
    }
  }

  compute_distances(s, game);

  s->water_words = (s->water_count + 15) / 16;
  s->key_len = s->box_count + s->water_words + (s->has_pulls ? 1 : 0);

  size_t per_node = (size_t)s->key_len * sizeof(uint16_t) + 48;
  size_t max_nodes = MAX_STATE_BYTES / per_node;
  s->limit = node_limit < (int)max_nodes ? node_limit : (int)max_nodes;
  size_t table_size = 1;

  while (table_size < (size_t)s->limit * 2) {
    table_size *= 2;
  }

  s->mask = table_size - 1;

  size_t n = (size_t)s->limit;
  s->keys = malloc(n * (size_t)s->key_len * sizeof(uint16_t));
  s->player = malloc(n * sizeof(uint16_t));
  s->parent = malloc(n * sizeof(int));
  s->push_from = malloc(n * sizeof(uint16_t));
  s->push_dir = malloc(n);
  s->cost = malloc(n * sizeof(int));
  s->estimate = malloc(n * sizeof(int));
  s->heap = malloc(n * sizeof(int));
  s->heap_key = malloc(n * sizeof(int64_t));
  s->heap_pos = malloc(n * sizeof(int));
  s->table = calloc(table_size, sizeof(int));

  return s->keys != NULL && s->player != NULL && s->parent != NULL &&
         s->push_from != NULL && s->push_dir != NULL && s->cost != NULL &&
         s->estimate != NULL && s->heap != NULL && s->heap_key != NULL &&
         s->heap_pos != NULL && s->table != NULL;
}

static void solver_free(Solver *s) {
  free(s->keys);
  free(s->player);
  free(s->parent);
  free(s->push_from);
  free(s->push_dir);
  free(s->cost);
  free(s->estimate);
  free(s->heap);
  free(s->heap_key);
  free(s->heap_pos);
  free(s->table);
  free(s);
}

static bool water_filled(const Solver *s, const uint16_t *key, int bit) {
  unsigned word = key[s->box_count + bit / 16];
  return (word >> (unsigned)(bit % 16) & 1u) != 0;
}

/* Sets the scratch state (boxes, water, doors and boxes left per color)
   from key. */
static void load_state(Solver *s, const uint16_t *key) {
  memset(s->occupied, 0, CELLS);
  for (int c = 0; c < GAME_COLORS; c++) {
    s->left_of[c] = 0;
  }

  for (int i = 0; i < s->box_count && key[i] != BOX_GONE; i++) {
    s->occupied[box_cell(key[i])] = (unsigned char)(box_color(key[i]) + 1);
    s->left_of[box_color(key[i])]++;
  }

  for (int i = 0; i < s->water_count; i++) {
    s->water[s->water_cells[i]] = !water_filled(s, key, i);
  }

  s->doors_open = plates_held(s);
}

static int pulls_left(const Solver *s, const uint16_t *key) {
  return s->has_pulls ? key[s->key_len - 1] : 0;
}

/* Records that child is reached from node by moving the box at box in
   direction d, if that is cheaper than any way found so far. */
static void relax(Solver *s, int node, int child, bool added, int box, int d,
                  int est) {
  int cost = s->cost[node] + 1;
  if (!added && (s->heap_pos[child] < 0 || cost >= s->cost[child])) {
    return;
  }

  s->parent[child] = node;
  s->push_from[child] = (uint16_t)box;
  s->push_dir[child] = (unsigned char)d;
  s->cost[child] = cost;

  if (added) {
    s->estimate[child] = est;
    heap_push(s, child, node_key(s, child));
  } else {
    heap_sift_up(s, s->heap_pos[child], child, node_key(s, child));
  }
}

/* Puts the start position in the heap. Returns false if the search is over
   before it starts: no solution can exist or memory ran out. */
static bool search_begin(Solver *s, const Game *game) {
  uint16_t key[MAX_BOXES + CELLS / 16 + 1] = {0};
  int n = 0;
  bool added = false;

  for (int y = 0; y < game->height; y++) {
    for (int x = 0; x < game->width; x++) {
      int color = game_box(game, x, y);
      if (color >= 0 && n < MAX_BOXES) {
        key[n++] = box_code(color, y * W + x);
      }
    }
  }

  if (n != s->box_count) {
    return false;
  }

  sort_boxes(key, n);
  if (s->has_pulls) {
    key[s->key_len - 1] = (uint16_t)game->pulls_left;
  }

  int est = estimate(s, key);
  if (est < 0) {
    return false;
  }

  load_state(s, key);
  uint16_t player = region_of(s, game->player_y * W + game->player_x, s->seen);
  int root = intern(s, key, player, &added);

  if (root < 0) {
    return false;
  }

  s->parent[root] = -1;
  s->cost[root] = 0;
  s->estimate[root] = est;
  heap_push(s, root, node_key(s, root));

  return true;
}

static bool is_solved(const Solver *s) {
  for (int g = 0; g < s->goal_count; g++) {
    if (s->occupied[s->goal_cells[g]] != s->goal_colors[g] + 1) {
      return false;
    }
  }

  return true;
}

/* Adds the state reached by moving box number i (of the sorted key) from
   cell from to cell to, or sinking it there, with the player ending on
   player. The scratch state must already show the move. Returns false
   when the node limit is reached. */
static bool add_child(Solver *s, int node, const uint16_t *key, int i, int from,
                      int to, bool sank, int player, int dir, int pulls) {
  uint16_t next[MAX_BOXES + CELLS / 16 + 1];
  bool added = false;

  memcpy(next, key, (size_t)s->key_len * sizeof(next[0]));
  next[i] = sank ? (uint16_t)BOX_GONE : box_code(box_color(key[i]), to);
  sort_boxes(next, s->box_count);

  if (sank) {
    int bit = s->water_bit[to];
    next[s->box_count + bit / 16] |= (uint16_t)(1u << (bit % 16));
  }

  if (s->has_pulls) {
    next[s->key_len - 1] = (uint16_t)pulls;
  }

  bool open = s->doors_open;
  s->doors_open = plates_held(s);
  uint16_t region = region_of(s, player, s->region);
  s->doors_open = open;

  int child = intern(s, next, region, &added);
  if (child < 0) {
    return false;
  }

  /* A position already seen has its estimate stored, so the matching only
     runs for new ones. */
  int est = added ? estimate(s, next) : s->estimate[child];
  if (est >= 0) {
    relax(s, node, child, added, from, dir, est);
  } else {
    /* Dead: leave it out of the heap so it is never expanded. */
    s->estimate[child] = -1;
    s->heap_pos[child] = -1;
  }

  return true;
}

/* Tries every push and pull of box number i. Returns false when the node
   limit is reached. */
static bool expand_box(Solver *s, int node, const uint16_t *key, int i) {
  int box = box_cell(key[i]);
  int color = box_color(key[i]);
  int pulls = pulls_left(s, key);
  bool *seen = s->seen;
  unsigned char mark = (unsigned char)(color + 1);
  bool spare = s->left_of[color] > s->goals_of[color];

  for (int d = 0; d < 4; d++) {
    int step = STEP[d];

    /* Push: the player stands behind the box. */
    if (seen[box - step]) {
      s->occupied[box] = 0;
      int to = box + step;
      bool ok = box_can_enter(s, to);
      bool sank = ok && s->water[to];

      while (ok && !sank && color != COLOR_STEEL && s->ice[to] &&
             box_can_enter(s, to + step)) {
        to += step;
        sank = s->water[to];
      }

      /* Sinking the last box a goal needs, or stopping where the box can
         never reach a goal with none to spare, is a dead end. */
      if (ok && (sank ? s->left_of[color] - 1 < s->goals_of[color]
                      : !spare && s->dist[color][to] == NO_DIST)) {
        ok = false;
      }

      if (ok) {
        if (sank) {
          s->water[to] = false;
          s->left_of[color]--;
        } else {
          s->occupied[to] = mark;
        }

        bool dead = !sank && pulls == 0 && freeze_deadlock(s, to);
        bool room =
            dead || add_child(s, node, key, i, box, to, sank, box, d, pulls);

        if (sank) {
          s->water[to] = true;
          s->left_of[color]++;
        } else {
          s->occupied[to] = 0;
        }

        if (!room) {
          s->occupied[box] = mark;
          return false;
        }
      }

      s->occupied[box] = mark;
    }

    /* Pull: the player stands on the side d points to and backs away.
       Steel is too heavy to pull. */
    int to = box + step;
    int player = to + step;
    if (pulls > 0 && color != COLOR_STEEL && seen[to] &&
        player_can_enter(s, player) &&
        (spare || s->dist[color][to] != NO_DIST)) {
      s->occupied[box] = 0;
      s->occupied[to] = mark;

      bool dead = pulls == 1 && freeze_deadlock(s, to);
      bool room = dead || add_child(s, node, key, i, box, to, false, player,
                                    d | MOVE_WAS_PULL, pulls - 1);

      s->occupied[to] = 0;
      s->occupied[box] = mark;

      if (!room) {
        return false;
      }
    }
  }

  return true;
}

/* Best-first search over box moves, expanding at most steps positions.
   Returns true once the search is over, with the solved node, or -1, in
   s->node. */
static bool search_steps(Solver *s, int steps) {
  uint16_t key[MAX_BOXES + CELLS / 16 + 1] = {0};

  for (int step = 0; step < steps; step++) {
    if (s->heap_len == 0) {
      return true;
    }

    if (s->cancel != NULL && ++s->expanded % CANCEL_INTERVAL == 0 &&
        atomic_load(s->cancel)) {
      return true;
    }

    int node = heap_pop(s);
    memcpy(key, node_key_words(s, node), (size_t)s->key_len * sizeof(key[0]));
    load_state(s, key);

    if (is_solved(s)) {
      s->node = node;
      return true;
    }

    reach(s, s->player[node], s->seen);

    for (int i = 0; i < s->box_count && key[i] != BOX_GONE; i++) {
      if (!expand_box(s, node, key, i)) {
        return true;
      }
    }
  }

  return false;
}

/* Turns the chain of box moves ending at node into player moves. */
static int expand_moves(Solver *s, const Game *game, int node, Direction *out,
                        int max) {
  Game *sim = &s->sim;
  int pushes = s->cost[node];

  if (pushes <= 0) {
    return 0;
  }

  int *chain = malloc((size_t)pushes * sizeof(int));
  if (chain == NULL) {
    return -1;
  }

  for (int k = pushes - 1, i = node; k >= 0; k--, i = s->parent[i]) {
    chain[k] = i;
  }

  *sim = *game;
  int len = 0;

  for (int k = 0; k < pushes; k++) {
    int box = s->push_from[chain[k]];
    int move = s->push_dir[chain[k]];
    Direction dir = (Direction)(move & DIR_MASK);
    int added =
        (move & MOVE_WAS_PULL) != 0
            ? game_append_pull(sim, box % W, box / W, dir, out + len, max - len)
            : game_append_push(sim, box % W, box / W, dir, out + len,
                               max - len);
    if (added < 0) {
      len = -1;
      break;
    }

    len += added;
  }

  free(chain);

  return len;
}

SolverRun *solver_run_start(const Game *game, SolverMode mode, int node_limit,
                            const atomic_bool *cancel) {
  Solver *s = calloc(1, sizeof(*s));
  if (s == NULL) {
    return NULL;
  }

  s->cancel = cancel;
  s->start = *game;
  s->node = -1;
  s->finished = true;

  if (game_is_solved(game)) {
    s->trivial = true;
  } else if (game->box_count <= MAX_BOXES && game->goal_count <= MAX_BOXES &&
             node_limit > 0 && solver_init(s, game, mode, node_limit) &&
             search_begin(s, game)) {
    s->finished = false;
  }

  return s;
}

bool solver_run_step(SolverRun *run, int steps) {
  if (!run->finished) {
    run->finished = search_steps(run, steps);
  }

  return run->finished;
}

int solver_run_finish(SolverRun *run, Direction *out, int max) {
  while (!solver_run_step(run, INT_MAX)) {
  }

  int result = -1;
  if (run->trivial) {
    result = 0;
  } else if (run->node >= 0) {
    result = expand_moves(run, &run->start, run->node, out, max);
  }

  solver_free(run);

  return result;
}

void solver_run_cancel(SolverRun *run) {
  if (run != NULL) {
    solver_free(run);
  }
}

int solver_solve(const Game *game, Direction *out, int max, int node_limit) {
  return solver_search(game, SOLVER_FAST, out, max, node_limit, NULL);
}

int solver_search(const Game *game, SolverMode mode, Direction *out, int max,
                  int node_limit, const atomic_bool *cancel) {
  SolverRun *run = solver_run_start(game, mode, node_limit, cancel);
  if (run == NULL) {
    return -1;
  }

  return solver_run_finish(run, out, max);
}
