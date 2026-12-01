#!/bin/bash
# matriz de pruebas de física -> /Volumes/SSD/UE-Cache/matrix.txt
OUT=/Volumes/SSD/UE-Cache/matrix.txt; : > $OUT
run() { echo "### $*" >> $OUT; /Volumes/SSD/Dustline-UE/tools/arena.sh "$@" 2>&1 | grep -v "AT drift ts\|AT climb t=\|AT descend t=\|AT brake t=" | cut -c40-250 >> $OUT; }
for S in Tierra Hierba Grava Barro Nieve Hielo; do run 0 $S -atest=accel,brake,brakenoabs,pad; done
run 0 Tierra -atest=drift
run 0 Nieve -atest=drift -asnow=0.1
