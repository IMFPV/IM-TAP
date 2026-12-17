#!/system/bin/sh
# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (C) 2026 IMFPV - Ivan Molè
# Part of IM-TAP: https://github.com/IMFPV/IM-TAP (see LICENSE).
# IM-TAP drone tap: dji_media_server with mod_drone_tap.so preloaded (RAM only).
LIB=/vendor/odji/imtap/mod_drone_tap.so
PIDF=/data/local/tmp/drone_tap.pid
LOG=/data/local/tmp/drone_tap.log
CTXF=/data/local/tmp/drone_tap.ctx
ENVF=/data/local/tmp/drone_tap.env
BIN=/system/bin/dji_media_server

ours() {
    [ -f $PIDF ] || return 1
    P=$(cat $PIDF)
    [ -n "$P" ] && kill -0 $P 2>/dev/null && grep -q -F mod_drone_tap.so /proc/$P/maps 2>/dev/null
}

case "$1" in
supervise)
    trap '' HUP
    CTX=$(cat $CTXF 2>/dev/null)
    [ -n "$CTX" ] || CTX=u:r:dji_services:s0
    ENVV=$(cat $ENVF 2>/dev/null)
    [ -n "$ENVV" ] || ENVV="PATH=/sbin:/system/sbin:/system/bin:/system/xbin ANDROID_ROOT=/system ANDROID_DATA=/data"
    CUR=$(cat /proc/self/attr/current 2>/dev/null)
    if [ "$CUR" = "$CTX" ]; then
        # already in the target context (boot/watchdog): no runcon needed
        env -i $ENVV /system/bin/env LD_PRELOAD=$LIB $BIN </dev/null >/dev/null 2>&1 &
    else
        env -i $ENVV /system/bin/runcon $CTX /system/bin/env LD_PRELOAD=$LIB $BIN </dev/null >/dev/null 2>&1 &
    fi
    P=$!
    echo $P > $PIDF
    echo "$(date '+%T') media server $P started with the tap" >> $LOG
    wait $P
    echo "$(date '+%T') media server $P exited ($?): stock service back" >> $LOG
    rm -f $PIDF
    setprop dji.media_server 1
    ;;
start)
    if ours; then echo "RUNNING $(cat $PIDF)"; exit 0; fi
    [ -f $LIB ] || { echo NOLIB; exit 1; }
    SP=$(pidof dji_media_server)
    if [ -n "$SP" ]; then
        tr -d '\000' < /proc/$SP/attr/current > $CTXF
        tr '\000' '\n' < /proc/$SP/environ > $ENVF
    fi
    setprop dji.media_server 0
    i=0
    while pidof dji_media_server >/dev/null; do
        i=$((i + 1))
        if [ $i -gt 50 ]; then setprop dji.media_server 1; echo STOP_TIMEOUT; exit 1; fi
        sleep 0.2
    done
    trap '' HUP
    setsid sh $0 supervise </dev/null >/dev/null 2>&1 &
    sleep 2
    if ours; then echo "RUNNING $(cat $PIDF)"; exit 0; fi
    echo FAILED
    exit 1
    ;;
stop)
    if ours; then
        P=$(cat $PIDF)
        kill $P
        i=0
        while kill -0 $P 2>/dev/null; do
            i=$((i + 1))
            [ $i -gt 25 ] && kill -9 $P
            sleep 0.2
        done
    fi
    [ "$(getprop dji.media_server)" = 1 ] || setprop dji.media_server 1
    echo STOCK
    ;;
*)
    echo "usage: $0 start|stop"
    exit 2
    ;;
esac
