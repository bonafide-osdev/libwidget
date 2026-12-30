# libwidget

What windows are usually made of: labels, buttons, boxes to tick, lines to type in, lists and menus, and rows and columns to
put them in. `graphics/widget.h`, in `lib`, says what there is.

    widget *box = widget_rows();
    widget_add(box, widget_label("Hello"));
    widget_add(box, widget_button("Close", close_it, NULL));
    if(widget_window_new("An example", box) != NULL){
        widget_run();
    }

Tab goes to the next one, and space or enter presses it. F10 opens the first menu.

It's under the LGPLv3 (see `LICENSES`). `test/go.sh` tries it on Linux.
