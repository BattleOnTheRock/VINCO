# Known issues

What does not work, what is not finished and what nobody has seen working in the game yet. Checked for 1.0.0 on 2026-12-24.

> [!IMPORTANT]
> **1.0.0 runs on a new program.** The hook, the loader, the drawing, the Lua host and many parts of the menu were written anew for this version. They pass the tests outside
> of the game. **A complete run of the finished program on 2026-12-24: 5,718 checks passed, 31 failed, 257 need a person to look at the picture, 21 skipped.** It took about two and a half hours and did not crash. What this page and the menu call confirmed or measured was seen with the versions
> before, up to the test builds of December 2026, where it does not name 2026-12-24.

## Known not to work

| Row or idea | State |
|---|---|
| Plugins (`.asi`) made for ViceHook | do not run with 1.0.0: they need that hook, and only one can be in the game. Lua mods go on working. See [INSTALL.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/INSTALL.md#other-hooks-and-plugins) |
| Weapon damage, second way [Lab] | no effect (measured on 2026-12-22); the normal row *Weapon damage* works, 15 health became 107 at x5 |
| Radio station select | removed: no working native found |
| Snow | removed 2026-12-20: build 1.0.2.1 draws hail instead of snow |
| Face and head shape | needs a change to the running code of the game; not built |
| Real mirror | works since 2026-12-22 (the car behind you showed where it had to, and on the drive it stayed level and in its place). Measured again by the automatic test on 2026-12-24: 0.02 degrees askew on average on the drive, 0.41 at most. It is a ray-traced reflection of the game, so ray tracing has to be on. The view from inside has none. A flat mirror shows true sizes: a car closer than about 17 m behind you is below its edge at the normal size, the curved mirror shows more. A low ceiling or a lorry in the way takes it away. *Rear-view picture › Drawn view* does not need any of this |
| Reversing camera as a small picture | no mirror glass ever showed it, not on 2026-12-24 either; the whole view turns instead, whichever picture is chosen, and that works |
| A car you just used and deleted | in the test of 2026-12-22 it stood at the same place again about every 30 seconds; most likely the game brings back the car you used last. Drive another car, or delete it once more |
| *Body feedback*: the swaying view | did not show in the tests of 2026-12-22, and with another camera shake it did not show on 2026-12-24 either. Sweat, wet clothes, blood and the heartbeat work |
| *Rides*: the cab | a cab can still fail to reach you: on the morning of 2026-12-24 two cabs, called beside a divided road, were put closer to you once and did not come within 78 seconds. The mod gives up then, and you pay nothing. They drive more briskly since, and the one cab called with this version the same evening arrived, after it had been put closer once |
| *Car trade*: the car that is brought to you | in a full car park it can end up on top of another car (seen on 2026-12-24): the place beside the road is not checked for parked cars. Have it brought to you beside an open road |
| *City services*: the patrol car for others | the patrol car that takes somebody away did not come on 2026-12-24: it started 186 m away beside a divided road, got stuck twice and gave up. It has not been seen working since the test builds of 2026-12-22 and 2026-12-23. The one that fetches you in *Arrest as a scene* came on 2026-12-24 |
| *Backroom*: the car you buy | stood 13 degrees askew to the road (2026-12-24) |
| Names on the world map [Lab] | the names stand where they should, but some lie over the tabs, the key prompts and the description box of the game's map page, and some districts stand there twice, because the game writes them as well (pictures of 2026-12-24) |
| Loading an older save after you bought something from a mod | gives the money back and leaves you the thing: car, home, coins or goods. That goes for every mod that sells something. The mods keep their own book, and the game's save knows nothing of it. A mend needs a mark in the save itself; it is planned for a later version |
| *Collector* (Lua mod) | asks the running game what there is, in the language you play in. Its 60 checks passed on 2026-12-24 with the version before; nobody has compared its counts with the bag by hand yet. It knows no places where things lie |
| Gravity | on foot it works for you (a fall of 3.4 m took 1.05 s instead of 0.80 s, measured on 2026-12-24), and for vehicles (your own car took 2.08 s instead of 1.08 s for 6 m, 2026-12-24; an empty one 1.88 s instead of 1.11 s, 2026-12-23). Other people on foot fall as always, and vehicles are held up only while they fall within 80 m of you |
| Vehicle weight [Lab] | the chosen weight stays since 2026-12-22 (1,945 kg became 2,918 kg and went back); how it feels at the wheel has not been judged by a person |
| Night vision [Lab] | the game's own night vision effect does not start in this build (the game reports it off at once); *Vision filter › Tactical night vision* gives the look |

**A dark strip along the bottom of the picture** in the dark is not from the menu. VODKA 0.8.1 draws it with its upscaler on *ultra quality* in 4K, always
at 85 % of the height. With *quality* it was gone in all 59 test pictures (2026-12-22). Set the upscaler to *quality* if you see it.

### Record, court and gun permit

Found on 24 December 2026 by reading the code of the Lua mods, not by playing. They are mended before anything new is built on these parts
([what comes after 1.0](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/ROADMAP.md)).

| What happens | When | A way round it |
|---|---|---|
| **Giving yourself up wipes the slate.** Everything open in your record that has no fine to pay is closed with it, even a robbery | *Police Supremacy* is on and you give yourself up at one or two stars. Only a matter for which *Record and court* has already sent a summons stays | none. With *Record and court* on, the heaviest matter usually gets its summons first and stays |
| **Something stays open and there is nothing to pay.** A middle matter blocks you for 20 days of the game, a severe one for good: *Police duty* gives you no shift and no tasks of the higher ranks, and *Licence and wallet* refuses the gun permit with *Pay your fines first* | *Police Supremacy* is on, and *Record and court* or its *Summons to court* is off. It comes from other mods (a robbery in *Big jobs*, a car theft in *Street life*) and from *Police Supremacy* itself (driving away from a stop, reported by a witness). Switching the court on later does not help: it only hears what happens from then on | have *Record and court* on from the start, or press *Wipe the record* on the page of *Police Supremacy*, which empties all of it |
| **Violence is missing from the record.** Shooting, hurting or killing somebody is not written down as what it was | always, except when you attack the officer at a *Traffic stop*. Running somebody over is a driving offence. After a shooting you find at most *reported by a witness* or *gave yourself up*. Robbery and car theft are written down only inside the events of the mods | none |
| **Convicted counts as clean.** You can start a shift with the police or apply for a gun permit on the day of the verdict, also on probation | *Police duty* and *Licence and wallet* only ask for what is still *open*, and a verdict closes the matter. Older matters only raise the chance of the next conviction, for 20 days | none |
| **A gun permit is never taken away** | after any verdict and any offence. Court and police only take the driving licence. A forged permit is the exception: an officer who looks closely takes it | none |
| **There are two gun permits,** one in *Economy & money balancer* and one in *Licence and wallet*, with different rules: the first only looks for unpaid police fines, the second at the whole record | you use both parts. *Licence and wallet* takes over a permit you have when you set it up, but nothing goes back: switch it off, and a permit you got there is gone. A check that is still running when you set it up is lost with its fee | keep *Licence and wallet* on once you use it, apply there, and let a running check end first |
| **Jason and Lucia share one record.** What one of them did stands in the record of the other, and so do summonses and verdicts | you play both. Licence, money, work and needs are kept for each of them; the record of *Police Supremacy* and the matters of *Record and court* are not | none |

## Work in progress

| Item | State |
|---|---|
| Update from 0.10.0 or older by hand | the first start can end with a window that asks you to start the game once more; that is meant to be so ([why](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/INSTALL.md#from-0100-or-older-to-100)). With `install-vinco.ps1` it does not happen |
| Crash report | the versions before never got to write one under VODKA. 1.0.0 does it another way; only a real crash can show whether it works |
| Game pads | the menu can be driven with a pad (*SETTINGS › Menu*), off at first. **Not tested**: nobody with a pad has tried it for us yet. The setup before the game starts needs a mouse or a keyboard |
| Garage expander (more cars than spots) | *Garage copy › COPY* is confirmed in game (2026-12-17, kept after saving and loading); *All garages: 10 spots* and *Garage copy › REMOVE* are Lab rows waiting for their in-game test ([GARAGE-RESEARCH.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/GARAGE-RESEARCH.md)) |
| Auto-rob and auto-sell vehicles | planned; needs a native trace of a robbery and a sale done by hand |
| Hiding the game's HUD and minimap | works since 2026-12-21 by skipping the game's drawing of these layers (this build has no DISPLAY_HUD native); no longer a Lab row. The game draws its minimap only together with its HUD, so hiding the HUD takes the minimap away as well. Both come back by themselves while a mission runs, while the game does not say for five seconds whether one does, and when you die or are arrested, with a line in the log each time (`gamehud:`); in a mission that the test pretends they came back and went away again (2026-12-24); **a real mission has not been tried yet**. If you miss an objective, switch *ME › View › Hide the game's HUD* off. The crosshair and the ammunition go with the HUD; the menu's own crosshair and *Weapon* widget stand in for them and need testers |
| The displays as a whole (sets, centred places, magnet, *Put all in order*, *What is shown when*) | new on 2026-12-24. In a short run in the game the same evening no display lay on another, on foot, in a car and in a mission; nobody has played with it for long yet. Places and settings of an older version stay as they were, with two exceptions: hunger, thirst and rest stand in the *Status* and no longer in a box of their own while the status is on, and a display that stood almost in the middle is centred once |
| Choosing and placing displays on the start screen | new on 2026-12-24. In a short run in the game every display stood where its copy on the page had stood. The menu takes the choice over once, when you are in the game; without a new choice nothing is changed |
| Our own minimap | new on 2026-12-24, off at first. In its first test run in the game the streets and their names were right and it cost next to nothing; nobody has played with it for long yet. It asks the game for its roads while you play, so it fills up in the first seconds, and it knows no houses, parks or railways. Water is missing too as long as the game does not say where it is. The markers of the game's missions are not on it: with *Minimap: hide the game's own* the game's map comes back in a mission |
| Your own radio | new on 2026-12-24, off at first, nobody has heard it in the game yet. The game's radio can play at the same time; switch that off in the vehicle. *The game's own radio › Off while mine plays* is a Lab row, because it is not proven that the game obeys ([radio.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/radio.md)) |
| Clock, finds, carried weapons, swim and climb, flight and boat, cabin, hit marker | new on 2026-12-24, off at first, not seen in the game yet |
| Bone aim | planned, not started |
| Other compatibility layers | VODKA is the test layer since 2026-12-19 (CNF-Larp up to 0.5.0); Linux worked through Wine / Proton with VODKA and the versions before 1.0.0; the new hook has not been tried there yet. Other layers are not tested |
| Minimal second design | built 2026-12-16: *SETTINGS › Menu › Panel style › Mini bar (left)*, a small bar with the functions used most, in seven tabs; optional, the full screen stays the default; both designs switch at once while the menu is open |
| German and Spanish | since 1.0.0 (*SETTINGS › Menu › Language*); Spanish was not proofread by a native speaker, some messages are English only |
| Online protection 0.1 | planned after 1.0.0 (fair play, see the [roadmap](https://github.com/BattleOnTheRock/VINCO/blob/main/ROADMAP.md#after-100)): blocks the menu's functions and Lua mods as soon as the game is in an online session. VINCØ is and stays a single-player project |

## Done since 0.9.0

These were listed here as planned: the **update check** (opt-in, *SETTINGS › System › Updates*; see
[Privacy and safety](https://github.com/BattleOnTheRock/VINCO/blob/main/README.md#privacy-and-safety)) and the **bug tracker** – [issue forms](https://github.com/BattleOnTheRock/VINCO/issues/new/choose)
for bugs, ideas, Lua mods and beta results, with labels by area and maturity. The [roadmap](https://github.com/BattleOnTheRock/VINCO/blob/main/ROADMAP.md) lists everything done.

## Not yet confirmed in game

Rows that work in theory and need testers: top speed with engine power, the reworked riot
and Civil war, Prop sweep, the garage experiment, the character replacer and
Survives heavy explosions (the first version had no effect; reworked). The state of each row is in [FEATURES.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/FEATURES.md); reports with
the log lines are very welcome.

**All Lua mods are in testing.** They pass the automatic tests outside the game. In the run of 2026-12-24 every mod that existed then passed or
failed its checks in the game; most of what they do has still not been watched by a person. Eighteen of the 69 mods and parts are new since, and
nearly all the others grew. 4 of the new ones went through their own test in the game the same evening; the extended ones have not run there again yet. [MODS.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/MODS.md) names the state of each mod and says which functions are not
connected yet.

**The automatic test in the game.** Three long runs on 2026-12-22 tried the menu and the mods inside the game with the test builds, a fourth one the finished program. The newest one,
on 2026-12-24: 5,718 checks passed, 31 failed, 257 need a person to look at the picture, 21 were skipped. Of the 31, 10 belong to mods and stand
in the table above, 8 to parts of the menu that are mended since (below), and 13 to the checks themselves: they read the wrong value, were too
strict or had bad luck with the place.

**What the tests of December 2026 found is mended in 1.0.0**, as far as it is not named on this page: natives that were cut off without a word, a menu that stayed away after a
fault, settings of a mod that got lost when another program held the file, a cruise control that pushed a car with a dead engine. Nobody has checked these one by one in the game yet. The list: [release text](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/releases/1.0.0.md#mended-while-the-program-was-written-anew).

**Failed in the run of 2026-12-24 and mended since.** Not seen in the game again yet:

- *Weapon workshop*: no part went on a weapon, and none came off.

Tried again in the game later that day, and working:

- *Vehicle workshop*: a wheel that does not fit (*Wheel 38*) threw other parts off, and they did not come back.
- *Stance*: a standing car kept its height at every step of the ride height.
- *Police car to keep*: the new car stood beside its place and in the air.
- *Police look on this car*: no part went on a normal car.
- *Police sight* while you have a star: the check read a value of the game that says nothing then. The widget itself was right at all nine places; it uses another value now.

**Corrected after a later run on 2026-12-22, not seen in the game again yet:** the road in
the drawn rear view (the picture of 2026-12-24 was taken beside the road and shows none).

**Seen working since:** the cab with its body and roof sign, one phone at a time, a motel door in *Homes*,
people in *Conversations* who run away, fight back or raise their hands; in the run of 2026-12-24 also what somebody wears, the car's own list of parts,
vehicle parts that go on (paint, wheels and a body part) and *Car care*, where a badly worn engine runs on; that evening a *Rides* cab that is brought back near you, and
*Bleeding out* with its ambulance.

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
