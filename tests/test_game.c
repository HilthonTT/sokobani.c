#include "game.h"
#include "levels.h"
#include "test.h"

#include <ctype.h>
#include <stddef.h>
#include <string.h>

static Game game;

static const char *const SOLUTIONS[] = {
    "RurD",
    "uruurrDLulD",
    "uUrrDuluLdddrR",
    "rrruulllllddRRUdRD",
    "lUdrruLLUlDrrruulL",
    "drrUlulLulDururrDDD",
    "UdlddrUluRRRDrdLuuRuulDrdLLLLuuR",
    "rUruLLLDldddrrrUUUruLddlLDldRuuulDD",
    "ululldRurDrrurrdLLdddrruLdlUlldlluRR",
    "ddrdddrUluurrrddLLdlUlluurrrDurrddlLuulluurrrDulllddrrddrruuLuulllddlddr"
    "RRllluurrDrdR",
    "ddrdrrruruLuullDDRluurrdDrddlllluluuRlddrdrrrruulllDurruullDDrrrddlUUllu"
    "urrDulldllddrdRR",
    "LuuLrRlddLdlluRRRuululDDurrddldlluRuurrrurrdLLLLrddRdrruLU",
    "ddLdlLdlUUUrrDrdLLruulllluurrrrDDDrruuLrddllulllluurrrrDDurrddldLdllUUdR",
    "DldddrruuLulDDuullddRdRRdrUrruuLLrrddllllUUddrrrruullLuLDrrrrddllllluluu"
    "RlddrdrrrrruullDurrddlLuuluurrDullddrddrruuLLL",
    "RRRRRllluuRRRurrdLLLLLddrrrUdllluuulldRurrdrRurrdddLLLLdrdrUluR",
    "UUluRddRluuRRllddrRRdrruLUdLLLdlUUluRuurrrrdDDuuullllddddrrrdrruLL",
    "RRdDrrruruulDDDllluuRRllddrrruruulDrddddllllUUrrrruullllllddRRUdlluurRdd"
    "ddlUruuullddRdrUddrrrruullLrrrddlU",
    "drUUdrruuuulllddRddrruRRurRdLLLrurruullDurrrrddLruulllldllulllddrddrrUdl"
    "luuluurrrdrrDuurrrrddlLuulldllulllddrddrrurRuuurrddLruulldllulllddrddrru"
    "rrddrrUUdllulldlluuluurrrdrrurrrrddlL",
    "ddLLddlllluuuurrurrDulldddllddrrrruuLrddlllluuuurrurrdDLdLLrruruulldlldl"
    "ddrUddrrrUdllluululuurrdrrurrddDrruuLrddllLddllluululuurrdrrurrDrrddlllL"
    "LrrrrruullDldllLrrrururrddlLLddrU",
    "RRDDRRlluullddRluurrRRRdDuulllllddrRuurrrddlddllUdrruurrruuLLLrddlddrUUU"
    "dddllluURllluurrD",
    "rddddLLrruullDLLulldlddrruUddrrURuurruulDrdLrddLLuLLLddlluuRuRuurrdRlull"
    "ddldlddrruUrrrdrruuuulDrdddllulllddrrUruLdrrruuullDDuurrdLrddlL",
    "drdRRRllluurrDrdLurrurrrddLruullldllullddddRRRlluluuurrdrrDuurrrddlLLull"
    "ullddddrrrRUUrrruullDLdddllluluuurrddRluullddddrrrdrrruLLLLrruURuurrddLr"
    "uulllDDD",
    "ddRRddrrurruuullDDDrrurrrruullDurrddlLddlluuuRldddrruurruullDlldddlddllu"
    "uluuRlddrddrruuuruuulldDlllluurrDullddrRddrddrruuuruuulldLrurrddddlddllu"
    "uluulluurrDrrurrddddlddlluuRRuruuullddD",
    "RRRlllddRRRllluurrrDuRRdrUrrrrrddLLLrrruulllDullluurDldddDrddlUUUUrULuur"
    "DlddrDD",
    "LuulllllluuruulllDDuurrrddlddrrrruuLrddlddlddlllluuuluuRRllddrdRRllddrrr"
    "uUUdrruurrrddLLrrrddllUdrruuluulululLLrrrddrrruuuullllDurrrrddddlluluLrd"
    "drrddrddlluluLuurrrddLruulllddLdlUllluluurrdrRRlllullddrdrrrUdrrRdrdrruu"
    "lLL",
    "UUrrrrrrruuuulllDurrrddLruullldDlddlllUdrrruurDuuurrrddlLrruullldDlddRll"
    "llullluurrrDRRRddllldllUdrrurrruullluurrDulldlllddRddrrurrruuRlddllldllu"
    "uluurrrdrRllulllddrddrruUdrrrrRddrruuuuuulllddDuuurrrddlLrruullldDrrrddd"
    "dlluuLLLrrdrdrruuL",
    "RRRlllddRRRRRurrddlUlllllluurrrDulllddrrRRRuuuullDurrddddRdrUUdddlllllUd"
    "rrrruuluuuulldDlllddrRRllluurrrRllllddrrrUdllluurrRddRllddrUluR",
    "DurrrrddLLrruulllldDuurrrrddllLdddrrUlluLLLuuullDurrddlDrddllluuRRurDlll"
    "ddrrUUruuulldDuurrdddrrrurrruulllldLrurrrrddlllddrrUdllullllddrUluRddlll"
    "uuRuuurrDrrurrrrddLLrruulllldllulldddlddrruruRRllddllluuruuurrdrrDuurrrr"
    "ddllLDurrruulllldllulldddlddrrururRllddllluuruuurrdDuullddR",
    "LLdlLLLuLLddddrrrUdllluuuurrdLuluurrrdrrDrdLLLLullDDlddrrrurUddlllluuruu"
    "rrdRRllulluurrrdrrdrdddLLrruuulullulllddddlluuRlddrddrrrrUrrruuurrddLruu"
    "llluurrDullddrdDrruuLLruulldllullldDrrdrrRlllulluurrrdrrurrddlDllllullll"
    "ddrddrrrurUddlllluuluurrrrdRRldddlllluurURldlddrUU",
    "dddllluLdrrrruulULLLrrrdrddlUruulllluuullddddlddrUUluuuurrrdddrrrrddlUru"
    "LLrdddllulLLuluuuurrrdrrrDulllullddlddrddlUUrUUdLuuurrrdrrrdDuullluurrrD"
    "DlllddLLddrrdrrruruullLLuurrrDulllulllddrdddrrdrrruruuLLruulllddLruurrrd"
    "dlLLrrrrddlUruLLrdddllulllulUUrUdllluurrRRlddlddrUUdddrrdrrruuuuulllddLL"
    "rruurrrddlLLrrrdddllullluuulUdrddlUU",
};

