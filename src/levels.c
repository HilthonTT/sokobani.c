#include "levels.h"

#include "game.h"

#include <ctype.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const LEVELS[] = {
    "#######\n"
    "#     #\n"
    "# @$  #\n"
    "#   . #\n"
    "#######\n",

    "  ######\n"
    "  #    #\n"
    "### $$ #\n"
    "#  .#. #\n"
    "# @    #\n"
    "########\n",

    "#######\n"
    "#.  # #\n"
    "# $   #\n"
    "#  #$ #\n"
    "##@  .#\n"
    " ######\n",

    "########\n"
    "#  .   #\n"
    "# #$## #\n"
    "# $@ . #\n"
    "## #$# #\n"
    " #  .  #\n"
    " #######\n",

    "######\n"
    "#.   #\n"
    "#  # #\n"
    "# $$ #\n"
    "#. @ #\n"
    "######\n",

    " ######\n"
    "##    #\n"
    "#  #$ ##\n"
    "# $  . #\n"
    "#.#@ $ #\n"
    "#   .  #\n"
    "########\n",

    " #######\n"
    " #  .  #\n"
    "## $#$ ##\n"
    "#. @   .#\n"
    "## $#$ ##\n"
    " #  .  #\n"
    " #######\n",

    "#######\n"
    "#. .  #\n"
    "# $#$ #\n"
    "#  @  #\n"
    "# $#$ #\n"
    "#. .  #\n"
    "#######\n",

    "#########\n"
    "#   #   #\n"
    "# $ . $ #\n"
    "## .@. ##\n"
    "# $ . $ #\n"
    "#   #   #\n"
    "#########\n",

    /* 10: 3 boxes, 12 pushes */
    " ######\n"
    " #@   #\n"
    "## ##$##\n"
    "#   .  #\n"
    "# #  # #\n"
    "#  .$$.#\n"
    "###  ###\n"
    "  ####\n",

    /* 11: 3 boxes, 14 pushes */
    "  #####\n"
    "###   #\n"
    "#@$$# ##\n"
    "# #  * #\n"
    "#  .#  #\n"
    "##   . #\n"
    " #  ####\n"
    " ####\n",

    /* 12: 4 boxes, 17 pushes */
    "#########\n"
    "#   #   #\n"
    "# .$ $. #\n"
    "## # #$##\n"
    "#  .$+  #\n"
    "#   #   #\n"
    "#########\n",

    /* 13: 4 boxes, 18 pushes */
    "#######\n"
    "#     ###\n"
    "# #.#$$@#\n"
    "#  .  # #\n"
    "### #.$ #\n"
    "  # $. ##\n"
    "  #   #\n"
    "  #####\n",

    /* 14: 4 boxes, 22 pushes */
    "   #####\n"
    "####@  #\n"
    "#  .$#$##\n"
    "# #.  $ #\n"
    "# $.# # #\n"
    "##  .   #\n"
    " ###  ###\n"
    "   ####\n",

    /* 15: 4 boxes, 22 pushes */
    "##########\n"
    "#    #   #\n"
    "#  .$  . #\n"
    "### ##$# #\n"
    "#@$.   . #\n"
    "#  #  $###\n"
    "#####  #\n"
    "    ####\n",

    /* 16: 5 boxes, 18 pushes */
    " #######\n"
    " #     ##\n"
    "## #*#  #\n"
    "#  . .  #\n"
    "#  #*#$##\n"
    "##$$.   #\n"
    " #@ #   #\n"
    " ########\n",

    /* 17: 5 boxes, 20 pushes */
    "  #######\n"
    "###  #  #\n"
    "#@$ . $ #\n"
    "# #.##. #\n"
    "# $*  . #\n"
    "##$ ##  #\n"
    " #      #\n"
    " ########\n",

    /* 18: 5 boxes, 19 pushes */
    "############\n"
    "#    #     #\n"
    "# ##  $# # #\n"
    "#  ..#..$  #\n"
    "## # $ . ###\n"
    "#@$  #  $#\n"
    "#  ###   #\n"
    "##########\n",

    /* 19: 5 boxes, 21 pushes */
    "#########\n"
    "#   #   ###\n"
    "# #   #$$@#\n"
    "#  .#.$ # #\n"
    "##.  . .$ #\n"
    " #  ##$ ###\n"
    " #      #\n"
    " ########\n",

    /* 20: 5 boxes, 22 pushes */
    "    #####\n"
    "    #   #\n"
    "#####*# ##\n"
    "#@$ . .  #\n"
    "# #$## # #\n"
    "# $.$.   #\n"
    "### #  ###\n"
    "  #    #\n"
    "  ######\n",

    /* 21: 5 boxes, 26 pushes */
    "  ########\n"
    "  #   #@ #\n"
    "### # $$ #\n"
    "#  ..#.  #\n"
    "#   .$$# #\n"
    "# # #. $ #\n"
    "#     ####\n"
    "#######\n",

    /* 22: 5 boxes, 28 pushes */
    "###########\n"
    "#@   #    #\n"
    "#  #$. $# #\n"
    "## *   .$ #\n"
    " #  ## ####\n"
    " # *  .  #\n"
    " ####    #\n"
    "    ######\n",

    /* 23: 6 boxes, 18 pushes */
    "#############\n"
    "#@  #   #   #\n"
    "# #$$$# $$# #\n"
    "# $.. # ..  #\n"
    "### #   # ###\n"
    "  #  . .  #\n"
    "  ## # # ##\n"
    "   #     #\n"
    "   #######\n",

    /* 24: 7 boxes, 23 pushes */
    "     ####\n"
    "     #  #\n"
    "######  ######\n"
    "#@$  . .     #\n"
    "# ##$#  #$## #\n"
    "# $ .. $.. $ #\n"
    "######$ ######\n"
    "     # .#\n"
    "     #  #\n"
    "     ####\n",

    /* 25: 7 boxes, 25 pushes */
    " ############\n"
    " #    #     #\n"
    " #$## #$### #\n"
    "## #. .$ #  #\n"
    "#   .#*#  # #\n"
    "# #  . .    #\n"
    "#  ## # ## ##\n"
    "## $   .  $@#\n"
    " # ##  # $# #\n"
    " #      #   #\n"
    " ############\n",

    /* 26: 6 boxes, 26 pushes */
    "   ##########\n"
    "####   #    #\n"
    "#    #$#$## #\n"
    "# ##.$ .  $ #\n"
    "#  . ## .## #\n"
    "##$# .   .  #\n"
    " #  $###  # #\n"
    " ###@   #   #\n"
    "   ##########\n",

    /* 27: 7 boxes, 27 pushes */
    "   #########\n"
    "   #   #   #\n"
    "####$# * # #\n"
    "#@$  ..#.  #\n"
    "# ##$# . ###\n"
    "# $  ..    #\n"
    "###$$##  # #\n"
    "  #        #\n"
    "  ##########\n",

    /* 28: 6 boxes, 33 pushes */
    " ###########\n"
    " #   #@    #\n"
    " #$# $$### #\n"
    "##  .#.  $ #\n"
    "# $..  .# ##\n"
    "# #  ##. $#\n"
    "#    #    #\n"
    "###########\n",

    /* 29: 7 boxes, 36 pushes */
    "  ###########\n"
    "  #    #    #\n"
    "### ##   #$##\n"
    "#  .$ ##. $@#\n"
    "# #. . $. # #\n"
    "#   ## ##.$ #\n"
    "##  # $ $.###\n"
    " #     ##  #\n"
    " ###########\n",

    /* 30: 6 boxes, 47 pushes */
    "  ######\n"
    "  #    ####\n"
    "### ##    #\n"
    "#  .  .##$#\n"
    "# #..#    #\n"
    "#    # ## ##\n"
    "##.  .  $$@#\n"
    " ##  ####  #\n"
    "  # $ $ #$ #\n"
    "  #  #     #\n"
    "  ##########\n",

    /* Gadgets 1: Thin Ice, 3 pushes */
    " ########\n"
    " #  .   #\n"
    "##=====##\n"
    "#@ $  $ #\n"
    "##=====##\n"
    " #    . #\n"
    " ########\n",

    /* Gadgets 2: Skid Row, 10 pushes */
    "#########\n"
    "#  ==== #\n"
    "#@$ $ $ #\n"
    "#  ==== #\n"
    "#...  o #\n"
    "#########\n",

    /* Gadgets 3: Glacier, 7 pushes */
    "##########\n"
    "#@ $  =..#\n"
    "#  ====  #\n"
    "# $=  =  #\n"
    "#  ====  #\n"
    "#o       #\n"
    "##########\n",

    /* Gadgets 4: Ice Cross, 9 pushes */
    "#######\n"
    "#. = .#\n"
    "# =$= #\n"
    "#=$@$=#\n"
    "# =$= #\n"
    "#. = .#\n"
    "#######\n",

    /* Gadgets 5: Wet Feet, 3 pushes */
    "#######\n"
    "#@$ ~.#\n"
    "#  $  #\n"
    "#    o#\n"
    "#######\n",

    /* Gadgets 6: Moat, 12 pushes */
    "########\n"
    "#o . . #\n"
    "#~~~~~~#\n"
    "#      #\n"
    "# $$$$ #\n"
    "#@     #\n"
    "########\n",

    /* Gadgets 7: Toll Bridge, 23 pushes */
    "############\n"
    "#     #    #\n"
    "#  $  ~~ ..#\n"
    "# $$$ #  o #\n"
    "#@    #    #\n"
    "############\n",

    /* Gadgets 8: Pressure, 5 pushes */
    "#########\n"
    "#@ $ ^  #\n"
    "###|#####\n"
    "#o  $  .#\n"
    "#########\n",

    /* Gadgets 9: Two Keys, 8 pushes */
    "###########\n"
    "#^  #    o#\n"
    "#   |  $ .#\n"
    "# $$#     #\n"
    "#@ ^#  $ .#\n"
    "###########\n",

    /* Gadgets 10: Gatekeeper, 15 pushes */
    "##########\n"
    "#    #  o#\n"
    "# $  |  .#\n"
    "#@ $ #   #\n"
    "# ^$ #  .#\n"
    "##########\n",

    /* Gadgets 11: Red and Blue, 10 pushes */
    "########\n"
    "#      #\n"
    "# R  b #\n"
    "#@     #\n"
    "# B  r #\n"
    "#     o#\n"
    "########\n",

    /* Gadgets 12: Color Swap, 16 pushes */
    "#########\n"
    "#r     b#\n"
    "#       #\n"
    "#  R B  #\n"
    "#@  o   #\n"
    "#  B R  #\n"
    "#       #\n"
    "#b     r#\n"
    "#########\n",

    /* Gadgets 13: Pull Back, 4 pushes */
    "#######\n"
    "#$   .#\n"
    "#  @ o#\n"
    "#.   $#\n"
    "#######\n"
    "Pulls: 2\n",

    /* Gadgets 14: Corner Office, 8 pushes */
    "########\n"
    "#$    .#\n"
    "# #  # #\n"
    "#   @  #\n"
    "# # o# #\n"
    "#.    $#\n"
    "########\n"
    "Pulls: 2\n",

    /* Gadgets 15: Workshop, 20 pushes */
    "###########\n"
    "#@   #  r #\n"
    "# R  |   o#\n"
    "#  $ # == #\n"
    "#^  B#  ~ #\n"
    "#    # $ b#\n"
    "###########\n",

    /* Steelworks 1: Dead Weight, 5 pushes */
    "#######\n"
    "#@S   #\n"
    "#### ##\n"
    "#. $  #\n"
    "#######\n",

    /* Steelworks 2: Anchor, 4 pushes */
    "########\n"
    "###.####\n"
    "### ####\n"
    "#@$====#\n"
    "#   S  #\n"
    "#      #\n"
    "########\n",

    /* Steelworks 3: Paperweight, 10 pushes */
    "##########\n"
    "#  S   ^ #\n"
    "#@ #######\n"
    "# $  |  .#\n"
    "##########\n",

    /* Steelworks 4: Ballast, 8 pushes */
    "#########\n"
    "#    ~  #\n"
    "#    ~  #\n"
    "#@S $~ .#\n"
    "#    ~  #\n"
    "#    ~  #\n"
    "#########\n",

    /* Steelworks 5: Bumpers, 9 pushes */
    "############\n"
    "####.###.###\n"
    "#  $=======#\n"
    "#@ $ S     #\n"
    "#          #\n"
    "############\n",

    /* Steelworks 6: Dead Lift, 9 pushes */
    "Pulls: 1\n"
    "#########\n"
    "#   #   #\n"
    "#   S   #\n"
    "# ## ## #\n"
    "#$@     .#\n"
    "##########\n",

    /* Steelworks 7: Iron Curtain, 12 pushes */
    "##########\n"
    "#   S   .#\n"
    "#@$ S  . #\n"
    "#   S$   #\n"
    "#        #\n"
    "##########\n",

    /* Steelworks 8: Sinker, 16 pushes */
    "###########\n"
    "#     ~   #\n"
    "#@ $  ~ . #\n"
    "#  $S ~ . #\n"
    "#     ~   #\n"
    "###########\n",

    /* Steelworks 9: Foundry, 13 pushes */
    "#############\n"
    "#@    #.   .#\n"
    "# ^ $ |=====#\n"
    "# S$  #  S  #\n"
    "#     #     #\n"
    "#############\n",

    /* Steelworks 10: Sorting Yard, 24 pushes */
    "###########\n"
    "#@  #  r  #\n"
    "# R S ~~  #\n"
    "#  BS ~~ b#\n"
    "#   #     #\n"
    "###########\n",
};

