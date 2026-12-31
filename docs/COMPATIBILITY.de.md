# Mods, die für andere Loader gemacht sind
<!-- old names on purpose, whole file: it names the loaders those mods were made for -->

[← VINCØ](README.de.md) · [English](COMPATIBILITY.md) · **Deutsch** · [Español](COMPATIBILITY.es.md)

VINCØ sieht deinen Mod-Ordner durch und sagt bei jeder Datei, was sie ist. Manche Mods, die nicht für VINCØ gemacht sind, können laufen. Diese Seite sagt, welche, und was du mit den anderen tust.

> [!IMPORTANT]
> **Nichts davon wurde bisher im Spiel mit einer echten fremden Mod gesehen.** Alles hier wurde außerhalb des Spiels getestet, mit kleinen eigenen Plugins und Skripten, die nach denselben Funktionen fragen. Sichere deinen Spielstand, bevor du eine ausprobierst, und erzähl uns, was passiert ist.

## Kurz gesagt

| Was du hast | Läuft es? |
|---|---|
| Lua-Mod für VINCØ, in einem eigenen Ordner mit `main.lua` | ja, das ist die normale Art |
| Lua-Mod für ViceHook, in einem Ordner mit `main.lua` | ja, wenn VINCØ die Funktionen hat, die sie benutzt |
| Einzelnes Skript für VISE (`.luau` oder `.lua`) | ja, wenn VINCØ die Funktionen hat, die es benutzt |
| Plugin (`.asi`, `.dll`) für ViceHook, VISE oder ScriptHook VI | ja, wenn VINCØ die Funktionen hat, die es verlangt, und **erst nachdem du diese Datei eingeschaltet hast** |
| Erweiterung für Kerosene oder Riptide | nein: Sie braucht dieses Menü selbst |
| Lose Dateien des Spiels (`.rpf`, `.ytd`, `.yft` und so weiter) | nein: VINCØ ändert keine Dateien des Spiels |
| Alles für GTA V | nein: GTA VI ist innen ein anderes Spiel |
| 32-Bit-Plugin, .NET-Plugin, Plugin für einen anderen Prozessor | nein: Das Spiel kann es nicht laden |
| Ein anderer Loader, Hook oder ein anderes Menü | nein: Im Spiel kann nur ein Hook sein |

*MODS › Bibliothek › Für andere Loader gemacht* zeigt die Dateien, mit dem Grund, warum eine nicht läuft, und was du tun kannst. Lua-Skripte, die laufen, sind normale Mods und stehen in der Bibliothek unter *Alle Mods*.

## Wohin damit

