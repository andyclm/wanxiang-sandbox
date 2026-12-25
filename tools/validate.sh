#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."

host_tests() (
    tmp="$(mktemp -d "${TMPDIR:-/tmp}/atlas-tests.XXXXXXXX")"
    trap 'rm -rf -- "$tmp"' EXIT
    python3 tools/tide_font.py
    common=(main/tide_{model,land,civ,life,era,wild}.c)
    flags=(-std=c11 -O2 -Wall -Wextra -Werror -Imain)
    local suite
    for suite in model life era wild game; do
        sources=("${common[@]}")
        if [[ "$suite" == game ]]; then
            sources+=(main/tide_{game,art,font}.c)
        fi
        "${CC:-cc}" "${flags[@]}" "tests/test_tide_$suite.c" "${sources[@]}" -o "$tmp/$suite"
        "$tmp/$suite"
    done
    echo "Host tests: PASS"
)

firmware() (
    command -v idf.py >/dev/null || { echo "Activate ESP-IDF 5.5.3 first." >&2; exit 1; }
    local out="$PWD/build"
    mkdir -p "$out"
    SDKCONFIG_DEFAULTS="$PWD/sdkconfig.defaults" idf.py -B "$out" -D "SDKCONFIG=$out/sdkconfig" build
    idf.py -B "$out" merge-bin -o "$out/FoloToy-AI-Passport-full.bin"
    python3 tools/verify_firmware.py "$out"
    PYTHONDONTWRITEBYTECODE=1 python3 tools/archive_firmware.py create "$out" --archive-root "$out/firmware"
    echo "Firmware build: PASS"
)

case "${1:---all}" in
    --all) host_tests; firmware ;;
    --static) host_tests ;;
    --firmware) firmware ;;
    *) echo "Usage: $0 [--all|--static|--firmware]" >&2; exit 2 ;;
esac
