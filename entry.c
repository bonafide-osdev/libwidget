//              ---- entry.c ----
// this source code (making up part of the library for widgets)
// is copyright 2026 Scott Parlane
// SPDX-License-Identifier: LGPL-3.0-only

// A line to type in

#include "stdlib.h"
#include "string.h"
#include "con/keys.h"

#include "libwidget.h"

struct entry {
	widget w;
	widget_function entered;
	char *text;
	int length, room; // (room is without the 0 at the end)
	int cursor;
	int from; // the first character that can be seen
	int columns;
	int placed; // how wide it was
};

static struct entry *entry_of(widget *w){
	return (struct entry *)w;
}

static void entry_free(widget *w){
	free(entry_of(w)->text);
}

static void entry_measure(widget *w){
	w->least_width = entry_of(w)->columns * widget_font->width + 2 * PAD;
	w->least_height = widget_font->height + 2 * PAD;
}

// The cursor can always be seen
static void show_cursor(struct entry *e){
	const int seen = (e->w.width - 2 * PAD) / (int)widget_font->width;
	if(e->cursor < e->from){
		e->from = e->cursor;
	}else if(seen > 0 && e->cursor > e->from + seen - 1){
		e->from = e->cursor - seen + 1; // (it needs a place after the last)
	}
	widget_changed(&e->w);
}

static void entry_place(widget *w){
	struct entry *e = entry_of(w);
	if(w->width != e->placed){ // (or it would move when nothing's happened to it)
		e->from = 0;
		e->placed = w->width;
	}
	show_cursor(e);
}

static void entry_draw(const widget *w, const draw_picture *on){
	const struct entry *e = (const struct entry *)w;
	const bool keys = widget_has_keys(w);
	draw_fill(on, 0, 0, w->width, w->height, BOX);
	if(w->width > 2 * PAD && w->height > 2 * PAD){
		const draw_picture part = { on->pixels + (size_t)PAD * on->row + PAD, w->width - 2 * PAD, w->height - 2 * PAD, on->row };
		widget_text(w, &part, 0, 0, e->text + e->from, INK, BOX);
		if(keys){
			draw_fill(&part, (e->cursor - e->from) * widget_font->width, 0, 2, widget_font->height, INK);
		}
	}
	widget_edge(on, 0, 0, w->width, w->height, keys ? CHOSEN : LINE);
}

static bool make_room(struct entry *e, int length){
	if(length > e->room){
		char *more = realloc(e->text, 2 * length + 1);
		if(more == NULL){
			return false;
		}
		e->text = more;
		e->room = 2 * length;
	}
	return true;
}

static void take_out(struct entry *e, int which){
	memmove(e->text + which, e->text + which + 1, e->length - which); // (and the 0)
	e->length--;
}

static void insert(struct entry *e, const char *text){
	const int length = strlen(text);
	if(make_room(e, e->length + length)){
		memmove(e->text + e->cursor + length, e->text + e->cursor, e->length - e->cursor + 1);
		memcpy(e->text + e->cursor, text, length);
		e->cursor += length;
		e->length += length;
	}
}

// Only the first line of it. false: there's nothing to put there
static bool paste(struct entry *e){
	char *what = ge_paste();
	int length = 0;
	while(what != NULL && what[length] >= ' ' && what[length] <= '~'){
		length++;
	}
	if(length > 0){
		what[length] = '\0';
		insert(e, what);
	}
	free(what);
	return length > 0;
}

static bool entry_key(widget *w, const ge_event *event){
	struct entry *e = entry_of(w);
	const char c = event->character;
	bool changed = false;
	if(c == '\n'){
		if(!event->again){
			widget_do(w, e->entered);
		}
		return true;
	}else if(c == '\b'){
		if(e->cursor > 0){
			take_out(e, --e->cursor);
			changed = true;
		}
	}else if(c >= ' ' && c <= '~'){
		const char one[] = { c, '\0' };
		insert(e, one);
		changed = true;
	}else if((event->modifiers & SESSION_MODIFIER_CTRL) && event->key == KEY_C){
		ge_copy(e->text, e->length);
		return true;
	}else if((event->modifiers & SESSION_MODIFIER_CTRL) && event->key == KEY_V){
		changed = paste(e);
	}else if(event->key == KEY_DELETE){
		if(e->cursor < e->length){
			take_out(e, e->cursor);
			changed = true;
		}
	}else if(event->key == KEY_LEFT){
		e->cursor -= (e->cursor > 0) ? 1 : 0;
	}else if(event->key == KEY_RIGHT){
		e->cursor += (e->cursor < e->length) ? 1 : 0;
	}else if(event->key == KEY_HOME){
		e->cursor = 0;
	}else if(event->key == KEY_END){
		e->cursor = e->length;
	}else{
		return false;
	}
	show_cursor(e);
	if(changed){
		widget_do(w, w->done);
	}
	return true;
}

static void entry_mouse(widget *w, enum mouse what, int x, int y){
	struct entry *e = entry_of(w);
	(void)y;
	if(what == MOUSE_PRESSED){
		const int at = e->from + (x - PAD + (int)widget_font->width / 2) / (int)widget_font->width;
		e->cursor = (at < e->from) ? e->from : (at > e->length) ? e->length : at;
		show_cursor(e);
	}
}

static const struct kind entry_kind = {
	.keys = true, .measure = entry_measure, .place = entry_place, .draw = entry_draw, .key = entry_key, .mouse = entry_mouse,
	.free = entry_free,
};

widget *widget_entry(const char *text, int columns, widget_function changed, widget_function entered, void *data){
	struct entry *e = widget_make(sizeof(*e), &entry_kind, changed, data);
	if(e != NULL && (e->text = widget_copy(text)) == NULL){
		free(e);
		return NULL;
	}
	if(e != NULL){
		e->entered = entered;
		e->length = e->room = e->cursor = strlen(text);
		e->columns = columns;
	}
	return (e != NULL) ? &e->w : NULL;
}

const char *widget_entry_text(const widget *entry){
	return ((const struct entry *)entry)->text;
}

void widget_entry_set(widget *entry, const char *text){
	struct entry *e = entry_of(entry);
	const int length = strlen(text);
	if(make_room(e, length)){
		memmove(e->text, text, length + 1);
		e->length = e->cursor = length;
		e->from = 0;
		show_cursor(e);
	}
}
