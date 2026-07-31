#!/usr/bin/env sh
# Compile meeting-sign.yaml against every board profile in esphome/boards/.
#
# `esphome config` checks the YAML schema only — errors inside a `lambda:`
# block are C++ and pass validation, surfacing when someone flashes a device.
# Profiles are discovered from the directory, so adding one needs no edit here.
set -eu

cd "$(dirname "$0")/.."

status=0
for profile in esphome/boards/*.yaml; do
    base=$(basename "$profile")
    # Unique per profile so each board gets its own build directory instead of
    # thrashing the previous one's PlatformIO cache.
    slug=$(basename "$base" .yaml | tr -cd 'a-z0-9' | cut -c1-20)
    out="esphome/.build-$slug.yaml"

    sed -e "s|board: !include boards/.*|board: !include boards/$base|" \
        -e "s|^  name: .*|  name: dp-$slug|" \
        esphome/meeting-sign.yaml >"$out"

    echo "=== compiling $base"
    if esphome compile "$out"; then
        echo "=== OK $base"
    else
        echo "=== FAILED $base" >&2
        status=1
    fi
    rm -f "$out"
done

exit $status
