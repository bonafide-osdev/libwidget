//              ---- widget.c ----
// this source code (making up part of the library for widgets)
// is copyright 2026 Scott Parlane
// SPDX-License-Identifier: LGPL-3.0-only

// What they all have: where they are, and what's in them

#include "stdlib.h"
#include "string.h"

#include "libwidget.h"

const draw_font *widget_font = NULL;

void *widget_make(size_t size, const struct kind *kind, widget_function done, void *data){
	widget *w = calloc(1, size);
	if(w != NULL){
		w->kind = kind;
		w->done = done;
		w->data = data;
	}
	return w;
}

void widget_free(widget *w){
	while(w != NULL){ // (and those after it)
		widget *next = w->next;
		widget_free(w->first);
		if(w->kind->free != NULL){
			w->kind->free(w);
		}
		free(w);
		w = next;
	}
}

void widget_changed(widget *w){
	w->changed = true;
}

void widget_resized(widget *w){
	if(w->window != NULL){
		w->window->resized = true;
	}
}

void widget_do(widget *w, widget_function what){
	if(what != NULL){
		what(w, w->data);
	}
}

bool widget_has_keys(const widget *w){
	return w->window != NULL && w->window->focus == w && w->window->keyboard && w->window->menus == NULL;
}

bool widget_usable(const widget *w){
	while(w != NULL && !w->disabled){
		w = w->parent;
	}
	return w == NULL;
}

void widget_set_window(widget *w, widget_window *window){
	for(; w != NULL; w = w->next){
		w->window = window;
		widget_set_window(w->first, window);
	}
}

void widget_enable(widget *w, bool enabled){
	if(w != NULL && w->disabled == enabled){
		w->disabled = !enabled;
		if(w->window != NULL){
			widget_window *window = w->window;
			window->resized = true; // (all that's in it is drawn again)
			if(window->focus != NULL && !widget_usable(window->focus)){
				window->focus = widget_after(window->in, window->focus, false);
			}
			if(window->mouse != NULL && !widget_usable(window->mouse)){
				window->mouse = NULL;
			}
			if(window->menus != NULL && !widget_usable(window->menus)){
				menus_close(window->menus);
			}
		}
	}
}

void widget_focus(widget *w){
	if(w != NULL && w->window != NULL && w->kind->keys && widget_usable(w) && w->window->focus != w){
		if(w->window->focus != NULL){
			widget_changed(w->window->focus);
		}
		w->window->focus = w;
		widget_changed(w);
	}
}

// ---- Finding them ----
// In the order that they were added, what's in one is after it
static widget *next_of(widget *in, widget *w){
	if(w->first != NULL){
		return w->first;
	}
	while(w != in && w->next == NULL){
		w = w->parent;
	}
	return (w == in) ? in : w->next;
}

widget *widget_after(widget *in, widget *from, bool back){
	widget *start = (from != NULL) ? from : in, *last = NULL, *w = start;
	do{
		w = next_of(in, w);
		if(w->kind->keys && widget_usable(w)){
			last = w;
			if(!back){
				return w;
			}
		}
		if(back && next_of(in, w) == start && last != NULL){
			return last;
		}
	}while(w != start);
	return last;
}

widget *widget_at(widget *in, int x, int y){
	for(widget *w = in->first; w != NULL; w = w->next){
		if(x >= w->x && x < w->x + w->width && y >= w->y && y < w->y + w->height){
			return widget_at(w, x, y);
		}
	}
	return in;
}

// ---- Rows and columns ----
static int larger(int a, int b){
	return (a > b) ? a : b;
}

static void rows_measure(widget *w){
	for(const widget *i = w->first; i != NULL; i = i->next){
		w->least_width = larger(w->least_width, i->least_width);
		w->least_height += i->least_height + ((i->next != NULL) ? GAP : 0);
	}
}

static void columns_measure(widget *w){
	for(const widget *i = w->first; i != NULL; i = i->next){
		w->least_height = larger(w->least_height, i->least_height);
		w->least_width += i->least_width + ((i->next != NULL) ? GAP : 0);
	}
}

