#!/usr/bin/env bash
set -e

if [ -d _build ]; then
  cmake --build _build --target uninstall || true
fi

rm -rf _build
cmake -S . -B _build
cmake --build _build -j
cmake --install _build