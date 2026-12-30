#pragma once
// Selbstüberwachung des Gateways: Es ist fest verbaut und hängt per USB an der 12-V-Steckdose,
// ließe sich bei einem Hänger also nur neu starten, wenn das Auto einschläft oder jemand den
// USB-Adapter zieht. Deshalb:
//  - Task-Watchdog (30 s) mit Neustart für Haupttask, ESP-NOW-Sender und beide CAN-Tasks
//  - Neustart, wenn der Funk 30 s nichts sendet, ein CAN-Treiber nicht startet oder während der
//    Fahrt ein Bus 30 s schweigt (zusammen höchstens dreimal, bis das Gateway stromlos war)
// Der Grund wird im Flash gemerkt und beim nächsten Hotspot per ntfy gemeldet.

#include <stdbool.h>

// Nach nvs_flash_init(): Grund des letzten Neustarts festhalten, Watchdog scharf schalten
void watch_start(void);

// Einmal, wenn das Gateway stabil läuft (5 s): Grund ins Flash schreiben
void watch_flush(void);

// Geplanter Neustart mit Grund; kehrt zurück, wenn die Zahl der Versuche erschöpft ist
void watch_restart(const char *why);

// Im Hotspot: gemerkten Grund melden und, wenn er angekommen ist, löschen
void watch_report(const char *name);
