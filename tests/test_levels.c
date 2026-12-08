#include "levels.h"
#include "test.h"

#include <string.h>

static void test_import(void) {
  int builtin = levels_count();
  int first = -1;
  const char *text = "; Pack title\r\n"
                     "Title: one\r\n"
                     "#####\r\n"
                     "#@$.#\r\n"
                     "#####\r\n"
                     "\r\n"
                     "Title: two\n"
                     "######   \n"
                     "#@ $.#\n"
                     "######\n"
                     "Comment: not a board line\n"
                     "######\n"
                     "#@  ##\n"
                     "######\n";
  EXPECT_EQ(levels_count_text(text), 2);
  EXPECT_EQ(levels_count_text(NULL), 0);
  EXPECT_EQ(levels_count(), builtin);
  EXPECT_EQ(levels_import(text, "pack", &first), 2);
  EXPECT_EQ(first, builtin);
  EXPECT_EQ(levels_count(), builtin + 2);
  EXPECT(strcmp(levels_get(builtin), "#####\n#@$.#\n#####\n") == 0);
  EXPECT(strcmp(levels_get(builtin + 1), "######\n#@ $.#\n######\n") == 0);
  EXPECT(strcmp(levels_title(builtin), "one") == 0);
  EXPECT(strcmp(levels_title(builtin + 1), "two") == 0);
  EXPECT(levels_title(0) == NULL);
}

static void test_import_skips_duplicates(void) {
  int count = levels_count();
  int first = -1;
  EXPECT_EQ(levels_import("#####\n#@$.#\n#####", "pack", &first), 0);
  EXPECT_EQ(first, levels_builtin_count());
  EXPECT_EQ(levels_import(levels_get(0), "pack", &first), 0);
  EXPECT_EQ(first, 0);
  EXPECT_EQ(levels_import("", "pack", &first), 0);
  EXPECT_EQ(first, -1);
  EXPECT_EQ(levels_import(NULL, "pack", &first), 0);
  EXPECT_EQ(first, -1);
  EXPECT_EQ(levels_count(), count);
}

static void test_titles_after_boards(void) {
  int first = -1;
  const char *text = "; 1\n"
                     "#######\n"
                     "#@ $ .#\n"
                     "#######\n"
                     "Title: Corridor\n"
                     "Author: someone\n"
                     "\n"
                     "; 2\n"
                     "######\n"
                     "#. $@#\n"
                     "######\n";
  EXPECT_EQ(levels_import(text, "after", &first), 2);
  EXPECT(strcmp(levels_title(first), "Corridor") == 0);
  EXPECT(levels_title(first + 1) == NULL);
}

static void test_comment_titles(void) {
  int first = -1;
  EXPECT_EQ(levels_import("; Tiny\n#######\n#@$ . #\n#######\n", "c", &first),
            1);
  EXPECT(strcmp(levels_title(first), "Tiny") == 0);
}

static void test_long_utf8_title(void) {
  /* 30 two-byte characters: the cut at LEVELS_NAME_MAX - 1 bytes falls
     inside one, which must be dropped whole. */
#define E5 "\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9"
  const char *text = "Title: " E5 E5 E5 E5 E5 E5 "\n"
                     "##########\n"
                     "#@ $   .##\n"
                     "##########\n";
#undef E5
  int first = -1;
  EXPECT_EQ(levels_import(text, "utf8", &first), 1);
  const char *title = levels_title(first);
  EXPECT(title != NULL);
  if (title == NULL) {
    return;
  }

  size_t len = strlen(title);
  EXPECT_EQ(len, LEVELS_NAME_MAX - 2);
  /* Ends on the last byte of a whole character. */
  unsigned char last = (unsigned char)title[len - 1];
  EXPECT_EQ(last, 0xA9);
}