- Lua-Mods mit Ordner: `mods\scripts\<Name>\`
- Einzelne Lua-Skripte: `mods\scripts\`
- Plugins: `mods\plugins\` oder direkt in `mods\`
- Nicht nach `mods\VINCO\plugins`: Dieser Ordner ist für Plugins, die für VINCØ gemacht sind; sie starten ohne Frage.

VINCØ sieht nach, wenn die Mods starten, wenn du *Alle Mods neu laden* wählst und wenn du *Neu nachsehen* wählst. Während du spielst, sieht es nicht nach. Es liest die Dateien und startet nichts, um herauszufinden, was sie sind.

## Lua-Skripte

Sie laufen im selben abgeschlossenen Raum wie jede Lua-Mod: keine Dateien deines PCs, keine anderen Programme, kein Internet. Zuerst kommt dieselbe Frage: was die Mod darf. Ein Skript, das scheitert, endet allein.

- Skripte für VISE dürfen in Luau geschrieben sein. VINCØ übersetzt die üblichen Teile davon. Steht etwas darin, das VINCØ nicht lesen kann, nennt es die Zeile.
- Für VISE gibt es: Takt und Warten, Log, Zeit, Funktionen des Spiels, Tasten und Maus, Ereignisse, Zeitgeber, Speicher und Zeichnen auf dem Bildschirm. Ein Gamepad wird nicht gelesen: Ein Skript macht mit seinen Tasten weiter.
- Für ViceHook gibt es: was die Seite [lua-api.md](lua-api.md) aufführt, und eine Schicht für Funktionen, die ViceHook hat und die bei VINCØ anders heißen, etwa das Zeichnen in `vh.draw` und `vh.key_pressed`.
- Ein Skript, das mehr braucht, wird nicht gestartet. Die Seite der Mod und das Log nennen, was fehlt.
- Was ein einzelnes Skript behält, liegt in `mods\scripts\.foreign\<Dateiname>\`.

## Plugins

**Plugins brauchen eine weitere Datei.** Sie ist nicht im Hauptdownload, weil nur wenige Spieler sie brauchen. Am 31. Dezember 2026 liegt sie noch nicht auf der Release-Seite: Windows Defender löscht sie, was ich für einen Fehlalarm halte, und sie kommt, wenn Microsoft sie freigegeben hat. Dann:

1. Lade `VINCO-<Version>-other-loaders.zip` von der [Release-Seite](https://github.com/BattleOnTheRock/VINCO/releases), neben der Haupt-Zip-Datei.
2. Kopiere ihren Ordner `mods` über deinen Mod-Ordner. Die Datei liegt dann in `mods\VINCO\foreign\ViceHook.dll`. Leg sie nicht direkt in `mods`: Dort wäre sie ein zweiter Hook, und VINCØ bleibt aus.
3. Das Spiel darf dabei laufen. Schalte dann das Plugin in der Liste ein.

Die Datei ist unser eigener Code. Sie heißt so, weil diese Plugins bei Windows danach fragen. Lua-Skripte, alle Mods von VINCØ und Plugins, die für VINCØ gemacht sind, laufen ohne sie. Die Einrichtung und die Liste sagen es, wenn sie fehlt.

**Ein Plugin ist ein Programm.** Es kann auf deinem PC alles, was du kannst: deine Dateien lesen, ändern und verschicken. VINCØ kann es nicht einsperren und nicht prüfen. Deshalb:

- Jedes Plugin für einen anderen Loader ist **aus**, bis du diese Datei einschaltest. VINCØ warnt dich vorher.
- Dein Ja gilt für diese eine Datei. Hat sie sich geändert, zum Beispiel nach einem Update, fragt VINCØ wieder.
- Stürzt ein Plugin beim Starten ab, wird es ausgeschaltet. Endet das Spiel gleich nach dem Start eines Plugins, ist es beim nächsten Mal aus, und die Liste sagt, warum. Nach drei Fehlern wird es ebenfalls ausgeschaltet.
- Hältst du beim Laden des Spiels die Rücktaste, oder gab es zwei Starts, die mit einem Absturz endeten, startet kein Plugin.
- Plugins starten nacheinander, mit einer Sekunde dazwischen, in der Reihenfolge, die du festgelegt hast. Eine neue Reihenfolge zählt ab dem nächsten Start des Spiels.

Einschalten geht, während du spielst. Ausschalten auch, aber nicht jedes Plugin lässt sich aus dem Speicher nehmen. Dann steht in der Liste *Schläft*: Nichts davon wird mehr aufgerufen, aber es bleibt im Speicher, bis das Spiel endet. Was ein Plugin im Spiel geändert hat, geht nicht von selbst zurück.

### Was VINCØ für sie hat

- **ViceHook**: Skripte und Warten, Funktionen des Spiels, Tasten und Maus, Zeichnen und Bilder, Hinweise, Ereignisse, Zeilen im Menü, Leute, Fahrzeuge, Waffen und Fahrzeugteile, Lesen des Speichers, das Log. Die Zeilen eines Plugins stehen in der Liste daneben.
- **VISE**: Takt, Skripte, Zeichnen, Tasten, Funktionen des Spiels, Ereignisse, Bilder und das Log.
- **ScriptHook VI**: Skripte, Funktionen des Spiels, Tasten, Takt, Hinweise, Bilder, Leute und das Log.

### Was VINCØ mit Absicht weglässt

- Eingriffe in den Code des Spiels, Schreiben in seinen Speicher und Änderungen an seinen Dateien. Gegen einen Fehler dort könnte VINCØ das Spiel nicht schützen.
- Funktionen der Online-Welt, die etwas verändern. VINCØ ist nur für den Storymodus.
- Zeichnen durch das Plugin selbst ins Bild des Spiels und Seiten im Pausemenü des Spiels.

Ein Plugin für ViceHook, das so etwas verlangt, wird nicht geladen, und die Liste nennt die Funktion. Ein Plugin für VISE oder ScriptHook VI bekommt auf seine Frage die Antwort „nicht unterstützt“ und muss selbst sagen, ob es weitermacht.

## Wenn etwas schiefgeht

1. Schalte das Plugin in der Liste aus. Startet das Spiel nicht mehr, halte beim Laden des Spiels die Rücktaste.
2. Hilft das nicht, nimm die Datei aus dem Mod-Ordner.
3. Sieh ins Log von VINCOHook (`mods\VINCO\logs`). Zeilen über Plugins beginnen mit `foreign plugin`, Zeilen über die Liste mit `VINCO: foreign mods:`.
4. Schreib uns Namen und Version der Mod und was in der Liste steht. Schick nicht die Mod selbst.

Was du zu jedem Plugin gesagt hast, steht in `mods\VINCO\VINCO_Foreign.txt`. Lösch die Datei, und jedes Plugin ist wieder aus.

## Für Autoren

Am besten ist eine Fassung für VINCØ: `sdk/vinco` für Plugins, [lua-api.md](lua-api.md) für Lua-Mods. Bei den anderen Schnittstellen richtet sich VINCØ nach den öffentlichen Kopfdateien und Dokumenten von ViceHook 0.9 bis 0.18 (Ethan Aldrich), VISE 0.8 und 0.9 (letilav0) und der Tabelle von ScriptHook VI, die beide beschreiben. `getHookVersion` antwortet 0.12.0. Der ganze Code hinter diesen Namen ist von VINCØ selbst.
