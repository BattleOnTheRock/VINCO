# Known issues

What does not work, what is not finished and what nobody has seen working in the game yet. Checked for 1.0.0 on 2026-12-24, and brought up to 1.1 on 2026-12-30. What is said to be mended "after 1.0.0" is mended in 1.1.

> [!IMPORTANT]
> **1.0.0 runs on a new program.** The hook, the loader, the drawing, the Lua host and many parts of the menu were written anew for this version. They pass the tests outside
> of the game. **A complete run of the finished program on 2026-12-24: 5,718 checks passed, 31 failed, 257 need a person to look at the picture, 21 skipped.** It took about two and a half hours and did not crash. What this page and the menu call confirmed or measured was seen with the versions
> before, up to the test builds of December 2026, where it does not name 2026-12-24.

## Known not to work

| Row or idea | State |
|---|---|
| Plugins (`.asi`) made for ViceHook, VISE or ScriptHook VI | do not run with 1.0.0. With 1.1 they can run when VINCØ has the functions they ask for (in testing: tested outside the game, no real one has run in it yet). Each is off until you switch it on in *MODS › Library › Made for other loaders*. See [COMPATIBILITY.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/COMPATIBILITY.md) |
| Weapon damage, second way [Lab] | no effect (measured on 2026-12-22); the normal row *Weapon damage* works, 15 health became 107 at x5 |
| Kinds of the game's own map symbols | they cannot be hidden. The game takes the order for each kind, but its map stays the same (11 kinds switched on 2026-12-30). Our own list and our own symbols are not affected |
| *Shops and counters*: empty counters | on 2026-12-30 nobody stood at the counter of *Vetiver Minimarket* and of the *Grayson Motel*, and now and then another counter was empty for a while. At Caminos Associates the estate agent was missing. Then there is no service there |
| Lifts of the game | they do not open, so the storeys above cannot be reached that way |
| Police station of Hamlet: the garage | nobody has got into it yet. The doors for prisoners and the evidence room work |
| Hurt at your own arrest | an officer kneels beside you and helps; that the ambulance then reaches you has not been seen yet |
| Officers of the game | at three stars they never closed a road by themselves in our measurements. Roadblocks and strips are ours |
| Radio station select | removed: no working native found |
| Snow [Lab] | removed on 2026-12-20 because the game drew hail instead. In 1.1 it is back, with the snow cover the game has but never shows. Far away the woods stay green, and by day the flakes are small and a little grey |
| Tornado of *Chaos* and *Storm season* | it is drawn over the picture of the game, as everything a mod draws. So it lies in front of you and of houses that stand before it |
| Weapon workshop: finishes | the game refuses some finishes, for example on the AdB PD-90 (measured on 2026-12-28). The workshop says so. We are looking for the reason |
| *City services*: the way to the patrol car | after an arrest you can stand still once for about two seconds on the way (2 of 3 walks on 2026-12-28), then it goes on |
| After an arrest by the game | the game keeps its camera for up to half a minute after you are free (28 seconds on 2026-12-28) |
| Face and head shape | needs a change to the running code of the game; not built |
| Real mirror | works since 2026-12-22 (the car behind you showed where it had to, and on the drive it stayed level and in its place). Measured again by the automatic test on 2026-12-24: 0.02 degrees askew on average on the drive, 0.41 at most. It is a ray-traced reflection of the game, so ray tracing has to be on. The view from inside has none. A flat mirror shows true sizes: a car closer than about 17 m behind you is below its edge at the normal size, the curved mirror shows more. A low ceiling or a lorry in the way takes it away. The wide glass is an object of the game made of two pieces, and the edge between them can show as a cut down its middle; why the game draws the halves apart is not known yet. *Rear-view picture › Drawn view* does not need any of this |
| Reversing camera as a small picture | no mirror glass ever showed it, not on 2026-12-24 either; the whole view turns instead, whichever picture is chosen, and that works |
| A car you just used and deleted | in the test of 2026-12-22 it stood at the same place again about every 30 seconds; most likely the game brings back the car you used last. Drive another car, or delete it once more |
| *Body feedback*: the swaying view | did not show in the tests of 2026-12-22, and with another camera shake it did not show on 2026-12-24 either. Solved in 1.1: the mod turns the view a little itself, and in the test of 2026-12-25 it could be seen out of breath, shivering, too hot and drunk. Only on foot, not in a car. Sweat, wet clothes, blood and the heartbeat work |
| *Civil war* | the troops stay when the menu is reloaded during a war; switch the war off first |
| The studios | a studio stays open when a cutscene begins while it is open. Leaving the car while a version of it is tried is not handled either |
| Displays on other screens | the widgets, the panels and the phone are laid out for 16:9 |
| *Rides*: the cab | a cab can still fail to reach you: on the morning of 2026-12-24 two cabs, called beside a divided road, were put closer to you once and did not come within 78 seconds. The mod gives up then, and you pay nothing. They drive more briskly since, and the one cab called with this version the same evening arrived, after it had been put closer once |
| *Car trade*: the car that is brought to you | in 1.0.0 it can end up on top of another car in a full car park (seen on 2026-12-24); have it brought to you beside an open road. Mended after 1.0.0 and tested outside the game only: it looks for a free place first, and waits in the yard for up to three minutes when there is none. *Backroom*, *Market apps*, *Big jobs*, *City jobs*, *Crew*, *Air service*, *Come back here*, *Partner*, *Street race*, *Work* and *Police duty* do the same. They see vehicles and people, no walls and no things |
| *City services*: the patrol car for others | the patrol car that takes somebody away did not come on 2026-12-24: it started 186 m away beside a divided road, got stuck twice and gave up. It has not been seen working since the test builds of 2026-12-22 and 2026-12-23. Mended after 1.0.0 and tested outside the game only: it starts nearer and is put closer when its road leads away. The one that fetches you in *Arrest as a scene* came on 2026-12-24 |
| *Backroom*: the car you buy | stood 13 degrees askew to the road in 1.0.0 (2026-12-24). Mended after 1.0.0 and tested outside the game only: a car that stands askew gets another place |
| *Crew*: their own car | in 1.0.0 its driver is told only once to follow you, so the car can fall behind for good. Mended after 1.0.0 and tested outside the game only: the driver is told again on the way |
| *Crew* and *Partner*: the submachine gun | in 1.0.0 it is a tactical rifle. Mended after 1.0.0: a Vom Feuer VF5 |
| People with raised hands | in 1.0.0 the game lets the hands down after 20 seconds, whatever a mod asked for (measured on 2026-12-25). Mended after 1.0.0: they are told again before that |
| Names on the world map | the names stand where they should, but in 1.0.0 some lie over the tabs, the money and the key prompts of the game's map page, and the counties stand there twice, because the game writes them as well (pictures of 2026-12-24). Mended after 1.0.0 and tested outside the game only: names fade out before these places, and what the game writes itself is left out. Still open: a name can lie over the box that describes a marker, because the game does not say where that box is |
| Loading an older save after you bought something from a mod | in 1.0.0 it gives the money back and leaves you the thing: car, home, coins or goods. Mended after 1.0.0 and tested outside the game only: VINCØ keeps the data of all mods with every save of the game and brings it back when you load that save (*SETTINGS › System › Mods follow your saves*). When it is not certain which data belongs to the save, you are asked once. A save made before this change, or without VINCØ, is not known: then the mods keep what they have, and those that sell something ask, undo it or pay for it. Whether a real load is recognised can only be seen in the game. Settings and keys of the mods never go back |
| *Collector* (Lua mod) | asks the running game what there is, in the language you play in. Its 60 checks passed on 2026-12-24 with the version before; nobody has compared its counts with the bag by hand yet. It knows no places where things lie |
| Gravity | on foot it works for you (a fall of 3.4 m took 1.05 s instead of 0.80 s, measured on 2026-12-24), and for vehicles (your own car took 2.08 s instead of 1.08 s for 6 m, 2026-12-24; an empty one 1.88 s instead of 1.11 s, 2026-12-23). Other people on foot fall as always, and vehicles are held up only while they fall within 80 m of you |
| Vehicle weight [Lab] | the chosen weight stays since 2026-12-22 (1,945 kg became 2,918 kg and went back); how it feels at the wheel has not been judged by a person |
| Night vision [Lab] | the game's own night vision effect does not start in this build (the game reports it off at once); *Vision filter › Tactical night vision* gives the look |

