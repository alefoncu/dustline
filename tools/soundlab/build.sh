#!/bin/bash
# Compila el laboratorio de sonido y renderiza las escenas a out/*.wav
set -e
cd "$(dirname "$0")"
mkdir -p out
clang++ -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -o soundlab soundlab.cpp ../../Source/Dustline/DustlineSoundGen.cpp
./soundlab