static Direction letter_to_dir(char c) {
  switch (tolower((unsigned char)c)) {
  case 'u':
    return DIR_UP;
  case 'd':
    return DIR_DOWN;
  case 'l':
    return DIR_LEFT;
  default:
    return DIR_RIGHT;
  }
}

static void test_load_valid(void) {
  const char *err = NULL;
  EXPECT(game_load(&game, "#####\n#@$.#\n#####\n", &err));
  EXPECT_EQ(game.width, 5);
  EXPECT_EQ(game.height, 3);
  EXPECT_EQ(game.player_x, 1);
  EXPECT_EQ(game.player_y, 1);
  EXPECT_EQ(game.box_count, 1);
  EXPECT_EQ(game_cell(&game, 0, 0), CELL_WALL);
  EXPECT_EQ(game_cell(&game, 1, 1), CELL_PLAYER);
  EXPECT_EQ(game_cell(&game, 2, 1), CELL_BOX);
  EXPECT_EQ(game_cell(&game, 3, 1), CELL_GOAL);
  EXPECT_EQ(game_cell(&game, 99, 99), CELL_VOID);
  EXPECT(!game_is_solved(&game));
}

static void test_load_marks_outside_as_void(void) {
  EXPECT(game_load(&game, "  ####\n###@ #\n#.$  #\n######\n", NULL));
  EXPECT_EQ(game_cell(&game, 0, 0), CELL_VOID);
  EXPECT_EQ(game_cell(&game, 4, 1), CELL_FLOOR);
}

/* A closed room w cells wide and h tall with one box next to the player and
   a goal next to the box. */
static void make_room(char *buf, int w, int h) {
  char *p = buf;
  for (int y = 0; y < h; y++) {
    for (int x = 0; x < w; x++) {
      char c = ' ';
      if (x == 0 || y == 0 || x == w - 1 || y == h - 1) {
        c = '#';
      } else if (y == 1 && x <= 3) {
        c = "@$."[x - 1];
      }
      *p++ = c;
    }
    *p++ = '\n';
  }
  *p = '\0';
}

