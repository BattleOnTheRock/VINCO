# Vor dem Download

[← VINCØ](README.de.md) · [English](DOWNLOAD.md) · **Deutsch** · [Español](DOWNLOAD.es.md)

> [!CAUTION]
> **Einige Virenscanner melden VINCØ 1.1.** Der Windows Defender kann Dateien davon blockieren oder löschen. Wir halten das für Fehlalarme. Das ist unsere Einschätzung, kein Beweis.
> **Die Dateien sind bereits bei Microsoft eingereicht, und wir warten auf die Antwort.**
> Alles dazu steht offen in **[Ticket #17: was gemeldet wird, was wir getan haben, was Microsoft antwortet](https://github.com/BattleOnTheRock/VINCO/issues/17)** (auf Englisch).
> **Wenn du unsicher bist, warte.** Das ist eine gute Entscheidung.

## Was gemeldet wird

Am 31. Dezember 2026 mit VirusTotal geprüft. Ein Klick auf die Zahl öffnet die Prüfung.

| Datei | Gemeldet von | Name der Meldung | Stand |
|---|---|---|---|
| `VINCO.asi`, das Menü | [1 von 69](https://www.virustotal.com/gui/file/cd8e0ec9954f670508f78544aa672b5b5a58c7b081611fad6947c3e2f7d2f645) | Microsoft: `Wacatac.B!ml` | ⏳ bei Microsoft eingereicht, Antwort steht aus |
| `VINCOHook.dll`, verbindet das Menü mit dem Spiel | [1 von 70](https://www.virustotal.com/gui/file/2721b04facd04447507ead4c50965208a491405643cf4d241afb8ba927495c3c) | Microsoft: `Wacatac.B!ml` | ⏳ bei Microsoft eingereicht, Antwort steht aus |
| `VincoStudio.dll`, die 3D-Vorschau | [1 von 59](https://www.virustotal.com/gui/file/6de7a5f31e30e2d46486e3df467c826092fc1135fe145aa248a3eb8b030c89f6) | Cynet: `Malicious (score: 100)` | ❗ noch nicht gemeldet |
| `vinco-recorder.exe`, nur im Download des Aufnahmeprogramms | [1 von 70](https://www.virustotal.com/gui/file/833fc1f46d70b63023da374e3e1b145d91e7cdaa4ceb9aef11502a5dec661537) | Microsoft: `Wacatac.B!ml` | ⏳ bei Microsoft eingereicht, Antwort steht aus |

- **Woran es liegen kann:** Ein Mod-Menü wird in den Prozess des Spiels geladen und ruft dort Funktionen auf. Manche Schadprogramme arbeiten ähnlich. Die Endung `!ml` steht für maschinelles Lernen: eine Vermutung, kein bekanntes Schadprogramm. Außerdem sind die Dateien neu und nicht signiert.
- **Was wir getan haben:** Alle drei Dateien, die Microsoft meldet, sind seit dem 31. Dezember 2026 bei Microsoft eingereicht, genau in der Fassung dieser Version. Sobald eine Antwort da ist, steht sie im Ticket. `VincoStudio.dll` ist Cynet noch nicht gemeldet. Wir packen, verschleiern und tarnen nichts, um an einem Scanner vorbeizukommen. Der Quelltext liegt in diesem Projekt.

## Bitte beachte

1. **Schalte deinen Virenscanner für VINCØ nicht aus.**
2. Lade nur über die Links unten herunter, nie von einer fremden Seite.
3. Vergleiche die Prüfsumme der Zip-Datei mit [`SHA256SUMS.txt`](https://github.com/BattleOnTheRock/VINCO/releases/download/v1.1.0/SHA256SUMS.txt): [so geht es](INSTALL.de.md#den-download-prüfen).
4. Sichere deine Spielstände.
5. Dein Scanner meldet etwas, das nicht in der Tabelle steht? Schreib es uns bitte in [Ticket #17](https://github.com/BattleOnTheRock/VINCO/issues/17).

## Ich habe das gelesen: zum Download

| Download | Für wen |
|---|---|
| **[VINCO-1.1.0-win64.zip](https://github.com/BattleOnTheRock/VINCO/releases/download/v1.1.0/VINCO-1.1.0-win64.zip)** | **alle.** Die normale Version |
| [VINCO-1.1.0-mods-only.zip](https://github.com/BattleOnTheRock/VINCO/releases/download/v1.1.0/VINCO-1.1.0-mods-only.zip) | wer VINCØ 1.1 schon hat und nur die Mods neu möchte |
| [VINCO-1.1.0-test-version.zip](https://github.com/BattleOnTheRock/VINCO/releases/download/v1.1.0/VINCO-1.1.0-test-version.zip), [VINCO-1.1.0-mod-tests.zip](https://github.com/BattleOnTheRock/VINCO/releases/download/v1.1.0/VINCO-1.1.0-mod-tests.zip) | wer beim Testen helfen möchte |
| [vinco-recorder-pre-alpha.zip](https://github.com/BattleOnTheRock/VINCO/releases/download/v1.1.0/vinco-recorder-pre-alpha.zip) | wer das Aufnahmeprogramm ausprobieren möchte. Pre-Alpha |

Was neu ist, was ungetestet ist, und alle Dateien: [die Seite der Version](https://github.com/BattleOnTheRock/VINCO/releases/tag/v1.1.0). So wird es installiert: [INSTALL](INSTALL.de.md).
