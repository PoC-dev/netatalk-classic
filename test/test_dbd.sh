#!/bin/sh
# dbd: names in AppleDouble files, and a second scan finds nothing to do.
# cnid_metad and cnid_dbd: the database belongs to the owner of the volume.
# All of it needs to be root, fakeroot pretends that.

if [ -z "$FAKED" ]; then
	fakeroot true 2>/dev/null || { echo "skipped: no fakeroot"; exit 77; }
	FAKED=1 exec fakeroot sh "$0" "$@"
fi
. "${srcdir:-.}/lib.sh"

DBD=$top/src/cnid_dbd/dbd
AD=$top/test/t_ad
[ -x "$DBD" ] || skip "built without dbd"

owner() {
	ls -ldn "$1" | awk '{ print $3 "/" $4 }'
}

# --- names in the Mac character set: "Muller.txt" with a diaeresis is 9f
umlaut=$(printf 'M\303\274ller.txt')
v=$T/names
mkdir "$v"
volume "$v" AD ""
echo x >"$v/$umlaut"
echo y >"$v/plain.txt"
ok "dbd -r" run "$DBD" -r "$v"
ok "AppleDouble file" test -f "$v/.AppleDouble/$umlaut"
ok "name is in the Mac character set" sh -c \
    'od -An -v -tx1 "$1" | tr -d " \n" | grep -q 4d9f6c6c65722e747874' sh \
    "$v/.AppleDouble/$umlaut"
run "$DBD" -s "$v"
ok "second scan has nothing to do" \
    fails grep -E 'Missing|Bad|No CNID|Bogus' "$T/log"

# --- who owns the database?
[ -x "$AD" ] || result
start_metad

v=$T/new
mkdir "$v"
volume "$v" AD ""
rmdir "$v/.AppleDB"
echo x >"$v/f"
chown -R 1234:567 "$v"
ok "ad cp, database is new" run "$AD" cp "$v/f" "$v/g"
ok "new database" same "$(owner "$v/.AppleDB")" 1234/567

# as left behind by older versions, or by dbd
v=$T/old
mkdir "$v"
volume "$v" AD ""
echo x >"$v/f"
"$DBD" -r "$v" >/dev/null 2>&1
echo secret >"$T/target"
ln "$T/target" "$v/.AppleDB/hardlink"
ln -s "$T/target" "$v/.AppleDB/symlink"
chown -hR 1234:567 "$v"
chown -hR 0:0 "$v/.AppleDB"
chown 0:0 "$T/target"
ok "ad cp, database is root's" run "$AD" cp "$v/f" "$v/g"
ok "root's database" same "$(owner "$v/.AppleDB")" 1234/567
ok "files of root's database" same "$(owner "$v/.AppleDB/cnid2.db")" 1234/567
ok "links are left alone" same "$(owner "$T/target")" 0/0

# somebody else's database is none of our business
v=$T/other
mkdir "$v"
volume "$v" AD ""
echo x >"$v/f"
chown -R 1234:567 "$v"
chown 4321:765 "$v/.AppleDB"
run "$AD" cp "$v/f" "$v/g"
ok "somebody else's database" same "$(owner "$v/.AppleDB")" 4321/765

ok "no errors in the log" fails grep -i 'error\|denied\|keeps root' \
    "$T/metad.log"
result
