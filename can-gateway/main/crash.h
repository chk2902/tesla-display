#pragma once
// Absturzstelle festhalten: Im Auto hängt kein Rechner am Gateway, die Ausgabe des
// Panic-Handlers sieht also niemand. Deshalb kopiert crash.c Grund, Task und Aufrufkette in den
// RTC-Speicher; nach dem Neustart gehen sie ins Flash und beim nächsten Hotspot an ntfy.
// Auflösen: tools/absturz.py (braucht die .elf der gemeldeten Kennung).

#include <stdbool.h>

// Nach nvs_flash_init(). crashed: der letzte Neustart kam aus dem Panic-Handler
void crash_start(bool crashed);

// Wenn das Gateway stabil läuft: ins Flash schreiben
void crash_flush(void);

// Im Hotspot: melden und, wenn es angekommen ist, löschen
void crash_report(const char *name);
