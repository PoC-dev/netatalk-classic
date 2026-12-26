#!/bin/sh
# The ad command: ls, cp, mv, rm, find on volumes with all kinds of storage for
# extended attributes, with and without AppleDouble files.

. "${srcdir:-.}/lib.sh"

AD=$top/test/t_ad
DBD=$top/src/cnid_dbd/dbd
[ -x "$AD" ] || skip "built without ad"
long="this file has a very long name with more than 30 characters.txt"

# dbd wants to be root
if fakeroot true 2>/dev/null; then
	dbd() { fakeroot "$DBD" "$@"; }
else
	echo "no fakeroot, dbd not tested"
	dbd() { false; }
fi

mode() {
	ls -ld "$1" | cut -c1-10
}

entry() {
	"$AD" ls -l "$1" 2>/dev/null | grep " $2\$"
}

# an extended attribute as afpd stores it: header "adEA", version 1, one entry
put_ea() {
	case $ea in
	AD)
		mkdir -p "$1/.AppleDouble"
		printf 'adEA\000\001\000\001\000\000\000\003note\000' \
			>"$1/.AppleDouble/$2::EA"
		printf 'abc' >"$1/.AppleDouble/$2::EA::note"
		;;
	SYS)
		setfattr -n user.note -v abc "$1/$2"
		;;
	esac
}

has_ea() {
	case $ea in
	AD)
		[ -f "$1/.AppleDouble/$2::EA" ] &&
		    [ "$(cat "$1/.AppleDouble/$2::EA::note")" = abc ]
		;;
	SYS)
		[ "$(getfattr --only-values -n user.note "$1/$2")" = abc ]
		;;
	esac
}

all() {
	v=$T/$ea$noad
	t="$ea $noad:"
	mkdir "$v"
	volume "$v" $ea "$noad"
	cd "$v" || exit 99
	mkdir A B N D
	echo data >A/s.txt
	chmod 640 A/s.txt
	echo long >"A/$long"
	echo in >D/in.txt
	echo out >"$T/outside.txt"
	echo private >"$T/private.txt"
	chmod 600 "$T/private.txt"
	[ -n "$noad" ] || dbd -r "$v" >/dev/null 2>&1
	sidecars=
	[ ! -f A/.AppleDouble/s.txt ] || sidecars=1
	put_ea A s.txt

	ok "$t ls" run "$AD" ls -l A
	before=$(entry A s.txt)
	ok "$t mv" run "$AD" mv A/s.txt B/
	ok "$t mv moved it" test -f B/s.txt
	ok "$t mv removed the source" absent A/s.txt
	ok "$t mv keeps the mode" same "$(mode B/s.txt)" "-rw-r-----"
	ok "$t mv moves attributes" has_ea B s.txt
	if [ -n "$sidecars" ]; then
		ok "$t mv moves AppleDouble" test -f B/.AppleDouble/s.txt
		ok "$t mv leaves no AppleDouble" absent A/.AppleDouble/s.txt
		ok "$t mv keeps the ID" same "$(entry B s.txt)" "$before"
	fi
	ok "$t mv long name" run "$AD" mv "A/$long" B/
	ok "$t mv long name moved it" test -f "B/$long"
	ok "$t mv renames" run "$AD" mv B/s.txt B/t.txt
	ok "$t mv renamed it" test -f B/t.txt
	ok "$t mv folder" run "$AD" mv D B/
	ok "$t mv folder moved it" test -f B/D/in.txt
	ok "$t mv missing file" fails "$AD" mv A/nope B/
	ok "$t cp" run "$AD" cp B/t.txt N/c.txt
	ok "$t cp copied the data" same "$(cat N/c.txt)" data
	ok "$t cp copies attributes" has_ea N c.txt
	ok "$t cp -R" run "$AD" cp -R B/D N/
	ok "$t cp -R copied it" test -f N/D/in.txt
	ok "$t mv into the volume" run "$AD" mv "$T/outside.txt" A/
	ok "$t mv into the volume moved it" same "$(cat A/outside.txt)" out
	ok "$t mv out of the volume" run "$AD" mv B/t.txt "$T/out.txt"
	ok "$t mv out of the volume moved it" same "$(cat "$T/out.txt")" data
	ok "$t mv out of the volume removed it" absent B/t.txt
	run "$AD" find -v "$v" c.txt
	ok "$t find" grep -q N/c.txt "$T/log"
	ok "$t rm" run "$AD" rm N/c.txt
	ok "$t rm removed it" absent N/c.txt
	ok "$t rm removed AppleDouble" absent N/.AppleDouble/c.txt
	ok "$t rm -R" run "$AD" rm -R N/D
	ok "$t rm -R removed it" absent N/D
	ok "$t cp private file" run "$AD" cp "$T/private.txt" N/
	ok "$t cp keeps it private" same "$(mode N/private.txt)" "-rw-------"
	if [ -f N/.AppleDouble/private.txt ]; then
		ok "$t cp keeps AppleDouble private" \
		    same "$(mode N/.AppleDouble/private.txt)" "-rw-------"
	fi
	ok "$t nothing is world-writable" same \
	    "$(find . -name .AppleDB -prune -o -perm -002 ! -type l -print)" ""
	if fakeroot true 2>/dev/null; then
		ok "$t dbd -s" run fakeroot "$DBD" -s "$v"
		ok "$t dbd finds the database consistent" \
		    fails grep -E 'No CNID|Bad CNID' "$T/log"
	fi
}

# ad mv to another file system inside the volume copies and removes
other_fs() {
	ea=AD
	v=$T/fs
	mkdir -p "$v/M"
	volume "$v" AD ""
	mkdir "$v/A" "$v/A/d"
	echo data >"$v/A/f"
	chmod 640 "$v/A/f"
	echo in >"$v/A/d/i"
	put_ea "$v/A" f
	unshare -rm sh -c 'mount -t tmpfs none "$1/M" && cd "$1" &&
	    "$2" mv A/f M/ && "$2" mv A/d M/ && cp -Rp M copy' sh "$v" "$AD" \
	    >"$T/log" 2>&1
	ok "mv to another file system" same $? 0
	cd "$v" || exit 99
	ok "mv to another file system copied the file" same "$(cat copy/f)" data
	ok "mv to another file system keeps the mode" \
	    same "$(mode copy/f)" "-rw-r-----"
	ok "mv to another file system moves attributes" has_ea copy f
	ok "mv to another file system copied the folder" \
	    same "$(cat copy/d/i)" in
	ok "mv to another file system removed the source" \
	    same "$(ls A)" ""
}

start_metad
if unshare -rm true 2>/dev/null; then
	other_fs
else
	echo "no unprivileged name spaces, mv to another file system not tested"
fi
for ea in AD SYS NONE; do
	if [ $ea = SYS ]; then
		: >"$T/x"
		setfattr -n user.note -v abc "$T/x" 2>/dev/null || {
			echo "no setfattr or no extended attributes"
			continue
		}
	fi
	for noad in "" NOADOUBLE; do
		all
	done
done
result
