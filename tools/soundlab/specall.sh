#!/bin/bash
# espectrogramas de out/*.wav en $1 (PNG)
cd "$(dirname "$0")"; mkdir -p "$1"
for f in out/*.wav; do n=$(basename $f .wav); ./spec $f "$1/$n.ppm" && sips -s format png "$1/$n.ppm" --out "$1/$n.png" >/dev/null && rm "$1/$n.ppm"; done
