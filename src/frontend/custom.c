#include "menus.h"

#include "launch.h"
#include "textfile.h"
#include "ui.h"
#include "web.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { FILES_PAGE = 5 };

static void scan_folder(App *app, const char *folder) {
  if (!DirectoryExists(folder)) {
    return;
  }

  FilePathList list = LoadDirectoryFilesEx(folder, ".xsb;.sok;.txt", false);
  for (unsigned int i = 0; i < list.count && app->file_count < PACK_FILES_MAX;
       i++) {
    char *text = textfile_read(list.paths[i], TEXTFILE_MAX, true);
    if (text == NULL) {
      continue;
    }

    int levels = levels_count_text(text);
    free(text);

    if (levels == 0) {
      continue;
    }

    PackFile *file = &app->files[app->file_count++];
    snprintf(file->path, sizeof(file->path), "%s", list.paths[i]);
    snprintf(file->name, sizeof(file->name), "%s",
             GetFileNameWithoutExt(list.paths[i]));
    file->levels = levels;
  }

  UnloadDirectoryFiles(list);
}

static int compare_files(const void *a, const void *b) {
  return strcmp(((const PackFile *)a)->name, ((const PackFile *)b)->name);
}

void custom_scan(App *app) {
  app->file_count = 0;
  app->file_page = 0;
  app_data_path(app->folder, sizeof(app->folder), "levels");
  scan_folder(app, "levels");

  if (strcmp(app->folder, "levels") != 0) {
    scan_folder(app, app->folder);
  }

  qsort(app->files, (size_t)app->file_count, sizeof(app->files[0]),
        compare_files);
}

static int loaded_pack(const char *name) {
  for (int i = LEVELS_BUILTIN_PACKS; i < levels_pack_count(); i++) {
    if (strcmp(levels_pack_name(i), name) == 0) {
      return i;
    }
  }

  return -1;
}

static void open_file(App *app, const PackFile *file) {
  char *text = textfile_read(file->path, TEXTFILE_MAX, true);
  if (text == NULL) {
    ui_play(SFX_ERROR);
    app_message(app, "Could not read that file");
    return;
  }

  int first = -1;
  int added = levels_import(text, file->name, &first);
  free(text);

  if (first < 0) {
    ui_play(SFX_ERROR);
    app_message(app, "No levels found in that file");
    return;
  }

  app->pack = levels_pack(first);
  app->page = 0;
  app_show(app, SCREEN_LEVELS);

  if (added > 0) {
    app_message(app, TextFormat("Loaded %d level%s from %s", added,
                                added == 1 ? "" : "s", file->name));
  }
}

static void draw_file_row(Rectangle r, const PackFile *file, bool focused,
                          bool *hit) {
  int pack = loaded_pack(file->name);
  UiButton b = {.label = "", .color = UI_GREY, .focused = focused};
  *hit = ui_button(r, &b);
  bool down = CheckCollisionPointRec(GetMousePosition(), r) &&
              IsMouseButtonDown(MOUSE_BUTTON_LEFT);
  float y = r.y + (down ? 4.0f : 0.0f);
  float face_h = r.height - 4.0f;

  char count[32];
  snprintf(count, sizeof(count), "%d level%s", file->levels,
           file->levels == 1 ? "" : "s");
  float count_w = ui_text_width(count, TEXT_BODY, FONT_BODY);
  float right = r.x + r.width - 20.0f;

  if (pack >= 0) {
    ui_icon(ICON_CHECK,
            (Rectangle){right - 22.0f, y + face_h / 2.0f - 10.0f, 22.0f, 20.0f},
            UI_SUCCESS);
    right -= 34.0f;
  }

  ui_text(count, right - count_w, y + (face_h - TEXT_BODY) / 2.0f, TEXT_BODY,
          FONT_BODY, UI_INK_MUTED);
  const char *name = ui_ellipsize(file->name, TEXT_BUTTON, FONT_DISPLAY,
                                  right - count_w - r.x - 44.0f);
  ui_text(name, r.x + 20.0f, y + (face_h - TEXT_BUTTON) / 2.0f, TEXT_BUTTON,
          FONT_DISPLAY, UI_INK);
}

typedef enum {
  CUSTOM_PASTE = FILES_PAGE,
  CUSTOM_FOLDER,
  CUSTOM_REFRESH,
} CustomItem;

static void custom_action(App *app, int item) {
  if (item == CUSTOM_PASTE) {
    app_paste(app, false);
  } else if (item == CUSTOM_FOLDER && WEB_BUILD) {
    /* A web page cannot open a folder, but it can ask for a file. */
    web_choose_file();
  } else if (item == CUSTOM_FOLDER) {
    if (app->opening) {
      return;
    }

    MakeDirectory(app->folder);
    if (launch_open_folder(app->folder)) {
      app->opening = true;
      app_message(app, "Opening the levels folder...");
    } else {
      SetClipboardText(app->folder);
      ui_play(SFX_ERROR);
      app_message(app, "No file manager found - folder path copied");
    }
  } else if (item == CUSTOM_REFRESH) {
    custom_scan(app);
    app_message(app, TextFormat("Found %d level file%s", app->file_count,
                                app->file_count == 1 ? "" : "s"));
  }
}

