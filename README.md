<div align="center">

![VINCØ – a ViceHook inspired Modmenu](assets/brand/vinco_banner.webp)

# VINCØ
### a ViceHook inspired Modmenu for GTA VI

![Game build](https://img.shields.io/badge/GTA%20VI-1.0.2.1%20(Xbox%20Scarlett)-8a2be2)
![Layer](https://img.shields.io/badge/developed%20on-VODKA-2ea44f)
![Linux](https://img.shields.io/badge/Linux-Wine%20%2F%20Proton-2ea44f)
![Licence](https://img.shields.io/badge/licence-MIT-blue)
![Price](https://img.shields.io/badge/price-free%2C%20no%20sale-red)
![Mode](https://img.shields.io/badge/single--player-only-lightgrey)

<a href="https://github.com/BattleOnTheRock/VINCO/releases/latest"><img alt="Stable release" height="40" src="https://img.shields.io/github/v/release/BattleOnTheRock/VINCO?label=stable&color=2ea44f&style=for-the-badge"></a>
&nbsp;
<a href="https://github.com/BattleOnTheRock/VINCO/releases"><img alt="Pre-release for testers" height="40" src="https://img.shields.io/github/v/release/BattleOnTheRock/VINCO?include_prereleases&label=pre-release%20for%20testers&color=orange&style=for-the-badge"></a>

</div>

**VINCØ** is a free mouse-and-keyboard mod menu and **mod loader** for GTA VI story mode. It started from the open-source
[ViceHook](https://github.com/0x000NULL/vicehook) by Ethan Aldrich and brings together what is scattered across many
menus and research projects: a Control Centre with ten groups, 35 tabs and 434 rows (plus the catalogues), widgets
for the game screen, model libraries with pictures, a clothing catalogue of 4,831 items, workshops for weapons and
vehicles, a discovery logger, a native console and Lua mods with their own menu pages (nineteen built in). Each row's description says what the row does; experimental rows also name
the native or game function they use and where that knowledge comes from.

> [!WARNING]
> **0.10.0 is a pre-release for testers; 0.9.0 stays the stable release.**
> **Downloads:** [stable 0.9.0](https://github.com/BattleOnTheRock/VINCO/releases/tag/v0.9.0) · [pre-release 0.10.0 for testers](https://github.com/BattleOnTheRock/VINCO/releases/tag/v0.10.0) · [all releases](https://github.com/BattleOnTheRock/VINCO/releases)
>
> 0.10.0 (2026-12-20) brings five new
> built-in Lua mods – Photo mode, Train driver, Street race, World events and Hardcore – that are **untested in game**,
> plus tester tools. If you just want to play, stay on 0.9.0. Testers: see the [beta programme](docs/BETA.md); the plans
> for the mods are in [docs/MOD-PLANS.md](docs/MOD-PLANS.md). VINCØ gets a daily update (content, mods, planning; see the
> [roadmap](ROADMAP.md)).

> [!TIP]
> **New in 0.9.0:** all of P0, P1 and P2 of the [roadmap to 1.0](ROADMAP.md) – crash reports, a hook register and a
> **Diagnostic centre**, settings **profiles**, **import** and **undo**, optional **game pad** control, widgets in one
> place, a **script manager**, **live reload** and **permissions** for Lua mods, an **install script with rollback**, a
> [beta programme](docs/BETA.md) and an opt-in **update check** (the menu's first and only network access – see
> [Privacy and safety](#privacy-and-safety)). New `ViceHook.dll`: update both files. *Why 0.9.0 after 0.8.0?* The steps
> 0.8.1 to 0.8.5 were built and tested one by one but not released on their own; the
> [changelog](CHANGELOG.md) lists each of them.

> [!IMPORTANT]
> **VINCØ is an independent project.** It is inspired by and built on the open-source ViceHook, but it is **not
> made, maintained or supported by ViceHook or its author**. Please send VINCØ bugs, questions and wishes **only to
> [this repository's issues](https://github.com/BattleOnTheRock/VINCO/issues)** and never to ViceHook or Ethan Aldrich: they cannot help with VINCØ and
> should not be bothered with it.

> [!NOTE]
> **VINCØ is tested and developed on [VODKA](https://github.com/skuza-oss/vodka) since 2026-12-19.** VODKA works well with VINCØ and many players use it,
> so new versions are tested there first. VINCØ stays a plugin for every layer: rows that do something VODKA also
> does itself (the weather fix, for example) stay in the menu, because other layers lack them.
> **Linux:** confirmed through Wine / Proton with a layer that runs on Linux itself, for example VODKA
> (see [Compatibility](#compatibility)).

> [!NOTE]
> **Single-player only. Use at your own risk. Back up your saves.**
> VINCØ is a non-commercial fan project. It is not affiliated with or endorsed by Rockstar Games or Take-Two
> Interactive and contains no game code or game files. It is free: **please never pay for it**
> (see [Licence and legal](#licence-and-legal)).

## Contents

- [At a glance](#at-a-glance)
- [Widgets](#widgets)
- [Gallery](#gallery)
- [Compatibility](#compatibility)
- [Quick start](#quick-start)
- [Controls](#controls)
- [Using the menu](#using-the-menu)
- [All features](#all-features)
- [Labs and risky rows](#labs-and-risky-rows)
- [Roadmap and wiki](#roadmap-and-wiki)
- [Known issues and work in progress](#known-issues-and-work-in-progress)
- [How VINCØ was made](#how-vinc%C3%B8-was-made)
- [Picture and name library](#picture-and-name-library)
- [Sources, licences and checksums](#sources-licences-and-checksums)
- [Privacy and safety](#privacy-and-safety)
- [Logs and troubleshooting](#logs-and-troubleshooting)
- [Building by hand and tests](#building-by-hand-and-tests)
- [Special thanks](#special-thanks)
- [Forks and redistribution](#forks-and-redistribution)
- [Security](#security)
- [Licence and legal](#licence-and-legal)

## At a glance

| | |
|---|---|
| **Home** | what is switched on now, your pinned rows (Num + pins a row) and the rows you used last |
| **Me** | god mode and vitals, zero damage, no ragdoll, regeneration, training values (set, max, low, freeze), fast run, super jump, shockwave, stealth, emotes; wanted level control, six stars and police reactions; body shape, become any ped you aim at, character replacer, 50 police uniform looks and 756 uniform pieces, the clothing catalogue (4,831 items); on-screen info, camera, freecam and screen filters |
| **Inventory** | 117 weapons the game's own way, weapon sets, ammunition, impact effects (explosive, incendiary, teleport, delete and force gun), the weapon workshop with parts, finishes and camos; cash into the wallet and the bank through the game's own functions, 1,627 items to give |
| **Vehicle** | repair, protection, doors, lights and engine; handling, speed, fuel and nitrous; the garage with your vehicles and saved cars as cards, each garage as a 10-spot grid, police and service versions, police cars to keep; the vehicle hangar catalogue with classes and pictures; the vehicle workshop |
| **Travel** | waypoint teleport that lands on the ground, auto-drive, short moves, unlimited named saved positions, the 149 mission start points as landmarks |
| **People** | people nearby (commands for single peds), how the crowd reacts and commands for everyone around, up to 20 bodyguards, the people and animal catalogue |
| **World** | time, game speed and weather (with the weather fix), events, traffic and population, riots and civil war, interiors, props and the prop editor, story and relationship tools, mission timer freeze |
| **Mods** | *in testing:* nineteen built-in Lua mods as cards (switch, page, guide in the game's hint box), every Lua mod in `mods\scripts`, reload without a restart |
| **Research** | the discovery logger and its candidates, library reloads, entity explorer and probes, signal recorder, known gaps |
| **Widgets** | weather, a speedometer with fuel, repair, nitrous, cruise control and trip computer, the navigation banner, story meters and 3D route arrows on the road, in rounded glass ([more](#widgets)) |
| **Settings** | panel design and the mini bar, second key bindings, Labs and library spawning, saved settings, the performance log, changelog, credits and About for bug reports; the **test list** for testers with a test report file (no network) |

## Widgets

Three small displays for the game screen, each switched on on its own, all in the same rounded, see-through glass and
drawn from one anti-aliased image (`VINCO_Speedo.png`, rendered by `tools/gen_speedo_atlas.py`): the speedometer with
cruise control and trip computer, the navigation banner and the weather widget. They hide while the menu, the pause
menu or a shop is open; drag and resize them with *Arrange widgets* (see below).

![Speedometer with cruise control, the navigation banner and the weather widget](docs/images/hud-speedometer.webp)

<sub>Composed from the widgets' own image with the game's layout (`tools/render_hud_showcase.py`), values of a sample drive.</sub>

### Route arrows on the road

The built-in Lua mod **Route arrows** (*MODS › Built-in*, off until you switch it on; since 0.8.0) puts the game's GPS
route on the road as glowing 3D arrows while a waypoint is set, the next turn bigger and brighter – chevrons or arrows,
flat on the road or floating, the whole way or only near turns. Since 0.8.1 its page has sliders for size and height
(bigger and taller by default) and a camera lead against jitter. Off, it costs nothing. In testing.

| Night | Day, in the rain |
|---|---|
| ![Route arrows at night on the highway, with the story meters, weather widget, navigation banner and speedometer](docs/images/route-arrows-night.webp) | ![Route arrows in the rain, leading into the exit lane](docs/images/route-arrows-day.webp) |

<sub>In-game screenshots, 2026-12-20. Top left: the new *Story meters* widget.</sub>

### Speedometer with cruise control

*VEHICLE › Handling › Speedometer, trip and navigation*

- A round glass dial while you drive: the ring fills with your speed up to **the car's own top speed** and turns from
  mint to white to red; above 200 the scale reads in tens, like a rev counter.
- The speed in the middle, in **kph or mph** (*Widget units*).
- Two small arcs: **fuel** (left, red under 20 %) and **repair** (right, the lower of engine and body, red under 30 %).
- A **NOS** badge when nitrous is fitted, blue while it burns.
- **Cruise control inside the gauge:** NUM 9 holds the speed you drive at, NUM + / NUM − change it by 10; braking (S or
  Space), leaving the car or a crash end it, W overtakes and letting go returns to the set speed. Its messages appear in
  the gauge, never as notifications.
- **Trip computer** in the same pill while the cruise control is off: NUM 3 steps through trip distance, average speed,
  driving time and range (an estimate from the fuel used; the game has no consumption value); NUM 3 held for a second
  starts a new trip.
- Three positions (bottom right, bottom centre, right middle); the old one-line speed stays as *Speedometer look*.
- The game has no known native for engine revs or the gear, so the ring shows speed rather than a guess.

### Weather widget

*WORLD › Time & weather › Weather widget*

- A symbol for the sky, an **estimated temperature** (the game has none: from the in-game month, hour and sky), the
  weather now, what it turns into and how far along, the day of the week, the time and the wind.
- In the game, in the menu (a card on *Home*) or both; any of the four corners.
- **Units like the game** by default (Vice City is in the US: °F, mph and miles unless the game is set to metric), or
  °C, kph and km, or °F, mph and miles; the speedometer, the trip computer, the navigation widget, the session stats
  and the built-in Lua mods follow (`vh.units()`).
- Rain with the sun out (the game's *shower clear*) has its own symbol, and so has the middle of a change between sun
  and rain.
- Reads once a second and repaints only when a shown value changes.

### Navigation widget

*VEHICLE › Handling › Speedometer, trip and navigation*

- A **banner at the top of the screen** while a waypoint is set (it hides once you arrive and comes back with the next waypoint): the **next turn** as a symbol in a glowing badge, the
  **distance to the turn**, the instruction (*Turn right*, *Bear left*, *Make a U-turn* …) with the **distance left**,
  and a bar that fills as the turn comes closer. On the right: the **time to the waypoint** at your current speed, or
  the turn right after this one when it follows closely.
- A small **arrow** points where the road takes you, from the car's nose in a vehicle (from the camera on foot), and
  moves smoothly every frame.
- **The game's own route:** the game's route natives answer only for mission routes, so the widget reads your
  waypoint's route from the game's GPS data (a fixed read path found in the game code; a few times a second, at most
  256 route points). It is there within moments of setting the waypoint. Turns are worked out from the route's shape;
  street names are not available. Without a route it shows the direct distance. *In testing.*
- Readable in any light: dark glass, a little denser by day, white text with a soft rim, the mint ring and arrow.
- Can be moved with *Arrange widgets*. Resource-friendly: nothing without a waypoint; the arrow is worked out from the
  copied route without extra game calls.

### Arrange widgets

*VEHICLE › Handling › Arrange widgets on the screen*

- Shows the weather widget, the speedometer and the navigation widget with frames instead of the menu: **drag them with
  the mouse** wherever you like. **+ / -** make the one under the mouse bigger or smaller, R puts it back, ENTER or F4
  keeps, ESC cancels.
- **Sizes:** *Weather widget size*, *Speedometer size* and *Navigation widget size* (60 to 160 %, text and art alike)
  in the same section, or + / - while arranging.
- Places and sizes are kept in `ViceMenu_Widgets.ini` beside the menu, as screen fractions (any resolution). **Keep
  that file when you update.** *Put all widgets back* returns them to their default places and sizes.

### Session stats

*Home*, under the weather card

- Play time (in the world only), distance driven and on foot, top speed, money earned and spent, wanted levels shaken
  off and deaths, for **this session** and **all time**.
- Read once a second; nothing in the game changes. Teleports, loads and arrests count neither as distance nor as an
  escape; money the menu pays in counts as earned.
- The all-time totals are kept in `ViceMenu_Stats.ini` beside the menu. **Keep that file when you update**, or they
  start again at zero. *SETTINGS › System › Reset the session stats* sets them back.

## Gallery

Every page of the menu (the layout of release 0.5.0), rendered from the real `ViceMenu.asi` without the game (`tools/render_gallery.py`; the dark
background stands in for the game image). Switches show their default state; the model libraries are filled the way
the Discovery Logger fills them while you play. Click a picture for the full size.

<!-- gallery:start -->
<details open>
<summary><b>HOME</b> – 1 picture</summary>

<table>
<tr><td align="center" width="100%"><a href="docs/gallery/01-01-home-now.webp"><img src="docs/gallery/01-01-home-now.webp" alt="HOME › Now"></a><br><sub>HOME › Now</sub></td></tr>
</table>

</details>

<details>
<summary><b>ME</b> – 5 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery/02-01-me-vitals.webp"><img src="docs/gallery/02-01-me-vitals.webp" alt="ME › Vitals"></a><br><sub>ME › Vitals</sub></td><td align="center" width="50%"><a href="docs/gallery/02-02-me-moves.webp"><img src="docs/gallery/02-02-me-moves.webp" alt="ME › Moves"></a><br><sub>ME › Moves</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery/02-03-me-wanted.webp"><img src="docs/gallery/02-03-me-wanted.webp" alt="ME › Wanted"></a><br><sub>ME › Wanted</sub></td><td align="center" width="50%"><a href="docs/gallery/02-04-me-look.webp"><img src="docs/gallery/02-04-me-look.webp" alt="ME › Look"></a><br><sub>ME › Look</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery/02-05-me-view.webp"><img src="docs/gallery/02-05-me-view.webp" alt="ME › View"></a><br><sub>ME › View</sub></td></tr>
</table>

</details>

<details>
<summary><b>INVENTORY</b> – 3 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery/03-01-inventory-weapons.webp"><img src="docs/gallery/03-01-inventory-weapons.webp" alt="INVENTORY › Weapons"></a><br><sub>INVENTORY › Weapons</sub></td><td align="center" width="50%"><a href="docs/gallery/03-02-inventory-workshop.webp"><img src="docs/gallery/03-02-inventory-workshop.webp" alt="INVENTORY › Workshop"></a><br><sub>INVENTORY › Workshop</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery/03-03-inventory-items-money.webp"><img src="docs/gallery/03-03-inventory-items-money.webp" alt="INVENTORY › Items & money"></a><br><sub>INVENTORY › Items & money</sub></td></tr>
</table>

</details>

<details>
<summary><b>VEHICLE</b> – 6 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery/04-01-vehicle-this-vehicle.webp"><img src="docs/gallery/04-01-vehicle-this-vehicle.webp" alt="VEHICLE › This vehicle"></a><br><sub>VEHICLE › This vehicle</sub></td><td align="center" width="50%"><a href="docs/gallery/04-02-vehicle-handling.webp"><img src="docs/gallery/04-02-vehicle-handling.webp" alt="VEHICLE › Handling"></a><br><sub>VEHICLE › Handling</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery/04-03-vehicle-garage.webp"><img src="docs/gallery/04-03-vehicle-garage.webp" alt="VEHICLE › Garage"></a><br><sub>VEHICLE › Garage</sub></td><td align="center" width="50%"><a href="docs/gallery/04-04-vehicle-hangar.webp"><img src="docs/gallery/04-04-vehicle-hangar.webp" alt="VEHICLE › Hangar"></a><br><sub>VEHICLE › Hangar</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery/04-04-vehicle-hangar-workspace.webp"><img src="docs/gallery/04-04-vehicle-hangar-workspace.webp" alt="VEHICLE › Hangar – workspace"></a><br><sub>VEHICLE › Hangar – workspace</sub></td><td align="center" width="50%"><a href="docs/gallery/04-05-vehicle-workshop.webp"><img src="docs/gallery/04-05-vehicle-workshop.webp" alt="VEHICLE › Workshop"></a><br><sub>VEHICLE › Workshop</sub></td></tr>
</table>

</details>

<details>
<summary><b>TRAVEL</b> – 2 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery/05-01-travel-go-to.webp"><img src="docs/gallery/05-01-travel-go-to.webp" alt="TRAVEL › Go to"></a><br><sub>TRAVEL › Go to</sub></td><td align="center" width="50%"><a href="docs/gallery/05-02-travel-places.webp"><img src="docs/gallery/05-02-travel-places.webp" alt="TRAVEL › Places"></a><br><sub>TRAVEL › Places</sub></td></tr>
</table>

</details>

<details>
<summary><b>PEOPLE</b> – 5 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery/06-01-people-nearby.webp"><img src="docs/gallery/06-01-people-nearby.webp" alt="PEOPLE › Nearby"></a><br><sub>PEOPLE › Nearby</sub></td><td align="center" width="50%"><a href="docs/gallery/06-02-people-crowd.webp"><img src="docs/gallery/06-02-people-crowd.webp" alt="PEOPLE › Crowd"></a><br><sub>PEOPLE › Crowd</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery/06-03-people-bodyguards.webp"><img src="docs/gallery/06-03-people-bodyguards.webp" alt="PEOPLE › Bodyguards"></a><br><sub>PEOPLE › Bodyguards</sub></td><td align="center" width="50%"><a href="docs/gallery/06-04-people-spawn.webp"><img src="docs/gallery/06-04-people-spawn.webp" alt="PEOPLE › Spawn"></a><br><sub>PEOPLE › Spawn</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery/06-04-people-spawn-workspace.webp"><img src="docs/gallery/06-04-people-spawn-workspace.webp" alt="PEOPLE › Spawn – workspace"></a><br><sub>PEOPLE › Spawn – workspace</sub></td></tr>
</table>

</details>

<details>
<summary><b>WORLD</b> – 4 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery/07-01-world-time-weather.webp"><img src="docs/gallery/07-01-world-time-weather.webp" alt="WORLD › Time & weather"></a><br><sub>WORLD › Time & weather</sub></td><td align="center" width="50%"><a href="docs/gallery/07-02-world-city.webp"><img src="docs/gallery/07-02-world-city.webp" alt="WORLD › City"></a><br><sub>WORLD › City</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery/07-03-world-build.webp"><img src="docs/gallery/07-03-world-build.webp" alt="WORLD › Build"></a><br><sub>WORLD › Build</sub></td><td align="center" width="50%"><a href="docs/gallery/07-04-world-story.webp"><img src="docs/gallery/07-04-world-story.webp" alt="WORLD › Story"></a><br><sub>WORLD › Story</sub></td></tr>
</table>

</details>

<details>
<summary><b>MODS</b> – 2 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery/08-01-mods-built-in.webp"><img src="docs/gallery/08-01-mods-built-in.webp" alt="MODS › Built-in"></a><br><sub>MODS › Built-in</sub></td><td align="center" width="50%"><a href="docs/gallery/08-02-mods-lua-scripts.webp"><img src="docs/gallery/08-02-mods-lua-scripts.webp" alt="MODS › Lua scripts"></a><br><sub>MODS › Lua scripts</sub></td></tr>
</table>

</details>

<details>
<summary><b>RESEARCH</b> – 5 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery/09-01-research-discovery.webp"><img src="docs/gallery/09-01-research-discovery.webp" alt="RESEARCH › Discovery"></a><br><sub>RESEARCH › Discovery</sub></td><td align="center" width="50%"><a href="docs/gallery/09-02-research-libraries.webp"><img src="docs/gallery/09-02-research-libraries.webp" alt="RESEARCH › Libraries"></a><br><sub>RESEARCH › Libraries</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery/09-03-research-explorer.webp"><img src="docs/gallery/09-03-research-explorer.webp" alt="RESEARCH › Explorer"></a><br><sub>RESEARCH › Explorer</sub></td><td align="center" width="50%"><a href="docs/gallery/09-04-research-signals.webp"><img src="docs/gallery/09-04-research-signals.webp" alt="RESEARCH › Signals"></a><br><sub>RESEARCH › Signals</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery/09-05-research-known-gaps.webp"><img src="docs/gallery/09-05-research-known-gaps.webp" alt="RESEARCH › Known gaps"></a><br><sub>RESEARCH › Known gaps</sub></td></tr>
</table>

</details>

<details>
<summary><b>SETTINGS</b> – 4 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery/10-01-settings-menu.webp"><img src="docs/gallery/10-01-settings-menu.webp" alt="SETTINGS › Menu"></a><br><sub>SETTINGS › Menu</sub></td><td align="center" width="50%"><a href="docs/gallery/10-02-settings-labs.webp"><img src="docs/gallery/10-02-settings-labs.webp" alt="SETTINGS › Labs"></a><br><sub>SETTINGS › Labs</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery/10-03-settings-system.webp"><img src="docs/gallery/10-03-settings-system.webp" alt="SETTINGS › System"></a><br><sub>SETTINGS › System</sub></td><td align="center" width="50%"><a href="docs/gallery/10-04-settings-about.webp"><img src="docs/gallery/10-04-settings-about.webp" alt="SETTINGS › About"></a><br><sub>SETTINGS › About</sub></td></tr>
</table>

</details>
<!-- gallery:end -->

### Previous layout (0.4.x)

The menu as it looked up to release 0.4.1, before the new layout of 2026-12-19. Kept for comparison; every row of it is in the new layout too (the panel on the right says where a row used to be).

<!-- gallery-old:start -->
<details>
<summary><b>0.4 · HOME</b> – 1 picture</summary>

<table>
<tr><td align="center" width="100%"><a href="docs/gallery-0.4/01-01-home-home.webp"><img src="docs/gallery-0.4/01-01-home-home.webp" alt="HOME › Home"></a><br><sub>HOME › Home</sub></td></tr>
</table>

</details>

<details>
<summary><b>0.4 · PLAYER</b> – 4 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery-0.4/02-01-player-player-vitals.webp"><img src="docs/gallery-0.4/02-01-player-player-vitals.webp" alt="PLAYER › Player & Vitals"></a><br><sub>PLAYER › Player & Vitals</sub></td><td align="center" width="50%"><a href="docs/gallery-0.4/02-02-player-wanted-police.webp"><img src="docs/gallery-0.4/02-02-player-wanted-police.webp" alt="PLAYER › Wanted & Police"></a><br><sub>PLAYER › Wanted & Police</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery-0.4/02-03-player-cash-banking.webp"><img src="docs/gallery-0.4/02-03-player-cash-banking.webp" alt="PLAYER › Cash & Banking"></a><br><sub>PLAYER › Cash & Banking</sub></td><td align="center" width="50%"><a href="docs/gallery-0.4/02-04-player-weapons-loadouts.webp"><img src="docs/gallery-0.4/02-04-player-weapons-loadouts.webp" alt="PLAYER › Weapons & Loadouts"></a><br><sub>PLAYER › Weapons & Loadouts</sub></td></tr>
</table>

</details>

<details>
<summary><b>0.4 · ARSENAL</b> – 6 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery-0.4/03-01-arsenal-give-weapon.webp"><img src="docs/gallery-0.4/03-01-arsenal-give-weapon.webp" alt="ARSENAL › Give Weapon"></a><br><sub>ARSENAL › Give Weapon</sub></td><td align="center" width="50%"><a href="docs/gallery-0.4/03-02-arsenal-weapon-library.webp"><img src="docs/gallery-0.4/03-02-arsenal-weapon-library.webp" alt="ARSENAL › Weapon Library"></a><br><sub>ARSENAL › Weapon Library</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery-0.4/03-02-arsenal-weapon-library-workspace.webp"><img src="docs/gallery-0.4/03-02-arsenal-weapon-library-workspace.webp" alt="ARSENAL › Weapon Library – workspace"></a><br><sub>ARSENAL › Weapon Library – workspace</sub></td><td align="center" width="50%"><a href="docs/gallery-0.4/03-03-arsenal-customize-weapon.webp"><img src="docs/gallery-0.4/03-03-arsenal-customize-weapon.webp" alt="ARSENAL › Customize Weapon"></a><br><sub>ARSENAL › Customize Weapon</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery-0.4/03-04-arsenal-weapon-workshop.webp"><img src="docs/gallery-0.4/03-04-arsenal-weapon-workshop.webp" alt="ARSENAL › Weapon Workshop"></a><br><sub>ARSENAL › Weapon Workshop</sub></td><td align="center" width="50%"><a href="docs/gallery-0.4/03-05-arsenal-give-items.webp"><img src="docs/gallery-0.4/03-05-arsenal-give-items.webp" alt="ARSENAL › Give Items"></a><br><sub>ARSENAL › Give Items</sub></td></tr>
</table>

</details>

<details>
<summary><b>0.4 · GARAGE</b> – 6 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery-0.4/04-01-garage-vehicle-condition.webp"><img src="docs/gallery-0.4/04-01-garage-vehicle-condition.webp" alt="GARAGE › Vehicle Condition"></a><br><sub>GARAGE › Vehicle Condition</sub></td><td align="center" width="50%"><a href="docs/gallery-0.4/04-02-garage-driving.webp"><img src="docs/gallery-0.4/04-02-garage-driving.webp" alt="GARAGE › Driving"></a><br><sub>GARAGE › Driving</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery-0.4/04-03-garage-saved-cars.webp"><img src="docs/gallery-0.4/04-03-garage-saved-cars.webp" alt="GARAGE › Saved Cars"></a><br><sub>GARAGE › Saved Cars</sub></td><td align="center" width="50%"><a href="docs/gallery-0.4/04-04-garage-vehicle-hangar.webp"><img src="docs/gallery-0.4/04-04-garage-vehicle-hangar.webp" alt="GARAGE › Vehicle Hangar"></a><br><sub>GARAGE › Vehicle Hangar</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery-0.4/04-04-garage-vehicle-hangar-workspace.webp"><img src="docs/gallery-0.4/04-04-garage-vehicle-hangar-workspace.webp" alt="GARAGE › Vehicle Hangar – workspace"></a><br><sub>GARAGE › Vehicle Hangar – workspace</sub></td><td align="center" width="50%"><a href="docs/gallery-0.4/04-05-garage-vehicle-workshop.webp"><img src="docs/gallery-0.4/04-05-garage-vehicle-workshop.webp" alt="GARAGE › Vehicle Workshop"></a><br><sub>GARAGE › Vehicle Workshop</sub></td></tr>
</table>

</details>

<details>
<summary><b>0.4 · TRAVEL</b> – 3 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery-0.4/05-01-travel-teleport-places.webp"><img src="docs/gallery-0.4/05-01-travel-teleport-places.webp" alt="TRAVEL › Teleport & Places"></a><br><sub>TRAVEL › Teleport & Places</sub></td><td align="center" width="50%"><a href="docs/gallery-0.4/05-02-travel-saved-positions.webp"><img src="docs/gallery-0.4/05-02-travel-saved-positions.webp" alt="TRAVEL › Saved Positions"></a><br><sub>TRAVEL › Saved Positions</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery-0.4/05-03-travel-landmarks.webp"><img src="docs/gallery-0.4/05-03-travel-landmarks.webp" alt="TRAVEL › Landmarks"></a><br><sub>TRAVEL › Landmarks</sub></td></tr>
</table>

</details>

<details>
<summary><b>0.4 · WORLD</b> – 4 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery-0.4/06-01-world-time.webp"><img src="docs/gallery-0.4/06-01-world-time.webp" alt="WORLD › Time"></a><br><sub>WORLD › Time</sub></td><td align="center" width="50%"><a href="docs/gallery-0.4/06-02-world-weather.webp"><img src="docs/gallery-0.4/06-02-world-weather.webp" alt="WORLD › Weather"></a><br><sub>WORLD › Weather</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery-0.4/06-03-world-world-traffic.webp"><img src="docs/gallery-0.4/06-03-world-world-traffic.webp" alt="WORLD › World & Traffic"></a><br><sub>WORLD › World & Traffic</sub></td><td align="center" width="50%"><a href="docs/gallery-0.4/06-04-world-story.webp"><img src="docs/gallery-0.4/06-04-world-story.webp" alt="WORLD › Story"></a><br><sub>WORLD › Story</sub></td></tr>
</table>

</details>

<details>
<summary><b>0.4 · PEOPLE</b> – 4 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery-0.4/07-01-people-people-nearby.webp"><img src="docs/gallery-0.4/07-01-people-people-nearby.webp" alt="PEOPLE › People Nearby"></a><br><sub>PEOPLE › People Nearby</sub></td><td align="center" width="50%"><a href="docs/gallery-0.4/07-02-people-bodyguards.webp"><img src="docs/gallery-0.4/07-02-people-bodyguards.webp" alt="PEOPLE › Bodyguards"></a><br><sub>PEOPLE › Bodyguards</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery-0.4/07-03-people-clothing-library.webp"><img src="docs/gallery-0.4/07-03-people-clothing-library.webp" alt="PEOPLE › Clothing Library"></a><br><sub>PEOPLE › Clothing Library</sub></td><td align="center" width="50%"><a href="docs/gallery-0.4/07-03-people-clothing-library-workspace.webp"><img src="docs/gallery-0.4/07-03-people-clothing-library-workspace.webp" alt="PEOPLE › Clothing Library – workspace"></a><br><sub>PEOPLE › Clothing Library – workspace</sub></td></tr>
</table>

</details>

<details>
<summary><b>0.4 · DISCOVERY</b> – 9 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery-0.4/08-01-discovery-npcs.webp"><img src="docs/gallery-0.4/08-01-discovery-npcs.webp" alt="DISCOVERY › NPCs"></a><br><sub>DISCOVERY › NPCs</sub></td><td align="center" width="50%"><a href="docs/gallery-0.4/08-01-discovery-npcs-workspace.webp"><img src="docs/gallery-0.4/08-01-discovery-npcs-workspace.webp" alt="DISCOVERY › NPCs – workspace"></a><br><sub>DISCOVERY › NPCs – workspace</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery-0.4/08-02-discovery-animals.webp"><img src="docs/gallery-0.4/08-02-discovery-animals.webp" alt="DISCOVERY › Animals"></a><br><sub>DISCOVERY › Animals</sub></td><td align="center" width="50%"><a href="docs/gallery-0.4/08-02-discovery-animals-workspace.webp"><img src="docs/gallery-0.4/08-02-discovery-animals-workspace.webp" alt="DISCOVERY › Animals – workspace"></a><br><sub>DISCOVERY › Animals – workspace</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery-0.4/08-03-discovery-props.webp"><img src="docs/gallery-0.4/08-03-discovery-props.webp" alt="DISCOVERY › Props"></a><br><sub>DISCOVERY › Props</sub></td><td align="center" width="50%"><a href="docs/gallery-0.4/08-03-discovery-props-workspace.webp"><img src="docs/gallery-0.4/08-03-discovery-props-workspace.webp" alt="DISCOVERY › Props – workspace"></a><br><sub>DISCOVERY › Props – workspace</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery-0.4/08-04-discovery-prop-editor.webp"><img src="docs/gallery-0.4/08-04-discovery-prop-editor.webp" alt="DISCOVERY › Prop Editor"></a><br><sub>DISCOVERY › Prop Editor</sub></td><td align="center" width="50%"><a href="docs/gallery-0.4/08-05-discovery-candidates.webp"><img src="docs/gallery-0.4/08-05-discovery-candidates.webp" alt="DISCOVERY › Candidates"></a><br><sub>DISCOVERY › Candidates</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery-0.4/08-05-discovery-candidates-workspace.webp"><img src="docs/gallery-0.4/08-05-discovery-candidates-workspace.webp" alt="DISCOVERY › Candidates – workspace"></a><br><sub>DISCOVERY › Candidates – workspace</sub></td></tr>
</table>

</details>

<details>
<summary><b>0.4 · TOOLS</b> – 7 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery-0.4/09-01-tools-explorer.webp"><img src="docs/gallery-0.4/09-01-tools-explorer.webp" alt="TOOLS › Explorer"></a><br><sub>TOOLS › Explorer</sub></td><td align="center" width="50%"><a href="docs/gallery-0.4/09-02-tools-signal-recorder.webp"><img src="docs/gallery-0.4/09-02-tools-signal-recorder.webp" alt="TOOLS › Signal Recorder"></a><br><sub>TOOLS › Signal Recorder</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery-0.4/09-02-tools-signal-recorder-workspace.webp"><img src="docs/gallery-0.4/09-02-tools-signal-recorder-workspace.webp" alt="TOOLS › Signal Recorder – workspace"></a><br><sub>TOOLS › Signal Recorder – workspace</sub></td><td align="center" width="50%"><a href="docs/gallery-0.4/09-03-tools-logger.webp"><img src="docs/gallery-0.4/09-03-tools-logger.webp" alt="TOOLS › Logger"></a><br><sub>TOOLS › Logger</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery-0.4/09-03-tools-logger-workspace.webp"><img src="docs/gallery-0.4/09-03-tools-logger-workspace.webp" alt="TOOLS › Logger – workspace"></a><br><sub>TOOLS › Logger – workspace</sub></td><td align="center" width="50%"><a href="docs/gallery-0.4/09-04-tools-lua-mods.webp"><img src="docs/gallery-0.4/09-04-tools-lua-mods.webp" alt="TOOLS › Lua Mods"></a><br><sub>TOOLS › Lua Mods</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery-0.4/09-05-tools-mod-page.webp"><img src="docs/gallery-0.4/09-05-tools-mod-page.webp" alt="TOOLS › Mod Page"></a><br><sub>TOOLS › Mod Page</sub></td></tr>
</table>

</details>

<details>
<summary><b>0.4 · SYSTEM</b> – 5 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery-0.4/10-01-system-display.webp"><img src="docs/gallery-0.4/10-01-system-display.webp" alt="SYSTEM › Display"></a><br><sub>SYSTEM › Display</sub></td><td align="center" width="50%"><a href="docs/gallery-0.4/10-02-system-settings.webp"><img src="docs/gallery-0.4/10-02-system-settings.webp" alt="SYSTEM › Settings"></a><br><sub>SYSTEM › Settings</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery-0.4/10-03-system-menu-keys.webp"><img src="docs/gallery-0.4/10-03-system-menu-keys.webp" alt="SYSTEM › Menu Keys"></a><br><sub>SYSTEM › Menu Keys</sub></td><td align="center" width="50%"><a href="docs/gallery-0.4/10-04-system-labs.webp"><img src="docs/gallery-0.4/10-04-system-labs.webp" alt="SYSTEM › Labs"></a><br><sub>SYSTEM › Labs</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery-0.4/10-05-system-about.webp"><img src="docs/gallery-0.4/10-05-system-about.webp" alt="SYSTEM › About"></a><br><sub>SYSTEM › About</sub></td></tr>
</table>

</details>

<details>
<summary><b>0.4 · CREDITS</b> – 2 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery-0.4/11-01-credits-credits-legal.webp"><img src="docs/gallery-0.4/11-01-credits-credits-legal.webp" alt="CREDITS › Credits & Legal"></a><br><sub>CREDITS › Credits & Legal</sub></td><td align="center" width="50%"><a href="docs/gallery-0.4/11-02-credits-special-thanks.webp"><img src="docs/gallery-0.4/11-02-credits-special-thanks.webp" alt="CREDITS › Special Thanks"></a><br><sub>CREDITS › Special Thanks</sub></td></tr>
</table>

</details>
<!-- gallery-old:end -->

## Compatibility

| | |
|---|---|
| Game | GTA VI, Xbox Series ("Scarlett") build **1.0.2.1** (`game_scarlett_master.exe`, PE timestamp **1794606036**) |
| Other builds | not supported: natives are bound by id, and rows that use game addresses check the code bytes first and refuse on any other build |
| Mode | offline story mode only; nothing here touches online play |
| Input | mouse and keyboard; since 0.8.5 a game pad can drive the menu too (opt-in: *SETTINGS › Menu › Game pad drives the menu*, RB + d-pad left opens it; in testing). On layers with SDL 3 (VODKA, Larp), ViceHook hands the pads the layer reads on to plugins and Lua mods |
| Linux | confirmed through Wine / Proton, as long as the layer itself runs on Linux (VODKA does: see its Linux guide). VINCØ needs nothing extra there |

### Compatibility layers

VINCØ is a plugin. It runs inside a compatibility layer that starts the game on PC. ViceHook finds the game image
by its debug record (`game_scarlett_master.pdb`), whatever the layer calls the module.

| Layer | Mods folder | Status |
|---|---|---|
| **[VODKA](https://github.com/skuza-oss/vodka)** (built on Larp; Windows, and Linux through Proton) | `mods` beside `vodka.exe` (launcher: *Mods › Folders › Open folder*) | **used for testing and development since 2026-12-19**: VODKA loads `ViceHook.dll` and leaves `ViceMenu.asi` to it; same game build; a user's log ([issue #1](https://github.com/BattleOnTheRock/VINCO/issues/1)) shows the game found and menu, overlay, pad and balances working; 0.5.0 loads there as well |
| CNF-Larp | `mods` beside `larp.exe` | tested up to 0.5.0 (2026-12-19); no longer tested first |
| larpcity/larp and other Larp forks (repository blocked on GitHub since 2026-12-15) | `mods` beside `larp.exe` | expected to work, not tested |
| VIctory | `%LOCALAPPDATA%\victory\mods` | ViceHook itself is tested there by its author; VINCØ is not tested |
| darner, foxhound and other VIctory forks | the layer's own `mods` folder | not tested |

**Where VODKA and VINCØ do the same thing.** VODKA has its own *Dynamic weather fix* and *Rain Fix*; VINCØ keeps
its *Fix game weather* row for the other layers. Both can be on: the weather fix accepts VODKA's patch as it is, and
its status line says when the layer acts on the weather as well. If the weather jumps, switch one of them off.
VODKA's keys (F5 to F10, Alt+Enter, `[` `]`, U/O with 7 to 0) do not overlap VINCØ's (F4, the number pad,
Page Up/Down); the phone guard reads VODKA's own key file (`bindings.ini`).

If you run VINCØ on another layer, please [open an issue](https://github.com/BattleOnTheRock/VINCO/issues) with the result and the first lines of
`ViceLogs\ViceHook_<date>_<time>.log`.

## Quick start

### Option A: prebuilt download

1. Open [Releases](https://github.com/BattleOnTheRock/VINCO/releases/latest) and download `VINCO-<version>-win64.zip`.
   That link is the stable release. Testers find the newer pre-releases (marked *Pre-release*, untested in game) in
   the [full release list](https://github.com/BattleOnTheRock/VINCO/releases) and in [docs/BETA.md](docs/BETA.md).
2. Optional: check it against `SHA256SUMS.txt` from the same release
   (PowerShell: `Get-FileHash .\VINCO-<version>-win64.zip`).
3. Unzip it and copy everything in its `mods` folder into your layer's mods folder (see the table above).
4. Start the game and press **F4** (or **B**).

The zip holds the same files the build script makes: `ViceHook.dll`, `ViceMenu.asi`, the picture and name library,
the logo and the licence files. Get it only from this repository's Releases page.

### Option B: build it yourself

One script does everything.

1. Download or clone this repository, for example to `C:\Mods\VINCO`.
2. Double-click **`SETUP-AND-BUILD.bat`**. It
   - checks Windows, free disk space and the repository folders;
   - looks for Git, CMake and Visual Studio 2022 or newer (or the Build Tools) with the C++ workload, and Python 3
     (optional, only for the Python tests);
   - offers to install anything missing with `winget` (it asks first; nothing is installed without your *Y*);
   - builds the mod and runs the tests;
   - copies the finished files, the picture library included, into **`mods\`** inside the repository folder.
3. Copy everything in the repository's `mods\` folder into your layer's mods folder (see the table above).
4. Start the game and press **F4** (or **B**).

`SETUP-AND-BUILD.bat /check` only checks the PC and lists what is missing, without installing or building.
To update later: download the new release (option A), or pull the repository and run `SETUP-AND-BUILD.bat` again
(option B). Your settings (`ViceMenu_*.ini`) and the libraries the Discovery Logger filled stay as they are; when
you copy files over by hand, keep them, above all `ViceMenu_Stats.ini` (session stats) and `ViceMenu_Widgets.ini`
(widget places and sizes).

To uninstall, delete `ViceHook.dll`, `ViceMenu.asi`, `VINCO_Logo.png`, `VINCO_Speedo.png`, the `ViceHook_*.tsv` files, the `VINCO-*`
licence files and the `thumbs` folder from the mods folder (and `ViceLogs` and the `ViceMenu_*.ini` settings if you
like). File names keep their
ViceHook names, so existing guides and plugins keep working.

## Controls

| Key | Mouse | |
|---|---|---|
| **F4** or **B** | | open / close the menu (closing gives the game its mouse and keyboard back). **B** is the second key, for keyboards without F keys or with F keys behind Fn; change it or set none in *SETTINGS › Menu › Second key of each menu key › Open / close menu* |
| | click | choose a group, tab or row; click a switch or a button of a row |
| | wheel, scroll bar | scroll lists |
| Num 8 / Num 2 | | move |
| Num 4 / Num 6 | value arrows | change a value |
| Num 5 | | select / run |
| Num 0 / Esc | | back |
| Page Up / Page Down | | previous / next group |
| Num 7 / Num 9 | | previous / next tab inside a group |
| Num . | | next control of a merged row (several buttons or values on one line); secondary action elsewhere |
| Num + | | pin the row to *Home* or take it off |
| Num * | | workspaces (launcher) |
| Num / | | search all rows |
| `` ` `` (left of 1) | | native console |
| Insert | | reload all plugins |

**No numpad?** Every menu key has a second key: by default the arrow keys move and change values, Enter selects
and Backspace goes back. All of them can be changed on *SETTINGS › Menu › Second key of each menu key*. With the numpad keys, keep NumLock on.

## Using the menu

- **Where it works:** anywhere in story mode – on foot, in a vehicle, during missions and in the game's **pause
  menu**. When the game's frame counter stops (pause menu), ViceHook keeps the menu running on the wall clock, so
  you can change settings while the game is paused.
- **The game keeps running** while the menu is open: opening it does not pause the game. The menu takes the mouse
  and keyboard while it is open (no mouse look, no game keys); **F4** closes it and gives both back.
- **Layout:** ten groups on the left (*Home*, *ME*, *INVENTORY*, *VEHICLE*, *TRAVEL*, *PEOPLE*, *WORLD*, *MODS*,
  *RESEARCH*, *SETTINGS*), the tabs of the group on top, the tab's sections as cards in two columns, and on the right a
  panel with the row's description, its state, chips for LAB, RISKY and a confirm step, and where the row used to be.
  Related rows share one line. *Home* shows what is on, your pinned rows (Num +) and the rows you used last.
- **Labs:** experimental rows are locked until *SETTINGS › Labs › Experimental features* is ON
  (see [Labs and risky rows](#labs-and-risky-rows)).
- **Settings are kept:** *SETTINGS › System › Saved settings › SAVE* stores every switch and choice; panel colours
  and *Keep Labs and spawning unlocked* are saved at once. The files (`ViceMenu_*.ini`) sit beside the menu.
- **Lua mods** can add their own pages and hotkeys; their hotkeys work while the menu is closed. *MODS › Built-in* and
  *MODS › Lua scripts* switch each mod on or off at once (kept in `ViceMenu_LuaMods.ini`).
- **Built-in mods (in testing):** the release brings nineteen Lua mods in `mods\scripts`, all **off** until you switch them on in
  *MODS › Built-in*: **Partner** (a companion who follows, waits, attacks or holds the person you aimed at; an
  emergency call; self-defence; saved vehicle spots; numpad keys; needs experimental spawning), **Map markers** (up to
  20 markers on the map, kept between sessions; ViceHook 0.16's example), **Sleep** (skip hours anywhere, wake up
  healed), **Pet dog** (eight breeds; heel, stay, guard, rides along), **Courier jobs** (deliver to your waypoint in
  time, paid by distance), **Bounty** ($250 a star for losing the police), **Buy a home** (four homes at street level or
  any spot of your own, bought with your wallet's cash; rest, go home, sell), **Cruise control** (with a speed limiter), **Police duty** (callouts nearby:
  make running or armed suspects give up and cuff them), **Taxi fares** (pick up a passenger, drive them where they
  ask, tips for speed), **Speed records** (top speed, 0-100 kph, jumps) and **Route arrows** (the GPS route as glowing
  3D arrows on the road ahead, the next turn brighter; the whole way or only near turns), and, experimental, **Sandbox guns** (ragdoll, freeze and gravity gun) and **Threat arrows** (arrows at the screen's edge to people fighting you out of sight). Since 2026-12-20 also **Photo mode** (one key stops the world, hides everything VINCØ draws and starts the free camera; again puts it all back), **Train driver** (set a train's speed, stop at stations or run through, whistle, an indestructible train), **Street race** (record your own track, race it through 3D-arrow checkpoints, best time and splits per track, laps on a loop), **World events** (eight small events with the people already in the street: a purse snatcher, a broken-down car, a street fight, road rage, a mugger, a hitchhiker, a car thief, a lost wallet; small rewards) and **Hardcore** (the realism wishes in one mod: slow or no healing, more damage, limping, short breath, deadly headshots, shot cars stall instead of exploding, hospital bills, a seatbelt, police that remember your car, speeding fines; levels Realistic and Hardcore or each part on its own). Each mod has a card on *MODS › Built-in*
  with its switch, its page and a short guide in the game's hint box (NUM . shows the next step at once). **All Lua mods are in testing:** the menu's
  interfaces they use are not confirmed in game yet, so they may not work as described; please report what you see. See
  [docs/lua-api.md](docs/lua-api.md).

## All features

Every row of the menu, generated from the source (`tools/list_features.py`, also in
[docs/FEATURES.md](docs/FEATURES.md)). **Lab** = experimental, locked until Labs is on; **risky** = can change the
rest of the playthrough (confirmation dialog); **Stable** = the row records an in-game confirmation; **Testing** = the
row says it is in testing; rows without a mark are released. The [wiki](https://github.com/BattleOnTheRock/VINCO/wiki)
has the same list with the feature specifications. Click a group to open it.

<!-- features:start -->
<details>
<summary><b>HOME</b> – pages built at run time</summary>

**Now**

- Built at run time (catalogue, list or cards): see the menu.

</details>

<details>
<summary><b>ME</b> – 107 rows</summary>

**Vitals**

*Health*

- God mode
- Heal and restore vitals
- Fast health regeneration
- Revive › DOWNED — *Lab*
- Revive › DEAD — *Lab*

*Protection*

- Body armour › INFINITE — *Stable*
- Body armour › FILL — *Stable*
- Zero damage — *Stable*
- Full damage proofs — *Stable*
- No ragdoll

*Skills*

- Unlimited stamina
- Infinite underwater breath — *Stable*
- Focus › Slot
- Focus › INFINITE — *Stable*
- Train › Training of
- Train › Skill
- Training level › Level
- Training level › SET
- Training level › MAX
- Training level › LOW
- Freeze training (never drops)
- Panel: Current values
- Panel: How training works

**Moves**

*Running and jumping*

- Fast run › Speed
- Fast run › ON — *Stable*
- Run indoors (apartments) — *Stable*
- Super jump

*Powers*

- Launch up
- Shockwave › Radius
- Shockwave › Strength
- Shockwave › BLAST — *Stable*
- Stomp on landing — *Stable*

*Stealth*

- Silent footsteps — *Lab*
- Invisible
- Freeze in place

*Emotes*

- Emote › Emote
- Emote › PLAY — *Stable*
- Emote › STOP

**Wanted**

*Wanted level*

- Never wanted
- Wanted level › Wanted level to set
- Wanted level › SET
- Wanted level › CLEAR
- Allow six stars — *Stable*
- Lock wanted level — *Lab*

*Police*

- Police ignore you
- No random police
- Police dispatch off — *Lab*
- No crime reports — *Lab*

**Look**

*Body*

- Clean player (blood, dirt, wet, sweat) — *Stable*
- Body shape › Fat — *Stable*
- Body shape › Muscle — *Stable*
- Body shape › RESET
- Body parts › Chest
- Body parts › Belly
- Body parts › Hips
- Body parts › Legs
- Body parts › Arms
- Body parts › Back

*Become someone else*

- Become the person you aim at — *risky*
- Block the phone while borrowed
- Return on arrest or death
- Use the game's own switch flags — *Lab*
- Back to my character

*Transform*

- Hulk form › TRANSFORM — *Lab, risky*
- Hulk form › UNDO
- Character replacer: Jason — *Lab, risky*
- Character replacer: Lucia — *Lab, risky*

*Uniforms*

- Uniform look › Uniform look
- Uniform look › No.
- Uniform look › WEAR
- Uniform piece › Uniform pieces
- Uniform piece › Uniform piece
- Uniform piece › PUT ON
- Unlock the uniform pieces in your wardrobe
- Uniform: undo › PIECES OFF
- Uniform: undo › OWN LOOK
- Keep after loads

*Wardrobe*

- Clothing catalogue (4,831 items) (opens a page)
- › Select a clothing item to inspect it
- Panel: Body shape

**View**

*On screen*

- Show position

*Clean recording*

- Clean recording mode — *Testing*
- Clean recording key

*Widgets (all in one place)*

- Hide all widgets
- Weather widget
- Weather widget position
- Widget units
- Speedometer
- Speedometer look
- Speedometer position
- Navigation widget — *Testing*
- Story meters widget — *Testing*
- Arrange widgets on the screen
- Widget sizes › Weather
- Widget sizes › Speedo
- Widget sizes › Nav
- Widget sizes › Meters
- Put all widgets back

*Camera*

- First-person view — *Stable*
- Freecam — *Stable*
- Ghost observer — *Stable*
- Field of view — *Stable*
- Wide field of view — *Lab*
- Stop camera shake

*Screen filters*

- Vision filter — *Stable*
- Night vision — *Lab*
- Clear screen effects
- Vignette and screen effects off — *Lab*

</details>

<details>
<summary><b>INVENTORY</b> – 22 rows</summary>

**Weapons**

*Give*

- Weapon set › Weapon set
- Weapon set › GIVE
- Give weapons › EVERY WEAPON
- Give weapons › LIST (opens a page, built at run time)
- Give weapons › CATALOGUE (opens a page)
- › Select a weapon to inspect or equip if already owned

*Ammo*

- Infinite ammo
- Infinite reserve ammo — *Stable*
- Explosive bullets
- Explosive ammo cheat — *Stable*
- Fire ammo cheat — *Stable*
- Impact effect — *Stable*

*Damage*

- One-shot kills
- Weapon damage — *Lab*
- Weapon damage — *Lab*
- NPC melee damage — *Stable*

**Workshop**

*Weapon in hand*

- Weapon in hand › GAME'S WAY (opens a page, built at run time)
- Weapon in hand › ANY WEAPON (opens a page, built at run time)

**Items & money**

*Cash*

- Cash › Cash amount
- Cash › ADD

*Bank*

- Bank › Bank amount
- Bank › DEPOSIT — *Stable*

*Items*

- Item category
- Item amount
- Item list (opens a page, built at run time)
- Panel: Cash, bank, stash
- Panel: Wallet

</details>

<details>
<summary><b>VEHICLE</b> – 87 rows</summary>

**This vehicle**

*Repair*

- Repair › REPAIR
- Repair › CLEAN — *Stable*
- Fix tyres
- Flip upright
- Auto repair
- Explode

*Protection*

- Indestructible
- Seatbelt (never fall off)
- Car alarms off — *Testing*
- No explosion on contact — *Lab*
- Reinforced vehicle — *Lab*
- Survives heavy explosions — *Known gap*
- No homing-missile lock-on — *Lab*
- Invisible vehicle

*Doors, lights, engine*

- Engine › START
- Engine › KEEP OFF — *Stable*
- Police siren on / off
- Locks › LOCK
- Locks › UNLOCK
- Locks › HOTWIRE — *Stable*
- Doors › OPEN
- Doors › CLOSE
- Lights › ON
- Lights › NORMAL
- Radio: next track on NUM * — *Lab*
- Radio: skip forward — *Lab*
- Panel: Model ID

**Handling**

*Controls*

- Left click does not accelerate
- Jump
- Vehicle jump key — *Testing*
- Stop
- No gravity — *Stable*

*Speed*

- Engine power
- Power control — *Testing*
- Vehicle weight — *Testing*
- Speed boost
- Top speed — *Lab*

*Speedometer, trip and navigation*

- Speedometer
- Speedometer look
- Speedometer position
- Cruise control keys
- Cruise control on / off
- Trip computer (NUM 3)
- Navigation widget — *Testing*
- Story meters widget — *Testing*
- Arrange widgets on the screen
- Weather widget size
- Speedometer size
- Navigation widget size
- Story meters size
- Hide all widgets
- Put all widgets back

*Fuel and nitro*

- Infinite fuel (tank never drops) — *Stable*
- Keep the tank full (refill) — *Stable*
- Nitrous capacity — *Stable*
- Infinite nitro — *Stable*
- Panel: Fuel and nitrous

**Garage**

*Police and service*

- Police and service version › Police & service version
- Police and service version › SPAWN
- Police look on this car (stays a normal car) — *risky*
- Police car to keep (the one you sit in) — *risky*
- Make this police car mine (siren and look) — *risky*

*My vehicles*

- Register as personal vehicle
- My vehicle › My vehicle
- My vehicle › SPAWN
- My vehicle › + GET IN
- My vehicle › REMOVE
- Add the vehicle I sit in
- Auto-add my vehicles — *Lab*
- No key needed for spawned vehicles
- Spawn a copy of my vehicle

*Garages*

- All garages: 10 spots — *Lab, risky*
- Garage copy › Car
- Garage copy › Into
- Garage copy › COPY — *Stable, risky*
- Garage copy › REMOVE — *Lab, risky*

*Saved cars*

- Save this car with its parts
- Saved car › Saved car
- Saved car › SPAWN + GET IN
- Saved car › UPDATE
- Saved cars list (opens a page, built at run time)
- Forget a saved car › Car to forget
- Forget a saved car › FORGET
- Panel: Garages and cars — *Stable*

**Hangar**

- Built at run time (catalogue, list or cards): see the menu.

**Workshop**

*Parts*

- Prepare for the workshop (no tracker, registered)
- Upgrade › Upgrade — *Stable*
- Upgrade › INSTALL — *Stable*
- Interior colour — *Lab*
- Vehicle workshop (opens a page, built at run time)

</details>

<details>
<summary><b>TRAVEL</b> – 24 rows</summary>

**Go to**

*Teleport*

- Map waypoint › TELEPORT — *Stable*
- Map waypoint › AUTO-DRIVE — *Stable*
- Teleport on map click — *Stable*
- Undo last teleport
- Place › Place
- Place › GO
- Into the nearest vehicle
- To the other character

*Auto-drive*

- Auto-drive: cruise around — *Stable*
- Auto-drive style — *Stable*
- Auto-drive speed — *Stable*
- Stop auto-drive

*Short moves*

- Step 5 m › FORWARD
- Step 5 m › UP
- Step 5 m › DOWN
- Onto the ground ahead › Ground teleport distance — *Stable*
- Onto the ground ahead › GO — *Stable*
- No-clip (W/S, Space/Ctrl, Shift)

*Map*

- Show the whole map (fog hidden)
- Reveal the whole map — *Stable*

**Places**

*Saved positions*

- Save this position › WITH A NAME
- Save this position › QUICK
- Saved positions list (opens a page, built at run time)
- Forget a position › Position to forget
- Forget a position › FORGET

*Landmarks*

- Landmarks list (149 mission starts) (opens a page, built at run time)

</details>

<details>
<summary><b>PEOPLE</b> – 50 rows</summary>

**Nearby**

*Who*

- Select everyone nearby
- Scan radius
- Select person › AIM
- Select person › NEXT
- Select person › PREV
- Select person › SCAN
- Mark the selected person on the map

*Saved people*

- Save the selected person — *Testing*
- Saved person › Saved person
- Saved person › SPAWN — *Testing*
- Saved person › BECOME — *Testing, risky*
- Saved person › FORGET

*Commands*

- Freeze › FREEZE
- Freeze › UNFREEZE
- Commands › BRING
- Commands › GO TO
- Commands › ARM
- Commands › FLEE
- Commands › ATTACK ME
- Commands › ATTACK NEAREST
- Commands › HANDS UP
- Commands › COWER
- Commands › CLEAR
- Recruit as bodyguard — *Stable*
- Delete

**Crowd**

*How people react to you*

- Everyone ignores you
- Animals ignore me (hunting) — *Lab*
- Calm bystanders (no shocking events) — *Stable*
- Pedestrians flee

*Everyone in the radius*

- Freeze world AI › Radius
- Freeze world AI › ON — *Stable, risky*
- Everyone › HANDS UP
- Everyone › FLEE
- Everyone › FREEZE
- Everyone › CALM

**Bodyguards**

*Guards*

- Bodyguards
- Mark bodyguards on the map
- Hire guards › Guards
- Hire guards › HIRE
- Recruit › NEAREST
- Recruit › SELECTED
- Weapon set (guards)
- Guard health
- Follow me
- Ride with me
- Defend me
- Guards › ATTACK AIM
- Guards › REARM
- Guards › DISMISS
- Stand your ground (no fleeing)

**Spawn**

- Built at run time (catalogue, list or cards): see the menu.

</details>

<details>
<summary><b>WORLD</b> – 84 rows</summary>

**Time & weather**

*Time*

- Hour › +1 H
- Time of day › 07:00
- Time of day › 12:00
- Time of day › 19:00
- Time of day › 00:00
- Freeze clock
- Follow PC clock
- Game speed

*Weather*

- Weather › Weather
- Weather › APPLY
- Weather › NORMAL
- Keep this weather
- Weather widget
- Widget position
- Widget units

*Weather fix*

- Fix game weather — *Lab*
- Season — *Lab*
- Let go of stuck weather — *Lab*
- Timed weather ends properly — *Lab*
- Rain
- Wind speed
- Game weather list › Game weather list
- Game weather list › APPLY
- Panel: Weather fix — *Lab*

**City**

*Events*

- Lightning › FLASH
- Lightning › STRIKE — *Stable*
- Gravity
- Clear the area (50 m)
- Explosion ahead

*Traffic and population*

- Traffic
- Pedestrians
- Parked cars — *Lab*
- Scenario people — *Lab*
- No random trains
- No random boats

*Riot and war*

- Riot › Intensity
- Riot › ON
- Crowd (riot and war)
- Fighters may attack me
- Civil war › Size — *Lab*
- Civil war › Shelling — *Lab*
- Civil war › ON — *Lab, risky*

**Build**

*Interiors*

- Interior sets › SCAN — *Lab*
- Interior set › Interior set — *Lab*
- Interior set › ON / OFF — *Lab, risky*

*Spawned by you*

- Spawned by you › AGAIN — *Testing*
- Spawned by you › LIST
- Spawned by you › DELETE — *Lab*

*Props*

- Prop catalogue (opens a page)
- › Open the prop model catalogue

*Prop editor*

- Selected prop › Prop
- Selected prop › REFRESH
- Move (map axes) › Step
- Move (map axes) › +X
- Move (map axes) › −X
- Move (map axes) › +Y
- Move (map axes) › −Y
- Move (map axes) › UP
- Move (map axes) › DOWN
- Turn › LEFT
- Turn › RIGHT
- Turn › TILT FWD
- Turn › TILT BACK
- Turn › ROLL L
- Turn › ROLL R
- Turn › LEVEL
- Delete › THIS PROP
- Delete › ALL MINE
- Prop sets › Prop set
- Prop sets › LOAD
- Prop sets › SAVE ALL
- Prop editor page (opens a page, built at run time)

**Story**

*Characters*

- Relationship now
- Jason criminal status now
- Lucia criminal status now
- Bring the other character here
- Relationship › Relationship target
- Relationship › SET — *Stable*
- Jason's criminal status › Jason target
- Jason's criminal status › SET — *Stable*
- Lucia's criminal status › Lucia target
- Lucia's criminal status › SET — *Stable*
- Hold both criminal statuses at the targets — *Stable, risky*

*Missions*

- Freeze mission timers — *Lab, risky*
- Force mission fail — *Lab, risky*
- Panel: Story status

</details>

<details>
<summary><b>MODS</b> – pages built at run time</summary>

**MODS_BUILTIN_P**

- Built at run time (catalogue, list or cards): see the menu.

**Lua scripts**

- Built at run time (catalogue, list or cards): see the menu.

</details>

<details>
<summary><b>RESEARCH</b> – 50 rows</summary>

**Discovery**

*Logger*

- Background Discovery Logger
- Scan interval
- Scan now
- Separate animals
- Read model traits (sex, seats)
- Max. plausible distance
- Repeated after
- Validated after
- Validated needs
- Prop sweep (find props without aiming) — *Lab*

*Candidates*

- Candidate review (opens a page)
- › Review discovered models before library import

**Libraries**

*Reload*

- Library reloads › REFRESH
- Library reloads › NAMES
- Library reloads › PICTURES
- Library reloads › ALL
- Library reloads › GUESSES
- Flush catalogue to disk
- Show catalogue folder
- Prop Library: add the dictionary's props
- Reset library search
- Panel: Statistics

**Explorer**

*Probes*

- Focus meter: read — *Lab*
- Interior here: read id — *Lab*
- Log position
- Raw native diagnostics
- Run nearby-native layout probe
- Nearby buffer layout
- Set ped money field (max $65,535, not the wallet)

*Reads*

- Weather reads › WEATHERS
- Weather reads › POOLS
- Weather reads › STATE

**Signals**

*Recorder*

- Recording — *Stable*
- Sources › TRACER
- Sources › SCANS
- Sources › EVENTS
- Sources › MENU
- Sources › FAULTS
- Trace › Trace target
- Trace › For
- Trace › TYPE
- Trace › START
- Trace › COUNT
- Trace › STOP
- Clear live view
- Write log now

**Known gaps**

*Research*

- Research: friendly factions, damage proofs, police dispatch
- Blocked: cutscene skip, clothing, bank balance

*Not possible yet*

- Character height
- Radio: choose station / off
- Full object-pool scan unavailable: no verified object iterator (the sweep above covers what the rays hit)

</details>

<details>
<summary><b>SETTINGS</b> – 25 rows</summary>

**Menu**

*Panel*

- Panel colours
- Panel style
- Mini bar: keep playing while it is open

*Game pad*

- Game pad drives the menu — *Testing*

*Second keys*

- Second key of each menu key (opens a page, built at run time)

**Labs**

*Labs*

- Experimental features
- Keep Labs and spawning unlocked

*Spawning*

- Enable experimental library spawning

**System**

*Saved settings*

- Saved settings › SAVE — *Stable*
- Saved settings › LOAD — *Stable*
- Saved settings › FORGET
- Settings profile › Settings profile
- Settings profile › SAVE
- Settings profile › LOAD
- Import settings (ViceMenu_Import.ini)
- Undo the last settings change

*Updates*

- Check for updates at start
- Beta channel (pre-releases)
- Check for updates now
- Reset the session stats
- Reset all values

*Performance*

- Performance: the last minute

*Game*

- Warn when the game saves with mods on — *Stable*
- Quit game

**About**

*This build*

- Copy for bug report
- Bugs and wishes (GitHub issues)
- Versions, build, layer, log path (opens a page, built at run time)
- Diagnostic centre and rollback (opens a page, built at run time)

*Testing*

- Test list for testers (opens a page, built at run time)

*Changelog and goals*

- Changelog and goals (opens a page, built at run time)
- Goals (opens a page, built at run time)

*Credits*

- Credits & Legal (opens a page, built at run time)
- Special Thanks (opens a page, built at run time)

</details>
<!-- features:end -->

## Labs and risky rows

Rows marked **[Lab]** are experiments. They stay locked until *SETTINGS › Labs › Experimental features* is ON. Many of
them have not been confirmed in game yet; the description says what each row calls and what is known.

Rows that can change the rest of your playthrough are marked **risky**: money (wallet and bank), story status and
relationships, mission timers and mission fail, map reveal, interior sets, becoming another ped and the character
replacer, registering a personal vehicle, fitting parts without the kit check, Freeze world AI and the garage
experiment. A risky row has a red line under it, a red box in the inspector and a confirmation dialog. **Back up your save before you try them.** The garage experiment backs up the
save folder by itself before it writes.

## Roadmap and wiki

VINCØ is on its way to **1.0**, which has to run smoothly. The plan, in three priorities (quality and stability
first, then the menu, features and the Lua ecosystem, then product maturity), is in [ROADMAP.md](ROADMAP.md).

The **[wiki](https://github.com/BattleOnTheRock/VINCO/wiki)** is built from this repository (`tools/build_wiki.py`):
every menu group with each row's maturity, the [feature specifications](specs/features.toml) with acceptance criteria,
the in-game test matrix, the Lua API and the FAQ. The same pages are in [`docs/wiki`](docs/wiki/Home.md).

**Maturity**, the same everywhere: *Stable* (confirmed in game), *Released*, *Testing*, *Lab* (experimental, locked
until Labs is on) and *Known gap*; *risky* rows ask first. Each release passes `tools/release_gate.py` (tests, feature
list, specs and wiki, version, privacy), and every push is built and tested by GitHub Actions.

## Known issues and work in progress

**Known not to work**

| Row or idea | State |
|---|---|
| Weapon damage multiplier | no effect in game; a second Lab row tries another native, its effect is unknown |
| Radio station select | removed: no working native found |
| Snow | removed 2026-12-20: build 1.0.2.1 draws hail instead of snow |
| Hiding the game's HUD (health, stamina, minimap) | this build has no DISPLAY_HUD, DISPLAY_RADAR or HIDE_HUD_COMPONENT native; the minimap override had no visible effect and the minimap's own layouts only change its zoom |
| Character height | no native known; shown as unavailable |
| Night vision [Lab] | the game's own night vision effect does not start in this build (the game reports it off at once); *Vision filter › Tactical night vision* gives the look |

**Work in progress**

| Item | State |
|---|---|
| Garage expander (more cars than spots) | *Garage copy › COPY* is confirmed in game (2026-12-17, kept after saving and loading); *All garages: 10 spots* and *Garage copy › REMOVE* are Lab rows waiting for their in-game test ([docs/GARAGE-RESEARCH.md](docs/GARAGE-RESEARCH.md)) |
| Auto-rob and auto-sell vehicles | planned; needs a native trace of a robbery and a sale done by hand |
| Bone aim | planned, not started |
| Other compatibility layers | VODKA is the test layer since 2026-12-19 (CNF-Larp up to 0.5.0); Linux works through Wine / Proton with VODKA; other layers are not tested |
| Minimal second design | built 2026-12-16: *SETTINGS › Menu › Panel style › Mini bar (left)*, a small bar with 48 functions in six tabs; optional, the full screen stays the default; both designs switch at once while the menu is open |
| Online lock | planned (fair play): a module that blocks every menu function as soon as the game is in an online session |

**Done since 0.9.0** (were listed here as planned): the **update check** (opt-in, *SETTINGS › System › Updates*; see
[Privacy and safety](#privacy-and-safety)) and the **bug tracker** – [issue forms](https://github.com/BattleOnTheRock/VINCO/issues/new/choose)
for bugs, ideas, Lua mods and beta results, with labels by area and maturity. The [roadmap](ROADMAP.md) lists everything done.

**Not yet confirmed in game** (rows that work in theory and need testers): top speed with engine power, the reworked riot
and Civil war, Prop sweep, the garage experiment, Freeze mission timers, the character replacer and
Survives heavy explosions (the first version had no effect; reworked). Overall 45 rows are Lab rows and 59 rows record an
in-game confirmation; [docs/FEATURES.md](docs/FEATURES.md) shows the state of each row. Reports with the log lines are very welcome.

## How VINCØ was made

**The base.** VINCØ started from [ViceHook](https://github.com/0x000NULL/vicehook) by Ethan Aldrich, used under its
MIT licence: a working copy from the 0.3 line (the closest tagged release is
[`v0.3.2`](https://github.com/0x000NULL/vicehook/tree/v0.3.2), `10d4c35f53aa0e273ed12e2139699e6cd7b00ed9`; this
repository calls its base 0.3.4). ViceHook is a separate project; its author has no part in VINCØ. ViceHook is a C++
DLL (`ViceHook.dll`) that hooks the game's script virtual machine, calls the game's natives by their 64-bit handler
ids, loads `.asi` plugins, draws an overlay and offers a native console and tracer. VINCØ's menu is one of those
plugins (`ViceMenu.asi`). Later ViceHook parts were ported in: the native fault cutoff (0.4.0), and give weapon, the
vehicle part list, landmarks, the Lua mod host and SDL3 pads (0.7.0 to 0.9.0).

**Natives.** Names, ids and argument types come from the GTA VI NativeDB of ScriptHook VI (CC BY 4.0, included
unchanged). Rows call natives only with the argument types the NativeDB documents. Where a native's meaning is
unclear or disputed, the row says so and stays in Labs. If a native faults three times in a row, ViceHook stops calling it for
the rest of the session.

**Game functions by address.** A few rows need the game's own functions that no native exposes (wallet and bank,
part fitting, waypoint address, the garage experiment). They run on build 1.0.2.1 only, and only after the first
bytes of each function have been compared with that build; on any difference nothing is called. All calls are
wrapped in structured exception handling.

**Research.** Every method was checked against public research before it went in: other menus and SDKs of the same
build, native research databases and game-written saves. Each source is credited below with what exactly was taken.
Nothing was copied from projects whose licence does not allow it; where only a method or a fact was learned, that
is said too.

**Testing.** Every build runs 11 C++ test suites (CTest) and 4 Python contract tests: menu structure, settings,
spawn paths, the discovery pipeline, the picture atlas, the garage plan and more. New rows that use unconfirmed
natives or game functions start in Labs and leave it only after a check in game; that check is written into the
row's description.

**AI assistance.** The code was written with the help of an AI coding assistant (Claude Code). Every change was built
and tested before it went in.

## Picture and name library

The libraries show model names and pictures from a ready-made library that **comes with this repository** (about
300 MB of picture pages). The build installs it beside the menu, so you get names and pictures out of the box. The
SHA-256 of every library file is in [LIBRARY-SHA256SUMS.txt](LIBRARY-SHA256SUMS.txt).

| File | What it gives | Rebuilt by |
|---|---|---|
| `ViceHook_ModelNames.tsv` | names and classes for vehicles, peds, animals and props | `tools/names_from_reference_docs.py` |
| `ViceHook_Clothing.tsv` | the Clothing Library list | `tools/build_clothing_catalog.py` |
| `ViceHook_Workshop.tsv` | the part lists of the Weapon and Vehicle Workshops | `tools/build_workshop_data.py` |
| `ViceHook_Thumbs.tsv` + `thumbs\` | thumbnail atlas: 325 vehicles, 256 animals, 1,839 peds, 13,532 props, 70 weapons and 4,709 clothing items | `tools/build_thumb_atlas.py` (needs Pillow) |

The menu works without these files, but then shows no names, pictures or workshop parts. Rebuilding the pictures
needs the crawler caches they were taken from, which are not part of this repository
([docs/DISCOVERY-LOGGER.md](docs/DISCOVERY-LOGGER.md)). Where the names and pictures come from is listed in the next
section and in [NOTICE.md](NOTICE.md).

## Sources, licences and checksums

Checked on 2026-12-14. *Commit* is the state that was read or included (for included files, the exact source
state; otherwise the state checked last). *SHA-256* is given for every file that ships in this repository.

### Included in this repository

| Source | Licence | Version / commit | What VINCØ includes | SHA-256 of the included file |
|---|---|---|---|---|
| [ViceHook](https://github.com/0x000NULL/vicehook) – Ethan Aldrich (independent; not involved in VINCØ) | MIT | base from the 0.3 line (closest tag `v0.3.2` `10d4c35f53aa0e273ed12e2139699e6cd7b00ed9`); ported from [`v0.9.0`](https://github.com/0x000NULL/vicehook/tree/v0.9.0) `c4f35328796b0b5119c0e2b1412a7839b10870fe`; checked up to `c7bfc9596aec1202cd55a93a6403b3521b374acf`; methods from [`v0.16.0`](https://github.com/0x000NULL/vicehook/tree/v0.16.0) `b0992801087c635fb814ad86db1603e0095e791e` (added 2026-12-18: the 30 s native rescan, the dry-ground search after a teleport; the Lua API's timers, events, JSON, storage and map markers, ported from its `menu/luahost.cpp`; the Map markers example as a built-in mod, unchanged; from [`v0.18.0`](https://github.com/0x000NULL/vicehook/tree/v0.18.0) `a822b7b`, added 2026-12-19: a marker's icon, colour and size for Lua mods; the game's hint box, tips and toasts, `vh.hud`; from [`v0.26.0`](https://github.com/0x000NULL/vicehook/tree/v0.26.0) `6c3daa5fc5b0915ab527b1b29f0f45eeace92674`, added 2026-12-20: the vehicle mass method of `src/handling.cpp` for *Vehicle weight*, the save warning idea of 0.24) | the hook, loader, overlay, console, tracer, SDK and menu base; fault cutoff, give weapon, vehicle part list, landmarks, Lua host, SDL3 pads | `LICENSE` `9e8d8a269b27678d68d53ad7bc4289829d007ada86c7d6bd1e9b8234d0905013` |
| ScriptHook VI NativeDB – modpapi (the repository `github.com/modpapi/scripthook-vi` is no longer available, 404 on 2026-12-18; the included copy is unchanged) | NativeDB: CC BY 4.0 (the rest of that repository is GPL-3.0; none of it is used) | release v0.6.0, `013488cf5df54dd37fa4eea86fb6bb32750ad223` | `nativedb/db/1794606036/native_table_full.json`, unchanged, as `data/natives-1794606036.json`; `natives.h`, `native_table.inc` and `luanatives.h` are generated from it | `data/natives-1794606036.json` `d39da56e9d8fc8e50b5799d1bf8130b9c81d79a2a9a03be53afb0f5cf0cbbd88` (identical to the upstream file); `data/LICENSE-nativedb` `9ba9550ad48438d0836ddab3da480b3b69ffa0aac7b7878b5a0039e7ab429411`; `data/natives-compat-1794606036.json` (old `_0x` names, ours) `ab1ff637f008725db9b1e7cb6ebf7ae0b562886702745096195e1279f070f96e` |
| [MinHook](https://github.com/TsudaKageyu/minhook) – Tsuda Kageyu | BSD 2-Clause | tag `v1.3.3`, `9fbd087432700d73fc571118d6a9697a36443d88` (fetched at build time) | the licence text | `third_party/LICENSE-MinHook.txt` `2bfff5fa29fc5d1cb2745acfaad9d930e983f5c8dd97e0ec5735d9199cf8f416` |
| [Lua](https://www.lua.org) – PUC-Rio | MIT | 5.4.7, `lua-5.4.7.tar.gz` (downloaded at build time, checked) | the licence text | tarball `9fbf5e28ef86c69858f6d3d34eccc32e911c1a28b4120ff3e84aaa70cfbf1e30`; `third_party/LICENSE-Lua.txt` `64fdf827d7df6666b900505ff5972c533b34b93c363cf718cbba7f4e985a42d1` |
| [ragetools/vi-data](https://github.com/ragetools/vi-data) | none stated | `83e3ab27f58fd6afef54bd1ba0d0a09052468b33` | interior and entity-set names and hashes, generated into `menu/interior_sets_data.h`; the item lists behind `ViceHook_Clothing.tsv` and `ViceHook_Workshop.tsv` | `menu/interior_sets_data.h` `52a45b9836a1bedf1874636da44b2ca44854ced7c4cb96bdd699dbd68f11967d`; `ViceHook_Clothing.tsv` `e9a867df3e6e375b1a828a7ef243aa1da089bc94c8a95c0a6cac49700d7414c9`; `ViceHook_Workshop.tsv` `11ad48b75192f49f2c8e65058dedb7665e64cd2c76194a23c150778e0434dd9f` |
| [ACDevkit/Kerosene](https://github.com/ACDevkit/Kerosene) catalogs – ACDevkit and the Kerosene contributors | MIT | `v0.13.5-alpha` `82374acb6b520dece58300832f698b4c13b481c9` | `src/items_catalog.inc` and `src/weapon_mods_catalog.inc`, unchanged behind a three-line header, as `menu/kerosene_items_catalog.inc` and `menu/kerosene_weapon_mods_catalog.inc` (Give Items, Customize Weapon) | `menu/kerosene_items_catalog.inc` `b2cf570c292af66376e5c58f16f5b42f7c9c26d9f7eb26e927b22cdf7af01b34`; `menu/kerosene_weapon_mods_catalog.inc` `872c08e1c7c4a10aa763cc69551af3a856482d95c47a25fc7ce28090f83ad930` |
| [NotHGM/gta6-hash-database](https://github.com/NotHGM/gta6-hash-database) | MIT | `66a512b7943ac226c3d1a6764b65f2f2eeac1410` | model names, in `data/reference/nothgm/` and `ViceHook_ModelNames.tsv` | `data/reference/nothgm/game_data.tsv` `8c161671be5f908231b8d793d689f33f366aec8be292931cf97cfc717afacc16`; `vehicles.tsv` `f3cbfe65646c58228d9b2a3e10129a48bd917b20cc5f7498e67705a613820042`; `LICENSE` `43253d29d36476ef58db6e0d9fd41bc330fe60dda7a5fd8e9075a08cfe382853`; `ViceHook_ModelNames.tsv` `56503d5740e6153fbbe0b03730cc67a4e307a2325b42d930a82d899cace75b0a` |
| six.mics.dev, gta6.house | none stated | crawled 2026-12-08 to 2026-12-14 | vehicle, ped, animal, prop and weapon preview pictures in `thumbs/`; model classes | `ViceHook_Thumbs.tsv` `f63837210aa493b0cd9c87d593b6bc97a5836ba83745ff4dfa346fab587069d7`; every picture page in `LIBRARY-SHA256SUMS.txt` |
| viced.gg (WAN Interactive Network), gtafits.com (Akrew) | free use with credit (cleared 2026-12-12) | crawled 2026-12-12 to 2026-12-14 | clothing product pictures in `thumbs/` | see `LIBRARY-SHA256SUMS.txt` |
| SixStarMods wiki | none stated | read 2026-12-09 | model names and classes in `ViceHook_ModelNames.tsv` | see above |
| VINCØ's own widget art | MIT (part of VINCØ) | rendered 2026-12-19, navigation art added 2026-12-20, by `tools/gen_speedo_atlas.py` (no outside images) | `assets/brand/VINCO_Speedo.png`: speedometer dial, ring, pills, the weather panel and the navigation banner (capsule, badge, turn symbols, arrows) | `a9f1586be57de3fe…` |

### Methods and facts learned (no code copied unless stated)

| Source | Licence | Commit checked | What VINCØ took |
|---|---|---|---|
| [oakboat/gta6master](https://github.com/oakboat/gta6master) | MIT | `c003f0b8ef4bc71f987f0e8abea27a083e6603df` | wallet and balance functions, ownership and story calls of the same build |
| [ACDevkit/Kerosene](https://github.com/ACDevkit/Kerosene) | MIT | `9bdbe08`, `ed2c061` (0.12.1), [`v0.13.5-alpha`](https://github.com/ACDevkit/Kerosene/tree/v0.13.5-alpha) `82374acb6b520dece58300832f698b4c13b481c9` | weather names and force method, banking, six-star wanted level, guard combat settings, teleport method, ped names (`data/peds.txt`); from 0.13.5 (2026-12-18): the item and weapon-part catalogs (copied unchanged, see *Included*), the weapon-part booking (Maxello1's add request, PR #122), Fix Game Weather, the auto-drive road-node and stuck handling (akarakalp's PR #94); fast health regeneration (SixEyedVixen's PR #68) and the police siren's four parts (Gamen0ut's PR #70); from 2026-12-19: Training Levels (Daniel210191's PR #134, codeApe-7's PR #160, Syarx's PR #100); from [`v0.14.0-alpha`](https://github.com/ACDevkit/Kerosene/tree/v0.14.0-alpha) `393e2f66fbe7aab462365ffdacbc9ae8e5fdb746` (2026-12-20): the default movement profile for Run indoors, auto-drive along the GPS route (D-E-N-U's PR #229, chendaleiQ's PR #181) |
| [Dev-gu/Riptide](https://github.com/Dev-gu/Riptide) (fork of Kerosene) | MIT | `87bacf7` (1.8.0) | prop names (`data/props.txt`), Superhuman blast, weapon give method for other people |
| [afkarxyz VicePreviews](https://github.com/afkarxyz/vicehook/releases/tag/VicePreviews) | none stated | SHA-256 `0e4b805f…` read 2026-12-16 | 188 prop pictures in `thumbs/` that no other source had |
| [KillianG/gta6-mod-sdk](https://github.com/KillianG/gta6-mod-sdk) | MIT | `f2386b29371d018e0b5a1eb479a899b830a5a404` | cash, bank and stash getters; the map's waypoint address |
| [sn7d/Cookie-Trainer](https://github.com/sn7d/Cookie-Trainer) | MIT | `9cd6ac6cf347831d121271c50e832581719cc9b7` | people and bodyguard commands, control ids and layout, impact-effect probe |
| [letilav0/VISE](https://github.com/letilav0/VISE) | MIT | `81f76bf3e4a48b5b092cae2b6a53da9c9bdb5ca2`, `v0.8.0` `0674cd579013902af0fc9668b1a75a1f4f7d2f48`, `v0.9.0` `67ddc83d2fb10d6a43e71c4c5e5bd8ace34ad308`, `v0.9.1` `902c9f34a6e2c81c10f8800f813177667c6a75e6` | from 0.9.1 (2026-12-20): Quit game, the save-in-progress native, the story natives of Story meters; research notes: ped spawn arguments, vehicle mods, inventory model, fire-ammo bit; `SET_MINIMAP_HIDE_FOW` (bool) for *Show the whole map*; the hint box method (through ViceHook 0.18, 2026-12-19); its own notes on weapon-wheel items and phone contacts, read for the decision to leave them out; the explosion tags of 1.0.2.1 (`docs/re-deep`, 2026-12-19: shelling, explosive ammo and impact); the cruise control method of `vehicle_cruise_control.luau` (eased `SET_VEHICLE_FORWARD_SPEED` on all wheels) for the built-in mod and the speedometer's cruise control; vehicle health in 0..1 in this build (re-deep) for the repair arc |
| [ragetools/vi-natives](https://github.com/ragetools/vi-natives) | none stated | `a8b349159fd28da7a86da203204b39dc5d92173c` | native research: e.g. the player move-speed multiplier `0x80F03F9F84F9BF26`, the walk cap `0x213B0A1D34B279B2`, item-set and shape-test natives |
| [a0yark/LeonidaX](https://github.com/a0yark/LeonidaX) | MIT | `38edc12c5ec020cab52e5e5ad68740b849c35814` | `REGISTER_PLAYER_VEHICLE`, `SET_VEHICLE_OWNER_PED`, tracker item hashes |
| [ghstace/ghst-trainer](https://github.com/ghstace/ghst-trainer) | GPL-3.0 | `f647749cc4e4aa45eaa61b8e26f0c909a6fc9436` | in-game confirmation of the waypoint teleport and clean-vehicle methods (facts only) |
| [erfet/VI-FirstPerson](https://github.com/erfet/VI-FirstPerson) | MIT (Copyright (c) 2026 erfet) | `03f6642eb56f451c82c8cfc786a1d00aeb2bbd31` | the field-of-view method: the camera's view-angle store at `0x053AFAC5`, the final-view getter at `0x053D3CD0`, widening only the final frame in tangent space and skipping values it just returned. VINCØ's own stub (`menu/fov_stub.asm`) and filter |
| [ChuangHoward902/gta6-fov-wheel](https://github.com/ChuangHoward902/gta6-fov-wheel) | MIT (Copyright (c) 2026 first_person_native contributors) | `83a740dc494e18d5239c8b00f86bbb634b4fffed` | the same field-of-view method (cross-check of the addresses and the lens scaling); nothing copied |
| [VODKA](https://github.com/skuza-oss/vodka) by skuza | GPL-3.0 | v0.8.1 `da4549a` | facts only, no code (2026-12-19): the game's pause and menu flags and its HUD table (pause and shop menu), the weather state (the two types being blended and how far), the parked-car and scenario-people density getters, the weather patch it shares with Kerosene's fix |
| [NotHGM/save-garage](https://github.com/NotHGM/save-garage) | GPL-3.0 | `4232e85db6fc4a2ecd35e8611f61f68902dd7c8b`, `81bd97797038f153862b645191b6e7fe57ac8841` (1.64.0) | data reference only: money box sizes and garage items seen in game-written saves; the report that a boost crashes the game on the Pumper and the wheelchair (facts only, our own check) |
| **worldsmith by worldsmithh** and the worldsmith contributors, as used in [Raxu14/palmline](https://github.com/Raxu14/palmline) | GPL-3.0 | palmline `c7b2a49bac5f595aff21534689c222f180fcd876` | the method of the garage experiment: the game's inventory transaction (addresses, argument order), the item map and item layout, garage size from the `garage_0N` item. VINCØ's own code; credited as worldsmith's notice asks |
| [mikakod/MKTrainerVI](https://github.com/mikakod/MKTrainerVI) | GPL-3.0 | `ed568e7ba4f5536f6b1f2d1bb2f9c46d1233cc2a` | read for the garage research only; nothing taken |
| FearLess "GTA VI (Victory)" cheat table | none stated | – | natives and values compared for many rows |
| hexm.net NativeDB | none stated | – | checks of native names, stack slots and script-literal arguments |
| [bizkut/OpenLeonidaLoader](https://github.com/bizkut/OpenLeonidaLoader) | none stated | – | cross-references only |
| [Lechefdev/chiev-vi](https://github.com/Lechefdev/chiev-vi) | GPL-3.0 | – | cross-references only |
| [DurtyFree/gta-vi-data-dumps](https://github.com/DurtyFree/gta-vi-data-dumps) | none stated | – | cross-references only |
| KLVS and Z-ROX (Modmee) | none stated | – | the body-shape method (Player › Body shape) |

### Runtime (not included)

| Project | Licence | |
|---|---|---|
| [VODKA](https://github.com/skuza-oss/vodka) by skuza | GPL-3.0 | the compatibility layer VINCØ is tested and developed on since 2026-12-19 (checked at release v0.8.1, `da4549a`); facts only, no code taken |
| CNF-Larp / larpcity/larp | GPL-3.0 | the compatibility layer VINCØ was tested on up to 0.5.0 (larpcity checked at `4009a7ec8669b5451444193997129c3048fe9286`; blocked on GitHub since 2026-12-15) |
| VIctory and its forks | – | other compatibility layers (not tested with VINCØ) |

## Privacy and safety

- **One opt-in network access, nothing else.** Since 0.9.0 the menu has an **update check**, its only network
  code. It is **off by default**: only with *Check for updates at start* switched on, or when you press *Check for
  updates now* (*SETTINGS › System › Updates*), does it make one HTTPS request to GitHub's public release list of
  VINCØ (`api.github.com/repos/BattleOnTheRock/VINCO/releases`). The request carries no data about you or your PC –
  a plain GET with the generic name `VINCO-update-check`; like every web request, GitHub sees your IP address. It
  reads only the version names, never downloads or installs anything, and the result goes into the log. There is
  **no telemetry**: logs and reports leave your PC only when you copy them yourself. `ViceHook.dll` has no network
  code. Only the build goes online: it downloads its two libraries (MinHook from GitHub, Lua from
  lua.org), the setup script checks that github.com can be reached, and it installs tools with `winget` only after
  you type *Y*.
- **No personal data.** VINCØ reads the game's memory and its own files beside the menu; it does not read your
  documents, accounts or other programs. Logs record game and menu events, not your Windows user name or folders.
  *Copy for bug report* gives only versions, the game build, the layer's file name and the log's file name.
- **Everything stays on your PC.** Logs, settings, discovery lists and the save backups of the garage experiment
  (`saves.before-vinco-garage-<time>` beside your save folder) are written locally and never sent anywhere. The
  clipboard is only written when you click *Copy*.
- **Plugins and Lua mods.** Lua mods run in a sandbox: no `io`, `os.execute`, `package`, `require` or `debug`, files
  only in their own folder, and an instruction and memory limit. `.asi` plugins are native code with full access:
  install only plugins you trust.

## Logs and troubleshooting

Every game start writes a new set of logs to `<mods folder>\ViceLogs\`, named with the start time:
`ViceHook_<date>_<time>.log`, `ViceConsole_…`, `ViceHook_Discovery_…`. Look there first if something does not work,
and attach the newest `ViceHook_…log` to an issue **[here](https://github.com/BattleOnTheRock/VINCO/issues)** (not at ViceHook). *SETTINGS › About › Copy for bug
report* puts the versions, game build and layer on the clipboard.

- **The menu does not open:** check that `ViceHook.dll` and `ViceMenu.asi` are both in the mods folder, and that
  *SETTINGS › About* (or the log) shows game build 1794606036.
- **A row does nothing:** many [Lab] rows are untested; the log line of the row says what the game answered.
- **A native faulted:** ViceHook catches the fault and stops calling that native after three faults in a row for
  the rest of the session. The log names the native.

## Building by hand and tests

Requirements: Windows 10/11 x64, Visual Studio 2022 or newer (or Build Tools 2022) with *Desktop development with C++*,
CMake 3.21+, Git (MinHook is fetched at configure time; Lua 5.4.7 is downloaded and checked by SHA-256), and
Python 3 for the Python checks.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/build-windows.ps1
```

or double-click `build-windows.bat`. The script configures, builds (Release), runs the plugin reload test and the
CTest suite, and installs to `package\` (`package\bin` holds the drop-in files, `package\SDK` the plugin SDK). Each
run writes `logs\build-<date>-<time>-<pid>.log`; `OPEN-LATEST-LOG.bat` opens the newest one.

Python checks (no game needed):

```powershell
python -I tests/ui_contract_test.py .
python -I tests/source_sanity.py .
python -I tests/model_names_test.py .
python -I tests/thumb_atlas_files_test.py .
```

Gallery: `python -P -E tools/render_gallery.py --library-data <your mods folder>` renders every page with
`pagerender.exe` (built with the rest; a stand-in `ViceHook.dll` that runs the real `ViceMenu.asi` without the game)
and rewrites the gallery above. It needs Pillow (`pip install --user pillow`) and copies only the libraries' model
lists from the mods folder, never settings or saved positions.

Release zip: `python -I tools/make_release.py --version <x.y.z> --out <folder outside the repository>` packs
`package\bin` and the licence files into `VINCO-<x.y.z>-win64.zip` with `SHA256SUMS.txt` and the release notes.

Plugin authors: the SDK is in `sdk/inc` (C++), the Lua API in [docs/lua-api.md](docs/lua-api.md), two Lua
examples in `examples/` and the built-in mods in `mods-builtin/scripts/`. Contributions: see [CONTRIBUTING.md](CONTRIBUTING.md).

## Special thanks

- **To cyberleak** – none of this would exist without you. Thank you for opening the door.
- **To every GitHub creator and contributor** – the reverse engineers, native hunters, tool builders, testers and
  everyone who shared research, dumps, scripts and fixes in the open. Every menu row in VINCØ stands on work you
  published for free.
- **To all the keyboard pirates out there** – everyone who helped, tested, reported bugs and kept digging when
  things broke.
- **No paywalls, no gatekeepers, no exclusives** – just people sharing what they know.

## Forks and redistribution

Forks are welcome. Please keep the licence and credit notices ([LICENSE](LICENSE), [NOTICE.md](NOTICE.md)) with your
copy, say clearly that it is a modified version, and send bug reports about your version to your own repository, not
here. Code for this repository goes through an [issue](https://github.com/BattleOnTheRock/VINCO/issues) first
([CONTRIBUTING.md](CONTRIBUTING.md)).

## Security

Security problems are reported privately, never as a public issue: see [SECURITY.md](SECURITY.md).

## Licence and legal

- The code is under the **MIT licence** ([LICENSE](LICENSE), Copyright (c) 2026 Ethan Aldrich). Third-party parts
  keep their own licences ([NOTICE.md](NOTICE.md)).
- **All rights to the game belong to Rockstar Games and Take-Two Interactive**: Grand Theft Auto, GTA VI,
  Vice City, Leonida and all game code, data, models, names, images and trademarks.
- **Free software – no sale.** VINCØ is given away free of charge, and its authors do not want it sold, bundled with
  paid products or put behind paid access, keys or downloads. If you paid for VINCØ, you were deceived: report the
  seller. Note the limit: the MIT licence itself allows copies of the code to be sold, as long as the copyright and
  licence notice stay with them. The game's content, names and pictures belong to their rights holders, and
  selling them without consent can be copyright infringement (Germany: §§ 97, 106, 108a UrhG; EU: Directive
  2004/48/EC). Details: [docs/LEGAL.md](docs/LEGAL.md).
- Provided as is, without warranty of any kind. Modifying the game can break saves or violate the game's terms of
  service. This notice is not legal advice.
