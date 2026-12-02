#!/usr/bin/env bash
set -e

cmake -S . -B build
cmake --build build -j"$(nproc)"

./build/nervous_server 5000 20 20
./build/nervous_game
