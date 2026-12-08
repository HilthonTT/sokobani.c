#include "game.h"
#include "levels.h"
#include "solver.h"
#include "test.h"

#include <string.h>

static Game game;
static Direction moves[8192];

static void expect_solves(void) {
  int len = solver_solve(&game, moves, 8192, SOLVER_DEFAULT_NODES);
  EXPECT(len > 0);

  for (int i = 0; i < len; i++) {
    EXPECT(game_move(&game, moves[i]) != MOVE_BLOCKED);
  }

  EXPECT(game_is_solved(&game));
}

static void test_solves_builtin_levels(void) {
  for (int i = 0; i < levels_count(); i++) {
    EXPECT(game_load(&game, levels_get(i), NULL));
    expect_solves();
  }
}

/* Every built-in par is the fewest pushes the exact search finds, and the
   fast search never beats it. */
static void test_builtin_pars(void) {
  for (int i = 0; i < levels_builtin_count(); i++) {
    EXPECT(game_load(&game, levels_get(i), NULL));
    int len = solver_search(&game, SOLVER_FEWEST_PUSHES, moves, 8192,
                            SOLVER_DEFAULT_NODES, NULL);
    EXPECT(len > 0);

    for (int k = 0; k < len; k++) {
      EXPECT(game_move(&game, moves[k]) != MOVE_BLOCKED);
    }

    EXPECT(game_is_solved(&game));
    EXPECT_EQ(game.pushes, levels_par(i));

    EXPECT(game_load(&game, levels_get(i), NULL));
    len = solver_solve(&game, moves, 8192, SOLVER_DEFAULT_NODES);
    for (int k = 0; k < len; k++) {
      game_move(&game, moves[k]);
    }

    EXPECT(game.pushes >= levels_par(i));
  }

  EXPECT_EQ(levels_par(-1), 0);
  EXPECT_EQ(levels_par(levels_builtin_count()), 0);
}

static void test_job_fewest_pushes(void) {
  EXPECT(game_load(&game, levels_get(29), NULL));
  SolverJob *job =
      solver_job_start(&game, SOLVER_FEWEST_PUSHES, 8192, SOLVER_DEFAULT_NODES);
  EXPECT(job != NULL);

  int len = solver_job_finish(job, moves);
  EXPECT(len > 0);
  for (int i = 0; i < len; i++) {
    EXPECT(game_move(&game, moves[i]) != MOVE_BLOCKED);
  }

  EXPECT(game_is_solved(&game));
  EXPECT_EQ(game.pushes, levels_par(29));
}

static void test_solves_from_midgame(void) {
  EXPECT(game_load(&game, levels_get(6), NULL));
  game_move(&game, DIR_UP);
  game_move(&game, DIR_DOWN);
  game_move(&game, DIR_LEFT);
  expect_solves();
}

static void test_already_solved(void) {
  EXPECT(game_load(&game, "#####\n#@* #\n#####\n", NULL));
  EXPECT_EQ(solver_solve(&game, moves, 8192, 1000), 0);
}

static void test_unsolvable(void) {
  EXPECT(game_load(&game, "#####\n#@ .#\n#  $#\n#####\n", NULL));
  EXPECT_EQ(solver_solve(&game, moves, 8192, 1000), -1);
  EXPECT(game_load(&game, "######\n#@   #\n# $$ #\n# $$ #\n#....#\n######\n",
                   NULL));
  EXPECT_EQ(solver_solve(&game, moves, 8192, 1000), -1);
}

static void test_node_limit(void) {
  EXPECT(game_load(&game, levels_get(8), NULL));
  EXPECT_EQ(solver_solve(&game, moves, 8192, 3), -1);
  EXPECT_EQ(solver_solve(&game, moves, 2, SOLVER_DEFAULT_NODES), -1);
}

static void test_job(void) {
  EXPECT(game_load(&game, levels_get(6), NULL));
  SolverJob *job =
      solver_job_start(&game, SOLVER_FAST, 8192, SOLVER_DEFAULT_NODES);
  EXPECT(job != NULL);
  while (!solver_job_done(job)) {
  }

  int len = solver_job_finish(job, moves);
  EXPECT(len > 0);
  for (int i = 0; i < len; i++) {
    EXPECT(game_move(&game, moves[i]) != MOVE_BLOCKED);
  }

  EXPECT(game_is_solved(&game));
}

static void test_job_cancel(void) {
  /* Cannot be solved, so the search runs until it is cancelled or hits the
     node limit. */
  EXPECT(game_load(&game,
                   "##########\n#@       #\n# $ $ $  #\n#  $ $ $ #\n"
                   "# $$     #\n#........#\n##########\n",
                   NULL));
  SolverJob *job = solver_job_start(&game, SOLVER_FAST, 8192, 50000000);
  EXPECT(job != NULL);
  solver_job_cancel(job);
  solver_job_cancel(NULL);
}

/* A search run a few positions at a time finds exactly what one run in a
   single call does, in both modes. */
static void test_run_in_slices(void) {
  static Direction whole[8192];
  static const SolverMode MODES[] = {SOLVER_FAST, SOLVER_FEWEST_PUSHES};

  for (int m = 0; m < 2; m++) {
    for (int i = 0; i < levels_builtin_count(); i++) {
      EXPECT(game_load(&game, levels_get(i), NULL));
      int expected = solver_search(&game, MODES[m], whole, 8192,
                                   SOLVER_DEFAULT_NODES, NULL);

      SolverRun *run =
          solver_run_start(&game, MODES[m], SOLVER_DEFAULT_NODES, NULL);
      EXPECT(run != NULL);
      if (run == NULL) {
        continue;
      }

      int slices = 0;
      while (!solver_run_step(run, 3)) {
        slices++;
      }

      int len = solver_run_finish(run, moves, 8192);
      EXPECT_EQ(len, expected);
      EXPECT(len > 0 &&
             memcmp(moves, whole, (size_t)len * sizeof(moves[0])) == 0);
      /* Every level but the first few takes more than one slice. */
      EXPECT(i < 3 || slices > 0);
    }
  }
}

