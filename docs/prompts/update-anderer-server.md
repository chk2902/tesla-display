# Beispiel-Prompt: Update über einen anderen Server statt Google Drive

Diesen Prompt in Claude Code einfügen (im Ordner des Repos) und die Teile in eckigen Klammern
ersetzen. Hintergrund: `docs/update-unterwegs.md`, Abschnitt „Anderer Server“.

Die Firmware der Boards bleibt unverändert. Sie lädt die Inhaltsliste und die .bin-Dateien von
beliebigen HTTPS-Links. Umgebaut wird nur das Skript auf dem PC, das die Dateien hochlädt.

---

```text
Ich möchte das Update unterwegs (docs/update-unterwegs.md) nicht über Google Drive, sondern
über [meinen eigenen Webspace / meine Nextcloud / Dropbox / GitHub-Releases / einen S3-Bucket]
laufen lassen.

So komme ich an den Server:
- Hochladen: [z. B. per SFTP auf host.example.org, Benutzer ..., Schlüssel liegt unter ...
  / per WebDAV auf https://cloud.example.org/remote.php/dav/files/.../tesla-display
  / per gh release upload ins Repo .../...]
- Abrufen: [z. B. https://example.org/tesla-display/<datei>, ohne Anmeldung]

Bitte:
1. Lies docs/update-unterwegs.md, tools/ota_publish.py und common/components/td_core/ota_pull.c.
   Fasse kurz zusammen, was davon an Google Drive hängt und was allgemein ist.
2. Baue tools/ota_publish.py so um, dass es die drei Firmware-Dateien und die unterschriebene
   Inhaltsliste auf meinen Server lädt, statt sie in den Drive-Ordner zu kopieren. Format und
   Unterschrift der Inhaltsliste bleiben gleich. Google Drive soll als Variante erhalten bleiben
   (Auswahl über eine Einstellung in tools/ota_publish.local).
3. Die Links müssen fest bleiben, auch wenn eine Datei neu hochgeladen wird: Der Link der
   Inhaltsliste steckt in der Firmware (CONFIG_TD_UPDATE_URL).
4. Prüfe mit einem Abruf vom PC, dass jeder Link die Datei direkt liefert: HTTP 200 nach
   höchstens fünf Weiterleitungen, Inhalt byte-gleich, keine Anmeldeseite. Kopfzeilen dürfen
   nicht länger als 4 KB sein (Puffer in ota_pull.c), sonst sag mir Bescheid.
5. Zugangsdaten für den Server nur in tools/ota_publish.local oder einer anderen *.local-Datei,
   nie im Repo und nie im Chat ausgeben.
6. Passe docs/update-unterwegs.md und tools/ota_publish.local.example an.
7. Sag mir am Ende, wie die Boards auf den neuen Link kommen:
   - schon geflashte Boards: einmal mit dem alten Weg und --umzug <neuer Link der Inhaltsliste>
   - neu gebaute Firmware: CONFIG_TD_UPDATE_URL in can-gateway/sdkconfig.local
```

---

## Varianten

**Eigener ntfy-Server statt ntfy.sh.** Die Adresse `https://ntfy.sh/` steht fest in
`common/components/td_core/ota_pull.c` und `tools/ota_publish.py`. Zusatz zum Prompt:

```text
Die Rückmeldungen sollen an meinen eigenen ntfy-Server https://[ntfy.example.org] gehen.
Mach die Adresse zu einer Einstellung (Kconfig, Vorgabe https://ntfy.sh) und lies sie im Skript
aus can-gateway/sdkconfig.local. Das ändert die Firmware: alle drei Boards neu bauen und
zusammen aktualisieren.
```

**Ohne Rückmeldungen.** `CONFIG_TD_NTFY_TOPIC` leer lassen; die Boards melden dann nichts, das
Update läuft trotzdem.

**Zugangsschutz.** Die Dateien müssen ohne Anmeldung abrufbar sein. Die Boards installieren
nur Firmware aus einer Inhaltsliste, die mit dem OTA-Passwort unterschrieben ist, und prüfen
Länge und SHA-256 jeder Datei. **Die Links trotzdem geheim halten** (schwer zu erratender Pfad,
kein Verzeichnis-Listing): In jeder .bin stehen OTA-Passwort, Hotspot-Zugang und ntfy-Thema
im Klartext. Wer eine .bin herunterlädt, kann sie auslesen und damit in der Nähe des Autos
ins WLAN des Gateways.