static void test_load_size_limit(void) {
  static char buf[(GAME_MAX_WIDTH + 2) * (GAME_MAX_HEIGHT + 2) + 1];
  const char *err = NULL;

  make_room(buf, GAME_MAX_WIDTH, GAME_MAX_HEIGHT);
  EXPECT(game_load(&game, buf, &err));
  EXPECT_EQ(game.width, GAME_MAX_WIDTH);
  EXPECT_EQ(game.height, GAME_MAX_HEIGHT);

  make_room(buf, GAME_MAX_WIDTH + 1, 5);
  EXPECT(!game_load(&game, buf, &err));
  EXPECT(err != NULL && strstr(err, "64x64") != NULL);

  make_room(buf, 5, GAME_MAX_HEIGHT + 1);
  EXPECT(!game_load(&game, buf, NULL));
}

static void test_load_errors(void) {
  const char *err = NULL;
  EXPECT(!game_load(&game, "#####\n#$.#\n#####\n", &err));
  EXPECT(err != NULL);
  EXPECT(!game_load(&game, "#####\n#@@$.#\n#####\n", NULL));
  EXPECT(!game_load(&game, "#####\n#@$$.#\n#####\n", NULL));
  EXPECT(!game_load(&game, "#####\n#@  #\n#####\n", NULL));
  EXPECT(!game_load(&game, "#####\n#@$.\n#####\n", NULL));
  EXPECT(!game_load(&game, "#####\n#@$.x#\n#####\n", NULL));
}

static void test_move_and_push(void) {
  EXPECT(game_load(&game, "######\n#@$ .#\n#    #\n######\n", NULL));
  EXPECT_EQ(game_move(&game, DIR_UP), MOVE_BLOCKED);
  EXPECT_EQ(game_move(&game, DIR_LEFT), MOVE_BLOCKED);
  EXPECT_EQ(game_move(&game, DIR_RIGHT), MOVE_PUSH);
  EXPECT_EQ(game_cell(&game, 3, 1), CELL_BOX);
  EXPECT_EQ(game_move(&game, DIR_RIGHT), MOVE_PUSH);
  EXPECT_EQ(game_cell(&game, 4, 1), CELL_BOX_ON_GOAL);
  EXPECT(game_is_solved(&game));
  EXPECT_EQ(game_move(&game, DIR_RIGHT), MOVE_BLOCKED);
  EXPECT_EQ(game_move(&game, DIR_DOWN), MOVE_STEP);
  EXPECT_EQ(game.moves, 3);
  EXPECT_EQ(game.pushes, 2);
}

static void test_cannot_push_two_boxes(void) {
  EXPECT(game_load(&game, "#######\n#@$$..#\n#######\n", NULL));
  EXPECT_EQ(game_move(&game, DIR_RIGHT), MOVE_BLOCKED);
  EXPECT_EQ(game.moves, 0);
}

static void test_undo(void) {
  EXPECT(game_load(&game, "######\n#@$ .#\n#    #\n######\n", NULL));
  EXPECT(!game_undo(&game));
  game_move(&game, DIR_RIGHT);
  game_move(&game, DIR_DOWN);
  EXPECT(game_undo(&game));
  EXPECT_EQ(game.player_x, 2);
  EXPECT_EQ(game.player_y, 1);
  EXPECT(game_undo(&game));
  EXPECT_EQ(game.player_x, 1);
  EXPECT_EQ(game_cell(&game, 2, 1), CELL_BOX);
  EXPECT_EQ(game_cell(&game, 3, 1), CELL_FLOOR);
  EXPECT_EQ(game.moves, 0);
  EXPECT_EQ(game.pushes, 0);
  EXPECT(!game_undo(&game));
}

static void test_history_overflow(void) {
  EXPECT(game_load(&game, "######\n#@  .#\n#$   #\n######\n", NULL));
  for (int i = 0; i < GAME_MAX_HISTORY + 10; i++) {
    game_move(&game, i % 2 == 0 ? DIR_RIGHT : DIR_LEFT);
  }

  int undone = 0;
  while (game_undo(&game)) {
    undone++;
  }

  EXPECT_EQ(undone, GAME_MAX_HISTORY);
}

static void test_builtin_levels_solvable(void) {
  int count = levels_pack_size(0);
  EXPECT_EQ(count, (int)(sizeof(SOLUTIONS) / sizeof(SOLUTIONS[0])));
  EXPECT(levels_get(-1) == NULL);
  EXPECT(levels_get(levels_count()) == NULL);

  for (int i = 0; i < count && SOLUTIONS[i] != NULL; i++) {
    const char *err = NULL;
    EXPECT(game_load(&game, levels_get(i), &err));
    int pushes = 0;

    for (const char *c = SOLUTIONS[i]; *c != '\0'; c++) {
      MoveResult r = game_move(&game, letter_to_dir(*c));
      EXPECT_EQ(r, isupper((unsigned char)*c) ? MOVE_PUSH : MOVE_STEP);
      pushes += isupper((unsigned char)*c) ? 1 : 0;
    }

    EXPECT(game_is_solved(&game));
    EXPECT_EQ(game.pushes, pushes);
  }
}

