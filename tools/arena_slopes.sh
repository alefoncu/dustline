#!/bin/bash
OUT=/Volumes/SSD/UE-Cache/slopes.txt; : > $OUT
run() { echo "### $*" >> $OUT; /Volumes/SSD/Dustline-UE/tools/arena.sh "$@" 2>&1 | grep -v "AT climb t=\|AT drift ts=.*\.[0-9][1-9] \|AT brake t=" | cut -c40-250 >> $OUT; }
run 0 Tierra -atest=drift
run 0 Nieve -atest=drift -asnow=0.1
run 0 Tierra -atest=climb -aslope=25
run 0 Tierra -atest=climb -aslope=35
run 0 Grava -atest=climb -aslope=30
run 0 Nieve -atest=climb -aslope=15 -asnow=0.1
run 0 Barro -atest=climb -aslope=12
run 0 Tierra -atest=descend -aslope=-25
run 0 Nieve -atest=descend -aslope=-15 -asnow=0.1
echo FIN >> $OUT
