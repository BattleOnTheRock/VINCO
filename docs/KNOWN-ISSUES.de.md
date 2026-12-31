# Bekannte Probleme und offene Arbeiten

[← VINCØ](README.de.md) · [English](KNOWN-ISSUES.md) · **Deutsch** · [Español](KNOWN-ISSUES.es.md)

Was nicht geht, was nicht fertig ist und was noch niemand im Spiel hat funktionieren sehen. Geprüft für 1.0.0 am 2026-12-24 und am 2026-12-30 auf den Stand von 1.1 gebracht. Was hier „nach 1.0.0“ behoben ist, ist in 1.1 behoben.

> [!IMPORTANT]
> **1.0.0 läuft mit einem neuen Programm.** Hook, Loader, Zeichnung, die Lua-Umgebung und viele Teile des Menüs wurden für diese Version neu geschrieben. Sie bestehen die Tests außerhalb des Spiels. **Ein vollständiger Lauf des fertigen Programms am 2026-12-24: 5.718 Prüfungen bestanden, 31 gescheitert, bei 257 muss ein Mensch das Bild ansehen, 21 ausgelassen.** Er dauerte etwa zweieinhalb Stunden und stürzte nicht ab. Was diese Seite und das Menü bestätigt oder gemessen nennen, wurde mit den Versionen davor gesehen, bis zu den Testbuilds vom Dezember 2026, wo nicht 2026-12-24 dabeisteht.

## Was bekanntermaßen nicht geht