static void test_redo(void) {
  EXPECT(game_load(&game, "######\n#@$ .#\n#    #\n######\n", NULL));
  EXPECT(!game_redo(&game));
  game_move(&game, DIR_RIGHT);
  game_move(&game, DIR_DOWN);
  EXPECT(game_undo(&game));
  EXPECT(game_undo(&game));
  EXPECT(game_redo(&game));
  EXPECT_EQ(game.player_x, 2);
  EXPECT_EQ(game_cell(&game, 3, 1), CELL_BOX);
  EXPECT_EQ(game.pushes, 1);
  EXPECT(game_redo(&game));
  EXPECT_EQ(game.player_y, 2);
  EXPECT(!game_redo(&game));
  EXPECT(game_undo(&game));
  game_move(&game, DIR_LEFT);
  EXPECT(!game_redo(&game));
}

static void test_walk_path(void) {
  Direction path[64];
  EXPECT(
      game_load(&game, "#######\n#@ #  #\n#  $ .#\n#     #\n#######\n", NULL));
  int len = game_walk_path(&game, 4, 1, path, 64);
  EXPECT_EQ(len, 7);

  for (int i = 0; i < len; i++) {
    EXPECT_EQ(game_move(&game, path[i]), MOVE_STEP);
  }

  EXPECT_EQ(game.player_x, 4);
  EXPECT_EQ(game.player_y, 1);
  EXPECT_EQ(game_walk_path(&game, 3, 2, path, 64), -1);
  EXPECT_EQ(game_walk_path(&game, 0, 0, path, 64), -1);
  EXPECT_EQ(game_walk_path(&game, 1, 1, path, 2), -1);
  EXPECT_EQ(game_walk_path(&game, 4, 1, path, 64), 0);
}

static void test_push_targets_and_path(void) {
  static GameMask targets;
  Direction path[256];
  EXPECT(
      game_load(&game, "#######\n#@    #\n# $   #\n#    .#\n#######\n", NULL));
  EXPECT(!game_push_targets(&game, 1, 1, targets));
  EXPECT(game_push_targets(&game, 2, 2, targets));
  EXPECT(targets[3][5]);
  EXPECT(targets[2][4]);
  EXPECT(targets[1][1]);
  EXPECT(!targets[0][2]);
  EXPECT(!targets[2][2]);

  int len = game_push_path(&game, 2, 2, 5, 3, path, 256);
  EXPECT(len > 0);

  for (int i = 0; i < len; i++) {
    EXPECT(game_move(&game, path[i]) != MOVE_BLOCKED);
  }

  EXPECT(game_is_solved(&game));
  EXPECT_EQ(game_push_path(&game, 5, 3, 1, 1, path, 256), -1);
}

static void test_append_push(void) {
  Direction path[8];
  EXPECT(game_load(&game, "######\n#@ $.#\n######\n", NULL));
  EXPECT_EQ(game_append_push(&game, 3, 1, DIR_RIGHT, path, 1), -1);
  EXPECT_EQ(game_append_push(&game, 3, 1, DIR_LEFT, path, 8), -1);
  EXPECT_EQ(game_append_push(&game, 3, 1, DIR_RIGHT, path, 8), 2);
  EXPECT_EQ(path[0], DIR_RIGHT);
  EXPECT_EQ(path[1], DIR_RIGHT);
  EXPECT(game_is_solved(&game));
  EXPECT_EQ(game.history_len, 0);
}

static void test_export_round_trip(void) {
  static Game copy;
  char buf[256];
  EXPECT(game_load(&game, levels_get(1), NULL));
  game_move(&game, DIR_UP);
  EXPECT(game_export(&game, buf, sizeof(buf)));
  EXPECT(game_load(&copy, buf, NULL));
  EXPECT_EQ(copy.player_x, game.player_x);
  EXPECT_EQ(copy.player_y, game.player_y);

  for (int y = 0; y < game.height; y++) {
    for (int x = 0; x < game.width; x++) {
      EXPECT_EQ(game_cell(&copy, x, y), game_cell(&game, x, y));
    }
  }

  EXPECT(!game_export(&game, buf, 8));
}

