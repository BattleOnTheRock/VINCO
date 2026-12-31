# Fehlersuche und häufige Fragen

[← VINCØ](README.de.md) · [English](TROUBLESHOOTING.md) · **Deutsch** · [Español](TROUBLESHOOTING.es.md)

Wo die Logs sind, was du zuerst versuchst, und kurze Antworten auf häufige Fragen.

## Logs und Fehlersuche

Jeder Spielstart schreibt neue Logs nach `mods\VINCO\logs`, mit der Startzeit im Namen: `VINCOHook_<Datum>_<Zeit>.log`, `VINCO_Discovery_…` und andere. Geht etwas nicht, schau zuerst in das neueste `VINCOHook_…` und hänge es an ein **[Issue](https://github.com/BattleOnTheRock/VINCO/issues)**. *OPTIONEN › Über › Für Fehlerbericht kopieren* legt Versionen, Build des Spiels und Layer in die Zwischenablage.

**Sieh ein Log durch, bevor du es anhängst: Issues sind öffentlich.** In Pfaden darin steht `<user>` statt deines Windows-Namens. Die Namen der anderen Ordner bleiben, und fremde Lua-Mods schreiben, was sie wollen. Die eigenen Dateien deines Layers, etwa `crashes.log` von VODKA, sind nicht von uns; dort kann dein Name gut in einem Pfad stehen.

- **Das Menü geht nicht auf:** `VINCOHook.dll` muss im Mod-Ordner deines Layers liegen, der Ordner `VINCO` daneben, und der Layer muss Mods eingeschaltet haben. Das Log sagt, welcher Build des Spiels gefunden wurde; es muss 1794606036 sein. Gibt es gar kein neues Log, hat der Layer `VINCOHook.dll` nicht geladen.
- **Du hast die Lizenz nicht akzeptiert:** Dann bleiben Menü und Mods aus. Die Menütaste (F4, oder **B** auf Tastaturen ohne F-Tasten) zeigt das Fenster wieder.
- **Eine Meldung beim Start:**

  | Es steht da | Was du tust |
  |---|---|
  | die alte Version war schneller | das Spiel noch einmal starten. Dieser Start hat nur die alte Version abgeschaltet |
  | in diesem Spiel läuft schon ein anderer Hook (`ViceHook.dll`) | es kann nur einen geben: Nimm einen der beiden aus dem Mod-Ordner <!-- old names on purpose --> |
  | neben `VINCOHook.dll` fehlt der Ordner `VINCO` | den ganzen Ordner `mods` des Downloads noch einmal kopieren |
  | `VINCOHook.dll` und `VINCO.asi` sind aus verschiedenen Versionen | dasselbe: den ganzen Ordner kopieren, nicht einzelne Dateien |
  | ein Plugin wurde für diesen Hook gemacht und kann ohne ihn nicht laufen | sieh in *MODS › Bibliothek › Für andere Loader gemacht* nach, ob es mit VINCØ laufen kann, siehe [INSTALL.de.md](INSTALL.de.md#andere-hooks-und-plugins) |

- **Eine Zeile tut nichts:** Viele [Lab]-Zeilen sind ungetestet; im Log steht, was das Spiel geantwortet hat.
- **Eine Funktion des Spiels stürzte ab:** VINCOHook fängt den Fehler ab und ruft diese Funktion nach drei Fehlern hintereinander in dieser Sitzung nicht mehr auf. Das Log nennt die Funktion und die Stelle.
- **Das Menü ist mitten im Spiel weg:** Eine Meldung nennt die Taste, die es neu lädt (Einfg). Bitte schick das Log.
- **Das Spiel ist abgestürzt:** Gibt es eine Datei `VINCO_crash_…` in `mods\VINCO\logs`, hänge sie bitte zusammen mit dem Log an; *OPTIONEN › Über › Diagnose und Zurücksetzen* zeigt sie. Ältere Versionen kamen unter VODKA nie dazu, eine zu schreiben. 1.0.0 macht es anders; ob das klappt, kann nur ein echter Absturz zeigen. Dein Layer hat vielleicht eine eigene Absturzdatei; bei VODKA heißt sie `crashes.log`.
- **Das Spiel stürzt immer wieder ab, und du weißt nicht, welche Mod es ist:** *OPTIONEN › Über › Welche Mod lässt das Spiel abstürzen?* sucht sie mit dir. Es schaltet die Hälfte unserer Mods aus, du spielst und sagst, wie es war, dann die Hälfte vom Rest, bis eine übrig ist oder zwei, die nur zusammen abstürzen. Deine eigene Auswahl kommt genau so zurück, auch wenn ein Absturz die Suche abbricht. Fremde Mods werden dabei nur genannt. Für den Anfang musst du einmal ins Spiel kommen; endet das Spiel immer, bevor das Menü aufgeht, halte beim Laden die Rücktaste: Dann bleiben die fremden Mods aus. Im Test.
- **Der letzte Start ging nicht gut aus:** Ist das Spiel nach wenigen Minuten abgestürzt oder nie bis in die Stadt gekommen, sagt der Startbildschirm das beim nächsten Start und fragt: *Wie immer* oder *Diesmal ohne Mods*. Ohne Mods bleiben unsere und die von anderen für diesen einen Start aus; deine Schalter, Einstellungen und dein Fortschritt bleiben, wie sie sind, und *MODS › Bibliothek* startet sie auch früher, wenn du magst. Im Test.
- **Eine Lua-Mod tut nichts oder zeigt einen Fehler:** *MODS › Bibliothek › Probleme* nennt sie. Solange Labs gesperrt ist oder eine alte Einzelmod derselben Art an ist, bleibt ein Teil von *Better Life* aus.
- **Eine Zeile ist grau:** Ihre Beschreibung sagt, warum, zum Beispiel ein anderer Build des Spiels, gesperrte Labs oder nichts gefunden, worauf sie wirken kann.
- **Deine Einstellungen sind nach einem Update von 0.10.0 oder älter weg:** Sie werden beim ersten Start von 1.0.0 kopiert. Das Log sagt, was übernommen wurde; die alten Dateien liegen noch in `mods`.
- **„VINCØ kann nicht in seinen Ordner schreiben“:** Dann bleibt keine Einstellung erhalten. Der Ordner `mods` ist schreibgeschützt, oder das Spiel liegt in einem Ordner, den Windows bewacht, etwa `C:\Program Files`. Nimm den Schreibschutz in den Eigenschaften des Ordners heraus, oder verschieb das Spiel in einen anderen Ordner. Auch ein Virenscanner, der Ordner bewacht, kann der Grund sein.
- **Nach einem Update ging etwas schief:** Geh mit `install-vinco.ps1 -Rollback` zurück ([INSTALL.de.md](INSTALL.de.md#zurückgehen)).

Was bekanntermaßen nicht funktioniert, steht in [KNOWN-ISSUES.de.md](KNOWN-ISSUES.de.md).

## Häufige Fragen

**Welche Version des Spiels?** Build 1.0.2.1 von GTA VI am PC, Storymodus. Auf anderen Builds sagt das Menü es und schaltet ab, was es nicht prüfen kann.

**Brauche ich einen Layer?** Ja. VINCØ läuft in einem Layer, der das Spiel am PC startet und Mods aus einem Ordner lädt, siehe [INSTALL.de.md](INSTALL.de.md#voraussetzungen).

**Geht es online?** Nein. VINCØ ist nur für den Einzelspieler.

**Welche Version soll ich nehmen?** Die neueste, [1.1](https://github.com/BattleOnTheRock/VINCO/releases/tag/v1.1.0). Sie ist nicht fertig, rechne also mit Fehlern. Alle Versionen davor sind veraltet und überholt: Für sie gibt es keine Korrekturen mehr, und wir raten deutlich davon ab, sie weiter zu benutzen. Wie du eine ersetzt, steht in [INSTALL.de.md](INSTALL.de.md#aktualisieren).

**Ist es für meinen Spielstand sicher?** Zeilen, die den Rest des Durchgangs verändern können, sind als *riskant* markiert und fragen vorher; das Menü warnt, wenn das Spiel speichert, während Lua-Mods an sind. Behalte eine Kopie deines Spielstands, bevor du Lab-Zeilen oder neue Mods ausprobierst.

**Schickt es etwas ins Internet?** Nur wenn du willst. Es sind zwei Dinge: eine Suche nach Updates, die anfangs aus ist, und kurze Berichte über Fehler, nur nach deinem Ja. Siehe [Datenschutz und Sicherheit](README.de.md#datenschutz-und-sicherheit).

**Warum sind die meisten Mods als ungetestet markiert?** Sie bestehen die automatischen Tests, aber noch niemand hat ihnen im Spiel lange zugesehen. Das sagt die Marke; sie verschwindet, wenn jemand gesehen hat, dass es geht.

**Kann ich eigene oder fremde Lua-Mods benutzen?** Ja: ein Ordner in `mods\scripts` mit `main.lua` und `manifest.ini`. Wie man eine schreibt (auf Englisch): [lua-api.md](lua-api.md).

**Kann ich andere `.asi`-Plugins benutzen?** Die für VINCØ gemachten, in `mods\VINCO\plugins`. Die für ViceHook, VISE oder ScriptHook VI können mit 1.1 laufen, wenn VINCØ die Funktionen hat, die sie verlangen; sie brauchen eine weitere Datei, die es noch nicht gibt: [COMPATIBILITY.de.md](COMPATIBILITY.de.md#plugins).

**Kostet es etwas?** Nein. Wenn du dafür bezahlt hast, wurdest du betrogen.

**Darf ich es auf meinem Server benutzen, verkaufen oder hinter eine Bezahlschranke stellen?** Nicht ohne Erlaubnis: Die [Lizenz](../LICENSE.md) schließt jede kommerzielle Nutzung aus. [In einfachen Worten](../LICENSE-EXPLAINED.md), mit Beispielen und wie du fragst.

**Darf ich es in Videos und Streams zeigen?** Ja, auch wenn du mit der Werbung der Plattform Geld verdienst.
