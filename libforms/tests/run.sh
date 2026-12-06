#!/bin/sh
# Builds and runs the tests in a temporary folder.
set -eu
cd "$(dirname "$0")"
folder=$(mktemp -d)
trap 'rm -rf "$folder"' EXIT
for test in path read; do
	${CC:-clang} -std=c23 -D_GNU_SOURCE -O2 -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=all \
		-I../src "$test.c" ../src/forms.c ../src/system_posix.c -o "$folder/$test"
done
"$folder/path" "$folder"
"$folder/read"
