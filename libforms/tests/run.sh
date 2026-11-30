#!/bin/sh
# Builds and runs the tests in a temporary folder.
set -eu
cd "$(dirname "$0")"
folder=$(mktemp -d)
trap 'rm -rf "$folder"' EXIT
${CC:-clang} -std=c23 -D_GNU_SOURCE -O2 -Wall -Wextra -fsanitize=address,undefined -I../src path.c ../src/forms.c -o "$folder/path"
"$folder/path" "$folder"