**A dark strip along the bottom of the picture** in the dark is not from the menu. VODKA 0.8.1 draws it with its upscaler on *ultra quality* in 4K, always
at 85 % of the height. With *quality* it was gone in all 59 test pictures (2026-12-22). Set the upscaler to *quality* if you see it.

### Homes with rooms

Four caravans in Port Gellhorn and two small flats have rooms behind their own front door and are for sale. We walked through all six on 2026-12-30; buying
one and living there has only been tested outside the game. More of them come with the switch *Homes with rooms, in testing* of *Home and sleep*, off at first. Places
where somebody goes for you or a door stays shut are not for sale. Most homes have no rooms at all.

### Record, court and gun permit

Found on 24 December 2026 by reading the code of the Lua mods, not by playing. **They are in 1.0.0, and they are mended in the source since the
same evening.** The mends pass the tests outside the game; nobody has seen them in the game yet.

| What happens in 1.0.0 | Since the mend |
|---|---|
| **Giving yourself up wipes the slate.** Everything open that has no fine to pay is closed with it, even a robbery | only what belongs to this pursuit is closed, and a severe matter is not paid off with a fine. What was open before stays open |
| **Something stays open and there is nothing to pay**, when *Record and court* or its *Summons to court* is off. It blocks *Police duty* and the gun permit | a day later a penalty order names a sum, and paying it closes the matter. Switched on later, the court takes over what is still open |
| **Violence is missing from the record** | shooting, hurting and killing are written down when you have stars, when an officer sees it or when a witness reports it. One matter for each pursuit, with the worst charge, and never in a mission. Running somebody over stays a driving offence |
| **Convicted counts as clean** | a conviction counts for 3, 10 or 20 days of the game, by how grave it was. *Police duty* takes nobody for so long, and the gun permit waits after anything graver than a small matter. Probation bars both |
| **A gun permit is never taken away** | it is withdrawn for some days after violence or a severe verdict, with a letter that names the reason and the end. Afterwards it is valid again by itself |
| **There are two gun permits** with different rules, one in *Economy & money balancer* and one in *Licence and wallet* | one permit with one set of rules. The wallet keeps it while it is on, else Economy does; permits you have are taken over |
| **Jason and Lucia share one record** | each has a record, summonses and verdicts of their own. What was shared before goes to the one you play first |