| Zeile oder Idee | Stand |
|---|---|
| Plugins (`.asi`) für ViceHook, VISE oder ScriptHook VI | laufen nicht mit 1.0.0. Mit 1.1 können sie laufen, wenn VINCØ die Funktionen hat, die sie verlangen (im Test: außerhalb des Spiels geprüft, im Spiel lief noch kein echtes). Jedes ist aus, bis du es in *MODS › Bibliothek › Für andere Loader gemacht* einschaltest. Siehe [COMPATIBILITY.de.md](COMPATIBILITY.de.md) |
| Waffenschaden, zweiter Weg [Lab] | keine Wirkung (gemessen am 2026-12-22); die normale Zeile *Waffenschaden* geht, aus 15 Lebenspunkten Schaden wurden 107 bei x5 |
| Arten der eigenen Kartensymbole des Spiels | lassen sich nicht verstecken. Das Spiel nimmt den Auftrag für jede Art an, aber seine Karte bleibt gleich (11 Arten geschaltet am 2026-12-30). Unsere eigene Liste und unsere eigenen Symbole sind nicht betroffen |
| *Läden und Schalter*: leere Tresen | am 2026-12-30 stand niemand am Tresen von *Vetiver Minimarket* und des *Grayson Motel*, und hin und wieder war auch ein anderer eine Weile leer. Bei Caminos Associates fehlte der Makler. Dann gibt es dort keine Bedienung |
| Aufzüge des Spiels | gehen nicht auf, die Stockwerke darüber sind so also nicht zu erreichen |
| Polizeiwache von Hamlet: die Garage | dort ist noch niemand hineingekommen. Die Türen für Gefangene und die Asservatenkammer gehen |
| Verletzt bei der eigenen Verhaftung | ein Polizist kniet neben dir und hilft; dass dich danach der Rettungswagen erreicht, wurde noch nicht gesehen |
| Polizisten des Spiels | bei drei Sternen haben sie in unseren Messungen nie von selbst eine Straße gesperrt. Straßensperren und Nagelbänder sind von uns |
| Radiosender wählen | entfernt: keine funktionierende Funktion des Spiels gefunden |
| Schnee [Lab] | am 2026-12-20 entfernt, weil das Spiel stattdessen Hagel zeichnete. In 1.1 ist er wieder da, mit der Schneedecke, die das Spiel hat, aber nie zeigt. Weit weg bleiben die Wälder grün, und bei Tag sind die Flocken klein und etwas grau |
| Tornado von *Chaos* und *Sturmsaison* | er wird über das Bild des Spiels gezeichnet, wie alles, was eine Mod zeichnet. Darum liegt er vor dir und vor Häusern, die vor ihm stehen |
| Waffenwerkstatt: Oberflächen | manche Oberflächen lehnt das Spiel ab, zum Beispiel bei der AdB PD-90 (gemessen am 2026-12-28). Die Werkstatt sagt es. Den Grund suchen wir noch |
| *Städtische Dienste*: der Weg zum Streifenwagen | nach einer Verhaftung kannst du unterwegs einmal etwa zwei Sekunden stehen bleiben (2 von 3 Wegen am 2026-12-28), dann geht es weiter |
| Nach einer Verhaftung durch das Spiel | behält das Spiel seine Kamera bis zu einer halben Minute, nachdem du frei bist (28 Sekunden am 2026-12-28) |
| Gesicht und Kopfform | bräuchte einen Eingriff in den laufenden Code des Spiels; nicht gebaut |
| Echter Spiegel | geht seit dem 2026-12-22 (das Auto hinter dir war zu sehen, wo es sein musste, und auf der Fahrt blieb er gerade und an seinem Platz). Am 2026-12-24 vom automatischen Test nachgemessen: auf der Fahrt im Schnitt 0,02 Grad schief, höchstens 0,41. Es ist eine Raytracing-Spiegelung des Spiels, Raytracing muss also an sein. In der Innenansicht gibt es keinen. Ein flacher Spiegel zeigt wahre Größen: Ein Auto, das näher als etwa 17 m hinter dir ist, liegt bei normaler Größe unter seinem Rand; der gewölbte Spiegel zeigt mehr. Eine niedrige Decke oder ein Lastwagen im Weg nimmt ihn weg. Das breite Glas ist ein Objekt des Spiels aus zwei Stücken, und die Kante dazwischen kann als Schnitt in der Mitte zu sehen sein; warum das Spiel die Hälften getrennt zeichnet, wissen wir noch nicht. *Rückspiegel-Bild › Gezeichnete Ansicht* braucht nichts davon |
| Rückfahrkamera als kleines Bild | kein Spiegelglas hat sie je gezeigt, auch am 2026-12-24 nicht; stattdessen dreht sich die ganze Sicht, egal welches Bild gewählt ist, und das geht |
| Ein Auto, das du gerade benutzt und gelöscht hast | stand im Test vom 2026-12-22 etwa alle 30 Sekunden wieder an derselben Stelle; sehr wahrscheinlich holt das Spiel dein letztes Auto zurück. Fahr ein anderes Auto oder lösch es noch einmal |
| *Körpergefühl*: die schwankende Sicht | war in den Tests vom 2026-12-22 nicht zu sehen und mit einem anderen Kamerawackeln am 2026-12-24 auch nicht. In 1.1 gelöst: Die Mod dreht die Sicht selbst ein wenig, und im Test vom 2026-12-25 war es außer Atem, frierend, überhitzt und betrunken zu sehen. Nur zu Fuß, nicht im Auto. Schweiß, nasse Kleidung, Blut und Herzschlag gehen |
| *Bürgerkrieg* | die Truppen bleiben, wenn das Menü während eines Krieges neu geladen wird; schalte den Krieg vorher aus |
| Die Studios | ein Studio bleibt offen, wenn währenddessen eine Zwischensequenz beginnt. Auch das Aussteigen, während eine Variante des Autos ausprobiert wird, ist nicht abgefangen |
| Anzeigen auf anderen Bildschirmen | Widgets, Panels und Handy sind für 16:9 angeordnet |
| *Fahrten*: das Taxi | ein Taxi kann dich immer noch verfehlen: Am Morgen des 2026-12-24 wurden zwei Taxis, gerufen neben einer Straße mit Mittelstreifen, einmal näher zu dir gesetzt und kamen trotzdem nicht innerhalb von 78 Sekunden. Dann gibt die Mod auf, und du zahlst nichts. Seitdem fahren sie flotter, und das eine Taxi, das am selben Abend mit dieser Version gerufen wurde, kam an, nachdem es einmal näher gesetzt worden war |
| *Autohandel*: das Auto, das dir gebracht wird | kann in 1.0.0 auf einem vollen Parkplatz auf einem anderen Auto landen (gesehen am 2026-12-24); lass es dir an eine offene Straße bringen. Nach 1.0.0 behoben und nur außerhalb des Spiels getestet: Es sucht zuerst einen freien Platz und wartet bis zu drei Minuten auf dem Hof, wenn keiner da ist. *Hinterzimmer*, *Markt-Apps*, *Große Dinger*, *Stadtjobs*, *Crew*, *Luftdienst*, *Hierher zurück*, *Partner*, *Straßenrennen*, *Arbeit* und *Polizeidienst* machen es genauso. Sie sehen Fahrzeuge und Leute, keine Wände und keine Gegenstände |
| *Städtische Dienste*: der Streifenwagen für andere | der Streifenwagen, der jemanden abholt, kam am 2026-12-24 nicht: Er fuhr 186 m entfernt neben einer Straße mit Mittelstreifen los, blieb zweimal stecken und gab auf. Seit den Testbuilds vom 2026-12-22 und 2026-12-23 hat ihn niemand mehr funktionieren sehen. Nach 1.0.0 behoben und nur außerhalb des Spiels getestet: Er startet näher und wird näher gesetzt, wenn seine Straße wegführt. Der, der dich in *Verhaftung als Szene* abholt, kam am 2026-12-24 |
| *Hinterzimmer*: das Auto, das du kaufst | stand in 1.0.0 um 13 Grad schief zur Straße (2026-12-24). Nach 1.0.0 behoben und nur außerhalb des Spiels getestet: Ein Auto, das schief steht, bekommt einen anderen Platz |
| *Crew*: ihr eigenes Auto | in 1.0.0 wird dem Fahrer nur einmal gesagt, dass er dir folgen soll, das Auto kann also ganz zurückbleiben. Nach 1.0.0 behoben und nur außerhalb des Spiels getestet: Es wird ihm unterwegs noch einmal gesagt |
| *Crew* und *Partner*: die Maschinenpistole | ist in 1.0.0 ein taktisches Gewehr. Nach 1.0.0 behoben: eine Vom Feuer VF5 |
| Leute mit erhobenen Händen | in 1.0.0 lässt das Spiel die Hände nach 20 Sekunden sinken, egal was eine Mod verlangt hat (gemessen am 2026-12-25). Nach 1.0.0 behoben: Sie bekommen es vorher noch einmal gesagt |
| Namen auf der Weltkarte | die Namen stehen, wo sie sollen, aber in 1.0.0 liegen manche über den Reitern, dem Geld und den Tastenhinweisen der Kartenseite des Spiels, und die Countys stehen zweimal da, weil das Spiel sie auch schreibt (Bilder vom 2026-12-24). Nach 1.0.0 behoben und nur außerhalb des Spiels getestet: Namen verblassen vor diesen Stellen, und was das Spiel selbst schreibt, wird weggelassen. Noch offen: Ein Name kann über dem Feld liegen, das einen Marker beschreibt, weil das Spiel nicht sagt, wo dieses Feld ist |
| Einen älteren Spielstand laden, nachdem du bei einer Mod etwas gekauft hast | gibt dir in 1.0.0 das Geld zurück und lässt dir die Sache: Auto, Wohnung, Münzen oder Waren. Nach 1.0.0 behoben und nur außerhalb des Spiels getestet: VINCØ merkt sich die Daten aller Mods zu jedem Spielstand und holt sie zurück, wenn du ihn lädst (*OPTIONEN › System › Mods folgen deinen Spielständen*). Ist nicht sicher, welche Daten dazugehören, wirst du einmal gefragt. Einen Spielstand von vor dieser Änderung oder ohne VINCØ kennt es nicht: Dann behalten die Mods, was sie haben, und die, die etwas verkaufen, fragen, machen es rückgängig oder zahlen dafür. Ob ein echtes Laden erkannt wird, zeigt sich nur im Spiel. Einstellungen und Tasten der Mods gehen nie zurück |
| *Sammler* (Lua-Mod) | fragt das laufende Spiel, was es gibt, in der Sprache, in der du spielst. Seine 60 Prüfungen bestanden am 2026-12-24 mit der Version davor; seine Zahlen hat noch niemand von Hand mit der Tasche verglichen. Er kennt keine Orte, an denen Dinge liegen |
| Schwerkraft | zu Fuß geht sie bei dir (ein Fall von 3,4 m dauerte 1,05 s statt 0,80 s, gemessen am 2026-12-24) und bei Fahrzeugen (dein eigenes Auto brauchte 2,08 s statt 1,08 s für 6 m, 2026-12-24; ein leeres 1,88 s statt 1,11 s, 2026-12-23). Andere Leute zu Fuß fallen wie immer, und Fahrzeuge werden nur gebremst, solange sie im Umkreis von 80 m um dich fallen |
| Fahrzeuggewicht [Lab] | das gewählte Gewicht bleibt seit dem 2026-12-22 (aus 1.945 kg wurden 2.918 kg und wieder zurück); wie es sich am Steuer anfühlt, hat noch kein Mensch beurteilt |
| Nachtsicht [Lab] | der eigene Nachtsicht-Effekt des Spiels startet in diesem Build nicht (das Spiel meldet ihn sofort als aus); *Sichtfilter › Taktische Nachtsicht* gibt dir das Bild |

