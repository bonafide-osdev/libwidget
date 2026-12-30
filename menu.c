//              ---- menu.c ----
// this source code (making up part of the library for widgets)
// is copyright 2026 Scott Parlane
// SPDX-License-Identifier: LGPL-3.0-only

// A row of menus. The one that's open is drawn over the rest of the window, and gets all of its keys and the mouse

#include "stdlib.h"
#include "con/keys.h"

#include "libwidget.h"

struct item {
	struct item *next;
	char *text;
	widget_function pressed;
	void *data;
};

struct menu {
	struct menu *next;
	char *title;
	struct item *items;
};

struct menus {
	widget w;
	struct menu *menus;
	struct menu *open; // (NULL: none is)
	int chosen; // which of its items (-1: none)
};

static struct menus *menus_of(widget *w){
	return (struct menus *)w;
}

static void menus_free(widget *w){
	struct menu *next_menu;
	struct item *next;
	for(struct menu *m = menus_of(w)->menus; m != NULL; m = next_menu){
		next_menu = m->next;
		for(struct item *i = m->items; i != NULL; i = next){
			next = i->next;
			free(i->text);
			free(i);
		}
		free(m->title);
		free(m);
	}
}

static int title_width(const struct menu *m){
	return widget_text_width(m->title) + 2 * GAP;
}

static void menus_measure(widget *w){
	for(const struct menu *m = menus_of(w)->menus; m != NULL; m = m->next){
		w->least_width += title_width(m);
	}
	w->least_height = widget_font->height + 2 * PAD;
}

static int title_x(const struct menus *ms, const struct menu *which){
	int x = 0;
	for(const struct menu *m = ms->menus; m != which; m = m->next){
		x += title_width(m);
	}
	return x;
}

static void menus_draw_titles(const widget *w, const draw_picture *on){
	const struct menus *ms = (const struct menus *)w;
	for(const struct menu *m = ms->menus; m != NULL; m = m->next){
		const int x = title_x(ms, m);
		const bool open = m == ms->open;
		if(open){
			draw_fill(on, x, 0, title_width(m), w->height, CHOSEN);
		}
		widget_text(w, on, x + GAP, PAD, m->title, open ? CHOSEN_INK : INK, open ? CHOSEN : PAPER);
	}
}

// ---- The one that's open ----
struct box {
	int x, y, width, height, row;
};

static struct box box_of(const struct menus *ms){
	struct box b = { ms->w.x + title_x(ms, ms->open), ms->w.y + ms->w.height, title_width(ms->open), 2, widget_font->height + PAD };
	for(const struct item *i = ms->open->items; i != NULL; i = i->next){
		const int width = widget_text_width(i->text) + 2 * GAP;
		b.width = (width > b.width) ? width : b.width;
		b.height += b.row;
	}
	return b;
}

static struct item *item_number(const struct menus *ms, int which){
	struct item *i = (which >= 0) ? ms->open->items : NULL;
	while(i != NULL && which-- > 0){
		i = i->next;
	}
	return i;
}

void menus_draw(const widget *w, const draw_picture *on){
	const struct menus *ms = (const struct menus *)w;
	const struct box b = box_of(ms);
	int which = 0;
	draw_fill(on, b.x, b.y, b.width, b.height, BOX);
	for(const struct item *i = ms->open->items; i != NULL; i = i->next, which++){
		const int top = b.y + 1 + which * b.row;
		const draw_colour behind = (which == ms->chosen) ? CHOSEN : BOX;
		draw_fill(on, b.x, top, b.width, b.row, behind);
		widget_text(w, on, b.x + GAP, top + PAD / 2, i->text, (which == ms->chosen) ? CHOSEN_INK : INK, behind);
	}
	widget_edge(on, b.x, b.y, b.width, b.height, LINE);
}

static void open_menu(struct menus *ms, struct menu *m, int chosen){
	ms->open = m;
	ms->chosen = chosen;
	ms->w.window->menus = (m != NULL) ? &ms->w : NULL;
	widget_resized(&ms->w); // (what was behind it has to be drawn)
}

void menus_close(widget *w){
	open_menu(menus_of(w), NULL, -1);
}

void menus_open_first(widget *w){
	for(; w != NULL && w->window->menus == NULL; w = w->next){
		if(w->kind == &menus_kind && menus_of(w)->menus != NULL && widget_usable(w)){
			open_menu(menus_of(w), menus_of(w)->menus, 0);
		}else{
			menus_open_first(w->first);
		}
	}
}

