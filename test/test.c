// SPDX-FileCopyrightText: 2026 Scott Parlane
// SPDX-License-Identifier: LGPL-3.0-only

// Windows with all sorts of widgets in them, used at random, with libge's part done here. After everything that happens, what
// a window has must be the same as if all of it was drawn again, and libge has to have been told about each pixel that
// changed. Before that, a small window is used as a person would, and has to do the right things

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../window.c"

static unsigned steps, most_steps, drawn, made, pressed;

static void failed(const char *why){
	printf("libwidget: FAIL: %s (after %u steps)\n", why, steps);
	exit(1);
}

static int between(int low, int high){
	return low + rand() % (high - low + 1);
}

static bool one_in(int times){
	return rand() % times == 0;
}

// ---- libge's part ----
struct fake {
	ge_window w;
	draw_colour *shown;
	int least_width, least_height;
	bool any;
};

static size_t bytes(const draw_picture *p){
	return (size_t)p->width * p->height * sizeof(draw_colour);
}

static bool fake_size(struct fake *f, u32 width, u32 height){
	if(width == 0 || height == 0 || width > 8192 || height > 8192) failed("a window has a size that it can't");
	free(f->w.picture.pixels);
	free(f->shown);
	f->w.picture = (draw_picture){ calloc((size_t)width * height, sizeof(draw_colour)), width, height, width };
	f->shown = calloc((size_t)width * height, sizeof(draw_colour));
	return true;
}

bool ge_open(void){
	return true;
}

void ge_screen(u32 *width, u32 *height){
	*width = 1024;
	*height = 768;
}

ge_window *ge_window_new(const char *title, u32 width, u32 height){
	struct fake *f = calloc(1, sizeof(*f));
	(void)title;
	fake_size(f, width, height);
	return &f->w;
}

void ge_window_free(ge_window *w){
	struct fake *f = (struct fake *)w;
	free(f->shown);
	free(w->picture.pixels);
	free(f);
}

void ge_title(ge_window *w, const char *title){
	(void)w;
	(void)title;
}

bool ge_size(ge_window *w, u32 width, u32 height){
	return fake_size((struct fake *)w, width, height);
}

void ge_limits(ge_window *w, u32 least_width, u32 least_height, u32 most_width, u32 most_height){
	struct fake *f = (struct fake *)w;
	f->least_width = least_width;
	f->least_height = least_height;
	if(most_width != 0 || most_height != 0) failed("it can't be any larger");
}

void ge_changed(ge_window *w, int x, int y, int width, int height){
	struct fake *f = (struct fake *)w;
	if(x < 0 || y < 0 || x + width > (int)w->picture.width || y + height > (int)w->picture.height) failed("it changed something outside of the window");
	for(int row = y; row < y + height; row++){
		memcpy(f->shown + (size_t)row * w->picture.width + x, w->picture.pixels + (size_t)row * w->picture.width + x, width * sizeof(draw_colour));
	}
}

static char copied[200];

bool ge_copy(const char *text, size_t length){
	if(length >= sizeof(copied)) return false;
	memcpy(copied, text, length);
	copied[length] = '\0';
	return true;
}

char *ge_paste(void){
	char *text = (rand() % 4 != 0) ? strdup(copied) : NULL;
	if(text != NULL && text[0] != '\0' && rand() % 4 == 0) text[rand() % strlen(text)] = '\n'; // (it's from anywhere)
	return text;
}

void ge_show(ge_window *w){
	struct fake *f = (struct fake *)w;
	drawn++;
	f->any = true;
	if(memcmp(f->shown, w->picture.pixels, bytes(&w->picture)) != 0) failed("something was drawn, and libge doesn't know");
}

