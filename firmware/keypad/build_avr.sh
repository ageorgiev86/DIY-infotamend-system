#!/bin/sh
# Builds keypad.ino without the Arduino IDE, into OUTPUT_DIR/keypad.hex and .elf:
#   atmega32u4  (default) 3.3 V / 8 MHz, e.g. Pro Micro 3.3 V
#   atmega328p  5 V / 16 MHz with the Arduino Uno bootloader
# Needs: gcc-avr avr-libc arduino-core-avr  (apt)
# In the Arduino IDE instead: board "SparkFun Pro Micro, 3.3 V 8 MHz" (or
# "Arduino Uno" for the 328P), open keypad.ino, Upload.
# Usage: build_avr.sh OUTPUT_DIR [MCU]
set -eu
OUT=${1:?usage: build_avr.sh OUTPUT_DIR [atmega32u4|atmega328p]}
MCU=${2:-atmega32u4}
HERE=$(cd "$(dirname "$0")" && pwd)
CORE=${ARDUINO_AVR:-/usr/share/arduino/hardware/arduino/avr}
[ -d "$CORE/cores/arduino" ] || { echo "Arduino AVR core not found in $CORE (apt install arduino-core-avr)"; exit 1; }
mkdir -p "$OUT/core"
case "$MCU" in
    atmega32u4) BOARD="-DF_CPU=8000000L -DARDUINO_AVR_LEONARDO -DUSB_VID=0x1B4F -DUSB_PID=0x9203
                       -DUSB_PRODUCT=\"RT3keypad\" -DUSB_MANUFACTURER=\"DIY\" -I$CORE/variants/leonardo" ;;
    atmega328p) BOARD="-DF_CPU=16000000L -DARDUINO_AVR_UNO -I$CORE/variants/standard" ;;
    *) echo "unknown MCU $MCU"; exit 1 ;;
esac
FLAGS="-mmcu=$MCU $BOARD -DARDUINO=10806 -DARDUINO_ARCH_AVR
       -I$CORE/cores/arduino -Os -ffunction-sections -fdata-sections"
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
avr-gcc -mmcu="$MCU" -Os -Wl,--gc-sections -o "$OUT/keypad.elf" "$OUT/keypad.o" "$OUT"/core/*.o -lm
avr-objcopy -O ihex -R .eeprom "$OUT/keypad.elf" "$OUT/keypad.hex"
avr-size -C --mcu="$MCU" "$OUT/keypad.elf" | grep -E "Program|Data"
echo "$OUT/keypad.hex"
