# libwidget: what windows are made of, with libge and libdraw. (It's not a shared library: it's small)
C_CODE = widget.c window.c simple.c entry.c list.c menu.c
CLEAN = libwidget.a

all: libwidget.a

LIB_NAME = libwidget

INSTALL_LIBS = libwidget.a

# (graphics/widget.h is in lib)
CFLAGS += $(LIBC_CFLAGS)

include $(BUILD_HELPERS)/Makefile.common
