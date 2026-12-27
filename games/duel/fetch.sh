#!/usr/bin/env bash
# MIT licence. The repository also holds built Windows programs in folders; only the files beside the source are fetched.
set -euo pipefail
cd "$(dirname "$0")"
git clone -q --no-checkout --filter=blob:none https://github.com/ERScara/Duel upstream
git -C upstream sparse-checkout init --cone
git -C upstream checkout -q 354b5acbc937af85ba8db731df78ec7f104680b2