enum {
  BUILTIN_COUNT = sizeof(LEVELS) / sizeof(LEVELS[0]),
  CLASSIC_COUNT = 30,
  GADGETS_COUNT = 15,
  STEEL_COUNT = BUILTIN_COUNT - CLASSIC_COUNT - GADGETS_COUNT,
  /* Levels after the classic ones, which alone have titles and tips. */
  NAMED_COUNT = GADGETS_COUNT + STEEL_COUNT,
};

/* Names for the Gadgets and Steelworks levels, which the classic ones do
   without. */
static const char *const TITLES[] = {
    /* Gadgets */
    "Thin Ice",
    "Skid Row",
    "Glacier",
    "Ice Cross",
    "Wet Feet",
    "Moat",
    "Toll Bridge",
    "Pressure",
    "Two Keys",
    "Gatekeeper",
    "Red and Blue",
    "Color Swap",
    "Pull Back",
    "Corner Office",
    "Workshop",
    /* Steelworks */
    "Dead Weight",
    "Anchor",
    "Paperweight",
    "Ballast",
    "Bumpers",
    "Dead Lift",
    "Iron Curtain",
    "Sinker",
    "Foundry",
    "Sorting Yard",
};

_Static_assert(sizeof(TITLES) / sizeof(TITLES[0]) == NAMED_COUNT,
               "every Gadgets and Steelworks level needs a title");

