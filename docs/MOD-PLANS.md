# Plans for the built-in mods

Where each built-in Lua mod should go next. **Everything here is a plan, not a promise**, and every mod named here is
**untested in game** until the [changelog](../CHANGELOG.md) says otherwise. Plans are updated with each daily update
(see *Daily update* in the [roadmap](../ROADMAP.md)). Heavy, continuous or experimental work stays a Lua mod (off by
default) so the menu itself stays fast.

Status words: **untested** = built and passing the automatic tests, not yet seen working in the game; **in testing** =
testers are checking it; **confirmed** = seen working in the game.

## New in 0.10.0 (pre-release, all untested)

| Mod | Now | Next steps |
|---|---|---|
| Photo mode | One key: world stopped or slowed, clock frozen, free camera, everything VINCØ draws hidden; screen filters; all back on the same key | Check that the free camera moves with the world stopped; field of view and depth-of-field rows if the game offers them; a photo counter; hide the game's own HUD as well once a safe native is confirmed |
| Train driver | Speed, stops at stations, whistle, leave the station, indestructible train, jump on the nearest train | First: confirm that trains run in this build. Then: a timetable job (drive station to station on time, paid by punctuality), passengers, a cab view camera, signals |
| Street race | Record tracks by driving, 3D-arrow checkpoints, countdown, best times and splits, laps | AI rivals from the street's own cars, a ghost of your best lap, sharing tracks as a file, races to your map waypoint, sprint and drift scoring |
| World events | Eight small events with people already in the street: purse snatcher, broken-down car, street fight, road rage, mugger, hitchhiker, car thief, lost wallet | More small events (a fainted person, a lost tourist, a street performer, a runaway dog); then the bigger ones below; a reputation that changes how people react to you |
| Hardcore | Realistic and Hardcore levels: slow or no healing, more damage, limping, short breath, deadly headshots, shot cars stall, hospital bills, seatbelt, police that remember your car, speeding fines | Confirm the seatbelt flag and the headshot native; eating and sleeping needs (with the Sleep mod); faster fuel use once a fuel setter is found; weapon jamming; witnesses who call the police |

## Bigger plans (later, each its own mod)

| Plan | Idea | Needs first |
|---|---|---|
| Survival arena | Waves of enemies around a point you pick, points and weapon rewards, a best score | Spawning confirmed in game (Labs), relationship groups |
| Police that do not forget | A lasting record across sessions: wanted posters, more police where you were seen, bribes or a lawyer to clear it | The *Police remember your car* part of Hardcore confirmed |
| Camping | Pitch a tent anywhere, sleep and save time, a campfire that heals slowly | A safe way to place props (spawning in Labs) |
| Non-game models | Load models that are not in the game, as a mod | Research; not before 1.0 |

## Older built-in mods

All fourteen older built-in mods (Partner, Map markers, Sleep, Pet dog, Courier jobs, Bounty, Buy a home, Cruise
control, Police duty, Taxi fares, Speed records, Route arrows, Sandbox guns, Threat arrows) are still **in testing**.
Their next step is confirmation in the game by testers ([beta programme](BETA.md)); fixes come from the test reports.
