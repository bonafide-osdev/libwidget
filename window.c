//              ---- window.c ----
// this source code (making up part of the library for widgets)
// is copyright 2026 Scott Parlane
// SPDX-License-Identifier: LGPL-3.0-only

// Windows, and which widget each event is for

#include "stdlib.h"
#include "string.h"
#include "con/keys.h"

#include "libwidget.h"

static widget_window *windows = NULL;
static bool stopped = false;

bool widget_open(void){
	u32 width, height;
	if(!ge_open()){
		return false;
	}
	ge_screen(&width, &height);
	widget_font = draw_font_for(width);
	return true;
}

// ---- What's in them ----
static void draw(const widget *w, const draw_picture *on){
	if(w->width > 0 && w->height > 0){ // (only it can be drawn on)
		const draw_picture part = { on->pixels + (size_t)w->y * on->row + w->x, w->width, w->height, on->row };
		draw_fill(&part, 0, 0, w->width, w->height, PAPER);
		if(w->kind->draw != NULL){
			w->kind->draw(w, &part);
		}
	}
	for(const widget *i = w->first; i != NULL; i = i->next){
		draw(i, on);
	}
}

static bool any_changed(const widget *w){
	bool changed = w->changed;
	for(const widget *i = w->first; i != NULL && !changed; i = i->next){
		changed = any_changed(i);
	}
	return changed;
}

static void none_changed(widget *w){
	w->changed = false;
	for(widget *i = w->first; i != NULL; i = i->next){
		none_changed(i);
	}
}

static void draw_changed(widget_window *window, widget *w){
	if(w->changed){
		draw(w, &window->ge->picture);
		ge_changed(window->ge, w->x, w->y, w->width, w->height);
		none_changed(w);
		return;
	}
	for(widget *i = w->first; i != NULL; i = i->next){
		draw_changed(window, i);
	}
}

static int larger(int a, int b){
	return (a > b) ? a : b;
}

// It all has another size. (width and height: what there should be room for)
static void place(widget_window *window, int width, int height){
	widget *in = window->in;
	widget_measure(in);
	const int least_width = in->least_width + 2 * GAP, least_height = in->least_height + 2 * GAP;
	width = larger(width, least_width);
	height = larger(height, least_height);
	if(width != (int)window->ge->picture.width || height != (int)window->ge->picture.height){
		ge_size(window->ge, width, height); // (or it stays as it is, and some of it can't be seen)
	}
	ge_limits(window->ge, least_width, least_height, 0, 0);
	const draw_picture *on = &window->ge->picture;
	widget_place(in, GAP, GAP, width - 2 * GAP, height - 2 * GAP);
	draw_fill(on, 0, 0, on->width, on->height, PAPER);
	if(width <= (int)on->width && height <= (int)on->height){
		draw(in, on);
	}
	none_changed(in);
}

static void update(widget_window *window){
	const draw_picture *on = &window->ge->picture;
	if(window->resized || (window->menus != NULL && any_changed(window->in))){
		place(window, on->width, on->height);
		if(window->menus != NULL){
			menus_draw(window->menus, on); // (in front of the rest)
		}
		window->resized = false;
		ge_changed(window->ge, 0, 0, on->width, on->height);
	}else if(any_changed(window->in)){
		draw_changed(window, window->in);
	}else{
		return;
	}
	ge_show(window->ge);
}

// ---- Windows ----
widget_window *widget_window_new(const char *title, widget *in){
	widget_window *window = (in != NULL) ? calloc(1, sizeof(*window)) : NULL;
	if(window != NULL){
		widget_measure(in);
		window->ge = ge_window_new(title, in->least_width + 2 * GAP, in->least_height + 2 * GAP);
	}
	if(window == NULL || window->ge == NULL){
		free(window);
		widget_free(in);
		return NULL;
	}
	window->ge->data = window;
	window->in = in;
	window->resized = true;
	widget_set_window(in, window);
	if(window->focus == NULL){
		window->focus = widget_after(in, NULL, false);
	}
	window->next = windows;
	windows = window;
	return window;
}

void widget_window_free(widget_window *window){
	window->dead = true;
}

