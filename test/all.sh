#!/bin/bash
# Every act and scene, eight at a time, then one contact sheet.
cd "$(dirname "$0")/.." && rm -f build/shot*.png build/sheet*.png
names="${*:-type cascade orbit equaliser bounce office popups alchemy bars scope tunnel maze pipes flying bliss plasma melt rotozoom rain tiles logo bsod night dropper guestlist countdown}"
echo $names | tr ' ' '\n' | xargs -P8 -I{} docker run --rm -e SECS -v "$PWD:/w" xp-party-wine /w/test/run.sh {} 2>&1
ls build/shot-*.png | wc -l