## Work in progress

| Item | State |
|---|---|
| Update from 0.10.0 or older by hand | the first start can end with a window that asks you to start the game once more; that is meant to be so ([why](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/INSTALL.md#from-0100-or-older-to-100)). With `install-vinco.ps1` it does not happen |
| Crash report | the versions before never got to write one under VODKA. Since 1.0.0 it is done another way; only a real crash can show whether it works |
| Recorder (`tools/recorder`) | **pre-alpha**, since 2026-12-28. Two short shoots on one PC worked, with sound and cutting. The film is only as smooth as the game runs. Other cards, two screens and long films are not tested. It is a download of its own. H.264 is the usual setting; a film that broke off is repaired. HEVC can be chosen, but an HEVC film that broke off cannot be repaired. What its panel does with clips, cameras and rides has hardly been tried by hand. While a talk window is open, its key does nothing: end the talk first, then stop the recording. Microsoft flags the program, which I think is a false alarm, see [#17](https://github.com/BattleOnTheRock/VINCO/issues/17) |
| Paint with a sheen | with some kinds of paint a new colour does not always show, because the sheen of the first one lies over it. The workshop says so. Painting anew did not help in the test of 2026-12-28; planned for later |
| Game pads | the menu can be driven with a pad (*SETTINGS › Menu*), off at first. **Not tested**: nobody with a pad has tried it for us yet. The setup before the game starts needs a mouse or a keyboard |
| Garage expander (more cars than spots) | *Garage copy › COPY* is confirmed in game (2026-12-17, kept after saving and loading); *All garages: 10 spots* and *Garage copy › REMOVE* are Lab rows waiting for their in-game test ([GARAGE-RESEARCH.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/GARAGE-RESEARCH.md)) |
| Auto-rob and auto-sell vehicles | planned; needs a native trace of a robbery and a sale done by hand |
| Hiding the game's HUD and minimap | works since 2026-12-21 by skipping the game's drawing of these layers (this build has no DISPLAY_HUD native); no longer a Lab row. The game draws its minimap only together with its HUD, so hiding the HUD takes the minimap away as well. Both come back by themselves while a mission runs, while the game does not say for five seconds whether one does, and when you die or are arrested, with a line in the log each time (`gamehud:`); in a mission that the test pretends they came back and went away again (2026-12-24); **a real mission has not been tried yet**. If you miss an objective, switch *ME › View › Hide the game's HUD* off. The crosshair and the ammunition go with the HUD; the menu's own crosshair and *Weapon* widget stand in for them and need testers |
| The displays as a whole (sets, centred places, magnet, *Put all in order*, *What is shown when*) | new on 2026-12-24. In a short run in the game the same evening no display lay on another, on foot, in a car and in a mission; nobody has played with it for long yet. Places and settings of an older version stay as they were, with two exceptions: hunger, thirst and rest stand in the *Status* and no longer in a box of their own while the status is on, and a display that stood almost in the middle is centred once |
| Choosing and placing displays on the start screen | new on 2026-12-24. In a short run in the game every display stood where its copy on the page had stood. The menu takes the choice over once, when you are in the game; without a new choice nothing is changed |
| Our own minimap | new on 2026-12-24, off at first. In its first test run in the game the streets and their names were right and it cost next to nothing; nobody has played with it for long yet. It asks the game for its roads while you play, so it fills up in the first seconds, and it knows no houses, parks or railways. Water is missing too as long as the game does not say where it is. The markers of the game's missions are not on it: with *Minimap: hide the game's own* the game's map comes back in a mission |
| Your own radio | new on 2026-12-24, off at first. Measured in the game on 2026-12-25 and 26: it plays, holds its place and ends; nobody has listened to it there yet. The game's radio can play at the same time; switch that off in the vehicle. *The game's own radio › Off while mine plays* is a Lab row, because it is not proven that the game obeys ([radio.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/radio.md)) |
| *Which mod crashes the game?* | new on 2026-12-26, tested outside the game only. A crash that comes seldom can lead it astray: *It was fine* is only true when you have played long enough. It looks through our own mods and the parts of Better Life; those of others are only named |
| *DualSense*: light bar and triggers [Lab] | new on 2026-12-26, off at first. **Nobody has tried them on a pad yet**, neither by cable nor by Bluetooth; they are built from the public description of SDL and of the pad. A vibration of the game goes first, so in a car that always vibrates the triggers may change late. When the game is killed, the triggers can stay stiff until the pad is switched off and on |
| Clock, finds, carried weapons, swim and climb, flight and boat, cabin, hit marker | new on 2026-12-24, off at first, not seen in the game yet |
| Bone aim | planned, not started |
| Other compatibility layers | 24 layers are recognised, but only VODKA and CNF-Larp were really tried. The painter for Wine without Direct2D has run in tests on Windows only. The Mac is not tested. VODKA is the test layer since 2026-12-19 (CNF-Larp up to 0.5.0); Linux worked through Wine / Proton with VODKA and the versions before 1.0.0; the new hook loads there, but in 1.0.0 the menu stays invisible under Proton, because its `dxgi.dll` (DXVK) lacks a function that Direct2D needs ([issue 18](https://github.com/BattleOnTheRock/VINCO/issues/18)). 1.1 draws the menu with a painter of its own then, not tried on Linux yet. Other layers are not tested. With victory-bogdy for AMD the start can end in a white screen ([issue 16](https://github.com/BattleOnTheRock/VINCO/issues/16)), because it takes the VINCØ start screen for the game's window; 1.1 waits until the game runs, not tested in the game yet. |
| Minimal second design | built 2026-12-16: *SETTINGS › Menu › Panel style › Mini bar (left)*, a small bar with the functions used most, in seven tabs; optional, the full screen stays the default; both designs switch at once while the menu is open |
| German and Spanish | since 1.0.0 (*SETTINGS › Menu › Language*); Spanish was not proofread by a native speaker, some messages are English only |
| Online protection 0.1 | planned, not started (fair play, see the [roadmap](https://github.com/BattleOnTheRock/VINCO/blob/main/ROADMAP.md#after-100)): blocks the menu's functions and Lua mods as soon as the game is in an online session. VINCØ is and stays a single-player project |

## Done since 0.9.0

These were listed here as planned: the **update check** (opt-in, *SETTINGS › System › Updates*; see
[Privacy and safety](https://github.com/BattleOnTheRock/VINCO/blob/main/README.md#privacy-and-safety)) and the **bug tracker** – [issue forms](https://github.com/BattleOnTheRock/VINCO/issues/new/choose)
for bugs, ideas, Lua mods and beta results, with labels by area and maturity. The [roadmap](https://github.com/BattleOnTheRock/VINCO/blob/main/ROADMAP.md) lists everything done.

## Not yet confirmed in game

Rows that work in theory and need testers: top speed with engine power, the reworked riot
and Civil war, Prop sweep, the garage experiment, the character replacer and
Survives heavy explosions (the first version had no effect; reworked). The state of each row is in [FEATURES.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/FEATURES.md); reports with
the log lines are very welcome.

**Save protection and the page Saves are new** (*SETTINGS › System*). The protection is off until you set it to Ask or Locked. What is not proven there:

- Whether the game really keeps the weapons you give yourself, a cleared crime record, a car made yours, the story values and the uncovered map. The page *Saves* says so beside each of them; they are held back all the same.
- Changing a car you keep (paint, parts, police look), the time and the place go into the save as well. The protection does not ask for them.
- A mod's own calls into the game are only checked for the few functions known to change a save. Plugins (`.asi`) are not checked at all.
- Older copies of your saves (`saves.before-vinco-...` beside the game's own folder) stay where they are. New ones lie in VINCØ's own folder, the newest ten.

**Saving in a borrowed body** (*Become the person you aim at*, *Hulk form*, *Character replacer*) is new since 1.0.0 and has only been tested outside the game. The save knows only Jason and Lucia. When you open the game's page for
saving or loading in somebody else's body, VINCØ closes it, takes you back to your own character and says so; open it once more then. The replacer waits meanwhile. What is not covered:

- **The game's automatic save cannot be held up.** It comes about once a minute and is written with the borrowed body. VINCØ says so (at most every ten minutes, and each time in the log). Before you stop playing, go back to your own character and let the game save again.
- That the page for saving is found, from the pause menu and at a bed, has not been seen in the game. If it is not, only the message after the save remains.
- When your own character is gone or the way back fails, the page stays open, so that you can load your last save.

**All Lua mods are in testing.** They pass the automatic tests outside the game. Each of the 91 mods and parts of
1.1 went through its own test in the game as well, between 26 and 30 December 2026; most were changed again afterwards, and most of what they do has still not been watched by a person.
23 of them came after 1.0.0. [MODS.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/MODS.md) names the state of each mod and says which functions are not
connected yet.

**The automatic test in the game.** Three long runs on 2026-12-22 tried the menu and the mods inside the game with the test builds, a fourth one the finished program. The newest one,
on 2026-12-24: 5,718 checks passed, 31 failed, 257 need a person to look at the picture, 21 were skipped. Of the 31, 10 belong to mods and stand
in the table above, 8 to parts of the menu that are mended since (below), and 13 to the checks themselves: they read the wrong value, were too
strict or had bad luck with the place.

**Release test and your save.** (In 1.0.0, and in the test version of later ones: [Tests in the game](https://github.com/BattleOnTheRock/VINCO/blob/main/tests-in-game/README.md).) If the game closes while the test moves money (the parts Money, Homes, Prison), the automatic save can be short
by that amount: run these parts from a save you do not need. The pictures of every run stay in `mods\VINCO\logs`; old folders are
yours to delete.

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
