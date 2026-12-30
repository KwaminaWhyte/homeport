#!/usr/bin/env bash
# libraries.sh <build folder> [folder with sdl.tar.gz, fluid.tar.gz and xz.tar.gz already downloaded]
# SDL3, FluidSynth and liblzma from source, for older versions of macOS than this Mac's Homebrew builds for.
# Builds them again when this script is not the one that built what is there: prefix/.built holds the checksum of that one.
set -euo pipefail
mkdir -p "$1"
cache=$(cd "$1" && pwd) prefix=$(cd "$1" && pwd)/prefix have=${2:-}
stamp=$(shasum -a 256 < "$0" | cut -d' ' -f1)
if [[ -f $prefix/.built && $(cat "$prefix/.built") == "$stamp" ]]; then exit 0; fi

fetch() {
    local file=$cache/$1
    if [[ ! -f $file && -n $have && -f $have/$1 ]]; then cp "$have/$1" "$file"; fi
    [[ -f $file ]] || curl -fL --retry 3 "$3" -o "$file"
    echo "$2  $file" | shasum -a 256 -c - || { echo "delete $file and try again" >&2; exit 1; }
}
fetch sdl.tar.gz 60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427 \
    https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz
fetch fluid.tar.gz ee31ce876b17ab2d0e65f8f53269e99994e9b0621bf870dfdd1d2da750a10f9f \
    https://github.com/FluidSynth/fluidsynth/archive/refs/tags/v2.6.4.tar.gz
fetch xz.tar.gz 7393bd41ebac79c9817547f27b599a55db5574978f5902453f5a9e6665fec789 \
    https://github.com/tukaani-project/xz/releases/download/v5.8.5/xz-5.8.5.tar.gz

# Nothing of an older build stays but the downloads. FluidSynth's build fetches gcem.zip, and takes one that is there if its checksum is right.
if [[ -f $cache/fluid/gcem.zip ]]; then mv "$cache/fluid/gcem.zip" "$cache/gcem.zip"; fi
rm -rf "$prefix"
export PKG_CONFIG_LIBDIR=$prefix/lib/pkgconfig
unset PKG_CONFIG_PATH
library() {
    local name=$1 source=$2
    shift 2
    rm -rf "${cache:?}/$name" "${cache:?}/$source"
    mkdir "$cache/$name"
    if [[ $name == fluid && -f $cache/gcem.zip ]]; then cp "$cache/gcem.zip" "$cache/fluid/"; fi
    tar xf "$cache/$name.tar.gz" -C "$cache"
    cmake -S "$cache/$source" -B "$cache/$name" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 \
        -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0 "-DCMAKE_PREFIX_PATH=$prefix" "-DCMAKE_IGNORE_PREFIX_PATH=/opt/homebrew;/usr/local" \
        "-DCMAKE_INSTALL_PREFIX=$prefix" -DCMAKE_INSTALL_LIBDIR=lib "-DCMAKE_C_FLAGS=-ffile-prefix-map=$cache/=" \
        "-DCMAKE_CXX_FLAGS=-ffile-prefix-map=$cache/=" "$@"
    nice cmake --build "$cache/$name" --target install
}
# SDL plays the audio. FluidSynth only turns MIDI into samples.
fluid_options=()
for option in alsa aufile coreaudio coremidi dbus framework jack ladspa libsndfile midishare native-dls network \
    openmp oss pipewire portaudio pulseaudio readline sdl3 signalsmith systemd; do
    fluid_options+=("-Denable-$option=OFF")
done
library xz xz-5.8.5 -DBUILD_SHARED_LIBS=OFF -DXZ_NLS=OFF -DXZ_DOC=OFF -DBUILD_TESTING=OFF
library sdl SDL3-3.4.22 -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TESTS=OFF -DSDL_TEST_LIBRARY=OFF
library fluid fluidsynth-2.6.4 "${fluid_options[@]}" -DDEFAULT_SOUNDFONT=default.sf2 # else a path of this Mac
echo "$stamp" > "$prefix/.built"
