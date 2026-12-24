#!/bin/bash
# Shared queue for all working copies on this computer, so that several agents do not choke the machine or the player's game.
#   bash /d/Overprint/Scripts/kolejka.sh <build|test|gpu|cisza> <command...>
# build  one compile / cook / asset script at a time (all cores)
# test   one game without graphics (-nullrhi) at a time
# gpu    one game with graphics at a time; waits until the player closes the game
# cisza  measurements (FPS, network): takes all three, so nothing else of ours runs; waits for the player too
# PILNE=1 before the command (work for the next release): the others let it go first.
# Everything runs at low priority except "cisza". The command's exit code is passed on. Run long ones in the background.
Q=/d/Overprint/Saved/kolejka; mkdir -p "$Q"
KIND=$1; shift
case $KIND in build|test|gpu) NEED="$KIND";; cisza) NEED="build gpu test";; *) echo "kolejka: nieznany rodzaj '$KIND'"; exit 2;; esac
[ $# -gt 0 ] || { echo "kolejka: brak polecenia"; exit 2; }
HELD=""
release() { for k in $HELD; do rm -f "$Q/$k.lock/pid" "$Q/$k.lock/info"; rmdir "$Q/$k.lock" 2>/dev/null; done; HELD=""; }
trap 'release; rm -f "$Q/pilne.$$"' EXIT
trap 'exit 130' INT TERM HUP

player_busy() {   # the player's own game: Manor Lords, or Overprint started from Dist\Windows
	[ "$(powershell -NoProfile -Command "@(Get-Process ManorLords-Win64-Shipping,Overprint -ErrorAction SilentlyContinue | Where-Object { \$_.ProcessName -like 'ManorLords*' -or \$_.Path -like '*\\Dist\\Windows\\*' }).Count" 2>/dev/null | tr -d '\r')" != "0" ]
}
take() {   # one lock; a lock whose owner is gone is removed
	local d="$Q/$1.lock" said=0 p
	while ! mkdir "$d" 2>/dev/null; do
		p=$(cat "$d/pid" 2>/dev/null)
		if [ -n "$p" ] && ! kill -0 "$p" 2>/dev/null; then
			# only one waiter may clear it: the rename succeeds once
			mv "$d" "$d.stare.$$" 2>/dev/null && { rm -f "$d.stare.$$/pid" "$d.stare.$$/info"; rmdir "$d.stare.$$"; }
			continue
		fi
		[ $said = 0 ] && { echo "kolejka: czekam na $1, trwa: $(cat "$d/info" 2>/dev/null)"; said=1; }
		sleep 3
	done
	echo $$ > "$d/pid"; echo "$(date +%H:%M:%S) $PWD: $CMD" > "$d/info"; HELD="$HELD $1"
}
CMD="$*"
urgent_waits() {   # someone urgent wants the same kind (markers of dead owners are ignored and removed)
	local f p; for f in "$Q"/pilne.*; do [ -e "$f" ] || continue; p=${f##*.}
		if ! kill -0 "$p" 2>/dev/null; then rm -f "$f"; continue; fi
		for k in $(cat "$f" 2>/dev/null); do case " $NEED " in *" $k "*) return 0;; esac; done; done; return 1
}
while :; do
	if [ -z "$PILNE" ] && urgent_waits; then [ -z "$U" ] && { echo "kolejka: przepuszczam pilne"; U=1; }; sleep 5; continue; fi
	[ -n "$PILNE" ] && echo "$NEED" > "$Q/pilne.$$"
	for k in $NEED; do take $k; done
	case $KIND in gpu|cisza) if player_busy; then
		[ -z "$W" ] && { echo "kolejka: gracz gra, czekam"; W=1; }
		release; rm -f "$Q/pilne.$$"; sleep 20; continue; fi;; esac
	break
done
echo "kolejka: start $KIND $(date +%H:%M:%S)"
if [ $KIND = cisza ]; then "$@"; else nice -n 15 "$@"; fi
R=$?
echo "kolejka: koniec $KIND $(date +%H:%M:%S), kod $R"
exit $R