/* What a level that brings in a new mechanic teaches, shown when it
   starts. */
static const char *const TIPS[] = {
    "Ice: a pushed box slides until something stops it",
    NULL,
    NULL,
    NULL,
    "Water: a box pushed in sinks and leaves floor you can cross",
    NULL,
    NULL,
    "Plates: doors open while every plate holds a box",
    NULL,
    NULL,
    "Colors: each box only counts on a goal of its own color",
    NULL,
    "Pulls: hold Shift (or LT, or turn on Pull) and step away from a box",
    NULL,
    NULL,
    /* Steelworks */
    "Steel crates fill no goal: push them out of the way",
    "Steel is too heavy to slide on ice: park it to stop a box",
    "A steel crate holds a plate down as well as any box",
    "Steel sinks into water too, and spares a box the trip",
    NULL,
    "Steel is too heavy to pull, so think before you push it",
    NULL,
    NULL,
    NULL,
    NULL,
};

_Static_assert(sizeof(TIPS) / sizeof(TIPS[0]) == NAMED_COUNT,
               "every Gadgets and Steelworks level needs a tip entry");

/* The fewest pushes that solve each built-in level, found by an exhaustive
   search. test_solver checks them against the solver. */
static const int PARS[] = {
    2,
    3,
    4,
    5,
    6,
    6,
    10,
    8,
    8,
    12,
    14,
    17,
    18,
    22,
    22,
    18,
    20,
    19,
    21,
    22,
    26,
    28,
    18,
    23,
    25,
    26,
    27,
    33,
    36,
    47,
    /* Gadgets */
    3,
    10,
    7,
    9,
    3,
    12,
    23,
    5,
    8,
    15,
    10,
    16,
    4,
    8,
    20,
    /* Steelworks */
    5,
    4,
    10,
    8,
    9,
    9,
    12,
    16,
    13,
    24,
};

