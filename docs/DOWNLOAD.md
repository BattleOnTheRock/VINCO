# Before you download

[← VINCØ](../README.md) · **English** · [Deutsch](DOWNLOAD.de.md) · [Español](DOWNLOAD.es.md)

> [!CAUTION]
> **Some virus scanners flag VINCØ 1.1.** Windows Defender may block or delete files of it. We think these are false alarms. That is our assessment, not a proof.
> **The files are already submitted to Microsoft, and we are waiting for the answer.**
> Everything about it is written down in the open: **[ticket #17: what is flagged, what we did, what Microsoft answers](https://github.com/BattleOnTheRock/VINCO/issues/17)**.
> **If you are not sure, wait.** That is a good decision.

## What is flagged

Scanned with VirusTotal on 31 December 2026. A click on the number opens the scan.

| File | Flagged by | Name of the detection | State |
|---|---|---|---|
| `VINCO.asi`, the menu | [1 of 69](https://www.virustotal.com/gui/file/cd8e0ec9954f670508f78544aa672b5b5a58c7b081611fad6947c3e2f7d2f645) | Microsoft: `Wacatac.B!ml` | ⏳ submitted to Microsoft, waiting for the answer |
| `VINCOHook.dll`, connects the menu to the game | [1 of 70](https://www.virustotal.com/gui/file/2721b04facd04447507ead4c50965208a491405643cf4d241afb8ba927495c3c) | Microsoft: `Wacatac.B!ml` | ⏳ submitted to Microsoft, waiting for the answer |
| `VincoStudio.dll`, the 3D preview | [1 of 59](https://www.virustotal.com/gui/file/6de7a5f31e30e2d46486e3df467c826092fc1135fe145aa248a3eb8b030c89f6) | Cynet: `Malicious (score: 100)` | ❗ not reported yet |
| `vinco-recorder.exe`, only in the download of the recorder | [1 of 70](https://www.virustotal.com/gui/file/833fc1f46d70b63023da374e3e1b145d91e7cdaa4ceb9aef11502a5dec661537) | Microsoft: `Wacatac.B!ml` | ⏳ submitted to Microsoft, waiting for the answer |

- **Why it may happen:** a mod menu is loaded into the game's own process and calls functions there. Some malware works in a similar way. The ending `!ml` stands for machine learning: a guess, not a known malicious program. The files are also new and not signed.
- **What we did:** all three files that Microsoft flags were submitted to Microsoft on 31 December 2026, in the builds of this version. As soon as there is an answer, it is in the ticket. `VincoStudio.dll` is not reported to Cynet yet. We do not pack, obfuscate or disguise anything to get past a scanner. The source is in this repository.

## Please keep to this

1. **Do not switch your virus scanner off** for VINCØ.
2. Download only from the links below, never from somebody else's page.
3. Compare the checksum of the zip file with [`SHA256SUMS.txt`](https://github.com/BattleOnTheRock/VINCO/releases/download/v1.1.0/SHA256SUMS.txt): [how](INSTALL.md#check-the-download).
4. Back up your saves.
5. Your scanner flags something that is not in the table? Please tell us in [ticket #17](https://github.com/BattleOnTheRock/VINCO/issues/17).

## I have read this: to the download

| Download | For whom |
|---|---|
| **[VINCO-1.1.0-win64.zip](https://github.com/BattleOnTheRock/VINCO/releases/download/v1.1.0/VINCO-1.1.0-win64.zip)** | **everybody.** The normal version |
| [VINCO-1.1.0-mods-only.zip](https://github.com/BattleOnTheRock/VINCO/releases/download/v1.1.0/VINCO-1.1.0-mods-only.zip) | who has VINCØ 1.1 already and wants only the mods anew |
| [VINCO-1.1.0-test-version.zip](https://github.com/BattleOnTheRock/VINCO/releases/download/v1.1.0/VINCO-1.1.0-test-version.zip), [VINCO-1.1.0-mod-tests.zip](https://github.com/BattleOnTheRock/VINCO/releases/download/v1.1.0/VINCO-1.1.0-mod-tests.zip) | who wants to help with testing |
| [vinco-recorder-pre-alpha.zip](https://github.com/BattleOnTheRock/VINCO/releases/download/v1.1.0/vinco-recorder-pre-alpha.zip) | who wants to try the recorder. Pre-alpha |

What is new, what is untested, and all files: [the page of the version](https://github.com/BattleOnTheRock/VINCO/releases/tag/v1.1.0). How to install it: [INSTALL](INSTALL.md).
