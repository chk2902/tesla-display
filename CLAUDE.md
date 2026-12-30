# Tesla-Display – Hinweise für Claude

@AGENTS.md

## Für den Autor (chk)

Wer das Projekt nachbaut, kann diesen Abschnitt überspringen.

- Auto: Model 3 2023, Linkslenker, Shanghai. Was daran geprüft wurde, in `docs/can-signale.md` in der Tabelle „Geprüft am eigenen Auto“ nachtragen (Datum, Tesla-Firmware).
- Lokale DBC-Dateien liegen neben dem Repo unter `..\referenz\dbc\`.
- Gateway und beide Displays immer zusammen bauen und veröffentlichen.
- Commits: auf Deutsch, vorher fragen. **Öffentliches** Repo, keine Geheimnisse committen: https://github.com/chk2902/tesla-display (Branch `main`, lineare History).

### Offen

- Ursache der Gateway-Abstürze beim Laden eines Updates (Meldung „ABSTURZ …“ mit `tools/absturz.py` auflösen).
- Seite je Fahrer mit einem zweiten Schlüssel prüfen.
- 5-V-Schiene am Gateway messen, wenn alles läuft.
- Temperaturwächter der Displays im Sommer erproben, Schwellen gegen das Panel-Datenblatt prüfen.