// Each gets what it needs, and those that grow share the rest. (The first of them get one more, if it doesn't divide)
static void share(widget *w, bool high){
	int growing = 0, at = high ? w->y : w->x;
	int left = high ? w->height - w->least_height : w->width - w->least_width;
	for(const widget *i = w->first; i != NULL; i = i->next){
		growing += high ? i->grow_high : i->grow_wide;
	}
	for(widget *i = w->first; i != NULL; i = i->next){
		int size = high ? i->least_height : i->least_width;
		if((high ? i->grow_high : i->grow_wide) && left > 0){
			const int more = (left + growing - 1) / growing;
			size += more;
			left -= more;
			growing--;
		}
		if(high){
			widget_place(i, w->x, at, i->grow_wide ? w->width : i->least_width, size);
		}else{
			// (in the middle, or a label would be higher than what's in the button next to it)
			const int spare = i->grow_high ? 0 : w->height - i->least_height;
			widget_place(i, at, w->y + spare / 2, size, w->height - spare);
		}
		at += size + GAP;
	}
}

static void rows_place(widget *w){
	share(w, true);
}

static void columns_place(widget *w){
	share(w, false);
}

static const struct kind rows_kind = { .measure = rows_measure, .place = rows_place };
static const struct kind columns_kind = { .measure = columns_measure, .place = columns_place };
static const struct kind space_kind = { .keys = false };

widget *widget_rows(void){
	return widget_make(sizeof(widget), &rows_kind, NULL, NULL);
}

widget *widget_columns(void){
	return widget_make(sizeof(widget), &columns_kind, NULL, NULL);
}

widget *widget_space(void){
	return widget_grow(widget_make(sizeof(widget), &space_kind, NULL, NULL), true, true);
}

widget *widget_grow(widget *w, bool wide, bool high){
	if(w != NULL){
		w->grow_wide = wide;
		w->grow_high = high;
	}
	return w;
}

widget *widget_add(widget *to, widget *w){
	if(to == NULL || w == NULL){
		widget_free(to);
		widget_free(w);
		return NULL;
	}
	widget **last = &to->first;
	while(*last != NULL){
		last = &(*last)->next;
	}
	*last = w;
	w->parent = to;
	widget_set_window(w, to->window);
	widget_resized(to);
	return to;
}

// (Something that grows makes what it's in grow too, or there'd be nothing for it to grow into. A space only moves the rest
// along, so it doesn't make a row of buttons higher)
void widget_measure(widget *w){
	w->least_width = w->least_height = 0;
	for(widget *i = w->first; i != NULL; i = i->next){
		widget_measure(i);
		const bool space = i->kind == &space_kind;
		w->grow_wide = w->grow_wide || (i->grow_wide && !(space && w->kind == &rows_kind));
		w->grow_high = w->grow_high || (i->grow_high && !(space && w->kind == &columns_kind));
	}
	if(w->kind->measure != NULL){
		w->kind->measure(w);
	}
}

void widget_place(widget *w, int x, int y, int width, int height){
	w->x = x;
	w->y = y;
	w->width = width;
	w->height = height;
	if(w->kind->place != NULL){
		w->kind->place(w);
	}
}

// ---- Drawing ----
char *widget_copy(const char *text){
	char *copy = malloc(strlen(text) + 1);
	return (copy != NULL) ? strcpy(copy, text) : NULL;
}

int widget_text_width(const char *text){
	return strlen(text) * widget_font->width;
}

void widget_text(const widget *w, const draw_picture *on, int x, int y, const char *text, draw_colour colour, draw_colour behind){
	draw_text(on, widget_font, x, y, text, strlen(text), widget_usable(w) ? colour : FAINT, behind);
}

void widget_edge(const draw_picture *on, int x, int y, int width, int height, draw_colour colour){
	draw_fill(on, x, y, width, 1, colour);
	draw_fill(on, x, y + height - 1, width, 1, colour);
	draw_fill(on, x, y, 1, height, colour);
	draw_fill(on, x + width - 1, y, 1, height, colour);
}
