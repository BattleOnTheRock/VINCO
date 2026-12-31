# VINCØ benutzen

[← VINCØ](README.de.md) · [English](USING.md) · **Deutsch** · [Español](USING.es.md)

Die Tasten, wie das Menü funktioniert, die Mod-Bibliothek und was *Lab* und *riskant* heißen.

## Steuerung

| Taste | Maus | |
|---|---|---|
| **F4** oder **B** | | Menü öffnen / schließen (beim Schließen bekommt das Spiel Maus und Tastatur zurück). **B** ist die zweite Taste, für Tastaturen ohne F-Tasten oder mit F-Tasten hinter Fn; ändere sie oder lass sie weg, und auch F4 lässt sich ändern (eine von beiden bleibt immer): *OPTIONEN › Menü › Tasten für Menüzeilen, zweite Menütasten › Menü öffnen / schließen* |
| | Klick | eine Gruppe, einen Reiter oder eine Zeile wählen; einen Schalter oder Knopf einer Zeile drücken |
| | Mausrad, Bildlaufleiste | in Listen blättern |
| Num 8 / Num 2 | | bewegen |
| Num 4 / Num 6 | Pfeile am Wert | einen Wert ändern |
| Num 5 | | wählen / ausführen |
| Num 0 / Esc | | zurück |
| Bild auf / Bild ab | | vorige / nächste Gruppe |
| Num 7 / Num 9 | | voriger / nächster Reiter in einer Gruppe |
| Num . | | das nächste Feld einer zusammengelegten Zeile (mehrere Knöpfe oder Werte auf einer Linie); sonst die zweite Aktion |
| Num + | | die Zeile an *START* anheften oder wieder abnehmen |
| Num - | | eine eigene Taste für diese Zeile, die sie bei geschlossenem Menü ausführt |
| Num * | | Arbeitsbereiche (Auswahl) |
| Num / | | alle Zeilen durchsuchen |
| Einfg | | das Menü und alle Plugins neu laden, ohne Neustart des Spiels |

**Kein Ziffernblock?** Jede Menütaste hat eine zweite: Normalerweise bewegen und ändern die Pfeiltasten, Enter wählt, und die Rücktaste geht zurück. Alle lassen sich ändern: *OPTIONEN › Menü › Tasten für Menüzeilen, zweite Menütasten*. Für die Tasten des Ziffernblocks lass die Num-Taste (NumLock) an.

**Das Handy:** Unsere Apps öffnen sich mit einer eigenen Taste, solange du zu Fuß bist (*ICH › Sicht › Taste für Handy-Apps*). Pfeile oder Maus wählen, Enter öffnet, die Rücktaste geht zurück, **Q** und **E** wechseln den Reiter, das Mausrad blättert, Esc steckt es weg.

**Erster Start:** VINCØ zeigt einmal seine [Lizenz](../LICENSE.md). Menü und Mods funktionieren, sobald du sie akzeptierst.

## Das Menü benutzen

