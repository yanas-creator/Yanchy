#!/bin/sh
#echo "erasing flash..."
#pio run --target erase
#echo "flashing  device..."
#pio run --target upload -e esp32dev

#echo "erasing flash..."
# Utilisation directe du binaire esptool fourni par PlatformIO avec le bon argument
# pour eviter le "WARNING: Deprecated: Command 'erase_flash' is deprecated. Use 'erase-flash' instead."
#~/.platformio/packages/tool-esptool/esptool --port /dev/ttyACM0 erase-flash

echo "flashing device..."
pio run --target upload -e esp32dev
