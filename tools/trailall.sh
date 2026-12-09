#!/bin/bash
# piloto automático por todas las pistas (una a una): tools/trailall.sh [KMH]  -> /Volumes/SSD/UE-Cache/trailall.log
KMH=${1:-25}
: > /Volumes/SSD/UE-Cache/trailall.log
for N in 1 2 3 4 5 6 7 8 9 10 11; do
  pkill -9 -f UnrealTraceServer 2>/dev/null
  timeout 420 env "UE-LocalDataCachePath=/Volumes/SSD/UE-Cache/DDC" /Volumes/SSD/UnrealEngine/UE_5.8/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor /Volumes/SSD/Dustline-UE/Dustline.uproject /Game/Maps/Dustline_World -game -nullrhi -nosound -nosplash -NoVerifyGC -stock -nomenu -trailtest=$KMH -dtrail=$N -log=ta_$N.log > /dev/null 2>&1
  echo "== pista $N" >> /Volumes/SSD/UE-Cache/trailall.log
  grep -h "TT FIN\|TT atasc\|TT FALLO\|TT vuelco\|TT t=" $HOME/Library/Logs/Dustline/ta_$N.log | tail -2 | cut -c30-260 >> /Volumes/SSD/UE-Cache/trailall.log
done
echo FIN >> /Volumes/SSD/UE-Cache/trailall.log