static void test_deadlocks(void) {
  GameMask dead;

  EXPECT(game_load(&game, "#####\n#  .#\n# $ #\n#@  #\n#####\n", NULL));
  EXPECT_EQ(game_deadlocks(&game, dead), 0);

  /* In a corner that is not a goal. */
  EXPECT(game_load(&game, "#####\n#$ .#\n#   #\n#@  #\n#####\n", NULL));
  EXPECT_EQ(game_deadlocks(&game, dead), 1);
  EXPECT(dead[1][1]);

  /* Along a wall with no goal on it. */
  EXPECT(game_load(&game, "######\n# $  #\n#    #\n#@  .#\n######\n", NULL));
  EXPECT_EQ(game_deadlocks(&game, dead), 1);
  EXPECT(dead[1][2]);

  /* Side by side against a wall, both on squares that could reach a goal. */
  EXPECT(game_load(&game, "######\n#.$$.#\n#    #\n#@   #\n######\n", NULL));
  EXPECT_EQ(game_deadlocks(&game, dead), 2);
  EXPECT(dead[1][2] && dead[1][3]);

  /* A 2x2 block in the open. */
  EXPECT(game_load(&game,
                   "#######\n#     #\n# $$  #\n# $$  #\n#  .. #\n"
                   "#@ .. #\n#######\n",
                   NULL));
  EXPECT_EQ(game_deadlocks(&game, dead), 4);

  /* Frozen on a goal is fine. */
  EXPECT(game_load(&game, "####\n#*@#\n####\n", NULL));
  EXPECT_EQ(game_deadlocks(&game, dead), 0);
}

/* Every position along a known solution can still be solved, so none may
   be reported as a deadlock. */
static void test_no_false_deadlocks(void) {
  GameMask dead;

  for (int i = 0; i < levels_pack_size(0) && SOLUTIONS[i] != NULL; i++) {
    EXPECT(game_load(&game, levels_get(i), NULL));
    EXPECT_EQ(game_deadlocks(&game, dead), 0);

    for (const char *c = SOLUTIONS[i]; *c != '\0'; c++) {
      game_move(&game, letter_to_dir(*c));
      int count = game_deadlocks(&game, dead);
      EXPECT_EQ(count, 0);
      if (count != 0) {
        fprintf(stderr, "  level %d, move %d\n", i + 1,
                (int)(c - SOLUTIONS[i]) + 1);
        break;
      }
    }
  }
}

static void test_colored_boxes(void) {
  EXPECT(game_load(&game, "########\n#@R b r#\n# B    #\n########\n", NULL));
  EXPECT_EQ(game_box(&game, 2, 1), COLOR_RED);
  EXPECT_EQ(game_box(&game, 2, 2), COLOR_BLUE);
  EXPECT_EQ(game_goal(&game, 4, 1), COLOR_BLUE);
  EXPECT_EQ(game_goal(&game, 6, 1), COLOR_RED);
  EXPECT_EQ(game_box(&game, 3, 1), -1);
  game_move(&game, DIR_RIGHT);
  game_move(&game, DIR_RIGHT);
  /* A red box on a blue goal does not count. */
  EXPECT_EQ(game_cell(&game, 4, 1), CELL_BOX);
  EXPECT_EQ(game_boxes_on_goal(&game), 0);
  game_move(&game, DIR_RIGHT);
  game_move(&game, DIR_RIGHT);
  EXPECT_EQ(game_cell(&game, 6, 1), CELL_BOX_ON_GOAL);
  EXPECT_EQ(game_boxes_on_goal(&game), 1);
  EXPECT(!game_is_solved(&game));

  /* Each color needs as many boxes as goals. */
  EXPECT(!game_load(&game, "######\n#@Rb #\n######\n", NULL));
}

static void test_water(void) {
  EXPECT(game_load(&game, "#######\n#@$~ .#\n#  $  #\n#######\n", NULL));
  EXPECT_EQ(game_floor(&game, 3, 1), FLOOR_WATER);
  EXPECT_EQ(game.box_count, 2);
  EXPECT_EQ(game_move(&game, DIR_RIGHT), MOVE_PUSH);
  EXPECT(game.last.sank);
  EXPECT_EQ(game.box_count, 1);
  EXPECT_EQ(game_floor(&game, 3, 1), FLOOR_PLAIN);
  EXPECT_EQ(game_box(&game, 3, 1), -1);
  EXPECT_EQ(game_move(&game, DIR_RIGHT), MOVE_STEP);
  EXPECT(game_undo(&game));
  EXPECT(game_undo(&game));
  EXPECT_EQ(game_floor(&game, 3, 1), FLOOR_WATER);
  EXPECT_EQ(game_box(&game, 2, 1), COLOR_PLAIN);
  EXPECT_EQ(game.box_count, 2);
  EXPECT(game_redo(&game));
  EXPECT_EQ(game.box_count, 1);

  /* The player cannot wade in. */
  EXPECT(game_load(&game, "######\n#@~$.#\n#    #\n######\n", NULL));
  EXPECT_EQ(game_move(&game, DIR_RIGHT), MOVE_BLOCKED);

  /* Without water or plates, spare boxes are an error. */
  EXPECT(!game_load(&game, "#######\n#@$$ .#\n#######\n", NULL));
  EXPECT(!game_load(&game, "#####\n#@$~#\n#####\n", NULL));
}

