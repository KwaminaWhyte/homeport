#!/usr/bin/env bash
# MIT. Fetched, never committed here.
set -euo pipefail
cd "$(dirname "$0")"
git clone -q https://github.com/adamajammary/simple-soccer-game upstream
git -C upstream checkout -q 40a698ee5bb348229bf8cf9cc3793330c7fa6834