void widget_window_title(widget_window *window, const char *title){
	ge_title(window->ge, title);
}

void widget_window_closing(widget_window *window, void (*closing)(widget_window *window, void *data), void *data){
	window->closing = closing;
	window->data = data;
}

void widget_window_escape(widget_window *window, widget *button){
	window->escape = button;
}

widget_window *widget_window_of(const widget *w){
	return w->window;
}

void widget_stop(void){
	stopped = true;
}

static void free_dead(bool all){
	widget_window **at = &windows;
	while(*at != NULL){
		widget_window *window = *at;
		if(window->dead || all){
			*at = window->next;
			ge_window_free(window->ge);
			widget_free(window->in);
			free(window);
		}else{
			at = &window->next;
		}
	}
}

// ---- Events ----
static void on_key(widget_window *window, const ge_event *e){
	widget *focus = window->focus;
	if(window->menus != NULL){
		menus_key(window->menus, e);
	}else if(e->key == KEY_TAB && !(e->modifiers & ~(SESSION_MODIFIER_SHIFT | SESSION_MODIFIER_CAPS_LOCK | SESSION_MODIFIER_NUM_LOCK))){
		widget_focus(widget_after(window->in, focus, e->modifiers & SESSION_MODIFIER_SHIFT));
	}else if((focus == NULL || !focus->kind->key(focus, e)) && !e->again){
		if(e->key == KEY_F1 + 9){
			menus_open_first(window->in);
		}else if(e->key == KEY_ESCAPE && window->escape != NULL && widget_usable(window->escape)){
			widget_do(window->escape, window->escape->done);
		}
	}
}

static void on_mouse(widget_window *window, const ge_event *e, enum mouse what){
	const int y = (what == MOUSE_WHEEL) ? e->y / CONSOLE_WHEEL_NOTCH : e->y;
	if(window->menus != NULL){
		menus_mouse(window->menus, what, e->x, y);
		return;
	}
	widget *w = window->mouse;
	if(what == MOUSE_PRESSED){
		w = widget_at(window->in, e->x, e->y);
		w = (widget_usable(w) && w->kind->mouse != NULL) ? w : NULL;
		window->mouse = w;
		widget_focus(w);
	}else if(what == MOUSE_WHEEL && w == NULL){
		w = window->focus;
	}else if(what == MOUSE_RELEASED){
		window->mouse = NULL;
	}
	if(w != NULL && w->kind->mouse != NULL){
		w->kind->mouse(w, what, (what == MOUSE_WHEEL) ? 0 : e->x - w->x, (what == MOUSE_WHEEL) ? y : e->y - w->y);
	}
}

static void handle(widget_window *window, const ge_event *e){
	switch(e->type){
		case GE_KEY:
			if(e->pressed){
				on_key(window, e);
			}
			break;
		case GE_BUTTON:
			if(e->button == 0){
				on_mouse(window, e, e->pressed ? MOUSE_PRESSED : MOUSE_RELEASED);
			}
			break;
		case GE_MOVE:
			on_mouse(window, e, MOUSE_MOVED);
			break;
		case GE_WHEEL:
			on_mouse(window, e, MOUSE_WHEEL);
			break;
		case GE_SIZE:
			place(window, e->x, e->y);
			window->resized = true;
			break;
		case GE_KEYBOARD:
			window->keyboard = e->pressed;
			if(window->focus != NULL){
				widget_changed(window->focus);
			}
			break;
		case GE_CLOSE:
			if(window->closing != NULL){
				window->closing(window, window->data);
			}else{
				window->dead = true;
			}
			break;
		case GE_GONE: case GE_OTHER:
			break;
	}
}

bool widget_run(void){
	bool ok = true;
	stopped = false;
	while(1){
		ge_event e;
		free_dead(false);
		for(widget_window *window = windows; window != NULL; window = window->next){
			update(window);
		}
		if(windows == NULL || stopped || !ok){
			break;
		}
		ok = ge_wait(&e);
		if(ok && e.window != NULL){
			handle(e.window->data, &e);
		}
	}
	free_dead(!ok);
	return ok;
}
