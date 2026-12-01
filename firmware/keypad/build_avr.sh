#!/bin/sh
# Builds keypad.ino for an ATmega328P with the Arduino Uno bootloader
# (5 V, 16 MHz) without the Arduino IDE, into OUTPUT_DIR/keypad.hex and .elf.
# Needs: gcc-avr avr-libc arduino-core-avr  (apt)
# The Arduino IDE does the same: board "Arduino Uno", open keypad.ino, Upload.
# Usage: build_avr.sh OUTPUT_DIR
set -eu
OUT=${1:?usage: build_avr.sh OUTPUT_DIR}
HERE=$(cd "$(dirname "$0")" && pwd)
CORE=${ARDUINO_AVR:-/usr/share/arduino/hardware/arduino/avr}
[ -d "$CORE/cores/arduino" ] || { echo "Arduino AVR core not found in $CORE (apt install arduino-core-avr)"; exit 1; }
mkdir -p "$OUT/core"
FLAGS="-mmcu=atmega328p -DF_CPU=16000000L -DARDUINO=10806 -DARDUINO_AVR_UNO -DARDUINO_ARCH_AVR
       -I$CORE/cores/arduino -I$CORE/variants/standard -Os -ffunction-sections -fdata-sections"
CXXFLAGS="-std=gnu++11 -fno-exceptions -fno-threadsafe-statics"

for f in "$CORE"/cores/arduino/*.c; do
    # shellcheck disable=SC2086
    avr-gcc $FLAGS -w -c "$f" -o "$OUT/core/$(basename "$f").o"
done
for f in "$CORE"/cores/arduino/*.cpp; do
    # shellcheck disable=SC2086
    avr-g++ $FLAGS $CXXFLAGS -w -c "$f" -o "$OUT/core/$(basename "$f").o"
done
{ echo '#include <Arduino.h>'; cat "$HERE/keypad.ino"; } > "$OUT/keypad.cpp"
# shellcheck disable=SC2086
avr-g++ $FLAGS $CXXFLAGS -Wall -Wextra -Werror -I"$HERE" -c "$OUT/keypad.cpp" -o "$OUT/keypad.o"
avr-gcc -mmcu=atmega328p -Os -Wl,--gc-sections -o "$OUT/keypad.elf" "$OUT/keypad.o" "$OUT"/core/*.o -lm
avr-objcopy -O ihex -R .eeprom "$OUT/keypad.elf" "$OUT/keypad.hex"
avr-size -C --mcu=atmega328p "$OUT/keypad.elf" | grep -E "Program|Data"
echo "$OUT/keypad.hex"