static void test_ice(void) {
  EXPECT(game_load(&game, "########\n#@$===.#\n########\n", NULL));
  EXPECT_EQ(game_move(&game, DIR_RIGHT), MOVE_PUSH);
  EXPECT_EQ(game.last.slid, 3);
  EXPECT(game_is_solved(&game));
  EXPECT_EQ(game.pushes, 1);
  EXPECT(game_undo(&game));
  EXPECT_EQ(game_box(&game, 2, 1), COLOR_PLAIN);
  EXPECT_EQ(game_box(&game, 6, 1), -1);

  /* A box stops on ice against another box. */
  EXPECT(game_load(&game, "#########\n#@$==$..#\n#########\n", NULL));
  EXPECT_EQ(game_move(&game, DIR_RIGHT), MOVE_PUSH);
  EXPECT_EQ(game_box(&game, 4, 1), COLOR_PLAIN);
  EXPECT_EQ(game_move(&game, DIR_RIGHT), MOVE_STEP);
}

static void test_plates_and_doors(void) {
  EXPECT(game_load(&game, "########\n#@ $^  #\n#|######\n#   $ .#\n########\n",
                   NULL));
  EXPECT(!game.doors_open);
  EXPECT_EQ(game_move(&game, DIR_DOWN), MOVE_BLOCKED);
  game_move(&game, DIR_RIGHT);
  EXPECT_EQ(game_move(&game, DIR_RIGHT), MOVE_PUSH);
  EXPECT(game.doors_open);
  EXPECT(game.last.doors_changed);
  game_move(&game, DIR_LEFT);
  game_move(&game, DIR_LEFT);
  EXPECT_EQ(game_move(&game, DIR_DOWN), MOVE_STEP);
  EXPECT(game_undo(&game));
  EXPECT(game_undo(&game));
  EXPECT(game_undo(&game));
  EXPECT(game_undo(&game));
  EXPECT(!game.doors_open);

  EXPECT(!game_load(&game, "######\n#@$.|#\n######\n", NULL));
}

static void test_pulls(void) {
  EXPECT(game_load(&game, "#######\n# @$ .#\n#######\nPulls: 1\n", NULL));
  EXPECT_EQ(game.pulls_left, 1);
  EXPECT_EQ(game_move(&game, (Direction)(DIR_LEFT | DIR_PULL)), MOVE_PULL);
  EXPECT_EQ(game_box(&game, 2, 1), COLOR_PLAIN);
  EXPECT_EQ(game.player_x, 1);
  EXPECT_EQ(game.pulls_left, 0);
  EXPECT_EQ(game.pushes, 1);
  EXPECT(game_undo(&game));
  EXPECT_EQ(game_box(&game, 3, 1), COLOR_PLAIN);
  EXPECT_EQ(game.pulls_left, 1);
  EXPECT(game_redo(&game));
  EXPECT(game_undo(&game));
  game_move(&game, (Direction)(DIR_LEFT | DIR_PULL));
  game_move(&game, DIR_RIGHT);
  game_move(&game, DIR_LEFT);
  game_move(&game, DIR_RIGHT);
  /* Out of pulls, a pull is an ordinary step. */
  EXPECT_EQ(game_move(&game, (Direction)(DIR_LEFT | DIR_PULL)), MOVE_STEP);
  EXPECT_EQ(game_box(&game, 3, 1), COLOR_PLAIN);

  EXPECT(!game_load(&game, "#####\n#@$.#\n#####\nPulls: x\n", NULL));
  EXPECT(!game_load(&game, "#####\n#@$.#\n#####\nPulls: 100\n", NULL));
  EXPECT(!game_load(&game, "#####\n#@$.#\n#####\nWhat: 1\n", NULL));
}

