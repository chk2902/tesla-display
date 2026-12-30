#pragma once
// Mitschnitt über die USB-C-Buchse (USB-Serial/JTAG), für tools/usb_capture.py.
//
// Befehle vom PC (ein Zeichen):
//   a  alle Frames ausgeben (SPI-Chip nimmt dann alle IDs an)
//   w  nur die Anzeige-IDs ausgeben
//   q  Ausgabe aus (Normalbetrieb)
//   i  Infozeile (G ...)
// Der PC wiederholt a bzw. w jede Sekunde. Kommt 5 s lang nichts oder ist USB getrennt,
// schaltet das Gateway den Mitschnitt selbst aus.
// Ausgabe, eine Zeile je Ereignis (Logzeilen von ESP-IDF dazwischen ignorieren):
//   F <ms> <bus> <id hex> <len> <daten hex>    Frame (bus 0 = Vehicle, 1 = Chassis)
//   S <fps bus0> <fps bus1> <verloren>         jede Sekunde
//   G <text>                                   Info (nicht "I", das ist ESP-IDF-Log)

#include <stdbool.h>
#include <stdint.h>

typedef void (*usb_mode_fn)(bool all);

void usb_link_start(usb_mode_fn on_mode);

// true, solange der PC mitschneidet (dann kein Tiefschlaf)
bool usb_link_capturing(void);

void usb_link_frame(int64_t now_us, uint8_t bus, uint32_t id, bool ext, uint8_t len,
                    const uint8_t *data, bool wanted);
void usb_link_stats(uint32_t fps0, uint32_t fps1, uint32_t lost);
void usb_link_info(const char *text);
