# In-game test matrix

What still needs an in-game test, by group: every *Testing* and *Lab* row, and every specified feature. Report results in an issue (game build, layer such as VODKA, what you saw, the log).

| Group | Tab | Feature | Maturity | How to test |
|---|---|---|---|---|
| ME | Vitals | Revive › DOWNED | Lab | Revive from downed requested 0x604D19A4CFF22B27(player): the game revives only a 'downed' ped (death state 4) and clears the state. |
| ME | Vitals | Revive › DEAD | Lab | Only if IS_ENTITY_DEAD reports the player dead: RESURRECT_PED + REVIVE_INJURED_PED, then a normal heal. |
| ME | Wanted | Lock wanted level | Lab | Wanted level locked at  Wanted level unlocked Keeps the wanted level you have when switching ON: once a second it is set back (CLEAR +  VI_RAISE_PLAYER_WANTED_L |
| ME | Wanted | Clear my crime record | Lab | Ask the game to clear the crime record of the character you play? The record the police recognise you by. |
| ME | Wanted | Police dispatch off | Lab | MISC 0xBD98CF676638B3A1(TRUE) every 0.5 s, FALSE when OFF. |
| ME | Wanted | No crime reports | Lab | 0xD41C3E867A5D4652(TRUE) every 0.5 s, FALSE when OFF. |
| ME | Look | Character height | Lab | Makes the character you play smaller or taller, 80 to 130 % of their own height. |
| ME | Look | Other person: who | Lab | The person you aim at Selected on People My bodyguards Whom 'Change them now' is for. |
| ME | Look | Other person: height | Lab | 90 to 130 % of their own height, through the same function as your own height. |
| ME | Look | Other person: fat | Lab | The fat controls of their whole body. |
| ME | Look | Other person: muscle | Lab | The muscle controls of their whole body. |
| ME | Look | Other person: change them now | Lab | Gives them the three values above. |
| ME | Look | Other people: back to their own | Lab | Everybody you changed gets their own height and body again. |
| ME | Look | Use the game's own switch flags | Lab | Test (2026-12-13): body changes call CHANGE_PLAYER_PED with (FALSE, TRUE, FALSE), the values the game's own  lead switch passes. |
| ME | Look | Hulk form › TRANSFORM | Lab | hulk form The big body of a story mission. |
| ME | Look | Character replacer: Jason | Lab | Plays Jason as the chosen person, kept permanently: there is no native that swaps a story character's  model, so the body change above is used and re-applied wh |
| ME | Look | Character replacer: Lucia | Lab | As the Jason row, for Lucia - for example Lucia as Mandy. |
| ME | Look | Uniform goes on as | Testing | Clothes only Whole look Clothes only (normal, since 2026-12-21): your face, hair and body stay, only the officer's clothes and gear go on. |
| ME | Look | Character editor | Testing | One screen for everything about the character you play: the wardrobe, fat, muscle and six body parts, saved looks  (body and clothes together) and playing as so |
| ME | Look | Wardrobe studio | Testing | One screen to dress your character: what you wear on the left, seven body places, the pieces as pictures. |
| ME | View | Clean recording mode | Testing | VINCO: clean recording mode ON VINCO: clean recording mode OFF For screenshots and videos: with the menu closed nothing VINCO draws is on screen - no widgets, n |
| ME | View | Hide the game's HUD | Testing | HUD The game's own HUD phase is not drawn while this is ON (render phase 30 is left out; the game is  only changed while a phase is hidden). |
| ME | View | Hide the game's minimap | Testing | minimap The game's radar phase (render phase 2) is not drawn while this is ON. |
| ME | View | Crosshair | Testing | Off While the game's HUD is hidden Always The game draws its crosshair in the same layer as the rest of its HUD: hide that and the crosshair is gone as well. |
| ME | View | Mod meters widget | Testing | Bars that Lua mods set, up to six, in a box of their own: hunger, thirst and rest of Better Life's Needs. |
| ME | View | Status widget | Testing | Your character's state in one place: health, stamina and focus from the game, then the bars of the mods  (hunger, thirst and rest from Needs), and small marks f |
| ME | View | Wanted widget | Testing | Off While wanted Always The police stars, a bar that fills on the way to the next star (the game's own wanted score) and what the police  know: red and breathin |
| ME | View | Police sight | Lab | Off On The card of the Wanted widget also shows, with no star yet, whether an officer near you sees you: grey eye, somebody is near but  does not look; coloured |
| ME | View | Weapon widget | Testing | Off While a gun is in hand Always The gun in your hand: name, class, calibre and fire mode, the rounds in the magazine, the spare ones and a bar for  the magazi |
| ME | View | Arrange widgets on the screen | Testing | Shows every widget that is on with a frame instead of the menu (all of them when none is on). |
| ME | View | Put all in order | Testing | Widgets: all in order Every widget goes to the place it has by itself: compass, rear view and stars at the top in the middle, money, weapon and finds on the rig |
| ME | View | Night vision | Lab | The green picture of the game's night vision goggles (its screen look EquipmentNightVision). |
| INVENTORY | Weapons | Weapon damage | Lab | Off x2 x5 x10 x50 x100 Your weapon in hand hurts more. |
| VEHICLE | This vehicle | [Repair › REPAIR](Feature-specifications#vehiclerepair) | Stable | Crash a car until it smokes, open the menu, VEHICLE › This vehicle › REPAIR. Then try it on foot. |
| VEHICLE | This vehicle | [Repair › CLEAN](Feature-specifications#vehicleclean) | Stable | Steal a car, VEHICLE › This vehicle › CLEAN, drive into a workshop. |
| VEHICLE | This vehicle | [Fix tyres](Feature-specifications#vehiclefix-tyres) | Stable | Shoot a tyre, get in, VEHICLE › This vehicle › Fix tyres. |
| VEHICLE | This vehicle | [Back on its wheels](Feature-specifications#vehicleflip-upright) | Stable | Roll a car onto its roof, stay in it, VEHICLE › This vehicle › Back on its wheels. |
| VEHICLE | This vehicle | [Explode](Feature-specifications#vehicleexplode) | Stable | Sit in a car you do not need, VEHICLE › This vehicle › Explode. Then try it on foot. |
| VEHICLE | This vehicle | [Indestructible](Feature-specifications#vehicleindestructible) | Stable | Switch on, crash into a wall at speed, shoot the car; then switch off and repeat. |
| VEHICLE | This vehicle | Car alarms off | Testing | The alarm of the car you are in or getting into is switched off the moment it sounds (IS_VEHICLE_ALARM_ACTIVATED,  then SET_VEHICLE_ALARM FALSE; checked four ti |
| VEHICLE | This vehicle | No explosion on contact | Lab | SET_ALLOW_VEHICLE_EXPLODES_ON_CONTACT(vehicle, FALSE), TRUE when OFF - so it does not blow up when it hits  something. |
| VEHICLE | This vehicle | Reinforced vehicle | Lab | SET_VEHICLE_STRONG(TRUE) on the current vehicle every 0.5 s. |
| VEHICLE | This vehicle | Survives heavy explosions | Known gap | The explode flag alone had no effect in game. |
| VEHICLE | This vehicle | No homing-missile lock-on | Lab | SET_VEHICLE_ALLOW_HOMING_MISSLE_LOCKON(FALSE) on the current vehicle (native name spelled as in the game). |
| VEHICLE | This vehicle | Blinkers › LEFT | Testing | SET_VEHICLE_INDICATOR_LIGHTS: the car's own blinkers, on until you press it again or choose another. |
| VEHICLE | This vehicle | Blinkers › RIGHT | Testing | As the left one. |
| VEHICLE | This vehicle | Blinkers › HAZARDS | Testing | Both sides at once. |
| VEHICLE | This vehicle | Radio: next track on NUM * | Lab | In a vehicle with the menu closed, NUM * jumps five minutes ahead on the station that plays (SKIP_RADIO_FORWARD, the  row below), without a notification; the st |
| VEHICLE | This vehicle | Radio: skip forward | Lab | AUDIO SKIP_RADIO_FORWARD() (0x71D163DA92244226, no arguments): the game moves the station that plays 300  seconds ahead, so another track comes; it does not cha |
| VEHICLE | This vehicle | Radio on and off › ON | Lab | Asks the game to switch the radio on for you (0x5F757FE3CEA9DC72). |
| VEHICLE | This vehicle | Radio on and off › OFF | Lab | Asks the game to switch the radio off for you (0xCCF4C8D984F88D22). |
| VEHICLE | Handling | [Jump](Feature-specifications#vehiclejump) | Stable | Drive on an open road, VEHICLE › Handling › Jump. |
| VEHICLE | Handling | [Stop](Feature-specifications#vehiclestop) | Stable | Drive fast, VEHICLE › Handling › Stop. |
| VEHICLE | Handling | Power control | Testing | Off (full power always) Gentle Strong With a lot of Engine power (or Top speed) the wheels spin and the car hardly steers. |
| VEHICLE | Handling | [Vehicle weight](Feature-specifications#vehiclevehicle-weight) | Lab | Engine power x10, Vehicle weight x2, accelerate from standing; compare with Normal. Read the log line. |
| VEHICLE | Handling | [Speed boost](Feature-specifications#vehiclespeed-boost) | Stable | Drive slowly on a straight road, VEHICLE › Handling › Speed boost. |
| VEHICLE | Handling | Top speed | Lab | Off -50% +25% +50% +75% +100% Moves the vehicle's speed limit (MODIFY_VEHICLE_TOP_SPEED) and gives the engine the power to reach it (x2 to x10;  Engine power ab |
| VEHICLE | Handling | [Speedometer](Feature-specifications#hudspeedometer) | Released | Switch on, drive, open and close the pause menu (the gauge hides there). |
| VEHICLE | Handling | Navigation widget | Testing | Off On A banner at the top of the screen while a waypoint is set (hidden once you arrive, back with the next waypoint): the next turn as a symbol in a glowing b |
| VEHICLE | Handling | [Story meters widget](Feature-specifications#hudstory-meters) | Released | Set to Always; do something that changes a profile (a chase) and watch the bars. |
| VEHICLE | Handling | Arrange widgets on the screen | Testing | Shows every widget that is on with a frame instead of the menu (all of them when none is on). |
| VEHICLE | Handling | [Hide all widgets](Feature-specifications#hudhide-all) | Released | Switch on the speedometer and weather widget, then Hide all widgets: both gone; OFF: both back. |
| VEHICLE | Handling | [Infinite fuel (tank never drops)](Feature-specifications#vehicleinfinite-fuel) | Stable | Switch on, drive a few miles, watch the fuel arc. Confirmed in game 2026-12-20. |
| VEHICLE | Garage | Standout vehicle › Standout vehicle | Lab | Versions the game itself has ready for a normal model, with their own paint and parts, read out of your game: those  with a name first, then all others by model |
| VEHICLE | Garage | Standout vehicle › SPAWN | Lab | Spawns the normal model 7 m in front of you and asks the game for this version of it. |
| VEHICLE | Garage | Auto-add my vehicles | Lab | Each time you get into another vehicle, one check: when the game does not call it stolen  (IS_VEHICLE_STOLEN 0x14E9193CDDCCA2CF, inferred) it goes on the list. |
| VEHICLE | Garage | [All garages: 10 spots](Feature-specifications#garageten-spots) | Lab | Labs on, switch on, call a car by phone, register a 14th car, save, reload, check the count. |
| VEHICLE | Garage | [Garage copy › COPY](Feature-specifications#garagecopy) | Stable | Park a car in a garage, VEHICLE › Garage › Garage copy: pick car and garage, COPY, save, reload, look in the garage. |
| VEHICLE | Garage | [Garage copy › REMOVE](Feature-specifications#garageremove-copy) | Lab | Make a copy with COPY, then REMOVE the original choice, save, reload: one car left. |
| VEHICLE | Workshop | Kind of tyre | Testing | What the tyres are made for: road, sport, slick, drift, off-road and more, for cars also in front or at the rear alone. |
| VEHICLE | Workshop | Stance: where | Testing | Both ends, all wheels Front Rear (ride height) Ride height: both ends, or the front or the rear alone. |
| VEHICLE | Workshop | Interior colour | Lab | Unchanged Black White Red Tan Blue Interior colour:  VEHICLE _SET_INTERIOR_DIRT_COLOUR 0xF572D40E6E37C972(vehicle, r, g, b) (values up to 255; they go into the  |
| VEHICLE | Workshop | Vehicle studio | Testing | Your car on a stage, all parts on a shelf below it. |
| PEOPLE | Nearby | Saved person › BECOME | Testing | You take the saved person's body, the same way as 'Become the person you aim at' (ME > Look); 'Back to my  character' returns. |
| PEOPLE | Nearby | Commands › COWER | Testing | The person cowers for ten seconds. |
| PEOPLE | Crowd | Animals ignore me (hunting) | Lab | Every 0.5 s each animal within 60 m (IS_PED_HUMAN false, never your bodyguards) gets  SET_BLOCKING_OF_NON_TEMPORARY_EVENTS and SET_PED_FLEE_ATTRIBUTES(0): it sh |
| WORLD | Time & weather | Ocean waves | Testing | The game's own Flat Light (2) Moderate (4) Rough (6) Gale (8) Storm (10) Hurricane (12) The sea's strength on the Beaufort scale (native 0x077EC09603F21411). |
| WORLD | Time & weather | Water level | Testing | Normal -5 m -2 m +1 m +2 m +3 m +5 m +10 m +20 m Meant to raise or lower all water. |
| WORLD | Time & weather | Wet roads | Lab | By the weather Dry Damp Wet Soaked Wet or dry streets whatever the weather. |
| WORLD | Time & weather | Fix game weather | Lab | Mends three faults of the game's weather, which is stuck: always early winter, and weather a mission sets  stays for hours. |
| WORLD | Time & weather | Season | Lab | Follow the story Early winter Late winter Early spring Late spring Early summer Late summer Early autumn Late autumn Follow the story moves the season to where  |
| WORLD | Time & weather | Let go of stuck weather | Lab | Weather a mission left forced goes back to the normal cycle in free roam. |
| WORLD | Time & weather | Timed weather ends properly | Lab | A 3-byte fix in SET_WEATHER_TYPE (mov r8b,1 -> mov r8b,bl at 0x03E95141), undone when off. |
| WORLD | Time & weather | Panel: Weather fix | Lab | Weather fix:  Season now, the story's season, whether a script holds the weather, and what the fix did. |
| WORLD | City | Parked cars | Lab | Game's own x0 (none) x0.25 x0.5 x0.75 x1.25 x1.5 Scales the game's parked-car density live, on top of Traffic: the game's density getter (0x04F566A0) reads a va |
| WORLD | City | Scenario people | Lab | Game's own x0 (none) x0.25 x0.5 x0.75 x1.25 x1.5 Scales the people the game places in scenes (sitting, working, chatting; getter 0x000E9F40), as Parked cars  do |
| WORLD | City | Civil war › Size | Lab | Skirmish (10 troops) Battle (20 troops) War (32 troops) All-out war (48 troops) Apocalypse (60 troops) How many troops the menu keeps alive around you, on top o |
| WORLD | City | Civil war › Shelling | Lab | Off Rare Often Heavy Barrage Salvos of real shells (tank shells, rockets, now and then a dynamite stack; explosion tags of build 1.0.2.1 - before  2026-12-19 th |
| WORLD | City | Civil war › ON | Lab | Two sides fight around you: the state (police and tactical units) against armed rebels from the people around you. |
| WORLD | Build | Interior sets › SCAN | Lab | Finds the interior you stand in (GET_INTERIOR_LOCATION_AND_NAMEHASH) in the local list of 687 interiors  with entity sets and reads every set's state (IS_INTERI |
| WORLD | Build | Interior set › Interior set | Lab | scan an interior first Entity sets of the scanned interior with their state. |
| WORLD | Build | Interior set › ON / OFF | Lab | Switches the selected set: ACTIVATE_INTERIOR_ENTITY_SET(id, set, 0, TRUE) or  DEACTIVATE_INTERIOR_ENTITY_SET(id, set, TRUE), with the game scripts' values; the  |
| WORLD | Build | Spawned by you › AGAIN | Testing | Spawns the last vehicle, person, animal or prop you spawned from a catalogue once more, the same way  (with Spawn and get in you are seated again). |
| WORLD | Build | Spawned by you › DELETE | Lab | DELETE_ENTITY (1 cell) with a pointer to each remembered entity, the convention of earlier GTA titles -  not confirmed for VI; DOES_ENTITY_EXIST is read back an |
| WORLD | Story | Force mission fail | Lab | God mode, Zero damage and Full damage proofs go OFF, then SET_ENTITY_HEALTH(you, 0). |
| RESEARCH | Discovery | Prop sweep (find props without aiming) | Lab | Every scan casts 24 line probes around you (up to 40 m, the fan turns a little each scan) and records every  object they hit, so props are found while you walk  |
| RESEARCH | Explorer | Focus meter: read | Lab | Read only: VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT(player, slot) for slots 0..3 plus IS_SPECIAL_ABILITY_ENABLED/ ACTIVE; all values to the VINCOHook log (VINCO/log |
| RESEARCH | Explorer | Interior here: read id | Lab | Read only: GET_INTERIOR_FROM_ENTITY(player), IS_VALID_INTERIOR, IS_INTERIOR_READY. |
| SETTINGS | Menu | Menu look | Testing | Classic Studio (new) Switches at once, changes no row and no saved setting. |
| SETTINGS | Menu | Menu skin | Testing | Standard Slate The colours of the menu, on top of the look. |
| SETTINGS | Menu | Mod library | Testing | New Classic New: MODS shows the library, one list of every mod with search, categories, favourites and each mod's  settings in one place. |
| SETTINGS | Menu | Arrange widgets on the screen | Testing | Shows every widget that is on with a frame instead of the menu (all of them when none is on). |
| SETTINGS | Menu | Game pad drives the menu | Testing | OFF by default (the menu is made for mouse and keyboard). |
| SETTINGS | Labs | Weapon damage, second way | Lab | Off x2 x5 x10 x50 x100 SET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER(player, x) every 0.5 s, 1.0 when Off (0xEE484EF528851B79,  ped + float). |
| MODS | Library | Air service | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Arena | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | [Better Life](Feature-specifications#modsroute-arrows) | Testing | Switch on Better Life and its part Route arrows in MODS › Library, set a waypoint, drive through two turns; check the log for 'projection check'. |
| MODS | Library | Big jobs | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Bounty | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Cases | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Chaos | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | City jobs | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Collector | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Come back here | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Courier jobs | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Crew | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Harbour jobs | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Partner | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Pet dog | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Photo mode | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Police duty | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Sandbox guns | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Speed records | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Taxi fares | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Train driver | Testing | Switch it on in MODS › Library and follow its guide. |

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