static void test_packs(void) {
  levels_free();
  int builtin = levels_builtin_count();
  int first = -1;
  EXPECT_EQ(levels_pack_count(), LEVELS_BUILTIN_PACKS);
  EXPECT_EQ(levels_pack_size(0) + levels_pack_size(1) + levels_pack_size(2),
            builtin);
  EXPECT_EQ(levels_pack(0), 0);
  EXPECT_EQ(levels_pack(levels_pack_first(1)), 1);
  EXPECT_EQ(levels_pack(levels_pack_first(2) - 1), 1);
  EXPECT_EQ(levels_pack(levels_pack_first(2)), 2);
  EXPECT_EQ(levels_pack(builtin - 1), 2);
  EXPECT(strcmp(levels_pack_name(1), "Gadgets") == 0);
  EXPECT(strcmp(levels_pack_name(2), "Steelworks") == 0);
  EXPECT(levels_title(0) == NULL);
  EXPECT(levels_title(levels_pack_first(1)) != NULL);
  EXPECT(levels_title(builtin - 1) != NULL);
  EXPECT(levels_tip(levels_pack_first(1)) != NULL);
  EXPECT(levels_tip(levels_pack_first(2)) != NULL);
  EXPECT(levels_tip(0) == NULL);

  EXPECT_EQ(levels_import("#####\n#@$.#\n#####\n", "a", &first), 1);
  EXPECT_EQ(levels_import("######\n#@$ .#\n######\n", "a", &first), 1);
  EXPECT_EQ(levels_pack_count(), 4);
  EXPECT(strcmp(levels_pack_name(3), "a") == 0);
  EXPECT_EQ(levels_pack_first(3), builtin);
  EXPECT_EQ(levels_pack_size(3), 2);

  EXPECT_EQ(levels_import("#######\n#@$  .#\n#######\n", "b", &first), 1);
  EXPECT_EQ(levels_pack_count(), 5);
  EXPECT_EQ(levels_pack(first), 4);
  EXPECT_EQ(levels_pack_first(4), builtin + 2);
  EXPECT(levels_pack_name(5) == NULL);

  /* Steel crates are part of a board. */
  EXPECT_EQ(levels_import("######\n#@S$.#\n#    #\n######\n", "c", &first), 1);
}

static void test_overlong_line(void) {
  /* A board whose first line overflows is skipped, but the next one is
     still read. */
  static char text[8192];
  memset(text, '#', 5000);
  static const char board[] = "\n\n#####\n#@$.#\n#####\n";
  memcpy(text + 5000, board, sizeof board);
  EXPECT_EQ(levels_count_text(text), 1);
}

static void test_import_mechanics(void) {
  int first = -1;
  const char *text = "Title: Pulled\n"
                     "Pulls: 2\n"
                     "######\n"
                     "#$@ .#\n"
                     "#    #\n"
                     "######\n"
                     "\n"
                     "Title: Layered\n"
                     "#######\n"
                     "#@R ~r#\n"
                     "# ^ |o#\n"
                     "#######\n"
                     "Floor:\n"
                     "#######\n"
                     "#  =  #\n"
                     "#######\n"
                     "Pulls: 1\n";
  EXPECT_EQ(levels_import(text, "mechanics", &first), 2);
  EXPECT(strcmp(levels_get(first),
                "######\n#$@ .#\n#    #\n######\nPulls: 2\n") == 0);
  EXPECT(strcmp(levels_get(first + 1),
                "#######\n#@R ~r#\n# ^ |o#\n#######\nFloor:\n#######\n"
                "#  =  #\n#######\nPulls: 1\n") == 0);
  EXPECT(strcmp(levels_title(first + 1), "Layered") == 0);
}

int main(void) {
  RUN_TEST(test_import);
  RUN_TEST(test_import_skips_duplicates);
  RUN_TEST(test_titles_after_boards);
  RUN_TEST(test_comment_titles);
  RUN_TEST(test_long_utf8_title);
  RUN_TEST(test_packs);
  RUN_TEST(test_overlong_line);
  RUN_TEST(test_import_mechanics);
  levels_free();

  return TEST_REPORT();
}