**Ein dunkler Streifen am unteren Bildrand** bei Dunkelheit kommt nicht vom Menü. VODKA 0.8.1 zeichnet ihn mit seinem Upscaler auf *ultra quality* in 4K, immer bei 85 % der Höhe. Mit *quality* war er in allen 59 Testbildern weg (2026-12-22). Stell den Upscaler auf *quality*, wenn du ihn siehst.

### Häuser mit Räumen

Vier Wohnwagen in Port Gellhorn und zwei kleine Wohnungen haben Räume hinter ihrer eigenen Haustür und stehen zum Verkauf. Durch alle sechs sind wir am 2026-12-30 gegangen; einen zu kaufen und dort zu wohnen, wurde nur außerhalb des Spiels getestet. Mehr davon kommen mit dem Schalter *Häuser mit Räumen, im Test* von *Zuhause und Schlaf*, anfangs aus. Orte, an denen jemand auf dich losgeht oder eine Tür zu bleibt, stehen nicht zum Verkauf. Die meisten Wohnungen haben gar keine Räume.

### Akte, Gericht und Waffenschein

Gefunden am 24. Dezember 2026 beim Lesen des Codes der Lua-Mods, nicht beim Spielen. **Diese Fehler sind in 1.0.0, und im Quellcode sind sie seit demselben Abend behoben.** Die Korrekturen bestehen die Tests außerhalb des Spiels; im Spiel hat sie noch niemand gesehen.

