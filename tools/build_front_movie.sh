#!/bin/sh
# SPDX-License-Identifier: LGPL-2.1-or-later
set -eu
script=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
out=${1:-build}
mkdir -p "$out"
out=$(CDPATH= cd -- "$out" && pwd)
version=7.1.5
archive=ffmpeg-$version.tar.xz
work="$out/ffmpeg-menu"
# Isolate Autoconf and object caches when the requested deployment target changes.
src="$work/source-${MACOSX_DEPLOYMENT_TARGET:-host}"
sha=de668509caf9e35e3cd162473441fdb29538c6d96ed080292b3cf9e6fc5d558f
mkdir -p "$work"
adapter="$script/front_movie_codec.c"
header_dir="$script/../src"
if [ -f "$script/front_movie_codec.h" ]; then header_dir="$script"; fi
if [ ! -f "$work/$archive" ]; then
    if [ -f "$script/$archive" ]; then
        cp "$script/$archive" "$work/$archive"
    elif [ -n "${OPENBF42_FFMPEG_SOURCE:-}" ]; then
        cp "$OPENBF42_FFMPEG_SOURCE" "$work/$archive"
    else
        curl -fL --retry 2 --proto '=https' "https://ffmpeg.org/releases/$archive" -o "$work/$archive.download"
        mv "$work/$archive.download" "$work/$archive"
    fi
fi
printf '%s  %s\n' "$sha" "$work/$archive" | shasum -a 256 --check --status
if [ ! -e "$src/.configured-$sha" ]; then
    mkdir -p "$src"
    tar -xf "$work/$archive" -C "$src" --strip-components=1
    (cd "$src" && ./configure --disable-everything --disable-autodetect --disable-programs \
        --disable-doc --disable-network --disable-avformat --disable-avfilter --disable-avdevice \
        --disable-swresample --disable-swscale --disable-debug --disable-iconv --disable-securetransport \
        --disable-audiotoolbox --disable-videotoolbox --disable-bzlib --disable-zlib --disable-lzma \
        --enable-decoder=bink --enable-small --arch=aarch64) > "$work/configure.log"
    touch "$src/.configured-$sha"
fi
make -C "$src" -j"${OPENBF42_BUILD_JOBS:-4}" libavcodec/libavcodec.a libavutil/libavutil.a > "$work/compile.log"
clang -arch arm64 -Os -dynamiclib -Wl,-dead_strip -Wl,-exported_symbol,'_bfmovie_*' \
    -Wl,-install_name,@rpath/libOpenBF42Movie.dylib -I"$src" -I"$header_dir" \
    "$adapter" "$src/libavcodec/libavcodec.a" "$src/libavutil/libavutil.a" \
    -framework CoreFoundation -framework CoreVideo -framework CoreMedia -o "$out/libOpenBF42Movie.dylib"