// Is it all as it should be ?
static void check(widget_window *window){
	const draw_picture *on = &window->ge->picture;
	struct fake *f = (struct fake *)window->ge;
	draw_colour *is = malloc(bytes(on));
	memcpy(is, on->pixels, bytes(on));
	if(!f->any || any_changed(window->in)) failed("something wasn't drawn");
	const u32 width = on->width, height = on->height;
	place(window, width, height);
	if(on->width != width || on->height != height) failed("it isn't as large as it should be");
	if(window->menus != NULL){
		menus_draw(window->menus, on);
	}
	if(memcmp(is, on->pixels, bytes(on)) != 0){
		size_t at = 0;
		while(is[at] == on->pixels[at]) at++;
		printf("(at %u, %u of %u by %u)\n", (unsigned)(at % width), (unsigned)(at / width), (unsigned)width, (unsigned)height);
		failed("it would be different if it was all drawn again");
	}
	free(is);
	if(window->focus != NULL && !widget_usable(window->focus)) failed("something that's disabled has the keyboard");
}

static bool next_event(ge_event *e);

bool ge_wait(ge_event *e){
	for(widget_window *window = windows; window != NULL; window = window->next){
		check(window);
	}
	steps++;
	return next_event(e);
}

// ---- As a person would ----
static const struct {
	u8 key;
	char character;
	u32 modifiers;
} script[] = {
	{ KEY_A, 'h', 0 }, { KEY_A, 'o', 0 }, { KEY_LEFT, 0, 0 }, { KEY_A, 'e', 0 }, { KEY_A, 'l', 0 }, { KEY_A, 'l', 0 }, // hello
	{ KEY_HOME, 0, 0 }, { KEY_DELETE, 0, 0 }, { KEY_A, 'J', 0 }, { KEY_END, 0, 0 }, { KEY_BACKSPACE, '\b', 0 }, { KEY_A, 'y', 0 }, // Jelly
	{ KEY_ENTER, '\n', 0 },
	{ KEY_TAB, '\t', 0 }, { KEY_SPACE, ' ', 0 }, // the tick
	{ KEY_TAB, '\t', 0 }, { KEY_DOWN, 0, 0 }, { KEY_DOWN, 0, 0 }, { KEY_DOWN, 0, 0 }, { KEY_UP, 0, 0 }, // the second in the list
	{ KEY_TAB, '\t', 0 }, { KEY_TAB, '\t', SESSION_MODIFIER_SHIFT }, { KEY_ENTER, '\n', 0 }, // (there and back)
	{ KEY_END, 0, 0 }, { KEY_ENTER, '\n', 0 }, // the last
	{ KEY_ESCAPE, 27, 0 }, // the button
	{ KEY_F1 + 9, 0, 0 }, { KEY_RIGHT, 0, 0 }, { KEY_DOWN, 0, 0 }, { KEY_ENTER, '\n', 0 }, // the second item of the second menu
};
static size_t script_at = 0;
static char done[200];
static bool person = true;

static void note(widget *w, void *data){
	(void)w;
	strcat(done, data);
}

static void note_entry(widget *w, void *data){
	(void)data;
	strcat(done, widget_entry_text(w));
	strcat(done, ".");
}

static void note_tick(widget *w, void *data){
	(void)data;
	strcat(done, widget_ticked(w) ? "tick." : "none.");
}

static void note_list(widget *w, void *data){
	(void)data;
	strcat(done, widget_list_text(w, widget_list_chosen(w)));
	strcat(done, ".");
	const draw_picture *on = &widget_window_of(w)->ge->picture; // (and it can be seen)
	int chosen = 0;
	for(int y = w->y; y < w->y + w->height; y++){
		for(int x = w->x; x < w->x + w->width; x++) chosen += on->pixels[(size_t)y * on->row + x] == CHOSEN;
	}
	if(chosen < w->width * 8) failed("what's chosen in a list can't be seen");
}

