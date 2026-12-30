#!/bin/sh
# Which player each controller is in BananaFront (ui/pause/players.h, which patch 0002 has its input.c ask).
#   sh system/tests/players-test.sh
set -eu
HERE=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
"${CC:-cc}" -std=gnu11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -I"$HERE/../../ui/pause" "$HERE/players-test.c" -o "$T/t"
"$T/t"
