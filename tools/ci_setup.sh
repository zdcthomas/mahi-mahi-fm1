#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# What build.sh needs, for CI or a fresh Linux machine: JieLi's toolchain and the three AC79 SDK files that go into a
# package. Both are pinned by SHA-256, so a build does not change because a server does.
#   tools/ci_setup.sh        -> ~/.jieli/toolchain and ~/fw-AC79_AIoT_SDK (build.sh's defaults)
set -e
TC_VER=20260730.1
TC_URL="https://jl-update.oss-cn-shenzhen.aliyuncs.com/jieli-linux-toolchains-$TC_VER.tar.xz"
TC_SHA=a1545cddbc451a06bac43eb5cd96d831470c42a97c5c0b1f98879a20fc7647bd
SDK_GITEE=https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK/raw/AC79NN_SDK_V1.2.1_2023-12-13/cpu/wl82/tools
SDK_MIRROR=https://raw.githubusercontent.com/amitv87/fw-AC79_AIoT_SDK/ffbb2a8d925682ba6880d643a83a63ee0691ec09/cpu/wl82/tools

get() {     # sha256 file url...: the first url that gives exactly this file
    sha=$1; out=$2; shift 2
    if [ -f "$out" ] && echo "$sha  $out" | sha256sum -c - >/dev/null 2>&1; then echo "have $out"; return 0; fi
    mkdir -p "$(dirname "$out")"
    for url in "$@"; do
        if curl -fsSL --retry 3 --connect-timeout 20 -o "$out.part" "$url" && echo "$sha  $out.part" | sha256sum -c - >/dev/null 2>&1; then
            mv "$out.part" "$out"; echo "got  $out"; return 0
        fi
        echo "not from $url"
    done
    rm -f "$out.part"; echo "ci_setup.sh: no source gave $out with the right SHA-256" >&2; return 1
}

SDK="$HOME/fw-AC79_AIoT_SDK/cpu/wl82/tools"
sdk() { get "$1" "$SDK/$2" "$SDK_MIRROR/$2" "$SDK_GITEE/$2"; }
sdk 4e3b4c220dc96641cb5a723f41e68ce41d5261ae9434bb33fbd7f2c59976ded4 uboot.boot
sdk 276579954f076886a6a7694f65dc71c034a63a2c204b76749065c0ac7b010d1b cfg_tool.bin
sdk 41167491bffed4651750719c973d2758adeb9021a5670d02d6a53c85ed80ea7d cfg/eq_cfg_hw.bin

J="$HOME/.jieli"
if [ ! -x "$J/toolchain-$TC_VER/pi32v2/bin/clang" ]; then
    get "$TC_SHA" "$J/toolchain-$TC_VER.tar.xz" "$TC_URL"
    mkdir -p "$J/toolchain-$TC_VER"
    tar -xJf "$J/toolchain-$TC_VER.tar.xz" -C "$J/toolchain-$TC_VER" --strip-components=1
    rm -f "$J/toolchain-$TC_VER.tar.xz"
fi
ln -sfn "toolchain-$TC_VER" "$J/toolchain"
"$J/toolchain/pi32v2/bin/clang" --version | head -1