static void test_run_edge_cases(void) {
  /* Already solved: no moves, without any stepping. */
  EXPECT(game_load(&game, "####\n#@*#\n####\n", NULL));
  SolverRun *run = solver_run_start(&game, SOLVER_FAST, 1000, NULL);
  EXPECT(run != NULL && solver_run_step(run, 1));
  EXPECT_EQ(solver_run_finish(run, moves, 8192), 0);

  /* No solution: over at once. */
  EXPECT(game_load(&game, "#####\n#@ $#\n#.  #\n#####\n", NULL));
  run = solver_run_start(&game, SOLVER_FAST, 1000, NULL);
  EXPECT(run != NULL && solver_run_step(run, 1));
  EXPECT_EQ(solver_run_finish(run, moves, 8192), -1);

  /* Stopped part way and freed. */
  EXPECT(game_load(&game, levels_get(levels_pack_size(0) - 1), NULL));
  run =
      solver_run_start(&game, SOLVER_FEWEST_PUSHES, SOLVER_DEFAULT_NODES, NULL);
  EXPECT(run != NULL && !solver_run_step(run, 1));
  solver_run_cancel(run);
  solver_run_cancel(NULL);
}

/* The fewest box moves for a level using the new mechanics, after checking
   that the solution really solves it, or -1 if the search finds none. */
static int fewest_moves(const char *level) {
  EXPECT(game_load(&game, level, NULL));
  int len = solver_search(&game, SOLVER_FEWEST_PUSHES, moves, 8192,
                          SOLVER_DEFAULT_NODES, NULL);
  if (len < 0) {
    return -1;
  }

  for (int i = 0; i < len; i++) {
    EXPECT(game_move(&game, moves[i]) != MOVE_BLOCKED);
  }

  EXPECT(game_is_solved(&game));
  int pushes = game.pushes;

  EXPECT(game_load(&game, level, NULL));
  expect_solves();

  return pushes;
}

/* No position along the solution of a Gadgets level may be reported as a
   deadlock. */
static void test_gadgets_no_false_deadlocks(void) {
  static GameMask dead;
  for (int i = levels_pack_first(1); i < levels_builtin_count(); i++) {
    EXPECT(game_load(&game, levels_get(i), NULL));
    int len = solver_search(&game, SOLVER_FEWEST_PUSHES, moves, 8192,
                            SOLVER_DEFAULT_NODES, NULL);
    EXPECT(len > 0);

    for (int k = 0; k < len; k++) {
      game_move(&game, moves[k]);
      EXPECT_EQ(game_deadlocks(&game, dead), 0);
    }

    EXPECT(game_is_solved(&game));
  }
}

static void test_mechanics(void) {
  /* One push slides the box down the ice. */
  EXPECT_EQ(fewest_moves("########\n#@$===.#\n########\n"), 1);

  /* The box in the corner needs its pull. */
  EXPECT_EQ(fewest_moves("######\n#$@ .#\n#    #\n######\nPulls: 1\n"), 3);
  EXPECT_EQ(fewest_moves("######\n#$@ .#\n#    #\n######\nPulls: 0\n"), -1);

  /* The first box fills the water so the player can get behind the
     second. */
  EXPECT_EQ(fewest_moves("########\n#@$ ~$.#\n#      #\n########\n"), 3);

  /* Each box crosses to the goal of its own color. */
  EXPECT_EQ(fewest_moves("########\n#      #\n# R  b #\n#@     #\n"
                         "# B  r #\n#      #\n########\n"),
            10);

  /* Parked on the ice, steel stops the box under its goal. */
  EXPECT_EQ(fewest_moves("########\n###.####\n### ####\n#@$====#\n"
                         "#   S  #\n#      #\n########\n"),
            4);

  /* Steel cannot be pulled out of the corner the box needs. */
  EXPECT_EQ(fewest_moves("######\n#S@$.#\n#    #\n######\nPulls: 1\n"), 1);
  EXPECT_EQ(fewest_moves("#######\n#$S@ .#\n#     #\n#######\nPulls: 2\n"), -1);

  /* A box held against the wall by steel is freed by pushing the steel
     along it. */
  EXPECT_EQ(fewest_moves("#######\n#  S @#\n## $ ##\n#  .  #\n#######\n"), 2);

  /* A box on the plate opens the door to the other box. */
  EXPECT_EQ(fewest_moves("########\n#@ $^  #\n#|######\n#   $ .#\n"
                         "########\n"),
            3);
}

int main(void) {
  RUN_TEST(test_solves_builtin_levels);
  RUN_TEST(test_builtin_pars);
  RUN_TEST(test_solves_from_midgame);
  RUN_TEST(test_already_solved);
  RUN_TEST(test_unsolvable);
  RUN_TEST(test_node_limit);
  RUN_TEST(test_job);
  RUN_TEST(test_job_fewest_pushes);
  RUN_TEST(test_job_cancel);
  RUN_TEST(test_run_in_slices);
  RUN_TEST(test_run_edge_cases);
  RUN_TEST(test_mechanics);
  RUN_TEST(test_gadgets_no_false_deadlocks);

  return TEST_REPORT();
}
