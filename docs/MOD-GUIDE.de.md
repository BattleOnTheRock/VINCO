# Die Mods und wie man sie benutzt

[← VINCØ](README.de.md) · [English](MODS.md) · **Deutsch** · [Español](MOD-GUIDE.es.md)

<!-- Written by tools/build_mod_guide.py out of guide.txt, the manifests and lang/. Do not edit: change those and run it again. -->

Was jede eingebaute Mod tut und wie du sie benutzt, mit denselben Sätzen wie im Menü: **32 einzelne Lua-Mods** und das Paket **Better Life mit 59 Teilen**.

> [!IMPORTANT]
> **Alle sind im Test.** Vieles ist eine erste Ausbaustufe, und manche Funktion ist noch nicht angebunden. Wie weit jede Mod ist, was noch fehlt und woher Ideen und Daten kommen, steht auf der englischen Seite [MODS.md](MODS.md); unter jeder Mod führt ein Link dorthin. Sichere deine Spielstände.

## Eine Mod einschalten

1. Öffne das Menü mit **F4** oder **B** und geh zu *MODS › Bibliothek*.
2. Klick eine Mod an und schalte sie ein. *Better Life* öffnet sich als Bereiche mit seinen Teilen; jedes Teil hat einen eigenen Schalter.
3. *Einstellungen öffnen* zeigt ihre Seite: die Zeilen, die Tasten und die Anleitung. Im Spiel führt dich dieselbe Anleitung Schritt für Schritt auf einer Karte.
4. Jede Taste unten ist nur die Vorgabe; ändere sie auf der Seite der Mod. *Frei* heißt: Such dir dort eine aus.

Jede Mod ist aus, bis du sie einschaltest. Mods, die Leute oder Fahrzeuge in die Welt setzen, brauchen das experimentelle Spawnen in *OPTIONEN › Labs*. Für Fragen auf dem Bildschirm gibt es drei gemeinsame Tasten: <kbd>J</kbd> ja, <kbd>N</kbd> nein, <kbd>E</kbd> benutzen.

## Übersicht

