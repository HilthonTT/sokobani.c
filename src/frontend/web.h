#ifndef SOKOBANI_WEB_H
#define SOKOBANI_WEB_H

/* Browser support for the web build. In other builds web_init reports the
   storage ready at once and the rest do nothing. The browser side lives in
   web/library.js. */

#include <stdbool.h>
#include <stddef.h>

#if defined(__EMSCRIPTEN__)
#define WEB_BUILD 1
#else
#define WEB_BUILD 0
#endif

/* The browser's storage is mounted over the data folder (see
   app_data_path) and starts loading; web_storage_is_ready says when it has.
   Also starts listening for pasted text. */
void web_init(void);

/* True once saved files can be read from the data folder. */
bool web_storage_is_ready(void);

/* Writes the data folder through to the browser's storage, so that what
   was saved there survives a reload. */
void web_persist(void);

/* Asks the browser for the clipboard's text. It arrives later through
   web_take_import. */
void web_request_paste(void);

/* Opens the browser's file picker. The chosen file is copied into the
   user levels folder and arrives through web_take_import. */
void web_choose_file(void);

/* Text pasted or picked in the browser since the last call, which the
   caller frees, with the name to give its pack written to name. NULL if
   there is none. */
char *web_take_import(char *name, size_t size);

#if WEB_BUILD
/* The size of the browser window's inside, in CSS pixels. */
int web_view_width(void);
int web_view_height(void);

/* Shows the canvas at this size in CSS pixels, whatever size it is drawn
   at. */
void web_show_canvas(int width, int height);

/* Called by the browser side, which hands over text and name allocated
   with malloc; text is NULL if the browser refused to give it. */
void web_deliver(char *text, char *name);

void web_storage_ready(void);
#endif

#endif
