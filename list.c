//              ---- list.c ----
// this source code (making up part of the library for widgets)
// is copyright 2026 Scott Parlane
// SPDX-License-Identifier: LGPL-3.0-only

// Lines of text, with a bar at the side to move them

#include "stdlib.h"
#include "string.h"
#include "con/keys.h"

#include "libwidget.h"

#define BAR 14 // how wide the bar is
#define THUMB_LEAST 12
#define EDGE 1

struct list {
	widget w;
	widget_function opened;
	char **text;
	int count, room;
	int top; // the first that can be seen
	int chosen; // (-1: none)
	int columns, rows; // the least that can be seen
	bool dragging; // the bar
	int drag_y, drag_top; // where it was when that started
};

static struct list *list_of(widget *w){
	return (struct list *)w;
}

static void list_free(widget *w){
	widget_list_clear(w);
	free(list_of(w)->text);
}

static int least(int a, int b){
	return (a < b) ? a : b;
}

static int most(int a, int b){
	return (a > b) ? a : b;
}

// How many can be seen
static int seen(const struct list *l){
	return most((l->w.height - 2 * EDGE) / (int)widget_font->height, 1);
}

static void set_top(struct list *l, int top){
	l->top = most(least(top, l->count - seen(l)), 0);
	widget_changed(&l->w);
}

static void list_measure(widget *w){
	w->least_width = list_of(w)->columns * widget_font->width + BAR + 2 * PAD + 2 * EDGE;
	w->least_height = list_of(w)->rows * widget_font->height + 2 * EDGE;
}

static void list_place(widget *w){
	set_top(list_of(w), list_of(w)->top);
}

// Where the bar's thumb is. false: it isn't needed
static bool thumb(const struct list *l, int *y, int *height){
	const int room = l->w.height - 2 * EDGE, others = l->count - seen(l);
	if(others <= 0){
		return false;
	}
	*height = least(most((int)((long long)room * seen(l) / l->count), THUMB_LEAST), room);
	*y = EDGE + (int)((long long)(room - *height) * l->top / others);
	return true;
}

static void list_draw(const widget *w, const draw_picture *on){
	const struct list *l = (const struct list *)w;
	const int high = widget_font->height, bar = w->width - EDGE - BAR;
	int y, height;
	draw_fill(on, 0, 0, w->width, w->height, BOX);
	for(int i = l->top; i < l->count && i < l->top + seen(l); i++){
		const bool chosen = i == l->chosen;
		const int top = EDGE + (i - l->top) * high;
		if(chosen){
			draw_fill(on, EDGE, top, w->width - 2 * EDGE, high, widget_usable(w) ? CHOSEN : BUTTON);
		}
		widget_text(w, on, EDGE + PAD, top, l->text[i], chosen ? CHOSEN_INK : INK, !chosen ? BOX : widget_usable(w) ? CHOSEN : BUTTON);
	}
	draw_fill(on, bar, 0, BAR, w->height, BUTTON);
	if(thumb(l, &y, &height)){
		draw_fill(on, bar + 1, y, BAR - 2, height, l->dragging ? CHOSEN : LINE);
	}
	widget_edge(on, 0, 0, w->width, w->height, widget_has_keys(w) ? CHOSEN : LINE);
}

// It can be seen after this. (which: nearest)
static void choose(struct list *l, int which){
	const int old = l->chosen;
	if(l->count == 0){
		return;
	}
	l->chosen = most(least(which, l->count - 1), 0);
	if(l->chosen < l->top){
		set_top(l, l->chosen);
	}else if(l->chosen >= l->top + seen(l)){
		set_top(l, l->chosen - seen(l) + 1);
	}
	widget_changed(&l->w);
	if(l->chosen != old){
		widget_do(&l->w, l->w.done);
	}
}

