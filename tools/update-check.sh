#!/bin/sh
# System Update end to end, on this computer (make check-update):
#
#   two fake releases packed and signed with a throwaway key (tools/
#   update-pack.py, tools/update-key.sh), a fake card at the first, then
#   zyperos-update check and download from a file:// source and the boot
#   switch (update/apply.sh) as the device runs them. Covered: only changed
#   files download; low battery refuses; a card too full refuses and says
#   the room it needs; a download cut short goes on from
#   where it stopped; a changed list, a list signed by another key and a
#   changed pack are all refused; the switch keeps the launcher's state; the
#   step back and forward; Roll Back to the other system slot and the folder:
#   back with that system when it is its own, kept when it runs on it (its
#   MIN-SYSTEM), refused with the reason when it does not or does not say;
#   a version that does not start goes back by itself;
#   a switch cut between its renames is finished; a release that needs a
#   newer system image says so; a system's closed files (format 2): the ones
#   the card lacks fetched and checked before the switch, a wrong or missing
#   one stopping it with nothing switched, and the ones no system names any
#   more gone; the update channel: Test picks the newest release candidate
#   from a GitHub release list (never a test card, a draft or a kit), Stable
#   the latest release, and back on Stable nothing steps back and a staged
#   candidate goes; on Stable a candidate is never installed, also with a
#   restart before the next look or a switch during its download.
#
# Needs OpenSSL 3 or newer (Ed25519 signing) and the libcrypto, libcurl and
# zlib the program links; skips without them.
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd)
BIN=$ROOT/build-native/zyperos-update
T=$ROOT/build-native/update-check
fails=0

if ! pkg-config --exists libcrypto libcurl zlib 2>/dev/null; then
	echo "skipped: no libcrypto, libcurl or zlib here"
	exit 0
fi
case $(openssl version 2>/dev/null) in
"OpenSSL "[3-9]*) ;;
*) echo "skipped: no OpenSSL 3 here for Ed25519"; exit 0 ;;
esac
[ -x "$BIN" ] || { echo "FAIL no $BIN: make build-native/zyperos-update first" >&2; exit 1; }

ok()   { echo "  ok   $*"; }
bad()  { echo "  FAIL $*"; fails=$((fails + 1)); }

expect() { # expect WHAT ACTUAL WANTED
	if [ "$2" = "$3" ]; then ok "$1"; else bad "$1: got '$2', wanted '$3'"; fi
}
state() { sed -n 's/^state //p' "$CARD/.userdata/pixel2/update/status"; }
field() { sed -n "s/^$1 //p" "$CARD/.userdata/pixel2/update/status"; }

rm -rf "$T"
mkdir -p "$T"
# The handheld's sync, stood in, as the other device commands are: on the
# handheld it puts the card's writes down before the next rename; here the
# Mac's own sync flushes every disk the Mac has mounted, network shares too,
# which says nothing of the card (4 to 10 s a call one night, five calls in
# each of the check's applies). Each call is written down instead, with what
# the card's folders hold at that moment, so the check holds where apply.sh
# syncs (syncs_say, below).
mkdir -p "$T/bin"
cat > "$T/bin/sync" <<'EOF'
#!/bin/sh
c=${SYNC_CARD:-.}
v() { if [ -f "$1/VERSION" ]; then cat "$1/VERSION"; else echo -; fi; }
t() { if [ -f "$1/.trial" ]; then cat "$1/.trial"; else echo -; fi; }
echo "live $(v "$c/ZyperOS") trial $(t "$c/ZyperOS"), next $(v "$c/ZyperOS.next") trial $(t "$c/ZyperOS.next"), prev $(v "$c/ZyperOS.prev")" >> "${SYNC_LOG:-/dev/null}"
EOF
chmod +x "$T/bin/sync"
PATH=$T/bin:$PATH
SYNC_LOG=$T/syncs
export PATH SYNC_LOG
syncs_say() { tr '\n' ';' < "$SYNC_LOG"; }
export ZYPEROS_UPDATE_KEYS=$T/keys
export ZYPEROS_UPDATE_SYSTEM=$T/system
export ZYPEROS_UPDATE_BATTERY="80 0"
KEY=$T/key.pem
sh "$ROOT/tools/update-key.sh" new "$KEY" > /dev/null || { echo "FAIL the throwaway key" >&2; exit 1; }
printf 'version 0.1.0\nupdate 1\n' > "$T/system"

# Bytes that do not compress (a stored member) and bytes that do (a gzip one)
noise() { openssl rand "$1" > "$2"; }
words() { i=0; : > "$2"; while [ $i -lt "$1" ]; do echo "line $i of a file that compresses well" >> "$2"; i=$((i + 1)); done; }

# Release 1 and release 2, laid out as mk/payload.sh lays out a card
mkrel() { # mkrel DIR VERSION
	P=$1/ZyperOS
	mkdir -p "$P/cores" "$P/res/web" "$P/cards/classic" "$1/Licenses" "$1/Roms/NES" "$1/Roms/Game Boy"
	echo "$2" > "$P/VERSION"
	echo "#!/bin/sh" > "$P/launch.sh"
	: > "$P/res/empty"
	echo "same in both" > "$P/res/my file.txt"
	words 4000 "$P/cores/a_libretro.so"
	echo "licenses $2" > "$1/Licenses/ZyperOS.md"
}
mkrel "$T/r1" 0.1.0
noise 300000 "$T/r1/ZyperOS/zyperos.elf"
noise 4000 "$T/r1/ZyperOS/res/old.png"
mkrel "$T/r2" 0.2.0
# A new system, with the empty .media an older payload made beside it
mkdir -p "$T/r2/Roms/Dreamcast/.media"
noise 310000 "$T/r2/ZyperOS/zyperos.elf"
noise 2000000 "$T/r2/ZyperOS/cores/b_libretro.so"
words 3000 "$T/r2/ZyperOS/cores/c_libretro.so"

pack() { # pack DIR VERSION OUT [min-system]
	python3 "$ROOT/tools/update-pack.py" --payload "$1/ZyperOS" --card-extra "$1" --version "$2" \
		--device pixel2 --out "$3" --min-system "${4:-0.1.0}" --notes "$T/notes.md" > /dev/null &&
	sh "$ROOT/tools/update-key.sh" sign "$3/ZyperOS-pixel2-update.txt.unsigned" \
		"$3/ZyperOS-pixel2-update.txt" "$KEY" > /dev/null
}
printf '# Notes\n\n- A new **home screen**\n- [Rumble](https://example.com) on the Dreamcast\n' > "$T/notes.md"
pack "$T/r1" 0.1.0 "$T/rel1" || { echo "FAIL packing release 1" >&2; exit 1; }
pack "$T/r2" 0.2.0 "$T/rel2" || { echo "FAIL packing release 2" >&2; exit 1; }
PACK2=$T/rel2/ZyperOS-v0.2.0-pixel2-update.zpk

# The card: release 1 installed, with its index as payload.sh writes it,
# and the launcher's state in its folder
newcard() {
	CARD=$T/card
	rm -rf "$CARD"
	mkdir -p "$CARD"
	cp -R "$T/r1/ZyperOS" "$T/r1/Licenses" "$T/r1/Roms" "$CARD/"
	(cd "$CARD/ZyperOS" && find . -type f ! -name '.*' | sed 's|^\./||' | sort | while IFS= read -r f; do
		printf '%s %s %s\n' "$(shasum -a 256 "$f" | cut -c1-64)" "$(wc -c < "$f" | tr -d ' ')" "$f"
	done) > "$CARD/ZyperOS/.files"
	echo "SNES|Chrono Trigger" > "$CARD/ZyperOS/.last"
}
run() { "$BIN" "$@" --card "$CARD" --device pixel2 > "$T/out" 2>&1; }
src() { echo "--source"; echo "file://$1/"; }
apply() { : > "$SYNC_LOG"; SYNC_CARD=$CARD sh "$ROOT/update/apply.sh" "$CARD" pixel2 > /dev/null 2>&1; }
same_tree() { # same_tree A B: the same files, byte for byte (dotfiles aside)
	diff -r -x '.*' "$1" "$2" > /dev/null 2>&1
}

echo "check-update:"
newcard

# --- check ------------------------------------------------------------------
run check --source "file://$T/rel2/"
expect "check finds 0.2.0" "$?:$(state):$(field version)" "0:available:0.2.0"
expect "  ...and keeps the list, What's New in it" "$(grep -c '^note ' "$CARD/.userdata/pixel2/update/latest.txt")" "2"
dl=$(field download)
full=$(sed -n 's/^pack [^ ]* \([0-9]*\) .*/\1/p' "$T/rel2/ZyperOS-pixel2-update.txt")
if [ "${dl:-0}" -gt 0 ] && [ "$dl" -lt "$full" ]; then ok "only changed files count ($dl of $full bytes)"; else bad "download size $dl of $full"; fi

run check --source "file://$T/rel1/"
expect "the installed release is up to date" "$?:$(state)" "1:uptodate"

# --- refused lists ------------------------------------------------------------
mkdir -p "$T/tampered"
cp "$PACK2" "$T/tampered/"
sed 's/^version 0.2.0$/version 0.2.1/' "$T/rel2/ZyperOS-pixel2-update.txt" > "$T/tampered/ZyperOS-pixel2-update.txt"
run check --source "file://$T/tampered/"
expect "a changed list is refused" "$?:$(state)" "2:error"
grep -q 'signature does not match' "$CARD/.userdata/pixel2/update/status" && ok "  ...for its signature" || bad "  ...not for its signature"

mkdir -p "$T/otherkey"
openssl genpkey -algorithm ed25519 -out "$T/other.pem" 2> /dev/null
mkdir -p "$T/otherkeys"
ZYPEROS_UPDATE_KEYS=$T/otherkeys sh "$ROOT/tools/update-key.sh" new "$T/other2.pem" > /dev/null
ZYPEROS_UPDATE_KEYS=$T/otherkeys sh "$ROOT/tools/update-key.sh" sign "$T/rel2/ZyperOS-pixel2-update.txt.unsigned" \
	"$T/otherkey/ZyperOS-pixel2-update.txt" "$T/other2.pem" > /dev/null