void custom_screen(App *app, bool interactive) {
  ui_background();
  float sw = ui_screen_width();
  float sh = ui_screen_height();
  ui_screen_title("Custom levels", 28.0f);

  if (ui_back_button(interactive)) {
    app_show(app, SCREEN_MENU);
    return;
  }

  int pages = (app->file_count + FILES_PAGE - 1) / FILES_PAGE;
  if (app->file_page >= pages) {
    app->file_page = pages > 0 ? pages - 1 : 0;
  }

  int first = app->file_page * FILES_PAGE;
  int shown = app->file_count - first < FILES_PAGE ? app->file_count - first
                                                   : FILES_PAGE;
  const float row_h = 60.0f;
  const float row_gap = 10.0f;
  float pw = fminf(640.0f, sw - 48.0f);
  float px = roundf((sw - pw) / 2.0f);
  float top = 104.0f;
  float list_h = (float)FILES_PAGE * (row_h + row_gap) - row_gap;
  Rectangle panel = {px - 16.0f, top - 16.0f, pw + 32.0f, list_h + 32.0f};
  ui_fill_rounded(panel, 14.0f, ColorAlpha(BLACK, 0.18f));

  /* Focus runs over the file rows on this page, then the action buttons;
     map it onto one list for the arrow keys. */
  int items[FILES_PAGE + 3];
  int count = 0;

  for (int i = 0; i < shown; i++) {
    items[count++] = i;
  }

  items[count++] = CUSTOM_PASTE;
  items[count++] = CUSTOM_FOLDER;
  items[count++] = CUSTOM_REFRESH;
  int pos = 0;

  for (int i = 0; i < count; i++) {
    if (items[i] == app->focus) {
      pos = i;
    }
  }

  int nav_focus = app->focus < 0 ? -1 : pos;
  int saved = app->focus;
  app->focus = nav_focus;
  bool activate = interactive && app_nav(app, count);
  app->focus = app->focus < 0 ? saved : items[app->focus];

  for (int i = 0; i < shown; i++) {
    Rectangle r = {px, top + (float)i * (row_h + row_gap), pw, row_h};
    bool hit = false;

    if (ui_hover_entered(r)) {
      app->focus = i;
    }

    draw_file_row(r, &app->files[first + i], interactive && app->focus == i,
                  &hit);
    if (hit || (activate && app->focus == i)) {
      open_file(app, &app->files[first + i]);
      return;
    }
  }

  if (app->file_count == 0) {
    float cy = top + list_h / 2.0f;
    ui_text_centered("No level files yet", sw / 2.0f, cy - 34.0f, TEXT_BUTTON,
                     FONT_DISPLAY, UI_WHITE);
    ui_text_centered("Add .xsb, .sok or .txt files to a levels folder,",
                     sw / 2.0f, cy + 2.0f, TEXT_BODY, FONT_BODY,
                     ColorAlpha(UI_WHITE, 0.8f));
    ui_text_centered("drop them on this window, or paste them.", sw / 2.0f,
                     cy + 26.0f, TEXT_BODY, FONT_BODY,
                     ColorAlpha(UI_WHITE, 0.8f));
  }

  float y = panel.y + panel.height + 18.0f;
  if (pages > 1) {
    UiButton prev = {.icon = ICON_ARROW_LEFT, .color = UI_BLUE};
    UiButton next = {.icon = ICON_ARROW_RIGHT, .color = UI_BLUE};
    char page[40];
    snprintf(page, sizeof(page), "%d / %d", app->file_page + 1, pages);
    ui_text_centered(page, sw / 2.0f, y + 14.0f, TEXT_BODY, FONT_DISPLAY,
                     UI_WHITE);
    if (app->file_page > 0 &&
        ui_button((Rectangle){sw / 2.0f - 110.0f, y, 56.0f, 48.0f}, &prev)) {
      app->file_page--;
    }

    if (app->file_page + 1 < pages &&
        ui_button((Rectangle){sw / 2.0f + 54.0f, y, 56.0f, 48.0f}, &next)) {
      app->file_page++;
    }

    y += 60.0f;
  }

  const char *where = WEB_BUILD
                          ? "Files you open are kept in this browser"
                          : TextFormat("Folders: ./levels and %s", app->folder);
  ui_text_centered(ui_ellipsize(where, TEXT_BODY, FONT_BODY, sw - 48.0f),
                   sw / 2.0f, y, TEXT_BODY, FONT_BODY,
                   ColorAlpha(UI_WHITE, 0.75f));
  y += 36.0f;

  static const char *const LABELS[3] = {"Paste levels", "Open folder",
                                        "Refresh"};
  static const char *const KEYS[3] = {"Ctrl+V", NULL, NULL};
  static const UiColor COLORS[3] = {UI_BLUE, UI_GREY, UI_GREY};
  const float widths[3] = {250.0f, 190.0f, 150.0f};
  float total = widths[0] + widths[1] + widths[2] + 20.0f;
  float x = roundf((sw - total) / 2.0f);

  for (int i = 0; i < 3; i++) {
    int item = CUSTOM_PASTE + i;
    Rectangle r = {x, y, widths[i], 54.0f};

    if (ui_hover_entered(r)) {
      app->focus = item;
    }

    bool busy = item == CUSTOM_FOLDER && app->opening;
    const char *label = LABELS[i];
    if (busy) {
      label = "Opening...";
    } else if (item == CUSTOM_FOLDER && WEB_BUILD) {
      label = "Open file";
    }

    UiButton b = {.label = label,
                  .key = KEYS[i],
                  .color = COLORS[i],
                  .focused = interactive && app->focus == item,
                  .text_size = 18.0f};
    if (ui_button(r, &b) || (activate && app->focus == item)) {
      custom_action(app, item);
    }

    x += widths[i] + 10.0f;
  }

  if (sh - y > 120.0f) {
    static const char *const HINT_KEYS[] = {"Arrows", "Enter", "Esc"};
    static const char *const HINT_ACTIONS[] = {"Choose", "Open", "Back"};
    ui_key_hints(HINT_KEYS, HINT_ACTIONS, 3);
  }
}
