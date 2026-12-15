#!/bin/sh
# PortMaster's control.txt for ZyperOS (res/portmaster/control.txt): where a
# port finds its own folder, on either card. A port's script sources it and
# names its folder GAMEDIR="/$directory/ports/<its folder>"; PortMaster and
# its runtimes are $controlfolder.
#
# control.txt is copied with the system card (/mnt/SDCARD), the second card
# (/mnt/SDCARD2) and /roms, the image's link to the system card's Roms
# (plastron's ports-post-build.sh), in a scratch folder, and the files it
# sources there as stand-ins. A port script in PortMaster's own layout runs
# as launch.sh's run_port runs it (bash, from its own folder, by its full
# path), from:
#   - the system card's Roms/Ports: $directory "roms", its GAMEDIR
#     /roms/ports/<folder>, as it always was;
#   - the second card's roms/ports (a card from another system): its GAMEDIR
#     its own folder there, beside the script;
#   - the second card's ROMS/Ports (ZyperOS's names, ROMS in capitals), and
#     ports at the card's top: $directory that card's games root;
# and from each, $controlfolder the system card's PortMaster.
# Runs with the computer's bash; the device's is bash 5 (plastron's).
set -u
SRC=res/portmaster/control.txt
T=$(mktemp -d "${TMPDIR:-/tmp}/pmcontrol-check.XXXXXX")
# its real path: realpath in control.txt gives that one (macOS's /tmp is a link)
T=$(cd "$T" && pwd -P)
trap 'rm -rf "$T"' EXIT
fails=0
ok() { echo "  ok   $1"; }
bad() { echo "  FAIL $1"; fails=$((fails + 1)); }

if ! command -v realpath > /dev/null 2>&1; then
	echo "skipped: no realpath on this computer (the device's busybox has it)"
	exit 0
fi
for pat in '/mnt/SDCARD' '"/roms/ports/PortMaster"' 'directory="roms"'; do
	grep -qF "$pat" "$SRC" || bad "control.txt has $pat"
done

# The system card, with PortMaster's files that control.txt sources as
# stand-ins, and /roms. Its Ports folder is "ports" here: the card's exFAT
# matches /roms/ports to Roms/Ports, which a computer's disk may not
PM="$T/card/Roms/ports/PortMaster"
mkdir -p "$PM" "$T/card/ZyperOS/portmaster" "$T/card2" "$T/out" || exit 1
ln -s "$T/card/Roms" "$T/roms"
sed -e "s#/mnt/SDCARD2#$T/card2#g" -e "s#/mnt/SDCARD#$T/card#g" \
	-e "s#\"/roms/#\"$T/roms/#g" -e "s#\"/\$directory/ports/PortMaster\"#\"$T/\$directory/ports/PortMaster\"#g" \
	"$SRC" > "$PM/control.txt"
: > "$PM/device_info.txt"
: > "$PM/funcs.txt"
cat > "$T/card/ZyperOS/portmaster/device.txt" << 'EOF'
DISPLAY_WIDTH=640
DISPLAY_HEIGHT=480
ASPECT_X=4
ASPECT_Y=3
pm_device() { :; }
EOF

# A port in PortMaster's layout: its script, beside its folder. It says
# where it found itself, one value a line
port() {
	mkdir -p "$1/oddkeys"
	cat > "$1/Odd Keys.sh" << EOF
#!/bin/bash
if [ -d "/opt/system/Tools/PortMaster/" ]; then
  controlfolder="/opt/system/Tools/PortMaster"
else
  controlfolder="$T/roms/ports/PortMaster"
fi
source \$controlfolder/control.txt
GAMEDIR="/\$directory/ports/oddkeys"
{
  echo "\$directory"
  echo "\$controlfolder"
  echo "\$GAMEDIR"
  cd "\$GAMEDIR" 2> /dev/null && pwd -P
} > "$T/out/\$PMCASE"
exit 0
EOF
}

# As run_port starts it: from its own folder, by its full path; what it says
# kept as $2. Each card of its own: a computer's disk may match names in any
# case, as exFAT does
run() {
	( cd "${1%/*}" && PMCASE=$2 bash "$1" ) > "$T/run.log" 2>&1 || { bad "$1 ran: $(cat "$T/run.log")"; return 1; }
}
card2() { rm -rf "$T/card2" && mkdir -p "$T/card2"; }

line() { sed -n "${2}p" "$T/out/$1"; }

echo "a port on the system card:"
port "$T/card/Roms/ports"
run "$T/card/Roms/ports/Odd Keys.sh" sys
[ "$(line sys 1)" = roms ] && ok '$directory "roms", as it always was' || bad "\$directory \"$(line sys 1)\", not roms"
[ "$(line sys 3)" = /roms/ports/oddkeys ] && ok 'its GAMEDIR /roms/ports/oddkeys' ||
	bad "its GAMEDIR $(line sys 3), not /roms/ports/oddkeys"
[ "$(line sys 2)" = "$T/roms/ports/PortMaster" ] && ok '$controlfolder /roms/ports/PortMaster' ||
	bad "\$controlfolder $(line sys 2)"

echo "a port on the second card, roms/ports:"
card2
port "$T/card2/roms/ports"
run "$T/card2/roms/ports/Odd Keys.sh" roms
[ "$(line roms 1)" = "${T#/}/card2/roms" ] && ok '$directory the second card'"'"'s roms' ||
	bad "\$directory \"$(line roms 1)\", not the second card's roms"
[ "$(line roms 4)" = "$T/card2/roms/ports/oddkeys" ] && ok 'its GAMEDIR its own folder there, beside its script' ||
	bad "its GAMEDIR $(line roms 3) is not $T/card2/roms/ports/oddkeys"
[ "$(line roms 2)" = "$T/roms/ports/PortMaster" ] && ok '$controlfolder the system card'"'"'s PortMaster' ||
	bad "\$controlfolder $(line roms 2), not the system card's"

echo "a port on the second card, ROMS/Ports (ZyperOS's names), and ports at its top:"
card2
port "$T/card2/ROMS/Ports"
run "$T/card2/ROMS/Ports/Odd Keys.sh" ROMS
[ "$(line ROMS 1)" = "${T#/}/card2/ROMS" ] && ok '$directory the second card'"'"'s ROMS' ||
	bad "\$directory \"$(line ROMS 1)\", not the second card's ROMS"
card2
port "$T/card2/ports"
run "$T/card2/ports/Odd Keys.sh" top
[ "$(line top 1)" = "${T#/}/card2" ] && [ "$(line top 4)" = "$T/card2/ports/oddkeys" ] &&
	ok '$directory the card'"'"'s top, its GAMEDIR its own folder there' ||
	bad "\$directory \"$(line top 1)\", GAMEDIR $(line top 3), not the card's top"
[ "$(line top 2)" = "$T/roms/ports/PortMaster" ] && ok '$controlfolder the system card'"'"'s PortMaster' ||
	bad "\$controlfolder $(line top 2), not the system card's"

if [ "$fails" -ne 0 ]; then
	echo "check-pmcontrol: $fails failed"
	exit 1
fi
echo "ok pmcontrol: a port on the system card finds its folder in /roms/ports as it always did, one on the second card beside its script there, and PortMaster on the system card from either"