_Static_assert(sizeof(PARS) / sizeof(PARS[0]) == BUILTIN_COUNT,
               "every built-in level needs a par");

enum { BOARD_BUF = (GAME_MAX_WIDTH + 1) * GAME_MAX_HEIGHT + 1 };

typedef struct {
  char *board;
  char *title;
  int pack;
} Imported;

typedef struct {
  char name[LEVELS_NAME_MAX];
  int first;
  int count;
} Pack;

static Imported imported[LEVELS_MAX];
static int imported_count = 0;
static Pack packs[LEVELS_PACK_MAX] = {
    {"Classic", 0, CLASSIC_COUNT},
    {"Gadgets", CLASSIC_COUNT, GADGETS_COUNT},
    {"Steelworks", CLASSIC_COUNT + GADGETS_COUNT, STEEL_COUNT}};
static int pack_count = LEVELS_BUILTIN_PACKS;

int levels_count(void) {
  return BUILTIN_COUNT + imported_count;
}

int levels_builtin_count(void) {
  return BUILTIN_COUNT;
}

const char *levels_get(int index) {
  if (index < 0 || index >= levels_count()) {
    return NULL;
  }

  if (index < BUILTIN_COUNT) {
    return LEVELS[index];
  }

  return imported[index - BUILTIN_COUNT].board;
}