| Was in 1.0.0 passiert | Seit der Korrektur |
|---|---|
| **Wer sich stellt, hat eine weiße Weste.** Alles Offene ohne Geldstrafe wird mit abgeschlossen, sogar ein Raub | nur was zu dieser Verfolgung gehört, wird abgeschlossen, und etwas Schweres ist nicht mit einer Geldstrafe erledigt. Was vorher offen war, bleibt offen |
| **Etwas bleibt offen, und es gibt nichts zu bezahlen**, wenn *Akte und Gericht* oder seine *Vorladung vor Gericht* aus ist. Das sperrt *Polizeidienst* und den Waffenschein | einen Tag später nennt ein Strafbefehl eine Summe, und wer sie zahlt, schließt die Sache ab. Schaltest du es später ein, übernimmt das Gericht, was noch offen ist |
| **Gewalt fehlt in der Akte** | Schießen, Verletzen und Töten werden aufgeschrieben, wenn du Sterne hast, wenn ein Polizist es sieht oder wenn ein Zeuge es meldet. Eine Sache pro Verfolgung, mit dem schwersten Vorwurf, und nie in einer Mission. Jemanden anzufahren bleibt ein Verkehrsdelikt |
| **Verurteilt gilt als unbescholten** | eine Verurteilung zählt 3, 10 oder 20 Tage im Spiel, je nachdem, wie schwer sie war. So lange nimmt *Polizeidienst* niemanden, und der Waffenschein wartet nach allem, was mehr als eine Kleinigkeit war. Bewährung sperrt beides |
| **Ein Waffenschein wird nie entzogen** | nach Gewalt oder einem schweren Urteil wird er für einige Tage entzogen, mit einem Brief, der Grund und Ende nennt. Danach gilt er von selbst wieder |
| **Es gibt zwei Waffenscheine** mit verschiedenen Regeln, einen in *Economy (Geld und Kosten)* und einen in *Führerschein und Brieftasche* | ein Schein mit einem Satz Regeln. Die Brieftasche verwahrt ihn, solange sie an ist, sonst macht es Economy; Scheine, die du hast, werden übernommen |
| **Jason und Lucia teilen sich eine Akte** | beide haben eine eigene Akte, eigene Vorladungen und eigene Urteile. Was vorher gemeinsam war, geht an die Person, die du zuerst spielst |

## Offene Arbeiten

