# Daten über den S3XY Commander (Alternative ohne eigenes Gateway)

Wer einen S3XY Commander von Enhance im Auto hat, kann ein Display auch über dessen WLAN mit Daten
versorgen (Profil `gateway`), ohne CAN-Gateway an der A-Säule. **Empfohlen ist das nicht:** Solange
dieses WLAN an ist, funktionieren die S3XY-Buttons nicht, und der Chassis-Bus fehlt. Der normale Weg
ist das eigene Gateway (`can-zugang.md`).

Dieser Weg ist am eigenen Commander **nicht erprobt**. Quelle der Protokolldetails: cchvuth/wattline
`lib/panda.dart` (Apache-2.0, gegen einen echten Commander entwickelt) und die Enhance-Anleitung
https://www.enhauto.com/blogs/all/scanmytesla-and-other-apps.

## Einschalten

1. S3XY-App → Commander → Einstellungen → **„ScanMyTesla support“** an.
2. Der Commander spannt das WLAN **`S3XY_OBD`** auf, Passwort **`12345678`** (Werks-
   einstellung laut Enhance), 2,4 GHz, Commander unter **`192.168.4.1`**, kein Internet.
3. **Nur ein Client gleichzeitig.** Handy mit Scan My Tesla/CANDash und ESP32 schließen
   sich aus. Geräte, die sich automatisch verbinden, das Netz vergessen lassen.
4. Laut Enhance kann eine Fremd-App dazu führen, dass Gadgets aus der S3XY-App
   verschwinden; Neustart des Commanders bringt sie zurück.

### WLAN und Buttons schließen sich aus

**Während „ScanMyTesla Unterstützung“ an ist, funktionieren die S3XY-Buttons im Auto nicht.** Die App
sagt das beim Einschalten selbst: Die S3XY-Geräte bleiben getrennt, bis man die Option abschaltet
oder der Commander nach dem Verlassen des Autos neu startet, „wegen der begrenzten Speicherressourcen
des Commanders“. Die Option schaltet sich ab, sobald das Auto die Verbindung zum Commander verliert
(Auto schläft oder startet neu), außer bei „Immer eingeschaltet“.

### Hinweise zur App

- Den Commander **nie über die Android-Bluetooth-Einstellungen koppeln**, das macht die App selbst.
  Verbindet sie sich nicht mehr: in der App den Commander entfernen und neu hinzufügen.
- SSID und Passwort des WLANs auf den Werkswerten lassen. Nach dem Ändern der SSID kann die App
  Zeichensalat speichern, und das WLAN erscheint nicht mehr.

## Protokoll (UDP)

Alles per UDP an `192.168.4.1:1338`. Der Client bindet einen beliebigen lokalen Port.

| Richtung | Bytes | Bedeutung |
|---|---|---|
| → | `65 68 6C 6C 6F` („ehllo“, wörtlich so) | Hallo. Startet die Sitzung, **jede Sekunde wiederholen** (Keepalive) |
| ← | Frame mit Bus 15, ID 6 | ACK des Commanders: er wartet auf die ID-Liste |
| → | `18` | ID-Filter leeren (vor jeder neuen Liste; `0F` fügt nur hinzu) |
| → | `0F` + n × (`FF` `idHi` `idLo`) | IDs hinzufügen, `FF` = auf jedem Bus. **Max. 42 Paare je Paket** |
| → | `0E` + n × (`FF` `idHi` `idLo`) | IDs entfernen |
| → | `0C` | alle IDs auf allen Bussen (nur zur Diagnose: ~2000 Frames/s) |

Empfang: jedes UDP-Paket ist eine Folge von **16-Byte-Datensätzen**:

| Byte | Inhalt |
|---|---|
| 0–3 | `w0`, uint32 little-endian: **CAN-ID = w0 >> 21** (11-Bit-ID) |
| 4–7 | `w1`, uint32 little-endian: **Länge = w1 & 0x0F**, **Bus = w1 >> 4** |
| 8–15 | Nutzdaten (nur die ersten `Länge` Bytes gelten) |

Paketlänge kein Vielfaches von 16 → verwerfen. ID 0 überspringen. `Bus 15 & ID 6` = ACK
(s. o.), kein CAN-Frame. Länge außerhalb 1–8 → verwerfen.

## Verhalten, das wattline beobachtet hat

- Schläft das Auto, antwortet der Commander trotzdem auf das Hallo (ACK), sendet aber
  keine Frames. „Verbunden“ erst melden, wenn echte CAN-Frames kommen.
- Ohne Filter (bzw. wenn der Filter nicht greift) kommen ~300 IDs mit ~2100 Frames/s;
  dabei gehen Frames verloren (Tacho nur 30 statt 50/s). Mit Filter ~370–445 Frames/s.
  Kommen viele ungewollte IDs, Filter erneut senden (höchstens alle 5 s).
- UDP verliert Pakete: Filterbefehle können verloren gehen. Nach 3 s ohne Frames Filter
  neu senden, nach 8 s Verbindung neu aufbauen.
- Auf ein ACK nicht jedes Mal neu abonnieren, solange Frames fließen (höchstens alle 2 s).
- Gleiche ID auf verschiedenen Bussen möglich (0x2A7, 0x352, 0x3E2, 0x25D …). Bustags
  sind laut wattline nicht immer verlässlich → bei Mehrdeutigkeit über DLC oder
  Plausibilität unterscheiden.

## Für dieses Projekt

- Das Display im Profil `gateway` ist der einzige WLAN-Client am Commander, abonniert nur die IDs
  aus `can-signale.md` und reicht den dekodierten Zustand per **ESP-NOW** an das zweite Display
  weiter.
- ESP-NOW läuft auf dem Kanal des Commander-APs; das zweite Display muss denselben Kanal nutzen
  (der Kanal wird mitgesendet, sonst sucht es alle 13 Kanäle ab).
- Zum Testen vom Laptop aus: `tools/panda_capture.py` (Laptop ins `S3XY_OBD`-WLAN).

## Bluetooth

Die S3XY-App und das S3XY Dash nutzen ein eigenes, verschlüsseltes BLE-Protokoll. Nicht
dokumentiert, für uns nicht nutzbar. Einziges bekanntes Reverse-Engineering:
Beat-YT/s3xy-virtual-button (nur Tastendrücke senden, keine Fahrzeugdaten).