static void test_steel(void) {
  /* Steel needs no goal, and fills none. */
  EXPECT(
      game_load(&game, "#########\n#@ S==  #\n# $   . #\n#########\n", NULL));
  EXPECT_EQ(game_box(&game, 3, 1), COLOR_STEEL);
  EXPECT_EQ(game.box_count, 2);
  EXPECT_EQ(game.goal_count, 1);

  /* It does not slide on ice, one push moving it one cell. */
  game_move(&game, DIR_RIGHT);
  EXPECT_EQ(game_move(&game, DIR_RIGHT), MOVE_PUSH);
  EXPECT_EQ(game.last.slid, 0);
  EXPECT_EQ(game_box(&game, 4, 1), COLOR_STEEL);
  EXPECT_EQ(game_move(&game, DIR_RIGHT), MOVE_PUSH);
  EXPECT_EQ(game_box(&game, 5, 1), COLOR_STEEL);
  EXPECT(game_undo(&game));
  EXPECT_EQ(game_box(&game, 4, 1), COLOR_STEEL);

  /* A plain box stops against it on the ice. */
  EXPECT(game_load(&game, "########\n#@$==S.#\n#      #\n########\n", NULL));
  EXPECT_EQ(game_move(&game, DIR_RIGHT), MOVE_PUSH);
  EXPECT_EQ(game_box(&game, 4, 1), COLOR_PLAIN);

  /* It cannot be pulled: the pull is an ordinary step. */
  EXPECT(game_load(&game,
                   "########\n# @S   #\n# $   .#\n########\n"
                   "Pulls: 1\n",
                   NULL));
  EXPECT_EQ(game_move(&game, (Direction)(DIR_LEFT | DIR_PULL)), MOVE_STEP);
  EXPECT_EQ(game_box(&game, 3, 1), COLOR_STEEL);
  EXPECT_EQ(game.pulls_left, 1);

  /* It sinks into water, and comes back steel on undo. */
  EXPECT(game_load(&game, "#######\n#@S~$.#\n#     #\n#######\n", NULL));
  EXPECT_EQ(game_move(&game, DIR_RIGHT), MOVE_PUSH);
  EXPECT(game.last.sank);
  EXPECT_EQ(game.box_count, 1);
  EXPECT(game_undo(&game));
  EXPECT_EQ(game_box(&game, 2, 1), COLOR_STEEL);
  EXPECT_EQ(game_floor(&game, 3, 1), FLOOR_WATER);

  /* It holds a plate down. */
  EXPECT(game_load(&game,
                   "########\n#@S^   #\n#|######\n#   $ .#\n"
                   "########\n",
                   NULL));
  EXPECT_EQ(game_move(&game, DIR_RIGHT), MOVE_PUSH);
  EXPECT(game.doors_open);

  /* Exported and loaded back, it is still steel. */
  char buf[256];
  EXPECT(game_export(&game, buf, sizeof(buf)));
  EXPECT(strchr(buf, 'S') != NULL);
  Game copy;
  EXPECT(game_load(&copy, buf, NULL));
  EXPECT_EQ(game_box(&copy, 3, 1), COLOR_STEEL);

  EXPECT(!game_load(&game, "#####\n#@S.#\n#####\n", NULL));
}

/* Steel against a wall can still be pushed along it out of the way, so a
   box held up by it is not stuck. */
static void test_steel_not_frozen(void) {
  GameMask dead;
  EXPECT(
      game_load(&game, "#######\n#  S @#\n## $ ##\n#  .  #\n#######\n", NULL));
  EXPECT_EQ(game_deadlocks(&game, dead), 0);
  EXPECT(!dead[2][3]);
}

static void test_coins(void) {
  EXPECT(game_load(&game, "######\n#@o$.#\n######\n", NULL));
  EXPECT_EQ(game.coin_count, 1);
  EXPECT(game_coin(&game, 2, 1));
  EXPECT_EQ(game_move(&game, DIR_RIGHT), MOVE_STEP);
  EXPECT(game.last.coin);
  EXPECT_EQ(game.coins_taken, 1);
  EXPECT(!game_coin(&game, 2, 1));
  EXPECT(game_undo(&game));
  EXPECT(game_coin(&game, 2, 1));
  EXPECT_EQ(game.coins_taken, 0);
}