- **Wo es funktioniert:** überall im Storymodus, zu Fuß, im Fahrzeug, in Missionen und im **Pausemenü** des Spiels. Wenn der Bildzähler des Spiels stehen bleibt (Pausemenü), hält VINCOHook das Menü nach der normalen Uhr am Laufen, sodass du auch in der Pause Einstellungen ändern kannst.
- **Das Spiel läuft weiter**, solange das Menü offen ist: Das Öffnen hält es nicht an. Das Menü nimmt in dieser Zeit Maus und Tastatur (kein Umsehen, keine Tasten des Spiels); **F4** schließt es und gibt beides zurück.
- **Aufbau:** oben zehn Gruppen als Reiter (*START*, *ICH*, *INVENTAR*, *FAHRZEUG*, *REISEN*, *LEUTE*, *WELT*, *MODS*, *FORSCHUNG*, *OPTIONEN*), links die Seiten der Gruppe, darunter die Schnellumschaltung, die Studios, die Mini-Leiste, der Logger und Labs, in der Mitte die Abschnitte der Seite als Karten in zwei Spalten, und rechts ein Feld mit der Beschreibung der Zeile, ihrem Stand, Schildchen für LAB, RISKANT und eine Rückfrage, und wo die Zeile früher war. Verwandte Zeilen teilen sich eine Linie. *START* zeigt, was an ist, deine angehefteten Zeilen (Num +) und die zuletzt benutzten.
- **Designs:** *OPTIONEN › Designs* zeigt jedes Design, das die Anzeigen haben können. Ein Klick gibt allen dasselbe, und darunter wählst du einzeln: Tacho, Navigation, Fadenkreuz, Meldungen, das Menü und die Pausenseite. *Zurück zu meinen Designs* nimmt zurück, was du seit dem Öffnen der Seite geändert hast. Auch die Einrichtung hat so eine Seite: *Wie soll es aussehen?* (Nur außerhalb des Spiels getestet.)
- **Anderes Aussehen:** *OPTIONEN › Menü › Menü-Aussehen*. *Modern* ist das hier beschriebene. *Studio* und *Klassisch* haben die Gruppen links und die Seiten als Reiter über der Seite. Das Aussehen ändert keine Funktion, keine Taste und keine gespeicherte Einstellung.
- **Labs:** Experimentelle Zeilen sind gesperrt, bis *OPTIONEN › Labs › Experimentelle Funktionen* AN ist (siehe [Labs und riskante Zeilen](#labs-und-riskante-zeilen)).
- **Die Einrichtung vor dem Spiel** fragt, welche Art von Spiel du willst: *Mehr zu tun*, *Chaos*, *Tiefe und Rollenspiel*, *Wahl der Macher* oder *Nur das Menü*. Das Leben kann auch ganz von vorn beginnen, ohne Zuhause, Auto, Führerschein und Konto. Geld, Autos und Häuser des Spiels bleiben, wie sie sind. Auf Wunsch zeigt sie dir auch deine Tasten auf einem Bild.
- **Was ist neu:** Der Knopf auf der ersten Seite vor dem Spiel öffnet ein kleines Fenster mit dem Neuen dieser Version und einem zweiten Reiter mit dem, was geplant ist. Klick auf eine Zeile, um mehr zu lesen; das x oder Esc schließt das Fenster und sonst nichts. Nach einem Update kommt es einmal von selbst, und bis du in der neuen Version durch die Einrichtung gegangen bist, bittet dich eine Zeile auf der ersten Seite darum: Ein Klick darauf startet sie. (Nur außerhalb des Spiels getestet.)
- **Einstellungen bleiben:** *OPTIONEN › System › Gespeicherte Einstellungen › SPEICHERN* sichert jeden Schalter und jede Auswahl; die Farben des Menüs und *Labs und Spawnen freigeschaltet lassen* werden sofort gespeichert. Die Dateien (`VINCO_*.ini`) liegen in `mods\VINCO`.
- **Lua-Mods** können eigene Seiten und Tasten mitbringen; ihre Tasten gehen bei geschlossenem Menü. Die Mods liegen in `mods\scripts`, jede in einem eigenen Ordner. *MODS › Bibliothek* schaltet jede Mod sofort ein oder aus (gemerkt in `VINCO_LuaMods.ini`).
- **Der Mod-Manager (im Test, 2026-12-30):** *MODS › Bibliothek* hat drei Spalten. Links die Übersicht: alle Mods, was eingeschaltet ist, Favoriten, Probleme und die Kategorien. In der Mitte deine Mods, als Liste oder als Karten, sortiert nach Kategorie, Name, laufenden oder Favoriten, mit einer Suche (NUM /). Rechts die gewählte: ein Bild, was sie tut, ihr Schalter und ein Knopf für ihre Einstellungen, der alle ihre Seiten mit Werten, Tasten und Log öffnet. Dort steht auch, was die Mod braucht, womit sie mehr kann und wer sie braucht, jeweils mit einem Schalter, und es kommt eine Frage, bevor du etwas ausschaltest, das andere benutzen.
- **Links unter den Kategorien** stehen *Ladereihenfolge*, *Profile*, *Für andere Loader gemacht* und *Prüfung und Werkzeuge*. *Better Life* öffnet sich als Bereiche mit seinen Teilen; *Jedes Teil einzeln* führt die Teile wie Mods auf. Eine Mod zeigt ihr eigenes Bild, wenn `preview.png` in ihrem Ordner liegt. *Bisherige Ansicht dieser Seite* bringt die Seite von vorher zurück.
- **Reihenfolge, Profile und Prüfung:** *Ladereihenfolge* nummeriert die eingeschalteten Mods: Nummer 1 wird zuerst geladen, ist in jedem Takt zuerst dran und hört ein Ereignis zuerst. Zieh eine Zeile, nimm die Pfeile, oder klick eine Nummer an und tipp eine andere. Es zählt ab dem nächsten Laden, oder sofort mit *Neu laden*. Was eine Mod braucht, wird immer vor ihr geladen; die Zeile sagt es. *Zurück zur normalen Ladereihenfolge* sortiert wieder nach den Namen der Ordner. *Profile* schalten Mods, Teile und Einstellungen auf einmal, sagen vorher, was sich ändert, und lassen sich zurücknehmen; *Prüfung und Werkzeuge* nennt gescheiterte Mods, Fehlendes und doppelt belegte Tasten und schreibt einen Bericht ohne private Pfade. Die beiden bisherigen Seiten bleiben: *OPTIONEN › Menü › Mod-Bibliothek › Klassisch* macht sie sofort wieder zu Reitern. Neu ist auch ein ruhiger Farbsatz für das ganze Menü: *OPTIONEN › Menü › Menü-Skin › Schiefer*.
- **Eingebaute Mods (im Test):** Diese Version bringt dreiunddreißig Lua-Mods in `mods\scripts` mit, alle **aus**, bis du sie in *MODS › Bibliothek* einschaltest. Zweiunddreißig sind einzelne Mods, die letzte ist das Paket *Better Life* mit einem Schalter für jeden seiner 59 Teile. Jede Mod hat ihr eigenes Panel (Zustand, Einstellungen, änderbare Tasten) und eine Anleitung Schritt für Schritt auf einer Karte im Spiel, die wartet, bis du jeden Schritt gemacht hast (NUM . geht weiter). Was jede tut: [MOD-GUIDE.de.md](MOD-GUIDE.de.md). **Alle Lua-Mods sind im Test**, sie können also anders funktionieren als beschrieben; bitte melde, was du siehst.
- **Studios:** *Studio* links im Menü (beim Aussehen *Studio* und *Klassisch* oben) öffnet fünf Editoren über den ganzen Bildschirm: Fahrzeug, Waffe, Figur mit Kleiderschrank, und den Betrachter für Leute, Tiere, Objekte, Fahrzeuge und Waffen.
- **Eine Taste für jede Zeile:** Num - auf einer Zeile, dann die Taste, auch mit Strg, Alt oder Umschalt. Zeilen, die vorher fragen oder deinen Spielstand ändern können, werden abgelehnt.
- **Sprache:** *OPTIONEN › Menü › Sprache*: Englisch, Deutsch oder Spanisch, und jede andere Sprache, für die du eine Textdatei in den Ordner `lang` legst: [TRANSLATING.md](TRANSLATING.md) (auf Englisch). Das Spanische hat noch kein Muttersprachler geprüft, und einige Meldungen gibt es nur auf Englisch.

## Größere Dinge und wo sie sind

Das Menü selbst erklärt jede Zeile: Wähl sie, und das Feld rechts sagt, was sie tut, was sie braucht und was bekannt ist. Num / durchsucht alle Zeilen nach dem Namen. Das hier braucht mehr als einen Schritt:

| Was | Wo | Wie |
|---|---|---|
| Die Anleitung einer Mod | *MODS › Bibliothek*, die Mod, *Einstellungen öffnen* | Die Anleitung steht auf der eigenen Seite der Mod, dazu ihre Tasten und Einstellungen. Eine Taste ohne Buchstaben ist frei: Such dir dort eine aus. |
| Autopilot | *REISEN › Gehe zu* | Setz einen Wegpunkt auf der Karte, dann *Wegpunkt der Karte › AUTOPILOT*. *Autopilot: herumfahren* fährt irgendwohin. Mit W oder S hast du das Lenkrad wieder. |
| Sanft fahren mit der Tastatur | *FAHRZEUG › Fahrverhalten* | Wähl Leicht, Mittel oder Stark. Nur Autos und Motorräder. Anfangs aus. |
| Feuerarten | *INVENTAR › Waffen* | Schalte *Feuerarten* ein, geh auf *Nächste Feuerart* und gib der Zeile mit Num - eine Taste. Jede Waffe merkt sich ihre eigene. |
| Aufkleber auf deinem Auto | *FAHRZEUG › Werkstatt* | Setz dich ins Auto, wähl den Platz und geh mit - und + durch die Aufkleber. *Aufkleber: Bild am Auto* öffnet das Studio. |
| Liste der Orte auf der Weltkarte | *ICH › Sicht › Orte auf der Weltkarte › Mit eigener Liste* | Klick auf der Karte des Pausemenüs eine Art an, um sie zu zeigen oder zu verstecken. Braucht *Better Life › Kartenmarker*. |
| Läden, Geldautomaten und andere Bildschirme von uns | *ICH › Sicht › Bildschirme der Mods* | Ein Schalter für alle, einer für jede Art. *Ladenfenster* bestimmt, wie groß sie sind. |
| Schnee `[Lab]` | *WELT › Zeit & Wetter* | Schalte *Labs* ein, dann wähl *Schnee am Boden* und *Schneefall*. |
| Einen Spielstand zurücklegen | *OPTIONEN › System › Spielstände* | Die Seite zeigt die Kopien und sagt Schritt für Schritt, wie du eine von Hand zurücklegst. |
| Welche Mod lässt das Spiel abstürzen? | *OPTIONEN › Über* | Die Suche schaltet die Hälfte der Mods aus, du spielst und sagst, ob es abgestürzt ist, bis eine Mod übrig ist. |

## Labs und riskante Zeilen

Zeilen mit **[Lab]** sind Versuche. Sie bleiben gesperrt, bis *OPTIONEN › Labs › Experimentelle Funktionen* AN ist. Viele davon sind im Spiel noch nicht bestätigt; die Beschreibung sagt, was jede Zeile aufruft und was bekannt ist.

**Spiel zuerst die Story.** Am besten zu 100 %: Manche Mods benutzen Orte der Story, zum Beispiel ein Zuhause oder ein Büro, und das kann einer Mission in die Quere kommen. Die erste Seite der Einrichtung hat einen Knopf, der deine Spielstände sichert, und hast du ihn nicht gedrückt, macht die Einrichtung diese Sicherung selbst, bevor sie etwas ändert. Die Kopien liegen im eigenen Ordner von VINCØ, mit einem Zettel, wohin sie gehören; die erste wird nie gelöscht.

Zeilen, die den Rest deines Durchgangs verändern können, sind als **riskant** markiert: Geld (Brieftasche und Bank), Essen und Getränke auffüllen, Stand der Story und Beziehungen, Missionszeiten und Mission scheitern lassen, das Aufdecken der Karte, Einrichtung von Innenräumen, eine andere Person werden, die Hulk-Form und der Figurentausch, das Freischalten der Uniformteile im Kleiderschrank, das Eintragen eines eigenen Fahrzeugs, die drei Polizeiauto-Zeilen (*Polizei-Aussehen für dieses Auto*, *Dieses Polizeiauto behalten* und *Polizeiauto zu meinem machen*), Teile ohne Prüfung des Umbausatzes, *Welt-KI einfrieren*, *Bürgerkrieg* und die Garagenzeilen (10 Plätze, kopieren und entfernen). Eine riskante Zeile hat eine rote Linie darunter, ein rotes Feld in der Beschreibung und eine Rückfrage. **Sichere deinen Spielstand, bevor du sie ausprobierst.** Die Garagenzeilen kopieren den Ordner mit den Spielständen selbst, bevor sie schreiben.
