# Installieren, aktualisieren und zurückgehen

[← VINCØ](README.de.md) · [English](INSTALL.md) · **Deutsch** · [Español](INSTALL.es.md)

Was du brauchst, wie du VINCØ installierst, wie du aktualisierst, ohne deine Einstellungen zu verlieren, und wie du eine Version zurückgehst.

> [!IMPORTANT]
> **Kostenlos nutzbar, nicht zum Verkaufen.** Mit dem Herunterladen oder Benutzen von VINCØ akzeptierst du die [Lizenz](../LICENSE.md): keine kommerzielle
> Nutzung, weder ganz noch in Teilen. Das gilt auch für Server, die etwas verkaufen. Wenn du nicht einverstanden bist, lade VINCØ bitte nicht herunter
> und benutze es nicht. [In einfachen Worten](../LICENSE-EXPLAINED.md)

## Voraussetzungen

| | |
|---|---|
| Spiel | GTA VI, Xbox Series („Scarlett“) Build **1.0.2.1** (`game_scarlett_master.exe`, PE-Zeitstempel **1794606036**) |
| Andere Builds | nicht unterstützt: Die Funktionen des Spiels werden über ihre Nummer gefunden, und Zeilen, die Adressen des Spiels benutzen, prüfen zuerst den Code und lehnen auf jedem anderen Build ab |
| Modus | nur der Storymodus, offline; nichts davon berührt das Online-Spiel |
| Eingabe | Maus und Tastatur; ein Gamepad kann das Menü auch bedienen (auf Wunsch: *OPTIONEN › Menü › Gamepad steuert das Menü*, RB + Steuerkreuz links öffnet es). Es ist anfangs aus und **nicht getestet**. Auf Layern mit SDL 3 (VODKA, Larp) gibt VINCOHook die Gamepads, die der Layer liest, an Plugins und Lua-Mods weiter |
| Linux | bestätigt über Wine / Proton mit VODKA und Versionen vor 1.0.0. In 1.0.0 bleibt das Menü dort unsichtbar; 1.1 zeichnet es auf einem anderen Weg, den unter Linux noch niemand ausprobiert hat. VINCØ braucht nichts Zusätzliches. Layer ohne Wine können es nicht laden: siehe [Linux und Mac](#linux-und-mac) |
| Mac | nicht getestet. Es kann nur mit Layern gehen, die über Wine oder CrossOver laufen: siehe [Linux und Mac](#linux-und-mac) |

### Die Layer

VINCØ läuft in einer Kompatibilitätsschicht (Layer), die das Spiel am PC startet. Vom Layer braucht es nur eins: dass er `VINCOHook.dll` aus seinem Mod-Ordner lädt. VINCOHook findet das Spiel an seinem Debug-Eintrag (`game_scarlett_master.pdb`), egal wie der Layer das Modul nennt, und startet alles Übrige von uns selbst.

| Layer | Mod-Ordner | Stand |
|---|---|---|
| **[VODKA](https://github.com/skuza-oss/vodka)** (baut auf Larp auf; Windows, und Linux über Proton) | `mods` neben `vodka.exe` (Launcher: *Mods › Folders › Open folder*) | **seit dem 2026-12-19 für Tests und Entwicklung benutzt**, mit den Versionen bis zu den Testbuilds von 1.0.0. Der Hook, den 1.0.0 mitbringt, ist neu; wie weit sein Test im Spiel ist, steht bei den [bekannten Problemen](KNOWN-ISSUES.de.md) |
| CNF-Larp | `mods` neben `larp.exe` | getestet bis 0.5.0 (2026-12-19); wird nicht mehr zuerst getestet |
| Tequila (baut auf VODKA auf) | `mods` neben `tequila.exe` | erkannt, nicht getestet |
| LarpCity und andere Larp-Abkömmlinge | `mods` neben `larp.exe`, oder `%LOCALAPPDATA%\larp\mods` | erkannt, nicht getestet |
| clancy-larp | `mods` neben `clancy.exe`, oder `%LOCALAPPDATA%\clancy\mods` | erkannt, nicht getestet |
| Yotikz | `mods` neben `Yotikz.exe`, dem Launcher | erkannt, nicht getestet. Kann den Startbildschirm von VINCØ für das Fenster des Spiels halten, wie victory-bogdy (unten) |
| Jaxe | `mods` neben dem Programm; *Mods (mods folder)* einschalten | erkannt, nicht getestet |
| VIctory und Abkömmlinge | `%LOCALAPPDATA%\victory\mods` | erkannt, nicht getestet |
| victory-bogdy, AMD | `mods` neben `victory-amd.exe` | erkannt, nicht getestet. Mit 1.0.0 kann der Start in einem weißen Bild enden ([Issue 16](https://github.com/BattleOnTheRock/VINCO/issues/16)): Der Layer hält den Startbildschirm von VINCØ für das Fenster des Spiels. 1.1 wartet, bis das Spiel läuft, im Spiel noch nicht getestet. Das eigene Menü des Layers ist für ViceHook gemacht und bringt diesen Hook mit: Solange er in `mods` liegt, bleibt VINCØ aus |
| victory-bogdy, NVIDIA | `%LOCALAPPDATA%\Bogdy\mods`, dann die Datei auf der Seite *Mods* des Launchers einschalten | erkannt, nicht getestet. Das eigene Menü des Layers ist für ViceHook gemacht und bringt diesen Hook mit: Solange er geladen ist, bleibt VINCØ aus |
| ReVive | `%LOCALAPPDATA%\VictoryX\mods`, oder `mods` neben `revive-runtime.exe` | erkannt, nicht getestet |
| JustCity | `%LOCALAPPDATA%\JustCity\mods` | erkannt, nicht getestet |
| kestrel-next | `mods` neben `kestrel-next.exe`, oder `%LOCALAPPDATA%\kestrel-next\mods` | erkannt, nicht getestet |
| Leila | `mods` neben `leila.exe`, oder `%LOCALAPPDATA%\leila\mods` | erkannt, nicht getestet. F4 öffnet auch das eigene Mod-Menü des Layers: Schalte es in seinem Launcher aus |
| DarlingLucia | `%LOCALAPPDATA%\DarlingLucia\Mods`, mit erlaubten nativen Mods im Launcher | erkannt, nicht getestet. F4 öffnet auch das eigene Mod-Menü des Layers: Gib ihm eine andere Taste |
| vcrr, SixSeven | `mods` neben dem Programm | erkannt, nicht getestet |
| larp-more-better, Suspect | `mods` neben dem Programm; Suspect auch `%LOCALAPPDATA%\VIctorySuspect\mods` | **VINCØ bleibt wahrscheinlich aus**: Sie benutzen eine Funktion des Spiels, die es braucht. Starte sie mit der Umgebungsvariable `LARP_NO_SPAWN_SPOT_HOOK=1` oder `SUSPECT_NO_SPAWN_SPOT_HOOK=1`, nicht getestet. In JustCity kann die Cheat-Seite (`DARNER_CHEATS=0`) und in Palmline das Raxu-Menü (`PALMLINE_RAXU_MENU=0`) dasselbe bewirken |
| Palmline | `mods` neben `palmline.exe`, oder `%LOCALAPPDATA%\palmline\mods` | erkannt, nicht getestet. Sein Launcher fragt einmal, ob `VINCOHook.dll` geladen werden darf, und nach jedem Update von VINCØ wieder |
| Darner, ReVIctory, Kelvaroq, Mandy | der eigene Mod-Ordner des Layers, wenn er einen hat | ihre Spielstände werden gefunden; ob sie Mods laden, ist nicht bekannt |

VODKA 0.9.0 und neuer hat den Ordner in `%LOCALAPPDATA%\vodka\mods`; ältere Versionen neben `vodka.exe` oder in `%LOCALAPPDATA%\larp\mods`. Dieser Befehl zeigt die Ordner, die er auf deinem PC findet, und ändert nichts:

```powershell
powershell -ExecutionPolicy Bypass -File install-vinco.ps1 -Find
```

**Der Startbildschirm** kommt nur dort vor dem Spiel, wo wir wissen, dass das sicher ist (VODKA, Tequila und ein paar weitere). Manche Layer halten das erste Fenster, das sie sehen, für das des Spiels, und dann bleibt das Spiel weiß. Dort, und auf jedem Layer, über den wir nicht genug wissen (auch alle, die als `larp.exe` laufen), wartet VINCØ, bis das Spiel läuft, und fragt erst dann nach der Lizenz. *OPTIONEN › Menü › Startbildschirm beim Start* bringt den Startbildschirm auf deinen eigenen Wunsch zurück. Das Log sagt in seinen ersten Zeilen, welcher Layer erkannt und was gewählt wurde.

**Erkannt** heißt: VINCØ kennt den Layer an seinem Programm, findet seine Spielstände für die Kopie, die es macht, bevor es Geld oder Garagen ändert, und liest seine Tastendatei. *OPTIONEN › Über* und das Log nennen den Layer. Auch ein Layer, den es nicht kennt, funktioniert, solange er `VINCOHook.dll` lädt.

### Linux und Mac

VINCØ ist eine Programmdatei für Windows. Es läuft überall, wo der Layer über **Wine, Proton oder CrossOver** läuft, und sonst nirgends.

| | Kann es gehen? | Stand |
|---|---|---|
| Linux, ein Windows-Layer über Wine oder Proton (VODKA, LarpCity) | ja | bestätigt mit Versionen vor 1.0.0. In 1.0.0 bleibt das Menü unter Proton unsichtbar ([Issue 18](https://github.com/BattleOnTheRock/VINCO/issues/18)); was 1.1 dagegen tut, ist unter Linux noch nicht getestet |
| Linux, PengVIn | **nein**: Er läuft ohne Wine und lädt nur Linux-Mods (`.so`) | nicht unterstützt |
| Mac, ein Layer über CrossOver oder Wine (MacBox GDK und Abkömmlinge, WinMac, vodka-macos) | vielleicht; WinMac lädt sie nur mit `WINMAC_MODS=1`, bei den anderen ist es nicht bekannt | nicht getestet |
| Mac, ein Layer ohne Wine (BareMetalVI, VIvid) | **nein** | nicht unterstützt |

- Kopiere alles aus dem Ordner `mods` des Downloads von Hand in den Mod-Ordner des Layers. Das Installationsskript ist für Windows.
- Manche Wine-Umgebungen können kein Direct2D, mit dem das Menü gezeichnet wird. Dann benutzt VINCØ einen **eigenen Zeichner**. Er ist langsamer und braucht keine Grafikbibliothek.
- Am besten sieht die Schrift mit *Segoe UI* aus. Fehlt sie, nimmt VINCØ *Noto Sans*, *Helvetica Neue*, *DejaVu Sans* oder *Liberation Sans*.
- Die ersten Zeilen des Logs und *OPTIONEN › Über* nennen das System, zum Beispiel *Wine 9.0 on Linux*. Schreib das bitte in deine Meldung.

**Wo VODKA und VINCØ dasselbe tun.** VODKA hat eine eigene Wetterkorrektur (*Dynamic weather fix*) und eine für den Regen (*Rain Fix*); VINCØ behält seine Zeile *Wetter des Spiels reparieren* für die anderen Layer. Beide dürfen an sein: Die Wetterkorrektur kommt mit der von VODKA zurecht, und ihre Statuszeile sagt, wenn auch der Layer ins Wetter eingreift. Springt das Wetter, schalte eine von beiden aus. Die Tasten von VODKA (F5 bis F10, Alt+Enter, `[` `]`, U/O mit 7 bis 0) überschneiden sich nicht mit denen von VINCØ (F4, Ziffernblock, Bild auf/ab); der Handy-Schutz liest die Tastendatei von VODKA (`bindings.ini`).

Wenn du VINCØ auf einem anderen Layer benutzt, [öffne bitte ein Issue](https://github.com/BattleOnTheRock/VINCO/issues) mit dem Ergebnis und den ersten Zeilen von `mods\VINCO\logs\VINCOHook_<Datum>_<Zeit>.log`.

### Andere Hooks und Plugins

- **Im Spiel kann nur ein Hook laufen.** <!-- old names on purpose --> Eine Mod, die eine eigene `ViceHook.dll` mitbringt, kann nicht neben VINCØ laufen. Ist eine da, bleibt VINCØ bei diesem Start aus, und ein Fenster sagt es. Nimm eine von beiden aus dem Mod-Ordner.
- **Plugins (`.asi`), die für ViceHook, VISE oder ScriptHook VI gemacht sind,** können laufen, wenn VINCØ die Funktionen hat, die sie verlangen (im Test: außerhalb des Spiels geprüft, im Spiel lief noch kein echtes). Jedes ist aus, bis du es in *MODS › Bibliothek › Für andere Loader gemacht* einschaltest. Mit 1.0.0 laufen sie nicht. Siehe [COMPATIBILITY.de.md](COMPATIBILITY.de.md).
- **Plugins, die für VINCØ gemacht sind,** gehören nach `mods\VINCO\plugins`.
- **Lua-Mods** für die `vh`-Funktionen laufen weiter. Sie bleiben, wo sie sind, in `mods\scripts`.

## Schnellstart

**Welche Version?** [1.1](DOWNLOAD.de.md) (Versionsnummer 1.1.0) ist die neueste Version, und diese solltest du benutzen. Sie ist nicht fertig: Viele Teile sind eine erste Ausbaustufe und wurden noch wenig gespielt, und vieles davon lief im Spiel bisher nur in einem automatischen Test. Rechne also mit Fehlern und sichere deine Spielstände.

**Ältere Versionen sind veraltet und überholt**, alle von 0.3.4 bis 1.0.0. Für sie gibt es keine Korrekturen mehr: Abstürze und Fehler, die seit 0.9.0 gefunden wurden, sind nur ab 1.0 behoben, weil das Programm neu geschrieben wurde. Wir raten deutlich davon ab, sie weiter zu benutzen. Hast du eine davon, ersetze sie durch 1.1: [Aktualisieren](#aktualisieren). Alle Versionen: [Releases](https://github.com/BattleOnTheRock/VINCO/releases).

### Weg A: der fertige Download

1. Sichere deine Spielstände.
2. Lies [Vor dem Download](DOWNLOAD.de.md) und nimm von dort `VINCO-<Version>-win64.zip`. Nur wenn du Plugins (`.asi`, `.dll`) für andere Loader benutzt, nimm auch `VINCO-<Version>-other-loaders.zip`. **Die Datei gibt es noch nicht**: [Mods für andere Loader](COMPATIBILITY.de.md#plugins).
   `VINCO-<Version>-mods-only.zip` enthält nur die mitgelieferten Mods, für ein VINCØ, das schon installiert ist; wie es geht, steht darin in `READ-ME-MODS-ONLY.txt`. Mit der ersten Zip brauchst du sie nicht.
3. Auf Wunsch: Vergleiche die Datei mit `SHA256SUMS.txt` aus derselben Version (PowerShell: `Get-FileHash .\VINCO-<Version>-win64.zip`). Mehr dazu: [Den Download prüfen](#den-download-prüfen).
4. Entpacke sie. Schließe das Spiel, dann entweder
   - kopiere alles aus dem Ordner `mods` in den Mod-Ordner deines Layers (siehe die Tabelle oben), oder
   - überlass es dem Skript, das vorher die Version sichert, die du hast:

     ```powershell
     powershell -ExecutionPolicy Bypass -File install-vinco.ps1 -Mods "D:\Games\vodka-win64\mods"
     ```
5. Starte das Spiel. Beim ersten Mal zeigt VINCØ seine Lizenz. Akzeptiere sie und drücke dann **F4** (oder **B**). Akzeptierst du sie nicht, bleiben Menü und Mods aus, und das Spiel läuft wie gewohnt weiter; dieselben Tasten zeigen die Lizenz wieder. Deine Antwort bleibt auf deinem PC und wird nirgendwohin geschickt.

Bevor das Spiel lädt, bietet der Startbildschirm eine kurze Einrichtung an. In drei Schritten davon geht es darum, was du beim Spielen siehst:

- **Was willst du sehen?** Wähl eine Zusammenstellung und schalte dann einzelne Anzeigen per Klick ein oder aus. *Standard* ist ruhig und hat keine Minikarte; *Standard mit Hilfe* hat eine, und dazu Pfeile auf der Straße.
- **Wie soll es aussehen?** Jedes Design zum Ansehen. Ein Druck gibt allen Anzeigen dasselbe; ohne Wahl ändert sich nichts.
- **Wo soll es stehen?** Alles ist schon angeordnet. Zieh eine Anzeige an eine andere Stelle, wenn du willst; *Ordnen* ordnet alle neu an.

Hast du VINCØ schon benutzt, beginnen die Schritte mit den Anzeigen, die du jetzt hast, und es ändert sich nichts, solange du dort nichts änderst. Mehr darüber (auf Englisch): [Widgets, Handy und Karte](WIDGETS.md#in-the-setup).

Hol dir VINCØ nur von der Release-Seite dieses Projekts.

### Den Download prüfen

**Die Prüfsumme** sagt, dass deine Datei vollständig ist und die von der Release-Seite. Im Ordner mit der Zip-Datei:

```powershell
(Get-FileHash .\VINCO-<version>-win64.zip -Algorithm SHA256).Hash
Select-String -Path .\SHA256SUMS.txt -Pattern 'win64.zip'
```

Beide müssen dieselben 64 Zeichen zeigen; Groß- und Kleinschreibung ist egal. In `SHA256SUMS.txt` steht auch jede Datei aus der Zip-Datei.

**Der Herkunftsnachweis** ist für eine spätere Version geplant; 1.0.0 und 1.1.0 haben keinen. GitHub bescheinigt dann, dass die Zip-Datei vom Workflow `release-package.yml` dieses Projekts gebaut wurde und aus welchem Commit. Sagt die Release-Seite, dass eine Version ihn hat, kannst du mit der [GitHub CLI](https://cli.github.com) nachfragen:

```powershell
gh attestation verify .\VINCO-<version>-win64.zip --repo BattleOnTheRock/VINCO --signer-workflow BattleOnTheRock/VINCO/.github/workflows/release-package.yml --source-ref refs/tags/v<version>
```

Das geht auch mit einer einzelnen Datei, zum Beispiel `VINCOHook.dll` oder `VINCO.asi` in deinem Mod-Ordner. Bittet dich das Programm, dich anzumelden, macht das `gh auth login`; jedes GitHub-Konto reicht. Ein Fehler heißt, dass genau diese Datei nicht dort gebaut wurde: Benutze sie nicht und hol sie dir neu von der Release-Seite.

Was er nicht leistet:

- Er ist **keine Windows-Signatur**. Windows zeigt keinen Herausgeber, SmartScreen kann weiter warnen, und ein Virenscanner kann weiter Fehlalarm geben.
- Er sagt, woher eine Datei kommt, nicht, dass sie keine Fehler hat.

**Die Prüfung im Menü.** Beim ersten Start einer Version fragt VINCØ einmal, ob es seine Dateien mit der mitgelieferten signierten Liste (`mods\VINCO\VINCO-CHECK.txt`) vergleichen soll. Es findet beschädigte, fehlende, vertauschte und hinzugefügte Dateien und Mods, die jemand geändert hat. Es sendet nichts und ändert nichts, und *Überspringen (Esc)* beendet es jederzeit. Später: *OPTIONEN › System › Dateien noch einmal prüfen*. Ein komplett gefälschtes Menü findet es nicht: Das könnte einfach behaupten, alles sei gut. Das zeigt nur die Prüfsumme oben, von unserer Release-Seite. Die Seite nennt auch die SHA-256 von `VINCOHook.dll` und `VINCO.asi`; beide stehen in `SHA256SUMS.txt`.

### Was danach im Mod-Ordner liegt

```text
mods\
  VINCOHook.dll      der Hook, die einzige Datei von uns, die der Layer lädt
  scripts\           Lua-Mods: unsere und die, die du dazulegst
  VINCO\             alles andere von uns
    VINCO.asi        das Menü, gestartet vom Hook
    logs\            die Logs
    plugins\         Platz für Plugins, die für VINCØ gemacht sind
    VINCO_*.ini      deine Einstellungen
    ...              Bilder, Listen, Sprachen, Kartennamen, Lizenzdateien
```

Im Launcher des Layers ist VINCØ ein Eintrag mit einem Schalter. Hook und Menü gehören zusammen: Kopiere immer den ganzen Ordner `mods` eines Downloads, nie einzelne Dateien. Fehlt ein Teil oder stammt er aus einer anderen Version, sagt es eine Meldung.

### Weg B: selbst bauen

Ein Skript macht alles.

1. Lade dieses Projekt herunter oder klone es, zum Beispiel nach `C:\Mods\VINCO`.
2. Klicke **`SETUP-AND-BUILD.bat`** doppelt an. Es
   - prüft Windows, den freien Platz und die Ordner des Projekts;
   - sucht Git, CMake und Visual Studio 2022 oder neuer (oder die Build Tools) mit C++ und Python 3 (freiwillig, nur für die Python-Tests);
   - bietet an, Fehlendes mit `winget` zu installieren (es fragt vorher; ohne dein *Y* wird nichts installiert);
   - baut die Mod und führt die Tests aus;
   - kopiert die fertigen Dateien samt der Bildbibliothek nach **`mods\`** im Projektordner.
3. Kopiere alles aus dem Ordner `mods\` des Projekts in den Mod-Ordner deines Layers (siehe die Tabelle oben).
4. Starte das Spiel und drücke **F4** (oder **B**).

`SETUP-AND-BUILD.bat /check` prüft nur den PC und nennt, was fehlt, ohne etwas zu installieren oder zu bauen.

## Aktualisieren

1. Schließe das Spiel und sichere deine Spielstände.
2. Starte `install-vinco.ps1` aus der neuen Zip-Datei (Weg A), oder hol das Projekt neu, starte `SETUP-AND-BUILD.bat` noch einmal und kopiere die Dateien (Weg B).

Das Skript legt zuerst die Version, die du hast, nach `VINCO-backups` in deinem Mod-Ordner. Die drei neuesten Sicherungen bleiben, und jede, in der mehr als die Dateien von VINCØ liegen kann (von Versionen bis 0.10.0 oder mit dem Hook einer anderen Mod), bis du sie löschst. Es lädt nichts herunter und rührt nie deine Einstellungen, deine Logs oder Lua-Mods an, die nicht von VINCØ sind. Zuerst prüft es die Dateien des Downloads. Geht ein Schritt schief, wird alles wieder so hingelegt, wie es war, und es sagt, warum.

**Eine fremde Mod in einem Ordner, der wie einer von unseren heißt** (`scripts\taxi`, `scripts\pet` ...), bleibt bei jedem Update, wie sie ist. Das Skript lässt unsere Mod mit diesem Namen weg und sagt es. Willst du unsere, verschiebe den anderen Ordner aus `scripts` heraus und starte das Skript noch einmal. Kopierst du von Hand, lass unseren Ordner mit diesem Namen selbst weg, sonst vermischen sich die beiden. Hast du Dateien einer unserer Mods geändert, kommen deine Dateien nach `VINCO-backups\changed-files-<Zeit>`, wenn ein Update sie ersetzt; dieser Ordner bleibt, bis du ihn löschst.

### Von 0.10.0 oder älter auf 1.0.0

VINCØ ist in einen eigenen Ordner umgezogen, `mods\VINCO`. Mit dem Skript ist sonst nichts zu tun. **Von Hand** kopierst du dasselbe wie bei einer neuen Installation, und den Rest macht der erste Start von 1.0.0:

- **Die alten Programmdateien werden abgeschaltet** <!-- old names on purpose -->, damit nie zwei Menüs laufen: `ViceHook.dll`, `ViceMenu.asi` und `VincoStudio.dll` in `mods` bekommen die Endung `.disabled`. Gelöscht wird nichts.
- **Deine Einstellungen werden kopiert**, nach `mods\VINCO`, zusammen mit deinen Listen, gespeicherten Looks, Statistiken, Kartennamen und Sicherungen. Die alten Dateien bleiben, wie sie sind, und eine Datei, die schon in `mods\VINCO` liegt, wird nie ersetzt. Zeilen, die in 1.0.0 einen neuen Namen haben, übernehmen, was unter dem alten eingestellt, angeheftet oder auf eine Taste gelegt war.
- **Vielleicht braucht es einen Start mehr.** Hat der Layer die alte Version zuerst geladen, sagt ein Fenster: *„VINCØ 1.0 ist installiert, aber dieses Mal war die alte Version schneller. Sie ist jetzt abgeschaltet. Bitte starte das Spiel einmal neu.“* Dieser Start hat nur aufgeräumt; das Menü kommt beim nächsten.

Was du danach tun darfst:

- Die alten Dateien in `mods` löschen; sie werden nicht mehr benutzt. Allein der alte Bilderordner `thumbs` hat etwa 300 MB. *OPTIONEN › Über › Diagnose und Zurücksetzen* sagt, wie viel noch da ist. Das Skript verschiebt sie für dich in seine Sicherung.
- Die alten Einzelmods in `mods\scripts` löschen, die jetzt Teile von *Better Life* sind: `cruise-control`, `economy`, `flash-to-pass`, `hardcore`, `houses`, `injuries`, `map-markers`, `needs`, `police-supremacy`, `route-arrows`, `sleep`, `threat-arrows`, `world-events`. Das Skript verschiebt sie in seine Sicherung; was sie gespeichert haben (`store.json`), bleibt. Eine fremde Mod mit einem dieser Namen ist nicht gemeint: Das Skript lässt sie, wo sie ist, und sagt es. Solange eine Mod mit einem dieser Namen an ist, bleibt derselbe Teil von *Better Life* aus.

### Wo deine Sachen liegen

**Alles von dir liegt in `mods\VINCO`**; was eine Lua-Mod speichert, liegt in ihrem Ordner in `mods\scripts` (`store.json`). Für eine eigene Kopie nimm diese zwei Ordner.

| Datei in `mods\VINCO` | Enthält |
|---|---|
| `VINCO_*.ini` | alle Einstellungen |
| `VINCO_Stats.ini` | die Statistik über alle Sitzungen |
| `VINCO_Widgets.ini` | Platz, Größe und Aussehen der Widgets |
| `VINCO_GameMap.ini` | nur solange die kleine Karte des Spiels ausgeblendet ist: wie sie vorher eingestellt war |
| `VINCO_Looks.ini`, `VINCO_Body.ini`, `VINCO_WeaponBuilds.ini` | deine gespeicherten Looks, einzelne Körperwerte und Waffenbauten |
| `VINCO_Catalog.tsv`, `VINCO_Candidates.tsv`, `VINCO_UserNames.tsv` | was der Discovery Logger beim Spielen gefunden hat |
| `VINCO_Backups` | Kopien deiner Einstellungen, die das Menü gemacht hat |

## Zurückgehen

Das ist ein Sicherheitsnetz für ein Update, das schiefging, keine Empfehlung: Jede Version vor 1.1 ist veraltet und bekommt keine Korrekturen mehr. Geht etwas in 1.1 nicht, [sag es uns](https://github.com/BattleOnTheRock/VINCO/issues) bitte.

Bei geschlossenem Spiel:

```powershell
powershell -ExecutionPolicy Bypass -File install-vinco.ps1 -Mods "D:\Games\vodka-win64\mods" -Rollback
```

Es legt die Dateien der jetzigen Version beiseite und die Sicherung an ihre Stelle. Was deine Lua-Mods gespeichert haben, bleibt, wie es jetzt ist. Es geht auch, wenn du von Hand von 0.10.0 oder älter aktualisiert hast: Dann nimmt es 1.0.0 heraus und schaltet die alten Dateien wieder ein. `-List` zeigt stattdessen die Sicherungen. *OPTIONEN › Über › Diagnose und Zurücksetzen* im Menü zeigt den Zustand deiner Installation und nimmt eine Änderung der Einstellungen zurück.

**Von Hand, von 1.0.0 zu einer älteren Version:** <!-- old names on purpose --> Hänge `.disabled` an `VINCOHook.dll` an und nimm dann `.disabled` bei `ViceHook.dll` und `ViceMenu.asi` weg. Mach beides: Solange `VINCOHook.dll` aktiv ist, schaltet sie die alten Dateien wieder ab.

Nach einem Update von Hand sind die Mods in `mods\scripts` immer noch die neuen, egal auf welchem Weg du zurückgehst: Kopiere den Ordner `scripts` des älteren Downloads darüber.

Die alte Version findet ihre Einstellungen so vor, wie sie am Tag des Updates waren. **Was du in 1.0.0 geändert hast, wird nicht zurückgetragen**; es bleibt in `mods\VINCO` für das nächste Mal. Andersherum ist es genauso: Die alten Einstellungen werden einmal übernommen, was du danach in der alten Version änderst, kommt also nicht mit.

## Entfernen

Lösche bei geschlossenem Spiel aus dem Mod-Ordner:

- `VINCOHook.dll`
- den Ordner `VINCO`. Darin liegen deine Einstellungen und Logs; behalte eine Kopie, wenn du vielleicht zurückkommst
- unsere Lua-Mods in `scripts` ([die Liste](MOD-GUIDE.de.md))
- `VINCO-backups`, wenn du nicht mehr zurückgehen willst