static void press(struct menus *ms, int which){
	const struct item *i = item_number(ms, which);
	menus_close(&ms->w);
	if(i != NULL && i->pressed != NULL){
		i->pressed(&ms->w, i->data);
	}
}

static int count_items(const struct menus *ms){
	int count = 0;
	for(const struct item *i = ms->open->items; i != NULL; i = i->next){
		count++;
	}
	return count;
}

bool menus_key(widget *w, const ge_event *e){
	struct menus *ms = menus_of(w);
	const int count = count_items(ms);
	if(e->key == KEY_ESCAPE){
		menus_close(w);
	}else if(e->character == '\n' && !e->again){
		press(ms, ms->chosen);
	}else if((e->key == KEY_UP || e->key == KEY_DOWN) && count > 0){
		ms->chosen = (e->key == KEY_DOWN) ? (ms->chosen + 1) % count : (ms->chosen <= 0) ? count - 1 : ms->chosen - 1;
		widget_changed(w);
	}else if(e->key == KEY_RIGHT){
		open_menu(ms, (ms->open->next != NULL) ? ms->open->next : ms->menus, 0);
	}else if(e->key == KEY_LEFT){
		struct menu *m = ms->menus; // (the one before it, or the last)
		while(m->next != NULL && m->next != ms->open){
			m = m->next;
		}
		open_menu(ms, m, 0);
	}
	return true;
}

static struct menu *title_at(const struct menus *ms, int x, int y){
	x -= ms->w.x;
	if(y < ms->w.y || y >= ms->w.y + ms->w.height || x < 0){
		return NULL;
	}
	struct menu *m = ms->menus;
	while(m != NULL && x >= title_width(m)){
		x -= title_width(m);
		m = m->next;
	}
	return m;
}

void menus_mouse(widget *w, enum mouse what, int x, int y){
	struct menus *ms = menus_of(w);
	const struct box b = box_of(ms);
	const bool in = x >= b.x && x < b.x + b.width && y > b.y && y < b.y + b.height - 1;
	const int which = in ? (y - b.y - 1) / b.row : -1;
	struct menu *title = title_at(ms, x, y);
	if(what == MOUSE_WHEEL){
		return;
	}
	if(what == MOUSE_MOVED){
		if(title != NULL && title != ms->open){
			open_menu(ms, title, -1);
		}else if(which != ms->chosen && in){
			ms->chosen = which;
			widget_changed(w);
		}
	}else if(what == MOUSE_RELEASED){
		if(in){
			press(ms, which);
		}
	}else if(!in && (title == NULL || title == ms->open)){ // (pressed anywhere else, or on its title again)
		menus_close(w);
	}
}

static void title_mouse(widget *w, enum mouse what, int x, int y){
	struct menus *ms = menus_of(w);
	struct menu *m = title_at(ms, x + w->x, y + w->y);
	if(what == MOUSE_PRESSED && m != NULL){
		w->window->mouse = NULL; // (it's the menu's now)
		open_menu(ms, m, -1);
	}
}

const struct kind menus_kind = {
	.measure = menus_measure, .draw = menus_draw_titles, .mouse = title_mouse, .free = menus_free,
};

widget *widget_menus(void){
	return widget_grow(widget_make(sizeof(struct menus), &menus_kind, NULL, NULL), true, false);
}

widget *widget_menu(widget *menus, const char *title){
	struct menu *m = (menus != NULL) ? calloc(1, sizeof(*m)) : NULL;
	if(m == NULL || (m->title = widget_copy(title)) == NULL){
		free(m);
		widget_free(menus);
		return NULL;
	}
	struct menu **last = &menus_of(menus)->menus;
	while(*last != NULL){
		last = &(*last)->next;
	}
	*last = m;
	widget_resized(menus);
	return menus;
}

widget *widget_menu_item(widget *menus, const char *text, widget_function pressed, void *data){
	struct item *i = (menus != NULL && menus_of(menus)->menus != NULL) ? calloc(1, sizeof(*i)) : NULL;
	if(i == NULL || (i->text = widget_copy(text)) == NULL){
		free(i);
		widget_free(menus);
		return NULL;
	}
	i->pressed = pressed;
	i->data = data;
	struct menu *m = menus_of(menus)->menus;
	while(m->next != NULL){
		m = m->next;
	}
	struct item **last = &m->items;
	while(*last != NULL){
		last = &(*last)->next;
	}
	*last = i;
	return menus;
}
