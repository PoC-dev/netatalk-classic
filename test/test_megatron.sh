#!/bin/sh
# megatron: a file with both forks to MacBinary and back, from a file and from a
# pipe, with sizes around the block size of MacBinary.

. "${srcdir:-.}/lib.sh"

M=$top/bin/megatron/megatron
cd "$T" || exit 99
for i in macbinary unbin binheader nadheader; do
	ln -s "$M" $i
done

# fork FILE SIZE TEXT
fork() {
	awk -v n="$2" -v t="$3" 'BEGIN { for (i = 0; length(s) < n; i++)
		s = s t i; printf "%s", substr(s, 1, n) }' >"$1"
}

be32() {
	printf "\\$(printf %03o $(($1 >> 24 & 255)))"
	printf "\\$(printf %03o $(($1 >> 16 & 255)))"
	printf "\\$(printf %03o $(($1 >> 8 & 255)))"
	printf "\\$(printf %03o $(($1 & 255)))"
}

entry() {
	be32 "$1"
	be32 "$2"
	be32 "$3"
}

# AppleDouble version 2: resource fork, name, Finder info, dates
appledouble() {
	size=$(wc -c <"$2")
	printf '\000\005\026\007\000\002\000\000'
	printf '\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000'
	printf '\000\004'
	entry 9 100 32
	entry 3 132 ${#3}
	entry 8 200 16
	entry 2 300 "$size"
	head -c 26 /dev/zero
	printf 'TESTtest'
	head -c 24 /dev/zero
	printf %s "$3"
	head -c $((68 - ${#3})) /dev/zero
	be32 1000
	be32 2000
	be32 2147483648
	be32 0
	head -c 84 /dev/zero
	cat "$2"
}

for sizes in "0 0" "5 0" "0 7" "128 128" "127 129" "5000 9000"; do
	set -- $sizes
	name=f$1-$2
	mkdir src .d 2>/dev/null
	mkdir -p src/.AppleDouble
	fork "src/$name" "$1" data
	fork rsrc "$2" resource
	appledouble x rsrc "$name" >"src/.AppleDouble/$name"
	rm -rf bin file pipe
	mkdir bin file pipe
	(cd src && ../macbinary --stdout "$name" >"../bin/$name.bin") \
	    2>"$T/log"
	ok "$name: macbinary" same $(($(wc -c <"bin/$name.bin") % 128)) 0
	(cd file && ../unbin "../bin/$name.bin") >"$T/log" 2>&1
	(cd pipe && cat "../bin/$name.bin" | ../unbin) >"$T/log" 2>&1
	for d in file pipe; do
		ok "$name: data fork from $d" cmp "src/$name" "$d/$name"
		ok "$name: AppleDouble from $d" test -f \
		    "$d/.AppleDouble/$name"
		if [ "$2" -gt 0 ]; then
			tail -c "$2" "$d/.AppleDouble/$name" >r2
			ok "$name: resource fork from $d" cmp rsrc r2
		fi
	done
	ok "$name: file and pipe are the same" \
	    cmp "file/.AppleDouble/$name" "pipe/.AppleDouble/$name"
done
result
