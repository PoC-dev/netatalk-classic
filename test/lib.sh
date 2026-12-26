# Functions for the test scripts, which source this file.
#
# They run the programs from the build tree in a temporary volume. No root and
# no running daemons are needed. "sh -x test_ad.sh" shows what happens;
# KEEP=1 keeps the volume.

top=${top_builddir:-..}
top=$(cd "$top" && pwd)
bad=0
n=0
umask 022

T=$(mktemp -d "${TMPDIR:-/tmp}/atalktest.XXXXXX") || exit 99
T=$(cd "$T" && pwd -P)

finish() {
	stop_metad
	cd /
	if [ -z "$KEEP" ]; then
		chmod -R u+rwX "$T"
		rm -rf "$T"
	else
		echo "volume: $T"
	fi
}
trap finish EXIT
trap 'exit 99' HUP INT TERM

skip() {
	echo "skipped: $*"
	exit 77
}

# ok TEXT COMMAND...: the command must succeed
ok() {
	what=$1
	shift
	n=$((n + 1))
	if "$@"; then
		return 0
	fi
	bad=$((bad + 1))
	echo "FAIL: $what"
	[ ! -s "$T/log" ] || sed 's/^/	/' "$T/log" | head -5
	return 0
}

# run COMMAND...: output to a file that ok() shows on failure
run() {
	"$@" >"$T/log" 2>&1
}

fails() {
	! "$@" >"$T/log" 2>&1
}

same() {
	[ "$1" = "$2" ] || { echo "\"$1\" is not \"$2\"" >>"$T/log"; false; }
}

absent() {
	[ ! -e "$1" ]
}

result() {
	echo "$n checks, $bad failed"
	[ "$bad" = 0 ]
	exit
}

# volume DIR EA(AD|SYS|NONE) OPTIONS: what afpd writes when it opens a volume
volume() {
	mkdir -p "$1/.AppleDesktop" "$1/.AppleDB"
	cat >"$1/.AppleDesktop/.volinfo" <<EOF
MAC_CHARSET:MAC_ROMAN
VOL_CHARSET:UTF8
ADOUBLE_VER:v2
CNIDBACKEND:dbd
CNIDDBDHOST:localhost
CNIDDBDPORT:$port
CNID_DBPATH:$1
VOLUME_OPTS:$3 USEDOTS UNIXPRIV CACHEID
VOLCASEFOLD:
EXTATTRTYPE:AFPVOL_EA_$2
EOF
}

port=$((20000 + $$ % 20000))
CNID_METAD_LOCK=$T/cnid_metad.lock
export CNID_METAD_LOCK
metad=

start_metad() {
	[ -x "$top/src/cnid_dbd/cnid_dbd" ] || skip "built without cnid_dbd"
	"$top/test/t_cnid_metad" -d -h localhost -p $port \
		-s "$top/src/cnid_dbd/cnid_dbd" -l log_note -f "$T/metad.log" &
	metad=$!
	sleep 1
	kill -0 $metad 2>/dev/null || {
		cat "$T/metad.log"
		echo "cnid_metad doesn't start"
		exit 99
	}
}

stop_metad() {
	if [ -n "$metad" ]; then
		kill $metad 2>/dev/null
		wait $metad 2>/dev/null
		sleep 1		# cnid_dbd closes its database
	fi
	metad=
}
