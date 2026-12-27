#!/usr/bin/env bash
# MIT licence. One game of a collection, so only its folder is fetched.
set -euo pipefail
cd "$(dirname "$0")"
git clone -q --no-checkout --filter=blob:none https://github.com/lowlevel86/3D-Game-Programming upstream
git -C upstream sparse-checkout set 3DSpaceInvaders
git -C upstream checkout -q 4605fbdcb6cd52aeab4e41b497a3abf0e52d5a33
