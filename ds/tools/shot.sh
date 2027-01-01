# name defines steps...: builds in its own folder and runs it
n=$1; d=$2; shift 2; rm -rf /tmp/w$n; mkdir -p /tmp/w$n /tmp/s; cd "$(dirname "$(readlink -f "$0")")/.."; cp -r Makefile source data tools nitro /tmp/w$n; cd /tmp/w$n; make DEFINES="$d" 2>&1 | grep -iE ' error|undefined'
export SDL_AUDIODRIVER=dummy SDL_VIDEODRIVER=dummy; [ -n "$KEEP" ] && export CARD=/tmp/card_$n.img && cp /tmp/card.img $CARD
timeout 100 ${PY:-python3} tools/try.py StreetRacer64Pocket.nds /tmp/s/$n- "$@" 2>&1 | grep -iE 'error|Traceback'
