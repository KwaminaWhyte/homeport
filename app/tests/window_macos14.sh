#!/usr/bin/env bash
# window_macos14.sh: Homeport's window must compile for macOS 14. The app itself is built for a newer one, whose compiler would
# not say when something newer is used without a stand-in in app/window/Older.swift. It needs no built app.
set -euo pipefail
cd "$(dirname "$0")/../window"
swiftc -typecheck -parse-as-library -target arm64-apple-macos14.0 ./*.swift || { echo 'FAILED  the window does not compile for macOS 14'; exit 1; }
echo 'ok      the window compiles for macOS 14'
