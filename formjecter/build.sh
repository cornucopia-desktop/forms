#!/bin/sh
# Builds build/formjecter.
set -eu
cd "$(dirname "$0")"
libs=..
mkdir -p build
# What --license prints: libforms, built in, is forms' own.
{
	printf 'formjecter: free software under the GNU General Public License, version 3, whose text follows.\n'
	printf 'The source is at https://github.com/cornucopia-desktop/forms.\n\n'
	cat ../LICENSE
} >build/NOTICES
${CC:-clang} -std=c23 -D_GNU_SOURCE -O2 -Wall -Wextra -I$libs/libforms/src formjecter.c $libs/libforms/src/forms.c $libs/libforms/src/system_posix.c -o build/formjecter
