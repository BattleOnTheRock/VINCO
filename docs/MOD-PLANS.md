# Plans for the built-in mods

Where each built-in Lua mod should go next. **Everything here is a plan, not a promise**, and every mod named here is
**untested in game** (except where it says so) until the [changelog](../CHANGELOG.md) says otherwise. Plans are updated with each daily update
(see *Daily update* in the [roadmap](../ROADMAP.md)). Heavy, continuous or experimental work stays a Lua mod (off by
default) so the menu itself stays fast.

**State of the tables:** they were written before the mods grew on 2026-12-24. Many of the next steps named here are built since then, among them a
doctor and a treatment, staff in the small businesses, bus lines, a timetable for the trains, and parts of town that remember you. What each mod does
now stands in the [mod catalogue](MODS.md), and what was left out in the [roadmap](../ROADMAP.md#left-out-of-the-mods-so-far).

Status words: **untested** = built and passing the automatic tests, not yet seen working in the game; **in testing** =
testers are checking it; **confirmed** = seen working in the game.

## Next: Better Life beyond the displays (after 1.0.0)

Decided on 2026-12-21: more things to do, not more displays. The first ideas are already parts of *Better Life* in 1.0.0, each with its own switch
(in testing, see the [mod catalogue](MODS.md)). What comes after 1.0.0 goes deeper into them:

| Idea | Where it is now | Next steps |
|---|---|---|
| Injuries | *Injuries*: a hit leg makes you limp, a hit arm makes you shake; bandages, medicine and clinics | A doctor and a treatment you can see; a clinic is only a marker and a panel so far |
| Money matters | *Economy & money balancer*: rent, taxes, insurance, bills, a loan, investments | Confirm that the amounts survive saving, loading and a restart |
| Reputation | *Street life*: one reputation for the whole city, and gangs that remember you | People and police who remember how you behave in a district |

### Ideas from other games and mods (searched 2026-12-21)

Six of the seven are built since 2026-12-21 (untested in game). Only the idea comes from there; the thanks are in the [credits](../CREDITS.md#ideas).

| Idea | Seen in | Where it is now | Next steps |
|---|---|---|---|
| Stress | Dark Future for Cyberpunk 2077 | *Needs*, nerves; alcohol counts as well | Cigarettes with a price later on |
| Appearance | Kingdom Come: Deliverance 2 | *Needs*, looks; *Street life* and *Police Supremacy* react | Read dirt and blood from the game itself; clothes that impress |
| Witnesses | GTA VI Realism, Crime and Police Rebalance | *Police Supremacy* | Use the game's own witnesses once they are understood |
| Gangs that remember | Los Santos RED | *Street life* | Districts, a gang to join |
| Small businesses | Los Santos RED | Part of its own | Staff you can see, a delivery you drive yourself |
| Friends | Buddy Control | Part of its own, with real places to go to | A birthday, friends in the *Crew* |
| Fuel | Usual in role play | Not planned | The game has it already |

## New in 1.0.0 (2026-12-21, untested)

**Better Life** (`better-life`): the first bundle. `main.lua` loads its parts (`parts/<id>/`, each a complete mod in its own folder that also runs alone in `mods\scripts`) with a `vh` of their own, so a part can be switched off alone and everything it started ends with it. Parts, one mod per area: *Your life* (needs, injuries, home and sleep, economy, small businesses, friends, hardcore), *The city* (city traffic, street life, police supremacy), *Driving* (cruise control, route arrows, street race, speedometer) and *On the screen* (status, effects, weather, wanted, weapon, enemy bars, threat arrows, game HUD, map markers). New ideas go into the mod of their area instead of a mod of their own.

| Mod | Now | Next steps |
|---|---|---|
| Needs (part of Better Life) | Hunger, thirst and rest as bars; four levels from *Display only* to *Deadly*; a cold after hours in the rain, fitness by running and swimming | First: confirm that eating is seen (the log names each item). Then: umbrellas, cycling as sport |
| Crew | Up to four people with saved names, looks and guns, three moods, a second car | Driving style, non-lethal mood |
| Come back here | Place, car, gun, time and weather after a load, on a key press | Confirm that no story load is touched |
| City traffic (was Flash to pass) | High beams, being in the way, accidents, siren, rush hour, four traffic events | Tune how often drivers react; confirm that accidents are noticed; parking fines, a tow truck |
| Home and sleep (was Buy a home, Sleep) | 59 homes, the app *Homes*, viewings, mortgages, a market that moves, offers; furniture, safe, burglars, rent; sleep by place; a morning report from all parts | Check every home of `homes.txt` in the game (door, guards, missions); guests, a garage spot, furniture you can see |
| Map markers | Names, colours, guidance, places of other mods | More mods that offer their places (courier, taxi, collector) |
| Collector | What is missing of the things the running game knows, own finds on the map | More kinds of finds once the counts are confirmed |
| City jobs | Firefighter, paramedic, bus driver | Bus lines with names, hospital drop-off once places are known |
| Chaos | Tornado, black hole, meteor shower | Seasons of their own (a storm evening with several events), damage as a setting |

## Reworked in 1.0.0 (2026-12-21, untested)

All 25 mods of our own have a panel (live status, settings, keys you can change) and a new guide on a card.

| Mod | Now | Next steps |
|---|---|---|
| Courier jobs | Standard, express, fragile, hot goods; tours of two to six stops; more pay in a row | Goods that need a van |
| Taxi fares | Moods, stars, shifts, ranks; special passengers (detour, star, on the run, dodger) | Guests who want a certain car; two passengers |
| Police duty | Backup, six ranks, car chases | A siren on your own car, more kinds of calls |
| Partner | Look, name, gun, health; defends you; drives to your waypoint | A look from *Saved people* |
| Pet dog | Defends you, friendship, finds lost money | Tricks once a dog animation is known |
| Bounty | Pay for time, escapes in a row and changing cars, ranks | A wanted poster |
| Speed records | Quarter mile, braking distance, drag run from the lights | A drag race against a car next to you |
| Chaos, Street race, Photo mode | Earthquake; tracks the other way round; self-timer | See the tables around this one |

## New in 0.10.0 (pre-release)

| Mod | Now | Next steps |
|---|---|---|
| Photo mode (seen working 2026-12-21) | One key: world stopped or slowed, clock frozen, free camera, everything VINCØ draws hidden; screen filters; all back on the same key | Check that the free camera moves with the world stopped; field of view and depth-of-field rows if the game offers them; a photo counter; hide the game's own HUD as well once a safe native is confirmed |
| Train driver | Speed, stops at stations, whistle, leave the station, indestructible train, jump on the nearest train | First: confirm that trains run in this build. Then: a timetable job (drive station to station on time, paid by punctuality), passengers, a cab view camera, signals |
| Street race (part of Better Life) | Record tracks by driving or have one made, in a loop or from A to B; 3D-arrow checkpoints, countdown, best times and splits, laps; since 1.0.0 up to five rivals, a time limit, small tasks and prize money | A ghost of your best lap, sharing tracks as a file, races to your map waypoint, drift scoring |
| Street life (was World events) | Seven small events, choices, a reputation with help or muggers; four more events about cars are in City traffic | A street performer, a runaway dog; people who greet or avoid you by your name; then the bigger ones below |
| Hardcore (part of Better Life since 2026-12-21) | Realistic and Hardcore levels: slow or no healing, more damage, limping, short breath, deadly headshots, shot cars stall, hospital bills, seatbelt, police that remember your car, speeding fines | Confirm the headshot native; weapon jamming. Eating and sleeping are in *Needs*, fuel in *Car care*, witnesses in *Police Supremacy* |

## Bigger plans (later, each its own mod)

| Plan | Idea | Needs first |
|---|---|---|
| Survival arena | Waves of enemies around a point you pick, points and weapon rewards, a best score | Spawning confirmed in game (Labs), relationship groups |
| Police that do not forget | A lasting record across sessions: wanted posters, more police where you were seen, bribes or a lawyer to clear it | The *Police remember your car* part of Hardcore confirmed |
| Camping | Pitch a tent anywhere, sleep and save time, a campfire that heals slowly | A safe way to place props (spawning in Labs) |
| Non-game models | Load models that are not in the game, as a mod | Research; not before 1.0 |

## Wishes from players (2026-12-21)

Collected from a public Reddit thread and the open requests of other projects, checked against what VINCØ has.

| Wish | VINCØ today | Plan |
|---|---|---|
| Unique, named weapon versions | New: all 130 in *Customize weapon*, untested | Confirm in game |
| Standout vehicles | New: all of them [Lab], more than 200 with a name, and the versions made for missions, hideouts and events. The menu reads them from the catalogue of the running game; untested | Confirm that the preset is taken; else fit the parts one by one |
| Bodyguards who come back with the same look | **Crew** mod: names, looks and weapons saved, the same group back with one key (untested); the menu's own guards with weapon sets and health | Confirm in game |
| Guards with their own car, driving style, passive or non-lethal | *Crew*: a second car for those who do not fit into yours, three moods (*Quiet* never shoots, *Defend*, *Attack*); untested | Driving style, a non-lethal mood |
| Clone Jason or Lucia as a companion | *Partner* mod, whose look can be the person you aim at (untested) | A look from *Saved people* for the partner |
| Race against your own guards | *Street race*: up to five rivals, people of your *Crew* among them (needs experimental spawning; untested) | Confirm in game |
| People and gangs who live their own lives; police that also chase others | *Street life*: thieves, muggers, fights, gangs that remember you. *Police Supremacy*: officers arrest people who fight or steal near them (untested) | Two gangs that fight each other, a car chase by the police. Never more than a few people, for the frame rate |
| Police who arrest first and spare bystanders | *Police Supremacy*: stand still unarmed at one or two stars and it is a fine or an arrest; only somebody who shoots is shot at (untested) | Confirm in game; officers who spare bystanders |
| Weapons, fights and car theft around story houses | Missing | Kerosene 0.14 does it with about 20 patches of the game's code. High risk: only as an extra plugin, not in the menu |
| Jason's burnt house back in later chapters | Missing | Research: known to work through the save file. Needs its own save backup and a way back |
| Face, jaw, nose, makeup | Hair, clothes, models | Research: other mods swap face parts between characters, so a way exists |
| Height | Listed as *Known gap* | Stays open |
| Be a street person instead of swapping the model | *Character replacer*, *Clothes only* | Research |
| Story tools early (slim jim, snap gun) | *Give items*, repaired | Confirm in game |
| Mission or chapter choice | Missing | Not planned: it can break a save |
| Shorter texts, everything at a glance | Redesign, search, pins | Shorten long row texts bit by bit; technical details move to the wiki |

### Ideas from other projects (2026-12-21)

Ideas we would like to have too. Whom we thank for them: [credits](../CREDITS.md).

| Idea | Seen in | Fits as |
|---|---|---|
| Races without catch-up boost | gta6-honest-races | A switch in *Street race* or *Hardcore*; needs research |
| Load where you saved, with vehicle and weapons | gta6-load-where-saved | Built, untested: mod **Come back here** |
| Flash the lights and traffic makes way | Nosee Flash to Pass | Built, untested: *City traffic* (Better Life), see below |
| No police helicopters below four stars | gta6-no-heli-3stars | A switch in *Hardcore*; needs research |
| Finish a meditation at once | Gameplay Tools | A key in *Home and sleep* (Better Life) |
| District name every time you enter | show-me-the-logos | A small mod with VINCØ's own text |
| Fill or keep consumables | Kerosene 0.14.2 | Built, untested: *INVENTORY › Items & money › Food and drinks: top up* |
| Pause-menu rows, phone home picture | ViceHook 0.27 / 0.28 <!-- old names on purpose --> | Better ways for mods to add pages and pictures, in our own Lua API |

### Decided: the next four mods

All four are built since 2026-12-21, untested in game.

1. **Crew** – bodyguards with a saved name, look and weapons; the same group comes back with one key. With a car
   of their own that follows you, and three moods (*Quiet*, *Defend*, *Attack*).
2. **Come back here** – after a load you stand where you saved, with the same vehicle, weapons, time and weather; each
   part has its own switch.
3. **Flash to pass**, now *City traffic* in *Better Life* – flash your lights and the car ahead *may* make way. This is Leonida, so it often goes wrong: many
   drivers ignore you, some brake or honk back, and a few stop, get out and start a road rage (the one of *World
   events*). Sports cars rather race you, police rather look at you. How rude the drivers are is a setting.
4. **Rivals in *Street race*** – opponents who drive your recorded track, people of your *Crew* among them, without a
   catch-up boost. Part of *Better Life* now.

### Compared with other menus (2026-12-21)

Read: the feature lists of Kerosene 0.14.2, Riptide 1.16.2, VISE 0.9.5, MangoMenu beta 24, Project Genesis 3.0, bbc-mods,
WorkshopVI and about a dozen single mods. Not run. Only what VINCØ lacked on that day; what was built since stands below the table:

| Missing on 2026-12-21 | How others do it | For VINCØ | Effort |
|---|---|---|---|
| A key for any menu row | Kerosene, VISE: a key or chord runs the row with the menu closed; on foot, in a car or always | Menu | Small |
| Teleport to where you look | Riptide: a ray from the camera | Menu | Small |
| Blinkers and hazards | Persistent Cars: the game's indicator native | Menu | Small |
| Vehicle grip and downforce | Kerosene: extra downward speed each frame, growing with speed | Menu, Lab | Small |
| Ocean waves, flood, wet roads | VISE: the game's own water and wetness natives (all are in our native table too, with the same argument types) | Menu, Lab | Small, prove in game |
| Spawn, wear or give by hash | Kerosene, Riptide: type a hash, the game says what it is | Menu, Lab | Medium |
| Fill or keep consumables | Kerosene: the same wallet transaction as *Give items* | Menu | Small, once *Give items* is confirmed |
| Crime record and recognition cleared | VISE, Kerosene: records in memory or law natives | Menu, Lab | Medium |
| Named paint, 81 tyre sets, ride height, camber | Kerosene: parts from the game's own tables | *Vehicle workshop* | Medium |
| A part list and picture of the car you can turn | MangoMenu: reads the shapes from your own game files and draws them in the overlay | *Vehicle workshop* | Large |
| Camera on hat, watch or shoes while dressing | DeepPockets: a script camera on the real character | *Wardrobe* | Medium |
| Loadouts of clothes and guns in one press | DeepPockets, Kerosene | Menu | Medium |
| Collectibles on the map, found ones ticked off | Leonida Map Tracker: asks the game what you found | Own mod **Collector** | Medium |
| Fire, ambulance and bus jobs | WorkshopVI, Vehicle Missions | *Police duty* and *Taxi* grow into **City jobs** | Medium |
| Pet orders and tricks | TAMED: come, stay, sit, fetch, attack | *Pet dog* | Small |
| Home as a place to furnish | Vice Living | *Buy a home*, later | Large |
| Fight clubs, turf wars, zombie waves | Fight Club VI, Vice Wars, Leonida Undead | *Survival arena* first, the rest is well served already | Large |
| Tornado, black hole, meteors | Kerosene, Riptide, Genesis | One mod **Chaos**, off by default | Medium |
| Manual gearbox, launch and traction control | Kerosene: patches of the game's gearbox | Not planned: high risk | Large |
| Face, eyes, makeup | Character Creator, Modmee: swap face parts of other characters | Research, the way exists | Large |
| Twitch and TikTok control, AI voice chat | WorkshopVI, Leonida Voices | Not planned: needs the network | – |
| Multiplayer, aimbot | Spofy, Altify, Genesis | Not planned: VINCØ is single-player and no cheat for others | – |

**Built on 2026-12-21, untested:** the key for any row, teleport, blinkers, grip, water and wet roads, spawn by name or key,
top up food, crime record (Lab), tyre sets with ride height and camber, sets of clothes and weapons, Collector, City jobs, pet
orders (come, stay, fetch, attack; no *sit*, because no dog animation is known) and Chaos.
**Built since then, in testing:** a part list and a 3D picture of the car you can turn, and a wardrobe with close views (the *studios*), and furniture for your
home (*Home and sleep*; you cannot see it in the rooms yet). **Left on purpose:** face and
makeup, the manual gearbox, and everything that needs the network or other players.

## Older built-in mods

The older mods that stand alone (Partner, Pet dog, Courier jobs, Bounty, Police duty, Taxi fares, Speed records, Sandbox
guns) are still **in testing**. Map markers, Sleep, Buy a home, Cruise control and Route arrows are parts of *Better Life* now.
Their next step is confirmation in the game by testers ([beta programme](BETA.md)); fixes come from the test reports.
