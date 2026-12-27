#!/usr/bin/env bash
# Writes the edits in upstream/ back to patches/, one file for each reason. NOTES.md explains them.
set -euo pipefail
cd "$(dirname "$0")/../upstream"
patch() { local name=$1; shift; git diff -- "$@" > "../patches/$name.patch"; }
patch 0001-hittest-pragma src/_Utility/HitTest.cpp
patch 0002-pointer-compared-with-zero src/engine/surface.cpp src/engine/VRAMManager.cpp src/WinTrek/teamscreen.cpp
patch 0003-temporary-to-plain-reference src/ui/ui_types.h src/ui/items.hpp src/ui/UiEngine.cpp src/ui/ns_image.hpp
patch 0004-text-conversions src/WinTrek/WinTrek.cpp src/WinTrek/loadout.cpp src/WinTrek/leaderboardscreen.cpp
patch 0005-declarations src/WinTrek/radarimage.h src/WinTrek/console.cpp
patch 0006-pointers-of-eight-bytes src/engine/mdl.cpp src/engine/mdl.h src/Inc/quickchat.h src/Igc src/clintlib/clintlib.h \
    src/training/trainingmission.cpp src/engine/DeviceModesDX9.cpp
