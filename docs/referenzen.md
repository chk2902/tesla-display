# Referenzen für Displays und CAN-Gateway

Alles, was eine KI oder ein Mensch braucht, um die Boards selbst zu programmieren: Datenblätter, Schaltpläne, Treiber und Signalquellen. Was davon in diesem Projekt schon ausgewertet ist, steht in [hardware.md](hardware.md), [can-zugang.md](can-zugang.md) und [can-signale.md](can-signale.md); dort zuerst nachsehen.

## Display: Waveshare ESP32-S3-Touch-AMOLED-2.16

| Was | Wo |
|---|---|
| Board-Seite mit Anleitung | https://docs.waveshare.com/ESP32-S3-Touch-AMOLED-2.16 |
| Schaltplan | https://files.waveshare.com/wiki/ESP32-S3-Touch-AMOLED-2.16/ESP32-S3-Touch-AMOLED-2.16-Schematic.pdf |
| Beispiele (ESP-IDF und Arduino) | https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.16, Vorbild ist `examples/esp-idf/02_lvgl_demo_v9` |
| Board-Paket (Display, Touch, Helligkeit), hier benutzt | https://components.espressif.com/components/waveshare/esp32_s3_touch_amoled_2_16 |
| Display-Treiber CO5300 | https://components.espressif.com/components/espressif/esp_lcd_co5300 |
| LVGL-Anbindung | https://components.espressif.com/components/espressif/esp_lvgl_adapter |
| LVGL 9 (Oberfläche) | https://docs.lvgl.io/9.5/, Übersicht für KIs: https://docs.lvgl.io/llms.txt |
| Lagesensor und Temperaturfühler QMI8658 | https://files.waveshare.com/wiki/common/QMI8658C.pdf, Komponente https://components.espressif.com/components/waveshare/qmi8658 |
| Schriften für LVGL erzeugen | https://github.com/lvgl/lv_font_conv |

Im Projekt: `firmware/main/ui.c` (alle Seiten), `firmware/main/idf_component.yml` (Komponenten), `firmware/dependencies.lock` (genaue Versionen).

## CAN-Gateway: LilyGO T-2CAN-FD

| Was | Wo |
|---|---|
| Board-Seite mit Pinbelegung | https://wiki.lilygo.cc/products/industrial-series/t-2can-fd/ |
| Repo des Herstellers | https://github.com/Xinyuan-LilyGO/T-2Can |
| Schaltplan | https://github.com/Xinyuan-LilyGO/T-2Can/blob/main/project/T-2Can-Fd_V1.0.pdf |
| Pins | https://github.com/Xinyuan-LilyGO/T-2Can/blob/main/libraries/private_library/pin_config.h |
| Datenblatt MCP2518FD (CAN A, über SPI) | https://github.com/Xinyuan-LilyGO/T-2Can/blob/main/docs/MCP2518FDT-E-SL.pdf |
| TWAI im ESP32-S3 (CAN B) | https://docs.espressif.com/projects/esp-idf/en/v5.5.3/esp32s3/api-reference/peripherals/twai.html |

Im Projekt: `can-gateway/main/can_twai.c` und `mcp2518fd.c`, beide nur im Listen-only-Modus.

**Achtung:** Die Beispiele und die Werks-Firmware des Herstellers senden auf den CAN-Bus. Sie sind nur zum Nachschlagen gut und gehören nicht ans Auto.

## ESP32-S3 und ESP-IDF v5.5.3

| Was | Wo |
|---|---|
| Einrichten | https://docs.espressif.com/projects/esp-idf/en/v5.5.3/esp32s3/get-started/index.html |
| Komponenten-Verwaltung | https://docs.espressif.com/projects/esp-idf/en/v5.5.3/esp32s3/api-guides/tools/idf-component-manager.html |
| ESP-NOW (Funk zwischen Gateway und Displays) | https://docs.espressif.com/projects/esp-idf/en/v5.5.3/esp32s3/api-reference/network/esp_now.html |
| Update (OTA) und Rückfall auf die alte Firmware | https://docs.espressif.com/projects/esp-idf/en/v5.5.3/esp32s3/api-reference/system/ota.html |
| USB Serial/JTAG (Flashen, Monitor) | https://docs.espressif.com/projects/esp-idf/en/v5.5.3/esp32s3/api-guides/usb-serial-jtag-console.html |
| esptool | https://docs.espressif.com/projects/esptool/en/latest/esp32s3/index.html |
| Datenblatt ESP32-S3 | https://documentation.espressif.com/esp32-s3_datasheet_en.pdf |
| Technisches Handbuch ESP32-S3 | https://documentation.espressif.com/esp32-s3_technical_reference_manual_en.pdf |

## CAN-Signale von Tesla

| Was | Wo |
|---|---|
| DBC-Dateien je Bus und Software-Version (MIT) | https://github.com/talas9/tesla-can-signal-db |
| Ältere Layouts Model 3, Stand 2021 (MIT) | https://github.com/joshwardell/model3dbc |
| Geprüfte Bitpositionen, Commander-Protokoll (Apache-2.0) | https://github.com/cchvuth/wattline, `lib/signals.dart` und `lib/panda.dart` |
| Weitere DBC-Dateien (MIT) | https://github.com/commaai/opendbc |

Die Signale ändern sich mit Tesla-Updates. Jede Bitposition mit einem Mitschnitt aus dem eigenen Auto prüfen (`tools\usb_capture.cmd`). Eine Beschreibung in einer DBC-Datei heißt nicht, dass das Signal am eigenen Auto auch ankommt.

## Nachrichten auf dem Handy

ntfy, für die Rückmeldungen der Boards beim Update: https://docs.ntfy.sh/