**Einzelne Mods:** [Luftdienst](#luftdienst) · [Arena](#arena) · [Große Dinger](#große-dinger) · [Kopfgeld](#kopfgeld) · [Fälle](#fälle) · [Chaos](#chaos) · [Stadtberufe](#stadtberufe) · [Stadt hacken](#stadt-hacken) · [Stadtjobs](#stadtjobs) · [Sammler](#sammler) · [Hierher zurück](#hierher-zurück) · [Kurierjobs](#kurierjobs) · [Crew](#crew) · [Türen](#türen) · [Film](#film) · [Schießereien](#schießereien) · [Hafenarbeit](#hafenarbeit) · [Treffer und Stürze](#treffer-und-stürze) · [Spieltag](#spieltag) · [Mein Boot](#mein-boot) · [Mein Flugzeug](#mein-flugzeug) · [Outbreak](#outbreak) · [Partner](#partner) · [Hund](#hund) · [Fotomodus](#fotomodus) · [Polizeidienst](#polizeidienst) · [Seltsames Leonida](#seltsames-leonida) · [Spaßwaffen](#spaßwaffen) · [Temporekorde](#temporekorde) · [Straßenrennen](#straßenrennen) · [Taxifahrten](#taxifahrten) · [Lokführer](#lokführer)

**Better Life: Dein Leben:** [Erste Woche](#erste-woche) · [Zwei Leben](#zwei-leben) · [Bedürfnisse](#bedürfnisse) · [Verletzungen](#verletzungen) · [Verbluten](#verbluten) · [Inventar](#inventar) · [Zuhause und Schlaf](#zuhause-und-schlaf) · [Nachbarn](#nachbarn) · [Economy (Geld und Kosten)](#economy-geld-und-kosten) · [Planer](#planer) · [Arbeit](#arbeit) · [Führerschein und Brieftasche](#führerschein-und-brieftasche) · [Waffenscheine](#waffenscheine) · [Handy-Apps](#handy-apps) · [Kleine Läden](#kleine-läden) · [Hinterzimmer](#hinterzimmer) · [Freunde](#freunde) · [Fahrten](#fahrten) · [Ausgehen](#ausgehen) · [Kasinoabend](#kasinoabend) · [Dein Kanal](#dein-kanal) · [Stempelheft](#stempelheft) · [Draußen](#draußen) · [Wohnmobil](#wohnmobil) · [Markt-Apps](#markt-apps) · [Läden und Schalter](#läden-und-schalter) · [Hardcore](#hardcore) · [Körpergefühl](#körpergefühl)

**Better Life: Die Stadt:** [Stadtverkehr](#stadtverkehr) · [Straßenleben](#straßenleben) · [Leute antworten](#leute-antworten) · [Gespräche](#gespräche) · [Police Supremacy](#police-supremacy) · [Tatort](#tatort) · [Gefängnis](#gefängnis) · [Akte und Gericht](#akte-und-gericht) · [Gerichtsbüro](#gerichtsbüro) · [Verkehrskontrolle](#verkehrskontrolle) · [Verkehrsregeln](#verkehrsregeln) · [Stadtrhythmus](#stadtrhythmus) · [Stadtnachrichten](#stadtnachrichten) · [Sturmsaison](#sturmsaison) · [Krankenhaus](#krankenhaus) · [Städtische Dienste](#städtische-dienste)

**Better Life: Fahren:** [Tempomat](#tempomat) · [Autopflege](#autopflege) · [Routenpfeile](#routenpfeile) · [Autohandel](#autohandel) · [Autohäuser](#autohäuser) · [Tacho und Bordcomputer](#tacho-und-bordcomputer)

**Better Life: Auf dem Bildschirm:** [Status-Anzeige](#status-anzeige) · [Zustandseffekte](#zustandseffekte) · [Wetteranzeige](#wetteranzeige) · [Fahndungsanzeige](#fahndungsanzeige) · [Waffenanzeige und Fadenkreuz](#waffenanzeige-und-fadenkreuz) · [Lebensbalken der Gegner](#lebensbalken-der-gegner) · [Gefahrenpfeile](#gefahrenpfeile) · [Spiel-HUD automatisch](#spiel-hud-automatisch) · [Kartenmarker](#kartenmarker)

## Einzelne Mods

### Luftdienst

Aufträge für Hubschrauber und Flugzeug, *du* fliegst selbst. Alles steht im Panel der Mod: *MODS › Bibliothek › Luftdienst › Einstellungen öffnen*.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Steig in eine Maschine. Keine da? Drück an einem Landeplatz oder Flugplatz *Hubschrauber hierher*: kostet ein Fünftel deines Lohns.
2. Nimm im Panel einen Auftrag an und flieg zum gelben Marker. Die Zeile oben zeigt Weg und Zeit.
3. *Fracht* und *Eilflüge*: Lande im Kreis und steh still, bis geladen ist. Aufs Krankenhausdach passt nur ein Hubschrauber.
4. *Rundflug*: Flieg über drei Sehenswürdigkeiten, nicht zu tief und nicht zu hoch, dann lande. *Suche*: Flieg tief und langsam, bis du jemanden siehst.
5. Fünf Sterne für einen *ruhigen Flug*, eine *sanfte Landung* nahe der Mitte und *Pünktlichkeit*.
6. Fünf Ränge öffnen mittlere Maschinen, *Nachtflüge*, große Maschinen und Touren. Dein *Flugbuch* liegt bei den Dokumenten im Handy.
7. Im *Sturm* wird niemand in die Luft geschickt. Ein laufender Auftrag wird abgesagt, und du wirst für den Teil bezahlt, der geschafft ist. *Ein Job zur Zeit*: Beende zuerst den Job einer anderen Mod. In Erprobung.

[Stand und Einzelheiten (auf Englisch)](MODS.md#air-service)

### Arena

Wellen von Gegnern, *wo du willst*: Geh an einen ruhigen Ort und drück *Hier starten* im Panel der Mod.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Deine Waffen bringst du selbst mit. Wer genug hat, läuft weg.
2. Zwischen zwei Wellen suchst du dir *eine von drei Hilfen* aus, etwa volle Gesundheit oder einen Gegner weniger.
3. Es endet, wenn du aufhörst, weggehst oder fast besiegt bist. Deine *Gesundheit* ist dann wieder wie vorher.
4. Wie viele Wellen, was sie tragen und die Bestmarke stehen im Panel der Mod. Im Test.
5. *Art des Kampfes*: Wellen, drei Minuten *den Platz halten* oder so viele du schaffst *gegen die Uhr*. Medaillen in Bronze, Silber und Gold.
6. Ein *Einsatz* und zwei Regeln, *Nur Fäuste* und *Keine Hilfen*, stehen auch im Panel. *Fünf eigene Plätze* behalten ihre Bestwerte.

[Stand und Einzelheiten (auf Englisch)](MODS.md#arena)

### Große Dinger

Drei eigene Ziele für dich und deine Crew: Kisten, ein Kurierlaster, ein Tresor. $8,000 bis $30,000, weniger, solange Economy das Geld ausgleicht. Einmal in drei Spieltagen, mit zwei Stunden Spielzeit dazwischen.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Wähl eins auf der Seite. Der Ort ist auf deiner Karte, an einer einsamen Straße. Fahr hin und sieh ihn dir an.
2. Bereite dich vor: Ein *Fluchtwagen* gibt dir mehr Zeit, das *Werkzeug* halbiert die Arbeit, *Fotos* oder eine halbe Minute Zusehen zeigen dir, wo die Wachen stehen.
3. Bring deine Crew mit. Ein *Redner* beschäftigt die Wachen, ein *Fahrer* gewinnt Zeit. Jeder bekommt ein Zehntel.
4. Drück am Ort *Den Coup planen*: leise bei Nacht, schnell mit gezogener Waffe oder laut. Wie viele Sterne das bringt, erfährst du, bevor du wählst.
5. Hol, wofür du gekommen bist, dann weg und die Polizei abhängen. Du darfst auch mit weniger gehen.
6. Die Beute geht über das *Hinterzimmer*. Ohne es zahlt dich ein Käufer. *Abblasen* auf der Seite kostet nichts.
7. *Ein Job zur Zeit*: Du schlägst nur zu, wenn kein Job einer anderen Mod läuft. In Erprobung.

[Stand und Einzelheiten (auf Englisch)](MODS.md#big-jobs)

### Kopfgeld

Die Polizei setzt ein Kopfgeld auf dich aus, und *du* bekommst es, wenn du entkommst.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Lass dich suchen, bleib der Polizei mindestens 20 Sekunden voraus und häng sie dann ab. Das Kopfgeld steht oben.
2. Bezahlt werden die *meisten Sterne*, die du hattest, und *jede Minute*. Wechselst du unterwegs das Auto, gibt es jedes Mal 10 % mehr.
3. Entkommst du *innerhalb von zehn Minuten* wieder, steigt der Lohn jedes Mal um ein Viertel, bis zum Doppelten. Tod oder Festnahme beenden die Serie.
4. Die Beträge, die kürzeste Flucht und deine Rekorde stehen im Panel der Mod.
5. *Stehen lassen* im Panel der Mod lässt das Geld auf deinen Kopf ausgesetzt: jeden Spieltag ein Viertel mehr, höchstens drei Tage. Auch Jäger wollen es haben. In *anderer Kleidung* und ohne das Auto vom Steckbrief erkennt dich niemand.
6. *Ein Kopfgeld auf dich* (im Test, erst einschalten): verletz jemanden vor Zeugen, und jemand zahlt für dich. Zwei Leute kommen, auch Tage später. Bezahl sie, lauf, kämpfe oder löse den Preis ab.
7. Das *Kautionsbüro* sucht jeden Tag drei Leute. Geh zur Markierung, frag Passanten und stell sie: Lebend gibt es alles. Mit einem Verbrechen im Register schickt es dich nicht los. Im Test.

[Stand und Einzelheiten (auf Englisch)](MODS.md#bounty)

### Fälle

Kleine Kriminalgeschichten zum Lösen. *Alle zwei Spieltage* meldet sich jemand: Sag ja, oder jetzt nicht. Oder starte eine im Panel der Mod.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Geh zur Markierung, *rede*, sieh dir einen Ort Stück für Stück an, behalte eine Tür im Auge, frag abends die Nachbarn. Deine Antworten entscheiden, wie es weitergeht.
2. Jemandem *folgen*: Bleib 15 bis 40 Meter dahinter. Zu nah, und man merkt es, zu weit, und die Person ist weg. Beides beendet den Fall nicht.
3. Was du weißt, steht im *Notizbuch*, auf dem Handy und in *Die Fallakte*, einem Fenster auf der Seite der Mod: von wem und wie sicher. Leg *zwei Fakten nebeneinander*: Sie passen, oder eins ist gelogen. Das bringt neue Fragen.
4. In manchen Fällen gibt es *Verdächtige*. Frag sie noch einmal, wenn du mehr weißt. Nenn jemanden nur mit einem Beweis: Der falsche Name kostet dich etwas, aber der Fall geht weiter.
5. Am Ende entscheidest du, und dabei bleibt es: Geld, dein Ruf auf der Straße, die Nachrichten. Tage später taucht vielleicht *jemand aus einem alten Fall* auf.
6. *Beiseitelegen* geht, wann du willst: Es geht mit demselben Schritt weiter. Du kannst selbst Geschichten schreiben, in einer einfachen Textdatei: Wie, steht in *howto.txt* im Ordner der Mod.

**Tasten:** Die Fallakte (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#cases)

### Chaos

Katastrophen zum Spaß: *Tornado, schwarzes Loch, Meteoritenschauer* und *Erdbeben*.

1. Wähle eine im Panel der Mod, stell Stärke, Reichweite und Zeit ein und drück *Starten*. Sie endet von selbst.
2. *Sturmabend*: drei bis fünf davon mit Pausen, und Punkte für jede Minute, die du überstehst. Dieselbe Nummer bringt denselben Abend.
3. *Was sie bewegt* lässt Leute in Ruhe, oder alles.
4. Du und dein Auto bleiben verschont, außer du schaltest *Mein Auto und ich sind nicht sicher* ein.
5. Es startet nicht in einer Mission und endet, wenn eine beginnt. Leute, die die Geschichte braucht, bleiben verschont. Das Autosave kann behalten, was mit deinen Autos passiert ist.

**Tasten:** Starten / stoppen (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#chaos)

### Stadtberufe

Fünf Berufe zum Leben: *Post*, *Zusteller für das Gericht*, *Sicherheitsdienst*, *Müllabfuhr* und *Lkw-Fahrer*. Wähle hier einen oder auf der *Jobtafel* am Handy.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Eine Schicht dauert etwa zwanzig Minuten: zur Arbeit melden, von Halt zu Halt gehen, alles zurückbringen. Die Zeile oben sagt, was kommt, die Markierung sagt, wo.
2. Unterwegs kommt etwas dazwischen. Hör zu, dann antworte. *Wie gut du warst*, macht einen guten Teil deines Lohns aus.
3. Einmal pro Schicht gibt es eine *Entscheidung*, die niemand sieht. Dein Chef hört vielleicht davon und sagt es dir bei der nächsten Schicht.
4. Jeder Beruf hat *fünf Ränge*. Sie öffnen schwierigere Dinge, lange Touren, einen Fehler, über den man hinwegsieht, und jemanden, den du anlernst.
5. Eine Mission, ein Tod oder ein Laden *unterbricht* eine Schicht nur. Du machst dort weiter, wo du warst, bis zum Ende des nächsten Tages.
6. *Abendschule*: vier Fächer, je drei Stunden, zwischen sechs und zehn Uhr abends. Jedes fertige bringt drei Prozent mehr Lohn.
7. *Helfen* bringt kein Geld. Nach drei Malen legen sie ein gutes Wort für dich ein, auch vor Gericht. Ist *Arbeit* an, kannst du angestellt werden und die Stelle auch verlieren.

[Stand und Einzelheiten (auf Englisch)](MODS.md#city-careers)

### Stadt hacken

Dein Handy kommt in alles, was ein Signal hat: *Autos* vor dir und *Geldautomaten* neben dir.

1. Wähl eine Taste auf der Seite der Mod. Drück sie, such dir etwas aus, *merk dir das Signal* und nimm dann das richtige.
2. *Auto abwürgen*: sein Motor geht für ein paar Sekunden aus.
3. Ein *Geldautomat* wirft ein paar Scheine aus, jeder einmal in zwei Tagen.
4. Jeder Hack kostet *Akku* und hinterlässt eine *Spur*. Wird sie zu groß, findet dich die Polizei. Mit der Zeit verblasst sie.
5. Je mehr du machst, desto besser wirst du: länger, weiter und am Ende jedes Auto um dich herum auf einmal. Im Test.

**Tasten:** Nach einem Signal suchen (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#city-hack)

### Stadtjobs

Arbeite für die Stadt: *Feuerwehr, Rettungsdienst, Bus* oder *Pannendienst*. Wähl die Arbeit im Panel der Mod und drück *Arbeit beginnen*. Eine Schicht dauert vier Spielstunden und endet mit einem Zettel.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. *Feuer:* erst schauen, dann befehlen. Behalte den *Wind im Rücken*, lösche eine Stelle nach der anderen und achte auf den *Tank*. Ein Hydrant füllt ihn. Beginn und Ende an einer *Feuerwache* bringen ein Zehntel mehr. Alles in Erprobung.
2. *Patient:* ansehen, fragen, messen, aus der *Tasche* behandeln, dann entscheiden: nach Hause, *Krankenhaus* oder ein anderer Wagen. Sag dem Arzt die Wahrheit. Ein Krankenhaus füllt die Tasche. Nicht sicher? *Warte an der Ecke* (im Test).
3. *Bus:* Linien mit echten Haltestellen. Sei pünktlich und fahr ab, wenn die Uhr auf null steht. Zu früh zählt auch als Fehler.
4. *Panne:* Schau dir das Auto an, finde die Ursache und repariere es, oder lass es für weniger Lohn abschleppen.
5. Das richtige Fahrzeug zahlt *die Hälfte mehr*: FAHRZEUG > Garage > Polizei- und Dienstversion.
6. Fünf Ränge öffnen den *Nachtzuschlag, Großeinsätze, die Wahl der Einsätze* und die *Leitstelle*.
7. Sieh dir nach einem Brand *die Spuren an* und schreibe auf, was ihn ausgelöst hat (im Test). Ein Gericht kann dir *Sozialstunden* geben: Einsätze ohne Lohn. Niemand beginnt eine Schicht *betrunken* oder neben einem anderen Job.

**Tasten:** Arbeit beginnen / Feierabend (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#city-jobs)

### Sammler

Zeigt, wie viele Karten, Schätze, Bücher, Zeitschriften, Notizen und Wertsachen *in deiner Tasche* sind. Was du *einmal hattest*, bleibt abgehakt, verkauft oder nicht.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. *Was fehlt* im Panel der Mod nennt Gruppe für Gruppe, was du noch brauchst.
2. *Gib mir etwas zum Suchen* wählt eins als Ziel. Findest du es, wird es abgehakt.
3. Eine *volle Gruppe* bringt dir einen Titel und einmal einen Bonus. *Meine vollen Gruppen im Museum zeigen*: Drei Tage lang zahlen Besucher, und nichts verlässt deine Tasche.
4. *Meine Funde zeigen* setzt deine Fundstellen auf die Karte. *Meine Funde schreiben* macht daraus eine Textdatei.
5. Die Mod kennt selbst keine Orte. Die my-finds.txt eines Freundes, umbenannt in finds-1.txt, verrät ihr welche, und *Heiß und kalt* führt dich hin.
6. *Alte Karte kaufen*: drei Rätsel nacheinander und etwas im Boden am letzten Ort. Ein Hinweis ist umsonst. Was aus dem Fund wird, entscheidest du, wann du willst: *Über meinen Fund entscheiden*.
7. Mit einem Schalter sucht jeden Tag jemand am Pfandhaus *eines deiner Stücke*: verkaufen, feilschen oder tauschen. Im Test.

[Stand und Einzelheiten (auf Englisch)](MODS.md#collector)

### Hierher zurück

Nach dem Laden bringt dich das *Menü* dorthin, wo du gespeichert hast, sofort und ohne Taste.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Diese Mod ergänzt den Rest: die Waffe in deiner Hand, das Wetter, deinen Wegpunkt und wer bei dir war.
2. Auf ihrer Seite unter *Wo du startest*: sofort, wo du gespeichert hast, wo das Spiel dich hinstellt, oder *Frag mich*. Dann fragt sie, und <kbd>Num *</kbd> bringt dich zurück.
3. Während du spielst, merkt sie sich den Ort, dein Auto, die Waffe in deiner Hand, die Uhrzeit, das Wetter und deinen Wegpunkt.
4. Eine Karte sagt, *was bisher geschah*: Geld, wer bei dir war, was offen war und der nächste Termin.
5. Im Panel der Mod: *Zuhause*, *ein eigener Ort* und *die letzten zehn Orte*.
6. Was zurückkommt, wie lange sie wartet und *Ohne zu fragen* stehen auch dort.
7. Sie merkt sich nie einen Ort, solange die Polizei hinter dir her ist oder eine Mission läuft, und tut nichts nach dem Tod oder einem Figurenwechsel. *Wer bei mir war* ruft Partner, Crew und Hund wieder.

**Tasten:** Ja, bring mich zurück <kbd>Num *</kbd>

[Stand und Einzelheiten (auf Englisch)](MODS.md#come-back-here)

### Kurierjobs

Bring Leuten Pakete, bevor die Zeit um ist. Alles steht im Panel der Mod: *MODS › Bibliothek › Kurierjobs › Einstellungen öffnen*.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. *Hol zuerst die Ware* in einem Laden in deiner Nähe (grüner Marker). Essen wird kalt, Elektronik verträgt keine Stöße, Medizin hat wenig Zeit.
2. Wähle dort die *Art des Pakets*. Express: weniger Zeit. Zerbrechlich: Unfälle kosten dich. Heiße Ware: doppelter Lohn, aber die Polizei erfährt vielleicht davon.
3. Drück *Die Zentrale wählt die Adresse*, fahr zum gelben Marker und *geh zum Kunden*.
4. Pünktliche Lieferungen in Folge erhöhen den Lohn um *je 5 %*, bis 50 %. Zu spät, und du fängst wieder bei null an.
5. *Tour fahren*: zwei bis sechs Adressen nacheinander, jede zahlt mehr als die letzte.
6. Kunden geben *Sterne*: Stöße, Hetze und rote Ampeln kosten welche. Fünf Ränge öffnen *große Ware, Paletten* und eine *eigene Firma*.
7. Mit *Das Paket ist wirklich da* trägst du es selbst: aus dem Laden, ins Auto, an die Tür. *Klingeln* und übergeben. Im Test.

**Tasten:** Die Zentrale wählen lassen (frei) · Eine Tour fahren (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#courier-jobs)

### Crew

Deine eigene Gruppe aus bis zu *vier Leuten*, die Namen, Aussehen, Waffe und je ein *Fach* behalten. Sie arbeiten für dich.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Ziele auf jemanden auf der Straße und drück dann *Anvisierte Person kommt dazu* im Panel der Mod.
2. Drück <kbd>Num /</kbd>: Alle kommen. Dieselbe Taste schickt sie nach Hause.
3. Der *Fahrer* bringt ein Auto und fährt dich zum Wegpunkt, der *Sanitäter* stillt eine Blutung, der *Redner* nimmt einen Stern weg, der *Schütze* trifft öfter.
4. Ein Spieltag mit dir kostet je *$200*. Sie fragen danach, du sagst ja oder nein. Wer kein Geld bekommt, stehen bleibt oder angeschossen wird, mag dich weniger und geht am Ende. Ein Anteil an einem *großen Ding* ist der Lohn für diesen Tag.
5. *Rechtsklick* auf einen von ihnen: Bonus, Lohn, wie es ihm geht. Wer dir vertraut, hat eine *Bitte* und lernt dafür ein zweites Fach.
6. *Leise* schießt nie, *Verteidigen* schießt zurück, *Angriff* nimmt auch den, auf den du zielst, *Nicht töten* nimmt die Fäuste, bis der andere aufgibt.

**Tasten:** Crew rufen / heimschicken <kbd>Num /</kbd> · Hier warten / mitkommen (frei) · Der Fahrer holt mich ab (frei) · Der Fahrer bringt mich zum Wegpunkt (frei) · Die Polizei beruhigen (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#crew)

### Türen

Vor einer Tür kannst du sie *auf-* oder *zuschließen*.

1. Die Taste dafür steht an der Tür. Eine Doppeltür geht als eine.
2. Eine offene Tür wird abgeschlossen, sobald sie zugefallen ist.
3. Hinter dir bekommt jede Tür ihr altes Schloss zurück. Das kannst du abschalten.
4. *Orte, die die Handlung verschlossen hält*: mit diesem Schalter öffnet sich auch der Laden oder die Wohnung hinter der Tür, vor der Zeit. Hinter dir wird wieder zugemacht. Im Test.
5. Aufgemalte Türen gehen nicht auf: Viele Häuser sind nur Fassade, dahinter ist nichts.
6. In einer Mission gehören die Türen zur Geschichte, dann wird nichts angezeigt. Sitzt du in einer Zelle, geht auch kein Schlüssel.

**Tasten:** Nächste Tür auf- oder abschließen (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#doors)

### Film

Weiche Kamerafahrten für deine eigenen Clips. Aufnehmen muss dein Aufnahmeprogramm: OBS, Windows oder NVIDIA.

1. Wähle auf der Seite der Mod *Punkte setzen* und schließ das Menü, oder gib der Mod dort eine Taste. Die Kamera gehört dir: *W, A, S, D* und die Maus, *Leertaste* und *Q* hoch und runter, *Umschalt* schnell, *Alt* langsam.
2. Flieg dorthin, wo die Fahrt beginnen soll, und drück *E*. Flieg weiter und drück wieder *E*: Zwei Punkte sind schon eine Fahrt.
3. *Links* und *Rechts* wählen einen Punkt, *Hoch* und *Runter* ändern seinen Wert, *Tab* geht zum nächsten Wert: Zeit, Brennweite, Tempo der Welt, Länge der ganzen Fahrt.
4. *P* zeigt die Fahrt ab dem gewählten Punkt. *R* zählt herunter, wird kurz schwarz und spielt sie ab. Noch einmal *R* ist die nächste Aufnahme.
5. *Was der Film zeigt* auf der Seite der Mod: nur das Bild, die Anzeigen der Mods oder alles. Punkte, Countdown und Tasten sind nie im Bild.
6. *Esc* beendet es, immer. Auch Verletzungen, die Polizei und eine Mission beenden es, und alles ist wieder wie vorher.
7. Auf der Seite der Mod: ein fertiger Kreis um dich oder ein Fahrzeug, schwarze Balken, eine Kamera aus der Hand und deine Fahrten als kleine Dateien zum Weitergeben.

**Tasten:** Film an / aus (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#film)

### Schießereien

Drei Profile, wie sich eine Schießerei spielt: Film (sie treffen selten, du hältst viel aus), Straße (ausgeglichen), Ernst (ein paar Treffer beenden sie).

1. Es bestimmt, wie gut sie zielen, wie schnell sie schießen, wie viel sie aushalten und was ihre Waffen dir tun, für Leute im Kampf mit dir.
2. Gegner haben *Nerven*: Verletzte fliehen vielleicht, der letzte *gibt vielleicht auf*, einer *ruft vielleicht Hilfe*: Verhindere den Anruf in fünf Sekunden. Die Polizei gibt nie auf.
3. Geh nach dem Kampf zu denen, die aufgegeben haben oder verletzt sind: *Verbinde* sie, *frag sie aus* oder lass sie gehen. Die Leute merken sich das.
4. Jeder hat eigene Nerven: Ein Treffer, ein Freund am Boden oder deine Waffe auf ihnen zehrt daran. Dann *weichen sie zurück*, *verstecken sich*, *geben auf* oder laufen weg. Manche arbeiten zusammen.
5. Wer aufgegeben hat, kann *auf die Polizei warten*, Verletzte können einen *Krankenwagen* bekommen. Erschießt du jemanden, der aufgegeben hat, ist es Mord, wenn es jemand sieht.
6. Es sagt *Waffenscheine*, wer angefangen hat: Eine Waffe ohne Schein zählt weniger, wenn es die *anderen* waren.
7. Jedes Stück lässt sich auf der Seite des Teils einzeln einstellen; Aus stellt die Werte des Spiels zurück.

[Stand und Einzelheiten (auf Englisch)](MODS.md#firefights)

### Hafenarbeit

Arbeit auf dem Wasser. Alles steht im Panel der Mod: *MODS › Bibliothek › Hafenarbeit › Einstellungen öffnen*.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Kein Boot? Drück an einem Jachthafen oder einer Rampe *Boot hier ins Wasser setzen* oder nimm *Ein Boot überführen*: Das Boot wartet auf dich.
2. Nimm *Waren per Boot*: Halte am ersten Steg, bis geladen ist, dann am nächsten. Die Zeile oben zeigt den Weg.
3. *Angeltour*: Fahr 300 m hinaus, halte 15 Sekunden, dann zur nächsten Stelle. Je weiter draußen, desto größer der Fang.
4. *Jemand im Wasser*, ab Rang 2: Fahr nah heran, werde langsam, drück die Taste und bring die Person an Land.
5. Stöße, Verspätung und zu viel Tempo am Steg kosten *Sterne*. Fünf Ränge öffnen Rettungen, *Nachtlieferungen*, große Boote und Touren.
6. Dein *Fang* kommt auf Eis. Jeder Hafen zahlt jeden Tag seinen eigenen Preis; frischer Fisch bringt mehr. Das *Fangbuch* im Panel merkt sich deine besten.
7. *Motorschaden*, ab Rang 2: Leg längsseits an, drück die Taste und wähle, was der Motor braucht.

[Stand und Einzelheiten (auf Englisch)](MODS.md#harbour-jobs)

### Treffer und Stürze

Leute um dich herum reagieren darauf, *wo* sie getroffen werden und von welcher Seite.

1. Bei einem leichten Treffer zucken sie oder halten die Wunde. Ein schwerer ins Bein lässt sie einknicken, einer in den Bauch krümmt sie. Wer rennt und ins Bein getroffen wird, stolpert. Nach mehreren Treffern hintereinander geben die Knie nach.
2. Am Boden halten sie die Stelle und kriechen ein wenig, dann stellt das Spiel sie wieder auf. Eine Weile sind sie langsam. Stürze aus der Höhe, Autos, Explosionen, Feuer und der Elektroschocker haben ihre eigene Art.
3. *Wie stark*: von zurückhaltend bis stark. *Wie oft* und *Wie lange* lassen sich auch einstellen, und jede Reaktion hat ihren eigenen Schalter.
4. Du, Jason und Lucia, Leute der Handlung, deine Leibwächter und Leute, mit denen eine andere Mod beschäftigt ist, bleiben unberührt. In einer Mission passiert nichts. Niemand bekommt mehr Gesundheit, als das Spiel ihm gibt. Wer stirbt, stirbt.
5. In Erprobung: Welche Bewegung zu welchem Treffer gehört, ist eine erste Wahl.

[Stand und Einzelheiten (auf Englisch)](MODS.md#hits-and-falls)

### Spieltag

Eine erfundene Fußballliga mit *sechs Vereinen* und zehn Spieltagen pro Saison. Gespielt wird in den vier Stadien der Karte, mittwochs um 19:00 und samstags um 15:00.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Wähl auf der Seite *deinen Verein*. Leute auf der Straße reden mit dir über das nächste und das letzte Spiel. Wer mitten in der Saison wechselt, bekommt es zu hören.
2. Kauf eine *Karte* am Stadion: bleib am Spieltag davor stehen, ab zwei Stunden vorher. Das Spiel läuft mit der Uhr des Spiels, etwa vier echte Minuten.
3. Der Spielstand steht oben im Bild. *Das Spiel ansehen* zeigt die Tribüne, deinen Nachbarn und was du tun kannst.
4. In der Halbzeit machen deine Freunde eine *Wette unter Freunden*: höchstens $50, zu fairen Quoten. Abgerechnet wird nach dem Spiel, auch wenn du gehst.
5. Drei Spiele deines Vereins machen dich zum *Mitglied*. Am Ende der Saison stimmen die Mitglieder ab, und die nächste Saison wird dadurch anders.
6. Mit *Stadtrhythmus* sind die Straßen um das Stadion voll. Tabelle und Ergebnisse stehen im *Browser* des Handys.
7. Nach dem Abpfiff jubeln rund ums Stadion manche und manche nicht, und die Stadt spricht über das Ergebnis. Im Sturm bleiben die Tore zu, und dein Ticket wird erstattet.

[Stand und Einzelheiten (auf Englisch)](MODS.md#match-day)

### Mein Boot

Kauf ein Boot in einem *Jachthafen*, und es gehört dir. Jason und Lucia haben jeweils ihr eigenes.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Es bleibt, *wo du es verlässt*: keine Garage, kein Rufen. Geh dorthin zurück, und es liegt vor Anker.
2. *Lichte den Anker*, wenn du los willst, *wirf ihn*, wenn du anhältst. Beim Aussteigen fällt er von selbst.
3. Ein *Liegeplatz* kostet jede Woche Miete. Dort ist das Boot sicher. Überall sonst hinterlassen das Meer und andere Leute ihre Spuren.
4. An einem *eigenen Steg* liegt es kostenlos und sicher. Du kaufst ihn mit dem Teil Zuhause und Schlaf.
5. *Reparaturen* macht jeder Jachthafen. Ist es gesunken, lass es *heben*: es kommt an deinen Liegeplatz oder in den nächsten Jachthafen.
6. Vor einem *Sturm* erfährst du, wo dein Boot liegt und ob es vor Anker liegt. Solange der Sturm tobt, wird kein Boot übergeben oder gehoben. In Erprobung.
7. Braucht *experimentelles Spawnen* unter SETTINGS > Labs. In Erprobung.

**Tasten:** Anker werfen oder lichten (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#my-boat)

### Mein Flugzeug

Kauf ein Flugzeug oder einen Hubschrauber in der App *Hangar* auf deinem Telefon oder auf dieser Seite. Jason und Lucia haben jeweils ihre eigenen.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Zuerst der *Pilotenschein*: zehn Fragen und ein kurzer Flug. Die App sagt, wer prüft, und führt dich hin. Kein Flugzeug? Lass dir an einem Flugplatz das *Schulflugzeug* bringen.
2. Dein Flugzeug wartet auf einem *Stellplatz* am Flugplatz deiner Wahl. Danach bleibt es, *wo du es abstellst*: keine Garage, kein Herbeirufen.
3. Die *Stellplatzmiete* wird jeden Tag abgebucht, nach Größe und Flugplatz. Bist du im Rückstand, liegt das Flugzeug an der *Kette*, bis du zahlst. Verloren geht es nie.
4. Solange es auf einem bezahlten Stellplatz steht, hast du einen *Ausweis*. *Zeig ihn am Tor*, dann darfst du auf den Flugplatz. Ein Verbrechen dort bringt trotzdem Sterne.
5. Ohne Stellplatz bekommt es Schrammen und wird nach einer Woche zu einem Flugplatz geschleppt. Auf *eigenem Grund* steht es kostenlos.
6. Im *Sturm* verleiht die Schule kein Flugzeug, und niemand wird geprüft. Eine laufende Flugprüfung wird abgebrochen, und die nächste ist kostenlos. In Erprobung.
7. Braucht *experimentelles Spawnen* unter SETTINGS > Labs. In Erprobung.

[Stand und Einzelheiten (auf Englisch)](MODS.md#my-plane)

### Outbreak

*Speichere vorher von Hand*, dann kann nichts verloren gehen. Das Spiel kann selbst speichern, während der Modus läuft.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Drück draußen und zu Fuß *Heute Nacht beginnen* für eine Nacht oder *Neue Kampagne beginnen* für Tag um Tag.
2. Einer von ihnen ist langsam und kein Problem. *Dein Lärm* holt die anderen: Schüsse, Rennen, Motoren.
3. Wen sie erwischen, der steht als einer von ihnen auf. *Rechtzeitige Hilfe* rettet die Person. Medizin senkt deine eigene Ansteckung.
4. In der Kampagne durchsuchst du tagsüber *Räume und Autos*, richtest einen *Unterschlupf* ein und schläfst dort ab 19:00 Uhr.
5. Überlebende melden sich über *Funk*. Zwei von ihnen kommen mit. Wer draußen stirbt, ist endgültig tot.
6. Unter 15 % deiner Gesundheit bist du überwältigt. Was das kostet, hängt von der Schwierigkeit ab.
7. *Stopp* beendet es jederzeit und gibt dir Uhr, Wetter, Straßen, Gesundheit und Munition zurück. Die Kampagne wartet auf ihrem Platz. In Erprobung.

[Stand und Einzelheiten (auf Englisch)](MODS.md#outbreak)

### Partner

Jemand zum Zusammenleben: bleibt bei dir, kämpft für dich, fährt dich und hat eine eigene *Stimmung*.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Drück <kbd>Num 0</kbd>, um deinen Partner zu rufen. Dieselbe Taste schickt ihn nach Hause. <kbd>Num 1</kbd> lässt ihn folgen, <kbd>Num 2</kbd> lässt ihn warten.
2. Ziele auf jemanden: 30 Sekunden lang ist das *dein Ziel*. <kbd>Num 3</kbd> schickt deinen Partner los, <kbd>Num 4</kbd> hält die Person in Schach, <kbd>Num 6</kbd> ruft die Polizei.
3. *Ein Wunsch am Spieltag*: zusammen essen, das Meer sehen, spazieren gehen. Wünsche, Zeit und *Blumen* heben die Stimmung; Sirenen und schlechte Taten drücken sie.
4. Unter 25 gibt es *Streit*. Entschuldige dich, versprich einen ruhigen Tag oder lass sie gehen: dann *Versöhnen* auf der Seite oder in deinen Kontakten.
5. Hast du eine Wohnung, wartet dein Partner an der Tür, ruft dich an und zahlt *einen Teil der Miete*. In deinen Schichten verdient er ein Zehntel dazu. Ab einer Stimmung von 50 *bürgt* er für dich, im Amt oder vor Gericht.
6. Im Auto mit einem Wegpunkt auf der Karte übergibt *Fahr mich zum Wegpunkt* deinem Partner das Steuer. <kbd>Num 8</kbd> merkt sich, wo dein Fahrzeug steht.
7. Name, Aussehen, Waffe, Gesundheit, jede Gewohnheit und jede Taste stehen im Panel der Mod. *Rechtsklick* auf den Partner zum Reden.

**Tasten:** Partner rufen / wegschicken <kbd>Num 0</kbd> · Folgt mir <kbd>Num 1</kbd> · Warte hier <kbd>Num 2</kbd> · Mein Ziel angreifen <kbd>Num 3</kbd> · Mein Ziel in Schach halten <kbd>Num 4</kbd> · Notruf wegen meines Ziels <kbd>Num 6</kbd> · Platz dieses Fahrzeugs speichern <kbd>Num 8</kbd> · Reden (frei) · Fahr mich zum Wegpunkt (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#partner)

### Hund

Dein eigener Hund: Er folgt dir, fährt mit, holt Dinge, lernt *Tricks* und verteidigt dich.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Öffne *MODS › Bibliothek › Hund › Einstellungen öffnen* und drück *Meinen Hund rufen*. Acht Rassen stehen zur Wahl.
2. Drück <kbd>Num 5</kbd>: Dein Hund bleibt. Drück noch einmal, und er folgt.
3. *Tricks, Futter und eine Katze*: Übe mit einem *Leckerli*. Ein Trick klappt am Anfang in 20 von 100 Fällen, nach 20 Versuchen in 95. Was er gelernt hat, bleibt.
4. Er wird *hungrig, durstig und unausgelastet*. Unter 25 % hört er nicht immer, als guter Freund öfter.
5. *Suchen*: Er nimmt eine Fährte auf und führt dich zu einer Brieftasche, einem Päckchen oder einer vermissten Person. *Apportieren* schickt ihn voraus und zurück.
6. Wer dich angreift, auf den geht dein Hund von selbst los. Schwer verletzt braucht er einen Spieltag oder die *Tierklinik* für $250. Eine *Katze* kann bei dir zu Hause leben.
7. *Den Ball werfen*: Dein Hund bringt ihn zurück. Mit *Hat seinen eigenen Kopf* sitzt und schnüffelt er, trocknet sich, fürchtet Schüsse und schläft nachts zu Hause. Im Test.

**Tasten:** Bleib / wieder folgen <kbd>Num 5</kbd> · Meinen Hund rufen (frei) · Apportieren (frei) · Den Ball werfen (frei) · Mein Ziel holen (frei) · Suche (frei) · Der Trick, den er am besten kann (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#pet-dog)

### Fotomodus

Hält die Welt an und gibt dir eine freie Kamera für ein gutes Bild. Und es bringt Geld: Zeitschriften, Makler und ein Rennstall kaufen Bilder.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Drück <kbd>Pos1</kbd>. Die Welt hält an, und die Kamera gehört dir: Flieg mit den Tasten der freien Kamera.
2. <kbd>Bild ab</kbd> wechselt den Bildfilter. Das echte Bild machst du mit deiner eigenen Screenshot-Taste.
3. Drück <kbd>Pos1</kbd> noch einmal, und alles ist wie vorher. Der *Selbstauslöser* lässt die Welt erst noch ein paar Sekunden laufen.
4. Gib dem *Auslöser* eine Taste im Panel der Mod. Er geht mit und ohne Fotomodus und sagt dir, was im Bild ist, mit einer Note von 1 bis 5.
5. *Aufträge und Album*: drei Aufträge je Spieltag, $150 bis $900 nach Note. Groß genug, in der Mitte, nichts davor.
6. Der *Star* hat einen Leibwächter. Mach das Bild und geh dann 50 m weg, oder bezahl ihn. Das Album behält die letzten dreißig als Liste. *Vorher und nachher*: dasselbe Bild noch einmal, später.

**Tasten:** Auslöser (frei) · Fotomodus an / aus <kbd>Pos1</kbd> · Nächster Bildfilter <kbd>Bild ab</kbd> · Selbstauslöser (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#photo-mode)

### Polizeidienst

Sei die Polizei: Der Funk schickt dich zu Verdächtigen. Schalte *Im Dienst* im Panel der Mod ein oder drück *Ruf mich jetzt*. Alle Tasten der Mod legst du dort selbst fest. *Der Diensttisch* zeigt Einsätze, Schicht und Dienstbuch in einem Fenster.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. *Ziele* innerhalb von 25 m auf den Verdächtigen oder fang ihn zu Fuß. Sind die Hände oben, *geh dicht heran*, um ihm Handschellen anzulegen.
2. Ab 30 m Abstand rennen sie wieder: Sprinte dicht dahinter, dann erscheint *Umreißen*. *Bewaffnete* wehren sich; lebend zahlen sie doppelt. Mit dem *Elektroschocker* im Panel sind sie sofort gefesselt. Neben deiner Verstärkung gibt *Anweisung geben* einen Befehl.
3. Verfolgungsjagd: Dräng sie ab. Nach einer Minute erscheint im Auto *Nagelband voraus*: drücken und dranbleiben, platte Reifen bremsen sie. *Halbe Straßensperre voraus* steht jederzeit im Panel. Beides einmal je Jagd und nur, wo die Straße passt.
4. Wenn die Handschellen dran sind, *durchsuch sie*: Du hast 20 Sekunden. Dann holt sie ein Streifenwagen, oder du *bringst sie selbst zur Wache*, im eigenen Auto (im Test). Dein *Bericht* bringt mehr Geld.
5. Manche Einsätze haben einen *Zeugen* (im Test): Frag, was er gesehen hat, such die Person und *sprich sie an*. Reden kommt vor Gewalt. *Ruhige Einsätze*: erst zuhören, dann entscheiden. Richtige Entscheidungen heben dein *Ansehen*, Fehler kosten.
6. Eine *Schicht* beginnt und endet an einer Polizeiwache: 15 echte Minuten, nach Minuten bezahlt. Du gehst hinein zum Tresen und bekommst dafür eine *Uniform* und einen *Dienstwagen* (im Test).
7. Zehn Festnahmen, ein Rang mehr: *Verkehrskontrollen*, ein Fall am Tag, Hund, Kontrollpunkt. Schau ein Auto an, drück *Fahrzeug prüfen*: Der Funk sagt, was vorliegt. Am Steuer misst das *Tempo-Radar* den Wagen vor dir. Zu schnell: *Den gemessenen Wagen anhalten*.

**Tasten:** Der Diensttisch (frei) · Ruf mich jetzt (frei) · Verstärkung schicken (frei) · Nagelband voraus (frei) · Halbe Straßensperre voraus (frei) · Elektroschocker: nehmen oder wegstecken (frei) · Das Auto vor dir anhalten (frei) · Fahrzeug prüfen (frei) · Tempo-Radar: festhalten oder löschen (frei) · Sirene an meinem Auto (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#police-duty)

### Seltsames Leonida

Acht alte Bänder einer Radiosendung, *acht Rätsel*. Jedes beschreibt einen echten Ort der Karte. Es gibt keinen Pfeil und keine Entfernung.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Lies das Rätsel, denk nach und geh hin. Manche Orte wollen eine bestimmte Stunde oder dich zu Fuß. Wenn etwas nicht stimmt, wird dir gesagt, was.
2. An jedem Ort liegt eine Karte mit einem Wort, und oft will jemand etwas von dir. Was du dort entscheidest, *bleibt*.
3. Kommst du nicht weiter? *Gib mir einen Hinweis*, auf der Seite oder unter *Unterlagen* im Handy. Der letzte nennt den Teil der Karte. Danach kannst du dir den Ort zeigen lassen.
4. Es läuft immer nur ein Rätsel. Die anderen warten und verlieren nichts. Die Reihenfolge ist egal.
5. Wer alle acht Karten hat, kann die Wörter nebeneinanderlegen. Es gibt einen neunten Ort.
6. Du kannst *eigene Rätsel* in einfache Textdateien schreiben. howto.txt im Ordner dieses Teils sagt, wie. *Rätsel prüfen* findet die Fehler.
7. Alles davon hat VINCO erfunden. Nichts davon ist ein Geheimnis des Spiels.

[Stand und Einzelheiten (auf Englisch)](MODS.md#strange-leonida)

### Spaßwaffen

Drei Spielzeuge für deine Waffe: *Umfallen*, *Einfrieren* und *Schwerkraft*. Wähle eins im Panel der Mod.

1. *Umfallen:* ziele auf jemanden und drück <kbd>Num ,</kbd>: Er fällt um. Ein Schuss geht auch.
2. *Einfrieren:* Person oder Auto bleibt stehen, wo es ist. Noch einmal lässt es los.
3. *Schwerkraft:* <kbd>Num ,</kbd> greift, worauf du zielst, und es schwebt vor dir. <kbd>Num ,</kbd> noch einmal wirft es in deine Blickrichtung.
4. *Kleine Aufgaben* auf der Seite: ein Auto in einen Kreis, jemand schwebt 30 Sekunden, Autos aufeinander. *Alles zurück* räumt auf.
5. Du, dein Auto, die andere Figur und Leute, die die Geschichte braucht, bleiben immer verschont, und in einer Mission ruhen die Spielzeuge. Experimentell: Schalte die Mod aus, wenn etwas spinnt.

**Tasten:** Waffe benutzen <kbd>Num ,</kbd> · Nächste Waffe (frei) · Sanft absetzen (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#sandbox-guns)

### Temporekorde

Fahr einfach, selbst am Steuer: die Mod merkt sich dein bestes Tempo, Sprint, Viertelmeile, Bremsweg und den längsten Sprung, für *jedes Modell*, *jede Klasse* und die schnellsten *Straßen*.

1. Setz dich in das Auto, das du ausprobieren willst.
2. Bronze, Silber und Gold messen sich daran, was das Auto kann. Jeder Spieltag hat eine kleine *Aufgabe*, sie steht im Panel.
3. Du baust ein Auto um? Drück erst *So wie es jetzt ist merken* und sieh danach, was es gebracht hat.
4. *Viertelmeile ab der Ampel*: steh still, schließ das Menü, fahr bei *LOS!* los. Zu früh ist ein Fehlstart.
5. *Das Auto neben dir herausfordern*: Stellt euch an der Ampel nebeneinander. 300 m, um die Ehre oder um einen Einsatz aus den Einstellungen. Drei Einsätze am Tag kannst du gewinnen.

**Tasten:** Beschleunigungsrennen (frei) · Das Auto neben dir herausfordern (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#speed-records)

### Straßenrennen

Fahr allein oder gegen bis zu fünf *Gegner*. *Faire Gegner*: Wie schnell sie sind, steht vor dem Start fest und richtet sich nie nach dir; die Seite sagt, wie *stark* jeder ist. Sie machen Fehler, je schwächer, desto mehr.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. *Neue Strecke: los* im Panel macht eine Strecke aus der Straße, auf der du stehst. Halt am Start an, und der Countdown läuft.
2. Pfeile zeigen den nächsten Kontrollpunkt, das Feld oben deine Zeit, das *Limit* und zwei kleine *Aufgaben*.
3. *$1,000* innerhalb der Zeit, *$1,500* für jeden Gegner, wenn du Erster wirst, *$250* für jede kleine Aufgabe. *Entspannt* zahlt die Hälfte, *Schnell* drei Viertel. Zwei Preisrennen und drei gewonnene Einsätze je Spieltag von 75 Minuten, dann um die Ehre.
4. *Was du fährst*: ein Rennen, ein Zeitfahren gegen deine Bestzeit, *Ausscheiden* oder *Drift* mit Punkten.
5. *Nächstes Rennen der Saison*: acht Rivalen mit einem Auto, einem *Temperament* und einem Gedächtnis. Acht Rennen, eine Tabelle. Wer gegen dich verloren hat, will vielleicht eine *Revanche*.
6. *Beto* in deinen Kontakten findet dir einen Rivalen. Fahr zu Ende, dann hält er mehr von dir, und die Einsätze steigen.
7. *Neue Strecke behalten* speichert eine, die dir gefällt. Du kannst Strecken auch aufzeichnen, umdrehen und teilen. Aussteigen oder aufgeben kostet den Einsatz; eine Mission, eine Festnahme oder ein Laden gibt ihn zurück.

**Tasten:** Neue Strecke: los (frei) · Diese Strecke fahren (frei) · Aufzeichnung starten / beenden (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#street-race)

### Taxifahrten

Fahr Leute durch die Stadt und werde bezahlt. Alles steht im Panel der Mod: *MODS › Bibliothek › Taxifahrten › Einstellungen öffnen*.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Setz dich in irgendein Auto. Eins ohne Beulen bringt *10 % mehr*.
2. Öffne das Panel, drück *Nach einer Fahrt fragen*, halt neben dem Fahrgast mit dem gelben Marker und warte, bis er sitzt.
3. Fahr ihn zum Ort auf deiner Karte und *halt innerhalb von 30 m*. Das Taxameter oben zeigt Fahrpreis, Zeit und wie wohl er sich fühlt.
4. Jeder ist anders: Manche haben es eilig, manche wollen eine *ruhige Fahrt*, einer will einen Umweg, einer hat die Polizei im Nacken, einer *rennt vielleicht ohne zu zahlen weg*.
5. *Acht Stammgäste* kommen wieder und erzählen ihre Geschichte weiter. Eine kurze Frage am Steuer: *Ja oder Nein* genügt, oder du sagst nichts.
6. Rote Ampel oder Raserei kosten einen *Stern*. Ab 4,5 Sternen zahlt jede Fahrt *15 % mehr*, unter 3 kommt kaum noch jemand.
7. Mehr davon? *Meine Schicht beginnen* bringt eine Fahrt nach der anderen. Alle zehn Fahrten steigt dein Rang: zwei Fahrgäste, Nachtfahrten, *eine eigene Firma*.

**Tasten:** Schicht beginnen / beenden (frei) · Fahrt annehmen (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#taxi-fares)

### Lokführer

Fahr die Züge der Stadt selbst.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Steig in einen Zug oder drück *Zum nächsten Zug bringen* im Panel der Mod, wenn einer innerhalb von 120 m ist.
2. <kbd>Bild auf</kbd> und <kbd>Bild ab</kbd> stellen das Tempo ein, <kbd>Ende</kbd> lässt die Pfeife ertönen. Die Leiste zeigt das eingestellte und das echte Tempo.
3. *Fahrt beginnen*: echte Bahnhöfe nach Fahrplan. Die Leiste nennt den nächsten, wie weit es ist und wann du da sein sollst.
4. Bezahlt wird jeder Halt: pünktlich, an der richtigen Stelle, sanft gebremst und langsam, wenn das Signal es sagt.
5. Im Panel: an Bahnhöfen halten oder nicht, jetzt abfahren, Höchsttempo und ein unzerstörbarer Zug.
6. *Mitfahren*: Wähl, wie viele Stationen, kauf einen Fahrschein und lass das Spiel fahren. Ab und zu spricht dich jemand an.
7. Ränge heben den Lohn, sanftes Fahren bringt Trinkgeld. Im Test, anfangs aus: *die Leitstelle* mit Langsamfahrstellen und Signalen.

**Tasten:** Schneller <kbd>Bild auf</kbd> · Langsamer <kbd>Bild ab</kbd> · Pfeife <kbd>Ende</kbd>

[Stand und Einzelheiten (auf Englisch)](MODS.md#train-driver)

## Better Life

Mehrere kleine Mods in einer, für ein echteres und bequemeres Spiel. Jeder Teil hat seinen *eigenen Schalter* im Panel der Mod.

1. Die Anzeigen, *Fadenkreuz*, *Lebensbalken der Gegner*, *Gefahrenpfeile*, *Tempomat*, *Handy-Apps*, *Zustandseffekte* und *Verbluten* sind von Anfang an an. *Routenpfeile*, *Bedürfnisse* und *Hardcore* sind aus, bis du sie einschaltest.
2. Ein eingeschalteter Teil bringt seine eigene Seite mit: Du findest sie direkt unter seinem Schalter, mit eigener Anleitung.
3. Mit *Widgets mit der Maus verschieben* oben im Panel ziehst du jedes Widget; *Größe* und *Deckkraft* stehen gleich darunter.
4. Die Seite des Tachos bietet auch *Einfach*: schlichter Text, den die Mod zeichnet.
5. *Zustandseffekte* lassen deinen Zustand zählen: Satt, getrunken und ausgeruht hilft dir, langer Hunger kostet höchste Gesundheit. Auf der Seite probierst du mit *Test* jeden Effekt aus.
6. *Spiel-HUD automatisch* blendet das HUD des Spiels aus, solange die Status-Anzeige an ist. Pausenmenü, Karte und Waffenrad bleiben sichtbar, und in einer Mission kommt alles von selbst zurück.
7. Schalte einen Teil aus, und er stellt zurück, was er geändert hat.

### Dein Leben

#### Erste Woche

Neu hier? Ein Teil am Tag mit einer kleinen Aufgabe, und jeden Morgen entscheidest du, ob er bleibt. Im Test.

1. Better Life hat viele Teile. Dieser zeigt dir sieben davon, *einen am Tag*, jeden mit einer kleinen Aufgabe.
2. Am Morgen sagt eine Karte, worum es heute geht. *Zeig es mir* schaltet den Teil ein, *Heute nicht* schiebt ihn ans Ende, einmal.
3. Am nächsten Morgen entscheidest du: *behalten*, *später* oder *nie*. Was vorher an war, bleibt an.
4. *Woche beenden* auf der Seite überspringt den Rest mit einem Klick.
5. Es geht auch anders: *Ganz von vorn anfangen* auf der Seite von Better Life. Ausweis, Konto und Führerschein holst du dir dann *nacheinander*.

[Stand und Einzelheiten (auf Englisch)](MODS.md#first-week)

#### Zwei Leben

Jason und Lucia haben jeweils ihren eigenen Tag, Ruf und Geldbeutel und können einander um Gefallen bitten. Im Test.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Jason und Lucia haben jeweils ihren eigenen Tag. Wenn du zum anderen wechselst, sagen drei Zeilen, was dort inzwischen los war.
2. Du kannst den anderen um einen *Gefallen* bitten: Geld, Einkäufe, ein Paket mit Verbänden oder ein Wort vor dem Richter. In *Kontakte* auf dem Handy oder auf der Seite.
3. Es ist echtes Geld: Was der eine gibt, fehlt ihm in der Tasche, wenn du ihn das nächste Mal spielst.
4. Frag zu oft und gib nichts zurück, dann ist die Antwort Nein. Ab und zu wirst auch du gefragt.
5. Jeder hat in der Stadt einen *eigenen Ruf*, aus dem, was du als dieser getan hast.
6. Mit *Der andere ist in der Stadt unterwegs* steht die andere Figur an einem echten Ort, der zur Uhrzeit passt. Frag *Wo bist du?*, rede mit ihr, nimm sie mit oder fahr sie irgendwohin. Im Test.

[Stand und Einzelheiten (auf Englisch)](MODS.md#two-lives)

#### Bedürfnisse

Hunger, Durst und Schlaf: Iss, trink und ruh dich aus, sonst merkt man es.

1. *Hunger, Durst* und *Müdigkeit* laufen mit der Uhr des Spiels ab. Die Balken stehen im Bild.
2. Ein *Snack* hält drei Stunden, *Fast Food* macht träge, eine *richtige Mahlzeit* hält lange. Zu Hause mit Küche kannst du *kochen*. Auf der Seite bestellst du Essen dorthin, wo du bist.
3. *Kaffee* hält dich vier Stunden wach, danach wirst du umso müder. Schlaf drei Nächte hintereinander zur *gleichen Zeit*, und du fühlst dich stärker.
4. Regen bringt eine *Erkältung*, langes Rennen in der *Mittagssonne* macht schwindlig, altes Essen verdirbt den Magen. Ein Dach, Schatten, Wasser und Medizin helfen.
5. *Laufen und Schwimmen* machen dich fitter, *Training* auf der Seite bringt Kraft, Ausdauer und Lunge: einmal am Tag, am besten im Fitnessstudio.
6. Kämpfe und die Polizei zehren an deinen *Nerven*. *Blut und Schmutz* sieht man: Schwimm oder dusch. Alkohol beruhigt, aber zu viel und du schwankst, mit einem *Kater* am Morgen.
7. Du wählst, wie streng es ist: nur Anzeige, sanft, realistisch oder tödlich. Auf *realistisch* wirst du *ohnmächtig*, wenn ein Balken leer bleibt: Stunden sind weg. Nur *tödlich* kann dich töten. Beide warnen dich vorher. In einer *Mission* wird nichts genommen.
8. Einzelne Bedürfnisse kannst du auf der Seite ausschalten. Rauchen und Trinken als *Gewohnheit* sind aus, bis du sie einschaltest.

**Tasten:** Eine Mahlzeit kaufen (frei) · Getränk kaufen (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#needs)

#### Verletzungen

Wunden, wo du getroffen wurdest: Blutung, Humpeln, Knochenbrüche. Verbände, Kliniken und eine Rechnung.

1. Schüsse, Stiche, Stürze und Unfälle hinterlassen *Wunden*, die bleiben: Sie bluten, machen dich langsamer oder lassen dich zittern, bis zum Tod.
2. Du blutest? Steh still und halte <kbd>Ende</kbd>, um *auf die Wunde zu drücken*. Nach fünf Sekunden schließen sich kleine Wunden.
3. Ein *Verband* (die *Mullbinde* des Spiels) halbiert die Blutung. *Schmerzmittel*, *Adrenalin* und ein *Verbandskasten* aus deiner Tasche helfen auch.
4. Zwölf Kliniken sind *rote Marker* auf der Karte. Dort *Mit der Schwester sprechen*: Jede Behandlung hat ihren Preis. Mit *Krankenhaus* macht es der Arzt drinnen. *Sag dem Arzt, wie es passiert ist*: ein Zehntel billiger. Nach einer OP gibt es eine kostenlose *Nachsorge*.
5. Knochenbrüche brauchen eine *Schiene*. Dann ist jede Wunde versorgt, heilt und ist gut, nach der Uhr des Spiels. *Rennen* wirft dich zurück. Mit angeschossenem oder gebrochenem Bein trabst du nur: *Sprinten* geht erst im letzten Viertel der Heilung wieder.
6. *Wo* du getroffen wirst, zählt: Hals und Oberschenkel bluten oft stark, eine getroffene Hand lässt die Waffe fallen, ein Bein bremst dich. Eine *Weste* hilft. Bei *Schwer* kann ein Treffer sofort töten.
7. Jemand liegt bewusstlos da? Ein Hinweis bietet einen deiner Verbände an. Deine *Erste Hilfe* hält, bremst die Blutung oder misslingt. Es läuft auch in *Missionen*, also bereite dich vor. *Leicht* lässt dich nie verbluten.
8. Gestorben? Du wachst bei einer Klinik auf, mit einer *Krankenhausrechnung*. Mit *Krankenhaus* kannst du auch dort aufwachen. Mit *Economy* werden offene Rechnungen zu Schulden.

**Tasten:** Halten: auf die Wunde drücken <kbd>Ende</kbd> · Verband anlegen (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#injuries)

#### Verbluten

Du stirbst nicht sofort: Du liegst am Boden, und jemand kann noch einen Krankenwagen rufen.

**Von Anfang an an**, sobald *Better Life* läuft.

1. Wenn deine Gesundheit aufgebraucht ist, stirbst du nicht sofort: *Du liegst am Boden und blutest*. Die Zeile oben zeigt, wie viel Zeit du hast, zuerst fünf Minuten.
2. *Ein Polizist, der dich sieht*, beendet die Schießerei, die Sterne gehen weg, und er ruft einen Krankenwagen. Dann leistet er *Erste Hilfe*: Deine Zeit bleibt stehen, läuft langsamer oder läuft weiter.
3. *Passanten*, die dich sehen, kommen näher, und jemand telefoniert. Das dauert etwas länger. *Antworte* ihnen: Das hält dich wach.
4. *Niemand da?* Dann ruft niemand an. Es zählt, wo du fällst. Ein Freund oder deine Crew bei dir ruft sofort an.
5. Der *Krankenwagen* versorgt dich, wo du liegst, und bringt dich ins nächste Krankenhaus. Die Rechnung kommt wie immer.
6. *Zeit abgelaufen*, oder du hältst die Taste zum Aufgeben: Dann kommt der Tod des Spiels, und du wachst im Krankenhaus auf.
7. Nie in einer Mission, in Gewahrsam oder im Gefängnis. Im Wasser oder in einem brennenden Auto kommt sofort der Tod des Spiels.

**Tasten:** Halten: aufgeben <kbd>Leertaste</kbd>

[Stand und Einzelheiten (auf Englisch)](MODS.md#bleeding-out)

#### Inventar

Alles, was du dabeihast, in einem Fenster: Waffen, Essen, Werkzeug und Beute in Taschen und einem Rucksack, die du selbst einräumst, dazu Schlüssel und Papiere.

1. Alles, was du dabeihast, in einem Fenster. Gib ihm auf der Seite des Teils eine Taste, oder öffne es dort.
2. Zeig auf eine Sache, um mehr zu lesen. *Zieh* sie auf einen anderen Platz, oder drücke die Leertaste, wähle den Platz und drücke sie noch einmal. Mit dem Controller: X, dann A.
3. In die *Taschen* passt Kleines, in den *Rucksack* auch Mittleres. Die sechs *Schnellplätze* unten sind für eine Handwaffe, zwei Langwaffen, etwas für den Nahkampf und zwei kleine Sachen. Die Tasten 1 bis 6 legen etwas dorthin.
4. *Enter* tut, was man damit tut: Waffe in die Hand, essen, trinken. Essen braucht den Teil Bedürfnisse, Verbände und Medizin brauchen Verletzungen. Ohne sie geht es wie bisher über das Rad des Spiels.
5. *T* teilt einen Stapel, *R* ordnet alles, *Entf* legt etwas ab. Vorher wird gefragt, und es liegt dort einen Tag im Spiel.
6. Zu viele Sachen? Nichts geht verloren. Was das Spiel dir gibt, kommt immer an, in einer eigenen Reihe.
7. *Schlüssel:* deine Autos (Markt-Apps) und Wohnungen (Zuhause und Schlaf) und der Weg dorthin. *Papiere:* Ausweise, Verträge und was du sammelst.
8. Das Fenster schließt sich von selbst in einer Mission, in einer Szene, wenn du stirbst und wenn ein Beamter, der dich sucht, dich sieht. Solange die Polizei nur sucht, kannst du es öffnen.
9. Waffen werden nur gezeigt und in die Hand genommen. Das Waffenrad des Spiels bleibt, wie es ist.

**Tasten:** Öffnen und schließen (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#inventory)

#### Zuhause und Schlaf

Kauf Häuser und richte sie ein, bewahr Bargeld im Tresor auf, nimm Miete ein und schlaf: zu Hause, im Auto oder auf der Straße.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Mehr als fünfzig Zuhause gibt es zu kaufen, in der App *Zuhause* im Handy: Preise nach Stadtteil, dein *nächster Schritt* und was auf dich wartet. Unter *Land, Wasser und Luft*: Flugfelder, Stege, Läden und Grundstücke. Flugzeuge und Boote stehen dort umsonst.
2. Bevor du kaufst: *Triff den Makler*, sieh dich bei Tag und am Abend um, bestell ein *Gutachten*. Dann *mach ein Angebot*: Ein wahrer Grund senkt den Preis, drei Angebote am Tag. Gehört es dir, stellst du mit *Dieses Zuhause einrichten* echte Möbel auf.
3. Auch eine *Taste an der Tür* zeigt das Angebot: ganz zahlen oder eine *Hypothek* mit einer Rate am Tag. Am Handy gekauft, warten die *Schlüssel* an der Tür: Nimm sie einmal, ab dann bringt dich *Nach Hause* hin.
4. *Richte es ein*, mit einem *Tresor* für dein Geld. Für das *Sandbar House* in Key Lento gibt es sieben Einrichtungen zur Wahl. Ein Tresor ohne Alarm lockt *Einbrecher* an: Bist du in der Nähe, kannst du einen an der Tür erwischen. Kameras, Versicherung oder ein Hund helfen.
5. Häuser, in denen du nicht bist, bringen mittags *Miete*: von einem *Mieter* deiner Wahl oder *Gästen für eine Nacht*. Gute *Nachbarn* vertreiben Einbrecher. *Motelzimmer* im Big Day Motel, Easy Inn und Velvet Palm für einen Tag: an der Tür zahlen, drinnen schlafen oder duschen.
6. Ein Zuhause kostet jeden Tag ein wenig: *Unterhalt* hat Reparaturen und Handwerker. *Verkaufe* über den Makler oder selbst. *Wer hier wohnt* (im Test): Gib Jason oder Lucia einen Schlüssel, je nachdem, wen du nicht spielst. Selbst kommen sie nur, wenn du es einschaltest.
7. Drück <kbd>Num 7</kbd>, um zu schlafen. Die Uhr läuft weiter, und du wachst ausgeruht auf. Nicht, solange du gesucht wirst, kämpfst oder fährst. *Warten* auf derselben Seite lässt nur die Uhr laufen, während du dastehst: keine Erholung, du wirst hungrig und müde.
8. *Wo* du schläfst, zählt: zu Hause jede Stunde, im Auto weniger, im *Regen* kaum. Auf der Straße kann dich jemand wecken oder bestehlen. *Wie lange* steht auf der Seite Schlafen. *Untertauchen*: Hinter der eigenen Tür gehen die Fahndungssterne einer nach dem anderen.

**Tasten:** Nach Hause (frei) · Meine Tiere rufen (frei) · Dieses Zuhause einrichten (frei) · Jetzt schlafen <kbd>Num 7</kbd> · Warten, oder aufhören zu warten (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#home-and-sleep)

#### Nachbarn

Vier bis sechs Leute rund um jedes deiner Zuhause. Sie merken sich, was du getan hast, und sprechen für oder gegen dich.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Rund um jedes *Zuhause* von dir leben vier bis sechs Leute. Dafür brauchst du eins: Schalte *Zuhause und Schlaf* ein und kauf eins.
2. Alle haben ihre *Art*. Wer streng ist, vergisst den Lärm nie, wer freundlich ist, rechnet dir jede Hilfe doppelt an.
3. Ab und zu passiert etwas: Lärm, ein Auto vor der Einfahrt, ein Paket, geliehenes Geld. Ein *Brief* fragt, was du dazu sagst. Alles lässt sich am Telefon beantworten.
4. Einmal am Tag steht jemand von ihnen bei dir draußen. *Rede* mit ihnen: An der Tür zählt es mehr als am Telefon.
5. Alle zwei Wochen gibt es ein *Straßenfest*. Bring etwas mit, setz dich zu jemandem, sag ein paar Worte oder schick einen Kuchen.
6. Ab 60 von 100 *sprechen sie für dich*, auf Ämtern und vor Gericht, und passen auf das Haus auf. Unter 30 sprechen sie gegen dich.
7. Ein *Streit* lässt sich beilegen: Entschuldige dich, bezahl jemanden zum Vermitteln, oder ihr trefft euch vor Gericht.

[Stand und Einzelheiten (auf Englisch)](MODS.md#neighbours)

#### Economy (Geld und Kosten)

Steuern, Lebenskosten, Rechnungen, Geldanlagen, ein Auto, das Papiere braucht. Geld bekommt Bedeutung.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Geld bekommt einen Zweck: *Lebenskosten*, *Steuern*, *Gebühren*, *Versicherung* und *Rechnungen*, nach den Tagen des Spiels. Preise sind *ohne Verkaufssteuer*, wie in Amerika: Die Steuer kommt nach jedem Kauf dazu.
2. Das *Geldgleichgewicht* bestimmt, was Arbeit bringt und was ein Tag kostet: *wie bisher*, *ausgewogen* oder *streng*. Ausgewogen: Eine Stunde in jedem Job bringt anfangs etwa $4,000 und im höchsten Rang $11,000, und die Miete kommt jeden Tag.
3. Was du nicht zahlen kannst, bleibt offen und wird eingezogen, sobald *Bargeld* da ist. Nach zwei Tagen ist es *überfällig*. Zahlst du nie, geht es *in Stufen*: Brief, ein Drittel vom Lohn, Erspartes, zuletzt ein Auto. Nie das Zuhause.
4. Du brauchst einen *Führerschein*, ein zugelassenes Auto und eine Versicherung. Mit Autoversicherung sieht sich ein Gutachter ein beschädigtes Auto an und zahlt. Es gibt auch Schutz für *Schäden bei anderen*, einen *Anwalt*, *Arbeitsausfall* und dein *Geschäft*.
5. Zahl $10,000 ein, die niemand erklären kann, und die Bank *ermittelt*: drei Tage ohne dein Bankgeld. *Papiere vorzeigen*, einen *Anwalt* schicken oder warten, alles kommt zurück.
6. Auf dem *Handy*: *Bank*, *Anlegen*, *Steuern*, *Lizenzen* und *Dokumente* mit deinen Lohnzetteln. Unter *Kredit*: *warum dein Score* so ist, Kredite für *Auto* oder *Geschäft*, *Raten* und ein *Plan mit Treuhänder*.
7. *Steuern*, im Test: in *Stufen* oder zu einem Satz, einmal am Tag, als *Angestellter* von jedem Lohn oder selbst zurückgelegt. Nach einer aufgerundeten Erklärung fragen sie vielleicht nach *drei Belegen*: Lohnzettel, *Fahrtenbuch* und woher Geld kam.
8. *Geld auf einen Blick*: was woher kam, was eine Stunde Arbeit bringt, ein *Budget*, dein nächstes Ziel. *Kontobuch*, im Test: jede Buchung jeder Mod mit Beleg, und nach dem Laden, ob Buch und Geld *übereinstimmen*.

[Stand und Einzelheiten (auf Englisch)](MODS.md#economy--money-balancer)

#### Planer

Ein Kalender für alle Teile, drei Ideen für heute, lange Ziele und ein Tagebuch, das sich selbst schreibt.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Ein Kalender für alle deine Mods: Gericht, Miete, ein Stammkunde, ein Geburtstag. *Sechs echte Minuten* vor einem Termin erinnert er dich und zeigt auf Wunsch den Weg.
2. Jeden Morgen hat er *drei Ideen* für den Tag: Arbeit, einen Menschen und eine Überraschung. Lässt du sie liegen, verlierst du nichts.
3. Sechs *Wege* mit je fünf Schritten: Zuhause, Arbeit, Menschen, Straße, Fahren, Sammeln. Sie bringen *Titel* und öffnen hier Neues.
4. Das *Tagebuch* schreibt sich selbst: ein paar Zeilen für jeden Spieltag, die letzten 30 Tage, auf Wunsch mit einem eigenen Satz. Es gibt es auch als *Textdatei*.
5. *Der lange Weg*, im Test: acht Kapitel vom Motelzimmer zum Haus, zur Firma und zu etwas Großem. Leute schreiben, warten auf dich und merken sich deine Antworten. Beginne ihn auf seiner Seite, ruhe oder beende ihn, wann du willst.
6. Setz dir ein *Ziel mit Geld*, im Test: Das Kontobuch zählt, was du verdienst, und das Tagebuch, was ein Tag gebracht und gekostet hat.
7. Mit *Handy-Apps* hast du alles auch auf dem Handy: Browser, dann Planer.
8. Schreib im Panel der Mod einen *eigenen Termin* auf, auf Wunsch für den Ort, an dem du stehst.

**Tasten:** Was könnte ich heute tun? (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#planner)

#### Arbeit

Eine Jobtafel für alle Jobs: Angebote, Ränge, die Neues öffnen, deine Zuverlässigkeit und kleine Jobs für den Anfang.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Eine Tafel für alle Jobs: auf dem Handy unter *Browser, Jobtafel* oder auf dieser Seite nach Nummer. Such dir einen aus, und die Mod dazu startet.
2. Die *Zuverlässigkeit* geht von 0 bis 100. Ein guter Job bringt 3 oder 4, ein abgebrochener kostet 8. *Kleine Jobs* brauchen nur dich; dreimal *Wache halten*, gut gemacht, zählt als Vertrag als Wachmann.
3. *Eine feste Stelle:* Bewirb dich am Handy oder in einer Jobvermittlung und beantworte drei Fragen. Dann hast du Vertrag, Chef, Probezeit und eine nächste Schicht. Mach an dem Tag diesen Job, und die Schicht zählt.
4. Versäumst du eine Schicht, gibt es erst ein Wort, dann eine Abmahnung, dann die Kündigung. *Krankmelden*, *freinehmen* oder *kündigen* geht über deinen Chef in den Kontakten. Eine Mission zählt nie als versäumt.
5. Was du im Gespräch verschweigst, kann herauskommen. Sag es, und manche Firmen nehmen dich trotzdem.
6. *Jobvermittlungen* gibt es in sechs Bürgerhäusern, die Seite zeigt den Weg: *Corinne Vale* kennt dein Arbeitsbuch, nennt passende Firmen, legt ein gutes Wort ein und zahlt eine Weile, wenn du gearbeitet und die Stelle verloren hast.
7. *Kurse* dauern etwa zehn Minuten und öffnen Türen: Stapler, Erste Hilfe, Wache, Lkw, Service. Nach dem Gefängnis oder mit Arbeitslosengeld sind sie kostenlos.
8. Jeder Job hat *fünf Ränge*. Arbeitsbuch, Vertrag und Zeugnis liegen in den Unterlagen. Wie streng dein Chef ist, richtet sich nach dem Ton von Better Life oder nach deiner eigenen Einstellung.

[Stand und Einzelheiten (auf Englisch)](MODS.md#work)

#### Führerschein und Brieftasche

Fahrschule, Theorie und praktische Prüfung. Eine App mit Ausweis, Führerschein und deinen anderen Papieren.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Zuerst wählst du: *Ich habe schon einen Führerschein*, dann ändert sich nichts, oder *Ich will ihn machen*. Ohne kannst du trotzdem fahren, nur die Polizei sieht das anders.
2. Die *Brieftasche* auf deinem Handy hat deinen Ausweis, deine Führerscheine, die Papiere des Autos, in dem du sitzt, Versicherung, Bankkarte und Zeitkarten. Die *Bürgerakte* sagt, wer du bist, was dir gerade offensteht und was warum nicht.
3. *Theorie*: zehn Fragen, acht müssen stimmen. Im *Lehrbuch* in der Brieftasche stehen alle Regeln und was sie kosten.
4. *Prüfungsfahrt*: Setz dich ans Steuer und starte sie am Handy. Die *Zeile oben* sagt, was zu tun ist. Der dritte Fehler beendet sie, ein Unfall sofort.
5. *Übungen* sind einzelne Aufgaben der Prüfung. Durchfallen kann man nicht. Für *Flugzeuge und Hubschrauber* gibt es zehn eigene Fragen und eine Flugprüfung: hoch, herum und dort hinunter, wo du angefangen hast.
6. Bei *zwölf Punkten* ist der Führerschein eine Woche weg, bei Neulingen bei *sechs*. Ein *Fahrkurs* nimmt vier weg.
7. Dein *Personalausweis* kann ein Bild von dir haben: *Bild aufnehmen* auf seiner Seite in der Brieftasche. Es ist ein *Platzhalter* und bleibt auf diesem PC.
8. Auch *Ausweis*, *Reisepass* und *Angelschein* sind in der Brieftasche. Wer ohne Schein angelt, bekommt erst eine Verwarnung, dann eine Strafe. Stell *Angelschein* auf *Leicht*, und niemand fragt.
9. Ein Schein läuft eines Tages ab: *Verlängere* ihn in der Brieftasche. Eine verlorene Karte *bestellst* du dort neu. Ein Laden schreibt wegen etwas, das du nie gekauft hast? *Melde* es, *sperre* deine Papiere, hol dir *neue*.

[Stand und Einzelheiten (auf Englisch)](MODS.md#licence-and-wallet)

#### Waffenscheine

Waffen brauchen einen Schein: Klassen, ein Kurs, eine Liste deiner Waffen und ein Verbot für alle, die Schaden anrichten. Dir wird nie eine Waffe weggenommen.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Waffen brauchen jetzt einen Schein: *Handfeuerwaffen*, *Jagdwaffen* und *Sammlerwaffen* haben je einen eigenen. Messer, Werkzeug und Leuchtpistolen bleiben frei.
2. Zuerst wählst du: *eintragen, was da ist*, oder *bei null anfangen*. Dir wird nie eine Waffe weggenommen.
3. Ein Schein beginnt mit einem *Kurs*: Marlene Okafor erzählt, was ihren Leuten passiert ist, du sagst, was du getan hättest. Im Waffenladen oder am Handy.
4. Dann stellst du den *Antrag*, wartest auf den Brief und übst für den Trageschein am *Schießstand*.
5. Auf der Straße gehört eine Waffe ins Holster. Wer von der Polizei sie in deiner Hand sieht, sagt dir, du sollst sie wegstecken.
6. Wer Schaden anrichtet, bekommt ein *Waffenverbot*. Ein Kurs, Bürgen und das Gericht machen es kürzer, eine Begnadigung beendet eins für immer.
7. Wie streng es ist, steht auf dieser Seite. Von Haus aus kannst du alles benutzen, und die Leute reagieren. *Waffenverbot jetzt aufheben* beendet jedes Verbot.

[Stand und Einzelheiten (auf Englisch)](MODS.md#gun-permits)

#### Handy-Apps

Mail, Kontakte, ein Browser und alle deine Unterlagen auf dem Handy, neben den Apps des Spiels. Bank, Steuern und Lizenzen kommen mit Economy.

**Von Anfang an an**, sobald *Better Life* läuft.

1. Tippe *K* an: Dein Handy kommt mit unseren Apps heraus, und das des Spiels ist nicht zu sehen. Hast du das Handy des Spiels in der Hand, wechselt dieselbe Taste zu unserem; ein Anruf geht vor.
2. *Post*: Briefe der Bank, der Ämter und von allen, die dir Rechnungen schicken. Vom Brief kommst du direkt zur passenden App, und manche kannst du *beantworten*.
3. *Kontakte*: alle, die du gerade anrufen kannst. *Verpasste Anrufe* und die *Mailbox* stehen oben; ruf innerhalb eines Tages zurück.
4. Wenn jemand anruft, hast du *bis zu drei Antworten*. Am Steuer ist es ein Ja oder Nein. Lieber Ruhe? Schalte *Leute dürfen anrufen* aus.
5. *Unterlagen*: jeder Vertrag, jede Police, Urkunde und jeder Bericht als Papier. Ein neuer Vertrag schickt dir auch einen Brief.
6. *Browser*: Kalender, Jobs, Nachrichten, deine Autos, Notizen zu Orten und Seiten der Stadt, etwa Häuser zum Verkauf.
7. *Kleinanzeigen*: Kauf etwas, warte auf die Post, verkauf es weiter. Sieh dir erst die *Sterne* an: Manche Pakete kommen nie.
8. *Bank*, *Anlegen*, *Steuern* und *Lizenzen* gehören zu *Economy (Geld und Kosten)*. Taste und Größe: ICH > Ansicht.

[Stand und Einzelheiten (auf Englisch)](MODS.md#phone-apps)

#### Kleine Läden

Ein eigener Laden, der nach der Uhr verdient: Ware, Kasse, Geschäftsführer, Räuber.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Eröffne einen Laden, *wo du stehst*: Imbiss, Waschanlage, Bar. Er verdient nach der *Spieluhr*, solange er offen ist und *Ware* hat. *Anmelden* geht im Rathaus oder etwas teurer per Telefon. Eine Bar braucht eine Lizenz.
2. Bestelle Ware oder *hol sie selbst* mit dem Auto zum halben Preis. Das Geld wartet *in der Kasse*: Hol es ab, bring es *zur Bank* oder bezahle eine *Geschäftsführung*, die dir jeden Morgen 85 % bringt.
3. *Preise und Personal* ist eine eigene Seite: billig oder teuer, einfache oder gute Ware. Stell Leuten, die Arbeit wollen, erst ein, zwei Fragen. Nicht alle sind ehrlich.
4. Personal will mehr Lohn, ist krank oder hat in die Kasse gegriffen. Kunden beschweren sich, und nicht immer mit Grund. Rede mit ihnen *im Laden* oder in den *Kontakten* auf dem Handy.
5. Ab und zu sieht sich jemand *die Kasse* oder *die Küche* an. Lass putzen, und sei ehrlich oder nicht.
6. Ein *Straßenstand* braucht keinen Laden: eine Genehmigung vom Rathaus, Ware und Leute, die einen Preis nennen. Komm in die Nähe eines Ladens, dann steht jemand hinter der Theke. *Bediene selbst*: sechs in drei Minuten, gib jedem, was passt.
7. Eine volle Kasse lockt *Räuber* an. Sei rechtzeitig da, dann laufen sie, oder rede mit ihnen: halt sie auf, zahl einen Teil oder mach ein Foto.
8. Drei Läden mit gutem Ruf können *eine Marke* tragen. Mit *Economy* ist ein neuer Laden größer, und seine Einnahmen werden besteuert. Verschlafene Stunden zählen höchstens zwölf.

**Tasten:** Hier die Kasse leeren (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#small-businesses)

#### Hinterzimmer

Ein Schwarzmarkt auf dem Handy: jeden Tag andere Angebote, tote Briefkästen, Verkäufer, die betrügen, und ein Auto, das sie suchen.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Ein erfundener Schwarzmarkt in den *Apps deines Handys*. Drück die Taste für die Apps, anfangs *K*.
2. Jeden Tag *vier bis sieben Angebote*. Zahl bar und hol dann rechtzeitig das Paket an einer Straße. Das *Vertrauen* sagt, wie oft du betrogen wirst.
3. Acht Verkäufer, jeder mit *eigenem Gebiet und eigener Art*. Gute Geschäfte schaffen Vertrauen, Zuspätkommen kostet es. Sieh unter *Wer es ist* nach.
4. *Feilschen*: 10, 20 oder 30 % weniger, jeweils mit Chance. Kauf *auf Kredit*: 15 % mehr, fällig nach einem Spieltag, etwa zwei Stunden.
5. *Triff sie persönlich*, vom ersten Geschäft an: Du siehst die Ware, und nachts ist es billiger. Sie merken sich, wie du sie behandelst, und warnen dich vielleicht. *Schau dich erst um*: zwei Autos mit laufendem Motor? Dann dreh um.
6. Sie suchen *ein Auto am Tag*, ein neues frühestens nach 40 Minuten Spielzeit: Stell es am Marker ab. Manche müssen heil sein oder nachts kommen.
7. Das *Aufsehen* wächst mit dem, was du kaufst. Je mehr, desto öfter ist ein Paket von der Polizei. Es sinkt jeden Tag.
8. Was ein *großes Ding* oder dein *Hund* bringt, wird für dich aufgehoben: gleich verkauft, oder für mehr an einen Käufer an der Straße. In einer Straße mit schlechtem Ruf will jemand *ein Zehntel*. Der *Hehler* für deine Tasche ist anfangs aus.

[Stand und Einzelheiten (auf Englisch)](MODS.md#backroom)

#### Freunde

Leute von der Straße werden Freunde: Triff sie, sie rufen dich an, und du verlierst sie, wenn du nie Zeit hast.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Stell dich auf der Straße neben jemanden und wähl *Die Person neben mir kennenlernen*. Bis zu sechs Leute können deine Freunde sein.
2. *Treffen:* Ein Freund wartet nicht weit weg, mit *Kartenmarker* an einem echten Café, einer Bar, Sehenswürdigkeit, einem Schießstand oder einer Rennstrecke. Dort stellt er dir zwei kleine Fragen.
3. Jeder hat ein *Wesen*, einen *Beruf*, zwei Vorlieben und einen Geburtstag. Der Beruf hilft einmal in drei Spieltagen: Mechanik, Pflege, Küche.
4. Sie rufen dich auch an, um sich zu treffen oder weil sie dich brauchen: *zehn echte Minuten* dafür. Ein Nein ist in Ordnung, klingeln lassen oder nicht kommen nicht.
5. Gemeinsame Zeit lässt die Freundschaft wachsen und beruhigt deine *Nerven*. Versetzen oder die Polizei mitbringen nicht.
6. Gute Freunde leihen dir Geld und stellen dir jemanden vor. Ab 75 würden sie *für dich arbeiten* (die Mod Crew). Wen du zu lange vergisst, der ist weg.
7. *Am Telefon reden* ist ein richtiges Gespräch: sie fragen zurück, und manche haben eine *Sorge*, die tagelang weitergeht. Dein Rat entscheidet, wie sie ausgeht.
8. Das Treffen braucht *OPTIONEN › Labs › experimentelles Spawnen*, das Telefon nicht. *Rechtsklick* auf sie, um zu reden. Im Gefängnis kommt dich der beste Freund besuchen.

**Tasten:** Ja, treffen wir uns (frei) · Jemanden kennenlernen (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#friends)

#### Fahrten

Eine Taxi-App auf dem Handy: Ein echtes Taxi kommt, du sitzt hinten, es fährt dich hin. Braucht das experimentelle Spawnen.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Drück die Taste für die Handy-Apps und wähle *Fahrten*: Ein echtes Taxi kommt und fährt dich. Es braucht OPTIONEN > Labs > *experimentelles Spawnen*.
2. Sag, wohin: zu deinem *Wegpunkt*, nach Hause, zu einer Klinik oder zum nächsten Essen, Laden oder Hotel. Die Orte kommen vom Teil *Kartenmarker*.
3. Wähle *Taxi*, *Komfort* oder *Luxus*. Die Seite zeigt den Weg, den Preis und wie lange das Taxi braucht.
4. Regen und Feierabendverkehr kosten mehr, eine *geteilte Fahrt* weniger. Du kannst auch Freunden ein Taxi schicken: *Für jemand anderen*.
5. Das Taxi hält neben dir: Drück die Taste bei *Einsteigen*. Du zahlst, wenn du drin sitzt. *Kein Weg zu dir?* Es wartet, wo es steht, und du läufst hin, ein Fünftel billiger.
6. Unterwegs bietet eine Taste *Fahrt überspringen* und *Hier aussteigen*. Am Handy kannst du auch um ein *schnelleres Tempo* bitten oder einen neuen Wegpunkt setzen und dorthin fahren.
7. Bewerte danach, wer dich gefahren hat, gern mit Trinkgeld. Dreimal vier oder fünf Sterne, und du hast *jemanden für dich*, 10 % billiger. Sie erinnern sich an dich und *bewerten dich auch*.

[Stand und Einzelheiten (auf Englisch)](MODS.md#rides)

#### Ausgehen

Ein Abend mit Freunden: Essen, Bar, Club und der Heimweg.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Ein Abend von etwa *dreißig echten Minuten*: etwas essen, eine Bar, ein Club und der Heimweg. Ab 18:00 Uhr, einmal am Spieltag.
2. Drück *Heute Abend ausgehen* auf der Seite. Mit *Freunde* kommen bis zu zwei Freunde, einer persönlich. Mit *Kartenmarker* sind es echte Orte.
3. Geh zu Fuß hin. An jeder Station triffst du eine kleine Entscheidung, und dein Freund hat etwas zu sagen. Die Preise bleiben im *Budget*, das du festlegst.
4. Vor Bar und Club steht ein *Türsteher*: keine Maske, keine Uniform, nicht schmutzig, nicht blutend. $50 können helfen. Nach fünf Abenden kennt er dich.
5. Getränke zählen in *Bedürfnisse*. Alkohol lässt sich abschalten.
6. Nach Hause mit dem *Taxi* (der Teil Fahrten), zu Fuß oder am Steuer. Bei einem betrunkenen Fahrer steigt niemand ein.
7. *Nächste Station* und *Den Abend beenden* sind immer da und kosten nichts.

[Stand und Einzelheiten (auf Englisch)](MODS.md#night-out)

#### Kasinoabend

Ein eigener Kasinosaal: Blackjack, Roulette, Automaten, Poker und kleine Spiele, mit dem Geld des Spiels, echten Quoten und einem Limit, das hält.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Ein eigener Saal: *Blackjack*, *Roulette*, drei *Automaten*, *Hold'em*, *Video-Poker* und fünf kleine Spiele. Nur das Geld des Spiels, keine Verbindung nach draußen. Aus, bis du es einschaltest.
2. Bleib zwischen 18:00 und 4:00 vor einem der drei Kasinos der Karte stehen und drück die Taste, die angezeigt wird.
3. An der *Kasse* kaufst du Chips. Wenn du gehst, werden sie von selbst ausgezahlt.
4. Leg zuerst fest, *wie viel du am Tag höchstens verlieren kannst*. Senken gilt sofort. Erhöhen gilt ab dem nächsten Spieltag, nie während du spielst. Ein Tag an den Tischen geht von Mittag bis Mittag.
5. Nichts ist für oder gegen dich gewichtet. *Die Quoten* sagt, was das Haus bei jedem Spiel behält. Auf Dauer gewinnt hier niemand.
6. Dana gibt die Karten. Drei Gäste sitzen an der Bar, und jeder hat einmal am Tag etwas zu sagen. Was du antwortest, hat Folgen.
7. *Sofort zeigen* springt ans Ende einer Drehung. *Aussehen und Tempo* macht alles schneller oder ganz ruhig.
8. Stufen kommen von gespielten Runden, nicht vom Geld. Sie bringen nur neue Farben für Tisch und Karten.
9. Stehst du mitten in einer Pokerhand auf, hast du gepasst. Ruft dich eine Mission oder Gefahr weg, kommen deine Einsätze zurück.
10. *Schluss für heute* und *Sieben Tage Pause* schließen die Tür für beide, Jason und Lucia. Niemand öffnet sie früher.
11. Ein großer Gewinn in der Nacht endet nicht an der Kasse: An der Tür kannst du ein Taxi nach Hause nehmen. Gehst du zu Fuß, hat vielleicht jemand das Geld gesehen.

[Stand und Einzelheiten (auf Englisch)](MODS.md#casino-night)

#### Dein Kanal

Du wirst bekannt für das, was du wirklich getan hast. Follower, alberne Sponsoren, Wellen der Wut. Alles erfunden, nichts geht online.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Du wirst bekannt für das, was du *wirklich getan* hast: eine Flucht, ein weiter Sprung, ein gewonnenes Rennen, ein geretteter Mensch. Alles erfunden, nichts geht online.
2. Wenn etwas Zeigenswertes passiert ist, wartet es zwei Tage auf der Seite und im *Browser* des Handys. Du entscheidest, ob und wie du es postest.
3. *Wie es war* ist sicher. *Etwas größer* bringt mehr Leute, bis jemand dahinterkommt. *Den anderen die Ehre* wächst langsam und macht Freunde.
4. *Sponsoren* zahlen gut und wollen dafür etwas Albernes: einen Spruch, ein Bad, einen Tag ohne Rasen. Wer den Vertrag bricht, zahlt den Vorschuss zurück.
5. Wenn Leute wütend werden, dauert es Tage. Entschuldigen, erklären, schweigen oder zurückschlagen: was hilft, hängt davon ab, ob sie recht haben.
6. Leute auf der Straße sprechen dich an. Was sie sich wünschen, zählt beim nächsten Beitrag mehr.
7. Werbung wird einmal am Tag bezahlt. Jason und Lucia haben jeweils einen eigenen Kanal.
8. Ein Fan, der dich anspricht, bleibt stehen und posiert für das Bild. Je größer dein Kanal, desto mehr Leute kennen dich im Gespräch vom Handy.

[Stand und Einzelheiten (auf Englisch)](MODS.md#your-channel)

#### Stempelheft

Stempel für die Sehenswürdigkeiten, acht Rundreisen und Führungen mit Gästen, die alle etwas wollen.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Ein kleines Buch mit 44 leeren Feldern. Steig bei einer *Sehenswürdigkeit* aus, bleib kurz stehen, und sie bekommt ihren *Stempel*.
2. Die Orte gehören zu *acht Rundreisen*, vom Strand bis zum Berg. Wer alle Stempel einer Reise hat, bekommt einmal eine kleine Summe vom Fremdenverkehrsamt.
3. Jede Reise, die du kennst, kannst du anderen zeigen: *Führung machen*. Bis zu drei Gäste warten auf dich, mit Gepäck und Wünschen.
4. Jeder Gast *will etwas*: eine ruhige Fahrt, ein Bild, etwas zu essen, eine wahre Geschichte. Was sie unterwegs sagen, verrät es dir.
5. An jedem Halt erzählst du ihnen etwas. Die Wahrheit oder etwas Schöneres. Manche wissen es besser.
6. Der Lohn hängt von Halten, Gästen und deinen *Sternen* ab. Fünf Ränge, von Ferienhilfe bis Stimme von Leonida. Mit *Arbeit* stehen Führungen am Brett.
7. Du kannst jederzeit abbrechen. Die Gäste nehmen ein Taxi, und du bezahlst es.

[Stand und Einzelheiten (auf Englisch)](MODS.md#stamp-book)

#### Draußen

Zelt aufbauen, kochen, am Feuer sitzen, Tiere beobachten und am Morgen weiterziehen.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Bau ein Zelt auf, koch, setz dich ans Feuer, schlaf und zieh weiter. *Ausrüstung* und *Vorräte* kaufst du auf der Seite: $120, $300 oder $600.
2. Geh mindestens *60 m von jeder Straße* und von Läden weg, oder auf einen *Zeltplatz*, und drück *Lager hier aufbauen*. Am Feuer: kochen, sitzen, reden, schlafen, einpacken.
3. In einem *Park* oder auf einem Platz brauchst du die Erlaubnis der Stadt oder zahlst eine Nacht, sonst kommt ein Ranger. Pack ein, bevor du gehst: Sonst bleibt ein Viertel der Ausrüstung zurück.
4. Die App *Draußen* auf dem Handy: *Nach Spuren suchen*, dann langsam und gegen den Wind. *Eine Wanderung* mit drei Halten, ein Logbuch für deinen Fang.
5. Die *Wildtierbehörde* hat einen Auftrag am Tag: zählen, ein Bild machen (Fotomodus) oder einer Fährte folgen. *Melde* ein verletztes Tier, die Ranger danken es dir.
6. Jagen: Schalte *Die Jagd hat Regeln* ein. Dann gibt es *Jagdzeiten*, eine Zahl pro Tag und geschützte Tiere. Zuerst kommen ein *Kurs* und Klasse J von Waffenscheine.
7. Das Falsche geschossen? *Ruf die Ranger selbst an* und zahl die Hälfte. Zwei Ranger kontrollieren, und sie erinnern sich an dich. Was nicht klar deins ist, wird dir nie vorgehalten.
8. *Fleisch* kommt in die Pfanne, nach Hause, zu Nachbarn oder in eine Küche. *Tiere, die ich gesehen habe* füllt sich von selbst, mit deinem besten Foto.

[Stand und Einzelheiten (auf Englisch)](MODS.md#outdoors)

#### Wohnmobil

Ein Wohnmobil oder Transporter von dir ist ein kleines Zuhause: schlafen, kochen, eine Kiste für deine Sachen, auf dem Zeltplatz oder wild.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Ein eigener *'78 Journey*, *'83 Moocher* oder *'95 Trotter* ist ein kleines Zuhause, ein Transporter wird eins, wenn du ihn *ausbaust*. Dir gehören die, die du in der App *Forecourt* gekauft hast (der Teil *Markt-Apps*).
2. Park ihn, steig aus und nimm die Taste an seiner Seite: *schlafen*, *kochen*, Sachen in die *Kiste* legen oder dich *umziehen*. Das Innere siehst du nie: Für eine Nacht wird der Bildschirm dunkel.
3. Auf einem *Zeltplatz* kostet eine Nacht eine kleine Gebühr. Überall sonst ist sie frei, aber am Morgen klopft vielleicht die *Polizei*, mitten in der Stadt eher.
4. Er bleibt, wo du ihn abgestellt hast. Was in der Kiste liegt, gehört zu *diesem Wagen*: Verkaufst du ihn, kommen deine Sachen zurück; endgültig gestohlen, verschrottet oder beschlagnahmt sind sie mit ihm weg.

**Tasten:** Was du am Wagen tun kannst (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#camper-van)

#### Markt-Apps

Neue und gebrauchte Autos kaufen, bei Auktionen bieten, eine erfundene Münze handeln und Lebensmittel liefern lassen, alles am Handy.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Drück die Taste für die Handy-Apps. *Forecourt* ist für Autos, *Gavel* für Auktionen, *Conch* eine erfundene Münze, *Larder* für Lebensmittel, *Locator* findet deine Autos.
2. *Forecourt*: Kauf einen Neuwagen sofort oder auf Raten. Er wartet nach drei Minuten bei einem Händler, und *Zeig mir den Weg* führt dich hin. Dafür braucht es OPTIONEN > Labs > *experimentelles Spawnen*.
3. *Gebrauchtwagen* werden dir erst gezeigt. Sieh das Auto an, fahr es drei Minuten und bring es zurück: Jeder Mangel, den du findest, drückt den Preis.
4. *Deine Autos bleiben, wo du sie parkst*. Niemand bringt eins: Merk dir die Straße oder schau in *Locator*, die App findet Autos mit *Tracker*. Manche haben einen, sonst baut ihn eine Werkstatt ein. Unerreichbare Autos kann man *bergen* lassen.
5. *Gavel*: Ein Gebot kostet nichts, bis du gewinnst. Nenne dein Höchstgebot, und die App bietet für dich. Auch deine eigenen Autos kommen unter den Hammer. Ein Händler gibt nie mehr, als das Auto dich gekostet hat.
6. Die Bieter sind Leute, die wiederkommen. Öffne einen in einem Los: Frag, was ihm das Auto wert ist, bluffe oder versprich ihm das nächste Los. Manche sagen weniger, als sie meinen, und sie merken sich leere Worte.
7. *Conch* steigt so oft, wie er fällt, und jedes Geschäft kostet eine Gebühr: Im Schnitt verlierst du. Über $5,000 kommt alles Geld von deinem Konto. Nichts wird doppelt bezahlt, auch nicht, wenn du dazwischen einen Spielstand lädst.
8. *Larder*: Essen für deine Küche braucht den Teil *Bedürfnisse*. Dinge für deine Tasche bringt ein Fahrer, oder sie stehen in einem Karton neben dir.

[Stand und Einzelheiten (auf Englisch)](MODS.md#market-apps)

#### Läden und Schalter

Läden, Zapfsäulen, Geldautomaten, Bank und Hotel als eigene Seiten, mit Leuten hinter der Theke, die sich an dich erinnern.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Geldautomaten, Zapfsäulen, Läden und Schalter bekommen eigene Seiten. Jede Art hat ihren Schalter auf der Seite des Teils; aus heißt: das Menü des Spiels.
2. Bleib vor einem Laden, einer Bank oder einem Hotel stehen. Ein Hinweis öffnet den Schalter. Kartenmarker muss an sein, sie kennt die Orte.
3. *Ist es der falsche Laden?* Wähle auf der Seite "Das stimmt nicht" und sag, was es ist. Es wird gemerkt.
4. Die Leute hinter der Theke kennen dich nach einer Weile. Komm oft und sei freundlich, dann hast du etwas davon. Bedrohst du sie, merken sie sich das auch.
5. *Tanken:* Halte an der Zapfsäule, wähle eine Sorte, hör auf, wann du willst. Zahle an der Säule oder drinnen. Fahr nicht weg, ohne zu zahlen.
6. *Bank:* Kredit, Erspartes und Rechnungen brauchen Economy. Zapfsäule und Waschanlage brauchen Autopflege.
7. *Räume zum Hineingehen:* über 800 Cafés, Läden, Büros, Praxen, Hotels und Wohnungen. Stell dich vor den Eingang, eine Taste bringt dich hinein. Geh zur Theke, und hinaus geht es durch dieselbe Tür.
8. *Echte Empfänge:* das Bürgeramt im *Harrelson-Gebäude*, die Kanzlei *Harper Simmons*, die Versicherung im *Limit Tower*, die Jobvermittlung im *Cospace*, das Maklerbüro *Caminos Associates*. Geh von der Straße hinein, solange am Empfang jemand sitzt.
9. *Echte Tresen:* In rund 150 Banken, Läden und Restaurants des Spiels wirst du direkt am Tresen bedient. Geh durch die Tür hinein und stell dich an die Kasse, solange dort jemand arbeitet. Wo das Spiel selbst verkauft, bleibt sein eigenes Menü.
10. *Andenken und Hotels:* Neun Andenkenläden verkaufen Kleinigkeiten an der Kasse, Kleidung und Sonnenbrillen verkauft das Spiel selbst. An den Empfängen von *Hotel Sapphire*, *The High Life*, *High Tide* und *Rico Huxley* bekommst du ein Zimmer.
11. *Kirche, Gericht, Abendschule:* Jede gibt es einmal, und jede Kirche, jedes Gericht und jede Schule der Karte führt hinein. In der Kirche kannst du beten, etwas geben, mit dem *Pastor* reden oder helfen. *Sonntags von zehn bis zwölf* ist Gottesdienst.
12. In einer Mission ist jeder Laden der des Spiels.

[Stand und Einzelheiten (auf Englisch)](MODS.md#shops-and-counters)

#### Hardcore

Ein schwereres Spiel: Was es ändert, steht auf seiner Seite.

1. Macht das Spiel schwerer und echter. Wähle *Realistisch* oder *Hardcore* auf der Seite.
2. Du heilst langsam oder gar nicht, wirst schwer verletzt langsamer und bist früher außer Atem. *Kopfschüsse töten.*
3. Im Auto legt <kbd>Entf</kbd> den Sicherheitsgurt an. Ohne ihn kostet ein harter Unfall Gesundheit: je schneller du warst, desto mehr.
4. Die Polizei merkt sich das *Auto deiner Flucht* und verwarnt dich fürs Rasen, wenn sie es sieht. Sterben kostet eine Krankenhausrechnung.
5. *Ein Leben*: Beginn einen Lauf auf der Seite. Er zählt Tage, Geld und Taten, bis du stirbst. Deine Spielstände bleiben, wie sie sind.
6. Das *Regelbuch* stellt Bedürfnisse, Verletzungen, Schießereien, Police Supremacy und Economy mit einer Stufe ein. *Herausforderungen*: keine Schusswaffe, nie am Steuer, bei null anfangen.
7. In Missionen des Spiels zählt nichts davon. Jeder Teil hat seinen eigenen Schalter; änderst du einen, heißt die Stufe *Eigene*. *Aus* stellt alles zurück.

**Tasten:** Gurt an / ab <kbd>Entf</kbd>

[Stand und Einzelheiten (auf Englisch)](MODS.md#hardcore)

#### Körpergefühl

Dein Zustand zeigt sich: Schweiß, nasse Kleidung, ein Herzschlag am Bildrand. Ein schwankender Blick und unruhiges Zielen sind im Test.

1. Dein Zustand zeigt sich an deiner Figur und auf dem Bildschirm: Schweiß, nasse Kleidung, ein Herzschlag, wenn du schwer verletzt bist.
2. Die *Sicht schwankt*, wenn du außer Atem bist, zittert, wenn dir kalt ist, und driftet, wenn es zu heiß ist oder du betrunken bist. Nur das stärkste Zeichen zeigt sich.
3. Mit Verletzungen und Bedürfnissen machen ein verletzter Arm und blanke Nerven dein Zielen unruhig.
4. In Missionen des Spiels macht es Pause. Jedes Stück hat seinen eigenen Schalter auf seiner Seite. Blut, der Look des Spiels bei wenig Gesundheit und das Blutungsmerkmal sind im Test.

[Stand und Einzelheiten (auf Englisch)](MODS.md#body-feedback)

### Die Stadt

#### Stadtverkehr

Fahrer reagieren auf deine Lichthupe, stören sich an dir und wollen Unfälle geregelt haben. Sirenen, Berufsverkehr, Ereignisse im Verkehr.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Die anderen Fahrer bekommen Charakter: Sie reagieren auf deine Lichthupe, stören sich an dir und wollen Unfälle geregelt haben.
2. Setz dich in ein Auto und fahr hinter jemandem her.
3. Drück <kbd>Bild auf</kbd>: Du gibst dem Auto vor dir Lichthupe. Manche *geben Gas* oder *machen Platz*, manche *bremsen* oder werden wütend.
4. Auto angefahren? Der Fahrer steigt aus. *Stell dich dazu*: zahl, melde es der Versicherung, streite oder frag jemanden, der es gesehen hat. Oder fahr weg und hoff, dass niemand dein Kennzeichen notiert.
5. Jemand ist *verletzt*? Bleib da: Ein Krankenwagen und eine Streife kommen. Fährst du weg, ist es Fahrerflucht. Einen Tag später *schreiben sie dir*.
6. *Parken:* Ein Auto auf der Straße bekommt nach zehn Minuten einen Strafzettel. Daneben und in den Parkhäusern steht es sicher. Ein *geparktes Auto* gerammt? Lass einen Zettel da oder hoff, dass niemand hinsah.
7. Mit *Sirene* machen die Autos vor dir Platz. *Berufsverkehr* (anfangs aus) füllt die Straßen nach der Uhrzeit, und ein Viertel ist schlimmer als der Rest: Die Nachrichten sagen, warum.
8. *Ereignisse:* ein liegengebliebenes Auto, ein wütender Fahrer, ein Anhalter, ein Autodieb, ein Unfall anderer. Steig dort aus und *sieh erst nach*: Nicht jeder braucht einen Krankenwagen, und Herausziehen kann es schlimmer machen.

**Tasten:** Auto vor dir anblinken <kbd>Bild auf</kbd>

[Stand und Einzelheiten (auf Englisch)](MODS.md#city-traffic)

#### Straßenleben

Den Leuten um dich passiert etwas: Diebe, Räuber, jemand ist umgekippt. Die Straße merkt sich, was du tust.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Ab und zu passiert etwas in deiner Nähe, mit Leuten, die *schon auf der Straße* sind. Sie sind auf der Karte markiert, die Aufgabe steht oben. Es gibt sechzehn Arten, jede mit Schalter.
2. *Handtaschendieb:* fang ihn zu Fuß. *Schlägerei:* ziele oder stell dich dazwischen. *Ohnmacht:* bleib 6 s daneben. *Verirrte Touristen:* bring sie zur Markierung.
3. *Musik, betrunken, verwirrt, Streit, Spende, Antrag, offenes Auto:* Geh hin und wähle. Es gibt zwei oder drei Auswege, und nicht jeder ist nett.
4. *Jeder Stadtteil* hat seine eigene Meinung über dich. Nur was jemand sieht, zählt, und einen Tag später wissen es die Viertel nebenan.
5. Wem du geholfen oder wen du gefasst hast, kann ein, zwei Tage später *wiederkommen*. Und *die Straße erinnert sich:* Drei Tage lang drehen sich Leute dort, wo du Gutes oder Schlechtes getan hast, zu dir um, filmen oder winken.
6. *Panik steckt an:* Einer läuft vor einer Gefahr weg, und ein paar daneben laufen mit. Und jemand kann *filmen,* was du tust: Ziele auf die Person oder geh hin, sonst kennt man dich einige Tage lang aus dem Clip.
7. *Gangs* merken sich dich auch. Tust du einem weh, sind sie gegen dich; Geschenke und Pakete machen Freunde. Jobs und Ränge sind ein Schalter unter *Im Test*.
8. Probier eins aus: *Jetzt ein Ereignis starten* im Panel. In einer belebten Straße klappt es am besten.

**Tasten:** Bei einem Ereignis Ja sagen (frei) · Jetzt ein Ereignis starten (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#street-life)

#### Leute antworten

Passanten melden sich zu Wort, mit den Stimmen des Spiels: wenn du in sie hineinläufst, auf sie zielst, sie rettest, verletzt bist oder gesucht wirst. Sie erinnern sich an dich.

1. Passanten sagen etwas Passendes: wenn du sie anrempelst, auf sie zielst, sie rettest oder wenn du verletzt bist, gesucht wirst oder ein schnelles Auto fährst.
2. Sie sprechen mit den Stimmen des Spiels. Hat eine Stimme keine solche Zeile, steht ein kurzer Text neben der Person.
3. Sie sehen noch mehr: deinen Hund, neue Kleidung, eine Maske, ein Auto in Trümmern, deinen Ruf im Viertel und was die *Stadtnachrichten* schreiben.
4. Antworte: leg die Taste *Antworten: aussuchen, was du sagst* fest. Du hast acht Sekunden, fünf Arten zu antworten und danach noch eine Runde.
5. Sie merken sich dich eine Weile: Sei grob oder nett und triff sie wieder.
6. Es ist mit Absicht selten. *Wie gesprächig* und *Pause nach einer Bemerkung* ändern das, und jeder Anlass hat einen eigenen Schalter.
7. *Hupe*, und sie stören sich daran. Tut das nie jemand, stell *Meine Hupentaste* auf die Taste, mit der du hupst.
8. Sie bemerken auch *Blut*, *Alkohol* und *Schmutz* an dir. Fragt jemand nach deinem Hund, sag ja: Er setzt sich, und sie streicheln ihn.

**Tasten:** Meine Hupentaste (frei) · Antworten: aussuchen, was du sagst (frei) · Ihnen antworten: freundlich (frei) · Ihnen antworten: frech (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#people-answer)

#### Gespräche

Rede mit jedem: Wer sie sind, die Uhrzeit, das Wetter und was du getan hast, entscheiden, was sie sagen. Sie erinnern sich an dich, und ab und zu sprechen sie dich zuerst an.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Sprich mit Leuten, und sie reagieren: Was sie sagen, passt zu ihnen, zur Uhrzeit, zum Wetter und zu dem, was du getan hast. Wer es *gesehen* hat, spricht dich zehn Minuten lang darauf an: Erkläre es, entschuldige dich oder zahl einen Kaffee.
2. Hände leer, schau jemanden an, der höchstens vier Meter weg ist, und klick *kurz* die rechte Maustaste. Der eigene Fokus des Spiels auf sie bleibt weg, außer bei Personen der Story oder eines Ereignisses.
3. Antworte mit 1 bis 9, den Pfeiltasten oder der Maus; das Zeichen › öffnet weitere Antworten. Weggehen oder ein zweiter Rechtsklick beendet es. In einer Mission bleiben alle dem Spiel überlassen.
4. Sie merken es sich. Wer dir den Namen sagt oder länger mit dir redet, ist *bekannt*: Du triffst die Person am üblichen Ort zur selben Stunde oder nach Verabredung.
5. *Etwas fragen*, dann *Ich will noch etwas fragen*: Gerüchte, Arbeit oder was ihnen Sorgen macht. Manche haben eine *Geschichte*, erzählt über drei bis fünf Treffen.
6. Jemand telefoniert nach einer Drohung? Du hast *zehn Sekunden*, um noch einmal mit der Person zu reden oder zu gehen.
7. In Polizeikleidung gibt es *Polizeiarbeit*: Papiere, Zeugen, eine Festnahme. Der Streifenwagen von *Städtische Dienste* holt die Person ab.
8. Eigene Sätze kommen in *my_lines.txt* im Ordner des Teils. Für Autoren: *docs/lua-api.md*, Conversations, und *examples/small-mission*.

**Tasten:** Taste zum Reden, neben dem Rechtsklick (frei) · Durchs Autofenster reden (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#conversations)

#### Police Supremacy

Die Polizei macht Polizeiarbeit: Sie hält an, straft und nimmt fest, dich und andere.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Die Polizei macht jetzt *Polizeiarbeit*. Rasen, ein Unfall oder ein *gestohlenes Auto* zählen, wenn ein Polizist es *sieht*: anhalten, sitzen bleiben, Papiere zeigen. Wer weiterfährt, bekommt einen Stern. Mit *Verkehrskontrolle* kommt er ans Fenster.
2. Was jemand gesehen hat, kommt in deine *Akte*. Nach einem Urteil ist es eine *Verurteilung*: Arbeitgeber und Bank sehen sie auch. *Unterlagen*, *Register* sagt, wie lange jeder Eintrag bleibt, was er bewirkt und was du tun kannst.
3. Was du nicht zahlst, bringt zwei Mahnungen, dann einen *Haftbefehl*: Die nächste Kontrolle endet mit einer Festnahme. Zahl hier oder am Handy, und er ist weg. Eine offene Sache bringt vielleicht einen *Ermittler*: gib es zu, schweig oder erzähl etwas.
4. Kein Polizist in der Nähe? Dann kann nur ein *Zeuge* sie rufen, und das dauert 12 Sekunden: Ziele auf den roten Marker oder zahl 100 $. Sie haben angefangen? *Bleib* 20 Sekunden: Deine Sterne warten, und es ist nur ein Vermerk.
5. Ein oder zwei Sterne? Waffe weg und *stillstehen* bei einem Beamten: ein Bußgeld oder, mit *Gefängnis*, auf Wunsch eine kurze Strafe. Mit Sternen niedergeschossen, *warten sie auf dich* vor dem Krankenhaus (im Test).
6. Wer nahe einem Polizisten prügelt oder Autos stiehlt, wird *festgenommen*, auch wer *dich angreift*, wenn ein Polizist es sieht. Schlag nur mit den *Fäusten* zurück, und dir wird nichts vorgeworfen. Geschossen wird nur auf Schützen. *Städtische Dienste* holt sie ab.
7. Wie streng das Leben ist, wählst du: *entspannt*, *ernst* oder *streng*, für alle Teile zugleich. Im Test: Bei drei Sternen kann ein *Nagelband* vor dir liegen, mit einer Lücke daneben. Anfangs aus: *Kontrollpunkte*, eine *Polizeiuniform*, Polizisten, die dich *umreißen*.
8. Sitzt du im Wagen oder hältst eine Waffe, *sagt dir* ein Polizist in der Nähe, was du tun sollst (im Test): aussteigen, Waffe weg, still stehen. Läufst du weg, kommt erst eine Warnung. In Handschellen kannst du *reden*, schweigen oder einen *Anwalt* verlangen.

**Tasten:** Zeugen bezahlen (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#police-supremacy)

#### Tatort

Wo etwas Schlimmes passiert ist, sperrt die Polizei die Straße: Absperrungen, Spurensicherung, Scheinwerfer in der Nacht, Schaulustige und die Presse.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Wo jemand *getötet oder schwer verletzt* wurde, sperrt die Polizei die Stelle ab. Dafür müssen die *Städtischen Dienste* an sein. Alles davon ist im Test.
2. Zwei Leute von der Polizei stellen auf beiden Seiten Absperrungen auf, und die Autos *kehren um*. Wenn du fährst, such dir einen anderen Weg.
3. *Hinter dem Band* hast du nichts zu suchen: zwei Warnungen, dann eine Strafe. Im Dienst darfst du hinein.
4. Die *Spurensicherung* geht von Spur zu Spur. Nachts stehen dort *Scheinwerfer*. Was sie findet, zählt am Ende.
5. Sprich mit *der Polizei* oder mit den Schaulustigen. Du kannst sagen, was du gesehen hast. Nicht alle sagen die Wahrheit.
6. Vielleicht fragt dich auch die *Presse*. Was du sagst, steht in der Zeitung, und jemand könnte es sich merken.
7. Warst *du* es? Dann kannst du die Patronenhülsen aufheben, bevor du gehst, oder dich fernhalten. Acht Stunden später steht dort niemand mehr.
8. Ein oder zwei Tage später gibt es ein *Ergebnis*. Wo jemand gestorben ist, stehen drei Tage lang Kerzen und Blumen.

[Stand und Einzelheiten (auf Englisch)](MODS.md#crime-scene)

#### Gefängnis

Nach einer Festnahme, wenn du Ja sagst: eine kurze Strafe in Hamlet, mit Aufgaben, die sie verkürzen, und Kaution.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Im Test. Nach einer Festnahme wirst du gefragt, ob du in *Hamlet* eine Strafe absitzen willst. Sagst du nein, passiert nichts. Stellst du dich bei *Police Supremacy*, heißt die Wahl Strafe oder Bußgeld. Auch *Akte und Gericht* kann dich herschicken.
2. Ein Tag dort dauert zehn echte Minuten, nach der Uhr des Gefängnisses: *Appell, Frühstück, Arbeit, Hof, Abendessen, Einschluss*. Eine kurze Strafe beginnt kurz vor dem Hof. Zuerst *nimmt ein Polizist dich und deine Waffen auf*. Sie bleiben deine.
3. Du schläfst und isst im *Zellentrakt* des Spiels, neben dem Hof. Mit *Läden und Schalter* gibt es für die Arbeit eine *Werkstatt*. Kommt ein Raum nicht, springt die Halle der Polizeiwache ein.
4. Geh zu einem Symbol und benutze es. *Arbeit* hat mehrere Schritte, bringt Lohn und verkürzt die Strafe. Gute *Führung* auch, zusammen höchstens ein Drittel.
5. Im Hof sind ein Wärter und zwei von vier Häftlingen. Der *Schläger* will vielleicht Geld: Wärter rufen, zahlen, standhalten oder weggehen. Waffen und Prügeleien lösen *Alarm* aus. Ein Anruf am Tag, bei längerer Strafe ein Besuch.
6. *Kaution zahlen* beendet es jederzeit, außer nach einer Tötung. Du wirst vorher gefragt, und es ist echtes Geld. *Nie gesucht* und *Polizei ignoriert dich* sind währenddessen an und danach wieder wie vorher.
7. Eine Strafe des Gerichts kann mit dem *Kautionsbüro* drei Tage warten, oder eine kurze wird abends verbüßt: *Freigang*. Stirbst du da drin, wachst du auf der *Krankenstation* auf, und die Strafe geht weiter.
8. *Abbrechen* bringt dich immer sofort dorthin zurück, wo du warst. Diesen Teil auszuschalten auch. *Ausprobieren* zeigt alles ohne Festnahme.
9. Nach zehn Minuten oder mehr oder einem Urteil des Gerichts folgt *Bewährung*: zwei Gespräche mit dem *Bewährungshelfer* auf einer Wache, keine Waffe vor der Polizei, ein Abend zu Hause. Ein *Neuanfang* bringt drei Firmen, ein Paket und ein Zimmer. Beenden: auf der Seite.

**Tasten:** Kaution zahlen (frei) · Der Tagesplan (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#prison)

#### Akte und Gericht

Was du getan hast, bekommt einen Termin, einen Anwalt und ein Urteil. Du kannst dich bis zum letzten Moment vorbereiten.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Eine *mittlere* oder *schwere* Tat oder die dritte kleine innerhalb von fünf Spieltagen bringt eine *Vorladung*. Sie kommt per Mail und steht in *Unterlagen* auf deinem Handy.
2. Das Papier zeigt das *Risiko einer Verurteilung* und woraus es besteht. Was du vor der Verhandlung tust, ändert es.
3. Nimm dir einen *Anwalt* in einer Kanzlei oder am Handy. Persönlich *bereitet er eine Sache* mit dir vor (im Test). Bezahl den *Schaden* oder sprich mit dem *Zeugen* in der Nähe des Tatorts. Jede dritte Bestechung fliegt auf.
4. Sei *pünktlich* am Gericht, sauber und ohne Waffe in der Hand. Die Verhandlung sind vier kurze Fragen, im *Gerichtssaal*, wenn Läden und Schalter an ist.
5. Keine Zeit? Zieh sie für $500 *vor* oder lass *schriftlich* ohne dich entscheiden.
6. Das Urteil: frei, eine Geldstrafe, Sozialstunden, Bewährung, Fahrverbot, ein Kurs oder Gefängnis. *Nicht schuldig* bringt dein Bußgeld zurück.
7. *Etwas Schweres* kostet einen Teil deines Geldes, ein paar Minuten Gefängnis und eine lange *Bewährung*. Wirst du vor ihrem Ende wieder verurteilt, sitzt du auch den *Rest* ab (im Test).
8. Eine kleine Geldstrafe oder ein Urteil findest du ungerecht? *Berufung* innerhalb von sieben Tagen. Ein Urteil kann auch härter werden.
9. Keine Straftat, aber vor Gericht: *Geschworenendienst*, bei dem deine Stimme entscheidet, und *kleine Klagen* um Lohn, Kaution oder Schaden. Nur neugierig? *Ausprobieren: jetzt eine Verhandlung* hat keine Folgen.

[Stand und Einzelheiten (auf Englisch)](MODS.md#record-and-court)

#### Gerichtsbüro

Kleine Forderungen: ein Lohn, eine Kaution, eine Delle oder eine schlechte Reparatur. Du sammelst Beweise, und ein Richter entscheidet.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Jemand schuldet dir Lohn, eine Kaution oder den Preis einer Beule, oder will so etwas von dir. Das ist kein Verbrechen, und es endet vor dem *Gericht für kleine Klagen*.
2. Ein Brief sagt, worum es geht und bis wann du antworten sollst. Das Papier liegt auf deinem Handy in *Unterlagen*: *Kleine Klagen*.
3. Sammle erst *Beweise*: Schreib es auf, mach Fotos, wo es passiert ist, frag jemanden vom Fach oder jemanden, der dir vertraut.
4. Eine *Mahnung per Einschreiben* kostet wenig. Manche zahlen, wenn sie den Stempel sehen.
5. *Reiche sie ein*: im Gericht zwischen 9 und 16 Uhr oder am Telefon, dann teurer und einen Tag später.
6. Die Verhandlung besteht aus zwei oder drei Entscheidungen. Komm selbst oder lass dich am Telefon hören: Dann glaubt man dir etwas weniger.
7. Du schuldest etwas? Zahl es, biete die Hälfte an oder lass das Gericht entscheiden. Was du nicht auf einmal zahlen kannst, geht in *vier Teilen*.
8. Ohne ein Wort von dir wird *ohne dich* entschieden.

[Stand und Einzelheiten (auf Englisch)](MODS.md#court-office)

#### Verkehrskontrolle

Ein Streifenwagen hält dich an, der Polizist kommt an dein Fenster und will deine Papiere sehen.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Du warst *zu schnell*, sie wollen deine *Papiere* sehen, oder dein Wagen *passt auf eine Beschreibung* (im Test): Ein Streifenwagen kommt mit Licht von hinten. Fahr *rechts ran* und halt an. Wer bremst, bekommt mehr Zeit.
2. Bleib im Auto. Ein Beamter geht an *dein Fenster*, der andere behält dich im Auge. Beide fahren weg, wenn es vorbei ist.
3. Das Panel zeigt, *wie viel Geduld* sie noch haben. Sei höflich, scherze, widersprich oder schweige: Ruhige verzeihen mehr, Strenge lachen nicht. *Sie erinnern sich* wochenlang an dich: eine Lüge, eine Verwarnung, ein gutes Wort.
4. *Kein Führerschein*: erst Strafe und ein Tag Frist, dann bleibt das Auto stehen, beim dritten Mal wirst du *verhaftet*. *Entzogen*: Es bleibt sofort stehen. Es bleibt deins, auf der Karte markiert. Fährst du *zu früh* los, weiß es die nächste Streife.
5. Zu viel getrunken, ein gestohlenes Auto oder ein *Haftbefehl*? Das wird ernst. Du kannst Geld anbieten. Wenige nehmen es. Die *Punkte warten*, bis der nächste Tag vorbei ist: *Widersprich* in Unterlagen, und es zählt, was du am Fenster gesagt hast.
6. Hältst du nicht an, kommt noch eine Warnung. Danach steht es in deiner *Akte*. Einen Stern gibt es nur, wenn du das einschaltest.
7. *Das hier beenden* auf der Seite oder auf einer Taste beendet es jederzeit, ohne Folgen. *Test: eine allgemeine Kontrolle* zeigt dir sofort eine.
8. Im Test. Anfangs aus: *Kontrollstellen* am Straßenrand.

**Tasten:** Das hier beenden (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#traffic-stop)

#### Verkehrsregeln

Das Tempolimit der Straße im Bild. Rasen, rote Ampeln, der Gehweg und Fahren gegen den Verkehr sind Verstöße.

1. Straßen haben ihr eigenes *Tempolimit*: Das Spiel kennt es, und dieser Teil zeigt es auf dem Bildschirm.
2. Zu schnell fahren, rote Ampel, Gehweg, gegen den Verkehr, ein Auto oder jemanden anfahren und betrunken fahren sind Verstöße. Ein *Beamter muss es sehen*.
3. Der Teil *Verkehrskontrolle* schickt den Beamten an dein Fenster. Ohne ihn hält dich *Police Supremacy* an, und ohne beide bekommst du ein Bußgeld.
4. *Blitzer*: Dreißig stehen fest, drei wandern jeden Tag. Ein Blitz, und ein oder zwei Spielstunden später ein *Brief* mit Bußgeld und Punkten.
5. Sieben saubere Spieltage nehmen *drei Punkte* weg. Der *Fahrkurs* auf dieser Seite nimmt vier: Notbremsung, Limit halten, rückwärts fahren.
6. Ein Strafzettel wird sofort bezahlt, aber seine *Punkte warten*, bis der nächste Tag vorbei ist. *Widersprich* ihm in Unterlagen auf deinem Handy oder, billiger, an einem Schalter: Fällt er, kommt das Geld zurück.
7. *Wie du fährst* ist eine Note von 0 bis 100. Ab 80 kosten die Bußgelder per Brief weniger, unter 35 mehr.
8. Jeder Verstoß hat seinen eigenen Schalter auf der Seite des Teils. Im Test, anfangs aus: Abbiegen ohne Blinker.

[Stand und Einzelheiten (auf Englisch)](MODS.md#traffic-rules)

#### Stadtrhythmus

Straßen folgen der Uhr, dem Regen und der Art des Orts: nachts leer, voll im Berufsverkehr, belebt am Strand.

1. Die Straßen folgen der Uhr, dem Wetter und der Art des Orts: leer um vier Uhr morgens, voll im Berufsverkehr.
2. Geh zu verschiedenen Zeiten raus: ruhig im Regen, abends lebhaft am Strand, tot am Einkaufszentrum nach Ladenschluss.
3. Am *Wochenende* endet die Nacht zwei Stunden später, der Strand ist tagsüber voll und die Büros sind halb leer.
4. An manchen Tagen gibt es ein *Spiel* im Stadion oder einen *Markt*. Rundherum bleiben die Straßen voll; Seite und Nachrichten sagen, wo.
5. Sie nimmt nur Leute und Verkehr weg und fügt nie etwas zu dem hinzu, was das Spiel hinstellt.
6. Die Stadt hat ein *Jahr* von acht Wochen: vier Feiertage mit doppeltem Lohn, jeden zweiten Freitag Zahltag, *Rennwoche*, *Musikwoche* und *Sturmsaison*.
7. *Arbeiten für nichts*: Tafel, Tierheim oder Strand, zwischen neun und fünf. Kein Geld, aber nach drei Malen bürgt man für dich, auch vor Gericht.

[Stand und Einzelheiten (auf Englisch)](MODS.md#city-rhythm)

#### Stadtnachrichten

Eine Seite im Browser des Handys, auf der die Stadt über das redet, was wirklich passiert ist.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Die Stadt redet über das, was wirklich passiert ist. Jede Zeile kommt von etwas, das du oder jemand anderes getan hat; nichts ist erfunden.
2. Auf dem Handy: *Browser*, dann *Stadtnachrichten*. Die Seite dieses Teils im Menü zeigt dasselbe. Bis zu fünf Meldungen am Spieltag, die wichtigste zuerst.
3. Etwas Großes geht über Tage: was bekannt ist, was die Spurensicherung findet, wie es ausgeht. *Zwei Zeitungen* erzählen es, eine sachliche und eine laute, und die erste Meldung ist manchmal falsch. Was *niemand sah*, steht nicht in der Zeitung.
4. Erst bist du *jemand*. Dann kennt man dein Auto, dann deine Kleidung, am Ende deinen Namen. An ruhigen Tagen gerätst du in Vergessenheit.
5. Ein *Interview*, einmal am Tag: ruhig hebt es deinen Namen, laut macht es dich bekannt. *Ines Calder* und *Rocco Vane* schreiben über dich. Sie rufen an, sie stehen in deinen Kontakten, und sie merken sich, wenn du lügst.
6. Eine schlechte Meldung verschwindet für $500 bis $5,000, einmal in drei Tagen; eine *falsche* wird umsonst berichtigt. Sie zahlen für ein gutes Bild vom Ort und für etwas, das niemand weiß. Drohungen landen in der Zeitung.
7. Der *Tipp des Tages* stimmt: ein Job, den jemand gerade anbietet, oder etwas, das zu verkaufen ist.

[Stand und Einzelheiten (auf Englisch)](MODS.md#city-news)

#### Sturmsaison

Wenn das Wetter schlecht wird: eine Warnung, Fenster sichern, Einsätze und danach die Schäden.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Schlechtes Wetter hat Folgen. Dieser Teil ändert das Wetter nie; er wartet auf die Stürme, die das Spiel bringt.
2. Eine *Sturmwarnung* gibt dir etwa zwei Minuten. Geh zur Tür deiner Wohnungen und Läden und *sichere die Fenster*, oder ruf die *Sturmreparatur* an.
3. Jede Minute des Sturms kostet Geld, wo die Fenster offen sind. Gesicherte Orte sind fast sicher, mit *Sandsäcken* noch mehr. Ein *Sturmpaket* hilft, wenn der Strom ausfällt.
4. Draußen brauchen Leute Hilfe: Bretter, Sandsäcke, ein Weg ins Trockene. Sie sind auf der Karte markiert.
5. Danach: Reparier den Schaden an der Tür für ein Viertel des Preises. Nach zwei Tagen macht es ein Handwerksbetrieb und schickt die Rechnung. Eine Zeit lang gibt es den Job *Nach dem Sturm aufräumen*.
6. *Den Sturm jagen*: mit einem Windmesser zur Marke, ab 600 m messen, nicht näher als 150 m. Wenn er dreht, hast du 25 Sekunden. Verkauf die Werte und Bilder.
7. Unter *Die Straßen* kannst du mehr einschalten, im Test: Leute eilen nach Hause, danach Äste und eine gesperrte Spur, und Nachbarn, denen du beim Aufräumen helfen kannst.
8. Mit *Ab und zu ein Tornado* kann ein schlimmer Sturm einen bringen. Du wirst eine Minute vorher gewarnt: Geh ihm aus dem Weg.
9. Kein Sturm in Sicht? Die *Sturmübung* auf der Seite zeigt alles, ohne Schaden.

[Stand und Einzelheiten (auf Englisch)](MODS.md#storm-season)

#### Krankenhaus

Ein Krankenwagen nimmt dich oder Verletzte mit. Dazu Sanitäter, Ärzte und Krankenhäuser auf der Karte.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. *Ruf einen Krankenwagen*, hier oder am Handy: Ein Fahrer und zwei Sanitäter kommen zu dir. Bis dahin sagt dir eine Stimme, was jetzt zu tun ist: *Es hilft* (im Test). Halt still, während sie dich versorgen.
2. Dann wähle: *mitfahren*, *sofort dort sein* oder bleiben. Während der Fahrt bringt dich eine Taste hin oder lässt dich aussteigen. Dein Auto wartet, und danach wirst du gefragt, wie du zurückkommst.
3. Im Krankenhaus: *Untersuchung*, *Behandlung* und was du mitnimmst, jede Antwort mit Preis. *Sag dem Arzt, wie es passiert ist*: Die Wahrheit hilft. Eine *Operation* braucht dein Ja, und zu frühes Gehen rächt sich (im Test).
4. Brich ab, wann du willst: Nur was getan wurde, steht auf der Rechnung. Nimm *Krankschreibung*, *Tabletten* oder *Kontrolle* mit, und nimm die Tabletten, wenn du erinnert wirst. Gesund? Am Eingang kannst du *Blut spenden* (im Test).
5. Jemand liegt verletzt da? *Bring sie in ein Krankenhaus*: mit dem Krankenwagen oder im eigenen Auto. Du übergibst sie *drinnen* der Ärztin oder dem Arzt (im Test). Es kostet nichts, und du kannst sie drei Tage lang *besuchen*.
6. Zwölf Krankenhäuser sind *rote Markierungen* auf der Karte. Am Eingang bringt dich eine Taste hinein zum Arzt. Geht das nicht, kommt der Arzt nach draußen.
7. Im Test: In der Halle können andere vor dir sein: warte oder zahle. Ins *Vice City Hospital* kannst du einfach hineingehen. Nach dem Tod *wachst du im Krankenhaus auf*: $300. Ein Schalter stellt das ab.

[Stand und Einzelheiten (auf Englisch)](MODS.md#hospital)

#### Städtische Dienste

Die öffentliche Seite der Stadt: ein echter Krankenwagen mit Sanitätern, Feuerwehr, Bus und Bahn zwischen den Stationen, Ämter mit Öffnungszeiten, Mitteilungen.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Die Stadt auf deinem Handy: Drück *K* und öffne *Stadt*. Ohne *Handy-Apps* steht dasselbe auf der Seite der Mod. Bahnhöfe und Ämter kommen von *Kartenmarker*.
2. *Rettungswagen:* Zwei Sanitäter kommen für *$220*, die Versicherung zahlt mit. Die *Feuerwehr* kommt umsonst. Ein *Streifenwagen* holt Verhaftete ab. Der *Abschleppdienst* bringt dein Auto in eine Werkstatt oder heim, ab *$120* (*im Test*).
3. *Jemand anderes braucht Hilfe:* Ruf in den Kontakten oder in der App City die *Leitstelle* und sag, was du siehst: Danach richtet sich, wer kommt. Bei Gefahr geht erst die Polizei hin. Ein Fehlalarm ist einmal eine Verwarnung, dann *$150*.
4. *Verbrechen melden:* Ein Streifenwagen kommt, und der Polizist fragt noch einmal nach. Das Ergebnis ist am nächsten Tag in deiner Post. Am Schalter in *Hamlet* gehst du stattdessen hinein. Eine erfundene Anzeige kostet *150 $*.
5. *Schalter:* vor Rathaus, Finanzamt und Polizeiwache steht jemand mit Klemmbrett, solange sie offen sind. Zieh eine Nummer. Eine Tageskarte kostet dort *$7*, am Handy *$10*.
6. *Rathaus:* deine Adresse, eine Wochenkarte für *$25*, Genehmigungen fürs Zelten und für einen Straßenstand, ein neuer Name. Alle zehn Tage eine *Bürgerversammlung*: Sprich dort oder stimm schriftlich ab. Was sie beschließt, gilt zehn Tage. *Im Test.*
7. *Post:* Einschreiben liegen dort fünf Tage oder werden am Telefon für *$9* vorgelesen. *Fundsachen* gibst du an jedem Schalter ab. An Feiertagen haben Ämter zu, das Telefon nie.
8. *Bus und Bahn:* stell dich höchstens 120 m neben einen Bahnhof und wähl dein Ziel, für *$2.50 bis $6*. Ein Bus fährt vor: steig ein, und eine Taste überspringt den Rest der Fahrt.
9. Wagen und Leute brauchen *OPTIONEN › Labs › experimentelles Spawnen*. Ohne das geht alles den kurzen Weg: ein Moment im Dunkeln oder ein Anruf der Polizei.

[Stand und Einzelheiten (auf Englisch)](MODS.md#city-services)

### Fahren

#### Tempomat

Num 9 hält dein Tempo, Num + und - ändern es; bremsen schaltet ab. Auch ein Tempolimiter.

**Von Anfang an an**, sobald *Better Life* läuft.

1. Hält dein Tempo, damit du die Aussicht genießen kannst.
2. Setz dich in ein Auto und fahr schneller als 20 km/h.
3. Drück <kbd>Num 9</kbd>: Das Auto hält dieses Tempo.
4. <kbd>Num +</kbd> und <kbd>Num -</kbd> ändern es. Wie viel ein Druck ausmacht, stellst du auf der Seite ein.
5. Bremse, Handbremse, Aussteigen oder ein Unfall schalten ihn sofort aus. *Wieder aufnehmen* nimmt das letzte Tempo wieder auf.
6. *Einzeln* kann er mehr: das Limit der Straße einhalten und Abstand zum Auto davor halten. Beides ist zuerst aus.
7. Der *Begrenzer* auf seiner Seite macht es andersherum: Du fährst, aber nie schneller als eingestellt. In einer Mission ruht er.

**Tasten:** Tempomat an / aus <kbd>Num 9</kbd> · Schneller <kbd>Num +</kbd> · Langsamer <kbd>Num -</kbd> · Wieder aufnehmen (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#cruise-control)

#### Autopflege

Ein Auto verbraucht Sprit, wird schmutzig, und Motor und Reifen verschleißen. Tankstellen, Kanister, Waschanlage, Pannendienst, Blinker.

1. Ein Auto verbraucht Sprit, wird schmutzig und verschleißt. Die Tankanzeige steht im Widget Mod-Anzeigen und auf dem Tacho.
2. Setz dich ans Steuer. Die Seite des Teils zeigt, was das Auto hinter sich hat.
3. Ein verschlissener Motor stottert, abgefahrene Reifen rutschen im Regen, auch altes Öl und eine leere Batterie merkst du. Strecke, Verschleiß und *Unfälle* drücken den Preis beim Verkauf; eine Wartung gleicht ein wenig aus.
4. *Volltanken* kannst du an einer Tankstelle, Kartenmarker führt dich hin. Unterwegs leer? Hol *zu Fuß* einen Kanister, warte auf den Pannendienst oder frag jemanden auf dem Gehweg.
5. *Werkstätten:* halte bei einer der 41 und wähl aus: Öl, Bremsen, Batterie, Reifen, Regenreifen oder alles. Günstige Arbeit ist nicht die beste.
6. *Pannendienst:* ein Mechaniker fährt vor und sieht in den Motorraum. Bleib beim Auto; du zahlst, wenn er fertig ist.
7. *Ein Auto auf Dach oder Seite* (im Test): Stell dich daneben, wenn es still liegt. Drück es zurück auf die Räder, wenn Platz ist, oder lass den Pannendienst ran.
8. Blinker und *Warnblinker*: Gib ihnen Tasten auf der Seite des Teils. *Abgenutzte Bremsen, Pannen und Kaltstarts* haben dort Schalter, im Test.

**Tasten:** Tanken oder Kanister nutzen (frei) · Pannendienst (frei) · Blinker links (frei) · Blinker rechts (frei) · Warnblinker (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#car-care)

#### Routenpfeile

Die GPS-Route als Pfeile auf der Straße vor dir.

1. Leuchtende 3D-Pfeile zeigen dir den Weg *auf der Straße*.
2. Setz einen Wegpunkt auf der Karte und öffne dann die Seite in Better Life, um das Aussehen der Pfeile zu ändern.
3. Sie liegen auf deiner Straßenseite und gehen mit ihr bergauf und bergab. Einige Sekunden vor der *nächsten Abzweigung* leuchten sie auf, und unten steht links oder rechts, die Straße und wie weit es ist.
4. Am Ziel steht ein *Zeichen*. Kurz davor liest du, was dort ist, ob es meist offen hat und wo du parken kannst.
5. Der ganze Weg oder nur vor Kurven, wie weit voraus, Form, Größe, Höhe und Schweben: alles auf seiner Seite. In Missionen ruhen sie, außer du willst sie dort.

**Tasten:** Ganzer Weg / nur vor Kurven (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#route-arrows)

#### Autohandel

Gebrauchtwagen ansehen, versteckte Mängel finden, reparieren und mit Gewinn verkaufen.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Kauf Gebrauchtwagen, richte sie her und verkauf sie mit Gewinn. *Vier Anzeigen am Tag*, neue frühestens nach 40 Minuten Spielzeit: auf dem Handy unter *Browser › Gebrauchtwagen* oder auf dieser Seite.
2. *Ansehen gehen*: Auto und Verkäufer warten an einer Straße in der Nähe. Es gibt fünf Dinge zu prüfen und *Zeit für zwei*. Ein Satz in der Anzeige kann ein Hinweis sein.
3. Jeder Fehler, den du findest, spricht für dich. *Verlange 10 oder 20 % weniger*, jeweils mit eigener Chance. Frag, warum es verkauft wird: Auch der Grund zählt. Fragst du zweimal vergeblich, fahren sie weg.
4. Passen die Papiere nicht? Dann ist das Auto *gestohlen*. Die Polizei holt es früher oder später, und es kommt in deine Akte.
5. Du kannst *zwei Autos gleichzeitig* haben, je drei Tage. Ein *Fachmann* findet jeden Fehler für $150, die *Werkstatt* repariert, wovon du weißt.
6. Das Auto *bleibt, wo du es parkst*. Geh hin, *wasch es* und setz eine Anzeige in die Zeitung: Die Käufer kommen zum Auto. Ein niedriger Preis bringt drei Leute, ein hoher nur einen.
7. Auch Käufer finden Fehler. Sag, was kaputt ist, und sie ziehen weniger ab. Sonst *beschweren sie sich vielleicht ein, zwei Tage später*: Antworte in den Kontakten oder auf der Seite. Manche kommen wieder und erwarten *einen Stammkundenpreis*.
8. Nach drei Tagen *nimmt ihn ein Händler* für 60 % des Werts. Mit *Autopflege* drücken Unfälle und verpasste Wartungen den Preis. Summen über $5,000 laufen über dein Bankkonto.

[Stand und Einzelheiten (auf Englisch)](MODS.md#car-trade)

#### Autohäuser

Jemand vor zehn Autohäusern: Beratung, Probefahrt, Handeln, dein altes Auto in Zahlung, Raten, Garantie. Braucht Markt-Apps.

**Braucht:** *OPTIONEN › Labs*, experimentelles Spawnen.

1. Zehn *Autohäuser* der Karte haben jemanden vor dem Haus, von 9 bis 20 Uhr, oder drinnen, wo die Türen offen sind (im Test). Alle haben eine eigene Art und ein Gedächtnis. Braucht den Teil *Markt-Apps*, der die Papiere deiner Autos führt.
2. Sprich mit ihnen: *lass dich beraten*, sieh dir an, was da steht, und lass ein Auto *an die Straße bringen*. Drei Minuten am Steuer gehören dir. Bring es heil zurück. Gekauft steht es dort, und du fährst es weg.
3. *Handeln*: Jede Art zeigt ihre Chancen. Manche geben Geld nach, manche legen lieber etwas dazu. Komm am Monatsende, oder abends zu jemandem, der müde ist.
4. *Gib dein altes Auto* für ein neues ab. Sie sehen, was es hinter sich hat: Unfälle und versäumte Wartungen (*Autopflege*) kosten dich Geld.
5. Zahl sofort, in *5, 10 oder 20 Raten*, oder *lease* einen Neuwagen und entscheide am Ende. Ein guter Ruf bei der Bank macht es billiger. Nach drei versäumten Raten holen sie es.
6. Der Vertrag liegt in *Unterlagen* und in der App *Showroom*: ein vorläufiges Kennzeichen, eine Garantie, manchmal ein *Rückruf*. Eine versäumte Wartung beendet die Garantie.
7. *Rudy* hat billige Autos und sagt nicht alles. Sieh nach, fahr, bring Ines mit, die Motoren kennt, und *lass es dir schriftlich geben*: Vor Gericht zählt Papier.
8. Ohne Spawnen oder Kartenmarker geht alles über die App *Showroom*. Wer wiederkommt, zahlt weniger.

[Stand und Einzelheiten (auf Englisch)](MODS.md#car-dealers)

#### Tacho und Bordcomputer

Tempo im Bild, während du fährst, und ein Bordcomputer: Strecke, Zeit, Durchschnitt und Höchsttempo.

**Von Anfang an an**, sobald *Better Life* läuft.

1. Tempo im Bild, während du fährst, und ein Bordcomputer: Strecke, Zeit, Durchschnitt und Höchsttempo.
2. Steig ein und fahr irgendwohin. Das Tempo steht ab dem ersten Meter da.
3. *Fahrtenbuch:* eine Minute nach dem Aussteigen ist die Fahrt aufgeschrieben: von, nach, Strecke, Zeit.
4. Eine Fahrt während eines Jobs zählt als *Arbeit*. Auf der Seite oder in den Unterlagen am Handy kannst du es selbst sagen.
5. *Für die Steuer:* Die Unterlagen im Handy zählen die letzten 7 Tage zusammen, wie viel davon Arbeit war und wie viel nur auf deinem Wort beruht.
6. Alles dazu stellst du auf seiner eigenen Seite ein.

[Stand und Einzelheiten (auf Englisch)](MODS.md#speedometer-and-trip-computer)

### Auf dem Bildschirm

#### Status-Anzeige

Gesundheit, Ausdauer, Fokus und deine Bedürfnisse in einem Widget, mit Zeichen für Schlechtes und Gutes.

**Von Anfang an an**, sobald *Better Life* läuft.

1. Gesundheit, Ausdauer, Fokus und deine Bedürfnisse in einem Widget, mit Zeichen für Schlechtes und Gutes.
2. *Nur was fehlt* auf der Seite hält den Bildschirm leer: Eine Zeile erscheint für das, was knapp wird, dazu Zeichen für Muskelkater, schwache Nerven und Bewährung.
3. Alles dazu stellst du auf seiner eigenen Seite ein.

[Stand und Einzelheiten (auf Englisch)](MODS.md#status-display)

#### Zustandseffekte

Was dein Zustand mit dir macht: Satt, ausgeruht und getrunken hilft, Hunger, Durst und Müdigkeit kosten dich etwas.

**Von Anfang an an**, sobald *Better Life* läuft.

1. Was dein Zustand mit dir macht: Satt, ausgeruht und getrunken hilft, Hunger, Durst und Müdigkeit kosten dich etwas.
2. Ist Bedürfnisse an, zählen auch *Training*, Kaffee, Fast Food, eine Erkältung, ein verstimmter Magen, die Hitze und deine Nerven.
3. Die Seite zeigt jeden Effekt mit seiner *Ursache*, wie lange er bleibt und *was hilft*.
4. Alles dazu stellst du auf der eigenen Seite ein. *Test* dort lässt dich die Effekte ausprobieren.

[Stand und Einzelheiten (auf Englisch)](MODS.md#status-effects)

#### Wetteranzeige

Das Wetter jetzt und die Tageszeit im Bild.

**Von Anfang an an**, sobald *Better Life* läuft.

1. Das Wetter jetzt und die Tageszeit im Bild.
2. *In der Luft* sagt, was wirklich fällt und weht: leichter oder starker Regen, eine Regenpause, Wind, Nebel. *Als Nächstes* sagt, wie weit der Wechsel ist.
3. Auf der Seite steht auch ein *Rat*: Jacke bei Regen, Wasser bei Hitze, Licht bei Nebel. Ein Schalter bringt ihn auf den Bildschirm.
4. Alles dazu stellst du auf seiner eigenen Seite ein.

[Stand und Einzelheiten (auf Englisch)](MODS.md#weather-display)

#### Fahndungsanzeige

Die Fahndungssterne, der Weg zum nächsten und ob die Polizei hinter dir her ist oder nur sucht.

**Von Anfang an an**, sobald *Better Life* läuft.

1. Die Fahndungssterne, der Weg zum nächsten und ob die Polizei hinter dir her ist oder nur sucht.
2. Auf der Seite: ein *Haftbefehl*, *Bewährung* und ob die *Beschreibung* von Kleidung und Auto noch passt. Ein Schalter bringt es auf den Bildschirm.
3. Alles dazu stellst du auf seiner eigenen Seite ein.

[Stand und Einzelheiten (auf Englisch)](MODS.md#wanted-display)

#### Waffenanzeige und Fadenkreuz

Die Waffe in deiner Hand mit Kaliber und Schuss und ein Fadenkreuz, solange das des Spiels mit seinem HUD ausgeblendet ist.

**Von Anfang an an**, sobald *Better Life* läuft.

1. Die Waffe in deiner Hand mit Kaliber und Schuss und ein Fadenkreuz, solange das des Spiels mit seinem HUD ausgeblendet ist.
2. Mit *Hardcore* und dem Schalter *Waffen können klemmen* sagt die Seite auch, wie verschmutzt deine Waffen sind.
3. Mit *Waffenscheine* sagt es, ob die Waffe in deiner Hand ihren Schein hat; ein Schalter bringt das auf den Bildschirm.
4. Alles dazu stellst du auf seiner eigenen Seite ein.

[Stand und Einzelheiten (auf Englisch)](MODS.md#weapon-display-and-crosshair)

#### Lebensbalken der Gegner

Ein dünner roter Balken über dem Kopf der Leute, gegen die du kämpfst. Er leert sich mit ihrer Gesundheit.

**Von Anfang an an**, sobald *Better Life* läuft.

1. Ein dünner roter Balken über dem Kopf der Leute, gegen die du kämpfst. Er leert sich mit ihrer Gesundheit.
2. Wer aufgibt, bekommt einen *blassen* Balken.
3. Mit einem Schalter bekommen Leute, die du für das Kautionsbüro suchst, und Jäger, die hinter dir her sind, ihren *Namen* darüber.
4. Alles dazu stellst du auf seiner eigenen Seite ein.

[Stand und Einzelheiten (auf Englisch)](MODS.md#enemy-health-bars)

#### Gefahrenpfeile

Kleine rote Pfeile zeigen auf Leute, die außer Sicht gegen dich kämpfen.

**Von Anfang an an**, sobald *Better Life* läuft.

1. Kleine rote Pfeile zeigen auf Leute, die *gegen dich kämpfen* und nicht im Bild sind.
2. Je näher sie sind, desto *kräftiger* das Rot. Ein Pfeil steht für alle in dieser Richtung.
3. Das Spiel selbst sagt, wer gegen dich kämpft. Wer nur gefährlich aussieht, wird nicht markiert.
4. Drei Schalter warnen dich früh, in *Bernstein*: Kopfgeldjäger auf dem Weg, dein *Hund*, wenn jemand mit Waffe nahe ist, und Polizisten, die deine Waffe sehen.
5. Reichweite, Größe und Abstand der Pfeile von der Mitte sind Regler auf der Einstellungsseite dieses Teils.

[Stand und Einzelheiten (auf Englisch)](MODS.md#threat-arrows)

#### Spiel-HUD automatisch

Blendet das HUD des Spiels aus, solange die Status-Anzeige an ist, und seine Minikarte mit ihm: Allein zeichnet das Spiel sie nie.

**Von Anfang an an**, sobald *Better Life* läuft.

1. Blendet das HUD des Spiels aus, solange die Status-Anzeige an ist, und seine Minikarte mit ihm: Allein zeichnet das Spiel sie nie.
2. In einer *Mission* kommen beide von selbst zurück: Nur sie zeigen das Ziel. Danach gehen sie wieder.
3. *Nur unsere Anzeigen*, im Test: ein Schalter für alles. Er sieht erst nach, ob unsere an sind: Gesundheit, Sterne, Waffe und Weg. Nach *Tod* oder *Verhaftung* kommen die des Spiels für eine Weile zurück, und solange du eine *Taste* deiner Wahl hältst.
4. *Profile*: eine eigene Wahl für zu Fuß, im Kampf, am Steuer und beim Fotografieren. Aus, bis du sie einschaltest.
5. Alles dazu stellst du auf seiner eigenen Seite ein.

**Tasten:** Halten zeigt die des Spiels (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#game-hud-automatic)

#### Kartenmarker

Symbole über Krankenhäusern, Polizei, Tankstellen und anderen Orten in deiner Nähe, eigene Orte auf der Karte, dein geparktes Auto und ein Pfeil, der dich hinführt.

1. Markiere Orte auf deiner Karte und finde zu ihnen zurück.
2. *Diese Stelle markieren* im Panel setzt einen Marker, wo du stehst, *Meinen Wegpunkt markieren* dort, wo dein Wegpunkt ist. Bis zu 20. Die nächsten fünf warten auch am Rand der *Minikarte* des Menüs.
3. Gib jedem einen Namen, eine Farbe und eine *Notiz*, die du liest, wenn du hinkommst. *Führ mich hin* zeigt einen Pfeil und die Entfernung.
4. Steig aus deinem Auto aus, und es bekommt eine eigene Markierung; *Zu meinem Auto führen* bringt dich zurück. *Alle meine Autos auf der Karte* zeigt die, die dir gehören.
5. *Orte in Leonida* findet das nächste Krankenhaus, die nächste Tankstelle, Bank, Geschäft oder Sehenswürdigkeit aus 46 Arten, sagt, ob meist offen ist, und führt dich hin.
6. Orte in deiner Nähe tragen ein *Symbol*; in einem Raum nur der, zu dem du geführt wirst. Die Karte im Pausenmenü zeigt *alle mit ihrem Namen*: Zeig auf einen, und du liest die üblichen Zeiten und ob du *hineingehen* kannst. Die Seite *Weltkarte* wählt die Arten.
7. Die nächsten *Türen, durch die du hineingehen kannst,* stehen auch auf der Minikarte, als grüne Symbole. Im Test.
8. Auch deine *Termine* für den nächsten Spieltag und *Arbeit* in der Nähe haben ein Zeichen, wenn andere Teile sie anlegen. Der Name des Viertels erscheint, wenn du hinkommst. Auch Häuser, Kliniken und Rennstrecken anderer Mods stehen hier.

**Tasten:** Diese Stelle markieren (frei)

[Stand und Einzelheiten (auf Englisch)](MODS.md#map-markers)
