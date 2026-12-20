#!/bin/sh
# Builds dist/airhead.zip: .airhead/q2-airhead (MIPS32r2 for the Q2, static, no libraries),
# its q2app, icons, sounds and licence. Needs python3 + Pillow (assets), ffmpeg (sounds), clang, ld.lld and zip.
set -e
cd "$(dirname "$0")"
python3 -I tools/recolour.py "$PWD"
python3 -I tools/gen_assets.py "$PWD"
python3 -I tools/speaker.py "$PWD"
python3 -I tools/sounds.py "$PWD"
mkdir -p build dist/.airhead
clang --target=mipsel-linux-gnu -march=mips32r2 -mabi=32 -mfp64 -mnan=2008 -mabs=2008 \
    -mno-abicalls -fno-pic -G0 -ffreestanding -fno-builtin -fno-stack-protector \
    -fno-unwind-tables -fno-asynchronous-unwind-tables -fno-math-errno -O2 -Wall -Wextra -Werror \
    -c src/game.c -o build/game.o
clang --target=mipsel-linux-gnu -march=mips32r2 -mabi=32 -mfp64 -mnan=2008 -mabs=2008 \
    -mno-abicalls -fno-pic -G0 -ffreestanding -fno-builtin -fno-stack-protector \
    -fno-unwind-tables -fno-asynchronous-unwind-tables -fno-math-errno -O2 -Wall -Wextra -Werror \
    -c src/q2.c -o build/q2.o
ld.lld -m elf32ltsmip -static -e __start --gc-sections -s -z noexecstack build/q2.o build/game.o -o dist/.airhead/q2-airhead
tr -d '\r' < q2app > dist/.airhead/q2app
cp build/icon.png build/icon-40.png build/pane.png dist/.airhead/
cp build/sounds.dat dist/.airhead/
cp LICENSE dist/.airhead/LICENSE.txt
cp README.md dist/.airhead/README.txt
rm -f dist/airhead.zip
(cd dist && zip -qr airhead.zip .airhead/q2-airhead .airhead/q2app .airhead/icon.png .airhead/icon-40.png .airhead/pane.png .airhead/sounds.dat .airhead/LICENSE.txt .airhead/README.txt)
echo dist/airhead.zip
