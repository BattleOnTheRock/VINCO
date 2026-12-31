<div align="center">

<a href="../README.md"><img src="images/flag-en.svg" width="30" height="20" alt=""> English</a>
&nbsp;&nbsp;·&nbsp;&nbsp;
<a href="README.de.md"><img src="images/flag-de.svg" width="30" height="20" alt=""> <b>Deutsch</b></a>
&nbsp;&nbsp;·&nbsp;&nbsp;
<a href="README.es.md"><img src="images/flag-es.svg" width="30" height="20" alt=""> Español</a>

![VINCØ – Mod-Menü und Mod-Loader](../assets/brand/vinco_banner.webp)

# VINCØ
### Modmenü, Modloader und Lua-Plattform für GTA VI

![Spielversion](https://img.shields.io/badge/GTA%20VI-1.0.2.1%20(Xbox%20Scarlett)-8a2be2)
![Layer](https://img.shields.io/badge/entwickelt%20auf-VODKA-2ea44f)
![Linux](https://img.shields.io/badge/Linux-Wine%20%2F%20Proton-2ea44f)
![Sprachen](https://img.shields.io/badge/Sprachen-EN%20%C2%B7%20DE%20%C2%B7%20ES-orange)
![Lizenz](https://img.shields.io/badge/Lizenz-PolyForm%20Noncommercial-blue)
![Preis](https://img.shields.io/badge/Preis-kostenlos%2C%20nicht%20zum%20Verkaufen-red)
![Modus](https://img.shields.io/badge/nur-Einzelspieler-lightgrey)

<a href="DOWNLOAD.de.md"><img alt="Neueste Version: 1.1, teilweise stabil" height="40" src="https://img.shields.io/badge/neueste%20Version-1.1-brightgreen?style=for-the-badge"></a>
&nbsp;
<a href="releases/1.1.0.de.md#ältere-versionen-sind-veraltet"><img alt="Ältere Versionen: veraltet" height="40" src="https://img.shields.io/badge/%C3%A4ltere%20Versionen-veraltet-red?style=for-the-badge"></a>

**[Installieren](#schnellstart) · [Was ist neu](releases/1.1.0.de.md) · [Galerie](#galerie) · [Mods](MOD-GUIDE.de.md) · [Roadmap](../ROADMAP.md) · [Wiki](https://github.com/BattleOnTheRock/VINCO/wiki) · [Fehler melden](https://github.com/BattleOnTheRock/VINCO/issues) · [Partner](#partner)**

</div>

> [!IMPORTANT]
> **Kostenlos nutzbar, nicht zum Verkaufen.** Mit dem Herunterladen oder Benutzen von VINCØ akzeptierst du die [Lizenz](../LICENSE.md): keine kommerzielle
> Nutzung, weder ganz noch in Teilen. Das gilt auch für Server, die etwas verkaufen. Wenn du nicht einverstanden bist, lade VINCØ bitte nicht herunter
> und benutze es nicht. [In einfachen Worten](../LICENSE-EXPLAINED.md)

**VINCØ** ist eine kostenlose Erweiterung für den Storymodus von GTA VI am PC. Es ist ein Menü mit 641 Zeilen (ohne die Kataloge), ein
Loader für Lua-Mods und Plugins und eine Plattform, auf der andere eigene Mods bauen können. Angefangen hat es als Menü auf dem offenen
[ViceHook](https://github.com/0x000NULL/vicehook) von Ethan Aldrich. Seit 1.0.0 sind Hook, Loader und Menü eigener Code.

> [!WARNING]
> **Das ist VINCØ 1.1: die neueste Version, und diese solltest du benutzen. Sie ist teilweise stabil.** Die Grundlage hat unsere Tests im Spiel durchlaufen. Ein Teil des Neuen ist ungetestet, und einige Tests sind noch offen. Viele Teile sind eine erste
> Ausbaustufe und wurden bisher wenig gespielt. Vieles davon lief im Spiel bisher nur in einem automatischen Test.
> Rechne mit Fehlern und **sichere deine Spielstände**. Was ungetestet ist, steht im Menü und in der [Liste zur Version](releases/1.1.0.de.md).
>
> | Version | Stand |
> |---|---|
> | [**1.1**](DOWNLOAD.de.md) (Versionsnummer 1.1.0) | die neueste Version. **Bitte benutze diese** |
> | alle Versionen davor, 0.3.4 bis 1.0.0 | **veraltet und überholt.** Keine Korrekturen mehr. Wir raten deutlich davon ab, sie weiter zu benutzen |
>
> Abstürze und Fehler, die in älteren Versionen gefunden wurden, sind nur in 1.1 behoben. Wenn du eine ältere Version
> hast, [ersetze sie](INSTALL.de.md#aktualisieren) bitte. Deine Einstellungen werden übernommen.
>
> **Diese Seite gilt für 1.1.** Für die Versionen vor 1.0.0 gilt die [alte Hauptseite](https://github.com/BattleOnTheRock/VINCO/blob/v0.10.0/README.md) (auf Englisch).

<!-- stage:start -->
> [!IMPORTANT]
> **Viele Mods sind nicht fertig, sondern eine erste Ausbaustufe.** Schalter, Einstellungen und Anzeigen sind da, aber noch nicht jede
> Funktion dahinter ist angebunden. Sieh die Mods als Grundlage, die wächst, nicht als fertige Funktionen.
>
> **Beispiel Gespräche mit Leuten:** Die Leute antworten und reagieren auf das, was du sagst. Auf Dauer merkt sich dich aber nur, wer dir
> den Namen gesagt hat, und neue Sätze stehen nur als Text da: Die Stimme hat dafür nur wenige kurze Sätze.
>
> Im [Mod-Katalog](MODS.md) (auf Englisch) ist jede Mod gekennzeichnet:
>
> | Zeichen | Bedeutung |
> |---|---|
> | 🟢 **Connected** (angebunden) | Die Funktionen sind mit dem Spiel und untereinander verbunden. Lange getestet ist sie damit noch nicht |
> | 🟡 **Partly connected** (teilweise angebunden) | Benutzbar, aber die genannten Funktionen fehlen oder bewirken noch nichts |
> | 🔴 **Groundwork** (Grundlage) | Das Gerüst steht, die Spiellogik dahinter muss noch gebaut werden |
<!-- stage:end -->

> [!IMPORTANT]
> **Nur für den Einzelspieler. Benutzung auf eigenes Risiko.** VINCØ ist ein nicht kommerzielles Fanprojekt. Es steht in keiner Verbindung
> zu Rockstar Games oder Take-Two Interactive, wird von ihnen nicht unterstützt und enthält weder Programmcode noch Dateien des Spiels. Es ist
> kostenlos: **Bitte bezahle nie dafür** ([die Lizenz](#lizenz-frei-nutzbar-aber-nicht-zum-verkaufen), [Rechte und Gewährleistung](#lizenz-und-rechtliches)).

Manche Seiten, die hier verlinkt sind, gibt es nur auf Englisch, zum Beispiel die Roadmap, das Wiki und die Seiten für Entwickler.

## Inhalt

| Anfangen | Ansehen | Wissen | Hilfe |
|---|---|---|---|
| [Was VINCØ ist](#was-vincø-ist) | [Neu in 1.1](#neu-in-11) | [Labs und riskante Zeilen](#labs-und-riskante-zeilen) | [Logs und Fehlersuche](#logs-und-fehlersuche) |
| [Voraussetzungen](#voraussetzungen) | [Galerie](#galerie) | [Bekannte Probleme](#bekannte-probleme-und-offene-arbeiten) | [Selbst bauen](#selbst-bauen-und-testen) |
| [Schnellstart](#schnellstart) | [Auf einen Blick](#auf-einen-blick) | [Roadmap und Wiki](#roadmap-und-wiki) | [Quellen und Dank](#quellen-lizenzen-und-prüfsummen) |
| [Steuerung](#steuerung) | [Widgets](#widgets) und [Mods](#mods) | [Datenschutz und Sicherheit](#datenschutz-und-sicherheit) | [Lizenz](#lizenz-frei-nutzbar-aber-nicht-zum-verkaufen) und [Rechtliches](#lizenz-und-rechtliches) |

## Was VINCØ ist

VINCØ hat als Modmenü angefangen. Inzwischen ist es alles drei, und die Richtung ist klar: **eine Plattform für Mods im Storymodus, mit
einem Menü, das sie bedient.**

| Teil | Was er für dich tut |
|---|---|
| **Menü** | Du änderst das Spiel an einer Stelle: dich selbst, Waffen, Fahrzeuge, Reisen, Leute, die Welt. Zehn Gruppen, eine Suche, Maus oder Tastatur, Deutsch, Englisch und Spanisch |
| **Modloader** | Lädt Lua-Mods und `.asi`-Plugins, die für VINCØ gemacht sind. Mods für andere Loader werden erkannt, und manche laufen ([welche](COMPATIBILITY.de.md), im Test). Die *Mod-Bibliothek* ist ein Mod-Manager: alle Mods als Liste oder Karten, mit Bild, Schalter, Einstellungen, Tasten, Anleitung und Fehlern, und mit dem, was eine Mod braucht und wer sie braucht. Mods lassen sich neu laden, ohne das Spiel neu zu starten |
| **Plattform** | Eine [beschriebene Lua-Schnittstelle](lua-api.md): Seiten im Menü, Widgets, Kartenmarker, Mitteilungen, Gespräche, Apps auf dem Handy. Mit Beispielen, Berechtigungen und automatischen Tests |

**Worauf wir hinarbeiten**

1. **Es funktioniert.** Was im Menü steht, muss im Spiel stimmen. Eine Zeile gilt erst als bestätigt, wenn jemand gesehen hat, dass sie wirkt.
2. **Ausprobieren ist sicher.** Neues ist anfangs aus, eine Mod gibt beim Ausschalten alles zurück, riskante Zeilen fragen nach, und du kannst
   eine Version zurückgehen.
3. **Es ist offen für andere.** Wer eine Mod schreibt, bekommt dieselben Werkzeuge wie die mitgelieferten Mods.
4. **Es bleibt ehrlich.** Ungetestetes heißt ungetestet, und jede Quelle wird genannt.

**Was es nicht wird:** eine Online-Mod, ein Vorteil gegenüber anderen Spielern oder etwas, wofür man bezahlen muss.

**Fehler, Fragen und Wünsche** gehören in [die Issues dieses Projekts](https://github.com/BattleOnTheRock/VINCO/issues). Den Leuten, deren Projekte
VINCØ inspiriert haben, danken wir in [CREDITS.md](../CREDITS.md).

## Neu in 1.1

Alltag und Recht, und ein Bild deiner Tastatur. **Die vollständige Liste aller Neuerungen und Korrekturen seit 1.0.0 steht in
[releases/1.1.0.de.md](releases/1.1.0.de.md).** Einiges davon:

- **Ein neues Aussehen für das ganze Menü**, dasselbe wie im Mod-Manager; die alten lassen sich weiter wählen.
- **Ein neues Handy**: fünfzehn Apps mit Reitern, von Papieren und Geld bis zu Autos und Arbeit.
- **Das Recht als ein Ablauf**: Akte, Waffenscheine, Gericht, Gefängnis und der Weg zurück.
- **Arbeit und Geld**: feste Stellen, fünf Berufe, ein Kassenbuch für alle Mods.
- **Deine Autos, Boote und Flugzeuge bleiben**, wo du sie abstellst, und deine Mods folgen deinen Spielständen.
- **Deine Tasten auf einem Bild** beim ersten Start, sanftes Fahren mit der Tastatur, Schnee `[Lab]`, Kamerafahrten für Clips.
- **Polizeiarbeit auf beiden Seiten der Marke**, feinere Verletzungen, Erste Hilfe und ein Krankenwagen, der dich bis ans Ziel bringt.
- **Echte Orte des Spiels**: Tresen, an denen du bedient wirst, über 800 Räume zum Betreten, ein Krankenhaus, eine Polizeiwache und ein Zellentrakt.
- **Ein Mod-Manager**, eine Kopie deiner Spielstände, bevor sich etwas ändert, und ein Start ganz von vorn.
- **Ein Aussehen** für Fenster, Gespräche, Hinweise und das Handy, und du siehst das Spiel hindurch.

<table>
<tr><td align="center" valign="top" width="33%"><a href="images/1.1/mod-manager.webp"><img src="images/1.1/mod-manager.webp" alt="Ein Mod-Manager"></a><br><sub>Ein Mod-Manager</sub></td><td align="center" valign="top" width="33%"><a href="images/1.1/menu.webp"><img src="images/1.1/menu.webp" alt="Das Menü im neuen Aussehen"></a><br><sub>Das Menü im neuen Aussehen</sub></td><td align="center" valign="top" width="33%"><a href="images/1.1/phone.webp"><img src="images/1.1/phone.webp" alt="Notruf auf dem Handy"></a><br><sub>Notruf auf dem Handy</sub></td></tr>
<tr><td align="center" valign="top" width="33%"><a href="images/1.1/inventory.webp"><img src="images/1.1/inventory.webp" alt="Das Inventar"></a><br><sub>Das Inventar</sub></td><td align="center" valign="top" width="33%"><a href="images/1.1/drive.webp"><img src="images/1.1/drive.webp" alt="Spiegel, Tempo und Bedürfnisse"></a><br><sub>Spiegel, Tempo und Bedürfnisse</sub></td><td align="center" valign="top" width="33%"><a href="images/1.1/snow.webp"><img src="images/1.1/snow.webp" alt="Schnee in Leonida [Lab]"></a><br><sub>Schnee in Leonida [Lab]</sub></td></tr>
<tr><td align="center" valign="top" width="33%"><a href="images/1.1/arrest.webp"><img src="images/1.1/arrest.webp" alt="Deine eigene Verhaftung"></a><br><sub>Deine eigene Verhaftung</sub></td><td align="center" valign="top" width="33%"><a href="images/1.1/medics.webp"><img src="images/1.1/medics.webp" alt="Die Sanitäter kommen zu dir"></a><br><sub>Die Sanitäter kommen zu dir</sub></td><td align="center" valign="top" width="33%"><a href="images/1.1/hospital.webp"><img src="images/1.1/hospital.webp" alt="Durch die echten Türen in St. Vitus"></a><br><sub>Durch die echten Türen in St. Vitus</sub></td></tr>
<tr><td align="center" valign="top" width="33%"><a href="images/1.1/talk.webp"><img src="images/1.1/talk.webp" alt="Leute sprechen dich an"></a><br><sub>Leute sprechen dich an</sub></td><td align="center" valign="top" width="33%"><a href="images/1.1/court.webp"><img src="images/1.1/court.webp" alt="Ein Gerichtssaal"></a><br><sub>Ein Gerichtssaal</sub></td><td align="center" valign="top" width="33%"><a href="images/1.1/flat.webp"><img src="images/1.1/flat.webp" alt="Eine eigene Wohnung"></a><br><sub>Eine eigene Wohnung</sub></td></tr>
</table>

<sub>Aufgenommen im Spiel am 31. Dezember 2026, auf einem PC. Das Spiel läuft dort auf Deutsch.</sub>

## Neu in 1.0 Preview Alpha

Der Schritt vom Menü zur Plattform. **Die vollständige Liste aller Neuerungen und Korrekturen seit 0.9.0 steht in
[releases/1.0.0.de.md](releases/1.0.0.de.md).** Die größten Stücke:

<!-- topics:start -->
<table>
<tr><td align="center" valign="top" width="50%"><a href="#das-gefängnis"><img src="images/1.0/prison-yard.webp" alt="Das Gefängnis"></a><br><b>Das Gefängnis</b><br><sub>Nach einer Verhaftung eine kurze Strafe absitzen</sub></td><td align="center" valign="top" width="50%"><a href="#eine-weltkarte-mit-namen"><img src="images/1.0/map-vice-city-wide.webp" alt="Eine Weltkarte mit Namen"></a><br><b>Eine Weltkarte mit Namen</b><br><sub>726 Namen auf der Karte, 2.384 echte Orte</sub></td></tr>
<tr><td align="center" valign="top" width="50%"><a href="releases/1.0.0.de.md#better-life"><img src="gallery-1.0/thumb-game-10-talk.webp" alt="Better Life"></a><br><b>Better Life</b><br><sub>49 Mods für ein echteres Spiel, jede mit eigenem Schalter</sub></td><td align="center" valign="top" width="50%"><a href="releases/1.0.0.de.md#eine-polizei-die-hinsieht"><img src="images/1.0/police-uniform.webp" alt="Eine Polizei, die hinsieht"></a><br><b>Eine Polizei, die hinsieht</b><br><sub>Polizisten merken, wer du bist und was du tust</sub></td></tr>
<tr><td align="center" valign="top" width="50%"><a href="releases/1.0.0.de.md#siebzehn-apps-auf-dem-handy"><img src="gallery-1.0/thumb-phone-01-apps.webp" alt="Zwölf der Apps auf dem Handy"></a><br><b>Siebzehn Apps auf dem Handy</b><br><sub>Bank, Aktien, Post, Taxi, Autos und mehr</sub></td><td align="center" valign="top" width="50%"><a href="releases/1.0.0.de.md#fünf-studios"><img src="gallery-1.0/thumb-game-01-vehicle-front.webp" alt="Fünf Studios"></a><br><b>Fünf Studios</b><br><sub>Fahrzeug, Waffe, Figur, Garderobe, Inspektor</sub></td></tr>
<tr><td align="center" valign="top" width="50%"><a href="releases/1.0.0.de.md#unterwegs"><img src="gallery-1.0/thumb-game-08-widgets-driving.webp" alt="Unterwegs"></a><br><b>Unterwegs</b><br><sub>Tacho, Navigation, Rückfahrkamera</sub></td><td align="center" valign="top" width="50%"><a href="releases/1.0.0.de.md#eine-mod-bibliothek"><img src="gallery-1.0/thumb-mod-01-library.webp" alt="Eine Mod-Bibliothek"></a><br><b>Eine Mod-Bibliothek</b><br><sub>Alle Mods in einer Liste, auch fremde</sub></td></tr>
</table>
<!-- topics:end -->

**Zwei Fehler sind behoben, die viele Spielrunden gekostet haben:** Das Spiel konnte etwa eine halbe Minute, nachdem eine seiner Funktionen
fehlgeschlagen war, abstürzen. Und das Menü hielt die Richtungsangaben des Spiels für Grad, obwohl es Radiant sind, sodass Kameras, Pfeile
und erzeugte Autos in die falsche Richtung zeigten.

<!-- own-topics:start -->
### Das Gefängnis

<a href="images/1.0/prison-yard.webp"><img src="images/1.0/prison-yard.webp" alt="Das Gefängnis" width="100%"></a>

<table>
<tr><td align="center" valign="top" width="50%"><a href="images/1.0/prison-station.webp"><img src="images/1.0/prison-station.webp" alt="Die Polizeiwache von Hamlet"></a><br><sub>Die Polizeiwache von Hamlet</sub></td><td align="center" valign="top" width="50%"><a href="images/1.0/prison-bars.webp"><img src="images/1.0/prison-bars.webp" alt="Hinter Gittern"></a><br><sub>Hinter Gittern</sub></td></tr>
<tr><td align="center" valign="top" width="50%"><a href="images/1.0/prison-dog.webp"><img src="images/1.0/prison-dog.webp" alt="Wärter, Häftlinge und Hund"></a><br><sub>Wärter, Häftlinge und Hund</sub></td><td align="center" valign="top" width="50%"><a href="images/1.0/prison-night.webp"><img src="images/1.0/prison-night.webp" alt="Der Hof bei Nacht"></a><br><sub>Der Hof bei Nacht</sub></td></tr>
</table>

Eine Verhaftung muss nicht mehr mit dem schwarzen Bild enden. Der neue Teil *Gefängnis* (Prison) von Better Life fragt dich, ob du eine kurze Strafe in Hamlet absitzen willst, an den Orten, die das Spiel selbst hat.

- **Deine Entscheidung:** Ohne dein Ja passiert nichts
- **Der Ablauf:** erst die Polizeiwache, dann der Gefängnishof; 1 bis 10 Minuten, voreingestellt sind 3
- **Ein echter Tag:** Appell, Frühstück, Arbeit, Hof, Abendessen, Einschluss; Arbeit und gute Führung verkürzen die Strafe
- **Kaution** jederzeit, aber erst nach einer Rückfrage
- **Wer in der Haft stirbt,** wacht auf der Krankenstation auf, und die Strafe läuft weiter
- ***Ausprobieren*** zeigt alles ohne Verhaftung und ohne Kaution

<sub>Bilder: die echten Orte im Spiel, aufgenommen beim Vermessen. Der automatische Test ging im Dezember 2026 durch den ganzen Ablauf einer früheren Fassung; der Tag mit seinen Zeiten ist neuer, und von Hand hat noch niemand eine Strafe gespielt.</sub>

### Eine Weltkarte mit Namen

<table>
<tr><td align="center" valign="top" width="50%"><a href="images/1.0/map-leonida-de.webp"><img src="images/1.0/map-leonida-de.webp" alt="Der ganze Bundesstaat"></a><br><sub>Der ganze Bundesstaat</sub></td><td align="center" valign="top" width="50%"><a href="images/1.0/map-vice-city.webp"><img src="images/1.0/map-vice-city.webp" alt="Herangezoomt auf Vice City"></a><br><sub>Herangezoomt auf Vice City</sub></td></tr>
</table>

Die Karte im Pausenmenü bekommt Namen: Je näher du heranzoomst, desto mehr werden es.

- **726 Namen**: Städte, Viertel, Countys, Gewässer, Inseln, Autobahnen und Straßen
- **Straßennamen folgen ihrer Straße**, Nummern stehen auf Schildern
- **Eine einfache Textdatei:** Namen ändern, übersetzen oder ein eigenes Paket dazulegen, während das Spiel läuft
- **2.423 echte Orte** in 46 Arten mit Symbol, Name und Entfernung in deiner Nähe, im Teil *Kartenmarker* (Map markers)

<sub>Bilder: eine Vorschau auf einer eigenen Karte, gezeichnet aus offenen Daten (gtadb.org, CC BY 4.0), nicht die Karte des Spiels. Von Anfang an an.</sub>
<!-- own-topics:end -->

## Galerie

<!-- gallery:start -->
**Echte Bilder aus dem Spiel**

<table>
<tr><td align="center" valign="top" width="50%"><a href="gallery-1.0/game-01-vehicle-front.webp"><img src="gallery-1.0/thumb-game-01-vehicle-front.webp" alt="Im Spiel: das Fahrzeugstudio"></a><br><b>Im Spiel: das Fahrzeugstudio</b><br><sub>Dein eigenes Auto auf der Bühne, gefilmt von der Kamera des Spiels.</sub></td><td align="center" valign="top" width="50%"><a href="gallery-1.0/game-04-wardrobe.webp"><img src="gallery-1.0/thumb-game-04-wardrobe.webp" alt="Im Spiel: die Garderobe"></a><br><b>Im Spiel: die Garderobe</b><br><sub>Links, was du trägst, rechts der Katalog.</sub></td></tr>
<tr><td align="center" valign="top" width="50%"><a href="gallery-1.0/game-06-spawned-vehicle.webp"><img src="gallery-1.0/thumb-game-06-spawned-vehicle.webp" alt="Im Spiel: ein Dienstfahrzeug"></a><br><b>Im Spiel: ein Dienstfahrzeug</b><br><sub>Der Police Brigade von der Garagenseite, dazu Tacho, Wetter- und Status-Widget.</sub></td><td align="center" valign="top" width="50%"><a href="gallery-1.0/game-08-widgets-driving.webp"><img src="gallery-1.0/thumb-game-08-widgets-driving.webp" alt="Im Spiel: unterwegs"></a><br><b>Im Spiel: unterwegs</b><br><sub>Oben der Straßenname. Unten der Tacho mit Tempolimit und Tempomat.</sub></td></tr>
<tr><td align="center" valign="top" width="50%"><a href="gallery-1.0/game-10-talk.webp"><img src="gallery-1.0/thumb-game-10-talk.webp" alt="Im Spiel: ein Gespräch auf der Straße"></a><br><b>Im Spiel: ein Gespräch auf der Straße</b><br><sub>Jemand bittet um etwas zu essen: eine Mahlzeit spendieren, das Geld abnehmen oder ablehnen.</sub></td><td align="center" valign="top" width="50%"><a href="gallery-1.0/game-11-call.webp"><img src="gallery-1.0/thumb-game-11-call.webp" alt="Im Spiel: ein Anruf"></a><br><b>Im Spiel: ein Anruf</b><br><sub>Mit einer Taste antworten oder verstreichen lassen.</sub></td></tr>
</table>

**Aus dem Menü gerendert, ohne das Spiel**

<table>
<tr><td align="center" valign="top" width="33%"><a href="gallery-1.0/mod-01-library.webp"><img src="gallery-1.0/thumb-mod-01-library.webp" alt="Mod-Bibliothek"></a><br><b>Mod-Bibliothek</b></td><td align="center" valign="top" width="33%"><a href="gallery-1.0/menu-12-vehicle-hangar.webp"><img src="gallery-1.0/thumb-menu-12-vehicle-hangar.webp" alt="Fahrzeug: Hangar"></a><br><b>Fahrzeug: Hangar</b></td><td align="center" valign="top" width="33%"><a href="gallery-1.0/launch-02-profile.webp"><img src="gallery-1.0/thumb-launch-02-profile.webp" alt="Startbildschirm: deine Art zu spielen"></a><br><b>Startbildschirm: deine Art zu spielen</b></td></tr>
<tr><td align="center" valign="top" width="33%"><a href="gallery-1.0/studio-03-weapon-parts.webp"><img src="gallery-1.0/thumb-studio-03-weapon-parts.webp" alt="Waffenstudio: Teile"></a><br><b>Waffenstudio: Teile</b></td><td align="center" valign="top" width="33%"><a href="gallery-1.0/studio-07-inspector-people.webp"><img src="gallery-1.0/thumb-studio-07-inspector-people.webp" alt="Inspektor: Leute"></a><br><b>Inspektor: Leute</b></td><td align="center" valign="top" width="33%"><a href="gallery-1.0/phone-01-apps.webp"><img src="gallery-1.0/thumb-phone-01-apps.webp" alt="Handy-Apps: Start, Bank, Anlegen"></a><br><b>Handy-Apps: Start, Bank, Anlegen</b></td></tr>
</table>

**[Alle 92 Bilder dieser Version](GALLERY.de.md)**
<!-- gallery:end -->

### Ältere Galerien

<!-- die Galerien der Versionen vor 1.0.0 bleiben, zu, bis jemand klickt -->
<details>
<summary><b>Versionen 0.5 bis 0.9: das Menü Seite für Seite</b> – 37 Bilder, zum Öffnen klicken</summary>

Aus dem damaligen Menü gerendert, ohne das Spiel.

<table>
<tr><td align="center" width="33%"><a href="gallery/01-01-home-now.webp"><img src="gallery/01-01-home-now.webp" alt="HOME › Now"></a><br><sub>HOME › Now</sub></td><td align="center" width="33%"><a href="gallery/02-01-me-vitals.webp"><img src="gallery/02-01-me-vitals.webp" alt="ME › Vitals"></a><br><sub>ME › Vitals</sub></td><td align="center" width="33%"><a href="gallery/02-02-me-moves.webp"><img src="gallery/02-02-me-moves.webp" alt="ME › Moves"></a><br><sub>ME › Moves</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery/02-03-me-wanted.webp"><img src="gallery/02-03-me-wanted.webp" alt="ME › Wanted"></a><br><sub>ME › Wanted</sub></td><td align="center" width="33%"><a href="gallery/02-04-me-look.webp"><img src="gallery/02-04-me-look.webp" alt="ME › Look"></a><br><sub>ME › Look</sub></td><td align="center" width="33%"><a href="gallery/02-05-me-view.webp"><img src="gallery/02-05-me-view.webp" alt="ME › View"></a><br><sub>ME › View</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery/03-01-inventory-weapons.webp"><img src="gallery/03-01-inventory-weapons.webp" alt="INVENTORY › Weapons"></a><br><sub>INVENTORY › Weapons</sub></td><td align="center" width="33%"><a href="gallery/03-02-inventory-workshop.webp"><img src="gallery/03-02-inventory-workshop.webp" alt="INVENTORY › Workshop"></a><br><sub>INVENTORY › Workshop</sub></td><td align="center" width="33%"><a href="gallery/03-03-inventory-items-money.webp"><img src="gallery/03-03-inventory-items-money.webp" alt="INVENTORY › Items & money"></a><br><sub>INVENTORY › Items & money</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery/04-01-vehicle-this-vehicle.webp"><img src="gallery/04-01-vehicle-this-vehicle.webp" alt="VEHICLE › This vehicle"></a><br><sub>VEHICLE › This vehicle</sub></td><td align="center" width="33%"><a href="gallery/04-02-vehicle-handling.webp"><img src="gallery/04-02-vehicle-handling.webp" alt="VEHICLE › Handling"></a><br><sub>VEHICLE › Handling</sub></td><td align="center" width="33%"><a href="gallery/04-03-vehicle-garage.webp"><img src="gallery/04-03-vehicle-garage.webp" alt="VEHICLE › Garage"></a><br><sub>VEHICLE › Garage</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery/04-04-vehicle-hangar.webp"><img src="gallery/04-04-vehicle-hangar.webp" alt="VEHICLE › Hangar"></a><br><sub>VEHICLE › Hangar</sub></td><td align="center" width="33%"><a href="gallery/04-04-vehicle-hangar-workspace.webp"><img src="gallery/04-04-vehicle-hangar-workspace.webp" alt="VEHICLE › Hangar – workspace"></a><br><sub>VEHICLE › Hangar – workspace</sub></td><td align="center" width="33%"><a href="gallery/04-05-vehicle-workshop.webp"><img src="gallery/04-05-vehicle-workshop.webp" alt="VEHICLE › Workshop"></a><br><sub>VEHICLE › Workshop</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery/05-01-travel-go-to.webp"><img src="gallery/05-01-travel-go-to.webp" alt="TRAVEL › Go to"></a><br><sub>TRAVEL › Go to</sub></td><td align="center" width="33%"><a href="gallery/05-02-travel-places.webp"><img src="gallery/05-02-travel-places.webp" alt="TRAVEL › Places"></a><br><sub>TRAVEL › Places</sub></td><td align="center" width="33%"><a href="gallery/06-01-people-nearby.webp"><img src="gallery/06-01-people-nearby.webp" alt="PEOPLE › Nearby"></a><br><sub>PEOPLE › Nearby</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery/06-02-people-crowd.webp"><img src="gallery/06-02-people-crowd.webp" alt="PEOPLE › Crowd"></a><br><sub>PEOPLE › Crowd</sub></td><td align="center" width="33%"><a href="gallery/06-03-people-bodyguards.webp"><img src="gallery/06-03-people-bodyguards.webp" alt="PEOPLE › Bodyguards"></a><br><sub>PEOPLE › Bodyguards</sub></td><td align="center" width="33%"><a href="gallery/06-04-people-spawn.webp"><img src="gallery/06-04-people-spawn.webp" alt="PEOPLE › Spawn"></a><br><sub>PEOPLE › Spawn</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery/06-04-people-spawn-workspace.webp"><img src="gallery/06-04-people-spawn-workspace.webp" alt="PEOPLE › Spawn – workspace"></a><br><sub>PEOPLE › Spawn – workspace</sub></td><td align="center" width="33%"><a href="gallery/07-01-world-time-weather.webp"><img src="gallery/07-01-world-time-weather.webp" alt="WORLD › Time & weather"></a><br><sub>WORLD › Time & weather</sub></td><td align="center" width="33%"><a href="gallery/07-02-world-city.webp"><img src="gallery/07-02-world-city.webp" alt="WORLD › City"></a><br><sub>WORLD › City</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery/07-03-world-build.webp"><img src="gallery/07-03-world-build.webp" alt="WORLD › Build"></a><br><sub>WORLD › Build</sub></td><td align="center" width="33%"><a href="gallery/07-04-world-story.webp"><img src="gallery/07-04-world-story.webp" alt="WORLD › Story"></a><br><sub>WORLD › Story</sub></td><td align="center" width="33%"><a href="gallery/08-01-mods-built-in.webp"><img src="gallery/08-01-mods-built-in.webp" alt="MODS › Built-in"></a><br><sub>MODS › Built-in</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery/08-02-mods-lua-scripts.webp"><img src="gallery/08-02-mods-lua-scripts.webp" alt="MODS › Lua scripts"></a><br><sub>MODS › Lua scripts</sub></td><td align="center" width="33%"><a href="gallery/09-01-research-discovery.webp"><img src="gallery/09-01-research-discovery.webp" alt="RESEARCH › Discovery"></a><br><sub>RESEARCH › Discovery</sub></td><td align="center" width="33%"><a href="gallery/09-02-research-libraries.webp"><img src="gallery/09-02-research-libraries.webp" alt="RESEARCH › Libraries"></a><br><sub>RESEARCH › Libraries</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery/09-03-research-explorer.webp"><img src="gallery/09-03-research-explorer.webp" alt="RESEARCH › Explorer"></a><br><sub>RESEARCH › Explorer</sub></td><td align="center" width="33%"><a href="gallery/09-04-research-signals.webp"><img src="gallery/09-04-research-signals.webp" alt="RESEARCH › Signals"></a><br><sub>RESEARCH › Signals</sub></td><td align="center" width="33%"><a href="gallery/09-05-research-known-gaps.webp"><img src="gallery/09-05-research-known-gaps.webp" alt="RESEARCH › Known gaps"></a><br><sub>RESEARCH › Known gaps</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery/10-01-settings-menu.webp"><img src="gallery/10-01-settings-menu.webp" alt="SETTINGS › Menu"></a><br><sub>SETTINGS › Menu</sub></td><td align="center" width="33%"><a href="gallery/10-02-settings-labs.webp"><img src="gallery/10-02-settings-labs.webp" alt="SETTINGS › Labs"></a><br><sub>SETTINGS › Labs</sub></td><td align="center" width="33%"><a href="gallery/10-03-settings-system.webp"><img src="gallery/10-03-settings-system.webp" alt="SETTINGS › System"></a><br><sub>SETTINGS › System</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery/10-04-settings-about.webp"><img src="gallery/10-04-settings-about.webp" alt="SETTINGS › About"></a><br><sub>SETTINGS › About</sub></td></tr>
</table>

</details>

<details>
<summary><b>Version 0.4: die Anordnung davor</b> – 51 Bilder, zum Öffnen klicken</summary>

Aus dem damaligen Menü gerendert, ohne das Spiel.

<table>
<tr><td align="center" width="33%"><a href="gallery-0.4/01-01-home-home.webp"><img src="gallery-0.4/01-01-home-home.webp" alt="HOME › Home"></a><br><sub>HOME › Home</sub></td><td align="center" width="33%"><a href="gallery-0.4/02-01-player-player-vitals.webp"><img src="gallery-0.4/02-01-player-player-vitals.webp" alt="PLAYER › Player & Vitals"></a><br><sub>PLAYER › Player & Vitals</sub></td><td align="center" width="33%"><a href="gallery-0.4/02-02-player-wanted-police.webp"><img src="gallery-0.4/02-02-player-wanted-police.webp" alt="PLAYER › Wanted & Police"></a><br><sub>PLAYER › Wanted & Police</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/02-03-player-cash-banking.webp"><img src="gallery-0.4/02-03-player-cash-banking.webp" alt="PLAYER › Cash & Banking"></a><br><sub>PLAYER › Cash & Banking</sub></td><td align="center" width="33%"><a href="gallery-0.4/02-04-player-weapons-loadouts.webp"><img src="gallery-0.4/02-04-player-weapons-loadouts.webp" alt="PLAYER › Weapons & Loadouts"></a><br><sub>PLAYER › Weapons & Loadouts</sub></td><td align="center" width="33%"><a href="gallery-0.4/03-01-arsenal-give-weapon.webp"><img src="gallery-0.4/03-01-arsenal-give-weapon.webp" alt="ARSENAL › Give Weapon"></a><br><sub>ARSENAL › Give Weapon</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/03-02-arsenal-weapon-library.webp"><img src="gallery-0.4/03-02-arsenal-weapon-library.webp" alt="ARSENAL › Weapon Library"></a><br><sub>ARSENAL › Weapon Library</sub></td><td align="center" width="33%"><a href="gallery-0.4/03-02-arsenal-weapon-library-workspace.webp"><img src="gallery-0.4/03-02-arsenal-weapon-library-workspace.webp" alt="ARSENAL › Weapon Library – workspace"></a><br><sub>ARSENAL › Weapon Library – workspace</sub></td><td align="center" width="33%"><a href="gallery-0.4/03-03-arsenal-customize-weapon.webp"><img src="gallery-0.4/03-03-arsenal-customize-weapon.webp" alt="ARSENAL › Customize Weapon"></a><br><sub>ARSENAL › Customize Weapon</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/03-04-arsenal-weapon-workshop.webp"><img src="gallery-0.4/03-04-arsenal-weapon-workshop.webp" alt="ARSENAL › Weapon Workshop"></a><br><sub>ARSENAL › Weapon Workshop</sub></td><td align="center" width="33%"><a href="gallery-0.4/03-05-arsenal-give-items.webp"><img src="gallery-0.4/03-05-arsenal-give-items.webp" alt="ARSENAL › Give Items"></a><br><sub>ARSENAL › Give Items</sub></td><td align="center" width="33%"><a href="gallery-0.4/04-01-garage-vehicle-condition.webp"><img src="gallery-0.4/04-01-garage-vehicle-condition.webp" alt="GARAGE › Vehicle Condition"></a><br><sub>GARAGE › Vehicle Condition</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/04-02-garage-driving.webp"><img src="gallery-0.4/04-02-garage-driving.webp" alt="GARAGE › Driving"></a><br><sub>GARAGE › Driving</sub></td><td align="center" width="33%"><a href="gallery-0.4/04-03-garage-saved-cars.webp"><img src="gallery-0.4/04-03-garage-saved-cars.webp" alt="GARAGE › Saved Cars"></a><br><sub>GARAGE › Saved Cars</sub></td><td align="center" width="33%"><a href="gallery-0.4/04-04-garage-vehicle-hangar.webp"><img src="gallery-0.4/04-04-garage-vehicle-hangar.webp" alt="GARAGE › Vehicle Hangar"></a><br><sub>GARAGE › Vehicle Hangar</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/04-04-garage-vehicle-hangar-workspace.webp"><img src="gallery-0.4/04-04-garage-vehicle-hangar-workspace.webp" alt="GARAGE › Vehicle Hangar – workspace"></a><br><sub>GARAGE › Vehicle Hangar – workspace</sub></td><td align="center" width="33%"><a href="gallery-0.4/04-05-garage-vehicle-workshop.webp"><img src="gallery-0.4/04-05-garage-vehicle-workshop.webp" alt="GARAGE › Vehicle Workshop"></a><br><sub>GARAGE › Vehicle Workshop</sub></td><td align="center" width="33%"><a href="gallery-0.4/05-01-travel-teleport-places.webp"><img src="gallery-0.4/05-01-travel-teleport-places.webp" alt="TRAVEL › Teleport & Places"></a><br><sub>TRAVEL › Teleport & Places</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/05-02-travel-saved-positions.webp"><img src="gallery-0.4/05-02-travel-saved-positions.webp" alt="TRAVEL › Saved Positions"></a><br><sub>TRAVEL › Saved Positions</sub></td><td align="center" width="33%"><a href="gallery-0.4/05-03-travel-landmarks.webp"><img src="gallery-0.4/05-03-travel-landmarks.webp" alt="TRAVEL › Landmarks"></a><br><sub>TRAVEL › Landmarks</sub></td><td align="center" width="33%"><a href="gallery-0.4/06-01-world-time.webp"><img src="gallery-0.4/06-01-world-time.webp" alt="WORLD › Time"></a><br><sub>WORLD › Time</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/06-02-world-weather.webp"><img src="gallery-0.4/06-02-world-weather.webp" alt="WORLD › Weather"></a><br><sub>WORLD › Weather</sub></td><td align="center" width="33%"><a href="gallery-0.4/06-03-world-world-traffic.webp"><img src="gallery-0.4/06-03-world-world-traffic.webp" alt="WORLD › World & Traffic"></a><br><sub>WORLD › World & Traffic</sub></td><td align="center" width="33%"><a href="gallery-0.4/06-04-world-story.webp"><img src="gallery-0.4/06-04-world-story.webp" alt="WORLD › Story"></a><br><sub>WORLD › Story</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/07-01-people-people-nearby.webp"><img src="gallery-0.4/07-01-people-people-nearby.webp" alt="PEOPLE › People Nearby"></a><br><sub>PEOPLE › People Nearby</sub></td><td align="center" width="33%"><a href="gallery-0.4/07-02-people-bodyguards.webp"><img src="gallery-0.4/07-02-people-bodyguards.webp" alt="PEOPLE › Bodyguards"></a><br><sub>PEOPLE › Bodyguards</sub></td><td align="center" width="33%"><a href="gallery-0.4/07-03-people-clothing-library.webp"><img src="gallery-0.4/07-03-people-clothing-library.webp" alt="PEOPLE › Clothing Library"></a><br><sub>PEOPLE › Clothing Library</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/07-03-people-clothing-library-workspace.webp"><img src="gallery-0.4/07-03-people-clothing-library-workspace.webp" alt="PEOPLE › Clothing Library – workspace"></a><br><sub>PEOPLE › Clothing Library – workspace</sub></td><td align="center" width="33%"><a href="gallery-0.4/08-01-discovery-npcs.webp"><img src="gallery-0.4/08-01-discovery-npcs.webp" alt="DISCOVERY › NPCs"></a><br><sub>DISCOVERY › NPCs</sub></td><td align="center" width="33%"><a href="gallery-0.4/08-01-discovery-npcs-workspace.webp"><img src="gallery-0.4/08-01-discovery-npcs-workspace.webp" alt="DISCOVERY › NPCs – workspace"></a><br><sub>DISCOVERY › NPCs – workspace</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/08-02-discovery-animals.webp"><img src="gallery-0.4/08-02-discovery-animals.webp" alt="DISCOVERY › Animals"></a><br><sub>DISCOVERY › Animals</sub></td><td align="center" width="33%"><a href="gallery-0.4/08-02-discovery-animals-workspace.webp"><img src="gallery-0.4/08-02-discovery-animals-workspace.webp" alt="DISCOVERY › Animals – workspace"></a><br><sub>DISCOVERY › Animals – workspace</sub></td><td align="center" width="33%"><a href="gallery-0.4/08-03-discovery-props.webp"><img src="gallery-0.4/08-03-discovery-props.webp" alt="DISCOVERY › Props"></a><br><sub>DISCOVERY › Props</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/08-03-discovery-props-workspace.webp"><img src="gallery-0.4/08-03-discovery-props-workspace.webp" alt="DISCOVERY › Props – workspace"></a><br><sub>DISCOVERY › Props – workspace</sub></td><td align="center" width="33%"><a href="gallery-0.4/08-04-discovery-prop-editor.webp"><img src="gallery-0.4/08-04-discovery-prop-editor.webp" alt="DISCOVERY › Prop Editor"></a><br><sub>DISCOVERY › Prop Editor</sub></td><td align="center" width="33%"><a href="gallery-0.4/08-05-discovery-candidates.webp"><img src="gallery-0.4/08-05-discovery-candidates.webp" alt="DISCOVERY › Candidates"></a><br><sub>DISCOVERY › Candidates</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/08-05-discovery-candidates-workspace.webp"><img src="gallery-0.4/08-05-discovery-candidates-workspace.webp" alt="DISCOVERY › Candidates – workspace"></a><br><sub>DISCOVERY › Candidates – workspace</sub></td><td align="center" width="33%"><a href="gallery-0.4/09-01-tools-explorer.webp"><img src="gallery-0.4/09-01-tools-explorer.webp" alt="TOOLS › Explorer"></a><br><sub>TOOLS › Explorer</sub></td><td align="center" width="33%"><a href="gallery-0.4/09-02-tools-signal-recorder.webp"><img src="gallery-0.4/09-02-tools-signal-recorder.webp" alt="TOOLS › Signal Recorder"></a><br><sub>TOOLS › Signal Recorder</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/09-02-tools-signal-recorder-workspace.webp"><img src="gallery-0.4/09-02-tools-signal-recorder-workspace.webp" alt="TOOLS › Signal Recorder – workspace"></a><br><sub>TOOLS › Signal Recorder – workspace</sub></td><td align="center" width="33%"><a href="gallery-0.4/09-03-tools-logger.webp"><img src="gallery-0.4/09-03-tools-logger.webp" alt="TOOLS › Logger"></a><br><sub>TOOLS › Logger</sub></td><td align="center" width="33%"><a href="gallery-0.4/09-03-tools-logger-workspace.webp"><img src="gallery-0.4/09-03-tools-logger-workspace.webp" alt="TOOLS › Logger – workspace"></a><br><sub>TOOLS › Logger – workspace</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/09-04-tools-lua-mods.webp"><img src="gallery-0.4/09-04-tools-lua-mods.webp" alt="TOOLS › Lua Mods"></a><br><sub>TOOLS › Lua Mods</sub></td><td align="center" width="33%"><a href="gallery-0.4/09-05-tools-mod-page.webp"><img src="gallery-0.4/09-05-tools-mod-page.webp" alt="TOOLS › Mod Page"></a><br><sub>TOOLS › Mod Page</sub></td><td align="center" width="33%"><a href="gallery-0.4/10-01-system-display.webp"><img src="gallery-0.4/10-01-system-display.webp" alt="SYSTEM › Display"></a><br><sub>SYSTEM › Display</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/10-02-system-settings.webp"><img src="gallery-0.4/10-02-system-settings.webp" alt="SYSTEM › Settings"></a><br><sub>SYSTEM › Settings</sub></td><td align="center" width="33%"><a href="gallery-0.4/10-03-system-menu-keys.webp"><img src="gallery-0.4/10-03-system-menu-keys.webp" alt="SYSTEM › Menu Keys"></a><br><sub>SYSTEM › Menu Keys</sub></td><td align="center" width="33%"><a href="gallery-0.4/10-04-system-labs.webp"><img src="gallery-0.4/10-04-system-labs.webp" alt="SYSTEM › Labs"></a><br><sub>SYSTEM › Labs</sub></td></tr>
<tr><td align="center" width="33%"><a href="gallery-0.4/10-05-system-about.webp"><img src="gallery-0.4/10-05-system-about.webp" alt="SYSTEM › About"></a><br><sub>SYSTEM › About</sub></td><td align="center" width="33%"><a href="gallery-0.4/11-01-credits-credits-legal.webp"><img src="gallery-0.4/11-01-credits-credits-legal.webp" alt="CREDITS › Credits & Legal"></a><br><sub>CREDITS › Credits & Legal</sub></td><td align="center" width="33%"><a href="gallery-0.4/11-02-credits-special-thanks.webp"><img src="gallery-0.4/11-02-credits-special-thanks.webp" alt="CREDITS › Special Thanks"></a><br><sub>CREDITS › Special Thanks</sub></td></tr>
</table>

</details>

## Auf einen Blick

| Gruppe | Was darin ist |
|---|---|
| **START** | was gerade eingeschaltet ist, deine angehefteten Zeilen (Num + heftet eine an), die zuletzt benutzten Zeilen und die Statistik der Sitzung |
| **ICH** | Unverwundbarkeit und Körperwerte, kein Schaden, kein Umfallen, Heilung, Trainingswerte (setzen, voll, niedrig, einfrieren), schnelles Laufen, Supersprung, Schockwelle, Schleichen, Emotes; Fahndung, sechs Sterne und Reaktionen der Polizei; Sets aus Kleidung und Waffen mit einem Druck; der Figureneditor mit Körper, Maßen und Kleiderschrank (mehr als 4.800 Teile), die Uniformen des Spiels und die einzelnen Teile davon; Widgets, Kamera, freie Kamera und Bildfilter |
| **INVENTAR** | 117 Waffen auf dem Weg des Spiels, Waffensets, Munition, Wirkung der Treffer (explosiv, brennend, Teleport, Löschen, Schubkraft), die Waffenwerkstatt mit Teilen, Oberflächen und Tarnmustern; Geld in die Brieftasche und auf die Bank über die Funktionen des Spiels, mehr als 1.600 Gegenstände |
| **FAHRZEUG** | Reparatur, Schutz, Türen, Licht, Blinker und Motor; Fahrverhalten, Haftung, Tempo, Tank und Lachgas; Reifensets, Fahrwerkshöhe und Sturz; die Garage mit deinen Fahrzeugen und gespeicherten Autos als Karten, jede Garage als Raster mit 10 Plätzen, Polizei- und Dienstversionen, Polizeiautos zum Behalten; der Hangar mit Klassen und Bildern; die Fahrzeugwerkstatt |
| **REISEN** | Teleport zum Wegpunkt, der auf dem Boden landet, Teleport dorthin, wohin du schaust, automatisches Fahren, kurze Sprünge, beliebig viele eigene Orte mit Namen, 178 sehenswerte Orte und die 149 Startpunkte der Missionen |
| **LEUTE** | Leute in der Nähe (Befehle für einzelne) und das Gesprächsmenü, wie die Menge reagiert und Befehle für alle ringsum, bis zu 20 Leibwächter, der Katalog der Leute und Tiere |
| **WELT** | Uhrzeit, Spieltempo und Wetter (mit der Wetterkorrektur), Wellen und Wasserstand, Ereignisse, Verkehr und Passanten, Unruhen und Bürgerkrieg, Innenräume, Objekte und der Objekteditor, Werkzeuge für Geschichte und Beziehungen, Missionszeit anhalten |
| **MODS** | die Mod-Bibliothek, ein Mod-Manager: jede Lua-Mod mit Bild, Schaltern, Einstellungen, Tasten, Anleitung und Log; die Reihenfolge beim Laden, Profile, eine Prüfung auf Probleme, Neuladen ohne Neustart |
| **FORSCHUNG** | der Discovery Logger und seine Kandidaten, Bibliotheken neu laden, Untersuchung von Objekten, Signalrekorder, bekannte Lücken |
| **OPTIONEN** | Sprache, Design und Mini-Leiste, eine eigene Taste für jede Zeile, Labs und Erzeugen aus Bibliotheken, gespeicherte Einstellungen, das Leistungslog, Änderungen, Danksagung und Angaben für Fehlerberichte; Testliste und Mod-Tests für Tester |

### Alle Funktionen

Jede Zeile des Menüs mit ihrem Stand steht in **[FEATURES.md](FEATURES.md)**, erzeugt aus dem Quelltext. Das
[Wiki](https://github.com/BattleOnTheRock/VINCO/wiki) hat dieselbe Liste mit den Beschreibungen der Funktionen.

<!-- features:start -->
| Gruppe | Zeilen | Im Spiel bestätigt | Im Test | Lab |
|---|---:|---:|---:|---:|
| [**HOME**](FEATURES.md#home) | entsteht beim Öffnen | – | – | – |
| [**ME**](FEATURES.md#me) | 220 | 71 | 55 | 24 |
| [**INVENTORY**](FEATURES.md#inventory) | 26 | 12 | 3 | 1 |
| [**VEHICLE**](FEATURES.md#vehicle) | 118 | 44 | 26 | 22 |
| [**TRAVEL**](FEATURES.md#travel) | 27 | 21 | 2 | – |
| [**PEOPLE**](FEATURES.md#people) | 51 | 27 | 4 | 1 |
| [**WORLD**](FEATURES.md#world) | 92 | 35 | 5 | 19 |
| [**MODS**](FEATURES.md#mods) | entsteht beim Öffnen | – | – | – |
| [**RESEARCH**](FEATURES.md#research) | 50 | 31 | – | 3 |
| [**SETTINGS**](FEATURES.md#settings) | 57 | 14 | 9 | 10 |
<!-- features:end -->

*Im Spiel bestätigt* = jemand hat gesehen, dass es wirkt, oder ein Test im Spiel hat es gemessen. *Im Test* = gebaut, wartet darauf. *Lab* = ein Versuch, gesperrt, bis du
Labs einschaltest. Die übrigen Zeilen sind veröffentlicht, aber ohne eingetragene Bestätigung. Eine Bestätigung stammt aus der Version, in der es jemand gesehen hat; das
Programm hinter den Zeilen wurde für 1.0.0 neu geschrieben. Eine Zeile, die im Menü an zwei Stellen steht, zählt einmal.

## Widgets

Eigene Anzeigen von VINCØ auf dem Spielbild. Jede hat ihren Schalter in *ICH › Sicht*, es gibt sie in bis zu acht Designs, und du verschiebst sie mit
der Maus. **[Alle Widgets, die Handy-Apps und die Karte im Einzelnen](WIDGETS.md)**

![Tacho mit Tempomat, Navigationsbanner und Wetter-Widget](images/hud-speedometer.webp)

<sub>Gezeichnet, kein Bildschirmfoto: zusammengesetzt aus dem Bild der Widgets in der Anordnung des Spiels, mit Werten einer Beispielfahrt.</sub>

| Beim Fahren | Um dich herum | Über dich |
|---|---|---|
| Tacho mit Bordcomputer, Tempomat und Tempolimit | Wetter mit Temperatur und dem, was kommt | Gesundheit, Ausdauer, Konzentration, Hunger, Durst, Schlaf |
| Navigationsbanner mit der nächsten Abbiegung | Kompass und Straßennamen | Fahndung und Polizei |
| Routenpfeile auf der Straße, Rückfahrkamera | Namen auf der Weltkarte | Waffe, Munition, Fadenkreuz, Geld |
| dein eigenes Radio (im Test) | eine eigene Minikarte (im Test) | Fundstücke, getragene Waffen, Uhr (im Test) |

Welche davon du willst und wo sie stehen, kannst du schon im Startbildschirm festlegen, bevor das Spiel beginnt (im Test): *Standard* ohne Minikarte,
*Standard mit Hilfe* mit Minikarte, *Nur die des Spiels*, *Alles* oder deine eigene Auswahl. Kein Wert steht doppelt da, und was im Kampf oder im
Gespräch nicht gebraucht wird, tritt zurück.

| Nacht | Tag, im Regen |
|---|---|
| ![Routenpfeile nachts auf der Autobahn, mit Story-Werten, Wetter, Navigationsbanner und Tacho](images/route-arrows-night.webp) | ![Routenpfeile im Regen, sie führen in die Ausfahrt](images/route-arrows-day.webp) |

<sub>Echte Bilder aus dem Spiel, 2026-12-20.</sub>

## Mods

Dreiunddreißig Lua-Mods kommen mit VINCØ: zweiunddreißig einzelne und das Paket *Better Life* mit 59 Teilen. Version 1.0.0 hat zwanzig und 49 davon; die anderen kamen mit 1.1.0. Sie sind **eigene Arbeit des Autors**, an einigen Stellen mit Ideen, Listen und offenen Daten anderer, die in den
[Credits](../CREDITS.md) und den [Hinweisen](../NOTICE.md) genannt sind. Alle sind aus, bis du sie in *MODS › Bibliothek* einschaltest.

> [!NOTE]
> **Alle Lua-Mods sind im Test.** Sie bestehen die automatischen Tests außerhalb des Spiels. Jede ist auch im Spiel durch ihren eigenen Test gelaufen, zwischen dem 26. und 30. Dezember 2026, und die meisten wurden seitdem noch einmal geändert; das meiste, was sie tun, hat noch niemand beobachtet. Deine
> Rückmeldung entscheidet, was als bestätigt gilt.

**Wie weit sie angebunden sind:** Von 91 Mods und Teilen sind 63 angebunden 🟢 und 28 teilweise 🟡; nur eine Grundlage 🔴 ist keine. Was jeweils fehlt:
**[was noch nicht angebunden ist](releases/1.1.0.de.md#was-noch-nicht-angebunden-ist)**.

| Mod | Was sie macht |
|---|---|
| **Better Life** | das Paket: *Dein Leben* (Bedürfnisse, Verletzungen, Verbluten, Wohnen und Schlafen, Nachbarn, Geld, Planer, Arbeit, Führerschein, Waffenscheine, Läden, kleine Geschäfte, Freunde, Abende in der Stadt, Casino, Zelten und Jagen, Wohnmobil, Inventar), *Die Stadt* (Verkehr, Verkehrsregeln, Leben auf der Straße, Polizei, Gericht und Gefängnis, Leute, die antworten und mit dir reden, Nachrichten, Stürme, Krankenhaus, Tatorte, städtische Dienste), *Fahren* (Tempomat, Routenpfeile, Autopflege, Autohandel, Autohäuser), die Handy-Apps und alle Anzeigen |
| **Partner**, **Crew**, **Pet dog** | Gesellschaft, die dir folgt, hilft, dich verteidigt und mitfährt: Begleiter, Truppe, Hund |
| **Courier jobs**, **Taxi fares**, **City jobs**, **City careers** | Arbeit: Pakete, Fahrgäste, Feuerwehr, Rettungsdienst, Bus und Pannendienst; Post, Gerichtspost, Wachdienst, Müllabfuhr und Lkw |
| **Air service**, **Harbour jobs** | Arbeit in der Luft und auf dem Wasser: Gäste, Suchflüge, Waren, Boote und Fisch |
| **My plane**, **My boat**, **Doors** | eigene Flugzeuge und Boote, die bleiben, wo du sie lässt; eine echte Tür auf- oder abschließen |
| **Big jobs**, **Cases**, **Arena**, **City hack** | drei Ziele für dich und deine Crew; kleine Kriminalfälle zum Lösen; Wellen von Gegnern; Autos und Geldautomaten, die du mit dem Handy störst |
| **Police duty**, **Bounty** | auf der Seite des Gesetzes, oder Geld dafür, ihm zu entkommen |
| **Speed records**, **Train driver** | Viertelmeile, Bremsweg und Sprünge; die Züge selbst fahren |
| **Photo mode**, **Come back here** | die Welt für ein Foto anhalten; nach dem Laden wieder dort stehen, wo du warst |
| **Hits and falls**, **Firefights** | Leute reagieren darauf, wo sie getroffen werden; Gegner, die in Deckung gehen und zusammenarbeiten |
| **Outbreak** | die Untoten in der Stadt, für eine Nacht oder als Kampagne; danach ist alles wie vorher |
| **Street race**, **Match day**, **Strange Leonida**, **Film** | Straßenrennen; Tage mit einem Spiel im Stadion; Rätsel im ganzen Staat; Kamerafahrten für deine Clips |
| **Chaos**, **Sandbox guns** | Tornado, schwarzes Loch, Meteore, Erdbeben; Waffen, die umwerfen, einfrieren oder schweben lassen |
| **Collector** | was in deiner Tasche ist, was du schon einmal hattest und was fehlt. Er fragt das laufende Spiel, was es gibt; von Hand mit der Tasche verglichen hat das noch niemand, siehe [bekannte Probleme](#bekannte-probleme-und-offene-arbeiten) |

### Neue Mods ohne neues Menü

Zu jeder Version gibt es die Mods auch einzeln, als `VINCO-<Version>-mods-only.zip`. Du bekommst sie über [Vor dem Download](DOWNLOAD.de.md).

- **Wer sie braucht:** wer VINCØ 1.1 oder neuer hat und neuere Mods möchte. Im Hauptpaket sind sie schon enthalten.
- **So geht es:** Spiel schließen, entpacken und `install-vinco.ps1` mit `-ModsOnly` starten. Das Skript vergleicht jede Datei mit den Prüfsummen, legt eine Sicherung an und lässt deine Einstellungen, deine gespeicherten Dinge und die Mods anderer in Ruhe. Die Schritte stehen in `READ-ME-MODS-ONLY.txt`.
- **Echt oder nicht:** Die Liste der Dateien ist von uns signiert. Das Menü prüft die Signatur und zeigt eine veränderte Mod als verändert an.
- **Direkt aus dem Menü: in 1.1 noch nicht.** An einem Knopf, der neue Mods holt, wird gearbeitet. Er lädt aus den Versionen dieses Projekts, nur wenn du ihn drückst, und kommt zuerst als Beta. Einen eigenen Server oder eine Datenbank betreiben wir dafür nicht.

**[Jede Mod und jeder Teil im Einzelnen](MOD-GUIDE.de.md)** · [Pläne für die Mods](MOD-PLANS.md) · [eigene Mods schreiben](lua-api.md) · [Beispiele](../examples)

## Voraussetzungen

| | |
|---|---|
| Spiel | GTA VI, Xbox Series („Scarlett“) Build **1.0.2.1** (PE-Zeitstempel **1794606036**). Andere Builds werden nicht unterstützt: Zeilen, die Adressen des Spiels benutzen, prüfen zuerst den Code und lehnen ab |
| Modus | nur der Storymodus, offline |
| Layer | VINCØ läuft in einer Kompatibilitätsschicht (Layer), die das Spiel am PC startet. Der Layer lädt eine Datei von uns, `VINCOHook.dll` |
| Eingabe | Maus und Tastatur; ein Gamepad kann das Menü auch bedienen (auf Wunsch, anfangs aus, nicht getestet) |

**VINCØ wird seit dem 2026-12-19 auf [VODKA](https://github.com/skuza-oss/vodka) getestet und entwickelt.** VODKA läuft gut mit VINCØ und wird von vielen
Spielern benutzt, deshalb werden neue Versionen zuerst dort getestet. VINCØ bleibt offen für jeden Layer: Zeilen für Dinge, die VODKA selbst
kann (etwa die Wetterkorrektur), bleiben im Menü, weil sie anderen Layern fehlen. CNF-Larp wurde bis 0.5.0 getestet. VINCØ erkennt auch
Tequila, andere Larp-Abkömmlinge, VIctory und dessen Abkömmlinge; sie sind nicht getestet.

**Linux:** bestätigt über Wine / Proton mit einem Layer, der selbst unter Linux läuft, zum Beispiel VODKA. Das war mit Versionen vor 1.0.0; den neuen Hook hat dort
noch niemand ausprobiert. **Mac:** nicht getestet; es kann nur mit einem Layer gehen, der über CrossOver oder Wine läuft.

Alle Layer mit ihren Mod-Ordnern: [INSTALL.de.md](INSTALL.de.md#die-layer).

## Schnellstart

1. **Spiel zuerst die Story**, am besten zu 100 %, und **sichere deine Spielstände**. Die erste Seite der Einrichtung vor dem Spiel hat einen Knopf dafür; drückst du ihn nicht, macht die Einrichtung die Kopie selbst, bevor sie etwas schreibt.
2. Lies [Vor dem Download](DOWNLOAD.de.md): Einige Virenscanner melden VINCØ. Der Link zu `VINCO-1.1.0-win64.zip` steht auf dieser Seite. Hol dir VINCØ nur aus diesem Projekt.
3. Entpacke die Datei und schließe das Spiel. Kopiere alles aus dem Ordner `mods` in den Mod-Ordner deines Layers (VODKA: `mods` neben
   `vodka.exe`), oder überlass es dem Skript, das vorher eine Sicherung anlegt:

   ```powershell
   powershell -ExecutionPolicy Bypass -File install-vinco.ps1 -Mods "D:\Games\vodka-win64\mods"
   ```
4. Starte das Spiel. Beim ersten Mal zeigt VINCØ seine Lizenz: Akzeptiere sie, wähle deine Art von Spiel (mehr zu tun, Chaos, Tiefe und Rollenspiel, *Wahl der Macher* oder nur das Menü), dann drücke **F4** oder **B**.

Im Mod-Ordner liegen danach eine Datei, `VINCOHook.dll`, ein Ordner, `VINCO`, mit allem anderen von uns, und die Lua-Mods in `scripts`.

| | |
|---|---|
| **Aktualisieren** | das Skript aus der neuen Zip-Datei starten. Es sichert vorher die Version, die du hast. Von Hand: genauso kopieren wie oben. Der erste Start kopiert deine Einstellungen nach `mods\VINCO` und hängt `.disabled` an die Programmdateien der alten Version. Nach einem Update von Hand kann es sein, dass dieser Start nur aufräumt und dich bittet, **das Spiel noch einmal zu starten** |
| **Zurückgehen** | dasselbe Skript mit `-Rollback` am Ende |
| **Entfernen** | `VINCOHook.dll`, den Ordner `VINCO` (darin liegen deine Einstellungen) und unsere Mods in `scripts` löschen |
| **Selbst bauen** | `SETUP-AND-BUILD.bat` doppelt anklicken |

**Plugins (`.asi`), die für ViceHook, VISE oder ScriptHook VI gemacht sind,** können laufen, wenn VINCØ die Funktionen hat, die sie brauchen (im Test: außerhalb des
Spiels geprüft, im Spiel lief noch kein echtes). Sie brauchen einen kleinen Extra-Download, `VINCO-1.1.0-other-loaders.zip`, den es noch nicht gibt. Jedes ist aus, bis du es unter *MODS › Bibliothek › Für andere Loader gemacht* einschaltest. Siehe
[COMPATIBILITY.de.md](COMPATIBILITY.de.md). Mit 1.0.0 laufen sie nicht. Lua-Mods, die
`vh` benutzen, laufen weiter. Jeder Schritt, die Liste der alten Mods, der Ort deiner Einstellungen und die Prüfsummen: **[INSTALL.de.md](INSTALL.de.md)**

## Steuerung

| Taste | |
|---|---|
| **F4** oder **B** | Menü öffnen / schließen |
| Maus | wählen, schalten, blättern |
| Num 8 / 2, Num 4 / 6, Num 5 | bewegen, Wert ändern, ausführen |
| Num 0 oder Esc | zurück |
| Bild auf / Bild ab, Num 7 / 9 | Gruppe, Reiter |
| Num / | alle Zeilen durchsuchen |
| Num + / Num - | Zeile auf *START* anheften / ihr eine eigene Taste geben |

**Kein Ziffernblock?** Die Pfeiltasten, Enter und die Rücktaste tun dasselbe, und jede Taste lässt sich ändern. Alle Tasten, die Mod-Bibliothek, die
Studios und wie Einstellungen gespeichert werden: **[USING.de.md](USING.de.md)**

## Das Menü benutzen

- Es funktioniert überall im Storymodus: zu Fuß, im Fahrzeug, in Missionen und im Pausemenü. Das Spiel läuft dahinter weiter.
- Oben zehn Gruppen als Reiter, links ihre Seiten, die Zeilen als Karten. Rechts steht, was eine Zeile tut, wie ihr Stand ist und ob sie riskant ist.
- *Studio* links öffnet die Editoren über den ganzen Bildschirm, *Mini-Leiste* eine kleine Leiste, bei der du weiterspielen kannst.
- Einstellungen liegen in `mods\VINCO`, in Dateien mit dem Namen `VINCO_*.ini`. Mehr: [USING.de.md](USING.de.md#das-menü-benutzen)

## Labs und riskante Zeilen

Zeilen mit **[Lab]** sind Versuche. Sie bleiben gesperrt, bis *OPTIONEN › Labs › Experimentelle Funktionen* eingeschaltet ist. Viele davon sind im Spiel
noch nicht bestätigt; die Beschreibung sagt, was jede Zeile aufruft und was bekannt ist.

Zeilen, die den Rest deines Durchgangs verändern können, sind als **riskant** markiert: zum Beispiel Geld, Stand der Geschichte und Beziehungen,
Missionszeiten, das Aufdecken der Karte, Einrichtung von Innenräumen, der Figurentausch, das Eintragen eines eigenen Fahrzeugs und der
Garagenversuch. Sie haben eine rote Linie und fragen vorher nach. **Sichere deinen Spielstand, bevor du sie ausprobierst.** Die ganze Liste:
[USING.de.md](USING.de.md#labs-und-riskante-zeilen)

## Bekannte Probleme und offene Arbeiten

**Funktioniert bekanntermaßen nicht**

| Zeile oder Mod | Stand |
|---|---|
| Kleines Bild der Rückfahrkamera | es bleibt leer, deshalb dreht sich der ganze Blick, und das funktioniert |
| *Sammler* (Collector, Lua-Mod) | fragt das laufende Spiel, was es gibt, in der Sprache, in der du spielst. Mit der Fassung davor bestand er am 2026-12-24 seine 60 Prüfungen; von Hand mit der Tasche verglichen hat das noch niemand. Fundorte kennt er nicht |
| *Fahrten* (Rides, Lua-Mod) und der Streifenwagen von *Städtische Dienste* (City services, Lua-Mod) | im Lauf vom 2026-12-24 kamen weder die Taxis noch der Streifenwagen durch, neben einer geteilten Straße |
| Mehr Waffenschaden, zweiter Weg [Lab] | keine Wirkung. Die normale Zeile *Waffenschaden* wirkt |
| Nachtsicht [Lab] | der Effekt des Spiels startet nicht; *Sichtfilter › Taktische Nachtsicht* sieht so aus |
| Die Kartensymbole des Spiels nach Arten | lassen sich nicht ausblenden: Das Spiel nimmt den Befehl an, seine Karte bleibt gleich |
| Gesicht und Kopfform, Radiosender wählen | in diesem Build ist kein Weg bekannt, der funktioniert |

**Zu wenig getestet:** alle Lua-Mods, die Handy-Apps, die Studios, die Namen auf der Weltkarte und das meiste, was seit 1.0.0 neu ist. Ein vollständiger Lauf
des fertigen Programms am 2026-12-24: 5.718 Prüfungen bestanden, 31 nicht, bei 257 muss jemand das Bild ansehen, 21 übersprungen. Eine bestandene Prüfung heißt nicht, dass jemand damit gespielt hat. Das Spanische hat noch kein Muttersprachler geprüft, und einige
Meldungen gibt es nur auf Englisch.

Insgesamt sind 80 Zeilen Lab-Zeilen, und bei 255 Zeilen steht eine Bestätigung aus dem Spiel. Die ganze Liste mit allem, was geplant oder halb
fertig ist: **[KNOWN-ISSUES.de.md](KNOWN-ISSUES.de.md)**. Berichte mit den Zeilen aus dem Log sind sehr willkommen.

## Roadmap und Wiki

| Schritt | Worum es geht |
|---|---|
| **1.0 Preview Alpha** (1.0.0) | die Plattform steht: Menü, Modloader und Lua-Schnittstelle. Noch ist nicht alles im Spiel bestätigt |
| **[1.1](releases/1.1.0.de.md)** (1.1.0) | Alltag und Recht (Akte, Waffenscheine, feste Stellen, Ämter, Geld, Autohäuser, Jagd), Mods, die deinen Spielständen folgen, bessere Werkzeuge für Mod-Autoren, ein Stil für alle Widgets, Polizeiarbeit, Erste Hilfe, echte Orte und ein Mod-Manager. Einzelne Teile wurden im Spiel ausprobiert, nicht alles |
| **1.1.x** | bestätigen und korrigieren |
| **Danach** | Online-Schutz 0.1: Menü und Mods schalten sich in einer Online-Sitzung selbst ab |
| **Später** | was bisher weggelassen ist, mehr Sprachen |

Was jeder Schritt erreichen muss, was vom alten Plan für 1.0 noch fehlt und was wir bewusst nicht machen: **[ROADMAP.md](../ROADMAP.md)**.
Der Plan für Alltag und Recht, der kein Versprechen ist: **[docs/ROADMAP.md](ROADMAP.md)**

Das **[Wiki](https://github.com/BattleOnTheRock/VINCO/wiki)** entsteht aus diesem Projekt: jede Menügruppe mit dem Stand jeder Zeile, die
[Beschreibungen der Funktionen](../specs/features.toml), die Testmatrix, die Lua-Schnittstelle und häufige Fragen. Dieselben Seiten liegen in
[`docs/wiki`](wiki/Home.md).

**Möchtest du helfen? Lass das Spiel sich selbst testen.** Unsere Testskripte liegen als eigene Downloads neben jeder Version: die *Testversion*, die alles von allein durchläuft, und die *Mod-Tests* für die Version, mit der du spielst. [Was sie tun, wie man sie benutzt und wieder entfernt](../tests-in-game/README.md) (englisch). In 1.0.0 stehen sie noch im Menü selbst ([so geht es](releases/1.0.0.de.md#hilf-uns-lass-das-spiel-sich-selbst-testen)). Oder probier selbst etwas aus und schreib auf, was du gesehen hast: [so läuft das Testen](BETA.md),
[Formulare für Meldungen](https://github.com/BattleOnTheRock/VINCO/issues/new/choose).

## Datenschutz und Sicherheit

- **Zwei Netzzugriffe, beide nur, wenn du willst.** Der erste ist die **Suche nach Updates**. Sie ist **von
  Haus aus ausgeschaltet**: Nur wenn *Beim Start nach Updates suchen* an ist oder du *Jetzt nach Updates suchen* drückst (*OPTIONEN › System ›
  Updates*), fragt sie einmal per HTTPS die öffentliche Versionsliste von VINCØ bei GitHub ab
  (`api.github.com/repos/BattleOnTheRock/VINCO/releases`). Die Anfrage enthält nichts über dich oder deinen PC, es ist ein einfaches GET mit dem
  allgemeinen Namen `VINCO-update-check`; wie bei jeder Webanfrage sieht GitHub deine IP-Adresse. Sie liest nur die Versionsnamen, lädt oder
  installiert nie etwas, und das Ergebnis steht im Log. Der zweite sind die **Testberichte**, siehe nächster Punkt. Ohne dein Ja verlässt kein Log und kein Bericht deinen PC, außer du
  kopierst ihn selbst. `VINCOHook.dll` enthält keinen Netzwerkcode. Nur das Bauen geht ins Netz: Es lädt die zwei Bibliotheken (MinHook von GitHub, Lua von
  lua.org), das Einrichtungsskript prüft, ob github.com erreichbar ist, und es installiert Werkzeuge mit `winget` erst, wenn du *Y* tippst.
- **Testberichte, nur nach deinem Ja.** Eine Preview-Version fragt beim Start des Spiels: *Ja*, *Nein* (dann fragt sie beim nächsten Start wieder) oder *Nicht mehr fragen*. Eine
  fertige Version fragt nie; dort sind sie aus, bis du sie einschaltest. Nach einem Ja geht beim nächsten Start des Spiels ein kurzer Bericht an unseren Server, wenn ein Fehler
  aufgetreten ist, nur in den ersten 7 Tagen nach einem Release.
  - **Was darin steht:** nur feste Codes: Art und Stelle des Fehlers, die letzten 30 Schritte davor, die Lage in Stufen (im Auto, Mission, Wetter), Versionen und welche unserer Mods an waren.
  - **Was wir nicht bekommen:** Logs, Namen, Eingetipptes, Ordnerpfade, Orte auf der Karte, die Hardware deines PCs, eine Kennung. Der Server sieht beim Empfang zwangsläufig deine IP-Adresse; wir speichern sie nicht.
  - **Wo und wie lange:** bei Cloudflare, möglicherweise außerhalb der EU. Der Server zählt nur zusammen und behält wenige Beispiele je Fehler; alles wird 180 Tage nach dem Release gelöscht.
  - **Du entscheidest:** abschalten, oder Wort für Wort lesen, was gesendet würde und was gesendet wurde: *OPTIONEN › System › Testberichte*. Alles dazu: [Datenschutzhinweis](PRIVACY.de.md).
- **Keine persönlichen Daten mit Absicht.** VINCØ liest den Speicher des Spiels, seine eigenen Dateien im Mod-Ordner und für 3D-Bilder die Modelle in deiner Kopie
  des Spiels; deine Dokumente, Konten und andere Programme liest es nicht. **Eine Ausnahme schaltest nur du ein**, das eigene Radio (anfangs aus): Es liest die Musikdateien in dem Ordner, den du ihm gibst,
  oder fragt Windows, was dein Player gerade spielt, und stellt dessen Lautstärke. Nichts davon wird gesendet; im Log steht nur der Name einer Datei, die sich nicht abspielen lässt ([radio.md](radio.md)). Logs halten Ereignisse von Spiel und Menü fest und den Pfad deines Mod-Ordners. In diesem Pfad
  steht `<user>` an der Stelle deines Windows-Namens; die übrigen Ordnernamen bleiben, und Lua-Mods von anderen schreiben, was sie wollen. **Sieh ein Log
  also durch, bevor du es anhängst**, denn Meldungen sind öffentlich. *Für Fehlerbericht kopieren* nennt nur Versionen, den Build des Spiels, den Dateinamen des Layers,
  wie viele Funktionen des Spiels und Hooks das Menü nutzen konnte, mit den Namen der übrigen, und die Dateinamen des Logs und des letzten Absturzberichts.
- **Alles andere bleibt auf deinem PC.** Auch die Logs. Einstellungen, Fundlisten und die Kopien deiner Spielstände, die das Menü vor Änderungen an Geld oder Garagen anlegt
  (`save-copies` in VINCØs eigenem Ordner, die neuesten zehn), werden nur lokal geschrieben und nie verschickt, ob mit oder ohne Testberichte. In die Zwischenablage wird nur
  geschrieben, wenn du auf eine Zeile klickst, die das sagt, etwa *Kopieren* oder *Testbericht schreiben*.
- **Plugins und Lua-Mods.** Lua-Mods laufen abgeschottet: kein `io`, `os.execute`, `package`, `require` oder `debug`, Dateien nur im eigenen Ordner,
  dazu Grenzen für Rechenzeit und Speicher. `.asi`-Plugins sind echter Programmcode mit vollem Zugriff: Installiere nur Plugins, denen du vertraust.

## Logs und Fehlersuche

Jeder Spielstart schreibt neue Logs nach `mods\VINCO\logs`. Schau zuerst in das neueste `VINCOHook_<Datum>_<Zeit>.log` und hänge es an ein
[Issue](https://github.com/BattleOnTheRock/VINCO/issues). *OPTIONEN › Über › Für Fehlerbericht kopieren* legt die Versionen in die
Zwischenablage.

| Problem | Versuch das |
|---|---|
| Das Menü geht nicht auf | `VINCOHook.dll` muss im Mod-Ordner liegen und der Ordner `VINCO` daneben, und das Spiel muss Build 1794606036 sein |
| Eine Zeile tut nichts | sieh dir ihren Stand an; viele [Lab]-Zeilen sind ungetestet. Im Log steht, was das Spiel geantwortet hat |
| Eine Mod tut nichts | *MODS › Bibliothek › Probleme* nennt sie |
| Ein Fenster sagt, dass die alte Version zuerst geladen wurde | das Spiel noch einmal starten; dieser Start war nur zum Aufräumen |
| Ärger nach einer Aktualisierung | `install-vinco.ps1` mit `-Rollback` |

Mehr davon und häufige Fragen: **[TROUBLESHOOTING.de.md](TROUBLESHOOTING.de.md)**

## Wie VINCØ entstanden ist

VINCØ hat als Menü auf ViceHook von Ethan Aldrich angefangen (0.3er-Linie). ViceHook klinkte sich in die Skriptmaschine des Spiels ein, rief dessen Funktionen auf, lud
Plugins und zeichnete über das Spielbild. Das Menü, die Werkstätten, die Studios, die Widgets und die Mods wurden darauf gebaut. Für 1.0.0 wurde jeder
Teil, der aus einem anderen Projekt kam, neu geschrieben. Namen und Argumente der Spielfunktionen stammen aus der NativeDB von ScriptHook VI, und jede
Methode wurde zuerst mit öffentlicher Forschung verglichen. Der Code entstand mit Hilfe einer KI (Claude Code). Die ganze Geschichte:
[CREDITS.md](../CREDITS.md#how-vincø-came-about)

### Bild- und Namensbibliothek

**Die Bibliotheken sind von Anfang an gefüllt**: 303 Fahrzeuge, 958 Personen, 177 Tiere und 1.796 Objekte, die im Spiel gesehen wurden, mit ihren
Spawn-Schlüsseln ([`VINCO_BaseCatalog.tsv`](../VINCO_BaseCatalog.tsv)). Niemand muss erst scannen. Was du selbst findest, bleibt in einer eigenen Datei.

Die Bibliotheken zeigen Namen und Bilder aus einer fertigen Sammlung, die mit diesem Projekt kommt (etwa 300 MB). Ihre Dateien und wie man sie neu
erzeugt: [BUILDING.md](BUILDING.md#files-of-the-library). Die Bilder gehören ihren Urhebern und fallen nicht unter unsere Lizenz: [NOTICE.md](../NOTICE.md)

## Quellen, Lizenzen und Prüfsummen

VINCØ steht auf Arbeit, die andere veröffentlicht haben. **Was von anderen enthalten ist, mit Lizenz, Version und Prüfsumme, steht in
[NOTICE.md](../NOTICE.md)**. Wer VINCØ inspiriert hat und was wir von wem gelernt haben, steht in **[CREDITS.md](../CREDITS.md)**.

| | |
|---|---|
| **Vorbilder** | [ViceHook](https://github.com/0x000NULL/vicehook) – Ethan Aldrich, [Kerosene](https://github.com/ACDevkit/Kerosene) – ACDevkit, [VISE](https://github.com/letilav0/VISE) – letilav0, Riptide – Dev-gu, Cookie Trainer – sn7d, [MangoMenu](https://github.com/Lorkydey/MangoMenu) – Lorkydey, DeepPockets – tv7, gta6master – oakboat, gta6-mod-sdk – KillianG, LeonidaX – a0yark, VI-FirstPerson – erfet, gta6-fov-wheel – ChuangHoward902, [Leonida Map Tracker](https://github.com/dimouch-design/Leonida-Map-Tracker) und [alle anderen in der vollen Liste](../CREDITS.md#inspired-by) |
| **Fakten gelernt von** | VODKA – skuza, ScriptHook VI – modpapi, worldsmith – worldsmithh, save-garage – NotHGM, [vi-natives](https://github.com/ragetools/vi-natives) – ragetools |
| **Enthaltene Bibliotheken** | [MinHook](https://github.com/TsudaKageyu/minhook) – Tsuda Kageyu (BSD 2-Clause), [Lua](https://www.lua.org) – PUC-Rio (MIT), [miniz](https://github.com/richgel999/miniz) – Rich Geldreich und andere (MIT) |
| **Namen und Listen** | ScriptHook VI NativeDB – modpapi (CC BY 4.0), [gta6-hash-database](https://github.com/NotHGM/gta6-hash-database) – NotHGM (MIT), Listen von Kerosene – ACDevkit (MIT), [vi-data](https://github.com/ragetools/vi-data) – ragetools, SixStarMods-Wiki |
| **Karte und Orte** | *GTA VI Landmarks Data* – gtadb.org und *Open GTA 6 Map* – fbritoferreira (beide CC BY 4.0), [street-names](https://github.com/DarthPotato/street-names) – DarthPotato (MIT), die Startpunkte der Missionen und die Farben der Markierungen – Ethan Aldrich (MIT) |
| **Bilder** | six.mics.dev, gta6.house, [gta6.gg](https://gta6.gg/models/) mit [LeonidaPedia](https://leonidapedia.wiki/), VicePreviews – afkarxyz, viced.gg (WAN Interactive Network), gtafits.com (Akrew) |

## Selbst bauen und testen

`SETUP-AND-BUILD.bat` prüft den PC, baut, testet und legt die fertigen Dateien nach `mods\`. Von Hand brauchst du Visual Studio 2022 oder neuer mit
C++, CMake 3.21+, Git und Python 3:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/build-windows.ps1
```

Tests, Galerie, Zip-Datei, Bauen ohne Netz und das SDK für Plugin-Autoren: **[BUILDING.md](BUILDING.md)**. Jede Änderung wird von GitHub Actions gebaut und getestet, und
eine Version muss vorher `tools/release_gate.py` bestehen.

## Partner

**[LibertyCity](https://libertycity.net/)** – eine große Seite für GTA-Mods und Dateien. Unsere Mods werden auch dort angeboten, von uns selbst: **[unser offizielles Profil, Jannes233](https://libertycity.net/user/Jannes233/)**.

LibertyCity prüft jeden Upload zuerst, eine Version kann dort also etwas später erscheinen als hier.

## Besonderer Dank

- **An cyberleak** – ohne dich gäbe es das alles nicht. Danke, dass du die Tür geöffnet hast.
- **An alle, die auf GitHub etwas beigetragen haben** – die Reverse Engineers, die Sucher nach Spielfunktionen, die Werkzeugbauer, die Tester und
  alle, die Forschung, Dumps, Skripte und Korrekturen offen geteilt haben. Jede Menüzeile in VINCØ steht auf Arbeit, die ihr kostenlos
  veröffentlicht habt.
- **An alle Tastaturpiraten da draußen** – an alle, die geholfen, getestet und Fehler gemeldet haben und weitergegraben haben, wenn etwas kaputtging.
- **Keine Bezahlschranken, keine Türsteher, nichts Exklusives** – nur Leute, die teilen, was sie wissen.

## Forks und Weitergabe

Forks sind willkommen, solange niemand dafür bezahlen muss. Bitte lass die Lizenz mit ihrer Zeile „Required Notice:“ ([LICENSE.md](../LICENSE.md)) und
[NOTICE.md](../NOTICE.md) bei deiner Kopie, gib ihr einen eigenen Namen, sag, dass sie auf VINCØ beruht, und nimm Fehlerberichte zu deiner Version in
deinem eigenen Projekt an, nicht hier. Code für dieses
Projekt beginnt mit einem [Issue](https://github.com/BattleOnTheRock/VINCO/issues) ([CONTRIBUTING.md](../CONTRIBUTING.md)).

## Sicherheitslücken

Sicherheitsprobleme bitte vertraulich melden, nie als öffentliches Issue: siehe [SECURITY.md](../SECURITY.md).

## Lizenz: frei nutzbar, aber nicht zum Verkaufen

**Ab Version 1.0.0 hat VINCØ eine eigene Lizenz: die [PolyForm Noncommercial License 1.0.0](../LICENSE.md).**

**Warum?** In dem Projekt steckt viel private Zeit. Der Entwickler macht das gern, stellt es kostenlos zur Verfügung und freut sich, wenn andere
es nutzen, aber nicht dafür, dass andere es verkaufen und damit Geld verdienen. Inzwischen enthält VINCØ auch Inhalte, die sonst bisher
niemand anbietet und an denen größere RP-Anbieter Interesse haben könnten.

| | |
|---|---|
| ✅ Kostenlos erlaubt | spielen, lesen, ändern, forken, weitergeben, Teile in kostenlosen Projekten nutzen, eigene Mods bauen, in Videos und Streams zeigen |
| 🚫 Nur mit Erlaubnis | jede kommerzielle Nutzung, ob ganz oder nur in Teilen: Verkauf, Bezahlschranken, Server, die etwas verkaufen, bezahlte Dienste, kommerzielle Produkte |

- [Die Lizenz in einfachen Worten](../LICENSE-EXPLAINED.md) (Englisch) nennt Beispiele und sagt, wie man eine kommerzielle Lizenz anfragt.
- Mods haben dieselbe Lizenz wie das Menü: die eingebauten und jede Mod, die unseren Code, unsere Beispiele oder Teile des SDK enthält. Eigene Mods darfst du schreiben und kostenlos weitergeben; verkaufen darfst du sie nur mit Erlaubnis.
- Der Quellcode bleibt hier für alle offen. Weil die kommerzielle Nutzung ausgeschlossen ist, heißt das „source-available“ und nicht „Open Source“.
- Die Versionen 0.3.4 bis 0.10.0 bleiben unter der MIT-Lizenz, mit der sie erschienen sind. Alles Neue in 1.0.0 steht unter der neuen Lizenz. Bibliotheken und offene Daten behalten ihre eigene: [NOTICE.md](../NOTICE.md).

## Lizenz und Rechtliches

- **Was an VINCØ eigene Arbeit ist, steht unter der [PolyForm Noncommercial License 1.0.0](../LICENSE.md)** (siehe
  [oben](#lizenz-frei-nutzbar-aber-nicht-zum-verkaufen)). Name und Logo bleiben vorbehalten. Teile von anderen, darunter die Bildbibliotheken, behalten ihre
  eigenen Lizenzen ([NOTICE.md](../NOTICE.md)).
- **Alle Rechte am Spiel liegen bei Rockstar Games und Take-Two Interactive**: Grand Theft Auto, GTA VI, Vice City, Leonida und aller Programmcode, alle
  Daten, Modelle, Namen, Bilder und Marken des Spiels.
- **Wenn du für VINCØ bezahlt hast, wurdest du getäuscht.** Es wird verschenkt: Melde den Verkäufer. Ein Verkauf ohne Erlaubnis verstößt gegen die
  Lizenz. Inhalte, Namen und Bilder des Spiels ohne Zustimmung ihrer Rechteinhaber zu verkaufen, kann außerdem eine Urheberrechtsverletzung sein
  (Deutschland: §§ 97, 106, 108a UrhG; EU: Richtlinie 2004/48/EG). Einzelheiten: [LEGAL.md](LEGAL.md).
- Bereitgestellt, wie es ist, ohne jede Gewährleistung. Das Verändern des Spiels kann Spielstände beschädigen oder gegen die Nutzungsbedingungen des Spiels
  verstoßen. Dieser Hinweis ist keine Rechtsberatung. Maßgeblich ist die [englische Fassung](../README.md#licence-and-legal).
