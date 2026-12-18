# Changelog

Changes of VINCØ on top of its ViceHook base (see the README, *How VINCØ was made*), newest first. The same list is in the menu on
*SYSTEM › Settings › Changelog*. [Lab] = experimental row, locked until Labs is ON.

- **2026-12-18** – Release 0.4.1: the second key to open the menu (below) and VODKA partly confirmed as a layer (a user's log shows VINCØ loads and runs on it; further tests are in progress).
- **2026-12-18** – Second key to open the menu: *SYSTEM › Menu Keys › Open / close menu* takes any free key that opens and closes the menu too, also while it is closed; F4 keeps working. Saved in `ViceMenu_Keys.ini`, works at once (asked for in issue #2). In-game check open.
- **2026-12-18** – Release 0.4.0: everything since 0.3.4 below, as source and as a prebuilt download on GitHub Releases with SHA-256 checksums.
- **2026-12-18** – Give items, customize weapons, weather fix: New pages *Arsenal › Give Items* (1,627 items of the game's catalog: STAKS cards, treasures, magazines, food, boosts, tools; with a count) and *Arsenal › Customize Weapon* (parts, finishes and camos of the gun in your hands, booked into the gun with the game's own inventory transaction and fitted). *World › Weather › Fix game weather* [Lab]: the season follows your story, weather a mission left forced goes back to the cycle, timed weather ends as the script asked. Methods and catalogs: Kerosene 0.13.5 (MIT). In-game check open.
- **2026-12-18** – Teleport, map, nitro, auto-drive: A teleport into water lands on the nearest dry ground within 150 m (not when you sit in a boat; method: ViceHook 0.16). New switch *Show the whole map* (fog hidden while on, nothing saved; native from VISE). No nitro or KERS on the Pumper and the wheelchair: a boost there crashes the game when the vehicle is called (reported to Save Garage). Auto-drive heads for the road nearest the waypoint, slows down on the last 80 m and gets going again when it stands still (method: Kerosene). ViceHook.dll keeps looking for late native handlers for up to 30 s (ViceHook 0.16). Needs the new ViceHook.dll for that part. In-game check open.
- **2026-12-17** – All garages: 10 spots [Lab, risky]: one switch instead of five test rows. The game has a 10-spot garage of its own (`garage_10`) that it does not use; every garage you own becomes one, with its cars left in place, and the count of spots follows. Remembered, and done again after each load. Removed: read limits, the copy beyond the limit and its undo, enlarge to 3 spots, the separate count switch. Choosing, copying and listing cars left Labs. In-game check open.
- **2026-12-17** – Garages: the new spots come back by themselves [Lab]: "13/17" and registering more cars are confirmed in game. The switch is now remembered, and the spots are added again after each start and each load. The automatic part is not yet tested in game.
- **2026-12-17** – Garages: the game counts the new spots [Lab, risky]: Enlarged garages did not raise the second number of "13/13 vehicles stored". It comes from a fixed list of spots per property. The new row adds the missing spots to that list, live and only in memory; OFF puts the game's list back. In-game check open.
- **2026-12-17** – Garages: choose car and garage [Lab]: *Garage: car* and *Garage: garage* list your saved cars by name and your garages; copying and enlarging use them. New row *remove the chosen copy* (only while an exact copy is parked elsewhere). Enlarging is confirmed in game: the spots stay after saving and loading. The list row shows the sums of cars and spots to compare with the game's own count. In-game check of the new rows open.
- **2026-12-17** – Enlarge a garage to 3 spots [Lab, risky]: The garage experiment has a result: a car copied into a free spot stays with its parts, a car beyond the limit does not. The new row replaces the garage item of an empty garage by the 3-spot one that the penthouse uses, checks each step and puts the old one back when the game refuses. *Copy a car into a free spot* now prefers garages you drive into over safehouse parking. In-game check open.
- **2026-12-17** – Garage experiment without the stutter [Lab]: After copying a car, the search for it in the inventory held the game for about 2.4 s at a time, for over a minute, because every read asked the system about the memory region first. It reads in blocks now and stops after 2 s. The log and a message say whether the game kept the car. New row *copy a car into a free spot* as the control for the limit. In-game check open.
- **2026-12-17** – Mini bar: drive on while it is open: The game keeps your controls while the bar is open; this is the default now, also with a saved old setting, and a confirm question no longer takes the wheel away. NUM 7 and NUM 9 change the tab, NUM 5 runs the row. Cause of the dead NUM 5: with NumLock off or Shift held Windows reports the numpad as other keys. They work now (in the full menu NUM 9 and NUM 3 then change the group, as Page Up and Page Down), and NUM 0 no longer reloads the plugins then. Needs the new ViceHook.dll. In-game check open.
- **2026-12-17** – Riot and Civil war fight properly: Every fighter got a new random opponent every one to two seconds, up to 120 m away, so no fight was ever finished. Now everybody keeps an opponent close by until that one is down or out of reach, joins one after the other from you outwards, and waits for the gun; who does not join runs away. Intensity works for both modes. Civil war [Lab]: police and tactical units against armed rebels, squads of three to five arrive out of your view for the weaker side, new size All-out war (48 troops). In-game check open.
- **2026-12-17** – Requests without waiting: ViceHook.dll has giveWeaponStart, spawnPedStart and asyncState. Arming a crowd held up everything else in the menu for 0.1 s per person. Needs the new ViceHook.dll; with an older one the menu uses the waiting calls.
- **2026-12-17** – Out of Labs: Confirmed in game: Deposit to bank, Fill body armour and Infinite body armour, Run indoors, Body shape, Auto-drive to the waypoint with style and speed, Lightning. They work without Labs and stay on when Labs goes OFF. Cruise around stays a Lab row.
- **2026-12-17** – Fast run keeps to the chosen speed: x2.5 reached 24.9 m/s instead of 17.5 (log of 2026-12-17); the push now eases off above the target. In-game check open.
- **2026-12-16** – Riot intensity and Civil war: Riot has four levels that switch during a riot (fists, armed as before, heavy weapons, total chaos). Civil war [Lab, risky]: police, tactical units and every third person fight armed rebels around you; three sizes (10, 20, 32 troops created by the menu) and optional shelling. Turning it OFF removes the troops. In-game check open.
- **2026-12-16** – Up to 20 bodyguards: The limit was 7, the size of the game's own group. The others now follow by order. Crowds are armed several at a time instead of one after the other. In-game check open.
- **2026-12-16** – Fast run and Run indoors [Lab]: Fast run carries you with a force that is adjusted until the speed fits (method: Kerosene), new steps x4 and x5. Run indoors holds the game at a sprint while Shift is down and pushes if it still walks; lifting the limit alone had no effect. The log says what was reached. In-game check open.
- **2026-12-16** – Body shape without the frame drops [Lab]: Every slider read asked the system about the memory region first, about a hundred times a frame. The reads are direct now, the list of controls is kept, and the whole feature may use 5 % of the time at most. In-game check open.
- **2026-12-16** – Top speed and lightning [Lab]: Top speed raised only the limit, which the engine never reached; it now adds engine power too. New row Lightning strike: a real bolt where you look (method: Riptide). In-game check open.
- **2026-12-16** – Bank deposit with any amount [Lab]: One amount row ($1,000 to $2,000,000 or a number you type) and one deposit row instead of three fixed ones.
- **2026-12-16** – Out of Labs, larger shockwave: Confirmed in game: Stomp on landing, Allow six stars, Keep the tank full, Nitrous capacity, Infinite nitro. They work without Labs and stay on when Labs goes OFF. Shockwave radius up to 120 m and a strength row.
- **2026-12-16** – Both panel designs switch at once: Mini bar and full screen change places while the menu is open, in both directions: Settings › Panel style, the MINI BAR button in the header, FULL SCREEN or NUM * on the bar. F4 opens the design used last. Nothing in the menu waits for a restart: auto-drive style and speed change a running drive, and Load saved settings now puts saved settings back at once.
- **2026-12-16** – Body armour reworked [Lab]: The game gives armour only while a vest is worn, so Fill body armour reported success and changed nothing. It now puts the vest on, waits for the game, fills the armour and shows value / maximum (facts and method: Kerosene). In-game check open.
- **2026-12-16** – Bank deposit is a real transaction [Lab]: The menu used to write the account's number, which only changed what is shown: the game then refused to pay from the account. The money now goes through the game's own transaction (method: Kerosene), the saves are copied first, and success is reported only after the balance was read back. New row: Deposit cash amount to bank. In-game check open.
- **2026-12-16** – Mini bar: an optional second panel: Settings › Panel style › Mini bar (left): a small bar at the left edge with 48 of the most used functions in six tabs instead of the full screen. FULL SCREEN on it opens this menu. Optional, the full screen stays the default. With "keep playing" ON you walk and drive while the bar is open.
- **2026-12-16** – Bodyguards stay and fight, weapons arrive: Guards fled from the police because the GTA V behaviour numbers mean other things in VI; they now get the real ones (Kerosene) again after every order. Weapons are given with the game's item call and checked in their hands. New rows: How many, Hire security guards, Recruit the nearest people, Weapon set, Guard health.
- **2026-12-16** – Teleport and Weapon Library: Teleport steps down from above until the ground is loaded, instead of waiting at 800 m. GIVE and EQUIP use the weapon's item key, so knuckle duster, machete, stun gun and others arrive.
- **2026-12-16** – Names and pictures: 2,437 more model names (1,082 of 1,190 unknown models in the logs resolved by an exact 64-bit match), pictures for 734 more people and 215 more props, and 366 clothing pieces that were refused their shared picture.
- **2026-12-16** – From ViceHook 0.10.1: Spawned people are made visible; no short hitch every 2 s without an Xbox pad; Give every weapon leaves out tools and sports items, which kept switching weapons when you picked unarmed.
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