static void try_as_a_person(void){
	static char one[] = "ONE.", two[] = "TWO.", button[] = "BUTTON.";
	widget *box = widget_rows(), *list = widget_list(20, 3, NULL, note_list, NULL), *press = widget_button("Press", note, button), *menus = widget_menus();
	for(int i = 1; i < 9; i++){
		char text[20];
		snprintf(text, sizeof(text), "line %d", i);
		widget_list_add(list, text);
	}
	widget_menu_item(widget_menu(menus, "File"), "One", note, one);
	widget_menu_item(widget_menu_item(widget_menu(menus, "Other"), "One", note, one), "Two", note, two);
	widget_add(box, menus);
	widget_add(box, widget_entry("", 5, NULL, note_entry, NULL));
	widget_add(box, widget_tick("A tick", false, note_tick, NULL));
	widget_add(box, widget_grow(list, true, true));
	widget_add(box, press);
	widget_window *window = widget_window_new("A person's", box);
	if(window == NULL) failed("there isn't a window");
	widget_window_escape(window, press);
	if(!widget_run()) failed("it lost the session");
	if(strcmp(done, "Jelly.tick.line 2.line 8.BUTTON.TWO.") != 0){
		printf("%s\n", done);
		failed("it didn't do what it was asked");
	}
}

// ---- At random ----
static const char *some_text(void){
	static char text[60];
	const int length = one_in(5) ? between(0, 50) : between(1, 12);
	for(int i = 0; i < length; i++) text[i] = between(' ', '~');
	text[length] = '\0';
	return text;
}

static void something(widget *w, void *data);
static void make_window(void);

static widget *make(int deep){
	widget *w = NULL;
	switch(between(deep > 3 ? 2 : 0, 9)){
		case 0: case 1:
			w = one_in(2) ? widget_rows() : widget_columns();
			for(int i = between(0, 5); i > 0; i--) widget_add(w, make(deep + 1));
			break;
		case 2: w = widget_label(some_text()); break;
		case 3: w = widget_button(some_text(), something, NULL); break;
		case 4: w = widget_tick(some_text(), one_in(2), something, NULL); break;
		case 5: w = widget_entry(some_text(), between(1, 20), something, something, NULL); break;
		case 6: case 7:
			w = widget_list(between(1, 20), between(1, 6), something, something, NULL);
			for(int i = between(0, 20); i > 0; i--) widget_list_add(w, some_text());
			break;
		case 8:
			w = widget_menus();
			for(int i = between(0, 3); i > 0; i--){
				widget_menu(w, some_text());
				for(int j = between(0, 5); j > 0; j--) widget_menu_item(w, some_text(), something, NULL);
			}
			break;
		case 9: w = widget_space(); break;
	}
	if(w->kind != &menus_kind && one_in(2)) widget_grow(w, one_in(2), one_in(2));
	return w;
}

static void make_window(void){
	widget *box = one_in(4) ? widget_columns() : widget_rows();
	for(int i = between(3, 7); i > 0; i--) widget_add(box, make(1));
	if(widget_window_new("One of them", box) == NULL) failed("there isn't a window");
	made++;
}

static widget *any_of(widget *in){
	widget *w = in;
	for(int i = between(0, 30); i > 0; i--){
		w = (w->first != NULL) ? w->first : (w->next != NULL && w != in) ? w->next : (w->parent != NULL && w != in && w->parent->next != NULL && w->parent != in) ? w->parent->next : in;
	}
	return w;
}

// Whatever a program could do when it's called
static void something(widget *w, void *data){
	widget_window *window = widget_window_of(w);
	(void)data;
	pressed++;
	if(window == NULL || window->dead) failed("it isn't in a window");
	widget *other = any_of(window->in);

	switch(between(0, 5)){
		case 0: widget_enable(other, one_in(2)); break;
		case 1: widget_focus(other); break;
		case 2: if(one_in(30)) widget_window_free(window); break;
		case 3: if(one_in(30)) make_window(); break;
		case 4: widget_window_title(window, some_text()); break;
		case 5: if(other->kind->free != NULL && !other->kind->keys && other->kind->place == NULL && other->kind->mouse == NULL) widget_label_set(other, some_text()); break;
	}
	// (the one that it's about has a known sort)
	if(w->kind->place != NULL && widget_has_keys(w)){
		static const struct kind *list, *entry;
		if(list == NULL){
			widget *l = widget_list(1, 1, NULL, NULL, NULL), *e = widget_entry("", 1, NULL, NULL, NULL);
			list = l->kind;
			entry = e->kind;
			widget_free(l);
			widget_free(e);
		}
		if(w->kind == list){
			if(one_in(20)) widget_list_clear(w);
			else if(one_in(3)) widget_list_add(w, some_text());
			else if(one_in(5)) widget_list_choose(w, between(-3, 30));
			if(widget_list_chosen(w) >= 0 && widget_list_text(w, widget_list_chosen(w)) == NULL) failed("a line that there isn't is chosen");
		}else if(w->kind == entry && one_in(10)){
			widget_entry_set(w, some_text());
		}
	}
}

