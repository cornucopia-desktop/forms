#!/bin/sh
# formjecter: --install writes the binary and its built-in config, never over the user's, and
# --uninstall takes both away; with no config it applies the built-in one and writes nothing. An inject form puts a
# value from another forms file, times :times or as it is, into each matching line of a program's
# config and leaves the rest; a file with no such line, or a product that is no finite number, is
# left as it is, and that is said. Builds formjecter first.
set -eu
cd "$(dirname "$0")"
../build.sh
formjecter=$(pwd)/../build/formjecter
home=$(mktemp -d)
trap 'rm -rf "$home"' EXIT
config=$home/config
failures=0

check() {
	if ! eval "$1"; then
		echo "FAIL $2"
		failures=$((failures + 1))
	fi
}

run() {
	HOME=$home XDG_CONFIG_HOME=$config "$formjecter" || true
}

write() {
	mkdir -p "$(dirname "$1")"
	printf '%s' "$2" >"$1"
}

run >/dev/null
check '[ ! -e "$config/formjecter" ]' "with no config, formjecter applies its built-in one and writes nothing"

installed() {
	HOME=$home XDG_CONFIG_HOME=$config "$formjecter" "$1" >/dev/null || true
}
installed --install
check '[ -x "$home/.local/bin/formjecter" ] && cmp -s "$formjecter" "$home/.local/bin/formjecter" && grep -q "formjecter --install" "$config/formjecter/formjecter.conf"' \
	"--install writes the binary to ~/.local/bin and the built-in config to the config home"
write "$config/formjecter/formjecter.conf" '; mine
'
installed --install
check '[ "$(cat "$config/formjecter/formjecter.conf")" = "; mine" ]' "--install leaves a config that is there as it is"
installed --uninstall
check '[ ! -e "$home/.local/bin/formjecter" ] && [ ! -e "$config/formjecter" ]' \
	"--uninstall removes the binary and the config folder"

write "$config/desktop/look.conf" '(look :cells 20 :theme "/x/nord.yaml")
'
write "$config/formjecter/formjecter.conf" '(inject :file "~/.config/foot/foot.ini" :line "font=Iosevka:pixelsize=$"
  :value (from "~/.config/desktop/look.conf" :cells) :times 0.8)
(inject :file "~/.config/foot/foot.ini" :line "include=$"
  :value (from "~/.config/desktop/look.conf" :theme))
(inject :file "~/.config/other.ini" :line "size=$" :value 3)
'
write "$config/foot/foot.ini" '[main]
include=old.ini
font=Iosevka:pixelsize=12
pad=8x8
'
write "$config/other.ini" 'colour=red
'
said=$(run)
check 'grep -qx "font=Iosevka:pixelsize=16" "$config/foot/foot.ini" && grep -qx "pad=8x8" "$config/foot/foot.ini"' \
	"the matching line takes the value times :times; the other lines stay"
check '[ "$(head -2 "$config/foot/foot.ini")" = "[main]
include=/x/nord.yaml" ]' "without :times, a text value goes in as it is"
check '[ "$(cat "$config/other.ini")" = "colour=red" ] && echo "$said" | grep -qF "no line like size=\$"' \
	"a file with no matching line is left as it is, and formjecter says so"

write "$config/formjecter/formjecter.conf" '(inject :file "~/.config/size.ini" :line "a=$" :value inf :times 2)
(inject :file "~/.config/size.ini" :line "b=$" :value 1e300 :times 1e300)
(inject :file "~/.config/size.ini" :line "c=$" :value " 5" :times 2)
'
write "$config/size.ini" 'a=1
b=1
c=1
'
said=$(run)
check '[ "$(cat "$config/size.ini")" = "a=1
b=1
c=1" ] && [ "$(echo "$said" | grep -c ":times needs a number")" = 3 ]' \
	"a :value or :times that is no finite number, or whose product is none, leaves the file as it is, said"

if [ "$failures" -gt 0 ]; then
	echo "$failures failed"
	exit 1
fi
echo "all passed"