static bool list_key(widget *w, const ge_event *e){
	struct list *l = list_of(w);
	switch(e->key){
		case KEY_UP: choose(l, l->chosen - 1); return true;
		case KEY_DOWN: choose(l, l->chosen + 1); return true;
		case KEY_PAGE_UP: choose(l, l->chosen - seen(l)); return true;
		case KEY_PAGE_DOWN: choose(l, l->chosen + seen(l)); return true;
		case KEY_HOME: choose(l, 0); return true;
		case KEY_END: choose(l, l->count - 1); return true;
	}
	if((e->modifiers & SESSION_MODIFIER_CTRL) && e->key == KEY_C && l->chosen >= 0){
		ge_copy(l->text[l->chosen], strlen(l->text[l->chosen]));
		return true;
	}
	if(e->character == '\n'){
		if(l->chosen >= 0 && !e->again){
			widget_do(w, l->opened);
		}
		return true;
	}
	return false;
}

static void list_mouse(widget *w, enum mouse what, int x, int y){
	struct list *l = list_of(w);
	int at, height;
	if(what == MOUSE_WHEEL){
		set_top(l, l->top + 3 * most(least(y, 100), -100));
	}else if(what == MOUSE_RELEASED){
		l->dragging = false;
		widget_changed(w);
	}else if(what == MOUSE_MOVED && l->dragging){
		if(thumb(l, &at, &height) && w->height - 2 * EDGE > height){
			set_top(l, l->drag_top + (int)((long long)(y - l->drag_y) * (l->count - seen(l)) / (w->height - 2 * EDGE - height)));
		}
	}else if(what == MOUSE_PRESSED && x >= w->width - EDGE - BAR){
		if(!thumb(l, &at, &height)){
			return;
		}
		if(y < at || y >= at + height){ // (beside the thumb is a page)
			set_top(l, l->top + ((y < at) ? -seen(l) : seen(l)));
		}else{
			l->dragging = true;
			l->drag_y = y;
			l->drag_top = l->top;
			widget_changed(w);
		}
	}else if(what == MOUSE_PRESSED && y >= EDGE){
		const int which = l->top + (y - EDGE) / (int)widget_font->height;
		if(which < l->count && which < l->top + seen(l)){
			choose(l, which);
		}
	}
}

static const struct kind list_kind = {
	.keys = true, .measure = list_measure, .place = list_place, .draw = list_draw, .key = list_key, .mouse = list_mouse, .free = list_free,
};

widget *widget_list(int columns, int rows, widget_function chosen, widget_function opened, void *data){
	struct list *l = widget_make(sizeof(*l), &list_kind, chosen, data);
	if(l == NULL){
		return NULL;
	}
	l->opened = opened;
	l->chosen = -1;
	l->columns = columns;
	l->rows = rows;
	return &l->w;
}

bool widget_list_add(widget *list, const char *text){
	struct list *l = list_of(list);
	char *copy = widget_copy(text);
	if(copy != NULL && l->count == l->room){
		char **more = realloc(l->text, (2 * l->room + 16) * sizeof(*more));
		if(more == NULL){
			free(copy);
			return false;
		}
		l->text = more;
		l->room = 2 * l->room + 16;
	}
	if(copy == NULL){
		return false;
	}
	l->text[l->count++] = copy;
	widget_changed(list);
	return true;
}

void widget_list_clear(widget *list){
	struct list *l = list_of(list);
	for(int i = 0; i < l->count; i++){
		free(l->text[i]);
	}
	l->count = l->top = 0;
	l->chosen = -1;
	l->dragging = false;
	widget_changed(list);
}

int widget_list_chosen(const widget *list){
	return ((const struct list *)list)->chosen;
}

void widget_list_choose(widget *list, int which){
	struct list *l = list_of(list);
	const widget_function done = list->done;
	list->done = NULL; // (it's only for what the user does)
	choose(l, which);
	list->done = done;
}

const char *widget_list_text(const widget *list, int which){
	const struct list *l = (const struct list *)list;
	return (which >= 0 && which < l->count) ? l->text[which] : NULL;
}
