<div align="center">

<a href="README.md"><img src="docs/images/flag-en.svg" width="30" height="20" alt=""> <b>English</b></a>
&nbsp;&nbsp;·&nbsp;&nbsp;
<a href="docs/README.de.md"><img src="docs/images/flag-de.svg" width="30" height="20" alt=""> Deutsch</a>
&nbsp;&nbsp;·&nbsp;&nbsp;
<a href="docs/README.es.md"><img src="docs/images/flag-es.svg" width="30" height="20" alt=""> Español</a>

![VINCØ – mod menu and mod loader](assets/brand/vinco_banner.webp)

# VINCØ
### Mod menu, mod loader and Lua platform for GTA VI

![Game build](https://img.shields.io/badge/GTA%20VI-1.0.2.1%20(Xbox%20Scarlett)-8a2be2)
![Layer](https://img.shields.io/badge/developed%20on-VODKA-2ea44f)
![Linux](https://img.shields.io/badge/Linux-Wine%20%2F%20Proton-2ea44f)
![Languages](https://img.shields.io/badge/languages-EN%20%C2%B7%20DE%20%C2%B7%20ES-orange)
![Licence](https://img.shields.io/badge/licence-PolyForm%20Noncommercial-blue)
![Price](https://img.shields.io/badge/price-free%2C%20not%20for%20sale-red)
![Mode](https://img.shields.io/badge/single--player-only-lightgrey)

<a href="docs/DOWNLOAD.md"><img alt="Newest version: 1.1, partly stable" height="40" src="https://img.shields.io/badge/newest%20version-1.1-brightgreen?style=for-the-badge"></a>
&nbsp;
<a href="docs/releases/1.1.0.md#older-versions-are-outdated"><img alt="Older versions: outdated" height="40" src="https://img.shields.io/badge/older%20versions-outdated-red?style=for-the-badge"></a>

**[Install](#quick-start) · [What is new](docs/releases/1.1.0.md) · [Gallery](#gallery) · [Mods](docs/MODS.md) · [Roadmap](ROADMAP.md) · [Wiki](https://github.com/BattleOnTheRock/VINCO/wiki) · [Report a bug](https://github.com/BattleOnTheRock/VINCO/issues) · [Partners](#partners)**

</div>

> [!IMPORTANT]
> **Free to use, not for sale.** By downloading or using VINCØ you accept the [licence](LICENSE.md): no commercial use, neither of all of it nor of
> parts. This includes servers that sell anything. If you do not agree, please do not download or use it. [In plain words](LICENSE-EXPLAINED.md)

**VINCØ** is a free mod for the story mode of GTA VI on PC. It is a menu with 641 rows (plus the catalogues), a loader for
Lua mods and plugins, and a platform on which others can build mods of their own. It began as a menu on the open-source
[ViceHook](https://github.com/0x000NULL/vicehook) by Ethan Aldrich. Since 1.0.0 the hook, the loader and the menu are VINCØ's own.

> [!WARNING]
> **This is VINCØ 1.1: the newest version and the one to use. It is partly stable.** The base has been through our tests in the game. Some of what is new is untested, and some tests are still open. Many parts are a first stage and
> have had little real play time. Much of it has only run in an automatic test in the game so far.
> Expect bugs and **back up your saves**. The texts in the menu and in the [release list](docs/releases/1.1.0.md) say what is untested.
>
> | Version | State |
> |---|---|
> | [**1.1**](docs/DOWNLOAD.md) (version number 1.1.0) | the newest version. **Please use this one** |
> | every version before it, 0.3.4 to 1.0.0 | **outdated and superseded.** No more fixes. We clearly advise against using them any longer |
>
> Crashes and faults found in older versions are mended only in 1.1. If you have an older version, please
> [replace it](docs/INSTALL.md#update). Your settings are taken over.
>
> **This page is about 1.1.** For the versions before 1.0.0 the [old main page](https://github.com/BattleOnTheRock/VINCO/blob/v0.10.0/README.md) applies.

<!-- stage:start -->
> [!IMPORTANT]
> **Many mods are not finished. They are a first stage.** The switch, the settings and the panels are there, but not every function
> behind them is connected yet. Read the mods as a base that grows, not as finished features.
>
> **Example, talking to people:** people answer and react to what you say. But only those who told you their name remember you for long, and new sentences
> are only text: the voice has just a few short lines for them.
>
> The [mod catalogue](docs/MODS.md) marks every mod:
>
> | Mark | Meaning |
> |---|---|
> | 🟢 **Connected** | Its functions are linked to the game and to each other. That does not mean it has been tested for long |
> | 🟡 **Partly connected** | It can be used, but named functions are missing or do nothing yet |
> | 🔴 **Groundwork** | The base is there, the game logic behind it still has to be built |
<!-- stage:end -->

> [!IMPORTANT]
> **Single-player only. Use at your own risk.** VINCØ is a non-commercial fan project. It is not affiliated with or endorsed by
> Rockstar Games or Take-Two Interactive and contains no game code or game files. It is free: **please never pay for it**
> ([the licence](#licence-free-to-use-not-for-sale), [rights and warranty](#licence-and-legal)).

## Contents

| Start | Look | Know | Help |
|---|---|---|---|
| [What VINCØ is](#what-vincø-is) | [New in 1.1](#new-in-11) | [Labs and risky rows](#labs-and-risky-rows) | [Logs and troubleshooting](#logs-and-troubleshooting) |
| [Compatibility](#compatibility) | [Gallery](#gallery) | [Known issues](#known-issues-and-work-in-progress) | [Building](#building-by-hand-and-tests) |
| [Quick start](#quick-start) | [At a glance](#at-a-glance) | [Roadmap and wiki](#roadmap-and-wiki) | [Sources and credits](#sources-licences-and-checksums) |
| [Controls](#controls) | [Widgets](#widgets) and [mods](#mods) | [Privacy and safety](#privacy-and-safety) | [Licence](#licence-free-to-use-not-for-sale) and [legal](#licence-and-legal) |

## What VINCØ is

VINCØ began as a mod menu. By now it is all three, and the direction is clear: **a platform for mods in story mode, with a
menu to run it.**

| Part | What it does for you |
|---|---|
| **Menu** | Change the game from one place: yourself, weapons, vehicles, travel, people, the world. Ten groups, a search, mouse or keyboard, English, German and Spanish |
| **Mod loader** | Loads Lua mods, and `.asi` plugins made for VINCØ. Mods made for other loaders are recognised, and some can run ([which](docs/COMPATIBILITY.md), in testing). The *mod library* is a mod manager: every mod as a list or as cards, with its picture, switch, settings, keys, guide and errors, what it needs and who needs it. Mods can be reloaded without a restart of the game |
| **Platform** | A [documented Lua API](docs/lua-api.md): pages in the menu, widgets, map markers, notifications, conversations, apps on the phone. With examples, permissions and automatic tests |

**What we work towards**

1. **It works.** What the menu says must be true in the game. A row counts as confirmed only after somebody has seen it work.
2. **It is safe to try.** New things are off at first, a mod gives everything back when it goes off, risky rows ask, and you can
   go back one version.
3. **It is open to others.** Whoever writes a mod gets the same tools as the mods that come with VINCØ.
4. **It stays honest.** Untested is called untested, and every source is named.

**What it will not be:** an online mod, a cheat against other players, or something you have to pay for.

**Bugs, questions and wishes** belong in [this repository's issues](https://github.com/BattleOnTheRock/VINCO/issues). The people whose projects
inspired VINCØ are thanked in [CREDITS.md](CREDITS.md).

## New in 1.1

Everyday life and the law, and a picture of your keyboard. **The complete list of everything new and fixed since 1.0.0 is in
[docs/releases/1.1.0.md](docs/releases/1.1.0.md).** Some of it:

- **A new look for the whole menu**, the same as in the mod manager; the old looks can still be chosen.
- **A new phone**: fifteen apps with tabs, from papers and money to cars and work.
- **The law as one course of events**: record, gun permits, court, prison and the way back.
- **Work and money**: steady jobs, five careers, an account book for all mods.
- **Your cars, boats and planes stay** where you left them, and your mods follow your saves.
- **Your keys on a picture** at the first start, smooth driving with the keyboard, snow `[Lab]`, camera rides for clips.
- **Police work on both sides of the badge**, finer injuries, first aid and an ambulance that takes you all the way.
- **Real places of the game**: counters where you are served, over 800 rooms to walk into, a hospital, a police station and a cell block.
- **A mod manager**, your saves backed up before anything changes, and a start from the beginning.
- **One look** for windows, talks, hints and the phone, and you see the game through it.

<table>
<tr><td align="center" valign="top" width="33%"><a href="docs/images/1.1/mod-manager.webp"><img src="docs/images/1.1/mod-manager.webp" alt="A mod manager"></a><br><sub>A mod manager</sub></td><td align="center" valign="top" width="33%"><a href="docs/images/1.1/menu.webp"><img src="docs/images/1.1/menu.webp" alt="The menu in its new look"></a><br><sub>The menu in its new look</sub></td><td align="center" valign="top" width="33%"><a href="docs/images/1.1/phone.webp"><img src="docs/images/1.1/phone.webp" alt="Emergency calls on the phone"></a><br><sub>Emergency calls on the phone</sub></td></tr>
<tr><td align="center" valign="top" width="33%"><a href="docs/images/1.1/inventory.webp"><img src="docs/images/1.1/inventory.webp" alt="The inventory"></a><br><sub>The inventory</sub></td><td align="center" valign="top" width="33%"><a href="docs/images/1.1/drive.webp"><img src="docs/images/1.1/drive.webp" alt="Mirror, speed and needs"></a><br><sub>Mirror, speed and needs</sub></td><td align="center" valign="top" width="33%"><a href="docs/images/1.1/snow.webp"><img src="docs/images/1.1/snow.webp" alt="Snow in Leonida [Lab]"></a><br><sub>Snow in Leonida [Lab]</sub></td></tr>
<tr><td align="center" valign="top" width="33%"><a href="docs/images/1.1/arrest.webp"><img src="docs/images/1.1/arrest.webp" alt="Your own arrest"></a><br><sub>Your own arrest</sub></td><td align="center" valign="top" width="33%"><a href="docs/images/1.1/medics.webp"><img src="docs/images/1.1/medics.webp" alt="The medics come to you"></a><br><sub>The medics come to you</sub></td><td align="center" valign="top" width="33%"><a href="docs/images/1.1/hospital.webp"><img src="docs/images/1.1/hospital.webp" alt="Into St. Vitus by its own doors"></a><br><sub>Into St. Vitus by its own doors</sub></td></tr>
<tr><td align="center" valign="top" width="33%"><a href="docs/images/1.1/talk.webp"><img src="docs/images/1.1/talk.webp" alt="People talk to you"></a><br><sub>People talk to you</sub></td><td align="center" valign="top" width="33%"><a href="docs/images/1.1/court.webp"><img src="docs/images/1.1/court.webp" alt="A court room"></a><br><sub>A court room</sub></td><td align="center" valign="top" width="33%"><a href="docs/images/1.1/flat.webp"><img src="docs/images/1.1/flat.webp" alt="A flat of your own"></a><br><sub>A flat of your own</sub></td></tr>
</table>

<sub>Taken in the game on 31 December 2026, on one PC. The game runs in German there, so names from the game are German.</sub>

## New in 1.0 Preview Alpha

The step from a menu to a platform. **The complete list of everything new and fixed since 0.9.0 is in
[docs/releases/1.0.0.md](docs/releases/1.0.0.md).** The largest pieces:

<!-- topics:start -->
<table>
<tr><td align="center" valign="top" width="50%"><a href="#prison"><img src="docs/images/1.0/prison-yard.webp" alt="Prison"></a><br><b>Prison</b><br><sub>Serve a short sentence after an arrest</sub></td><td align="center" valign="top" width="50%"><a href="#a-world-map-with-names"><img src="docs/images/1.0/map-vice-city-wide.webp" alt="A world map with names"></a><br><b>A world map with names</b><br><sub>726 names on the map, 2,384 real places</sub></td></tr>
<tr><td align="center" valign="top" width="50%"><a href="docs/releases/1.0.0.md#better-life"><img src="docs/gallery-1.0/thumb-game-10-talk.webp" alt="Better Life"></a><br><b>Better Life</b><br><sub>49 mods for a more real game, each with its own switch</sub></td><td align="center" valign="top" width="50%"><a href="docs/releases/1.0.0.md#police-that-watch"><img src="docs/images/1.0/police-uniform.webp" alt="Police that watch"></a><br><b>Police that watch</b><br><sub>Officers notice who you are and what you do</sub></td></tr>
<tr><td align="center" valign="top" width="50%"><a href="docs/releases/1.0.0.md#seventeen-apps-on-the-phone"><img src="docs/gallery-1.0/thumb-phone-01-apps.webp" alt="Twelve of the apps on the phone"></a><br><b>Seventeen apps on the phone</b><br><sub>Bank, shares, mail, taxi, cars and more</sub></td><td align="center" valign="top" width="50%"><a href="docs/releases/1.0.0.md#five-studios"><img src="docs/gallery-1.0/thumb-game-01-vehicle-front.webp" alt="Five studios"></a><br><b>Five studios</b><br><sub>Vehicle, weapon, character, wardrobe, inspector</sub></td></tr>
<tr><td align="center" valign="top" width="50%"><a href="docs/releases/1.0.0.md#on-the-road"><img src="docs/gallery-1.0/thumb-game-08-widgets-driving.webp" alt="On the road"></a><br><b>On the road</b><br><sub>Speedometer, navigation, reversing camera</sub></td><td align="center" valign="top" width="50%"><a href="docs/releases/1.0.0.md#a-mod-library"><img src="docs/gallery-1.0/thumb-mod-01-library.webp" alt="A mod library"></a><br><b>A mod library</b><br><sub>Every mod in one list, for other people's mods too</sub></td></tr>
</table>
<!-- topics:end -->

**Two faults are fixed that cost many a session:** the game could end about half a minute after one of its functions had failed,
and the menu took the game's directions for degrees although they are radians, so that cameras, arrows and spawned cars pointed
the wrong way.

<!-- own-topics:start -->
### Prison

<a href="docs/images/1.0/prison-yard.webp"><img src="docs/images/1.0/prison-yard.webp" alt="Prison" width="100%"></a>

<table>
<tr><td align="center" valign="top" width="50%"><a href="docs/images/1.0/prison-station.webp"><img src="docs/images/1.0/prison-station.webp" alt="The police station of Hamlet"></a><br><sub>The police station of Hamlet</sub></td><td align="center" valign="top" width="50%"><a href="docs/images/1.0/prison-bars.webp"><img src="docs/images/1.0/prison-bars.webp" alt="Behind bars"></a><br><sub>Behind bars</sub></td></tr>
<tr><td align="center" valign="top" width="50%"><a href="docs/images/1.0/prison-dog.webp"><img src="docs/images/1.0/prison-dog.webp" alt="Guard, inmates and dog"></a><br><sub>Guard, inmates and dog</sub></td><td align="center" valign="top" width="50%"><a href="docs/images/1.0/prison-night.webp"><img src="docs/images/1.0/prison-night.webp" alt="The yard at night"></a><br><sub>The yard at night</sub></td></tr>
</table>

An arrest no longer has to end with a fade to black. The new part *Prison* of Better Life asks you whether you want to serve a short sentence in Hamlet, in the places the game itself has.

- **Your choice:** without a yes nothing happens
- **The way:** first the police station, then the prison yard; 1 to 10 minutes, 3 from the start
- **A real day:** roll call, breakfast, work, yard, dinner, lock-up; work and good conduct make it shorter
- **Bail** at any time, but only after a question
- **Die in custody** and you wake up in the infirmary, and the sentence goes on
- ***Try it*** shows everything without an arrest and without bail

<sub>Pictures: the real places in the game, taken while they were measured. The automatic test went through the whole course of an earlier version in December 2026; the day with its hours is newer, and nobody has played a sentence by hand yet.</sub>

### A world map with names

<table>
<tr><td align="center" valign="top" width="50%"><a href="docs/images/1.0/map-leonida-en.webp"><img src="docs/images/1.0/map-leonida-en.webp" alt="The whole state"></a><br><sub>The whole state</sub></td><td align="center" valign="top" width="50%"><a href="docs/images/1.0/map-vice-city.webp"><img src="docs/images/1.0/map-vice-city.webp" alt="Zoomed in on Vice City"></a><br><sub>Zoomed in on Vice City</sub></td></tr>
</table>

The map of the pause menu gets names: the closer you zoom, the more of them.

- **726 names**: towns, districts, counties, waters, islands, motorways and streets
- **Street names follow their street**, road numbers stand on shields
- **A plain text file:** change names, translate them or add a pack of your own while the game runs
- **2,423 real places** in 46 kinds with symbol, name and distance near you, in the part *Map markers*

<sub>Pictures: a preview on a map of our own, drawn from open data (gtadb.org, CC BY 4.0), not from the game's map. On from the start.</sub>
<!-- own-topics:end -->

## Gallery

<!-- gallery:start -->
**Real pictures from the game**

<table>
<tr><td align="center" valign="top" width="50%"><a href="docs/gallery-1.0/game-01-vehicle-front.webp"><img src="docs/gallery-1.0/thumb-game-01-vehicle-front.webp" alt="In game: the vehicle studio"></a><br><b>In game: the vehicle studio</b><br><sub>Your own car on the lift, filmed by the game's camera.</sub></td><td align="center" valign="top" width="50%"><a href="docs/gallery-1.0/game-04-wardrobe.webp"><img src="docs/gallery-1.0/thumb-game-04-wardrobe.webp" alt="In game: the wardrobe"></a><br><b>In game: the wardrobe</b><br><sub>What you wear on the left, the catalogue on the right.</sub></td></tr>
<tr><td align="center" valign="top" width="50%"><a href="docs/gallery-1.0/game-06-spawned-vehicle.webp"><img src="docs/gallery-1.0/thumb-game-06-spawned-vehicle.webp" alt="In game: a service vehicle"></a><br><b>In game: a service vehicle</b><br><sub>The Police Brigade from the garage page, with speedometer, weather and status widgets.</sub></td><td align="center" valign="top" width="50%"><a href="docs/gallery-1.0/game-08-widgets-driving.webp"><img src="docs/gallery-1.0/thumb-game-08-widgets-driving.webp" alt="In game: on the road"></a><br><b>In game: on the road</b><br><sub>The street name at the top. Below: the speedometer with speed limit and cruise control.</sub></td></tr>
<tr><td align="center" valign="top" width="50%"><a href="docs/gallery-1.0/game-10-talk.webp"><img src="docs/gallery-1.0/thumb-game-10-talk.webp" alt="In game: a talk in the street"></a><br><b>In game: a talk in the street</b><br><sub>A stranger asks for food: buy a meal, take their money or say no.</sub></td><td align="center" valign="top" width="50%"><a href="docs/gallery-1.0/game-11-call.webp"><img src="docs/gallery-1.0/thumb-game-11-call.webp" alt="In game: a friend calls"></a><br><b>In game: a friend calls</b><br><sub>Answer with a key or let it pass.</sub></td></tr>
</table>

**Rendered from the menu, without the game**

<table>
<tr><td align="center" valign="top" width="33%"><a href="docs/gallery-1.0/mod-01-library.webp"><img src="docs/gallery-1.0/thumb-mod-01-library.webp" alt="Mod library"></a><br><b>Mod library</b></td><td align="center" valign="top" width="33%"><a href="docs/gallery-1.0/menu-12-vehicle-hangar.webp"><img src="docs/gallery-1.0/thumb-menu-12-vehicle-hangar.webp" alt="Vehicle: hangar"></a><br><b>Vehicle: hangar</b></td><td align="center" valign="top" width="33%"><a href="docs/gallery-1.0/launch-02-profile.webp"><img src="docs/gallery-1.0/thumb-launch-02-profile.webp" alt="Launch screen: your kind of game"></a><br><b>Launch screen: your kind of game</b></td></tr>
<tr><td align="center" valign="top" width="33%"><a href="docs/gallery-1.0/studio-03-weapon-parts.webp"><img src="docs/gallery-1.0/thumb-studio-03-weapon-parts.webp" alt="Weapon studio: parts"></a><br><b>Weapon studio: parts</b></td><td align="center" valign="top" width="33%"><a href="docs/gallery-1.0/studio-07-inspector-people.webp"><img src="docs/gallery-1.0/thumb-studio-07-inspector-people.webp" alt="Inspector: people"></a><br><b>Inspector: people</b></td><td align="center" valign="top" width="33%"><a href="docs/gallery-1.0/phone-01-apps.webp"><img src="docs/gallery-1.0/thumb-phone-01-apps.webp" alt="Phone apps: home, bank, invest"></a><br><b>Phone apps: home, bank, invest</b></td></tr>
</table>

**[All 92 pictures of this version](docs/GALLERY.md)**
<!-- gallery:end -->

### Older galleries

<!-- the galleries of the versions before 1.0.0 stay, closed until somebody clicks -->
<details>
<summary><b>Versions 0.5 to 0.9: the menu page by page</b> – 37 pictures, click to open</summary>

Rendered from the menu of that time, without the game.

<table>
<tr><td align="center" width="33%"><a href="docs/gallery/01-01-home-now.webp"><img src="docs/gallery/01-01-home-now.webp" alt="HOME › Now"></a><br><sub>HOME › Now</sub></td><td align="center" width="33%"><a href="docs/gallery/02-01-me-vitals.webp"><img src="docs/gallery/02-01-me-vitals.webp" alt="ME › Vitals"></a><br><sub>ME › Vitals</sub></td><td align="center" width="33%"><a href="docs/gallery/02-02-me-moves.webp"><img src="docs/gallery/02-02-me-moves.webp" alt="ME › Moves"></a><br><sub>ME › Moves</sub></td></tr>
<tr><td align="center" width="33%"><a href="docs/gallery/02-03-me-wanted.webp"><img src="docs/gallery/02-03-me-wanted.webp" alt="ME › Wanted"></a><br><sub>ME › Wanted</sub></td><td align="center" width="33%"><a href="docs/gallery/02-04-me-look.webp"><img src="docs/gallery/02-04-me-look.webp" alt="ME › Look"></a><br><sub>ME › Look</sub></td><td align="center" width="33%"><a href="docs/gallery/02-05-me-view.webp"><img src="docs/gallery/02-05-me-view.webp" alt="ME › View"></a><br><sub>ME › View</sub></td></tr>
<tr><td align="center" width="33%"><a href="docs/gallery/03-01-inventory-weapons.webp"><img src="docs/gallery/03-01-inventory-weapons.webp" alt="INVENTORY › Weapons"></a><br><sub>INVENTORY › Weapons</sub></td><td align="center" width="33%"><a href="docs/gallery/03-02-inventory-workshop.webp"><img src="docs/gallery/03-02-inventory-workshop.webp" alt="INVENTORY › Workshop"></a><br><sub>INVENTORY › Workshop</sub></td><td align="center" width="33%"><a href="docs/gallery/03-03-inventory-items-money.webp"><img src="docs/gallery/03-03-inventory-items-money.webp" alt="INVENTORY › Items & money"></a><br><sub>INVENTORY › Items & money</sub></td></tr>
<tr><td align="center" width="33%"><a href="docs/gallery/04-01-vehicle-this-vehicle.webp"><img src="docs/gallery/04-01-vehicle-this-vehicle.webp" alt="VEHICLE › This vehicle"></a><br><sub>VEHICLE › This vehicle</sub></td><td align="center" width="33%"><a href="docs/gallery/04-02-vehicle-handling.webp"><img src="docs/gallery/04-02-vehicle-handling.webp" alt="VEHICLE › Handling"></a><br><sub>VEHICLE › Handling</sub></td><td align="center" width="33%"><a href="docs/gallery/04-03-vehicle-garage.webp"><img src="docs/gallery/04-03-vehicle-garage.webp" alt="VEHICLE › Garage"></a><br><sub>VEHICLE › Garage</sub></td></tr>
<tr><td align="center" width="33%"><a href="docs/gallery/04-04-vehicle-hangar.webp"><img src="docs/gallery/04-04-vehicle-hangar.webp" alt="VEHICLE › Hangar"></a><br><sub>VEHICLE › Hangar</sub></td><td align="center" width="33%"><a href="docs/gallery/04-04-vehicle-hangar-workspace.webp"><img src="docs/gallery/04-04-vehicle-hangar-workspace.webp" alt="VEHICLE › Hangar – workspace"></a><br><sub>VEHICLE › Hangar – workspace</sub></td><td align="center" width="33%"><a href="docs/gallery/04-05-vehicle-workshop.webp"><img src="docs/gallery/04-05-vehicle-workshop.webp" alt="VEHICLE › Workshop"></a><br><sub>VEHICLE › Workshop</sub></td></tr>
<tr><td align="center" width="33%"><a href="docs/gallery/05-01-travel-go-to.webp"><img src="docs/gallery/05-01-travel-go-to.webp" alt="TRAVEL › Go to"></a><br><sub>TRAVEL › Go to</sub></td><td align="center" width="33%"><a href="docs/gallery/05-02-travel-places.webp"><img src="docs/gallery/05-02-travel-places.webp" alt="TRAVEL › Places"></a><br><sub>TRAVEL › Places</sub></td><td align="center" width="33%"><a href="docs/gallery/06-01-people-nearby.webp"><img src="docs/gallery/06-01-people-nearby.webp" alt="PEOPLE › Nearby"></a><br><sub>PEOPLE › Nearby</sub></td></tr>
<tr><td align="center" width="33%"><a href="docs/gallery/06-02-people-crowd.webp"><img src="docs/gallery/06-02-people-crowd.webp" alt="PEOPLE › Crowd"></a><br><sub>PEOPLE › Crowd</sub></td><td align="center" width="33%"><a href="docs/gallery/06-03-people-bodyguards.webp"><img src="docs/gallery/06-03-people-bodyguards.webp" alt="PEOPLE › Bodyguards"></a><br><sub>PEOPLE › Bodyguards</sub></td><td align="center" width="33%"><a href="docs/gallery/06-04-people-spawn.webp"><img src="docs/gallery/06-04-people-spawn.webp" alt="PEOPLE › Spawn"></a><br><sub>PEOPLE › Spawn</sub></td></tr>
<tr><td align="center" width="33%"><a href="docs/gallery/06-04-people-spawn-workspace.webp"><img src="docs/gallery/06-04-people-spawn-workspace.webp" alt="PEOPLE › Spawn – workspace"></a><br><sub>PEOPLE › Spawn – workspace</sub></td><td align="center" width="33%"><a href="docs/gallery/07-01-world-time-weather.webp"><img src="docs/gallery/07-01-world-time-weather.webp" alt="WORLD › Time & weather"></a><br><sub>WORLD › Time & weather</sub></td><td align="center" width="33%"><a href="docs/gallery/07-02-world-city.webp"><img src="docs/gallery/07-02-world-city.webp" alt="WORLD › City"></a><br><sub>WORLD › City</sub></td></tr>
<tr><td align="center" width="33%"><a href="docs/gallery/07-03-world-build.webp"><img src="docs/gallery/07-03-world-build.webp" alt="WORLD › Build"></a><br><sub>WORLD › Build</sub></td><td align="center" width="33%"><a href="docs/gallery/07-04-world-story.webp"><img src="docs/gallery/07-04-world-story.webp" alt="WORLD › Story"></a><br><sub>WORLD › Story</sub></td><td align="center" width="33%"><a href="docs/gallery/08-01-mods-built-in.webp"><img src="docs/gallery/08-01-mods-built-in.webp" alt="MODS › Built-in"></a><br><sub>MODS › Built-in</sub></td></tr>
<tr><td align="center" width="33%"><a href="docs/gallery/08-02-mods-lua-scripts.webp"><img src="docs/gallery/08-02-mods-lua-scripts.webp" alt="MODS › Lua scripts"></a><br><sub>MODS › Lua scripts</sub></td><td align="center" width="33%"><a href="docs/gallery/09-01-research-discovery.webp"><img src="docs/gallery/09-01-research-discovery.webp" alt="RESEARCH › Discovery"></a><br><sub>RESEARCH › Discovery</sub></td><td align="center" width="33%"><a href="docs/gallery/09-02-research-libraries.webp"><img src="docs/gallery/09-02-research-libraries.webp" alt="RESEARCH › Libraries"></a><br><sub>RESEARCH › Libraries</sub></td></tr>
<tr><td align="center" width="33%"><a href="docs/gallery/09-03-research-explorer.webp"><img src="docs/gallery/09-03-research-explorer.webp" alt="RESEARCH › Explorer"></a><br><sub>RESEARCH › Explorer</sub></td><td align="center" width="33%"><a href="docs/gallery/09-04-research-signals.webp"><img src="docs/gallery/09-04-research-signals.webp" alt="RESEARCH › Signals"></a><br><sub>RESEARCH › Signals</sub></td><td align="center" width="33%"><a href="docs/gallery/09-05-research-known-gaps.webp"><img src="docs/gallery/09-05-research-known-gaps.webp" alt="RESEARCH › Known gaps"></a><br><sub>RESEARCH › Known gaps</sub></td></tr>
<tr><td align="center" width="33%"><a href="docs/gallery/10-01-settings-menu.webp"><img src="docs/gallery/10-01-settings-menu.webp" alt="SETTINGS › Menu"></a><br><sub>SETTINGS › Menu</sub></td><td align="center" width="33%"><a href="docs/gallery/10-02-settings-labs.webp"><img src="docs/gallery/10-02-settings-labs.webp" alt="SETTINGS › Labs"></a><br><sub>SETTINGS › Labs</sub></td><td align="center" width="33%"><a href="docs/gallery/10-03-settings-system.webp"><img src="docs/gallery/10-03-settings-system.webp" alt="SETTINGS › System"></a><br><sub>SETTINGS › System</sub></td></tr>
<tr><td align="center" width="33%"><a href="docs/gallery/10-04-settings-about.webp"><img src="docs/gallery/10-04-settings-about.webp" alt="SETTINGS › About"></a><br><sub>SETTINGS › About</sub></td></tr>
</table>

</details>

<details>
<summary><b>Version 0.4: the layout before</b> – 51 pictures, click to open</summary>

Rendered from the menu of that time, without the game.

<table>
<tr><td align="center" width="33%"><a href="docs/gallery-0.4/01-01-home-home.webp"><img src="docs/gallery-0.4/01-01-home-home.webp" alt="HOME › Home"></a><br><sub>HOME › Home</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/02-01-player-player-vitals.webp"><img src="docs/gallery-0.4/02-01-player-player-vitals.webp" alt="PLAYER › Player & Vitals"></a><br><sub>PLAYER › Player & Vitals</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/02-02-player-wanted-police.webp"><img src="docs/gallery-0.4/02-02-player-wanted-police.webp" alt="PLAYER › Wanted & Police"></a><br><sub>PLAYER › Wanted & Police</sub></td></tr>
<tr><td align="center" width="33%"><a href="docs/gallery-0.4/02-03-player-cash-banking.webp"><img src="docs/gallery-0.4/02-03-player-cash-banking.webp" alt="PLAYER › Cash & Banking"></a><br><sub>PLAYER › Cash & Banking</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/02-04-player-weapons-loadouts.webp"><img src="docs/gallery-0.4/02-04-player-weapons-loadouts.webp" alt="PLAYER › Weapons & Loadouts"></a><br><sub>PLAYER › Weapons & Loadouts</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/03-01-arsenal-give-weapon.webp"><img src="docs/gallery-0.4/03-01-arsenal-give-weapon.webp" alt="ARSENAL › Give Weapon"></a><br><sub>ARSENAL › Give Weapon</sub></td></tr>
<tr><td align="center" width="33%"><a href="docs/gallery-0.4/03-02-arsenal-weapon-library.webp"><img src="docs/gallery-0.4/03-02-arsenal-weapon-library.webp" alt="ARSENAL › Weapon Library"></a><br><sub>ARSENAL › Weapon Library</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/03-02-arsenal-weapon-library-workspace.webp"><img src="docs/gallery-0.4/03-02-arsenal-weapon-library-workspace.webp" alt="ARSENAL › Weapon Library – workspace"></a><br><sub>ARSENAL › Weapon Library – workspace</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/03-03-arsenal-customize-weapon.webp"><img src="docs/gallery-0.4/03-03-arsenal-customize-weapon.webp" alt="ARSENAL › Customize Weapon"></a><br><sub>ARSENAL › Customize Weapon</sub></td></tr>
<tr><td align="center" width="33%"><a href="docs/gallery-0.4/03-04-arsenal-weapon-workshop.webp"><img src="docs/gallery-0.4/03-04-arsenal-weapon-workshop.webp" alt="ARSENAL › Weapon Workshop"></a><br><sub>ARSENAL › Weapon Workshop</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/03-05-arsenal-give-items.webp"><img src="docs/gallery-0.4/03-05-arsenal-give-items.webp" alt="ARSENAL › Give Items"></a><br><sub>ARSENAL › Give Items</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/04-01-garage-vehicle-condition.webp"><img src="docs/gallery-0.4/04-01-garage-vehicle-condition.webp" alt="GARAGE › Vehicle Condition"></a><br><sub>GARAGE › Vehicle Condition</sub></td></tr>
<tr><td align="center" width="33%"><a href="docs/gallery-0.4/04-02-garage-driving.webp"><img src="docs/gallery-0.4/04-02-garage-driving.webp" alt="GARAGE › Driving"></a><br><sub>GARAGE › Driving</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/04-03-garage-saved-cars.webp"><img src="docs/gallery-0.4/04-03-garage-saved-cars.webp" alt="GARAGE › Saved Cars"></a><br><sub>GARAGE › Saved Cars</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/04-04-garage-vehicle-hangar.webp"><img src="docs/gallery-0.4/04-04-garage-vehicle-hangar.webp" alt="GARAGE › Vehicle Hangar"></a><br><sub>GARAGE › Vehicle Hangar</sub></td></tr>
<tr><td align="center" width="33%"><a href="docs/gallery-0.4/04-04-garage-vehicle-hangar-workspace.webp"><img src="docs/gallery-0.4/04-04-garage-vehicle-hangar-workspace.webp" alt="GARAGE › Vehicle Hangar – workspace"></a><br><sub>GARAGE › Vehicle Hangar – workspace</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/04-05-garage-vehicle-workshop.webp"><img src="docs/gallery-0.4/04-05-garage-vehicle-workshop.webp" alt="GARAGE › Vehicle Workshop"></a><br><sub>GARAGE › Vehicle Workshop</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/05-01-travel-teleport-places.webp"><img src="docs/gallery-0.4/05-01-travel-teleport-places.webp" alt="TRAVEL › Teleport & Places"></a><br><sub>TRAVEL › Teleport & Places</sub></td></tr>
<tr><td align="center" width="33%"><a href="docs/gallery-0.4/05-02-travel-saved-positions.webp"><img src="docs/gallery-0.4/05-02-travel-saved-positions.webp" alt="TRAVEL › Saved Positions"></a><br><sub>TRAVEL › Saved Positions</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/05-03-travel-landmarks.webp"><img src="docs/gallery-0.4/05-03-travel-landmarks.webp" alt="TRAVEL › Landmarks"></a><br><sub>TRAVEL › Landmarks</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/06-01-world-time.webp"><img src="docs/gallery-0.4/06-01-world-time.webp" alt="WORLD › Time"></a><br><sub>WORLD › Time</sub></td></tr>
<tr><td align="center" width="33%"><a href="docs/gallery-0.4/06-02-world-weather.webp"><img src="docs/gallery-0.4/06-02-world-weather.webp" alt="WORLD › Weather"></a><br><sub>WORLD › Weather</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/06-03-world-world-traffic.webp"><img src="docs/gallery-0.4/06-03-world-world-traffic.webp" alt="WORLD › World & Traffic"></a><br><sub>WORLD › World & Traffic</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/06-04-world-story.webp"><img src="docs/gallery-0.4/06-04-world-story.webp" alt="WORLD › Story"></a><br><sub>WORLD › Story</sub></td></tr>
<tr><td align="center" width="33%"><a href="docs/gallery-0.4/07-01-people-people-nearby.webp"><img src="docs/gallery-0.4/07-01-people-people-nearby.webp" alt="PEOPLE › People Nearby"></a><br><sub>PEOPLE › People Nearby</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/07-02-people-bodyguards.webp"><img src="docs/gallery-0.4/07-02-people-bodyguards.webp" alt="PEOPLE › Bodyguards"></a><br><sub>PEOPLE › Bodyguards</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/07-03-people-clothing-library.webp"><img src="docs/gallery-0.4/07-03-people-clothing-library.webp" alt="PEOPLE › Clothing Library"></a><br><sub>PEOPLE › Clothing Library</sub></td></tr>
<tr><td align="center" width="33%"><a href="docs/gallery-0.4/07-03-people-clothing-library-workspace.webp"><img src="docs/gallery-0.4/07-03-people-clothing-library-workspace.webp" alt="PEOPLE › Clothing Library – workspace"></a><br><sub>PEOPLE › Clothing Library – workspace</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/08-01-discovery-npcs.webp"><img src="docs/gallery-0.4/08-01-discovery-npcs.webp" alt="DISCOVERY › NPCs"></a><br><sub>DISCOVERY › NPCs</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/08-01-discovery-npcs-workspace.webp"><img src="docs/gallery-0.4/08-01-discovery-npcs-workspace.webp" alt="DISCOVERY › NPCs – workspace"></a><br><sub>DISCOVERY › NPCs – workspace</sub></td></tr>
<tr><td align="center" width="33%"><a href="docs/gallery-0.4/08-02-discovery-animals.webp"><img src="docs/gallery-0.4/08-02-discovery-animals.webp" alt="DISCOVERY › Animals"></a><br><sub>DISCOVERY › Animals</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/08-02-discovery-animals-workspace.webp"><img src="docs/gallery-0.4/08-02-discovery-animals-workspace.webp" alt="DISCOVERY › Animals – workspace"></a><br><sub>DISCOVERY › Animals – workspace</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/08-03-discovery-props.webp"><img src="docs/gallery-0.4/08-03-discovery-props.webp" alt="DISCOVERY › Props"></a><br><sub>DISCOVERY › Props</sub></td></tr>
<tr><td align="center" width="33%"><a href="docs/gallery-0.4/08-03-discovery-props-workspace.webp"><img src="docs/gallery-0.4/08-03-discovery-props-workspace.webp" alt="DISCOVERY › Props – workspace"></a><br><sub>DISCOVERY › Props – workspace</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/08-04-discovery-prop-editor.webp"><img src="docs/gallery-0.4/08-04-discovery-prop-editor.webp" alt="DISCOVERY › Prop Editor"></a><br><sub>DISCOVERY › Prop Editor</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/08-05-discovery-candidates.webp"><img src="docs/gallery-0.4/08-05-discovery-candidates.webp" alt="DISCOVERY › Candidates"></a><br><sub>DISCOVERY › Candidates</sub></td></tr>
<tr><td align="center" width="33%"><a href="docs/gallery-0.4/08-05-discovery-candidates-workspace.webp"><img src="docs/gallery-0.4/08-05-discovery-candidates-workspace.webp" alt="DISCOVERY › Candidates – workspace"></a><br><sub>DISCOVERY › Candidates – workspace</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/09-01-tools-explorer.webp"><img src="docs/gallery-0.4/09-01-tools-explorer.webp" alt="TOOLS › Explorer"></a><br><sub>TOOLS › Explorer</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/09-02-tools-signal-recorder.webp"><img src="docs/gallery-0.4/09-02-tools-signal-recorder.webp" alt="TOOLS › Signal Recorder"></a><br><sub>TOOLS › Signal Recorder</sub></td></tr>
<tr><td align="center" width="33%"><a href="docs/gallery-0.4/09-02-tools-signal-recorder-workspace.webp"><img src="docs/gallery-0.4/09-02-tools-signal-recorder-workspace.webp" alt="TOOLS › Signal Recorder – workspace"></a><br><sub>TOOLS › Signal Recorder – workspace</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/09-03-tools-logger.webp"><img src="docs/gallery-0.4/09-03-tools-logger.webp" alt="TOOLS › Logger"></a><br><sub>TOOLS › Logger</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/09-03-tools-logger-workspace.webp"><img src="docs/gallery-0.4/09-03-tools-logger-workspace.webp" alt="TOOLS › Logger – workspace"></a><br><sub>TOOLS › Logger – workspace</sub></td></tr>
<tr><td align="center" width="33%"><a href="docs/gallery-0.4/09-04-tools-lua-mods.webp"><img src="docs/gallery-0.4/09-04-tools-lua-mods.webp" alt="TOOLS › Lua Mods"></a><br><sub>TOOLS › Lua Mods</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/09-05-tools-mod-page.webp"><img src="docs/gallery-0.4/09-05-tools-mod-page.webp" alt="TOOLS › Mod Page"></a><br><sub>TOOLS › Mod Page</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/10-01-system-display.webp"><img src="docs/gallery-0.4/10-01-system-display.webp" alt="SYSTEM › Display"></a><br><sub>SYSTEM › Display</sub></td></tr>
<tr><td align="center" width="33%"><a href="docs/gallery-0.4/10-02-system-settings.webp"><img src="docs/gallery-0.4/10-02-system-settings.webp" alt="SYSTEM › Settings"></a><br><sub>SYSTEM › Settings</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/10-03-system-menu-keys.webp"><img src="docs/gallery-0.4/10-03-system-menu-keys.webp" alt="SYSTEM › Menu Keys"></a><br><sub>SYSTEM › Menu Keys</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/10-04-system-labs.webp"><img src="docs/gallery-0.4/10-04-system-labs.webp" alt="SYSTEM › Labs"></a><br><sub>SYSTEM › Labs</sub></td></tr>
<tr><td align="center" width="33%"><a href="docs/gallery-0.4/10-05-system-about.webp"><img src="docs/gallery-0.4/10-05-system-about.webp" alt="SYSTEM › About"></a><br><sub>SYSTEM › About</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/11-01-credits-credits-legal.webp"><img src="docs/gallery-0.4/11-01-credits-credits-legal.webp" alt="CREDITS › Credits & Legal"></a><br><sub>CREDITS › Credits & Legal</sub></td><td align="center" width="33%"><a href="docs/gallery-0.4/11-02-credits-special-thanks.webp"><img src="docs/gallery-0.4/11-02-credits-special-thanks.webp" alt="CREDITS › Special Thanks"></a><br><sub>CREDITS › Special Thanks</sub></td></tr>
</table>

</details>

## At a glance

| Group | What is in it |
|---|---|
| **Home** | what is switched on now, your pinned rows (Num + pins a row) and the rows you used last; the session stats |
| **Me** | god mode and vitals, zero damage, no ragdoll, regeneration, training values (set, max, low, freeze), fast run, super jump, shockwave, stealth, emotes; wanted level control, six stars and police reactions; sets of clothes and weapons in one press; the character editor with body, measurements and wardrobe (more than 4,800 items), the uniforms of the game and the pieces of each; widgets, camera, freecam and screen filters |
| **Inventory** | 117 weapons the game's own way, weapon sets, ammunition, impact effects (explosive, incendiary, teleport, delete and force gun), the weapon workshop with parts, finishes and camos; cash into the wallet and the bank through the game's own functions, more than 1,600 items to give |
| **Vehicle** | repair, protection, doors, lights, blinkers and engine; handling, grip, speed, fuel and nitrous; tyre sets, ride height and camber; the garage with your vehicles and saved cars as cards, each garage as a 10-spot grid, police and service versions, police cars to keep; the vehicle hangar catalogue with classes and pictures; the vehicle workshop |
| **Travel** | waypoint teleport that lands on the ground, teleport to where you look, auto-drive, short moves, unlimited named saved positions, 178 places worth seeing and the 149 mission starts |
| **People** | people nearby (commands for single peds) and the talk menu, how the crowd reacts and commands for everyone around, up to 20 bodyguards, the people and animal catalogue |
| **World** | time, game speed and weather (with the weather fix), ocean waves and water level, events, traffic and population, riots and civil war, interiors, props and the prop editor, story and relationship tools, mission timer freeze |
| **Mods** | the mod library, a mod manager: every Lua mod with its picture, switches, settings, keys, guide and log; the order of loading, profiles, a check for problems, reload without a restart |
| **Research** | the discovery logger and its candidates, library reloads, entity explorer and probes, signal recorder, known gaps |
| **Settings** | language, panel design and the mini bar, a key of your own for any row, Labs and library spawning, saved settings, the performance log, changelog, credits and About for bug reports; the test list and the mod tests for testers |

### All features

Every row of the menu with its state is in **[docs/FEATURES.md](docs/FEATURES.md)**, generated from the source. The
[wiki](https://github.com/BattleOnTheRock/VINCO/wiki) has the same list with the feature specifications.

<!-- features:start -->
| Group | Rows | Confirmed in game | Testing | Lab |
|---|---:|---:|---:|---:|
| [**HOME**](docs/FEATURES.md#home) | built at run time | – | – | – |
| [**ME**](docs/FEATURES.md#me) | 220 | 71 | 55 | 24 |
| [**INVENTORY**](docs/FEATURES.md#inventory) | 26 | 12 | 3 | 1 |
| [**VEHICLE**](docs/FEATURES.md#vehicle) | 118 | 44 | 26 | 22 |
| [**TRAVEL**](docs/FEATURES.md#travel) | 27 | 21 | 2 | – |
| [**PEOPLE**](docs/FEATURES.md#people) | 51 | 27 | 4 | 1 |
| [**WORLD**](docs/FEATURES.md#world) | 92 | 35 | 5 | 19 |
| [**MODS**](docs/FEATURES.md#mods) | built at run time | – | – | – |
| [**RESEARCH**](docs/FEATURES.md#research) | 50 | 31 | – | 3 |
| [**SETTINGS**](docs/FEATURES.md#settings) | 57 | 14 | 9 | 10 |
<!-- features:end -->

*Confirmed in game* = somebody saw it work, or a test in the game measured it. *Testing* = built, waiting for that. *Lab* = an experiment, locked
until you switch Labs on. The remaining rows are released without a recorded confirmation. A confirmation is from the version in which it was seen; the program behind the rows was
written anew for 1.0.0. A row that stands in two places of the menu counts once.

## Widgets

Displays of VINCØ's own on the game screen. Each has its own switch in *ME › View*, comes in up to eight looks and can be moved and resized with
the mouse. **[All widgets, the phone apps and the map in detail](docs/WIDGETS.md)**

![Speedometer with cruise control, the navigation banner and the weather widget](docs/images/hud-speedometer.webp)

<sub>Drawn, not a screenshot: composed from the widgets' own image with the game's layout, values of a sample drive.</sub>

| On the road | Around you | About you |
|---|---|---|
| speedometer with trip computer, cruise control and speed limit | weather with temperature and what comes next | health, stamina, focus, hunger, thirst, rest |
| navigation banner with the next turn | compass and street names | wanted level and police |
| route arrows on the road, reversing camera | names on the world map | weapon, ammunition, crosshair, money |
| your own radio (in testing) | a minimap of our own (in testing) | finds, carried weapons, clock (in testing) |

Which of them you want, and where, you can choose on the start screen before the game begins (in testing): *Standard* without a minimap,
*Standard with help* with one, *Only the game's own*, *Everything* or a choice of your own. No value stands on the screen twice, and what is not
needed in a fight or a talk steps back.

| Night | Day, in the rain |
|---|---|
| ![Route arrows at night on the highway, with the story meters, weather widget, navigation banner and speedometer](docs/images/route-arrows-night.webp) | ![Route arrows in the rain, leading into the exit lane](docs/images/route-arrows-day.webp) |

<sub>Real pictures from the game, 2026-12-20.</sub>

## Mods

Thirty-three Lua mods come with VINCØ: thirty-two single ones and the bundle *Better Life* with 59 parts. Version 1.0.0 has twenty and 49 of them; the others came with 1.1.0. They are **the author's own work**, in some places with ideas, lists and open data of others that are named in the
[credits](CREDITS.md) and the [notices](NOTICE.md). All of them are off until you switch them on in *MODS › Library*.

> [!NOTE]
> **All Lua mods are in testing.** They pass the automatic tests outside the game. Each went through its own test in the game as well, between 26 and 30 December 2026, and most were changed again since; most of what they do has still not been watched by a person. Your
> reports decide what counts as confirmed.

**How far they are connected:** of 91 mods and parts, 63 are connected 🟢 and 28 partly 🟡; none is only groundwork 🔴. What is missing in each:
**[what is not connected yet](docs/releases/1.1.0.md#what-is-not-connected-yet)**.

| Mod | What it does |
|---|---|
| **Better Life** | the bundle: *Your life* (needs, injuries, bleeding out, home and sleep, neighbours, economy, planner, work, driving licence, gun permits, shops, small businesses, friends, evenings out, casino, camping and hunting, camper van, inventory), *The city* (traffic, traffic rules, street life, police, court and prison, people who answer and talk with you, news, storms, hospital, crime scenes, city services), *Driving* (cruise control, route arrows, car care, car trade, car dealers), the phone apps and all displays |
| **Partner**, **Crew**, **Pet dog** | company that follows, helps, defends you and drives with you |
| **Courier jobs**, **Taxi fares**, **City jobs**, **City careers** | work: parcels, passengers, fire brigade, ambulance, bus and breakdown service; post, court papers, guard, refuse and lorry |
| **Air service**, **Harbour jobs** | work in the air and on the water: guests, searches, goods, boats and fish |
| **My plane**, **My boat**, **Doors** | aircraft and boats of your own that stay where you leave them; lock or unlock a real door |
| **Big jobs**, **Cases**, **Arena**, **City hack** | three targets for you and your crew; small crime stories to solve; waves of opponents; cars to stall and cash machines to upset with your phone |
| **Police duty**, **Bounty** | on the side of the law, or paid for shaking it off |
| **Speed records**, **Train driver** | quarter mile, braking distance and jumps; drive the trains |
| **Photo mode**, **Come back here** | stop the world for a picture; be back where you were after a load |
| **Hits and falls**, **Firefights** | people react to where they are hit; opponents that take cover and work together |
| **Outbreak** | the undead in the city, for a night or as a campaign; afterwards everything is as it was |
| **Street race**, **Match day**, **Strange Leonida**, **Film** | street races; days with a match in the stadium; riddles all over the state; camera rides for your clips |
| **Chaos**, **Sandbox guns** | tornado, black hole, meteors, earthquake; ragdoll, freeze and gravity gun |
| **Collector** | what is in your bag, what you once had and what is missing. It asks the running game what there is; nobody has compared its counts with the bag by hand yet, see [known issues](#known-issues-and-work-in-progress) |

### New mods without a new menu

Every release also carries the mods alone, as `VINCO-<version>-mods-only.zip`. You get it by way of [Before you download](docs/DOWNLOAD.md).

- **Who needs it:** whoever has VINCØ 1.1 or newer and wants newer mods. With the main package you have them already.
- **How:** close the game, unzip, and run `install-vinco.ps1` with `-ModsOnly`. The script compares every file with the checksums, makes a backup, and leaves your settings, your saved things and the mods of others alone. The steps are in `READ-ME-MODS-ONLY.txt`.
- **Real or not:** the list of the files is signed by us. The menu checks the signature and shows a changed mod as changed.
- **From the menu itself: not in 1.1 yet.** A button that fetches new mods is being worked on. It will load from the releases of this repository, only when you press it, and go through a beta first. We run no server and no database of our own for it.

**[Every mod and every part in detail](docs/MODS.md)** · [plans for the mods](docs/MOD-PLANS.md) · [write your own](docs/lua-api.md) · [examples](examples)

## Compatibility

| | |
|---|---|
| Game | GTA VI, Xbox Series ("Scarlett") build **1.0.2.1** (PE timestamp **1794606036**). Other builds are not supported: rows that use game addresses check the code first and refuse |
| Mode | offline story mode only |
| Layer | VINCØ runs inside a compatibility layer that starts the game on PC. The layer loads one file of ours, `VINCOHook.dll` |
| Input | mouse and keyboard; a game pad can drive the menu too (opt-in, off at first, not tested) |

**VINCØ is tested and developed on [VODKA](https://github.com/skuza-oss/vodka) since 2026-12-19.** VODKA works well with VINCØ and many players use it, so new versions
are tested there first. VINCØ stays open to every layer: rows that do something VODKA also does itself (the weather fix, for example)
stay in the menu, because other layers lack them. CNF-Larp was tested up to 0.5.0. VINCØ also recognises
Tequila, other Larp forks, VIctory and its forks; they are not tested.

**Linux:** confirmed through Wine / Proton with a layer that runs on Linux itself, for example VODKA. That was with versions before 1.0.0; the new
hook has not been tried there yet. **Mac:** not tested; it can only work with a layer that runs through CrossOver or Wine.

All layers with their mods folders: [docs/INSTALL.md](docs/INSTALL.md#compatibility-layers).

## Quick start

1. **Play the story first**, best to 100 %, and **back up your saves**. The first page of the setup before the game has a button for the backup; if you do not press it, the setup makes the copy itself before it writes anything.
2. Read [Before you download](docs/DOWNLOAD.md): some virus scanners flag VINCØ. The link to `VINCO-1.1.0-win64.zip` is on that page. Get VINCØ only from this repository.
3. Unzip it and close the game. Copy everything in its `mods` folder into your layer's mods folder (VODKA: `mods` beside `vodka.exe`),
   or let the script do it with a backup:

   ```powershell
   powershell -ExecutionPolicy Bypass -File install-vinco.ps1 -Mods "D:\Games\vodka-win64\mods"
   ```
4. Start the game. The first time VINCØ shows its licence: accept it, choose what kind of game you want (*More to do*, *Chaos*, *Depth and role-play*, *Creator's Choice* or *Just the menu*), then press **F4** or **B**.

In the mods folder you then have one file, `VINCOHook.dll`, one folder, `VINCO`, with everything else of ours, and the Lua mods in `scripts`.

| | |
|---|---|
| **Update** | run the script from the new zip. It backs up the version you have. By hand: the same copy as above. The first start copies your settings into `mods\VINCO` and puts `.disabled` behind the program files of the old version. After an update by hand that start may only tidy up and ask you to **start the game once more** |
| **Go back** | the same script with `-Rollback` at the end |
| **Uninstall** | delete `VINCOHook.dll`, the folder `VINCO` (your settings are in it) and our mods in `scripts` |
| **Build it yourself** | double-click `SETUP-AND-BUILD.bat` |

**Plugins (`.asi`) made for ViceHook, VISE or ScriptHook VI** can run when VINCØ has the functions they ask for (in testing: tested outside the game, no real one has run in it yet). They need a small extra download, `VINCO-1.1.0-other-loaders.zip`, which is not out yet. Each is off until you switch it on in *MODS › Library › Made for other loaders*.
See [docs/COMPATIBILITY.md](docs/COMPATIBILITY.md). With 1.0.0 they do not run. Lua mods that use `vh` go on working. Every step, the list of old mods, where your settings are and the checksums: **[docs/INSTALL.md](docs/INSTALL.md)**

## Controls

| Key | |
|---|---|
| **F4** or **B** | open / close the menu |
| Mouse | choose, switch, scroll |
| Num 8 / 2, Num 4 / 6, Num 5 | move, change a value, run |
| Num 0 or Esc | back |
| Page Up / Page Down, Num 7 / 9 | group, tab |
| Num / | search all rows |
| Num + / Num - | pin a row to *Home* / give it a key of its own |

**No numpad?** The arrow keys, Enter and Backspace do the same, and every key can be changed. All keys, the mod library, the studios and how
settings are kept: **[docs/USING.md](docs/USING.md)**

## Using the menu

- It works anywhere in story mode: on foot, in a vehicle, in missions and in the pause menu. The game keeps running behind it.
- Ten groups as tabs at the top, their pages on the left, rows as cards. On the right stands what a row does, its state and whether it is risky.
- *Studio* on the left opens the full-screen editors, *Mini bar* a small bar that lets you go on playing.
- Settings are kept in `mods\VINCO`, in files named `VINCO_*.ini`. More: [docs/USING.md](docs/USING.md#using-the-menu)

## Labs and risky rows

Rows marked **[Lab]** are experiments. They stay locked until *SETTINGS › Labs › Experimental features* is ON. Many of them have not been
confirmed in game yet; the description says what each row calls and what is known.

Rows that can change the rest of your playthrough are marked **risky**: money, story status and relationships, mission timers, map
reveal, interior sets, the character replacer, registering a personal vehicle and the garage experiment, for example. They have a red line and ask before
they run. **Back up your save before you try them.** The full list: [docs/USING.md](docs/USING.md#labs-and-risky-rows)

## Known issues and work in progress

**Known not to work**

| Row or mod | State |
|---|---|
| Small picture of the reversing camera | it stays empty, so the whole view turns instead, and that works |
| *Collector* (Lua mod) | asks the running game what there is, in the language you play in. Its 60 checks passed on 2026-12-24 with the version before; nobody has compared its counts with the bag by hand yet. It knows no places where things lie |
| *Rides* and the patrol car of *City services* (Lua mods) | in the run of 2026-12-24 neither the cabs nor the patrol car got through, beside a divided road |
| Weapon damage, second way [Lab] | no effect. The normal row *Weapon damage* works |
| Night vision [Lab] | the game's own effect does not start; *Vision filter › Tactical night vision* gives the look |
| Kinds of the game's own map symbols | cannot be hidden: the game takes the order, its map stays the same |
| Face and head shape, radio station select | no working way known in this build |

**Not tested enough:** all Lua mods, the phone apps, the studios, the names on the world map and most of what is new since 1.0.0. A complete run
of the finished program on 2026-12-24: 5,718 checks passed, 31 failed, 257 need a person to look at the picture, 21 skipped. A passed check does not mean that somebody has played with it. Spanish was not proofread by a native speaker, and some messages are English only.

Overall 80 rows are Lab rows and 255 rows record an in-game confirmation. The whole list with everything that is planned or half done:
**[docs/KNOWN-ISSUES.md](docs/KNOWN-ISSUES.md)**. Reports with the log lines are very welcome.

## Roadmap and wiki

| Step | What it is about |
|---|---|
| **1.0 Preview Alpha** (1.0.0) | the platform is there: menu, mod loader and Lua API. Not everything is confirmed in the game yet |
| **[1.1](docs/releases/1.1.0.md)** (1.1.0) | everyday life and the law (record, gun permits, steady jobs, offices, money, car dealers, hunting), mods that follow your saves, better tools for mod authors, one style for all widgets, police work, first aid, real places and a mod manager. Single parts were tried in the game, not all of it |
| **1.1.x** | confirm and fix |
| **After that** | online protection 0.1: menu and mods switch themselves off in an online session |
| **Later** | what is left out so far, more languages |

What each step has to reach, what is still missing from the old plan for 1.0 and what we decided not to do: **[ROADMAP.md](ROADMAP.md)**.
The plan for everyday life and the law, which is not a promise: **[docs/ROADMAP.md](docs/ROADMAP.md)**

The **[wiki](https://github.com/BattleOnTheRock/VINCO/wiki)** is built from this repository: every menu group with each row's maturity, the
[feature specifications](specs/features.toml), the in-game test matrix, the Lua API and the FAQ. The same pages are in [`docs/wiki`](docs/wiki/Home.md).

**Want to help? Let the game test itself.** Our test scripts are downloads of their own beside each release: the *test version*, which runs everything hands off, and the *mod tests* for the version you play with. [What they do, how to use them, and how to remove them](tests-in-game/README.md). In 1.0.0 they are still in the menu itself ([how](docs/releases/1.0.0.md#help-us-let-the-game-test-itself)). Or try something yourself, then write what you saw: [how testing works](docs/BETA.md), [issue forms](https://github.com/BattleOnTheRock/VINCO/issues/new/choose).

## Privacy and safety

- **Two network accesses, both only if you want them.** The first is the **update check**. It is **off by default**: only with *Check for updates at start* switched on, or when you press *Check for
  updates now* (*SETTINGS › System › Updates*), does it make one HTTPS request to GitHub's public release list of
  VINCØ (`api.github.com/repos/BattleOnTheRock/VINCO/releases`). The request carries no data about you or your PC –
  a plain GET with the generic name `VINCO-update-check`; like every web request, GitHub sees your IP address. It
  reads only the version names, never downloads or installs anything, and the result goes into the log. The second is the
  **test reports**, see the next point. Without your yes no log and no report leaves your PC, unless you copy it yourself. `VINCOHook.dll` has no network
  code. Only the build goes online: it downloads its two libraries (MinHook from GitHub, Lua from
  lua.org), the setup script checks that github.com can be reached, and it installs tools with `winget` only after
  you type *Y*.
- **Test reports, only after your yes.** A preview version asks at the start of the game: *Yes*, *No* (then it asks again at the next start) or *Don't ask again*. A finished
  release never asks; there it is off until you switch it on. After a yes, a short report goes to our server at the next start of the game when a fault happened, only
  during the first 7 days after a release.
  - **What is in it:** fixed codes only: kind and place of the fault, the last 30 steps before it, the situation in steps (in a car, mission, weather), versions and which of our mods were on.
  - **What we do not get:** logs, names, anything you typed, folder paths, places on the map, your PC's hardware, an identifier. The server necessarily sees your IP address while a report arrives; we do not store it.
  - **Where and how long:** with Cloudflare, possibly outside the EU. The server only adds up and keeps a few examples for each fault; all of it is deleted 180 days after the release.
  - **Your control:** switch it off, or read word for word what would be sent and what was sent: *SETTINGS › System › Test reports*. Everything about it: [privacy notice](docs/PRIVACY.md).
- **No personal data on purpose.** VINCØ reads the game's memory, its own files in the mods folder and, for 3D pictures, the models in
  your copy of the game; it does not read your documents, accounts or other programs. **One exception that only you switch on**, your own radio (off at first): it reads the music files in
  the folder you give it, or asks Windows what your player is playing and moves that player's volume. None of it is sent anywhere; the log names only a song file that cannot be played ([radio.md](docs/radio.md)). Logs record
  game and menu events and the path of your mods folder. In that path `<user>` stands in place of your Windows user name; the other folder names stay, and Lua
  mods by others write what they like. So **look through a log before you attach it** to a public issue. *Copy for bug report* gives only versions, the game
  build, the layer's file name, how many functions of the game and hooks the menu could use, with the names of those it could not, and the file names of the log and of the
  last crash report.
- **Everything else stays on your PC.** The logs do too. Settings, discovery lists and the copies of your saves that the menu makes before it changes money or garages
  (`save-copies` in VINCØ's own folder, the newest ten) are written locally and never sent anywhere, with or without test reports. The
  clipboard is only written when you click a row that says so, such as *Copy* or *Write the test report*.
- **Plugins and Lua mods.** Lua mods run in a sandbox: no `io`, `os.execute`, `package`, `require` or `debug`, files
  only in their own folder, and an instruction and memory limit. `.asi` plugins are native code with full access:
  install only plugins you trust.

## Logs and troubleshooting

Every game start writes new logs to `mods\VINCO\logs`. Look into the newest `VINCOHook_<date>_<time>.log` first, and attach it to an
[issue](https://github.com/BattleOnTheRock/VINCO/issues). *SETTINGS › About › Copy for bug report* puts the versions on the clipboard.

| Problem | Try this |
|---|---|
| The menu does not open | `VINCOHook.dll` must be in the mods folder with the folder `VINCO` beside it, and the game must be build 1794606036 |
| A row does nothing | look at its state; many [Lab] rows are untested. The log line says what the game answered |
| A mod does nothing | *MODS › Library › Problems* names it |
| A window says that the old version was loaded first | start the game once more; that start was only for tidying up |
| Trouble after an update | `install-vinco.ps1` with `-Rollback` |

More, and the FAQ: **[docs/TROUBLESHOOTING.md](docs/TROUBLESHOOTING.md)**

## How VINCØ was made

VINCØ began as a menu on top of ViceHook by Ethan Aldrich (0.3 line), which hooked the game's script machine, called its functions, loaded plugins and drew an
overlay. The menu, the workshops, the studios, the widgets and the mods were built on that. For 1.0.0 every part that came from another project was
written anew. Names and arguments of the game's functions come from the NativeDB of ScriptHook VI, and every method was checked against public
research first. The code was written with the help of an AI coding assistant (Claude Code). The whole story: [CREDITS.md](CREDITS.md#how-vincø-came-about)

### Picture and name library

**The libraries are filled from the start**: 303 vehicles, 958 people, 177 animals and 1,796 props that were seen in the game, with their spawn
keys ([`VINCO_BaseCatalog.tsv`](VINCO_BaseCatalog.tsv)). Nobody has to scan first. What you find yourself stays in a file of your own.

The libraries show model names and pictures from a ready-made library that comes with this repository (about 300 MB). Its files and how they are
rebuilt: [docs/BUILDING.md](docs/BUILDING.md#files-of-the-library). The pictures belong to their makers and are not under our licence: [NOTICE.md](NOTICE.md)

## Sources, licences and checksums

VINCØ stands on work that others published. **What of others is included, with licence, version and checksum, is in [NOTICE.md](NOTICE.md)**. Who
inspired VINCØ, and what we learned from whom, is in **[CREDITS.md](CREDITS.md)**.

| | |
|---|---|
| **Inspired by** | [ViceHook](https://github.com/0x000NULL/vicehook) – Ethan Aldrich, [Kerosene](https://github.com/ACDevkit/Kerosene) – ACDevkit, [VISE](https://github.com/letilav0/VISE) – letilav0, Riptide – Dev-gu, Cookie Trainer – sn7d, [MangoMenu](https://github.com/Lorkydey/MangoMenu) – Lorkydey, DeepPockets – tv7, gta6master – oakboat, gta6-mod-sdk – KillianG, LeonidaX – a0yark, VI-FirstPerson – erfet, gta6-fov-wheel – ChuangHoward902, [Leonida Map Tracker](https://github.com/dimouch-design/Leonida-Map-Tracker), and [everyone else in the full list](CREDITS.md#inspired-by) |
| **Facts learned from** | VODKA – skuza, ScriptHook VI – modpapi, worldsmith – worldsmithh, save-garage – NotHGM, [vi-natives](https://github.com/ragetools/vi-natives) – ragetools |
| **Libraries included** | [MinHook](https://github.com/TsudaKageyu/minhook) – Tsuda Kageyu (BSD 2-Clause), [Lua](https://www.lua.org) – PUC-Rio (MIT), [miniz](https://github.com/richgel999/miniz) – Rich Geldreich and others (MIT) |
| **Names and lists** | ScriptHook VI NativeDB – modpapi (CC BY 4.0), [gta6-hash-database](https://github.com/NotHGM/gta6-hash-database) – NotHGM (MIT), lists of Kerosene – ACDevkit (MIT), [vi-data](https://github.com/ragetools/vi-data) – ragetools, SixStarMods wiki |
| **Map and places** | *GTA VI Landmarks Data* – gtadb.org and *Open GTA 6 Map* – fbritoferreira (both CC BY 4.0), [street-names](https://github.com/DarthPotato/street-names) – DarthPotato (MIT), the mission starts and the colours of markers – Ethan Aldrich (MIT) |
| **Pictures** | six.mics.dev, gta6.house, [gta6.gg](https://gta6.gg/models/) with [LeonidaPedia](https://leonidapedia.wiki/), VicePreviews – afkarxyz, viced.gg (WAN Interactive Network), gtafits.com (Akrew) |

## Building by hand and tests

`SETUP-AND-BUILD.bat` checks the PC, builds, tests and puts the finished files into `mods\`. By hand you need Visual Studio 2022 or newer with
C++, CMake 3.21+, Git and Python 3:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/build-windows.ps1
```

Tests, gallery, release zip, building without a network and the SDK for plugin authors: **[docs/BUILDING.md](docs/BUILDING.md)**. Every push is built and tested by GitHub Actions, and a release
passes `tools/release_gate.py` first.

## Partners

**[LibertyCity](https://libertycity.net/)** – a large site for GTA mods and files. Our mods are offered there too, by ourselves: **[our official profile, Jannes233](https://libertycity.net/user/Jannes233/)**.

Every upload is checked by LibertyCity first, so a version can appear there a little later than here.

## Special thanks

- **To cyberleak** – none of this would exist without you. Thank you for opening the door.
- **To every GitHub creator and contributor** – the reverse engineers, native hunters, tool builders, testers and
  everyone who shared research, dumps, scripts and fixes in the open. Every menu row in VINCØ stands on work you
  published for free.
- **To all the keyboard pirates out there** – everyone who helped, tested, reported bugs and kept digging when
  things broke.
- **No paywalls, no gatekeepers, no exclusives** – just people sharing what they know.

## Forks and redistribution

Forks are welcome, as long as nobody has to pay for them. Please keep the licence with its line "Required Notice:" ([LICENSE.md](LICENSE.md)) and
[NOTICE.md](NOTICE.md) with your copy, give it a name of its own, say that it is based on VINCØ, and take bug reports about your version in your
own repository, not here. Code for this repository goes through an [issue](https://github.com/BattleOnTheRock/VINCO/issues) first
([CONTRIBUTING.md](CONTRIBUTING.md)).

## Security

Security problems are reported privately, never as a public issue: see [SECURITY.md](SECURITY.md).

## Licence: free to use, not for sale

**From version 1.0.0 on, VINCØ has a licence of its own: the [PolyForm Noncommercial License 1.0.0](LICENSE.md).**

**Why?** A lot of private time goes into this project. The developer likes doing that, gives the result away free of charge and is glad when
others use it, but not so that others can sell it and earn money with it. By now VINCØ also holds things nobody else has offered so
far, and larger roleplay providers may well be interested in them.

| | |
|---|---|
| ✅ Free of charge | play, read, change, fork, share, use parts in free projects, make your own mods, show it in videos and streams |
| 🚫 Only with permission | every commercial use, of all of it or only a part: selling, paywalls, servers that sell anything, paid services, commercial products |

- [The licence in plain words](LICENSE-EXPLAINED.md) has examples and says how to ask for a commercial licence.
- Mods carry the same licence as the menu: the built-in ones, and every mod that contains our code, our examples or parts of the SDK. You may write mods of your own and give them away free of charge; selling them needs permission.
- The source stays open to everybody here. Because commercial use is excluded, this is called "source-available", not "open source".
- Versions 0.3.4 to 0.10.0 stay under the MIT licence they came with. Everything new in 1.0.0 is under the new one. Libraries and open data keep their own: [NOTICE.md](NOTICE.md).

## Licence and legal

- **VINCØ's own work is under the [PolyForm Noncommercial License 1.0.0](LICENSE.md)** (see [above](#licence-free-to-use-not-for-sale)). Name and logo are
  reserved. Parts of others, the picture libraries among them, keep their own licences ([NOTICE.md](NOTICE.md)).
- **All rights to the game belong to Rockstar Games and Take-Two Interactive**: Grand Theft Auto, GTA VI,
  Vice City, Leonida and all game code, data, models, names, images and trademarks.
- **If you paid for VINCØ, you were deceived.** It is given away free of charge: report the seller. Selling it without permission breaks the
  licence, and selling the game's content, names and pictures without the consent of their owners can be copyright infringement as well (Germany:
  §§ 97, 106, 108a UrhG; EU: Directive 2004/48/EC). Details: [docs/LEGAL.md](docs/LEGAL.md).
- Provided as is, without warranty of any kind. Modifying the game can break saves or violate the game's terms of
  service. This notice is not legal advice.