cp "$PACK2" "$T/otherkey/"
run check --source "file://$T/otherkey/"
expect "a list signed by an unknown key is refused" "$?:$(state)" "2:error"

pack "$T/r2" 0.2.0 "$T/relsys" 9.0.0
run check --source "file://$T/relsys/"
expect "a release for a newer system image says so" "$?:$(state)" "2:needs-system"

# --- battery ----------------------------------------------------------------
(export ZYPEROS_UPDATE_BATTERY="18 0"; run download --source "file://$T/rel2/")
expect "18% without the charger refuses" "$?:$(state)" "2:battery"
[ -d "$CARD/ZyperOS.next" ] && bad "  ...and staged something" || ok "  ...and staged nothing"
(export ZYPEROS_UPDATE_BATTERY="18 1"; run check --source "file://$T/rel2/")

# --- a card too full ----------------------------------------------------------
(export ZYPEROS_UPDATE_CARD_FREE=1000; run download --source "file://$T/rel2/")
expect "a card too full refuses" "$?:$(state)" "2:space"
need=$(field need)
if [ "${need:-0}" -gt $((32 << 20)) ]; then ok "  ...and says the room it needs ($need bytes)"; else bad "  ...need '$need'"; fi
rm -rf "$CARD/ZyperOS.next"
run check --source "file://$T/rel2/"
[ -z "$(field need)" ] && ok "  ...said only while it is too full" || bad "  ...need still said"

# --- cut short, then on from there -------------------------------------------
# The pack cut in the middle of b_libretro.so's member
line=$(grep ' cores/b_libretro.so$' "$T/rel2/ZyperOS-pixel2-update.txt")
boff=$(echo "$line" | cut -d' ' -f4)
bst=$(echo "$line" | cut -d' ' -f5)
cut=$((boff + bst / 2))
mkdir -p "$T/cut"
cp "$T/rel2/ZyperOS-pixel2-update.txt" "$T/cut/"
head -c "$cut" "$PACK2" > "$T/cut/ZyperOS-v0.2.0-pixel2-update.zpk"
run download --source "file://$T/cut/"
expect "a download cut short stops" "$?:$(state)" "2:stopped"
part=$(wc -c < "$CARD/ZyperOS.next/cores/b_libretro.so.zpart" 2>/dev/null | tr -d ' ')
if [ "${part:-0}" -gt 0 ]; then ok "  ...keeping what came ($part bytes of the member)"; else bad "  ...kept nothing"; fi
[ -f "$CARD/ZyperOS.next/.ready" ] && bad "  ...but says ready" || ok "  ...and is not ready"
run download --source "file://$T/rel2/"
expect "the download goes on and finishes" "$?:$(state)" "0:ready"
grep -q "^0.2.0$" "$CARD/ZyperOS.next/.ready" && ok "  ...marked ready for 0.2.0" || bad "  ...no .ready"
same_tree "$CARD/ZyperOS.next" "$T/r2/ZyperOS" && ok "  ...and the staged folder is release 2" || bad "  ...staged folder differs from release 2"
[ -f "$CARD/ZyperOS.next/.files" ] && ok "  ...with its index" || bad "  ...without an index"
cmp -s "$CARD/ZyperOS/zyperos.elf" "$T/r1/ZyperOS/zyperos.elf" && ok "  ...and the running folder untouched" || bad "  ...the running folder changed"

run check --source "file://$T/rel2/"
expect "check after: ready" "$?:$(state)" "0:ready"