int levels_par(int index) {
  return index >= 0 && index < BUILTIN_COUNT ? PARS[index] : 0;
}

const char *levels_title(int index) {
  if (index >= CLASSIC_COUNT && index < BUILTIN_COUNT) {
    return TITLES[index - CLASSIC_COUNT];
  }

  if (index < BUILTIN_COUNT || index >= levels_count()) {
    return NULL;
  }

  return imported[index - BUILTIN_COUNT].title;
}

const char *levels_tip(int index) {
  return index >= CLASSIC_COUNT && index < BUILTIN_COUNT
             ? TIPS[index - CLASSIC_COUNT]
             : NULL;
}

int levels_pack(int index) {
  if (index < BUILTIN_COUNT) {
    return index < CLASSIC_COUNT                   ? 0
           : index < CLASSIC_COUNT + GADGETS_COUNT ? 1
                                                   : 2;
  }

  if (index >= levels_count()) {
    return 0;
  }

  return imported[index - BUILTIN_COUNT].pack;
}

int levels_pack_count(void) {
  return pack_count;
}

const char *levels_pack_name(int pack) {
  return pack >= 0 && pack < pack_count ? packs[pack].name : NULL;
}

int levels_pack_first(int pack) {
  return pack >= 0 && pack < pack_count ? packs[pack].first : 0;
}

int levels_pack_size(int pack) {
  return pack >= 0 && pack < pack_count ? packs[pack].count : 0;
}

static bool is_board_line(const char *line, size_t len) {
  bool wall = false;
  for (size_t i = 0; i < len; i++) {
    if (strchr("#@+$*.-_ RBGSrbg=~^|o", line[i]) == NULL) {
      return false;
    }

    wall = wall || line[i] == '#';
  }

  return wall;
}

