#!/bin/sh
# Builds the library the Odin binding src/forms.odin links: build/libforms.a, or build/forms.lib on Windows (MSYS or
# Git Bash, with clang and llvm-ar).
set -eu
cd "$(dirname "$0")"
mkdir -p build
case "$(uname -s)" in
MINGW* | MSYS* | CYGWIN*) system=windows archiver=llvm-ar library=build/forms.lib ;;
*) system=posix archiver=ar library=build/libforms.a ;;
esac
${CC:-clang} -std=c23 -D_GNU_SOURCE -O2 -Wall -Wextra -c src/forms.c -o build/forms.o
${CC:-clang} -std=c23 -D_GNU_SOURCE -O2 -Wall -Wextra -c "src/system_$system.c" -o build/system.o
rm -f "$library"
$archiver rcs "$library" build/forms.o build/system.o
