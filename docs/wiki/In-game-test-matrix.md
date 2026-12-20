# In-game test matrix

What still needs an in-game test, by group: every *Testing* and *Lab* row, and every specified feature. Report results in an issue (game build, layer such as VODKA, what you saw, the log).

| Group | Tab | Feature | Maturity | How to test |
|---|---|---|---|---|
| ME | Vitals | Revive › DOWNED | Lab | Revive from downed requested 0x604D19A4CFF22B27(player): the game revives only a 'downed' ped (death state 4) and clears the state -  the first half of the tabl |
| ME | Vitals | Revive › DEAD | Lab | Only if IS_ENTITY_DEAD reports the player dead: RESURRECT_PED + REVIVE_INJURED_PED, then a normal heal. |
| ME | Moves | Silent footsteps | Lab | SET_PED_CONFIG_FLAG(player, 61, FALSE), TRUE when OFF - the table's config-flag call (same game function). |
| ME | Wanted | Lock wanted level | Lab | Wanted level locked at  Wanted level unlocked Keeps the wanted level you have when switching ON: once a second it is set back (CLEAR +  VI_RAISE_PLAYER_WANTED_L |
| ME | Wanted | Police dispatch off | Lab | MISC 0xBD98CF676638B3A1(TRUE) every 0.5 s, FALSE when OFF - exactly as the cheat table's 'Police Dispatch Off'. |
| ME | Wanted | No crime reports | Lab | 0xD41C3E867A5D4652(TRUE) every 0.5 s, FALSE when OFF - the table's 'No Crime Reports'. |
| ME | Look | Use the game's own switch flags | Lab | Test (2026-12-13): body changes call CHANGE_PLAYER_PED with (FALSE, TRUE, FALSE), the values the game's own  lead switch passes (ViceHook 0.9.0's analysis, run  |
| ME | Look | Hulk form › TRANSFORM | Lab | hulk form The same change into cs_kyle_monster (spawn key 0x4C602B0FD4B9212B), Riptide's Hulk Mode body. |
| ME | Look | Character replacer: Jason | Lab | Plays Jason as the chosen person, kept permanently: there is no native that swaps a story character's  model, so the body change above is used and re-applied wh |
| ME | Look | Character replacer: Lucia | Lab | As the Jason row, for Lucia - for example Lucia as Mandy. |
| ME | View | Clean recording mode | Testing | ViceMenu: clean recording mode ON ViceMenu: clean recording mode OFF For screenshots and videos: with the menu closed nothing VINCO draws is on screen - no widg |
| ME | View | Navigation widget | Testing | Off On A banner at the top of the screen while a waypoint is set (hidden once you arrive, back with the next waypoint): the next turn as a symbol in a glowing b |
| ME | View | Story meters widget | Testing | Off When a value changes Always Three bars: Jason & Lucia's relationship (0 to 100) and the criminal profile of each (Psycho, Violent,  Hardened, Professional;  |
| ME | View | Wide field of view | Lab | Off +10% +25% +40% +60% The game has no native for the gameplay camera's FOV, so a script camera takes its place every frame: where  the gameplay camera is, tur |
| ME | View | Night vision | Lab | The game's night vision (0x2F40D851A5AE175E: its handler starts the screen effect 0xBA6F5E18, as VISE's notes  say too). |
| ME | View | Vignette and screen effects off | Lab | Every 0.5 s clears the timecycle modifier the game's scripts set (darker or tinted screen, CLEAR_TIMECYCLE_ MODIFIER) and stops the animated screen effects (ANI |
| INVENTORY | Weapons | Weapon damage | Lab | Off x2 x5 x10 x50 x100 PED 0x8260873322470EBB(player, current weapon, x) every 0.5 s; the previous weapon goes back to 1.0 on a  switch and when Off. |
| INVENTORY | Weapons | Weapon damage | Lab | Off x2 x5 x10 x50 x100 SET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER(player, x) every 0.5 s, 1.0 when Off (0xEE484EF528851B79,  ped + float). |
| VEHICLE | This vehicle | [Repair › REPAIR](Feature-specifications#vehiclerepair) | Released | Crash a car until it smokes, open the menu, VEHICLE › This vehicle › REPAIR. Then try it on foot. |
| VEHICLE | This vehicle | [Repair › CLEAN](Feature-specifications#vehicleclean) | Stable | Steal a car, VEHICLE › This vehicle › CLEAN, drive into a workshop. |
| VEHICLE | This vehicle | [Fix tyres](Feature-specifications#vehiclefix-tyres) | Released | Shoot a tyre, get in, VEHICLE › This vehicle › Fix tyres. |
| VEHICLE | This vehicle | [Flip upright](Feature-specifications#vehicleflip-upright) | Released | Roll a car onto its roof, stay in it, VEHICLE › This vehicle › Flip upright. |
| VEHICLE | This vehicle | [Explode](Feature-specifications#vehicleexplode) | Released | Sit in a car you do not need, VEHICLE › This vehicle › Explode. Then try it on foot. |
| VEHICLE | This vehicle | [Indestructible](Feature-specifications#vehicleindestructible) | Released | Switch on, crash into a wall at speed, shoot the car; then switch off and repeat. |
| VEHICLE | This vehicle | Car alarms off | Testing | The alarm of the car you are in or getting into is switched off the moment it sounds (IS_VEHICLE_ALARM_ACTIVATED,  then SET_VEHICLE_ALARM FALSE; checked four ti |
| VEHICLE | This vehicle | No explosion on contact | Lab | SET_ALLOW_VEHICLE_EXPLODES_ON_CONTACT(vehicle, FALSE), TRUE when OFF - second half of the table's  'Anti-Lockon & No Explode on Contact'. |
| VEHICLE | This vehicle | Reinforced vehicle | Lab | SET_VEHICLE_STRONG(TRUE) on the current vehicle every 0.5 s. |
| VEHICLE | This vehicle | Survives heavy explosions | Known gap | The explode flag alone had no effect in game. |
| VEHICLE | This vehicle | No homing-missile lock-on | Lab | SET_VEHICLE_ALLOW_HOMING_MISSLE_LOCKON(FALSE) on the current vehicle (native name spelled as in the game). |
| VEHICLE | This vehicle | Radio: next track on NUM * | Lab | In a vehicle with the menu closed, NUM * asks the game for the next track or station (SKIP_RADIO_FORWARD, the  row below), without a notification; the station i |
| VEHICLE | This vehicle | Radio: skip forward | Lab | AUDIO SKIP_RADIO_FORWARD() (0x71D163DA92244226, no arguments, NativeDB corroborated): the game's own  'next track/station' call. |
| VEHICLE | Handling | [Jump](Feature-specifications#vehiclejump) | Released | Drive on an open road, VEHICLE › Handling › Jump. |
| VEHICLE | Handling | Vehicle jump key | Testing | Off NUM / Page Up Page Down With the menu closed this key makes the vehicle you drive hop up, keeping its speed (the same push as Jump  above). |
| VEHICLE | Handling | [Stop](Feature-specifications#vehiclestop) | Released | Drive fast, VEHICLE › Handling › Stop. |
| VEHICLE | Handling | Power control | Testing | Off (full power always) Gentle Strong With a lot of Engine power (or Top speed) the wheels spin and the car hardly steers. |
| VEHICLE | Handling | [Vehicle weight](Feature-specifications#vehiclevehicle-weight) | Testing | Engine power x10, Vehicle weight x2, accelerate from standing; compare with Normal. Read the log line. |
| VEHICLE | Handling | [Speed boost](Feature-specifications#vehiclespeed-boost) | Released | Drive slowly on a straight road, VEHICLE › Handling › Speed boost. |
| VEHICLE | Handling | Top speed | Lab | Off -50% +25% +50% +75% +100% Moves the vehicle's speed limit (MODIFY_VEHICLE_TOP_SPEED) and gives the engine the power to reach it (x2 to x10;  Engine power ab |
| VEHICLE | Handling | [Speedometer](Feature-specifications#hudspeedometer) | Released | Switch on, drive, open and close the pause menu (the gauge hides there). |
| VEHICLE | Handling | Navigation widget | Testing | Off On A banner at the top of the screen while a waypoint is set (hidden once you arrive, back with the next waypoint): the next turn as a symbol in a glowing b |
| VEHICLE | Handling | [Story meters widget](Feature-specifications#hudstory-meters) | Testing | Set to Always; do something that changes a profile (a chase) and watch the bars. |
| VEHICLE | Handling | [Hide all widgets](Feature-specifications#hudhide-all) | Released | Switch on the speedometer and weather widget, then Hide all widgets: both gone; OFF: both back. |
| VEHICLE | Handling | [Infinite fuel (tank never drops)](Feature-specifications#vehicleinfinite-fuel) | Stable | Switch on, drive a few miles, watch the fuel arc. Confirmed in game 2026-12-20. |
| VEHICLE | Garage | Auto-add my vehicles | Lab | Each time you get into another vehicle, one check: when the game does not call it stolen  (IS_VEHICLE_STOLEN 0x14E9193CDDCCA2CF, inferred) it goes on the list. |
| VEHICLE | Garage | [All garages: 10 spots](Feature-specifications#garageten-spots) | Lab | Labs on, switch on, call a car by phone, register a 14th car, save, reload, check the count. |
| VEHICLE | Garage | [Garage copy › COPY](Feature-specifications#garagecopy) | Stable | Park a car in a garage, VEHICLE › Garage › Garage copy: pick car and garage, COPY, save, reload, look in the garage. |
| VEHICLE | Garage | [Garage copy › REMOVE](Feature-specifications#garageremove-copy) | Lab | Make a copy with COPY, then REMOVE the original choice, save, reload: one car left. |
| VEHICLE | Workshop | Interior colour | Lab | Unchanged Black White Red Tan Blue Interior colour:  VEHICLE _SET_INTERIOR_DIRT_COLOUR 0xF572D40E6E37C972(vehicle, r, g, b) (vi-natives; VISE: values up to 255, |
| PEOPLE | Nearby | Save the selected person | Testing | Saves the model of the selected person (or of the person you aimed at in the last 30 s) by name to  ViceMenu_People.txt beside the menu: type a name, Enter save |
| PEOPLE | Nearby | Saved person › SPAWN | Testing | Spawns the saved person 4 m in front of you, the same way as the people catalogue (needs SETTINGS > Labs >  experimental spawning). |
| PEOPLE | Nearby | Saved person › BECOME | Testing | You take the saved person's body, the same way as 'Become the person you aim at' (ME > Look); 'Back to my  character' returns. |
| PEOPLE | Crowd | Animals ignore me (hunting) | Lab | Every 0.5 s each animal within 60 m (IS_PED_HUMAN false, never your bodyguards) gets  SET_BLOCKING_OF_NON_TEMPORARY_EVENTS and SET_PED_FLEE_ATTRIBUTES(0): it sh |
| WORLD | Time & weather | Fix game weather | Lab | The 1.0.2.1 weather is stuck: always early winter, and weather a mission sets stays for hours. |
| WORLD | Time & weather | Season | Lab | Follow the story Early winter Late winter Early spring Late spring Early summer Late summer Early autumn Late autumn Follow the story moves the season to where  |
| WORLD | Time & weather | Let go of stuck weather | Lab | Weather a mission left forced goes back to the normal cycle in free roam. |
| WORLD | Time & weather | Timed weather ends properly | Lab | A 3-byte fix in SET_WEATHER_TYPE (mov r8b,1 -> mov r8b,bl at 0x03E95141), undone when off. |
| WORLD | Time & weather | Panel: Weather fix | Lab | Weather fix:  Season now, the story's season, whether a script holds the weather, and what the fix did. |
| WORLD | City | Parked cars | Lab | Game's own x0 (none) x0.25 x0.5 x0.75 x1.25 x1.5 Scales the game's parked-car density live, on top of Traffic: the game's density getter (0x04F566A0) reads a va |
| WORLD | City | Scenario people | Lab | Game's own x0 (none) x0.25 x0.5 x0.75 x1.25 x1.5 Scales the people the game places in scenes (sitting, working, chatting; getter 0x000E9F40), as Parked cars  do |
| WORLD | City | Civil war › Size | Lab | Skirmish (10 troops) Battle (20 troops) War (32 troops) All-out war (48 troops) Apocalypse (60 troops) How many troops the menu keeps alive around you, on top o |
| WORLD | City | Civil war › Shelling | Lab | Off Rare Often Heavy Barrage Salvos of real shells (tank shells, rockets, now and then a dynamite stack; explosion tags of 1.0.2.1 from VISE's  notes, MIT - bef |
| WORLD | City | Civil war › ON | Lab | Two sides fight around you: the state (police and tactical units) against armed rebels from the people around you. |
| WORLD | Build | Interior sets › SCAN | Lab | Finds the interior you stand in (GET_INTERIOR_LOCATION_AND_NAMEHASH) in the local list of 687 interiors  with entity sets and reads every set's state (IS_INTERI |
| WORLD | Build | Interior set › Interior set | Lab | scan an interior first Entity sets of the scanned interior with their state. |
| WORLD | Build | Interior set › ON / OFF | Lab | Switches the selected set: ACTIVATE_INTERIOR_ENTITY_SET(id, set, 0, TRUE) or  DEACTIVATE_INTERIOR_ENTITY_SET(id, set, TRUE), with the game scripts' values; the  |
| WORLD | Build | Spawned by you › AGAIN | Testing | Spawns the last vehicle, person, animal or prop you spawned from a catalogue once more, the same way  (with Spawn and get in you are seated again). |
| WORLD | Build | Spawned by you › DELETE | Lab | DELETE_ENTITY (1 cell) with a pointer to each remembered entity, the convention of earlier GTA titles -  not confirmed for VI; DOES_ENTITY_EXIST is read back an |
| WORLD | Story | Freeze mission timers | Lab | Freeze mission timers: this ViceHook.dll cannot freeze the clock (update it) Mission timers frozen Mission timers run again (no time is caught up) ViceHook stop |
| WORLD | Story | Force mission fail | Lab | God mode, Zero damage and Full damage proofs go OFF, then SET_ENTITY_HEALTH(you, 0). |
| RESEARCH | Discovery | Prop sweep (find props without aiming) | Lab | Every scan casts 24 line probes around you (up to 40 m, the fan turns a little each scan) and records every  object they hit, so props are found while you walk  |
| RESEARCH | Explorer | Focus meter: read | Lab | Read only: VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT(player, slot) for slots 0..3 plus IS_SPECIAL_ABILITY_ENABLED/ ACTIVE; all values to the ViceHook log (ViceLogs). |
| RESEARCH | Explorer | Interior here: read id | Lab | Read only: GET_INTERIOR_FROM_ENTITY(player), IS_VALID_INTERIOR, IS_INTERIOR_READY. |
| SETTINGS | Menu | Game pad drives the menu | Testing | OFF by default (the menu is made for mouse and keyboard). |
| MODS | Built-in | Bounty | Testing | Switch it on in MODS › Built-in and follow its guide. |
| MODS | Built-in | Courier jobs | Testing | Switch it on in MODS › Built-in and follow its guide. |
| MODS | Built-in | Cruise control | Testing | Switch it on in MODS › Built-in and follow its guide. |
| MODS | Built-in | Hardcore | Testing | Switch it on in MODS › Built-in and follow its guide. |
| MODS | Built-in | Buy a home | Testing | Switch it on in MODS › Built-in and follow its guide. |
| MODS | Built-in | Map markers | Testing | Switch it on in MODS › Built-in and follow its guide. |
| MODS | Built-in | Partner | Testing | Switch it on in MODS › Built-in and follow its guide. |
| MODS | Built-in | Pet dog | Testing | Switch it on in MODS › Built-in and follow its guide. |
| MODS | Built-in | Photo mode | Testing | Switch it on in MODS › Built-in and follow its guide. |
| MODS | Built-in | Police duty | Testing | Switch it on in MODS › Built-in and follow its guide. |
| MODS | Built-in | [Route arrows](Feature-specifications#modsroute-arrows) | Testing | Switch on in MODS › Built-in, set a waypoint, drive through two turns; check the log for 'projection check'. |
| MODS | Built-in | Sandbox guns | Testing | Switch it on in MODS › Built-in and follow its guide. |
| MODS | Built-in | Sleep | Testing | Switch it on in MODS › Built-in and follow its guide. |
| MODS | Built-in | Speed records | Testing | Switch it on in MODS › Built-in and follow its guide. |
| MODS | Built-in | Street race | Testing | Switch it on in MODS › Built-in and follow its guide. |
| MODS | Built-in | Taxi fares | Testing | Switch it on in MODS › Built-in and follow its guide. |
| MODS | Built-in | Threat arrows | Testing | Switch it on in MODS › Built-in and follow its guide. |
| MODS | Built-in | Train driver | Testing | Switch it on in MODS › Built-in and follow its guide. |
| MODS | Built-in | World events | Testing | Switch it on in MODS › Built-in and follow its guide. |

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
