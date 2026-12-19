# Sources and third-party notices

Tapofon code is MIT. Dependencies keep their respective licences.

- Board facts are from [Elecrow software V1.0 at 15e8293](https://github.com/Elecrow-RD/CrowPanel-1.46inch-HMI-ESP32-Rotary-Display/tree/15e82932c6cdde86bcf4f4de24794c906158b353/example/V1.0/Arduino/Examples/Lesson03-Rotate). Only the pin map, electrical settings and controller selection are used. The lessons and factory binary are excluded.
- [LovyanGFX 1.2.7 in the same revision](https://github.com/Elecrow-RD/CrowPanel-1.46inch-HMI-ESP32-Rotary-Display/tree/15e82932c6cdde86bcf4f4de24794c906158b353/example/V1.0/Arduino/RotaryScreen_1_46_Code_Core3_LVGL9/libraries/LovyanGFX) supplies the ST77961 driver and fonts. Its license.txt includes FreeBSD, BSD and MIT notices. The build copies these and the [ArduinoJson 7.4.2](https://github.com/bblanchon/ArduinoJson/tree/v7.4.2) MIT notice alongside the image.
- [Arduino-ESP32 3.3.2](https://github.com/espressif/arduino-esp32/tree/3.3.2) is LGPL-2.1. The linked SDK and components retain their own terms. See the upstream sources, licence notices and the build recipe in scripts/build. Keep dependency notices when distributing builds.