| Was | Stand |
|---|---|
| Update von 0.10.0 oder älter von Hand | der erste Start kann mit einem Fenster enden, das dich bittet, das Spiel noch einmal zu starten; das soll so sein ([warum](INSTALL.de.md#von-0100-oder-älter-auf-100)). Mit `install-vinco.ps1` passiert es nicht |
| Absturzbericht | die Versionen davor kamen unter VODKA nie dazu, einen zu schreiben. Seit 1.0.0 geht es anders; ob es klappt, kann nur ein echter Absturz zeigen |
| Recorder (`tools/recorder`) | **Pre-Alpha**, seit dem 2026-12-28. Zwei kurze Aufnahmen auf einem PC haben geklappt, mit Ton und Schnitt. Der Film ist nur so flüssig, wie das Spiel läuft. Andere Grafikkarten, zwei Bildschirme und lange Filme sind nicht getestet. Er ist ein eigener Download. H.264 ist die normale Einstellung; ein abgebrochener Film wird repariert. HEVC lässt sich wählen, aber ein abgebrochener HEVC-Film lässt sich nicht reparieren. Was sein Panel mit Clips, Kameras und Fahrten macht, wurde von Hand kaum ausprobiert. Solange ein Gesprächsfenster offen ist, reagiert seine Taste nicht: Beende erst das Gespräch, dann die Aufnahme. Microsoft meldet das Programm, was ich für einen Fehlalarm halte, siehe [#17](https://github.com/BattleOnTheRock/VINCO/issues/17) |
| Lack mit Schimmer | bei manchen Lackarten ist eine neue Farbe nicht immer zu sehen, weil der Schimmer der ersten darüberliegt. Die Werkstatt sagt es. Neu lackieren half im Test vom 2026-12-28 nicht; für später geplant |
| Gamepads | das Menü lässt sich mit einem Gamepad bedienen (*OPTIONEN › Menü*), anfangs aus. **Nicht getestet**: Noch niemand mit einem Gamepad hat es für uns ausprobiert. Die Einrichtung vor dem Spielstart braucht Maus oder Tastatur |
| Garagen erweitern (mehr Autos als Plätze) | *Garagenkopie › KOPIEREN* ist im Spiel bestätigt (2026-12-17, nach Speichern und Laden noch da); *Alle Garagen: 10 Plätze* und *Garagenkopie › ENTFERNEN* sind Lab-Zeilen, die auf ihren Test im Spiel warten ([GARAGE-RESEARCH.md](GARAGE-RESEARCH.md)) |
| Fahrzeuge automatisch rauben und verkaufen | geplant; braucht eine Aufzeichnung der Funktionen bei einem Raub und einem Verkauf von Hand |
| HUD und Minikarte des Spiels ausblenden | geht seit dem 2026-12-21, indem das Zeichnen dieser Ebenen übersprungen wird (diesem Build fehlt die Funktion DISPLAY_HUD); keine Lab-Zeile mehr. Das Spiel zeichnet seine Minikarte nur zusammen mit seinem HUD, mit dem HUD verschwindet also auch die Minikarte. Beide kommen von selbst zurück, solange eine Mission läuft, solange das Spiel fünf Sekunden lang nicht sagt, ob eine läuft, und wenn du stirbst oder verhaftet wirst, jedes Mal mit einer Zeile im Log (`gamehud:`); in einer Mission, die der Test vorspielt, kamen sie zurück und gingen wieder weg (2026-12-24); **eine echte Mission wurde noch nicht ausprobiert**. Fehlt dir ein Ziel, schalte *ICH › Sicht › HUD des Spiels ausblenden* aus. Fadenkreuz und Munition verschwinden mit dem HUD; das eigene Fadenkreuz des Menüs und das Widget *Waffe* springen dafür ein und brauchen Tester |
| Die Anzeigen insgesamt (Zusammenstellungen, mittige Plätze, Magnet, *Alle ordnen*, *Was wann zu sehen ist*) | neu am 2026-12-24. In einem kurzen Lauf im Spiel am selben Abend lag keine Anzeige auf einer anderen, zu Fuß, im Auto und in einer Mission; lange damit gespielt hat noch niemand. Plätze und Einstellungen einer älteren Version bleiben, wie sie waren, mit zwei Ausnahmen: Hunger, Durst und Schlaf stehen im *Status* und nicht mehr in einem eigenen Feld, solange der Status an ist, und eine Anzeige, die fast in der Mitte stand, wird einmal genau in die Mitte gesetzt |
| Anzeigen auf dem Startbildschirm wählen und platzieren | neu am 2026-12-24. In einem kurzen Lauf im Spiel stand jede Anzeige dort, wo ihr Abbild auf der Seite gestanden hatte. Das Menü übernimmt die Auswahl einmal, wenn du im Spiel bist; ohne neue Auswahl ändert sich nichts |
| Unsere eigene Minikarte | neu am 2026-12-24, anfangs aus. In ihrem ersten Testlauf im Spiel stimmten die Straßen und ihre Namen, und sie kostete fast nichts; lange damit gespielt hat noch niemand. Sie fragt das Spiel beim Spielen nach seinen Straßen, füllt sich also in den ersten Sekunden, und sie kennt keine Häuser, Parks und Bahnlinien. Auch Wasser fehlt, solange das Spiel nicht sagt, wo es ist. Die Marker der Missionen des Spiels sind nicht darauf: Mit *Minikarte: die des Spiels ausblenden* kommt die Karte des Spiels in einer Mission zurück |
| Dein eigenes Radio | neu am 2026-12-24, anfangs aus. Im Spiel gemessen am 2026-12-25 und 26: Es spielt, hält seine Stelle und hört auf; angehört hat es dort noch niemand. Das Radio des Spiels kann gleichzeitig laufen; schalte es im Fahrzeug aus. *Das Radio des Spiels › Aus, solange meins läuft* ist eine Lab-Zeile, weil nicht bewiesen ist, dass das Spiel gehorcht ([radio.md](radio.md)) |
| *Welche Mod lässt das Spiel abstürzen?* | neu am 2026-12-26, nur außerhalb des Spiels getestet. Ein Absturz, der selten kommt, kann sie in die Irre führen: *Es ging gut* stimmt nur, wenn du lange genug gespielt hast. Sie durchsucht unsere eigenen Mods und die Teile von Better Life; fremde werden nur genannt |
| *DualSense*: Lichtleiste und Trigger [Lab] | neu am 2026-12-26, anfangs aus. **Noch niemand hat sie an einem Gamepad ausprobiert**, weder mit Kabel noch über Bluetooth; gebaut sind sie nach der öffentlichen Beschreibung von SDL und des Gamepads. Eine Vibration des Spiels geht vor, in einem Auto, das ständig vibriert, können sich die Trigger also spät ändern. Wird das Spiel hart beendet, können die Trigger schwergängig bleiben, bis das Gamepad aus- und wieder eingeschaltet wird |
| Uhr, Fundstücke, getragene Waffen, Schwimmen und Klettern, Flug und Boot, Kabine, Treffer-Markierung | neu am 2026-12-24, anfangs aus, im Spiel noch nicht gesehen |
| Zielen auf Körperteile | geplant, nicht begonnen |
| Andere Kompatibilitäts-Layer | 24 Layer werden erkannt, aber nur VODKA und CNF-Larp wurden wirklich ausprobiert. Der Zeichner für Wine ohne Direct2D lief nur in Tests unter Windows. Der Mac ist nicht getestet. VODKA ist seit dem 2026-12-19 der Test-Layer (CNF-Larp bis 0.5.0); Linux ging über Wine / Proton mit VODKA und den Versionen vor 1.0.0; der neue Hook lädt dort, aber in 1.0.0 bleibt das Menü unter Proton unsichtbar, weil dessen `dxgi.dll` (DXVK) eine Funktion fehlt, die Direct2D braucht ([Issue 18](https://github.com/BattleOnTheRock/VINCO/issues/18)). 1.1 zeichnet das Menü dann mit einem eigenen Zeichner, unter Linux noch nicht ausprobiert. Andere Layer sind nicht getestet. Mit victory-bogdy für AMD kann der Start in einem weißen Bild enden ([Issue 16](https://github.com/BattleOnTheRock/VINCO/issues/16)), weil es den Startbildschirm von VINCØ für das Fenster des Spiels hält; 1.1 wartet, bis das Spiel läuft, im Spiel noch nicht getestet. |
| Kleines zweites Design | gebaut am 2026-12-16: *OPTIONEN › Menü › Menü-Stil › Mini-Leiste (links)*, eine kleine Leiste mit den am meisten benutzten Funktionen in sieben Reitern; freiwillig, der volle Bildschirm bleibt der Normalfall; beide Designs wechseln sofort, auch bei offenem Menü |
| Deutsch und Spanisch | seit 1.0.0 (*OPTIONEN › Menü › Sprache*); das Spanische hat noch kein Muttersprachler geprüft, manche Meldungen gibt es nur auf Englisch |
| Online-Schutz 0.1 | geplant, nicht begonnen (Fairness, siehe die [Roadmap](../ROADMAP.md#after-100)): sperrt die Funktionen des Menüs und Lua-Mods, sobald das Spiel in einer Online-Sitzung ist. VINCØ ist und bleibt ein Projekt für Einzelspieler |

## Seit 0.9.0 erledigt

Das stand hier als geplant: die **Suche nach Updates** (auf Wunsch, *OPTIONEN › System › Updates*; siehe [Datenschutz und Sicherheit](README.de.md#datenschutz-und-sicherheit)) und der **Bug-Tracker**: [Formulare](https://github.com/BattleOnTheRock/VINCO/issues/new/choose) für Fehler, Ideen, Lua-Mods und Testergebnisse, mit Etiketten nach Bereich und Reife. Die [Roadmap](../ROADMAP.md) führt alles auf, was erledigt ist.

## Im Spiel noch nicht bestätigt

Zeilen, die in der Theorie gehen und Tester brauchen: das Höchsttempo mit Motorleistung, der überarbeitete Aufruhr und Bürgerkrieg, die Objekt-Suche, der Garagenversuch, der Figurentausch und „Übersteht schwere Explosionen“ (die erste Fassung hatte keine Wirkung; überarbeitet). Den Stand jeder Zeile nennt [FEATURES.md](FEATURES.md); Meldungen mit den Zeilen aus dem Log sind sehr willkommen.

**Der Speicherschutz und die Seite Spielstände sind neu** (*OPTIONEN › System*). Der Schutz ist aus, bis du ihn auf Fragen oder Gesperrt stellst. Was dort nicht bewiesen ist:

- Ob das Spiel Waffen, die du dir gibst, eine gelöschte Akte, ein Auto, das du zu deinem gemacht hast, die Werte der Story und die aufgedeckte Karte wirklich behält. Die Seite *Spielstände* sagt es bei jedem davon; zurückgehalten werden sie trotzdem.
- Änderungen an einem Auto, das du behältst (Lack, Teile, Polizei-Aussehen), die Uhrzeit und der Ort kommen auch in den Spielstand. Danach fragt der Schutz nicht.
- Was eine Mod selbst im Spiel aufruft, wird nur bei den wenigen Funktionen geprüft, von denen bekannt ist, dass sie einen Spielstand ändern. Plugins (`.asi`) werden gar nicht geprüft.
- Ältere Kopien deiner Spielstände (`saves.before-vinco-...` neben dem Ordner des Spiels) bleiben, wo sie sind. Neue liegen im eigenen Ordner von VINCØ, die zehn neuesten.

**Speichern in einem geliehenen Körper** (*Werde die Person, auf die du zielst*, *Hulk-Form*, *Figurentausch*) ist neu seit 1.0.0 und nur außerhalb des Spiels getestet. Der Spielstand kennt nur Jason und Lucia. Öffnest du die Seite des Spiels zum Speichern oder Laden im Körper von jemand anderem, schließt VINCØ sie, bringt dich zu deiner eigenen Figur zurück und sagt es; öffne sie dann noch einmal. Der Figurentausch wartet so lange. Was nicht abgedeckt ist:

- **Das automatische Speichern des Spiels lässt sich nicht aufhalten.** Es kommt etwa einmal pro Minute und wird mit dem geliehenen Körper geschrieben. VINCØ sagt es (höchstens alle zehn Minuten, und jedes Mal im Log). Geh zu deiner eigenen Figur zurück, bevor du aufhörst, und lass das Spiel noch einmal speichern.
- Dass die Seite zum Speichern gefunden wird, aus dem Pausemenü und an einem Bett, wurde im Spiel nicht gesehen. Klappt es nicht, bleibt nur die Meldung nach dem Speichern.
- Ist deine eigene Figur weg oder scheitert der Weg zurück, bleibt die Seite offen, damit du deinen letzten Spielstand laden kannst.

**Alle Lua-Mods sind im Test.** Sie bestehen die automatischen Tests außerhalb des Spiels. Jede der 91 Mods und Teile von 1.1 hat zwischen dem 26. und 30. Dezember 2026 auch ihren eigenen Test im Spiel durchlaufen; die meisten wurden danach noch einmal geändert, und dem Meisten, was sie tun, hat noch kein Mensch zugesehen. 23 davon kamen nach 1.0.0. [MODS.md](MODS.md) nennt den Stand jeder Mod und sagt, welche Funktionen noch nicht angebunden sind.

**Der automatische Test im Spiel.** Drei lange Läufe am 2026-12-22 haben das Menü und die Mods im Spiel mit den Testbuilds ausprobiert, ein vierter das fertige Programm. Der neueste, am 2026-12-24: 5.718 Prüfungen bestanden, 31 gescheitert, bei 257 muss ein Mensch das Bild ansehen, 21 ausgelassen. Von den 31 gehören 10 zu Mods und stehen in der Tabelle oben, 8 zu Teilen des Menüs, die seitdem behoben sind (unten), und 13 zu den Prüfungen selbst: Sie lasen den falschen Wert, waren zu streng oder hatten Pech mit dem Ort.

**Der Release-Test und dein Spielstand.** (In 1.0.0 und in der Testfassung späterer Versionen: [Tests im Spiel](../tests-in-game/README.md).) Schließt sich das Spiel, während der Test Geld bewegt (die Teile Money, Homes und Prison), kann dieser Betrag im automatischen Spielstand fehlen: Mach diese Teile mit einem Spielstand, den du nicht brauchst. Die Bilder jedes Laufs bleiben in `mods\VINCO\logs`; alte Ordner darfst du löschen.

**Was die Tests vom Dezember 2026 gefunden haben, ist in 1.0.0 behoben**, soweit es nicht auf dieser Seite steht: Funktionen des Spiels, die ohne ein Wort abgeschnitten wurden, ein Menü, das nach einem Fehler wegblieb, Einstellungen einer Mod, die verloren gingen, wenn ein anderes Programm die Datei festhielt, ein Tempomat, der ein Auto mit totem Motor schob. Einzeln im Spiel nachgeprüft hat das noch niemand. Die Liste: [Release-Text](releases/1.0.0.de.md#mitrepariert-als-das-programm-neu-geschrieben-wurde).

**Im Lauf vom 2026-12-24 gescheitert und seitdem behoben.** Im Spiel noch nicht wieder gesehen:

- *Waffenwerkstatt*: Kein Teil ging an eine Waffe, und keins ging ab.

Später am selben Tag im Spiel noch einmal ausprobiert, und es geht:

- *Fahrzeugwerkstatt*: Ein Rad, das nicht passt (*Wheel 38*), warf andere Teile ab, und sie kamen nicht zurück.
- *Fahrwerk*: Ein stehendes Auto behielt bei jeder Stufe der Fahrhöhe seine Höhe.
- *Polizeiauto zum Behalten*: Das neue Auto stand neben seinem Platz und in der Luft.
- *Polizei-Aussehen für dieses Auto*: An ein normales Auto ging kein Teil.
- *Blick der Polizei*, während du einen Stern hast: Die Prüfung las einen Wert des Spiels, der dann nichts sagt. Das Widget selbst stimmte an allen neun Stellen; die Prüfung benutzt jetzt einen anderen Wert.

**Nach einem späteren Lauf am 2026-12-22 korrigiert, im Spiel noch nicht wieder gesehen:** die Straße in der gezeichneten Rückansicht (das Bild vom 2026-12-24 entstand neben der Straße und zeigt keine).

**Seitdem funktionierend gesehen:** das Taxi mit seiner Karosserie und dem Dachschild, nur ein Handy auf einmal, eine Moteltür in *Wohnungen*, Leute in *Gespräche*, die weglaufen, sich wehren oder die Hände heben; im Lauf vom 2026-12-24 auch, was jemand trägt, die eigene Teileliste des Autos, Fahrzeugteile, die angehen (Lack, Räder und ein Karosserieteil), und *Autopflege*, wo ein stark verschlissener Motor weiterläuft; am selben Abend ein Taxi aus *Fahrten*, das wieder näher zu dir geholt wird, und *Verbluten* mit seinem Rettungswagen.
