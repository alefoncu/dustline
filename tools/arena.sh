#!/bin/bash
# uso: tools/arena.sh <modelo> <superficie> [extra...]   -> líneas "AT" del log (banco de pruebas de física, ver DustlineArena.cpp)
MODEL="$1"; SURF="$2"; shift 2
pkill -9 -f UnrealTraceServer 2>/dev/null
LOG=/Volumes/SSD/UE-Cache/arena_${MODEL}_${SURF}.log
env "UE-LocalDataCachePath=/Volumes/SSD/UE-Cache/DDC" /Volumes/SSD/UnrealEngine/UE_5.8/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor /Volumes/SSD/Dustline-UE/Dustline.uproject /Game/Maps/Dustline_World -game -nullrhi -nosound -nosplash -NoVerifyGC "-dmodel=$MODEL" -stock "-arena=$SURF" -abslog "$@" -log=arena_run.log > $LOG 2>&1
grep -h "AT \|PTBLOCK" $HOME/Library/Logs/Dustline/arena_run.log | tail -80