static void test_deadlocks_with_mechanics(void) {
  GameMask dead;

  /* Pulls left can free a box from a corner. */
  EXPECT(game_load(&game, "######\n#$@ .#\n#    #\n######\nPulls: 1\n", NULL));
  EXPECT_EQ(game_deadlocks(&game, dead), 0);
  EXPECT(game_load(&game, "######\n#$@ .#\n#    #\n######\n", NULL));
  EXPECT_EQ(game_deadlocks(&game, dead), 1);

  /* A spare box may be stuck. */
  EXPECT(game_load(
      &game, "#######\n#$@ ~.#\n#     #\n#  $  #\n#     #\n#######\n", NULL));
  EXPECT_EQ(game_deadlocks(&game, dead), 0);

  /* Unless it is the last of its color. */
  EXPECT(game_load(
      &game, "#######\n#R@ ~r#\n#     #\n#  $  #\n#     #\n#######\n", NULL));
  EXPECT_EQ(game_deadlocks(&game, dead), 1);
  EXPECT(dead[1][1]);

  /* Only a red goal is live for a red box. */
  EXPECT(game_load(
      &game, "#######\n#     #\n# R b #\n#    r#\n#@ B  #\n#     #\n#######\n",
      NULL));
  EXPECT_EQ(game_deadlocks(&game, dead), 0);
  game_move(&game, DIR_UP);
  game_move(&game, DIR_RIGHT);
  /* Pushed up against the top wall, where no red goal lies. */
  EXPECT_EQ(game_move(&game, DIR_UP), MOVE_PUSH);
  EXPECT_EQ(game_deadlocks(&game, dead), 1);
  EXPECT(dead[1][2]);
}

static void test_export_layers(void) {
  static Game copy;
  char buf[512];
  EXPECT(game_load(&game,
                   "#########\n#@R b r #\n# B ^ o #\n#  =   |#\n#########\n"
                   "Pulls: 2\n",
                   NULL));
  game_move(&game, DIR_RIGHT);
  game_move(&game, DIR_RIGHT);
  EXPECT(game_export(&game, buf, sizeof(buf)));
  EXPECT(strstr(buf, "Floor:") != NULL);
  EXPECT(strstr(buf, "Pulls: 2") != NULL);
  EXPECT(game_load(&copy, buf, NULL));

  for (int y = 0; y < game.height; y++) {
    for (int x = 0; x < game.width; x++) {
      EXPECT_EQ(game_floor(&copy, x, y), game_floor(&game, x, y));
      EXPECT_EQ(game_box(&copy, x, y), game_box(&game, x, y));
      EXPECT_EQ(game_goal(&copy, x, y), game_goal(&game, x, y));
      EXPECT_EQ(game_coin(&copy, x, y), game_coin(&game, x, y));
    }
  }

  EXPECT_EQ(copy.player_x, game.player_x);
  EXPECT_EQ(copy.pulls_left, 2);
}

static void test_directions(void) {
  for (int d = 0; d < 4; d++) {
    Direction dir = (Direction)d;
    Direction pull = (Direction)(d | DIR_PULL);
    Direction back = game_dir_opposite(dir);
    EXPECT_EQ(abs(game_dir_dx(dir)) + abs(game_dir_dy(dir)), 1);
    EXPECT_EQ(game_dir_dx(pull), game_dir_dx(dir));
    EXPECT_EQ(game_dir_dy(pull), game_dir_dy(dir));
    EXPECT_EQ(game_dir_opposite(pull), back);
    EXPECT_EQ(game_dir_dx(back), -game_dir_dx(dir));
    EXPECT_EQ(game_dir_dy(back), -game_dir_dy(dir));
  }

  EXPECT_EQ(game_dir_dy(DIR_UP), -1);
  EXPECT_EQ(game_dir_dx(DIR_RIGHT), 1);
}

int main(void) {
  RUN_TEST(test_directions);
  RUN_TEST(test_load_valid);
  RUN_TEST(test_load_marks_outside_as_void);
  RUN_TEST(test_load_errors);
  RUN_TEST(test_load_size_limit);
  RUN_TEST(test_move_and_push);
  RUN_TEST(test_cannot_push_two_boxes);
  RUN_TEST(test_undo);
  RUN_TEST(test_history_overflow);
  RUN_TEST(test_builtin_levels_solvable);
  RUN_TEST(test_redo);
  RUN_TEST(test_walk_path);
  RUN_TEST(test_push_targets_and_path);
  RUN_TEST(test_append_push);
  RUN_TEST(test_export_round_trip);
  RUN_TEST(test_deadlocks);
  RUN_TEST(test_no_false_deadlocks);
  RUN_TEST(test_colored_boxes);
  RUN_TEST(test_water);
  RUN_TEST(test_ice);
  RUN_TEST(test_plates_and_doors);
  RUN_TEST(test_pulls);
  RUN_TEST(test_steel);
  RUN_TEST(test_steel_not_frozen);
  RUN_TEST(test_coins);
  RUN_TEST(test_deadlocks_with_mechanics);
  RUN_TEST(test_export_layers);

  return TEST_REPORT();
}
