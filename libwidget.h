//              ---- libwidget.h ----
// this source code (making up part of the library for widgets)
// is copyright 2026 Scott Parlane
// SPDX-License-Identifier: LGPL-3.0-only

#ifndef libwidget_h
#define libwidget_h

#include "graphics/ge.h"
#include "graphics/widget.h"

#define PAPER DRAW_RGB(0xE8, 0xE8, 0xE4)
#define BOX DRAW_RGB(0xFF, 0xFF, 0xFF) // (what's typed in, and lists)
#define LINE DRAW_RGB(0x90, 0x90, 0x90)
#define INK DRAW_RGB(0x18, 0x18, 0x18)
#define FAINT DRAW_RGB(0x98, 0x98, 0x98) // (it can't be used)
#define BUTTON DRAW_RGB(0xD4, 0xD4, 0xCE)
#define BUTTON_DOWN DRAW_RGB(0xB4, 0xB4, 0xAE)
#define CHOSEN DRAW_RGB(0x1E, 0x82, 0x6E)
#define CHOSEN_INK DRAW_RGB(0xFF, 0xFF, 0xFF)

#define GAP 8 // between widgets, and around them all
#define PAD 4 // around the text in one

// What a widget has been told about the mouse. x and y are from its top left
enum mouse { MOUSE_PRESSED, MOUSE_MOVED, MOUSE_RELEASED, MOUSE_WHEEL };

// How one sort of widget works. (Any of these can be NULL)
struct kind {
	bool keys; // it can have the keyboard
	void (*measure)(widget *w); // set least_width and least_height
	void (*place)(widget *w); // it's got its size, so what's in it gets some
	void (*draw)(const widget *w, const draw_picture *on); // (on is only the widget. It's PAPER)
	bool (*key)(widget *w, const ge_event *e); // false: it didn't want it
	void (*mouse)(widget *w, enum mouse what, int x, int y); // the left button only. (MOUSE_WHEEL: y is how many notches down)
	void (*free)(widget *w);
};

struct widget_s {
	const struct kind *kind;
	widget *parent, *first, *next; // (first: of what's in it)
	widget_window *window;
	int least_width, least_height;
	int x, y, width, height; // in the window
	bool grow_wide, grow_high;
	bool disabled;
	bool changed; // it has to be drawn again
	widget_function done;
	void *data;
};

struct widget_window_s {
	widget_window *next;
	ge_window *ge;
	widget *in;
	widget *focus; // (NULL: nothing)
	widget *mouse; // the button was pressed in this, and still is
	widget *escape; // the button that Escape presses
	widget *menus; // the ones that are open
	bool resized; // it all has to be placed again
	bool dead; // to be freed
	bool keyboard;
	void (*closing)(widget_window *window, void *data);
	void *data;
};

extern const draw_font *widget_font;

// ---- widget.c ----
// (size: of the whole struct, which starts with a widget. It's all 0)
void *widget_make(size_t size, const struct kind *kind, widget_function done, void *data);
void widget_free(widget *w);
void widget_changed(widget *w);
void widget_measure(widget *w); // it, and all that's in it
void widget_place(widget *w, int x, int y, int width, int height);
void widget_resized(widget *w); // it needs another size
void widget_do(widget *w, widget_function what); // (what can be NULL)
bool widget_has_keys(const widget *w); // what's typed now is for it
bool widget_usable(const widget *w); // (it isn't if what it's in is disabled)
// The next one that can have the keyboard (or the one before). It goes around. NULL: there are none
widget *widget_after(widget *in, widget *from, bool back);
widget *widget_at(widget *in, int x, int y); // (the smallest)
void widget_set_window(widget *w, widget_window *window);
char *widget_copy(const char *text);
int widget_text_width(const char *text);
void widget_text(const widget *w, const draw_picture *on, int x, int y, const char *text, draw_colour colour, draw_colour behind);
void widget_edge(const draw_picture *on, int x, int y, int width, int height, draw_colour colour); // a line around it

// ---- menu.c ----
// The menu that's open is in front of everything else. These are the window's, not the widget's
void menus_draw(const widget *w, const draw_picture *on);
bool menus_key(widget *w, const ge_event *e);
void menus_mouse(widget *w, enum mouse what, int x, int y);
void menus_open_first(widget *w);
void menus_close(widget *w);
extern const struct kind menus_kind;

#endif