static int find(const char *level) {
  for (int i = 0; i < levels_count(); i++) {
    if (strcmp(levels_get(i), level) == 0) {
      return i;
    }
  }

  return -1;
}

static char *copy_string(const char *text, size_t len) {
  char *copy = malloc(len + 1);
  if (copy != NULL) {
    memcpy(copy, text, len);
    copy[len] = '\0';
  }

  return copy;
}

/* The pack that new levels named name go into: the last pack if it has that
   name, so importing a file again extends it, otherwise a new one. Returns
   -1 if there is no room for another pack. */
static int open_pack(const char *name) {
  Pack *last = &packs[pack_count - 1];
  if (pack_count > LEVELS_BUILTIN_PACKS && strcmp(last->name, name) == 0 &&
      last->first + last->count == levels_count()) {
    return pack_count - 1;
  }

  if (pack_count >= LEVELS_PACK_MAX) {
    return -1;
  }

  Pack *pack = &packs[pack_count];
  snprintf(pack->name, sizeof(pack->name), "%s", name);
  pack->first = levels_count();
  pack->count = 0;

  return pack_count++;
}

typedef struct {
  const char *pack_name;
  bool dry;
  int pack;
  int first;
  int added;
} ImportState;

/* Validates the board in buf and appends it unless it is already in the
   list. */
static void add_level(ImportState *state, const char *buf, const char *title,
                      size_t title_len) {
  static Game game;
  if (!game_load(&game, buf, NULL)) {
    return;
  }

  if (state->dry) {
    state->added++;
    return;
  }

  int existing = find(buf);
  if (existing >= 0) {
    if (state->first < 0) {
      state->first = existing;
    }

    return;
  }

  if (levels_count() >= LEVELS_MAX) {
    return;
  }

  if (state->pack < 0) {
    state->pack = open_pack(state->pack_name);
    if (state->pack < 0) {
      return;
    }
  }

  Imported *level = &imported[imported_count];
  level->board = copy_string(buf, strlen(buf));
  level->title = title_len > 0 ? copy_string(title, title_len) : NULL;

  if (level->board == NULL) {
    free(level->title);
    return;
  }

  level->pack = state->pack;
  if (state->first < 0) {
    state->first = levels_count();
  }

  imported_count++;
  packs[state->pack].count++;
  state->added++;
}

