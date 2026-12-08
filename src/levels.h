#ifndef SOKOBANI_LEVELS_H
#define SOKOBANI_LEVELS_H

enum {
  LEVELS_MAX = 1024,
  LEVELS_PACK_MAX = 32,
  LEVELS_NAME_MAX = 48,
  /* Classic, Gadgets and Steelworks. */
  LEVELS_BUILTIN_PACKS = 3,
};

/* Levels are grouped into packs of consecutive levels. Packs 0 to 2 hold
   the built-in levels: the classic ones, those using ice, water, plates,
   colors and pulls, and those adding steel crates. Every import adds to a
   pack named after its source. */

int levels_count(void);

int levels_builtin_count(void);

const char *levels_get(int index);

/* The fewest pushes that solve a built-in level, or 0 for an imported one,
   whose par the solver has to work out. */
int levels_par(int index);

/* The level's title from its XSB file, or NULL if it has none. */
const char *levels_title(int index);

/* A line explaining what a built-in level introduces, or NULL. */
const char *levels_tip(int index);

int levels_pack(int index);

int levels_pack_count(void);

const char *levels_pack_name(int pack);

int levels_pack_first(int pack);

int levels_pack_size(int pack);

/* Adds every valid level found in XSB text to the pack named pack_name.
   Lines that are not part of a board (titles, comments, metadata) separate
   levels, and "Title:" or ";" lines name them. Levels already in the list
   are skipped. Returns the number of levels added and sets *first to the
   index of the first valid level in text, whether new or already loaded, or
   -1 if there is none. */
int levels_import(const char *text, const char *pack_name, int *first);

/* The number of valid levels in XSB text, without adding them. */
int levels_count_text(const char *text);

void levels_free(void);

#endif