static bool next_event(ge_event *e){
	memset(e, 0, sizeof(*e));
	if(person){
		if(script_at == sizeof(script) / sizeof(script[0])){
			e->type = GE_CLOSE;
		}else{
			e->type = GE_KEY;
			e->pressed = true;
			e->key = script[script_at].key;
			e->character = script[script_at].character;
			e->modifiers = script[script_at++].modifiers;
		}
		e->window = windows->ge;
		return true;
	}
	if(steps >= most_steps){
		return false;
	}
	widget_window *window = windows;
	while(window->next != NULL && one_in(2)) window = window->next;
	static const u8 keys[] = {
		KEY_TAB, KEY_TAB, KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN, KEY_HOME, KEY_END, KEY_PAGE_UP, KEY_PAGE_DOWN, KEY_DELETE, KEY_ESCAPE, KEY_F1 + 9, KEY_F1,
	};
	e->window = window->ge;
	e->x = between(-20, window->ge->picture.width + 20);
	e->y = between(-20, window->ge->picture.height + 20);
	static int last_x, last_y;
	if(one_in(2)){ // (or most of it would miss)
		const widget *w = any_of(window->in);
		e->x = w->x + between(0, w->width);
		e->y = w->y + between(0, w->height);
	}else if(one_in(2)){ // a click, or a short drag
		e->x = last_x + between(-2, 2);
		e->y = last_y + (one_in(3) ? between(-40, 40) : 0);
	}
	last_x = e->x;
	last_y = e->y;
	e->pressed = one_in(2);
	e->again = one_in(10);
	switch(between(0, 11)){
		case 0: case 1: case 2:
			e->type = GE_KEY;
			e->key = keys[between(0, sizeof(keys) - 1)];
			e->character = (e->key == KEY_TAB) ? '\t' : (e->key == KEY_ESCAPE) ? 27 : 0;
			e->modifiers = one_in(4) ? (u32)between(0, 63) : 0;
			break;
		case 3: case 4:
			e->type = GE_KEY;
			if(one_in(6)){
				e->key = one_in(2) ? KEY_C : KEY_V;
				e->modifiers = SESSION_MODIFIER_CTRL;
				break;
			}
			e->character = one_in(4) ? '\n' : one_in(4) ? '\b' : between(' ', '~');
			e->key = KEY_A;
			break;
		case 5: case 6: case 7: e->type = GE_BUTTON; e->button = one_in(9); break;
		case 8: e->type = GE_MOVE; break;
		case 9: e->type = GE_WHEEL; e->y = between(-5, 5) * 60 * (one_in(50) ? 100000 : 1); break;
		case 10:
			e->type = one_in(3) ? GE_SIZE : GE_KEYBOARD;
			e->x = between(1, 900);
			e->y = between(1, 700);
			break;
		case 11:
			e->type = one_in(100) ? GE_CLOSE : one_in(2) ? GE_GONE : GE_OTHER;
			if(e->type == GE_OTHER) e->window = NULL;
			break;
	}
	return true;
}

int main(int argc, char **argv){
	if(argc != 3 || !widget_open()) return 2;
	srand(atoi(argv[1]));
	try_as_a_person();
	person = false;
	steps = 0;
	most_steps = atoi(argv[2]);
	while(steps < most_steps){
		make_window();
		widget_run();
	}
	if(windows != NULL || drawn == 0 || pressed == 0) failed("nothing was tried, or a window is left");
	printf("libwidget: PASS (%u windows, drawn %u times, and %u things were done)\n", made, drawn, pressed);
	return 0;
}