# --- Cancel: SIGUSR1 while it downloads (src/update_screen.c's Y) --------------
# A server that sends half of the pack and then says nothing, so the download
# is under way when Cancel comes. What came is removed, nothing is staged, and
# the status says what it said before: the release is there to download.
cat > "$T/stall-serve.py" <<'PY'
import http.server, os, sys, time
root, portfile = sys.argv[1:3]
class H(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        path = os.path.join(root, os.path.basename(self.path))
        if not os.path.isfile(path):
            self.send_error(404); return
        data = open(path, 'rb').read()
        rng = self.headers.get('Range', '')
        a, b = 0, len(data) - 1
        if rng.startswith('bytes='):
            x, y = rng[6:].split('-')
            a, b = int(x), int(y) if y else len(data) - 1
            self.send_response(206)
            self.send_header('Content-Range', 'bytes %d-%d/%d' % (a, b, len(data)))
        else:
            self.send_response(200)
        data = data[a:b + 1]
        self.send_header('Content-Length', str(len(data)))
        self.end_headers()
        if path.endswith('.zpk'):
            self.wfile.write(data[:len(data) // 2])
            self.wfile.flush()
            time.sleep(60)
            return
        self.wfile.write(data)
    def log_message(self, *a): pass
s = http.server.ThreadingHTTPServer(('127.0.0.1', 0), H)
open(portfile + '.tmp', 'w').write(str(s.server_address[1]))
os.rename(portfile + '.tmp', portfile)
s.serve_forever()
PY
newcard
rm -f "$T/port"
python3 "$T/stall-serve.py" "$T/rel2" "$T/port" &
srv=$!
i=0
while [ ! -s "$T/port" ] && [ $i -lt 100 ]; do sleep 0.1; i=$((i + 1)); done
SRC="http://127.0.0.1:$(cat "$T/port" 2>/dev/null)/"
run check --source "$SRC"
expect "cancel: the look finds 0.2.0" "$?:$(state)" "0:available"
dl_before=$(field download)
"$BIN" download --source "$SRC" --card "$CARD" --device pixel2 > "$T/out" 2>&1 &
dl=$!
i=0
while [ "$(state)" != downloading ] && [ $i -lt 100 ]; do sleep 0.1; i=$((i + 1)); done
j=0
while [ -z "$(find "$CARD/ZyperOS.next" -name '*.zpart' -size +0 2> /dev/null | head -1)" ] && [ $j -lt 100 ]; do sleep 0.1; j=$((j + 1)); done
expect "cancel: it is downloading, with part of a file on the card" "$(state):$([ -d "$CARD/ZyperOS.next" ] && echo staged)" "downloading:staged"
expect "  ...and the status names the program" "$(field pid)" "$dl"
kill -USR1 "$dl"
wait "$dl"
expect "  ...Cancel ends it" "$?:$(state)" "0:available"
[ -d "$CARD/ZyperOS.next" ] && bad "  ...ZyperOS.next is left" || ok "  ...nothing is staged"
expect "  ...the release is there to download as before" "$(field version):$(field download)" "0.2.0:$dl_before"
[ -z "$(field done)" ] && ok "  ...with no progress said" || bad "  ...progress still said"
kill $srv 2> /dev/null
wait $srv 2> /dev/null
run download --source "file://$T/rel2/"
expect "  ...and a download after it is a whole one" "$?:$(state)" "0:ready"
same_tree "$CARD/ZyperOS.next" "$T/r2/ZyperOS" && ok "  ...release 2, whole" || bad "  ...staged folder differs from release 2"
# Too late: staged. Cancel (SIGUSR1) leaves it as it is.
run check --source "file://$T/rel2/"
expect "cancel: a staged update is not offered it" "$?:$(state)" "0:ready"

# --- over the USB cable: the files the page brought (docs/updates.md) ----------
# The launcher keeps them in the state folder's cable/ under their release
# names, and runs the program on them as on any release (src/xfer_screen.c, xfer_update)
newcard
CABLE=$CARD/.userdata/pixel2/update/cable
mkdir -p "$CABLE"
cp "$T/rel2/ZyperOS-pixel2-update.txt" "$PACK2" "$CABLE/"
run check --source "file://$CABLE/"
expect "over the cable: check finds 0.2.0" "$?:$(state):$(field version)" "0:available:0.2.0"
run download --source "file://$CABLE/"
expect "  ...and stages it" "$?:$(state)" "0:ready"
same_tree "$CARD/ZyperOS.next" "$T/r2/ZyperOS" && ok "  ...release 2, whole" || bad "  ...staged folder differs from release 2"
newcard
mkdir -p "$CABLE"
cp "$T/tampered/ZyperOS-pixel2-update.txt" "$PACK2" "$CABLE/"
run check --source "file://$CABLE/"
expect "  ...a list changed on the computer is refused" "$?:$(state)" "2:error"

# --- a bad pack: the file is fetched again, then refused ----------------------
newcard
mkdir -p "$T/badpack"
cp "$T/rel2/ZyperOS-pixel2-update.txt" "$T/badpack/"
cp "$PACK2" "$T/badpack/"
python3 - "$T/badpack/ZyperOS-v0.2.0-pixel2-update.zpk" "$boff" <<'EOF'
import sys
p, off = sys.argv[1], int(sys.argv[2]) + 1000
with open(p, "r+b") as f:
    f.seek(off); b = f.read(1); f.seek(off); f.write(bytes([b[0] ^ 0xff]))
EOF
run download --source "file://$T/badpack/"
expect "a changed pack is refused" "$?:$(state)" "2:error"
[ -f "$CARD/ZyperOS.next/cores/b_libretro.so" ] && bad "  ...but the bad file is staged" || ok "  ...and the bad file is not staged"
run download --source "file://$T/rel2/"
expect "  ...and the good pack finishes it" "$?:$(state)" "0:ready"

# --- over Flash Drive: the folder ZyperOS Installer put on the card ------------
# (docs/updates.md, "Over Flash Drive"): the source of a check and a download
# that name none, ahead of the state folder's own source file, here a folder
# with nothing in it, so that nothing is looked for on the network. Once used
# or refused it goes, dot files and all
ST=$CARD/.userdata/pixel2/update
DRIVE=$ST/drive
drivecard() { # drivecard FILE...: a new card, with these in drive/
	newcard
	mkdir -p "$DRIVE"
	echo "file://$T/nowhere/" > "$ST/source"
	cp "$@" "$DRIVE/"
	: > "$DRIVE/.DS_Store"
	: > "$DRIVE/._ZyperOS-pixel2-update.txt"
}
kept() { [ -e "$DRIVE" ] && echo kept || echo gone; }
drivecard "$T/rel2/ZyperOS-pixel2-update.txt" "$PACK2"
run check
expect "over Flash Drive: check finds 0.2.0 in drive/" "$?:$(state):$(field version):$(field source):$(kept)" \
	"0:available:0.2.0:drive:kept"
run download
expect "  ...Install stages it from there, and the folder goes" "$?:$(state):$(kept)" "0:ready:gone"
same_tree "$CARD/ZyperOS.next" "$T/r2/ZyperOS" && ok "  ...release 2, whole" || bad "  ...staged folder differs from release 2"
drivecard "$T/rel2/ZyperOS-pixel2-update.txt" "$PACK2"
run download
expect "  ...Install with no look before it reads the folder's own list first" "$?:$(state):$(kept)" "0:ready:gone"
drivecard "$T/rel1/ZyperOS-pixel2-update.txt" "$T/rel1/ZyperOS-v0.1.0-pixel2-update.zpk"
run check
expect "  ...the release the handheld has: up to date, and the folder goes" "$?:$(state):$(kept)" "1:uptodate:gone"
drivecard "$T/tampered/ZyperOS-pixel2-update.txt" "$PACK2"
run check
expect "  ...a list changed on the computer: refused, the folder goes, the page is told" \
	"$?:$(state):$(cat "$ST/drive-refused" 2> /dev/null):$(kept)" "2:idle:error:gone"
drivecard "$T/badpack/ZyperOS-pixel2-update.txt" "$T/badpack/ZyperOS-v0.2.0-pixel2-update.zpk"
run download
expect "  ...a pack changed on the computer: the same" "$?:$(state):$(cat "$ST/drive-refused" 2> /dev/null):$(kept)" \
	"2:idle:error:gone"
[ -f "$CARD/ZyperOS.next/cores/b_libretro.so" ] && bad "  ...but the bad file is staged" || ok "  ...and the bad file is not staged"
drivecard "$T/cut/ZyperOS-pixel2-update.txt" "$T/cut/ZyperOS-v0.2.0-pixel2-update.zpk"
run download
expect "  ...cut short: it waits there for the next try" "$?:$(state):$(kept)" "2:stopped:kept"
[ -e "$ST/drive-refused" ] && bad "  ...told as refused" || ok "  ...and nothing is told as refused"
rm -f "$DRIVE/ZyperOS-v0.2.0-pixel2-update.zpk"
cp "$PACK2" "$DRIVE/"
run download
expect "  ...and goes on from there" "$?:$(state):$(kept)" "0:ready:gone"
drivecard "$T/rel2/ZyperOS-pixel2-update.txt" "$PACK2"
mkdir -p "$CABLE"
cp "$T/rel1/ZyperOS-pixel2-update.txt" "$T/rel1/ZyperOS-v0.1.0-pixel2-update.zpk" "$CABLE/"
run check --source "file://$CABLE/"
expect "  ...a source named (the cable's) goes first, and the folder stays" "$?:$(state):$(field source):$(kept)" \
	"1:uptodate::kept"
rm -f "$ST/source"

# --- a member that inflates past its listed size -----------------------------
# Signed with the trusted (throwaway) key, so only the size check stops it
newcard
mkdir -p "$T/bomb"
cp "$PACK2" "$T/bomb/"
sed 's|^\(file [0-9a-f]* \)[0-9]*\( .* g cores/c_libretro.so\)$|\110\2|' \
	"$T/rel2/ZyperOS-pixel2-update.txt.unsigned" > "$T/bomb/list.unsigned"
grep -q ' 10 .* g cores/c_libretro.so$' "$T/bomb/list.unsigned" || bad "the bomb list was not made"
sh "$ROOT/tools/update-key.sh" sign "$T/bomb/list.unsigned" "$T/bomb/ZyperOS-pixel2-update.txt" "$KEY" > /dev/null
run download --source "file://$T/bomb/"
expect "a member bigger than its listed size is refused" "$?:$(state)" "2:error"
big=$(find "$CARD/ZyperOS.next" -name 'c_libretro.so*' -size +1k 2>/dev/null | head -1)
[ -z "$big" ] && ok "  ...and nothing of it is left on the card" || bad "  ...$big is left"
newcard
run download --source "file://$T/rel2/"

# --- the switch at the next start --------------------------------------------
apply
expect "the switch: 0.2.0 runs" "$(cat "$CARD/ZyperOS/VERSION")" "0.2.0"
expect "  ...synced before its renames, 0.2.0 staged on trial, and after them, 0.2.0 running" "$(syncs_say)" \
	"live 0.1.0 trial -, next 0.2.0 trial 0, prev -;live 0.2.0 trial 0, next - trial -, prev 0.1.0;"
expect "  ...0.1.0 kept for a step back" "$(cat "$CARD/ZyperOS.prev/VERSION" 2>/dev/null)" "0.1.0"
[ -d "$CARD/ZyperOS.next" ] && bad "  ...ZyperOS.next left" || ok "  ...nothing left staged"
same_tree "$CARD/ZyperOS" "$T/r2/ZyperOS" && ok "  ...the folder is release 2" || bad "  ...the folder differs from release 2"
expect "  ...the launcher's state came along" "$(cat "$CARD/ZyperOS/.last" 2>/dev/null)" "SNES|Chrono Trigger"
expect "  ...on trial, first start counted" "$(cat "$CARD/ZyperOS/.trial" 2>/dev/null)" "1"
expect "  ...the card's licenses updated" "$(cat "$CARD/Licenses/ZyperOS.md")" "licenses 0.2.0"
[ -d "$CARD/Roms/Dreamcast" ] && ok "  ...a new system's Roms folder made" || bad "  ...no Roms/Dreamcast"
# The image's empty .media is never an update's to make (docs/updates.md)
[ -e "$CARD/Roms/Dreamcast/.media" ] && bad "  ...an empty .media made by the update" || ok "  ...no empty .media made"
expect "  ...result" "$(cat "$CARD/.userdata/pixel2/update/result")" "updated 0.1.0 0.2.0"
[ -e "$CARD/.userdata/pixel2/update/status" ] && bad "  ...the old status (ready) is left" || ok "  ...the old status (ready) is gone"
run check --source "file://$T/rel2/"
expect "  ...and check says up to date" "$?:$(state)" "1:uptodate"

# --- a start a charger made counts nothing ------------------------------------
echo "root=/dev/mmcblk0p2 zyperos.slot=a zyperos.trial=0 zycharge=1" > "$T/charge-cmdline"
(export ZYPEROS_UPDATE_CMDLINE=$T/charge-cmdline; apply)
expect "a charger's start is not counted" "$(cat "$CARD/ZyperOS/.trial")" "1"
echo "root=/dev/mmcblk0p2 zyperos.slot=a zycharge=10" > "$T/charge-cmdline"
(export ZYPEROS_UPDATE_CMDLINE=$T/charge-cmdline; apply)
expect "  ...a word that only looks like it is" "$(cat "$CARD/ZyperOS/.trial")" "2"
echo 1 > "$CARD/ZyperOS/.trial"

# --- a version that does not start ------------------------------------------
apply
expect "a second start without the launcher's word" "$(cat "$CARD/ZyperOS/.trial")" "2"
apply
expect "the third goes back by itself" "$(cat "$CARD/ZyperOS/VERSION")" "0.1.0"
expect "  ...synced once it has" "$(syncs_say)" "live 0.1.0 trial -, next - trial -, prev -;"
expect "  ...and says why" "$(cat "$CARD/.userdata/pixel2/update/result")" "failed 0.2.0"
[ -e "$CARD/.userdata/pixel2/update/status" ] && bad "  ...a status is left" || ok "  ...no stale status"
[ -e "$CARD/ZyperOS/.trial" ] && bad "  ...still on trial" || ok "  ...not on trial"
expect "  ...the launcher's state kept" "$(cat "$CARD/ZyperOS/.last" 2>/dev/null)" "SNES|Chrono Trigger"

# --- a step back asked for, and forward again ---------------------------------
newcard
run download --source "file://$T/rel2/"
apply
rm -f "$CARD/ZyperOS/.trial"          # the launcher's word
run rollback
expect "a step back is asked for" "$?:$(state):$(field version)" "0:rollback:0.1.0"
apply
expect "  ...and taken: 0.1.0 runs" "$(cat "$CARD/ZyperOS/VERSION")" "0.1.0"
expect "  ...synced after the swap" "$(syncs_say)" "live 0.1.0 trial -, next - trial -, prev 0.2.0;"
expect "  ...0.2.0 kept for a step forward" "$(cat "$CARD/ZyperOS.prev/VERSION")" "0.2.0"
expect "  ...result" "$(cat "$CARD/.userdata/pixel2/update/result")" "rolled-back 0.2.0"
run rollback
apply
expect "the step forward again" "$(cat "$CARD/ZyperOS/VERSION")" "0.2.0"
printf 'version 0.2.0\nupdate 1\n' > "$T/system"
run rollback
expect "never back past the system image's own version" "$?:$(state)" "2:error"
printf 'version 0.1.0\nupdate 1\n' > "$T/system"

# --- a switch cut between its renames --------------------------------------
newcard
run download --source "file://$T/rel2/"
mv "$CARD/ZyperOS" "$CARD/ZyperOS.prev"          # cut after the first rename
apply
expect "a cut switch is finished at the next start" "$(cat "$CARD/ZyperOS/VERSION")" "0.2.0"
expect "  ...with 0.1.0 kept" "$(cat "$CARD/ZyperOS.prev/VERSION")" "0.1.0"

# --- an image without System Update -----------------------------------------
(export ZYPEROS_UPDATE_SYSTEM=$T/nothing; run check --source "file://$T/rel2/")
expect "an image without System Update says so" "$?:$(state)" "2:unsupported"

# --- system slots (layer 2) -------------------------------------------------
# A card with two system slots, started from slot a: files stand for root A
# and root B (partitions 2 and 4), a folder for the boot partition, a file
# for /proc/cmdline
SL=$T/slots
mkdir -p "$SL/boot/a" "$SL/sys2/boot"
head -c 3000000 /dev/zero > "$SL/p2"
head -c 3000000 /dev/zero > "$SL/p4"
printf 'slot=a\ntrial=0\ntry=0\nfell=-\na=0.1.0\nb=-\n' > "$SL/boot/bootstate.txt"
echo "root=/dev/vda2 zyperos.slot=a zyperos.trial=0" > "$SL/cmdline"
noise 2000000 "$SL/sys2/root.squashfs"
noise 300000 "$SL/sys2/boot/Image"
noise 5000 "$SL/sys2/boot/board.dtb"
python3 "$ROOT/tools/update-pack.py" --kind system --payload "$SL/sys2" --version 0.2.0 \
	--device pixel2 --out "$T/rel2" > /dev/null &&
sh "$ROOT/tools/update-key.sh" sign "$T/rel2/ZyperOS-pixel2-system.txt.unsigned" \
	"$T/rel2/ZyperOS-pixel2-system.txt" "$KEY" > /dev/null || bad "packing the system"
slots_env() {
	export ZYPEROS_UPDATE_CMDLINE=$SL/cmdline ZYPEROS_UPDATE_BOOT=$SL/boot
	export ZYPEROS_UPDATE_PART2=$SL/p2 ZYPEROS_UPDATE_PART4=$SL/p4
}
bootstate() { sed -n "s/^$1=//p" "$SL/boot/bootstate.txt"; }
slots_env
# The boot partition's closed/ (the Brick's GPU and Wi-Fi files, the
# player's own copy) is never System Update's to touch
mkdir -p "$SL/boot/closed"
noise 7000 "$SL/boot/closed/libEGL.so.1"
cp "$SL/boot/closed/libEGL.so.1" "$SL/closed.keep"
newcard
run check --source "file://$T/rel2/"
expect "slots: a newer system comes first" "$?:$(state):$(field kind):$(field version):$(field slot)" "0:available:system:0.2.0:a"
run download --source "file://$T/rel2/"
expect "slots: the system downloads and goes into slot b" "$?:$(state)" "0:ready"
head -c 2000000 "$SL/p4" | cmp -s - "$SL/sys2/root.squashfs" && ok "  ...root B holds the new root" || bad "  ...root B is not the new root"
head -c 2000000 "$SL/p2" | cmp -s - "$SL/sys2/root.squashfs" && bad "  ...root A was written" || ok "  ...root A, the running one, untouched"
cmp -s "$SL/sys2/boot/Image" "$SL/boot/b/Image" && cmp -s "$SL/sys2/boot/board.dtb" "$SL/boot/b/board.dtb" &&
	ok "  ...the kernel and device tree in /b" || bad "  .../b on the boot partition is wrong"
expect "  ...bootstate: slot b on trial, its version" "$(bootstate slot):$(bootstate trial):$(bootstate try):$(bootstate b):$(bootstate a)" "b:1:0:0.2.0:0.1.0"
[ -d "$CARD/.zyperos-system" ] && bad "  ...the staging is left" || ok "  ...the staging is gone"
run check --source "file://$T/rel2/"
expect "  ...check: ready, restart" "$?:$(state):$(field kind)" "0:ready:system"

# The new system starts on trial (U-Boot counted one), and the launcher confirms
echo "root=/dev/vda4 zyperos.slot=b zyperos.trial=1" > "$SL/cmdline"
sed -i.bak 's/^try=.*/try=1/' "$SL/boot/bootstate.txt"
run check --source "file://$T/rel2/" > /dev/null
run confirm
expect "slots: confirm keeps the new system" "$?:$(bootstate slot):$(bootstate trial):$(bootstate try)" "0:b:0:0"
[ -e "$CARD/.userdata/pixel2/update/status" ] && bad "  ...the status from before the restart is left" || ok "  ...and drops the status from before the restart"
printf 'version 0.2.0\nupdate 1\n' > "$T/system"
run check --source "file://$T/rel2/"
expect "  ...and the system is up to date, the check goes on to the folder" "$(field kind):$(field version):$(field other)" ":0.2.0:0.1.0"

# Roll Back to the system in the other slot, and what becomes of the
# ZyperOS folder: it goes back with the system when ZyperOS.prev is that
# system's own, stays when it runs on that system (its MIN-SYSTEM, beside
# VERSION), and there is no Roll Back otherwise. Running slot b's 0.2.0,
# slot a holding 0.1.0; the folders as the two systems left them.
RB=$CARD/.userdata/pixel2/update/rollback
on_b() {
	printf 'slot=b\ntrial=0\ntry=0\nfell=-\na=0.1.0\nb=0.2.0\n' > "$SL/boot/bootstate.txt"
	echo "root=/dev/vda4 zyperos.slot=b zyperos.trial=0" > "$SL/cmdline"
	printf 'version 0.2.0\nupdate 1\n' > "$T/system"
	rm -f "$RB" "$CARD/.userdata/pixel2/update/result"
}
folders() { # folders VERSION MIN-SYSTEM PREV-VERSION: the running folder's, ZyperOS.prev's ("" none)
	rm -rf "$CARD/ZyperOS.prev"
	if [ -n "$3" ]; then
		cp -R "$CARD/ZyperOS" "$CARD/ZyperOS.prev" && rm -f "$CARD/ZyperOS.prev/MIN-SYSTEM"
		echo "$3" > "$CARD/ZyperOS.prev/VERSION"
	fi
	echo "$1" > "$CARD/ZyperOS/VERSION"
	if [ -n "$2" ]; then echo "$2" > "$CARD/ZyperOS/MIN-SYSTEM"; else rm -f "$CARD/ZyperOS/MIN-SYSTEM"; fi
}

# A folder that needs a newer system than slot a's, with no folder of slot
# a's to go back with it: the page offers no Roll Back, and one asked for
# anyway is refused with the reason and changes nothing
on_b
folders 0.2.0 0.2.0 0.1.9
run check --source "file://$T/rel2/"
expect "slots: a folder too new for slot a's system: no Roll Back offered" "$(field other):$(field rollback-folder)" "0.1.0:refused"
run rollback
expect "  ...Roll Back refused, slot b still next" "$?:$(state):$(field rollback-folder):$(bootstate slot):$(bootstate trial)" "2:no-rollback:refused:b:0"
grep -q '^message ZyperOS 0.2.0 needs system 0.2.0 or newer, and slot a holds 0.1.0' "$CARD/.userdata/pixel2/update/status" &&
	ok "  ...and the status says why" || bad "  ...the status does not say why: $(grep '^message' "$CARD/.userdata/pixel2/update/status")"
[ -e "$RB" ] && bad "  ...a folder step back waits" || ok "  ...and no folder step back waits"
folders 0.2.0 "" 0.1.9
run rollback
expect "  ...the same for a folder that does not say which system it needs" "$?:$(state):$(field rollback-folder):$(bootstate slot)" "2:no-rollback:refused:b"

# A folder that runs on slot a's system: the system goes back, the folder stays
on_b
folders 0.2.0 0.1.0 0.1.9
run check --source "file://$T/rel2/"
expect "slots: a folder that runs on slot a's system stays on a Roll Back" "$(field other):$(field rollback-folder)" "0.1.0:stays"
run rollback
expect "  ...Roll Back goes to slot a's system, and says the folder stays" \
	"$?:$(state):$(field version):$(field kind):$(field rollback-folder):$(bootstate slot):$(bootstate trial)" "0:rollback:0.1.0:system:stays:a:0"
[ -e "$RB" ] && bad "  ...ZyperOS.prev would go in at the next start" || ok "  ...and no folder step back waits"

# The folder that came with slot a's system (ZyperOS.prev, its version slot
# a's): it goes back with the system, at slot a's first start
on_b
folders 0.2.0 0.2.0 0.1.0
run check --source "file://$T/rel2/"
expect "slots: slot a's own folder goes back with its system" "$(field other):$(field rollback-folder)" "0.1.0:back"
run rollback
expect "  ...Roll Back goes to slot a's system, its folder with it" \
	"$?:$(state):$(field version):$(field rollback-folder):$(bootstate slot):$(bootstate trial):$(cat "$RB" 2>/dev/null)" "0:rollback:0.1.0:back:a:0:0.1.0"
echo "root=/dev/vda2 zyperos.slot=a zyperos.trial=0" > "$SL/cmdline"
printf 'version 0.1.0\nupdate 1\n' > "$T/system"
apply
expect "  ...and slot a's first start puts the folder back" \
	"$(cat "$CARD/ZyperOS/VERSION"):$(cat "$CARD/ZyperOS.prev/VERSION"):$(cat "$CARD/.userdata/pixel2/update/result")" "0.1.0:0.2.0:rolled-back 0.2.0"
rm -rf "$CARD/ZyperOS.prev"

# U-Boot gave up on slot b and started slot a: the next confirm says so
printf 'slot=a\ntrial=0\ntry=0\nfell=b\na=0.1.0\nb=0.2.0\n' > "$SL/boot/bootstate.txt"
echo "root=/dev/vda2 zyperos.slot=a zyperos.trial=0" > "$SL/cmdline"
printf 'version 0.1.0\nupdate 1\n' > "$T/system"
printf 'state ready\nversion 0.2.0\nkind system\n' > "$CARD/.userdata/pixel2/update/status"
run confirm
expect "slots: a system U-Boot gave up on is said" "$(cat "$CARD/.userdata/pixel2/update/result"):$(bootstate fell)" "failed 0.2.0:-"
[ -e "$CARD/.userdata/pixel2/update/status" ] && bad "  ...the ready from before is left" || ok "  ...and the ready from before is gone"
expect "  ...its slot holds no system to roll back to" "$(bootstate b):$(bootstate a)" "-:0.1.0"
run check --source "file://$T/rel2/"
expect "  ...so the page offers none" "$(field kind):$(field other)" "system:"

# A system going into the other slot takes that slot's system off first, and
# the folder that came with it: a cut write leaves no Roll Back there. A Roll
# Back waiting for a restart is off: the running slot starts next.
printf 'slot=b\ntrial=0\ntry=0\nfell=-\na=0.1.0\nb=0.1.5\n' > "$SL/boot/bootstate.txt"
mkdir -p "$CARD/ZyperOS.prev" && echo 0.1.5 > "$CARD/ZyperOS.prev/VERSION"
echo 0.1.5 > "$CARD/.userdata/pixel2/update/rollback"
cp "$SL/p4" "$SL/p4.full" && head -c 1000000 /dev/zero > "$SL/p4"
run download --source "file://$T/rel2/"
expect "slots: a cut install leaves no system in slot b, slot a next" "$(state):$(bootstate slot):$(bootstate b):$(bootstate a):$(bootstate trial)" "error:a:-:0.1.0:0"
[ -e "$CARD/ZyperOS.prev" ] && bad "  ...slot b's folder is left" || ok "  ...and slot b's folder went with it"
[ -e "$CARD/.userdata/pixel2/update/rollback" ] && bad "  ...the Roll Back is left" || ok "  ...and the waiting Roll Back is off"
mv "$SL/p4.full" "$SL/p4"
run check --source "file://$T/rel2/"
expect "  ...check: the staged system is still to install, not ready" "$?:$(state):$(field kind)" "0:available:system"
run download --source "file://$T/rel2/"
expect "  ...Download again finishes" "$?:$(state):$(bootstate slot):$(bootstate b):$(bootstate trial)" "0:ready:b:0.2.0:1"
cmp -s "$SL/boot/closed/libEGL.so.1" "$SL/closed.keep" && ok "  ...the boot partition's closed/ as it was" ||
	bad "  ...closed/ on the boot partition changed"

# A boot partition short of room for the slot's kernel and device tree stops
# before anything is written: root B and /b as they were
printf 'slot=a\ntrial=0\ntry=0\nfell=-\na=0.1.0\nb=-\n' > "$SL/boot/bootstate.txt"
head -c 3000000 /dev/zero > "$SL/p4"
cp "$SL/p4" "$SL/p4.before"
newcard
run check --source "file://$T/rel2/" > /dev/null
(export ZYPEROS_UPDATE_BOOT_FREE=100000; run download --source "file://$T/rel2/")
expect "slots: no room on the boot partition stops it" "$(state)" "error"
grep -q "not enough room on the boot partition" "$CARD/.userdata/pixel2/update/status" &&
	ok "  ...saying why" || bad "  ...not said: $(field message)"
cmp -s "$SL/p4" "$SL/p4.before" && ok "  ...root B untouched" || bad "  ...root B was written"
rm -f "$SL/p4.before"
printf 'slot=a\ntrial=0\ntry=0\nfell=-\na=0.1.0\nb=-\n' > "$SL/boot/bootstate.txt"
newcard
run check --source "file://$T/rel2/" > /dev/null
run download --source "file://$T/rel2/" > /dev/null

# A system bigger than the card's slots (a card laid out with smaller ones)
# is said before anything is fetched, and the folder's check stays out of it
cp "$SL/p4" "$SL/p4.full" && head -c 1000000 /dev/zero > "$SL/p4"
printf 'slot=a\ntrial=0\ntry=0\nfell=-\na=0.1.0\nb=-\n' > "$SL/boot/bootstate.txt"
run check --source "file://$T/rel2/"
expect "slots: a system too big for the slots is refused" "$?:$(state):$(field version)" "2:too-big:0.2.0"
grep -q "does not fit this card's system slots (0 MB, it needs 2 MB)" "$CARD/.userdata/pixel2/update/status" &&
	ok "  ...saying why, and the installer" || bad "  ...not said: $(field message)"
mv "$SL/p4.full" "$SL/p4"

# A gzip member whose first 64 KB of input inflates to exactly 64 KB: the
# input runs out just as the output buffer fills, and zlib's next call says
# Z_BUF_ERROR, which is no error. Found 2026-11-06 at 59 MB into a 331 MB
# root (LZ4 squashfs packs to mostly stored blocks); made here on purpose
mkdir -p "$SL/sys4/boot"
noise 5000 "$SL/sys4/boot/Image"
python3 - "$SL/sys4/root.squashfs" "$T/member.gz" <<'PY'
import random, struct, sys, zlib
# Y zeros, deflated and flushed to a byte, then stored blocks, so that the
# stored data starts at input byte Y: 64 KB in is then 64 KB out
for y in range(16, 4096):
    c = zlib.compressobj(9, zlib.DEFLATED, -15)
    head = c.compress(bytes(y)) + c.flush(zlib.Z_SYNC_FLUSH)
    if y == 10 + len(head) + 5:
        break
else:
    sys.exit("no length works")
data = random.Random(7).randbytes(3 * 65536)
body, rest = bytearray(head), data
while rest:
    part, rest = rest[:65535], rest[65535:]
    body += bytes([0 if rest else 1]) + struct.pack("<HH", len(part), len(part) ^ 0xFFFF) + part
content = bytes(y) + data
open(sys.argv[1], "wb").write(content)
open(sys.argv[2], "wb").write(b"\x1f\x8b\x08\x00\x00\x00\x00\x00\x00\xff" + bytes(body) +
                              struct.pack("<II", zlib.crc32(content), len(content)))
PY
python3 "$ROOT/tools/update-pack.py" --kind system --payload "$SL/sys4" --version 0.3.0 \
	--device pixel2 --out "$T/rel4" > /dev/null || bad "packing the system"
python3 - "$T/rel4" "$T/member.gz" <<'PY'
import glob, hashlib, os, sys
# The pack's root member swapped for the made one (root comes last)
rel, member = sys.argv[1], open(sys.argv[2], "rb").read()
lst = os.path.join(rel, "ZyperOS-pixel2-system.txt.unsigned")
pack = glob.glob(os.path.join(rel, "*.zpk"))[0]
lines = open(lst).read().split("\n")
for i, l in enumerate(lines):
    w = l.split(" ")
    if w[0] == "file" and w[-1] == "root.squashfs":
        off = int(w[3])
        w[4], w[5] = str(len(member)), "g"
        lines[i] = " ".join(w)
data = open(pack, "rb").read()[:off] + member
open(pack, "wb").write(data)
for i, l in enumerate(lines):
    if l.startswith("pack "):
        lines[i] = "pack %s %d %s" % (os.path.basename(pack), len(data), hashlib.sha256(data).hexdigest())
open(lst, "w").write("\n".join(lines))
PY
sh "$ROOT/tools/update-key.sh" sign "$T/rel4/ZyperOS-pixel2-system.txt.unsigned" \
	"$T/rel4/ZyperOS-pixel2-system.txt" "$KEY" > /dev/null || bad "signing the system"
run check --source "file://$T/rel4/"
run download --source "file://$T/rel4/"
expect "slots: a member that fills the output just as its input runs out" "$?:$(state):$(bootstate b)" "0:ready:0.3.0"
head -c "$(wc -c < "$SL/sys4/root.squashfs" | tr -d ' ')" "$SL/p4" | cmp -s - "$SL/sys4/root.squashfs" &&
	ok "  ...and root B holds it" || bad "  ...root B is not the system"

# A folder's list where the system's belongs is refused, and the folder's
# check goes on
cp "$T/rel2/ZyperOS-pixel2-update.txt" "$T/rel2/ZyperOS-pixel2-system.txt"
newcard
run check --source "file://$T/rel2/"
expect "slots: a folder list as the system's is refused; the folder is offered" "$?:$(state):$(field kind):$(field version)" "0:available::0.2.0"
grep -q 'a folder list where a system list belongs' "$CARD/.userdata/pixel2/update/log" && ok "  ...for its kind" || bad "  ...not for its kind"

# --- the kernel's form ---------------------------------------------------------
# A system that carries its kernel LZ4-compressed too (boot/lz4/Image) puts
# that form in the slot, as Image, only where the running U-Boot says in its
# device tree that it unpacks LZ4 at speed (/chosen/zyperos,fast-lz4); with
# a U-Boot from before, and from a system without that file, the plain
# kernel (docs/updates.md, "The kernel's form"). boot/lz4/ itself never goes
# onto the boot partition, and the room asked for is the form's.
rm -rf "$SL/sys7" "$SL/sys8" "$SL/dt"
mkdir -p "$SL/sys7/boot/lz4" "$SL/sys8/boot" "$SL/dt/chosen"
noise 1500000 "$SL/sys7/root.squashfs"
noise 300000 "$SL/sys7/boot/Image"
noise 120000 "$SL/sys7/boot/lz4/Image"
noise 5000 "$SL/sys7/boot/board.dtb"
cp "$SL/sys7/root.squashfs" "$SL/sys8/"
cp "$SL/sys7/boot/Image" "$SL/sys7/boot/board.dtb" "$SL/sys8/boot/"
for r in 7 8; do
	python3 "$ROOT/tools/update-pack.py" --kind system --payload "$SL/sys$r" --version 0.$r.0 \
		--device pixel2 --out "$T/rel$r" > /dev/null &&
	sh "$ROOT/tools/update-key.sh" sign "$T/rel$r/ZyperOS-pixel2-system.txt.unsigned" \
		"$T/rel$r/ZyperOS-pixel2-system.txt" "$KEY" > /dev/null || bad "packing system 0.$r.0"
done
grep -q ' boot/lz4/Image$' "$T/rel7/ZyperOS-pixel2-system.txt" && ok "kernel form: the system's list names boot/lz4/Image" ||
	bad "kernel form: boot/lz4/Image is not in the system's list"
formcard() {
	rm -rf "$SL/boot/b"
	printf 'slot=a\ntrial=0\ntry=0\nfell=-\na=0.1.0\nb=-\n' > "$SL/boot/bootstate.txt"
	echo "root=/dev/vda2 zyperos.slot=a zyperos.trial=0" > "$SL/cmdline"
	head -c 3000000 /dev/zero > "$SL/p4"
	newcard
}
formput() { # formput REL: check and download it into slot b
	run check --source "file://$T/$1/" > /dev/null
	run download --source "file://$T/$1/"
}
export ZYPEROS_UPDATE_DT=$SL/dt
formcard
formput rel7
expect "kernel form: a U-Boot from before (no marker) gets the plain kernel" "$?:$(state):$(bootstate b)" "0:ready:0.7.0"
cmp -s "$SL/boot/b/Image" "$SL/sys7/boot/Image" && ok "  .../b/Image is the plain kernel" || bad "  .../b/Image is not the plain kernel"
[ -e "$SL/boot/b/lz4" ] || [ -e "$SL/boot/b/Image.lz4" ] && bad "  ...the LZ4 form put on the boot partition too" ||
	ok "  ...and the LZ4 form not put there"
: > "$SL/dt/chosen/zyperos,fast-lz4"
formcard
formput rel7
expect "kernel form: a U-Boot that unpacks LZ4 at speed gets the LZ4 kernel" "$?:$(state):$(bootstate b)" "0:ready:0.7.0"
cmp -s "$SL/boot/b/Image" "$SL/sys7/boot/lz4/Image" && ok "  ...as /b/Image" || bad "  .../b/Image is not the LZ4 form"
cmp -s "$SL/boot/b/board.dtb" "$SL/sys7/boot/board.dtb" && ok "  ...the device tree beside it as it is" ||
	bad "  .../b/board.dtb is wrong"
[ -e "$SL/boot/b/lz4" ] && bad "  ...a /b/lz4 folder made" || ok "  ...and no /b/lz4 folder"
grep -q 'boot/lz4/Image goes into slot b as Image' "$CARD/.userdata/pixel2/update/log" && ok "  ...and the log says so" ||
	bad "  ...not in the log"
formcard
formput rel8
expect "kernel form: the marker, and a system without the LZ4 file: the plain kernel" "$?:$(state):$(bootstate b)" "0:ready:0.8.0"
cmp -s "$SL/boot/b/Image" "$SL/sys8/boot/Image" && ok "  .../b/Image is the plain kernel" || bad "  .../b/Image is not the plain kernel"
# Room for the LZ4 kernel and the device tree, and the kernel once more for
# its copy (245000 bytes), not for the plain kernel's 605000
formcard
(export ZYPEROS_UPDATE_BOOT_FREE=300000; formput rel7)
expect "kernel form: the room asked for is the LZ4 form's" "$(state):$(bootstate b)" "ready:0.7.0"
rm "$SL/dt/chosen/zyperos,fast-lz4"
formcard
(export ZYPEROS_UPDATE_BOOT_FREE=300000; formput rel7)
expect "  ...and the plain kernel's without the marker: no room" "$(state):$(bootstate b)" "error:-"
unset ZYPEROS_UPDATE_DT

# --- closed files (format 2) --------------------------------------------------
# A system that names closed files (the Brick's GPU and Wi-Fi files, which no
# release carries): the ones the card lacks are fetched from where they are
# published and checked before anything of the slots is touched; one that is
# not the bytes the list names, or cannot be had, stops it there with the
# running system as it was; the files no system on the card names any more
# go. Published here as file:// (the device takes https only, but from a
# test's own source); the image's lists as plastron's closed-files.sh writes
# them.
sha() { shasum -a 256 "$1" | cut -c1-64; }
cname() { echo "$(sha "$1" | cut -c1-16)-$2"; }
PUB=$SL/published
rm -rf "$PUB" "$SL/sys5" "$SL/lists5" "$SL/running"
mkdir -p "$PUB" "$SL/sys5/boot" "$SL/lists5" "$SL/running" "$SL/have"
noise 1500000 "$SL/sys5/root.squashfs"
noise 6000 "$SL/sys5/boot/Image"
noise 3000 "$SL/have/libEGL.so"          # on the card already, by its name
noise 4000 "$PUB/fw_xr829.bin"           # new in this system: published
noise 4000 "$SL/have/fw_xr829.bin"       # the running system's own
EGL=$(cname "$SL/have/libEGL.so" libEGL.so)
FW=$(cname "$PUB/fw_xr829.bin" fw_xr829.bin)
OLDFW=$(cname "$SL/have/fw_xr829.bin" fw_xr829.bin)
{
	echo "$(wc -c < "$SL/have/libEGL.so" | tr -d ' ') $EGL $(sha "$SL/have/libEGL.so") https://example.invalid/libEGL.so"
	echo "$(wc -c < "$PUB/fw_xr829.bin" | tr -d ' ') $FW $(sha "$PUB/fw_xr829.bin") https://example.invalid/fw_xr829.bin"
} > "$SL/lists5/brick.list"
printf '3000 %s\n4000 %s\n' "$EGL" "$OLDFW" > "$SL/running/brick.list"
export ZYPEROS_UPDATE_CLOSED_LISTS=$SL/running
python3 "$ROOT/tools/update-pack.py" --kind system --payload "$SL/sys5" --version 0.5.0 \
	--device pixel2 --out "$T/rel5" --closed "$SL/lists5" > /dev/null || bad "packing a system with closed files"
expect "closed: the system's list is format 2, a closed line a file" \
	"$(head -1 "$T/rel5/ZyperOS-pixel2-system.txt.unsigned"):$(grep -c '^closed ' "$T/rel5/ZyperOS-pixel2-system.txt.unsigned")" \
	"zyperos-update 2:2"
sed "s|https://example.invalid/|file://$PUB/|" "$T/rel5/ZyperOS-pixel2-system.txt.unsigned" > "$T/rel5/sys.unsigned"
sh "$ROOT/tools/update-key.sh" sign "$T/rel5/sys.unsigned" "$T/rel5/ZyperOS-pixel2-system.txt" "$KEY" > /dev/null ||
	bad "signing the system with closed files"
closedcard() { # the running system's files in closed/, and one no system names
	rm -rf "$SL/boot/closed" "$SL/boot/b"
	mkdir -p "$SL/boot/closed"
	cp "$SL/have/libEGL.so" "$SL/boot/closed/$EGL"
	cp "$SL/have/fw_xr829.bin" "$SL/boot/closed/$OLDFW"
	noise 100 "$SL/boot/closed/libEGL.so"
	printf 'slot=a\ntrial=0\ntry=0\nfell=-\na=0.1.0\nb=0.1.5\n' > "$SL/boot/bootstate.txt"
	echo "root=/dev/vda2 zyperos.slot=a zyperos.trial=0" > "$SL/cmdline"
	head -c 3000000 /dev/zero > "$SL/p4"
	cp "$SL/p4" "$SL/p4.before"
	newcard
}
untouched() { # untouched WHAT: bootstate, root B and closed/ as they were
	expect "  ...bootstate as it was ($1)" "$(bootstate slot):$(bootstate trial):$(bootstate b)" "a:0:0.1.5"
	cmp -s "$SL/p4" "$SL/p4.before" && ok "  ...root B untouched ($1)" || bad "  ...root B was written ($1)"
	[ -e "$SL/boot/closed/$FW" ] || [ -n "$(ls "$SL/boot/closed" | grep '\.new$')" ] &&
		bad "  ...a closed file put on the card ($1)" || ok "  ...closed/ as it was ($1)"
}
slots_env
mv "$PUB/fw_xr829.bin" "$SL/fw.good"
noise 4000 "$PUB/fw_xr829.bin"           # the same size, other bytes
closedcard
run check --source "file://$T/rel5/"
expect "closed: check counts the closed file the card lacks" "$?:$(state):$(field kind)" "0:available:system"
dl=$(field download)
[ "${dl:-0}" -ge 4000 ] && ok "  ...in the bytes to download ($dl)" || bad "  ...not in the bytes to download ($dl)"
run download --source "file://$T/rel5/"
expect "closed: a closed file that is not the list's stops the update" "$?:$(state)" "2:error"
grep -q "closed file $FW is not the one the list names" "$CARD/.userdata/pixel2/update/status" &&
	ok "  ...saying which and why" || bad "  ...not said: $(field message)"
untouched "a wrong file"
rm "$PUB/fw_xr829.bin"
run download --source "file://$T/rel5/"
expect "closed: a closed file that cannot be had stops it, to go on later" "$?:$(state)" "2:stopped"
grep -q "could not get the closed file $FW" "$CARD/.userdata/pixel2/update/status" &&
	ok "  ...saying which" || bad "  ...not said: $(field message)"
untouched "no file"
mv "$SL/fw.good" "$PUB/fw_xr829.bin"
run download --source "file://$T/rel5/"
expect "closed: published again, Download goes on and installs" "$?:$(state):$(bootstate slot):$(bootstate trial):$(bootstate b)" "0:ready:b:1:0.5.0"
cmp -s "$SL/boot/closed/$FW" "$PUB/fw_xr829.bin" && ok "  ...the new closed file in closed/, by its own name" ||
	bad "  ...closed/$FW is not the published file"
cmp -s "$SL/boot/closed/$EGL" "$SL/have/libEGL.so" && ok "  ...the one the card had kept, not fetched" ||
	bad "  ...closed/$EGL changed"
cmp -s "$SL/boot/closed/$OLDFW" "$SL/have/fw_xr829.bin" && ok "  ...the running system's own file kept beside it" ||
	bad "  ...the running system's closed/$OLDFW is gone or changed"
[ -e "$SL/boot/closed/libEGL.so" ] && bad "  ...a file no system names is left" || ok "  ...and a file no system names is gone"
ls "$SL/boot/closed" | grep -q '\.new$' && bad "  ...a .new is left" || ok "  ...nothing half written left"
[ -d "$CARD/.zyperos-system" ] && bad "  ...the staging is left" || ok "  ...the staging is gone"

# The update ZyperOS Installer puts on the card over Flash Drive: the release's
# files and, in the folder's closed/ by their names on the card, the closed
# files the computer fetched (docs/updates.md, "Over Flash Drive"). The
# handheld has no internet: they are read from there, and checked all the
# same; one that is not the list's bytes stops it, as a fetched one does.
mkdir -p "$T/rel7/closed"
cp "$T/rel5/ZyperOS-pixel2-system.txt" "$T/rel5/"*.zpk "$T/rel7/"
cp "$PUB/fw_xr829.bin" "$T/rel7/closed/$FW"
mv "$PUB/fw_xr829.bin" "$SL/fw.away"     # not to be had where it is published
closedcard
run check --source "file://$T/rel7/" > /dev/null
run download --source "file://$T/rel7/"
expect "closed: from the source folder's closed/, nothing published" "$?:$(state):$(bootstate slot):$(bootstate b)" "0:ready:b:0.5.0"
cmp -s "$SL/boot/closed/$FW" "$SL/fw.away" && ok "  ...the folder's closed file in closed/" ||
	bad "  ...closed/$FW is not the folder's file"
noise 4000 "$T/rel7/closed/$FW"
closedcard
run check --source "file://$T/rel7/" > /dev/null
run download --source "file://$T/rel7/"
expect "closed: a wrong file in the source folder's closed/ stops it" "$?:$(state)" "2:error"
untouched "a wrong file in the folder"
mv "$SL/fw.away" "$PUB/fw_xr829.bin"

# The running system's lists out of reach: nothing in closed/ goes
closedcard
(export ZYPEROS_UPDATE_CLOSED_LISTS=$SL/nothing; run check --source "file://$T/rel5/"; run download --source "file://$T/rel5/")
expect "closed: without the running system's lists" "$(state):$(bootstate b)" "ready:0.5.0"
[ -e "$SL/boot/closed/libEGL.so" ] && [ -e "$SL/boot/closed/$OLDFW" ] && ok "  ...closed/ only gains" ||
	bad "  ...a file in closed/ went without the running system's lists"

# No room for them on the boot partition stops it before anything is written:
# room for the kernel (6000 bytes, and once more for its copy), not for the
# 4000 of the closed file too
closedcard
run check --source "file://$T/rel5/" > /dev/null
(export ZYPEROS_UPDATE_BOOT_FREE=14000; run download --source "file://$T/rel5/")
expect "closed: no room on the boot partition for them stops it" "$(state)" "error"
untouched "no room"

# A closed line in a format-1 list is refused (an updater of that format
# would switch without the file), and the folder's check goes on
sed '1s/.*/zyperos-update 1/' "$T/rel5/sys.unsigned" > "$T/rel5/sys1.unsigned"
mkdir -p "$T/rel6"
cp "$T/rel5/"*.zpk "$T/rel2/ZyperOS-pixel2-update.txt" "$T/rel2/ZyperOS-v0.2.0-pixel2-update.zpk" "$T/rel6/"
sh "$ROOT/tools/update-key.sh" sign "$T/rel5/sys1.unsigned" "$T/rel6/ZyperOS-pixel2-system.txt" "$KEY" > /dev/null
closedcard
run check --source "file://$T/rel6/"
expect "closed: a format-1 list with a closed line is refused; the folder is offered" "$?:$(state):$(field kind):$(field version)" "0:available::0.2.0"
grep -q 'a closed line in a format-1 list' "$CARD/.userdata/pixel2/update/log" && ok "  ...for its format" || bad "  ...not for its format"
unset ZYPEROS_UPDATE_CLOSED_LISTS
rm -f "$SL/p4.before"
unset ZYPEROS_UPDATE_CMDLINE ZYPEROS_UPDATE_BOOT ZYPEROS_UPDATE_PART2 ZYPEROS_UPDATE_PART4

# --- the card's partitions, as the image names them ---------------------------
# An image whose system file names root A at 6 and root B at 7 (plastron
# writes ZyperOS's config/device/<id>.system there), and no partition named
# by the checks: the new system goes into the card's partition 7, not 4
# (update/slots.c; 1, 2 and 4 where the file names none)
sh "$ROOT/tools/update-key.sh" sign "$T/rel2/ZyperOS-pixel2-system.txt.unsigned" \
	"$T/rel2/ZyperOS-pixel2-system.txt" "$KEY" > /dev/null || bad "signing the system list again"
head -c 3000000 /dev/zero > "$SL/card6"
head -c 3000000 /dev/zero > "$SL/card7"
printf 'slot=a\ntrial=0\ntry=0\nfell=-\na=0.1.0\nb=-\n' > "$SL/boot/bootstate.txt"
echo "root=/dev/vda6 zyperos.slot=a zyperos.trial=0" > "$SL/cmdline"
printf 'version 0.1.0\nupdate 1\ndevice pixel2\ntable mbr\npart-boot 1\npart-root-a 6\npart-root-b 7\npart-games 3\nhas usbdrive\n' > "$T/system"
export ZYPEROS_UPDATE_CMDLINE=$SL/cmdline ZYPEROS_UPDATE_BOOT=$SL/boot ZYPEROS_UPDATE_CARD=$SL/card
newcard
run check --source "file://$T/rel2/" > /dev/null
run download --source "file://$T/rel2/"
expect "parts: the system goes into the partition the image names for root B" "$?:$(state)" "0:ready"
head -c 2000000 "$SL/card7" | cmp -s - "$SL/sys2/root.squashfs" && ok "  ...partition 7 holds the new root" || bad "  ...partition 7 does not hold the new root"
head -c 2000000 "$SL/card6" | cmp -s - "$SL/sys2/root.squashfs" && bad "  ...partition 6, the running root, was written" || ok "  ...partition 6, the running root, untouched"
unset ZYPEROS_UPDATE_CMDLINE ZYPEROS_UPDATE_BOOT ZYPEROS_UPDATE_CARD

# An image that names its partitions and no root B has one root, no slots:
# the system never goes into partition 4, which on such a card is something
# else (the Brick's games partition, before its own A/B)
head -c 3000000 /dev/zero > "$SL/card2"
head -c 3000000 /dev/zero > "$SL/card4"
printf 'slot=a\ntrial=0\ntry=0\nfell=-\na=0.1.0\nb=-\n' > "$SL/boot/bootstate.txt"
echo "zyperos.slot=a zyperos.trial=0" > "$SL/cmdline"
printf 'version 0.1.0\nupdate 1\ndevice pixel2\ntable gpt\npart-boot 1\npart-root-a 2\npart-games 4\n' > "$T/system"
export ZYPEROS_UPDATE_CMDLINE=$SL/cmdline ZYPEROS_UPDATE_BOOT=$SL/boot ZYPEROS_UPDATE_CARD=$SL/card
newcard
run check --source "file://$T/rel2/" > /dev/null
run download --source "file://$T/rel2/" > /dev/null
head -c 3000000 /dev/zero > "$SL/zero4"
cmp -s "$SL/card4" "$SL/zero4" && ok "parts: no root B named, no slots: partition 4 untouched" ||
	bad "parts: no root B named, and partition 4 was written"
unset ZYPEROS_UPDATE_CMDLINE ZYPEROS_UPDATE_BOOT ZYPEROS_UPDATE_CARD

# --- the update channel (docs/updates.md, "Channels") --------------------------
# A GitHub-shaped tree: releases/latest/download/ is the latest stable
# release (0.2.0), releases/download/<tag>/ each release's own files, and a
# release list as GitHub's API answers it. 0.3.0-rc.10 is the newest release
# candidate; rc.9 comes first in the list, so only the version says which is
# newer (by bytes, "rc.10" sorts before "rc.9"). The test card, the draft,
# the kit and the candidate without this device's list all name a newer
# version and are passed by.
printf 'version 0.1.0\nupdate 1\n' > "$T/system"
GH=$T/gh/releases
mkdir -p "$GH/latest/download" "$GH/download/v0.2.0" "$GH/download/v0.3.0-rc.10"
# Only the folder's list and pack: rel2's system list was made a folder's above
for d in "$GH/latest/download" "$GH/download/v0.2.0"; do
	cp "$T/rel2/ZyperOS-pixel2-update.txt" "$PACK2" "$d/"
done
mkrel "$T/r3" 0.3.0-rc.10
noise 310000 "$T/r3/ZyperOS/zyperos.elf"
words 2500 "$T/r3/ZyperOS/cores/c_libretro.so"
pack "$T/r3" 0.3.0-rc.10 "$GH/download/v0.3.0-rc.10" || bad "packing the release candidate"
asset() { printf '{"name": "%s", "size": 1, "uploader": {"login": "x", "id": 1}}' "$1"; }
rel() { # rel TAG DRAFT PRERELEASE ASSET...
	tag=$1 draft=$2 pre=$3
	shift 3
	printf '{"url": "https://api.github.com/x", "id": 1, "author": {"login": "x", "site_admin": false},\n'
	printf ' "tag_name": "%s", "name": "ZyperOS \\"%s\\"", "draft": %s, "prerelease": %s,\n' "$tag" "$tag" "$draft" "$pre"
	printf ' "body": "Line one\\nwith \\"quotes\\", a \\\\ and \\u00e9", "reactions": null, "assets": ['
	first=1
	for a in "$@"; do [ $first = 1 ] || printf ', '; first=0; asset "$a"; done
	printf ']}'
}
U=ZyperOS-pixel2-update.txt
{
	printf '[\n'
	rel test/v0.9.0-memtest.1 false true "$U"; printf ',\n'
	rel v0.9.0-rc.1 true true "$U"; printf ',\n'
	rel v0.9.0-kit.1 false true "$U"; printf ',\n'
	rel v0.3.1-rc.1 false true ZyperOS-brick-update.txt SHA256SUMS; printf ',\n'
	rel v0.3.0-rc.9 false true "$U"; printf ',\n'
	rel v0.3.0-rc.10 false true "$U" SHA256SUMS; printf ',\n'
	rel cores-2026-11-16 false true "$U"; printf ',\n'
	rel v0.2.0 false false "$U"; printf ',\n'
	rel v0.1.0 false false "$U"
	printf '\n]\n'
} > "$T/releases.json"
GHSRC="file://$GH/latest/download/"
test_run() { run "$@" --source "$GHSRC" --releases "file://$T/releases.json"; }
log_has() { grep -q "$1" "$CARD/.userdata/pixel2/update/log"; }

newcard
test_run check --channel test
expect "test channel: the newest release candidate over an older stable release" "$?:$(state):$(field version):$(field channel)" "0:available:0.3.0-rc.10:test"
log_has 'test channel: v0.3.0-rc.10 (the newest stable release: v0.2.0)' && ok "  ...said in the log, by its tag" || bad "  ...not in the log"
expect "  ...the channel kept for the next look" "$(cat "$CARD/.userdata/pixel2/update/channel")" "test"
log_has 'memtest\|v0.9.0' && bad "  ...a test card, a draft or a kit was named" || ok "  ...no test card, draft or kit taken"
test_run check
expect "stable channel: the latest release, as before" "$?:$(state):$(field version):$(field channel)" "0:available:0.2.0:"
test_run download --channel test
expect "test channel: Download looks again on Test, then stages the candidate" "$?:$(state):$(field version)" "0:ready:0.3.0-rc.10"
same_tree "$CARD/ZyperOS.next" "$T/r3/ZyperOS" && ok "  ...from its own release's pack" || bad "  ...the staged folder is not the candidate"
test_run check --channel stable
expect "back to Stable: the staged test build goes" "$(state):$(field version)" "available:0.2.0"
[ -d "$CARD/ZyperOS.next" ] && bad "  ...ZyperOS.next is left, and the next start would install it" || ok "  ...nothing staged for the next start"
log_has 'the staged test build 0.3.0-rc.10 goes' && ok "  ...said in the log" || bad "  ...not in the log"

# Back on Stable and a restart before the next look (that look waits while a
# download runs): the launcher's copy of the setting (update/update_channel)
# says stable at once, and the candidate never goes in
CH=$CARD/.userdata/pixel2/update/update_channel
setch() { mkdir -p "${CH%/*}" && echo "$1" > "$CH"; }
newcard
setch test
test_run download --channel test > /dev/null
expect "test channel: the candidate staged and ready" "$(state):$(cat "$CARD/ZyperOS.next/.ready" 2>/dev/null)" "ready:0.3.0-rc.10"
setch stable
apply
expect "back to Stable, restarted before a look: the switch does not install the candidate" "$(cat "$CARD/ZyperOS/VERSION")" "0.1.0"
[ -d "$CARD/ZyperOS.next" ] && bad "  ...ZyperOS.next is left" || ok "  ...and removes it"
[ -e "$CARD/.userdata/pixel2/update/status" ] && bad "  ...its 'ready' status is left" || ok "  ...and its 'ready' status"
log_has 'the staged update 0.3.0-rc.10 is a test build and Update Channel is Stable: removed' &&
	ok "  ...said in the log" || bad "  ...not in the log"
# A download that starts on Test after the copy says stable is refused
newcard
setch stable
test_run download --channel test
expect "back to Stable: a download on Test is refused" "$?:$(state)" "2:error"
[ -d "$CARD/ZyperOS.next" ] && bad "  ...something is staged" || ok "  ...nothing staged"
# Back on Stable while the candidate downloads: a server that changes the
# copy to stable when the pack is asked for, as the launcher does when the
# player picks Stable then. No .ready, nothing staged.
cat > "$T/switch-serve.py" <<'PY'
import http.server, os, sys
root, switch, portfile = sys.argv[1:4]
class H(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        path = os.path.join(root, os.path.basename(self.path))
        if not os.path.isfile(path):
            self.send_error(404); return
        if path.endswith('.zpk'):
            with open(switch, 'w') as f: f.write('stable\n')
        data = open(path, 'rb').read()
        rng = self.headers.get('Range', '')
        if rng.startswith('bytes='):
            a, b = rng[6:].split('-')
            a, b = int(a), int(b) if b else len(data) - 1
            self.send_response(206)
            self.send_header('Content-Range', 'bytes %d-%d/%d' % (a, b, len(data)))
            data = data[a:b + 1]
        else:
            self.send_response(200)
        self.send_header('Content-Length', str(len(data)))
        self.end_headers()
        self.wfile.write(data)
    def log_message(self, *a): pass
s = http.server.HTTPServer(('127.0.0.1', 0), H)
open(portfile + '.tmp', 'w').write(str(s.server_address[1]))
os.rename(portfile + '.tmp', portfile)
s.serve_forever()
PY
newcard
setch test
rm -f "$T/port"
python3 "$T/switch-serve.py" "$GH/download/v0.3.0-rc.10" "$CH" "$T/port" &
srv=$!
i=0
while [ ! -s "$T/port" ] && [ $i -lt 100 ]; do sleep 0.1; i=$((i + 1)); done
run download --channel test --source "http://127.0.0.1:$(cat "$T/port" 2>/dev/null)/"
rc=$?
kill $srv 2> /dev/null
wait $srv 2> /dev/null
expect "back to Stable while the candidate downloads: refused at the end" "$rc:$(state):$(cat "$CH")" "2:error:stable"
[ -d "$CARD/ZyperOS.next" ] && bad "  ...ZyperOS.next is left" || ok "  ...no .ready, nothing staged"
grep -q '0.3.0-rc.10 is a test build and Update Channel is Stable' "$CARD/.userdata/pixel2/update/status" &&
	ok "  ...the status says why" || bad "  ...the status does not say why"

# Installed, then back to Stable: no step back to the older stable release
newcard
setch test
test_run download --channel test > /dev/null
apply
rm -f "$CARD/ZyperOS/.trial"
expect "test channel: the candidate installed (the copy of the setting says test)" "$(cat "$CARD/ZyperOS/VERSION")" "0.3.0-rc.10"
test_run check --channel test
expect "  ...and it is the newest on Test" "$?:$(state)" "1:uptodate"
test_run check --channel stable
expect "back to Stable on a newer candidate: up to date, no step back to 0.2.0" "$?:$(state):$(field installed):$(field version)" "1:uptodate:0.3.0-rc.10:0.2.0"
test_run download --channel stable
expect "  ...and Download installs nothing" "$?:$(state)" "1:uptodate"
[ -d "$CARD/ZyperOS.next" ] && bad "  ...0.2.0 was staged" || ok "  ...nothing staged"

# A stable release newer than the newest candidate: Test offers it
{
	printf '['
	rel v0.2.0-rc.3 false true "$U"; printf ','
	rel v0.2.0 false false "$U"
	printf ']'
} > "$T/releases2.json"
newcard
run check --channel test --source "$GHSRC" --releases "file://$T/releases2.json"
expect "test channel: a stable release newer than every candidate is offered" "$?:$(state):$(field version)" "0:available:0.2.0"
# No list to read (GitHub's limit, no network to its API): Test still
# offers the stable release, and the log says why
newcard
run check --channel test --source "$GHSRC" --releases "file://$T/no-such-list.json"
expect "test channel: no release list, the latest stable release" "$?:$(state):$(field version)" "0:available:0.2.0"
log_has 'cannot read the release list' && ok "  ...said in the log" || bad "  ...not in the log"
printf '[{"tag_name": "v0.3.0-rc.10", "draft": false, "prerelease": true, "assets": [{"name": "%s"}' "$U" > "$T/cut.json"
newcard
run check --channel test --source "$GHSRC" --releases "file://$T/cut.json"
expect "test channel: a list cut short is no list" "$?:$(state):$(field version)" "0:available:0.2.0"
# ...and with the stable release no newer than the one installed, no list is
# no answer: a candidate may be out. The look failed (Try Again on the
# page), never "up to date" (a tester's first looks on Test said so while a
# candidate was out, a 403 from the API in one's log, and only a later look
# offered it). Stable says up to date there, as before.
newcard
echo 0.2.0 > "$CARD/ZyperOS/VERSION"
run check --channel test --source "$GHSRC" --releases "file://$T/no-such-list.json"
expect "test channel: no release list, the stable release not newer: the look failed" "$?:$(state):$(field version)" "2:error:"
grep -q 'release list' "$CARD/.userdata/pixel2/update/status" && ok "  ...the status says why" || bad "  ...the status does not say why"
newcard
echo 0.2.0 > "$CARD/ZyperOS/VERSION"
run check --channel test --source "$GHSRC" --releases "file://$T/cut.json"
expect "test channel: a list cut short, the stable release not newer: the look failed" "$?:$(state)" "2:error"
newcard
echo 0.2.0 > "$CARD/ZyperOS/VERSION"
run check --source "$GHSRC" --releases "file://$T/no-such-list.json"
expect "stable channel: the same card is up to date (no list read)" "$?:$(state):$(field version)" "1:uptodate:0.2.0"
# Over the cable the computer's files are what there is, on either channel
newcard
mkdir -p "$CABLE"
cp "$T/rel2/ZyperOS-pixel2-update.txt" "$PACK2" "$CABLE/"
run check --channel test --source "file://$CABLE/" --releases "file://$T/releases.json"
expect "test channel over the cable: the cable's release" "$?:$(state):$(field version)" "0:available:0.2.0"
[ -e "$CARD/.userdata/pixel2/update/channel" ] && bad "  ...the cable's look changed the channel kept" || ok "  ...and the channel kept is not the cable's to change"

# A card with slots: a candidate's system waiting in the other slot does not
# start once the handheld is back on Stable
slots_env
printf 'slot=b\ntrial=1\ntry=0\nfell=-\na=0.1.0\nb=0.3.0-rc.10\n' > "$SL/boot/bootstate.txt"
echo "root=/dev/vda2 zyperos.slot=a zyperos.trial=0" > "$SL/cmdline"
newcard
mkdir -p "$CARD/.userdata/pixel2/update"
echo test > "$CARD/.userdata/pixel2/update/channel"
test_run check --channel stable > /dev/null
expect "back to Stable with slots: the running slot starts next, the candidate's slot holds none" \
	"$(bootstate slot):$(bootstate trial):$(bootstate b):$(bootstate a)" "a:0:-:0.1.0"
printf 'slot=b\ntrial=1\ntry=0\nfell=-\na=0.1.0\nb=0.2.0\n' > "$SL/boot/bootstate.txt"
echo test > "$CARD/.userdata/pixel2/update/channel"
test_run check --channel stable > /dev/null
expect "  ...a stable system waiting there still starts" "$(bootstate slot):$(bootstate trial):$(bootstate b)" "b:1:0.2.0"
unset ZYPEROS_UPDATE_CMDLINE ZYPEROS_UPDATE_BOOT ZYPEROS_UPDATE_PART2 ZYPEROS_UPDATE_PART4

# --- the device, as the image names it ----------------------------------------
# No --device: the system file's device line, and pixel2 where it has none
printf 'version 0.1.0\nupdate 1\ndevice brick\n' > "$T/system"
newcard
"$BIN" status --card "$CARD" > /dev/null 2>&1
[ -d "$CARD/.userdata/brick/update" ] && [ ! -d "$CARD/.userdata/pixel2/update" ] &&
	ok "device: the image's device line names the state folder" || bad "device: not the image's device line"
printf 'version 0.1.0\nupdate 1\n' > "$T/system"
newcard
"$BIN" status --card "$CARD" > /dev/null 2>&1
[ -d "$CARD/.userdata/pixel2/update" ] && ok "device: pixel2 where the image names none" || bad "device: no pixel2 where the image names none"

if [ $fails -gt 0 ]; then
	echo "check-update: $fails failed (files in $T)"
	exit 1
fi
rm -rf "$T"
echo "check-update: all passed"
