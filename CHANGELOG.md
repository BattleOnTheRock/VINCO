# Changelog

Changes of VINCØ on top of its ViceHook base (see the README, *How VINCØ was made*), newest first. The same list is in the menu on
*SYSTEM › Settings › Changelog*. [Lab] = experimental row, locked until Labs is ON.

- **2026-12-14** – First public release (0.3.4): source, picture and name library, and a prebuilt download on GitHub Releases with SHA-256 checksums. Gallery of every menu page on the main page.
- **2026-12-14** – Garage experiment [Lab, risky]: Driving › My vehicles: list garages and cars, copy a car into a spot beyond its garage's limit, and undo. Uses the game's own inventory transaction (method of worldsmith by worldsmithh); the save folder is backed up before every write.
- **2026-12-14** – NativeDB v0.6.0, picture library in the repository: Native names from ScriptHook VI v0.6.0 (224 natives named: Bink movies, sprites, map entities, async spawns, UI bindings); the old `_0x` names stay as aliases, so older C++ and Lua mods still build. The picture and name library now ships with the repository; 32 new pictures (props, clothing, peds, an animal and a vehicle).
- **2026-12-14** – Prop sweep [Lab]: props without aiming: The Discovery Logger only found props you aimed at (about 1 prop per 100 cars and people). Now 24 rays around you record every object they hit on each scan.
- **2026-12-14** – Repository: SETUP-AND-BUILD.bat (PC and tool check, optional installs via winget, build, tests, copy into `mods\`), README, NOTICE with full MinHook and Lua licences, generated feature list (docs/FEATURES.md). Waypoint teleport waits for the collision before it probes for ground (a fault there blocked the probe for the whole session).
- **2026-12-14** – Fast run uses the game's speed multiplier; Run indoors [Lab]: Fast run only bent the animation in game. It now uses the game's own player move-speed multiplier. New Lab row Run indoors lifts the walking limit in apartments.
- **2026-12-13** – Weapon sets, add all clothes, UK English: Weapon sets are now given the game's way, weapon by weapon (the game ignored its cheat collections for your character). Clothing Library: ADD ALL SHOWN adds every shown item that is for you. Teleport: the three unnamed position slots made way for Saved Positions. Speeds in mph; menu text in UK English.
- **2026-12-13** – From ViceHook 0.7-0.9: New pages: Saved Positions (named, unlimited), Landmarks (149 mission starts), Prop Editor (move, turn, sets), Saved Cars (whole part list, exact copy), Give Weapon (117, the game's own way), Menu Keys (second keys: arrows, Enter, Backspace), About (copy for bug report). Sidebar: new ARSENAL, TRAVEL and TOOLS groups. ViceHook.dll: native fault cutoff, giveWeapon, vehicle parts. Presses during a long action no longer run it again; ViceMenu_Settings.ini is read again when changed on disk. Needs the new ViceHook.dll.
- **2026-12-12** – Freeze mission timers [Lab]: Story & Relationships: ViceHook stops the clock the game's scripts read, so mission countdowns stand still. Needs the new ViceHook.dll.
- **2026-12-12** – Fast run really runs faster: Run speed had no effect in game: the move rate override alone does not change the speed. Fast run now sets the velocity while you run or sprint on foot.
- **2026-12-12** – Animals ignore me (hunting) [Lab]: Wanted & Police > People around you: animals within 60 m stop fleeing from you and do not attack you.
- **2026-12-12** – CREDITS in the sidebar, menu in the pause menu: Credits & Legal and Special Thanks moved to their own sidebar entry (CREDITS). ViceHook keeps ticking when the game's frame counter stops in the pause menu, so the menu should open and work there too (check in game).
- **2026-12-12** – Clothing Library: add to wardrobe [Lab]: The inspector has ADD TO WARDROBE [Lab]: the game's own add-items call that Wallet cash uses, with the clothing item id. Only for the character the item is for, two clicks, never twice; the owned count is checked after 1.5 s.
- **2026-12-12** – People Nearby and Bodyguards out of Labs, clothing pictures: Confirmed in game: every People Nearby and Bodyguards row works without Labs now (Freeze world AI stays a Lab row). The Clothing Library shows the first real product pictures (viced.gg, GTA Fits; see Credits).
- **2026-12-12** – Home tabs, guards stand their ground, select everyone: Home now shows its tabs, so Credits & Legal and Special Thanks can be opened. Bodyguards get a Stand your ground row against running from the police. People Nearby: Select everyone nearby sends every person command to the whole crowd in the scan radius.
- **2026-12-11** – Garage slots: read limits [Lab]: Driving > My vehicles: a read-only Lab row asks the item database how many vehicles fit in the garage items garage_01/02/03 (docs/GARAGE-RESEARCH.md). First step towards a garage-slot expander; nothing is changed. The Register row now says that its native's name is disputed.
- **2026-12-11** – Clothing Library: New tab People > Clothing Library: 4,831 clothing items of the game in 33 categories (glasses, crop tops, tank tops, shoes, hats, jewellery, swimwear and more) with search, cards and an inspector (colour, price, Jason/Lucia). Data: ViceHook_Clothing.tsv beside the menu, made by tools/build_clothing_catalog.py from the local vi-data items.json. Cards show the item's colour until atlas pictures (type 'clothing') exist. Catalogue only.
- **2026-12-11** – Phone guard, aim memory, My vehicles: Become the person: the menu remembers the last person you aimed at for 30 s (aim, open the menu, pick the row). New 'Block the phone while borrowed' (default ON): the d-pad-up keys from controls.ini and the pad's d-pad up are kept from the game while you play a borrowed ped - the phone crashed the game there (new ViceHook.dll export blockGameKey). Hulk form: undo row. Out of Labs (confirmed): Shockwave now and radius, Infinite focus (slot 0), emotes. Driving > My vehicles: the menu's own list of your vehicles with spawn, add, remove and an optional auto-add [Lab]. Character replacer stays Lab: works, not tested enough.
- **2026-12-11** – Test list: out of Labs, fixes, new rows: Out of Labs (confirmed in game): infinite underwater breath, Clean player, Become the person you aim at, Back to my character, criminal status hold, explosive and fire ammo cheats, Impact effect (teleport/delete/force gun). Become the person: new option 'Return on arrest or death'; never open the phone while borrowed. Weapon set: the inventory is checked 2 s later and the message names the new weapons (or none). Shockwave: the message says how many people and vehicles the scan found. New [Lab]: Infinite focus (+ slot), Character replacer for Jason and Lucia (e.g. Lucia as Mandy, re-applied after load/cutscene/arrest). Character height: no native known, shown as unavailable.
- **2026-12-11** – Special Thanks: New page Home > Special Thanks: a thank-you to cyberleak, the GitHub creators and contributors and the community that tested and dug along.
- **2026-12-11** – Rebrand: VINCØ: ViceMenu is now VINCØ - a ViceHook inspired Modmenu, with its own logo in the header (VINCO_Logo.png beside ViceHook.dll). New page Home > Credits & Legal: the projects VINCØ draws on, the rights of Rockstar Games / Take-Two, and the free-software notice (no sale, legal references). File names (ViceHook.dll, ViceMenu.asi, ViceLogs, ini files) stay unchanged so saved settings and logs keep working.
- **2026-12-11** – Freeze world AI: People Nearby has a Freeze world AI switch (Lab, risky): people around you stand still and stop reacting, cars with a driver (race opponents too) are frozen; OFF releases them. There is no mission timer stop: the timers live inside each mission script.
- **2026-12-11** – Softer panel look: Rounded corners on rows, buttons, chips, cards and windows; the selected row has a soft outline and an accent bar; 8 px between rows; the inspector shows state, LAB, RISKY and confirm as chips. Key hints use one style (keys in capitals, separated by a dot) and all texts use US spelling; saved settings of renamed rows still load.
- **2026-12-11** – Freecam, auto-drive, body shape, sections: Lab rows from other trainers: Freecam, Ghost observer and Wide field of view (Display), Auto-drive (Driving), Shockwave, Stomp on landing, playing as another ped and Hulk form, Body shape (Player), criminal status hold and Force mission fail (Story), map blips (People). Lists now have section headings and sorted rows; the dashboard has People Nearby; the two 'Infinite fuel' rows have distinct names.
- **2026-12-11** – People Nearby, Bodyguards, impact effects: New group PEOPLE: pick a person near you (scan, next, aimed) and freeze, bring, arm, make them flee, attack, put their hands up or delete them; riot and crowd actions; recruit people as bodyguards that follow, ride and defend you [Lab]. Weapons: impact effect (explosive, incendiary, teleport, delete, force gun) [Lab]. Teleport: undo last teleport. Template: Cookie Trainer / Kerosene (MIT), natives and arguments as checked there.
- **2026-12-11** – Weapon and Vehicle Workshop: New tabs under GARAGE. Vehicle Workshop: 11,462 mod items in 127 categories from ragetools/vi-data, fitted with the confirmed install native; optional force fit without the kit check [Lab]. Weapon Workshop: 1,710 attachments for 42 weapons from the weapons' own part slots, plus 501 finishes [Lab].
- **2026-12-11** – Panel colours, cursor fix, settings: Dark / Light / High contrast panel. Fixed: the mouse cursor could stay on the game image after closing the panel (until Alt+Tab). New: save settings, keep Labs and spawning unlocked across restarts, reset all values.
- **2026-12-11** – Smoother lists, bigger catalogues: Panel repaints up to 60 per second (30 on slow machines), 12 picture pages kept in memory. 19,202 model names (17k props with categories and a category filter), more pictures incl. the taser. New rows [Lab] from vi-natives / VISE / Kerosene research: fuel and nitrous, interior colour, ammo cheats, six stars, wanted lock.
- **2026-12-09** – Full review, Hangar classes, props: Every function re-checked; Hangar grouped by class; props addable from the dictionary; story read-outs and duplicate log lines fixed; bank deposit [Lab].
- **2026-12-08** – Control Centre redesign, confirmed rows: New hub layout; confirmed in game and taken out of Labs: calm bystanders, infinite reserve ammo, kill engine, no gravity, clean / register / hotwire vehicle, install upgrade, ground teleport. Logs per run in ViceLogs, left-click guard, spawned NPCs/animals made visible, radio rows that called a weapon native switched off.

## Earlier changes (2026-12-07 to 2026-12-09)


### Hangar by class, props findable
- Vehicle Hangar: new "Class" filter block (next / previous / all classes); the list is sorted by the
  game's class order, then by name.
- Vehicle classes come from the game's own class slots (321 of 324 vehicles); a class is only taken when
  the 32-bit hash equals joaat(model name). New class tokens: helicopter, plane, sportsclassic, utility,
  commercial, industrial, trailer, train.
- An empty Prop Library now offers **ADD KNOWN PROPS FROM DICTIONARY** (click only, never automatic).
- NPC and animal spawning confirmed working in game.

### Full review of every function
- All 204 natives the menu calls cross-checked (name, stack slots, script-literal arguments).
- Fixed: the radio "next station / off" rows called a weapon-component native; both rows are disabled.
- Fixed: "Indestructible" / "Invisible vehicle" and engine [Lab] flags stayed on an abandoned vehicle;
  state is now tracked per vehicle and per flag and restored on exit, vehicle change or OFF.
- Fixed: the weapon damage multiplier stayed on NPCs (tracked list, reset on OFF or weapon change).
- Fixed: "Snow Off" left the rain weather locked and cleared wind and vision filter.
- Fixed: police dispatch block survived Labs OFF during a loading screen.
- Removed a duplicate, unlocked "Next radio track" row; fixed a stale row-index description bug,
  `std::clamp` on an empty interior option list, and the selftest leaving god mode on.
- Log file names in UI texts now point to `ViceLogs/…_<date>_<time>.log` (ViceHook.dll changed).

### Invisible spawns, wrong player-model native
- Spawned peds/animals that exist but are invisible get `SET_ENTITY_VISIBLE(e, TRUE)`; result logged.
- "Player model: copy" disabled: 0x895CEAF912BFC7FF is not `SET_PLAYER_MODEL`; no native is called.

### Per-run logs
- Every game start writes its own logs to `mods\ViceLogs\` (`ViceHook_`, `ViceConsole_`, `ViceTrace_`,
  `ViceHook_Signals_`, `ViceHook_Discovery_` + start date/time); new export `getRunLogPath`.
- Per-run size limits: Signals 32 MB (then `.1.log`), Discovery 16 MB.
- "Left click does not accelerate" is now a normal row, ON by default.

### Test report and mod logs
- New ViceHook input flag `VH_BLOCK_LEFT_CLICK` (8) and the Driving row "Left click does not
  accelerate" (Larp maps the left mouse button to the right trigger).
- "Survives heavy explosions" [Lab]: all eight proof bits (old mask restored on OFF), petrol tank
  damage and fires disabled.
- "Register as personal vehicle" uses the real player index and logs the result.
- Spawned entities become mission entities; existence, visibility, distance and model are logged
  right away and after 2 s.
- Discovery Logger: "Prop Library: add the dictionary's props"; tracer buttons switch recording on.
- Dictionary names are back-filled into candidates on reload and on every candidate action.

### Research update
- Radio diagnostics and [Lab] "Radio: skip forward"; [Lab] "Weapon damage (alt native)".
- New warning level for rows that can change the playthrough (red sub-line, inspector box, confirm
  dialog): register vehicle, map reveal, cash, bank deposits, relationship, criminal status, player model.
- [Lab] NPC melee damage, focus meter read, interior id read, player model copy.
- [Lab] Emotes: 25 scenarios played in place, with read-back.
- [Lab] Interior entity sets: scan the current interior, list and toggle its entity sets (table generated from ragetools/vi-data).

### Feedback from the game
- Rows confirmed in game moved out of Labs (calm bystanders, infinite reserve ammo, kill engine,
  no gravity, clean / register vehicle, hotwire, upgrades, ground teleport, map reveal, relationship,
  criminal status).
- Mouse wheel: every notch moves the view by exactly one row; partial deltas are accumulated.
- Weapon damage multiplier is also applied to the aimed ped; radio retries on the player ped.
- Weapon Library, Discovery Center and libraries show thumbnails from the thumbnail atlas.
