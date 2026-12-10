#!/bin/bash
# prueba cada obstáculo de pista a 8 km/h: tools/obstest.sh [N ...]  (sin args: 0..77) -> /Volumes/SSD/UE-Cache/obstest.log
LIST=${@:-$(seq 0 77)}
: > /Volumes/SSD/UE-Cache/obstest.log
for N in $LIST; do
  timeout 200 /Applications/Dustline.app/Contents/MacOS/Dustline -dmodel=1 -stock -dobs=$N -obstest -keepspawn -nomenu -windowed -ResX=640 -ResY=360 -nosound > /dev/null 2>&1
  grep -h "OBS $N tipo\|OBS $N: no existe" ~/Library/Logs/Dustline/Dustline.log | tail -1 | cut -c30-200 >> /Volumes/SSD/UE-Cache/obstest.log || echo "OBS $N sin resultado" >> /Volumes/SSD/UE-Cache/obstest.log
done
echo FINTODO >> /Volumes/SSD/UE-Cache/obstest.log
