#!/bin/sh
# SPDX-FileCopyrightText: 2026 Scott Parlane
# SPDX-License-Identifier: LGPL-3.0-only
# go.sh INCLUDE LIBDRAW WORK [SEED [TIMES]]: build the test, and run it. It's for Linux. INCLUDE is lib's include directory,
# LIBDRAW is libdraw's, and WORK is where to put it all
set -eu
here=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$3/include/sys"
cp "$here/types.h" "$3/include/sys/"
fonts=
for size in 8x16 12x24 16x32; do
	awk -f "$2/font.awk" "$2/font/spleen-$size.bdf" > "$3/font_$size.c"
	fonts="$fonts $3/font_$size.c"
done
# shellcheck disable=SC2086 # (they're separate files)
gcc -std=gnu99 -O1 -g -Wall -Wextra -Wshadow -Wvla -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
	-I"$3/include" -I"$here/.." -I"$2" -idirafter "$1" -o "$3/test" "$here/test.c" "$2/picture.c" "$2/text.c" $fonts \
	"$here/../widget.c" "$here/../simple.c" "$here/../entry.c" "$here/../list.c" "$here/../menu.c"
"$3/test" "${4:-1}" "${5:-20000}" > "$3/log" || { tail -n 20 "$3/log"; exit 1; }
tail -n 1 "$3/log"
