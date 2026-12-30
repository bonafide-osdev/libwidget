//              ---- simple.c ----
// this source code (making up part of the library for widgets)
// is copyright 2026 Scott Parlane
// SPDX-License-Identifier: LGPL-3.0-only

// Labels, buttons, and boxes to tick

#include "stdlib.h"
#include "string.h"
#include "con/keys.h"

#include "libwidget.h"

struct simple {
	widget w;
	char *text;
	bool down; // it's being pressed
	bool ticked;
};

static void simple_free(widget *w){
	free(((struct simple *)w)->text);
}

static widget *make(const struct kind *kind, const char *text, widget_function done, void *data){
	struct simple *s = widget_make(sizeof(*s), kind, done, data);
	if(s != NULL && (s->text = widget_copy(text)) == NULL){
		free(s);
		return NULL;
	}
	return (s != NULL) ? &s->w : NULL;
}

static bool is_press(const ge_event *e){
	return (e->character == ' ' || e->character == '\n') && !e->again;
}

static bool inside(const widget *w, int x, int y){
	return x >= 0 && x < w->width && y >= 0 && y < w->height;
}

// ---- Labels ----
static void label_measure(widget *w){
	w->least_width = widget_text_width(((struct simple *)w)->text);
	w->least_height = widget_font->height;
}

static void label_draw(const widget *w, const draw_picture *on){
	widget_text(w, on, 0, (w->height - (int)widget_font->height) / 2, ((const struct simple *)w)->text, INK, PAPER);
}

static const struct kind label_kind = { .measure = label_measure, .draw = label_draw, .free = simple_free };

widget *widget_label(const char *text){
	return make(&label_kind, text, NULL, NULL);
}

void widget_label_set(widget *label, const char *text){
	struct simple *s = (struct simple *)label;
	char *copy = widget_copy(text);
	if(copy != NULL){
		const bool same = strlen(text) == strlen(s->text);
		free(s->text);
		s->text = copy;
		widget_changed(label);
		if(!same){
			widget_resized(label);
		}
	}
}

// ---- What can be pressed ----
static void press(widget *w){
	struct simple *s = (struct simple *)w;
	s->ticked = !s->ticked; // (nobody looks at a button's)
	widget_changed(w);
	widget_do(w, w->done);
}

static bool press_key(widget *w, const ge_event *e){
	if(is_press(e)){
		press(w);
		return true;
	}
	return false;
}

static void press_mouse(widget *w, enum mouse what, int x, int y){
	struct simple *s = (struct simple *)w;
	const bool was = s->down;
	if(what == MOUSE_WHEEL){
		return;
	}
	s->down = what != MOUSE_RELEASED && inside(w, x, y);
	if(s->down != was){
		widget_changed(w);
	}
	if(what == MOUSE_RELEASED && was && inside(w, x, y)){
		press(w);
	}
}

static void button_measure(widget *w){
	w->least_width = widget_text_width(((struct simple *)w)->text) + 2 * (PAD + GAP);
	w->least_height = widget_font->height + 2 * PAD;
}

static void button_draw(const widget *w, const draw_picture *on){
	const struct simple *s = (const struct simple *)w;
	const draw_colour colour = s->down ? BUTTON_DOWN : BUTTON;
	const int x = (w->width - widget_text_width(s->text)) / 2, y = (w->height - (int)widget_font->height) / 2;
	draw_fill(on, 0, 0, w->width, w->height, colour);
	widget_text(w, on, x, y, s->text, INK, colour);
	widget_edge(on, 0, 0, w->width, w->height, LINE);
	if(widget_has_keys(w)){
		widget_edge(on, 1, 1, w->width - 2, w->height - 2, CHOSEN);
	}
}

static const struct kind button_kind = {
	.keys = true, .measure = button_measure, .draw = button_draw, .key = press_key, .mouse = press_mouse, .free = simple_free,
};

widget *widget_button(const char *text, widget_function pressed, void *data){
	return make(&button_kind, text, pressed, data);
}

static void tick_measure(widget *w){
	w->least_width = widget_font->height + GAP + widget_text_width(((struct simple *)w)->text);
	w->least_height = widget_font->height;
}

static void tick_draw(const widget *w, const draw_picture *on){
	const struct simple *s = (const struct simple *)w;
	const int size = widget_font->height, top = (w->height - size) / 2;
	draw_fill(on, 0, top, size, size, s->down ? BUTTON_DOWN : BOX);
	widget_edge(on, 0, top, size, size, widget_has_keys(w) ? CHOSEN : LINE);
	if(s->ticked){
		draw_fill(on, size / 4, top + size / 4, size - 2 * (size / 4), size - 2 * (size / 4), widget_usable(w) ? CHOSEN : FAINT);
	}
	widget_text(w, on, size + GAP, top, s->text, INK, PAPER);
}

static const struct kind tick_kind = {
	.keys = true, .measure = tick_measure, .draw = tick_draw, .key = press_key, .mouse = press_mouse, .free = simple_free,
};

widget *widget_tick(const char *text, bool ticked, widget_function changed, void *data){
	widget *w = make(&tick_kind, text, changed, data);
	if(w != NULL){
		((struct simple *)w)->ticked = ticked;
	}
	return w;
}

bool widget_ticked(const widget *tick){
	return ((const struct simple *)tick)->ticked;
}