static bool starts_with(const char *line, size_t len, const char *prefix) {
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

/* The title a text line gives, from "Title: name", or from "; name" if
   comments is set. Writes its start and returns its length, 0 if the line is
   not a title. */
static size_t title_of(const char *line, size_t len, bool comments,
                       const char **start) {
  size_t skip = 0;
  if (starts_with(line, len, "title:")) {
    skip = 6;
  } else if (comments && len > 0 && line[0] == ';') {
    skip = 1;
  } else {
    return 0;
  }

  while (skip < len && line[skip] == ' ') {
    skip++;
  }

  size_t n = len - skip;
  if (n >= LEVELS_NAME_MAX) {
    n = LEVELS_NAME_MAX - 1;
    /* Cut before a UTF-8 character, not part way through one. */
    while (n > 0 && ((unsigned char)line[skip + n] & 0xC0) == 0x80) {
      n--;
    }
  }

  *start = line + skip;
  return n;
}

/* XSB files put a level's "Title:" line either before or after its board.
   Titles follow boards if the first one comes after the first board. */
static bool titles_follow(const char *text) {
  bool board = false;
  const char *line = text;

  for (;;) {
    size_t len = strcspn(line, "\r\n");
    if (starts_with(line, len, "title:")) {
      return board;
    }

    board = board || is_board_line(line, len);
    if (line[len] == '\0') {
      return false;
    }

    line += len + 1;
  }
}

static int import_text(const char *text, ImportState *state);

int levels_import(const char *text, const char *pack_name, int *first) {
  ImportState state = {pack_name != NULL ? pack_name : "Imported", false, -1,
                       -1, 0};
  int added = import_text(text, &state);

  *first = state.first;
  return added;
}

int levels_count_text(const char *text) {
  ImportState state = {"", true, -1, -1, 0};

  return import_text(text, &state);
}

/* Appends a line and its newline to the board in buf. Returns false if it
   does not fit. */
static bool append_line(char *buf, size_t *len, const char *line,
                        size_t line_len) {
  if (line_len + 2 > BOARD_BUF - *len) {
    return false;
  }

  memcpy(buf + *len, line, line_len);
  *len += line_len;
  buf[(*len)++] = '\n';
  buf[*len] = '\0';

  return true;
}

/* Adds the board in buf, with the "Pulls:" line that came before it if it
   has none of its own, and forgets that line. */
static void finish_board(ImportState *state, char *buf, size_t len,
                         const char **pulls, size_t *pulls_len,
                         const char *title, size_t title_len) {
  if (*pulls != NULL && strstr(buf, "Pulls:") == NULL) {
    append_line(buf, &len, *pulls, *pulls_len);
  }

  *pulls = NULL;
  *pulls_len = 0;
  add_level(state, buf, title, title_len);
}

static int import_text(const char *text, ImportState *state) {
  char buf[BOARD_BUF];
  /* A "Pulls:" line seen before any board, for the next one. */
  const char *pulls = NULL;
  size_t pulls_len = 0;
  size_t len = 0;
  bool overflow = false;
  const char *title = NULL;
  size_t title_len = 0;

  if (text == NULL) {
    return 0;
  }

  bool follow = titles_follow(text);
  /* With titles after the boards, the finished board waits in buf until the
     next board starts or the text ends. */
  bool waiting = false;
  const char *line = text;

  for (;;) {
    size_t line_len = strcspn(line, "\n");
    size_t trimmed = line_len;

    while (trimmed > 0 &&
           (line[trimmed - 1] == '\r' || line[trimmed - 1] == ' ')) {
      trimmed--;
    }

    bool board = len > 0 && !overflow;
    if (board && !waiting && starts_with(line, trimmed, "floor:")) {
      /* The floor grid under the board, which goes on in the next lines. */
      overflow = !append_line(buf, &len, "Floor:", 6);
    } else if (starts_with(line, trimmed, "pulls:")) {
      if (board) {
        overflow = !append_line(buf, &len, line, trimmed);
      } else {
        pulls = line;
        pulls_len = trimmed;
      }
    } else if (is_board_line(line, trimmed)) {
      if (waiting) {
        finish_board(state, buf, len, &pulls, &pulls_len, title, title_len);
        waiting = false;
        len = 0;
        title_len = 0;
      }

      /* Room for the line, its newline and the final terminator. */
      if (trimmed + 2 > sizeof(buf) - len) {
        overflow = true;
      } else {
        memcpy(buf + len, line, trimmed);
        len += trimmed;
        buf[len++] = '\n';
      }
    } else {
      /* A board can overflow on its first line, before anything is in buf,
         and that must still end it here. */
      if ((len > 0 || overflow) && !waiting) {
        buf[len] = '\0';
        if (overflow) {
          len = 0;
          title_len = 0;
        } else if (follow) {
          waiting = true;
          title_len = 0;
        } else {
          finish_board(state, buf, len, &pulls, &pulls_len, title, title_len);
          len = 0;
          title_len = 0;
        }

        overflow = false;
      }

      const char *start = NULL;
      size_t n = title_of(line, trimmed, !follow, &start);

      if (n > 0 && (title_len == 0 || !follow)) {
        title = start;
        title_len = n;
      }
    }

    if (line[line_len] == '\0') {
      break;
    }

    line += line_len + 1;
  }

  if (len > 0 && !overflow) {
    buf[len] = '\0';
    finish_board(state, buf, len, &pulls, &pulls_len, title, title_len);
  }

  return state->added;
}

void levels_free(void) {
  for (int i = 0; i < imported_count; i++) {
    free(imported[i].board);
    free(imported[i].title);
  }

  imported_count = 0;
  pack_count = LEVELS_BUILTIN_PACKS;
}
