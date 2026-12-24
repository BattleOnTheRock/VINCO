# The built-in mods

VINCØ 1.0.0 brings **20 single Lua mods** and the bundle **Better Life with 49 parts**. This page has one block for each: what it does, how to switch it on, its keys, its state, and where ideas and data came from.

<!-- stage:start -->
> [!IMPORTANT]
> **Many mods are not finished. They are a first stage.** The switch, the settings and the panels are there, but not every function
> behind them is connected yet. Read the mods as a base that grows, not as finished features.
>
> **Example, talking to people:** people answer and react to what you say. But only those who told you their name remember you
> for long, and new sentences are only text: the voice has just a few short lines for them.
>
> Every block below carries one of these marks, and says what is still missing:
>
> | Mark | Meaning |
> |---|---|
> | 🟢 **Connected** | Its functions are linked to the game and to each other. That does not mean it has been tested for long |
> | 🟡 **Partly connected** | It can be used, but named functions are missing or do nothing yet |
> | 🔴 **Groundwork** | The base is there, the game logic behind it still has to be built |
<!-- stage:end -->

**The count:** 49 mods and parts are connected 🟢, 20 partly 🟡, none is only groundwork 🔴. The line *Connected* in each block says what is missing. The code was read for it; whether a mod has been tested stands in the line *State*.

The talk menu is part of the menu and no mod. It is 🟡 partly connected. What is still missing: without *Conversations* small talk is one of a few fixed lines without a voice; without it people also forget you when the game closes; who comes along does so on foot only.

**Please read this first**

- These mods are my own work, written for VINCØ. Where an idea, a finding or a list came from somebody else, the block says so in the line *Ideas and data*. No code of others is in them. Thanks to everybody named there: [CREDITS.md](../CREDITS.md); the licences of the lists and the open data: [NOTICE.md](../NOTICE.md).
- They have the same licence as the menu: free to use, not for sale. [In plain words](../LICENSE-EXPLAINED.md).
- In the run of 2026-12-24 all Lua mods of that day passed or failed their checks in the game; most of what they do has **still not been watched by a person**. They pass their automatic code tests: 10,255 checks passed, 0 failed, 77 can only be answered by the game.
- A check in the game presses a switch or sets a value and reads the result. It does not play the mod.
- **The numbers in the line *State* are from the complete run of the finished program on 2026-12-24.** They count the mod's own test and the parts of the run that tried it in the street. What is dated earlier was seen with the test builds of December 2026.
- **New since that run:** eighteen of the mods below are new, and nearly all the others grew. 4 of the new ones went through their own test in the game the same evening; the extended ones have not run there again yet. The line *State* says it for each.
- Back up your saves. Autosave can keep what a mod changed.

## Switching a mod on

1. Open the menu, then *MODS › Library*.
2. Click a mod: its page says what it is, what it needs and how it works. Switch it on there.
3. *Better Life* opens as areas with its parts; each part has its own switch.
4. Every key below is only the default. Change it on the page of the mod. "No key yet" means: give it one there if you want one.
5. Switching a mod off is meant to put back what it changed. Tell us when it does not.

Every mod is off until you switch it on. Mods that put people or vehicles into the world need *SETTINGS › Labs* with experimental spawning.

Panels and questions of all mods share three keys: <kbd>J</kbd> yes, <kbd>N</kbd> no, <kbd>E</kbd> use. They can be changed, too.

## Overview

**Single mods:** [Air service](#air-service) · [Arena](#arena) · [Big jobs](#big-jobs) · [Bounty](#bounty) · [Cases](#cases) · [Chaos](#chaos) · [City jobs](#city-jobs) · [Collector](#collector) · [Come back here](#come-back-here) · [Courier jobs](#courier-jobs) · [Crew](#crew) · [Harbour jobs](#harbour-jobs) · [Partner](#partner) · [Pet dog](#pet-dog) · [Photo mode](#photo-mode) · [Police duty](#police-duty) · [Sandbox guns](#sandbox-guns) · [Speed records](#speed-records) · [Taxi fares](#taxi-fares) · [Train driver](#train-driver)

**Better Life, your life:** [Needs](#needs) · [Injuries](#injuries) · [Bleeding out](#bleeding-out) · [Home and sleep](#home-and-sleep) · [Economy & money balancer](#economy--money-balancer) · [Planner](#planner) · [Work](#work) · [Licence and wallet](#licence-and-wallet) · [Phone apps](#phone-apps) · [Small businesses](#small-businesses) · [Backroom](#backroom) · [Friends](#friends) · [Rides](#rides) · [Night out](#night-out) · [Outdoors](#outdoors) · [Market apps](#market-apps) · [Hardcore](#hardcore) · [Body feedback](#body-feedback) · [Firefights](#firefights)

**Better Life, the city:** [City traffic](#city-traffic) · [Street life](#street-life) · [People answer](#people-answer) · [Conversations](#conversations) · [Police Supremacy](#police-supremacy) · [Prison](#prison) · [Record and court](#record-and-court) · [Traffic stop](#traffic-stop) · [Traffic rules](#traffic-rules) · [City rhythm](#city-rhythm) · [City news](#city-news) · [Storm season](#storm-season) · [Hospital](#hospital) · [City services](#city-services)

**Better Life, driving:** [Cruise control](#cruise-control) · [Car care](#car-care) · [Route arrows](#route-arrows) · [Street race](#street-race) · [Car trade](#car-trade) · [Speedometer and trip computer](#speedometer-and-trip-computer)

**Better Life, on the screen:** [Status display](#status-display) · [Status effects](#status-effects) · [Weather display](#weather-display) · [Wanted display](#wanted-display) · [Weapon display and crosshair](#weapon-display-and-crosshair) · [Enemy health bars](#enemy-health-bars) · [Threat arrows](#threat-arrows) · [Game HUD automatic](#game-hud-automatic) · [Map markers](#map-markers)

**Better Life, for testers:** [Game probe](#game-probe)

## Single mods

### Air service

Orders for a helicopter or a plane that you fly yourself, with a grade for every flight.

- **Switch on:** *MODS › Library › Air service*
- **Needs:** *SETTINGS › Labs*, experimental spawning for a machine from the company, the people you search for and guests
- **Keys:** none
- **Connected:** 🟢 yes.
- **State:** In testing. Passes its automatic code test. Not yet played in the game.
- **Version:** 0.3.0, new in 1.0.0
- **Ideas and data:** Own work. The airfields, landing pads, sights and hospitals are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- Take an order on the panel or on the board of *Work*: sights, freight between the airfields, urgent goods to a hospital roof (helicopter only), a search for somebody missing.
- Fly to the yellow marker; the line at the top shows the way and the time. For goods you land in the circle and stand still.
- *Five stars* for a calm flight, a soft landing near the middle and being on time.
- *Ranks* by orders flown: 8 for medium machines, 20 for night flights, 40 for big machines, 70 for tours over three airfields.
- No machine? At a landing pad or an airfield the company puts one there for a part of your pay.
- Your flight log with the hours in the air lies with your documents on the phone.
- In testing, off at first: guests who climb in for a sightseeing flight.

</details>

### Arena

Waves of opponents at a quiet place of your choice, with one of three helps between them.

- **Switch on:** *MODS › Library › Arena*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** none
- **Connected:** 🟢 yes. It gives you no weapon and no armour.
- **State:** In testing. Passes its automatic code test. Not yet played in the game.
- **Version:** 0.2.0, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- Go to a field, a beach or an empty car park and press *Start here* on the mod's panel. Three come at a time, out of your sight.
- After each wave you pick a help: full health, a magazine that does not run empty, one opponent fewer, worse aim or a longer rest.
- 3, 5 or 10 waves, or until you stop. Their aim gets better from wave to wave; knives and pistols only if you want.
- It is over before you die, and no police come. Your health is then what it was.
- Off at first: *up to six at once*. It may cost frames.

</details>

### Big jobs

Three targets of our own for you and your crew: crates, a courier truck, a safe. Once in three game days.

- **Switch on:** *MODS › Library › Big jobs*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** none
- **Connected:** 🟢 yes. The jobs of the game's story are never touched.
- **State:** In testing. Passes its automatic code test. Not yet played in the game.
- **Version:** 0.3.0, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- Choose one on the page and look at the place: a lonely road on your map.
- *Prepare:* a getaway car, the tool, photos (*Photo mode*) or half a minute of watching. Each one makes it easier.
- Press *Plan the strike* there: quietly by night, fast at gunpoint, or loudly. How many stars that brings is said before you choose.
- Bring your *Crew*: a talker keeps the guards busy, a driver wins time, and each of them gets a share.
- Get away and lose the police. You may leave with less.
- The loot goes through *Backroom*. Without it a buyer pays you.
- *Call it off* costs nothing.

</details>

### Bounty

Get away from the police and take the price on your head, or leave it there and watch it grow. A bail office gives you people to look for.

- **Switch on:** *MODS › Library › Bounty*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the people of the bail office and for the hunters
- **Keys:** none
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 56 checks passed, 0 failed. Hardly tested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.4.0, in VINCØ since 0.9.0
- **Ideas and data:** Own work. The first rules, a price for each star that is paid when you get away, come from the "Bounties" example of Kerosene.

<details><summary>How it works</summary>

- Get wanted, stay ahead of the police for at least 20 seconds, then lose them. The price is shown at the top.
- You are paid for the *most stars* you had and for *every minute*. Changing cars on the way and escaping again within ten minutes bring more. Dying or an arrest ends the run.
- *Let it stand*: the price grows each game day, for three days at most. There is a poster of you in the Browser of the phone, and *bounty hunters* may come: give them their share, run or fight.
- In other clothes and without the car of the poster nobody finds you.
- *Bail office*: three people to look for each game day. Go to the marker, ask passers-by, and stop them. Alive pays in full, dead much less.
- With *City services* a patrol car fetches whoever gave up. With *Cases* there is sometimes more behind it.
- *Awards* for an escape without a shot and for one on foot. The amounts and your records are on the mod's panel.

</details>

### Cases

Small crime stories to solve, written in plain text files, so that players can write their own.

- **Switch on:** *MODS › Library › Cases*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** none
- **Connected:** 🟢 yes. What people say is text, without a voice.
- **State:** In testing. Passes its automatic code test. Not yet played in the game.
- **Version:** 0.3.0, new in 1.0.0
- **Ideas and data:** Own work, the six stories too. The places are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- Every two game days somebody gets in touch. Say yes, not now, or start a case on the mod's page.
- You talk, look round, wait, take photos and *follow people at 15 to 40 metres*. Too close or too far leads to another way, not to the end.
- Clues stand in the *notebook*. Two that do not fit give a new question and a new answer in the next talk.
- Six cases with 32 different ends. The decision at the end stays: money, your name in the street, the news.
- A case can be put aside at any time and goes on from the same step, after a load as well.
- With *Pet dog* you can let the dog look: it goes ahead to the right place. With *Map markers* there are more places to choose from.
- *Write your own*: `howto.txt` in the mod's folder explains the ten kinds of steps, *Check the stories* names every fault with its line. A story can run nothing on your computer.

</details>

### Chaos

Tornado, black hole, meteor shower and earthquake, for as long as you set and only when you start them.

- **Switch on:** *MODS › Library › Chaos*
- **Keys:** no key yet: Start / stop it
- **Connected:** 🟡 partly. What is still missing: the look: tornado, black hole and meteors are simple shapes drawn by the menu, without the game's effects or sound.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 60 checks passed, 0 failed. Untested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.3.0, new in 1.0.0
- **Ideas and data:** Own work. The idea comes from the chaos mods of GTA V.

<details><summary>How it works</summary>

- Choose one on the mod's panel, set power, reach and time, and press *Start it*. It ends by itself.
- *Storm evening*: three to five of them with pauses, each announced, with points for every minute you get through and a best mark. Each evening has a number, and the same number brings the same evening again.
- *What it moves*: only the look, cars only, or cars and people.
- You and your car are left alone unless you switch *My car and I are not safe* on.
- Afterwards the hurt are reported to *City jobs* and *Hospital*, and *City news* has it.
- *Stop* ends it at once. So does dying, or a mission that begins. Autosave can keep what happened to your cars.

</details>

### City jobs

Work for the city as firefighter, paramedic, bus driver or in the breakdown service.

- **Switch on:** *MODS › Library › City jobs*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** no key yet: Start work / end of shift
- **Connected:** 🟢 yes. A patient gets up when you have answered your questions and stood by them; the treatment itself cannot be seen.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 102 checks passed, 0 failed. Untested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.4.0, new in 1.0.0
- **Ideas and data:** Own work. The idea is that of the service jobs in earlier GTA games. The hospitals and the bus stops are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- Choose the job on the mod's panel and press *Start work*. A shift is four hours of the game and ends with a sheet: calls, how they went, pay.
- *Fire:* drive there, get out and stand close for a few seconds, or use a fire engine's water.
- *Patient:* reach them in time and answer three quick questions about blood, breathing and consciousness. Whoever is badly off rides with you to one of twelve hospitals, and calm driving keeps them well.
- *Bus:* fifteen lines along 123 real stops, with a timetable. Too late and too early both count as mistakes. Where no line is near, the stops are anywhere on the road.
- *Breakdown:* find one of three causes and repair the car, or have it towed for less money.
- The right vehicle pays more: *VEHICLE › Spawn › Police & services*.
- *Ranks* by calls done: 6 for the night rate, 15 for big call-outs, 30 to be asked before each call, 50 for the control room, where you send the crews of *City services*.
- With *Work* the jobs stand on its board. Community service from *Record and court* is served here: calls without pay.
- In testing, off at first: the siren switched on for you, and kneeling beside the patient.

</details>

### Collector

Which cards, treasures, things to read, films and valuables you have, and which are missing, straight from the game.

- **Switch on:** *MODS › Library › Collector*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the collector in person
- **Keys:** none
- **Connected:** 🟡 partly. What is still missing: the mod knows no places where things lie, only the names and the spots of your own finds.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 60 checks passed, 0 failed. What there is to find comes live out of the game since this version, in the language you play in and without a list of ours; nobody has compared its counts with the bag by hand yet. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.5.0, new in 1.0.0
- **Ideas and data:** Own work. What there is, and its names, come out of the running game, in the language you play in. The idea of asking the game comes from Leonida Map Tracker. The pawn shops are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- Counts what is in your bag, and remembers what you *once had*: that stays ticked, sold or not.
- *What is missing* lists the names, and *Give me something to look for* picks one as your goal.
- A full group gives a title, and once some money when a new find completes it.
- Each find is noted with place, day and hour. Show them on the map, or write them into a text file.
- *The collector in person*, off at first: once a game day somebody at a pawn shop wants one of your things. Sell, haggle or swap, and look closely before you swap.
- The mod has no list of places. Look for the name on the map you like to use.

</details>

### Come back here

After a load the mod takes you back to where you stopped, and says what happened so far.

- **Switch on:** *MODS › Library › Come back here*
- **Needs:** *SETTINGS › Labs*, experimental spawning for bringing your vehicle back
- **Keys:** <kbd>Num *</kbd> Yes, take me back
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 77 checks passed, 1 failed. Failed: the message that names the key when no question is possible after a load. It came as a hint, and the check looked for a notice only; it is mended. Untested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.3.0, new in 1.0.0
- **Ideas and data:** Own work. The idea comes from gta6-load-where-saved.

<details><summary>How it works</summary>

- While you play it notes the place, your car, the gun in your hand, the time, the weather and your waypoint; each has its own switch.
- After a load it asks. Press <kbd>Num *</kbd> in time and you are back; do nothing and nothing changes.
- *What happened so far*: a card with place, money, who was with you, what was open and the next date of your *Planner*.
- *Home*, *a place of your own* and *the last ten places* are on the mod's panel.
- How long it waits and *Without asking* are there, too.
- It never notes a place while the police are after you or a mission runs, and never acts after dying or a character switch.

</details>

### Courier jobs

Bring goods and parcels to people before the time runs out, alone, on a tour or with a firm of your own.

- **Switch on:** *MODS › Library › Courier jobs*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** no key yet: Let the office choose, Drive a tour
- **Connected:** 🟢 yes. The box is not to be seen in your hands.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 104 checks passed, 0 failed. Hardly tested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.6.0, in VINCØ since 0.9.0
- **Ideas and data:** Own work. The idea of a delivery with a marker, somebody who waits and tidying up afterwards comes from VISE's example mods. The addresses and the shops are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- Take a parcel to your waypoint, let the office choose, or drive a *tour* of two to six addresses, each paying more than the one before.
- First *fetch the goods* at one of 458 real restaurants, shops, electronics shops and pharmacies near you. Food gets cold, electronics take no knocks, medicine has little time.
- *Four kinds:* standard, express with little time, fragile, and hot goods for double pay, with no police at the door.
- *Size:* a motorcycle for small things, a van for large ones, a lorry for a pallet. The right one pays more.
- *Customers have their ways:* one wants to look first, one is not at home and the neighbour takes it, one lives further on. They give stars; knocks, haste and red lights cost some, five stars bring a tip.
- Punctual deliveries in a row raise the pay.
- With hot goods somebody may come after you, in one car. Shake it off or hand the parcel over.
- *Ranks* by parcels delivered: 8 for large goods, 20 for pallets, 40 for a firm of your own with a driver and three regular customers, 70 for a second driver.
- In testing, off at first: you bend down for the box and put it down.

</details>

### Crew

Your own group of up to four people who keep their names, looks, guns and a trade each. They work for you.

- **Switch on:** *MODS › Library › Crew*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** <kbd>Num /</kbd> Call the crew / send them home · no key yet: Wait here / come along, The driver picks me up, The driver takes me to my waypoint, Talk the police down
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 104 checks passed, 0 failed. Untested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.5.0, new in 1.0.0
- **Ideas and data:** Own work. The idea comes from bodyguard mods for GTA V.

<details><summary>How it works</summary>

- Aim at someone in the street, then press *Aimed person joins* on the mod's panel. <kbd>Num /</kbd> brings everyone, and sends them home.
- *Trades:* the driver brings a car and takes you to your waypoint, the medic stops a bleeding, the talker takes a star away once a game day, the shooter hits more often.
- *Wages* for each game day with you, asked for with yes or no, or as a bill with *Economy & money balancer*. Whoever is not paid, left standing or shot likes you less, and goes in the end.
- *Right click* on one of them: a bonus, wages, how they feel. From 60 of 100 they have a request, and learn a second trade for it.
- *Quiet* never shoots, *Defend* shoots back, *Attack* also goes for the person you aim at, *Do not kill* uses fists until the other one gives up.
- Whoever falls is missing for a game day. They ride with you, and with *Own car* the rest follow in a second one.
- They can race against you (*Street race*) and join *Big jobs*.

</details>

### Harbour jobs

Work on the water: goods, boats, people, fish.

- **Switch on:** *MODS › Library › Harbour jobs*
- **Needs:** *SETTINGS › Labs*, experimental spawning for boats and people
- **Keys:** none
- **Connected:** 🟢 yes. What you catch is a message and pay, no fish to be seen.
- **State:** In testing. Passes its automatic code test. Not yet played in the game.
- **Version:** 0.3.0, new in 1.0.0
- **Ideas and data:** Own work. The marinas, boat ramps and coast guard stations are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- *Goods by boat* from jetty to jetty; stop at each until it is loaded or unloaded. At night, from rank 3, it pays more, but keep away from the coast guard.
- *Bring a boat over:* one lies in the water at a marina and has to go to another. You need no boat of your own.
- *Somebody in the water*, from rank 2: come close, slow down, pull them out, bring them ashore.
- *Fishing trip:* three quiet spots far from the jetties; the further out, the bigger the catch.
- Knocks, a late arrival and too much speed at the jetty cost stars, and stars are money.
- *Ranks* by jobs done: 8 for rescues, 20 for night deliveries, 40 for large boats, 70 for tours over three jetties.
- In testing, off at first: guests on your fishing trips.

</details>

### Partner

Somebody to live with: they stay with you, fight for you, drive you, and have a mood of their own.

- **Switch on:** *MODS › Library › Partner*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** <kbd>Num 0</kbd> Call / dismiss partner · <kbd>Num 1</kbd> Follow me · <kbd>Num 2</kbd> Wait here · <kbd>Num 3</kbd> Attack my target · <kbd>Num 4</kbd> Hold my target at gunpoint · <kbd>Num 6</kbd> Emergency call on my target · <kbd>Num 8</kbd> Save this vehicle's spot · no key yet: Talk, Drive me to my waypoint
- **Connected:** 🟢 yes. The person you call the police on is fetched by a patrol car of *City services*. Without it two officers appear on foot and lead them away.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 136 checks passed, 0 failed. Hardly tested beyond that. The patrol car for the person you called the police on did not get through in that run, see [City services](#city-services). The version in this release was extended since and has not run in the game yet.
- **Version:** 0.7.0, in VINCØ since 0.9.0
- **Ideas and data:** Own work. The idea comes from companion mods for GTA V, such as Partner In Crime.

<details><summary>How it works</summary>

- <kbd>Num 0</kbd> calls your partner and sends them home. <kbd>Num 1</kbd> makes them follow you, <kbd>Num 2</kbd> makes them wait where they are.
- Aim at someone: for 30 seconds that person is *your target*. <kbd>Num 3</kbd> sends your partner after them, <kbd>Num 4</kbd> holds them at gunpoint for 15 seconds, <kbd>Num 6</kbd> calls the police.
- *Mood* from 0 to 100: time together, wishes, flowers and good deeds lift it; sirens and bad deeds cost it.
- *One wish each game day*: eat together, see the sea, a walk, a quiet quarter of an hour. Nothing bad happens without it.
- Below 25 there is a quarrel. Say sorry, promise a quiet day or let them go, then make up on the page or in your Contacts.
- With a home of yours (*Home and sleep*) they wait at the door, call you and pay a part of the rent. On the shifts of other mods they earn something on top.
- In a car with a waypoint on the map, *Drive me to my waypoint* gives your partner the wheel. <kbd>Num 8</kbd> saves where your vehicle stands: it waits there whenever you come back.
- *Right click* on them to talk. Name, look, gun, health and every habit are on the mod's panel.
- In testing: whoever is arrested wears *handcuffs you can see*, until they are taken off. This needs *SETTINGS › Labs*, experimental spawning.

</details>

### Pet dog

Your own dog: it follows you, rides along, fetches, learns tricks and defends you.

- **Switch on:** *MODS › Library › Pet dog*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** <kbd>Num 5</kbd> Stay / follow again · no key yet: Call my dog, Fetch, Get my target, Search, The trick it knows best
- **Connected:** 🟡 partly. What is still missing: with *Fetch* the dog runs ahead and back but carries nothing you can see; what it finds is a message.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 95 checks passed, 0 failed. Hardly tested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.5.0, in VINCØ since 0.9.0
- **Ideas and data:** Own work. The idea comes from the dog mods for GTA V: Pets V, DogDog and MyDog.

<details><summary>How it works</summary>

- Open *MODS › Library › Pet dog* and press *Call my dog*. Eight breeds to choose from. <kbd>Num 5</kbd>: your dog stays, and follows again.
- *Tricks:* practise with a treat. A trick works in 20 of 100 at first and in 95 after 20 tries. What it has learned stays. Postures your game does not have leave the list by themselves.
- *Hunger, thirst and exercise* run down only while it is with you and never harm it. Below 25 % it does not always listen.
- *Search:* it takes up a trail to a wallet, a sealed packet or a missing person.
- It goes for whoever attacks you, and growls at strangers with a weapon. Aim at someone and press *Get my target*.
- Badly hurt it stays at home for a game day; the Animal Hospital makes it well at once, for money.
- A *cat* can live at your home (*Home and sleep*). Stroking it calms you.

</details>

### Photo mode

Freezes the world and gives you a free camera for a good picture. And it pays.

- **Switch on:** *MODS › Library › Photo mode*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the famous one and their bodyguard
- **Keys:** <kbd>Home</kbd> Photo mode on / off · <kbd>Page Down</kbd> Next screen filter · no key yet: Shutter, Self-timer
- **Connected:** 🟢 yes. A mod cannot save a picture: the album is a list, the picture itself you take with your own screenshot key.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 31 checks passed, 0 failed. Seen working in the game on 2026-12-21. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.4.0, first in 0.10.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- Press <kbd>Home</kbd>: the world stops and the camera is yours, fly with the freecam keys. <kbd>Page Down</kbd> changes the screen filter. <kbd>Home</kbd> again and everything is back as it was.
- The *self-timer* on the mod's panel lets the world run on for a few seconds first: time for a jump.
- Give *Shutter* a key: it works with and without photo mode and tells you what is in the picture, with a mark from 1 to 5.
- The mark counts how large the subject is, whether it is in the middle and whether something hides it.
- *Orders:* three each game day from a magazine, an estate agent, a racing team, an animal park or a gossip paper, paid by the mark.
- *The famous one* has a bodyguard. Take the picture and get 50 m away, or pay them.
- The *album* keeps the last thirty as a list.

</details>

### Police duty

Be the police: the radio sends you after suspects, to quarrels, to missing people and to traffic stops, in shifts and with ranks that open new tasks.

- **Switch on:** *MODS › Library › Police duty*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** no key yet: Call me now, Send backup, Stop the car ahead, Siren on my car
- **Connected:** 🟡 partly. What is still missing: backup is two officers on foot who appear near you; the radio is text only.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 94 checks passed, 0 failed. Hardly tested beyond that. The patrol car for the suspect did not get through in that run, see [City services](#city-services). The version in this release was extended since and has not run in the game yet.
- **Version:** 0.6.0, in VINCØ since 0.9.0
- **Ideas and data:** Own work. The police stations are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- Switch *On duty* on in the mod's panel, or press *Call me now*. The suspect is marked red on your map. A uniform if you like: *ME › Look › Uniforms*.
- *Aim* at the suspect within 25 m or catch them on foot. When their hands are up, *walk up close* to cuff them. Let them get 30 m away and they run again.
- A patrol car of *Better Life › City services* fetches the ones you cuffed. Without it your backup leads them away on foot.
- *Armed* suspects fight back; an unarmed one who dies pays nothing. In a vehicle you also get *car chases*: box the car in or make it crash.
- After an arrest come three questions for your *report*. Two hours of the game later there is a verdict: all answers right bring more money.
- *Calm calls* are no hunt: a quarrel, a shoplifter, somebody missing, a car on the wrong spot, somebody who needs help. Listen first, then decide. Right decisions lift your *standing*, mistakes cost.
- A *shift* begins and ends at one of 20 police stations and lasts 15 real minutes. It is paid by the minute, on top of the calls.
- Every ten arrests promote you, and a rank opens more: Senior officer *traffic stops*, Corporal *a case a day* (*Cases*), Sergeant *your dog* (*Pet dog*), Lieutenant *a checkpoint*, Captain *another unit takes your call*. With something open in your own record these tasks stay closed.
- In testing, off at first: the *siren* on your own car, and *a checkpoint of your own* with four cones.
- In testing: whoever is arrested wears *handcuffs you can see*, until they are taken off. This needs *SETTINGS › Labs*, experimental spawning.

</details>

### Sandbox guns

Three toys for your weapon: ragdoll, freeze and gravity.

- **Switch on:** *MODS › Library › Sandbox guns*
- **Keys:** <kbd>Num .</kbd> Use the gun · no key yet: Next gun, Put down gently
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 68 checks passed, 0 failed. Hardly tested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.4.0, first in 0.10.0
- **Ideas and data:** Own work. The idea comes from Riptide.

<details><summary>How it works</summary>

- Pick *ragdoll*, *freeze* or *gravity* on the mod's panel or with a key.
- *Ragdoll:* aim at someone and press <kbd>Num .</kbd>: they fall over. A shot works too.
- *Freeze:* the person or car stops where it is. Once more lets it go.
- *Gravity:* <kbd>Num .</kbd> grabs what you aim at and it floats in front of you. <kbd>Num .</kbd> again throws it where you look.
- *Small tasks* with a best mark: a car into a circle, somebody floating for 30 seconds, cars on top of each other.
- *Everything back* puts what you took back to where it stood.
- You, your car, the other character and bodyguards are never touched. Experimental: switch the mod off if anything misbehaves.

</details>

### Speed records

Keeps your best speed, sprint, quarter mile, braking distance and longest jump for every car, class and street, with medals, a task each day and duels at the lights.

- **Switch on:** *MODS › Library › Speed records*
- **Keys:** no key yet: Drag run, Challenge the car beside you
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 47 checks passed, 0 failed. Hardly tested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.5.0, in VINCØ since 0.9.0
- **Ideas and data:** Own work. The idea comes from VISE's example mods.

<details><summary>How it works</summary>

- Just drive: the mod keeps your best values for *every model*, *every class* and the fastest *streets*.
- *Bronze, silver and gold* are measured against what the car can do, so a van can win gold as well (in testing). Each game day has a small *task*; the panel shows it.
- Rebuilding a car? Press *Remember it as it is now* first, and see afterwards what it has brought (in testing).
- *Quarter mile from the lights*: stand still, close the menu, go when *GO!* appears. Moving early is a jump start.
- *Challenge the car beside you* (in testing): stand side by side at the lights. 300 m, for honour or for a stake you choose in the settings.

</details>

### Taxi fares

Drive people around the city and get paid, one fare or a whole shift, up to a firm of your own.

- **Switch on:** *MODS › Library › Taxi fares*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** no key yet: Start / end my shift, Ask for a fare
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 112 checks passed, 0 failed. Hardly tested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.6.0, in VINCØ since 0.9.0
- **Ideas and data:** Own work. The idea of a drive with a marker, somebody who waits and tidying up afterwards comes from VISE's example mods. The places are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- Get into any car; one without dents earns more. Ask for a fare or start a shift, stop beside the passenger, drive to the place on the map and *stop within 30 m*. Pay by distance, tips by comfort and time.
- *Who rides:* some hurry, some want it calm, one is a star, one wants to see the city first, one has the police behind them, one may run without paying.
- *Why they ride:* a flight that does not wait, a hotel, an appointment at the hospital, at night a club or a bar. Some wish for a certain car.
- *Eight regulars* come back, look the same and go on with their story over five rides. One of the stories needs your help.
- Short questions at the wheel, yes or no: a good answer raises the tip.
- *Stars count:* a red light or speeding costs one. A good average pays more, with a bad one hardly anybody comes.
- *Ranks* every ten fares: more pay, two passengers at once, a better night rate, a firm of your own with two drivers, a third driver.
- *Rides* sends you one of your own cars when you order a cab.

</details>

### Train driver

Drive the city's trains yourself, freely or by a timetable between real stations.

- **Switch on:** *MODS › Library › Train driver*
- **Keys:** <kbd>Page Up</kbd> Faster · <kbd>Page Down</kbd> Slower · <kbd>End</kbd> Whistle
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 55 checks passed, 0 failed. Hardly tested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.3.0, first in 0.10.0
- **Ideas and data:** Own work. The stations are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- Get on a train, or press *Take me to the nearest train* on the mod's panel while one is within 120 m.
- <kbd>Page Up</kbd> and <kbd>Page Down</kbd> set the speed, <kbd>End</kbd> sounds the whistle. The bar at the bottom shows the set and the real speed.
- *Begin a run* (in testing): real stations by a timetable. The bar says the next one, how far it is and when you are due.
- You are paid for each stop: on time, at the right place, braked softly, and slow when the signal says so. The wage comes at the end of the run, or when you get off.
- From the second time on, the timetable of a stretch is your own average.
- On the panel: stop at stations or not, leave the station now, top speed and an indestructible train.
- In testing, off at first: people who wait at the platform.

</details>

## Better Life

Many small parts for a more real and more comfortable game: displays, needs, cruise control and more.

- **Switch on:** *MODS › Library › Better Life*. 12 of the 49 parts are on from the start, the others off.
- **Ready-made choices:** *Only the displays*, *Everyday life*, *Full role play* or *Everything off* on its panel. The parts that are new in the last days before 1.0.0 are in none of them: switch those on by yourself.
- **Your own selection:** every part is a complete mod in its own folder under `scripts/better-life/parts`. Copy one to `scripts` to run it by itself, or delete the ones you do not want.
- **State:** the panel passes its automatic code test; complete run in the game on 2026-12-24, with the finished 1.0.0: 109 checks passed, 0 failed. The parts have their own line below.
- **Ideas and data:** Own work. How its test in the game reads the phone and what a person is saying was learned from VISE and ViceTweaks.

<details><summary>How it works</summary>

- Several small mods in one, for a more real and more comfortable game. Each part has its *own switch* on the mod's panel.
- The displays, *Crosshair*, *Enemy health bars*, *Threat arrows*, *Cruise control*, *Phone apps* and *Status effects* are on from the start. *Route arrows*, *Needs* and *Hardcore* are off until you switch them on.
- A part that is on adds its own page: you reach it right under its switch, with its own guide.
- *Move widgets with the mouse* at the top of the panel lets you drag every widget; *size* and *opacity* are right below.
- The speedometer page also offers *Simple*: plain text drawn by the mod.
- *Status effects* make your state count: well fed, hydrated and rested help you, long hunger costs maximum health. Its page has a *Test* row to try each effect.
- *Game HUD automatic* hides the game's own HUD while the Status display is on. Pause menu, map and weapon wheel still show, and in a mission everything comes back by itself.
- Switch a part off and it puts back what it changed.

</details>

### Your life

#### Needs

Hunger, thirst and sleep: what you eat, when you sleep and how you train all count.

- **Switch on:** *MODS › Library › Better Life › Needs*
- **Keys:** no key yet: Buy a meal, Buy a drink
- **Connected:** 🟢 yes. A meal bought on its page arrives after three seconds, without a shop.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 124 checks passed, 0 failed. The rain was measured in the game: soaked after 30 minutes of its clock, after 50 with an army jacket. A night in the rain made you freeze after 70 minutes and gave you a cold after 130, with the jacket after 100 and 170. Heat was not tried. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.10.0, new in 1.0.0
- **Ideas and data:** Own work, except for one list: which things of the game are food or drink comes from the lists of Kerosene (MIT, [NOTICE.md](../NOTICE.md#kerosenes-lists)); what each of them gives is our own. Which camera shake moves the view on this build is a finding of Kerosene; how the game says that it is cold or hot was read by rage.tools. The ideas of frayed nerves and of looks that people notice come from Dark Future for Cyberpunk 2077 and Kingdom Come: Deliverance II.

<details><summary>How it works</summary>

- *Hunger, thirst* and *tiredness* run down with the game's clock. The bars are on your screen.
- A *snack* holds three hours, *fast food* fills and makes you sluggish, a *proper meal* holds long, and what you *cook* yourself is good for the nerves. Three different meals in a row hold longer.
- *Coffee* keeps you awake for four hours, then you get tired twice as fast.
- *Cook* one of six recipes in a home of yours with a kitchen, or *order* food to where you are: a car brings it when *City services* is on.
- *Training* (strength, stamina, lungs) takes twenty seconds, once a day of the game's clock each. A gym or the training corner at home brings more. Next day you are sore.
- Hours in the *rain* bring a *cold*, a long run in the *midday sun* makes you dizzy, old food or raw meat gives you a *bad stomach*. A roof, shade, water, medicine or a clinic help.
- Sleep three nights at the *same time* and you tire more slowly. Six to eight hours fill the rest bar (*Home and sleep*).
- Fights and the police fray your *nerves*: your aim trembles. *Blood and dirt* show, too: swim or take a shower at home. Blood also fades by itself within two days.
- *Smoking* and *drinking* can become a habit, with a craving and three days to get free of it. Both are *off* until you switch them on.
- You choose how strict it is: display only, gentle, realistic or deadly. Only *deadly* can kill you, and it warns you first.

</details>

#### Injuries

Wounds where you were hit: bleeding, limping, broken bones. They heal step by step, with bandages, clinics and a bill.

- **Switch on:** *MODS › Library › Better Life › Injuries*
- **Keys:** <kbd>End</kbd> Hold to press on the wound · no key yet: Put on a bandage
- **Connected:** 🟡 partly. What is still missing: a clinic of this part is a marker and a panel outside the building, and the way there is a dark screen. The ambulance and the doctor come with *Hospital*.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 91 checks passed, 0 failed. Untested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.5.0, new in 1.0.0
- **Ideas and data:** Own work. The positions of the clinics are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0). Which camera shake moves the view is a finding of Kerosene. Ideas from GunShot Wound 2 and Dynamic Body Damage System for GTA V.

<details><summary>How it works</summary>

- Shots, stabs, falls and crashes leave *wounds* that stay: they bleed, make you limp or shake, down to death.
- Bleeding? Stand still and hold <kbd>End</kbd> to *press on the wound*. After five seconds small wounds close.
- A *bandage* (the game's *Gauze*) halves the bleeding. *Painkillers*, *Adrenaline* and a *First Aid Kit* from your bag work too.
- Thirteen clinics are *red markers* on the map. Walk into one: a menu with every treatment opens, each has its price.
- Every wound goes from fresh to treated, healing and good. A *splint* lets a broken bone heal: ten minutes on *Light*, half a day of the game on *Realistic*, two days on *Hard*. *Running* on it sets it back, a good sleep helps.
- After surgery or a set bone there is a free *follow-up* the next day. Miss it and nothing is lost.
- With *Hospital* on, an *ambulance* fetches you when it is bad, and a *doctor* treats you there, step by step.
- Somebody lies unconscious in front of you? A prompt offers one of your *bandages*. People remember it.
- Died? You wake up near a clinic, with a *hospital bill*. With *Economy & money balancer* on, unpaid bills become debts.
- It also runs in *missions*, so go prepared. *Light* never kills you by bleeding.

</details>

#### Bleeding out

You do not die at once: you lie on the ground first, and somebody can still call an ambulance.

- **Switch on:** *MODS › Library › Better Life › Bleeding out*. It is on as soon as Better Life is; *Bleed out instead of dying at once* on its page switches only this off.
- **Keys:** <kbd>Space</kbd> Hold to give up, only while you lie there
- **Connected:** 🟢 yes. *Hospital* sends the ambulance that takes you along, without it *City services* does. *Injuries*, *Needs* and *Hardcore* stop at the same point instead of killing you, and *Police Supremacy* does not arrest you while you lie there.
- **State:** In testing. Passes its automatic code test. Short run in the game on 2026-12-24, with this version: 15 checks passed, 0 failed. Nobody has played it by hand yet.
- **Version:** 0.1.0, new in 1.0.0
- **Ideas and data:** Own work. The hospitals are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- A hit costs what it always did. Only the last one does not kill: you go down, nobody shoots at you any more, and you can only look around.
- The line at the top shows how long you have: five minutes, or two, three or ten. The picture turns red, and the less time there is the darker it gets.
- *An officer* who sees you takes the stars away and calls an ambulance. *Passers-by* who see you come closer, and one of them phones; that takes a little longer. Where nobody is, nobody calls.
- The ambulance looks after you where you lie, and the clock stands still. Then it takes you to the nearest hospital, and the bill comes as ever. When none gets through, or without *Hospital*, the picture goes dark and you are there.
- Time over, or you give up: it is the game's own death with its own screen, and you wake up in hospital. Only that counts as a death for the other mods.
- *In a car* you stay in your seat, and the medics get you out. *In water*, *in a burning car* or in the air the game's own death comes.
- Never in a mission, in custody, under arrest, or with *God mode* or *Zero damage* on.
- **What it cannot do:** a hit of more than ten times the health you have left still kills at once. The game has no known way to let you fall limp, so you lie down in a posture. Body armour may last longer than usual.
- *Test: go down now* shows it to you without a scratch.

</details>

#### Home and sleep

Buy, furnish and sell more than fifty homes, with tenants, neighbours and burglars who are people, and sleep: at home, in the car or in the street.

- **Switch on:** *MODS › Library › Better Life › Home and sleep*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the people at the door and furniture you can see
- **Keys:** <kbd>Num 7</kbd> Sleep now · no key yet: Go home
- **Connected:** 🟡 partly. What is still missing: sleep and shower are a dark screen; a garage and rooms of a home are not proven; work on a home is seen in its price, not in the building; many homes have no door that opens.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 208 checks passed, 0 failed. The agency, the app, the keys at the door and homes that need work were part of it. The real doors were not: the four homes it looked at have none with a lock. Seen on 2026-12-22: the door of a motel room is found. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.11.0, in VINCØ since 0.9.0
- **Ideas and data:** Own work. The positions of the homes come from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0); their names, prices and texts are ours. How the game's real doors can be read was learned from Vice Living by pictoe, with ideas from it and from Homestead, The Savehouse Mod, SH-Mod and Sleep In Car for GTA V.

<details><summary>How it works</summary>

- More than fifty homes all over Leonida are for sale. The app *Homes* on your phone has them all: filter, *Go and see it*, remember, buy, or *sell* yours.
- *Before you buy* (in testing): meet the agent at the door, look around by day and in the evening, and order a *survey*: homes have hidden faults that cost you later or lower the price now. *Make an offer* with a reason, reserve a home for three days, or bid at a *forced sale*. Somebody else may want the same home.
- Prices rise and fall by part of town, with the news and with your name there.
- Pay in full, or take a *mortgage* with down payment and days of your choice, and one instalment a day. Missed ones are warned of step by step; after five the bank takes the home.
- Bought by phone, the *keys* wait at the door: take them once, from then on *Go home* brings you there. Or make any spot your home with *Make this spot my home*, up to five of them.
- *Furnish* it: good bed, kitchen, medicine cabinet, alarm, training corner, place for a dog, and a *safe* for your cash. Furniture you can see, in three styles, is in testing and off at first.
- A home *wears* (in testing). Repair it yourself or send builders, modernise it, add a workshop corner, a studio to let, cameras or panels.
- Homes you are not at bring in *rent* every game day at noon. *Find a tenant*: three people ask. Good references pay on time, no references offer more and may not pay. Or let it to *guests by the night* who leave stars.
- *Neighbours* have a mood. Friendly ones drive burglars off and take your groceries in, loud tenants and late parties annoy them. A safe without an alarm may attract *burglars*: if you are near, you have two minutes to catch one at the door.
- *Sell* through the agent or by yourself: buyers come to your door. Or give a home in part exchange for a dearer one. Seven steps from a room to a villa and a collection over 18 parts of town each bring a title.
- Press <kbd>Num 7</kbd> to sleep. The clock moves on and you wake up rested, with a morning report. Not while you are wanted, in a fight or driving. *Where* you sleep matters: at home every hour counts, in the car less, in the *rain* hardly any. In the street somebody may wake or rob you.

</details>

#### Economy & money balancer

Taxes, living costs, bills, investments, a car that needs papers. Money gets a meaning.

- **Switch on:** *MODS › Library › Better Life › Economy & money balancer*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the insurance expert and the debt collector
- **Keys:** none
- **Connected:** 🟢 yes. Its shares and funds follow a market of its own; the money you put in and take out is real.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 371 checks passed, 0 failed. Untested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.6.1, new in 1.0.0
- **Ideas and data:** Own work. How to tell that the phone is out was learned from ViceTweaks. Ideas from RealLifeDailyExpenses and RealBank for GTA V and from the banking scripts of FiveM.

<details><summary>How it works</summary>

- Money gets a use: *living costs*, *taxes*, *fees*, *insurance* and *bills*, by the game's own days. Prices are *without sales tax*, as in America: after each purchase the tax comes on top, on its own.
- *Money balance* sets how much the work of all mods brings and what life costs: as before, balanced or strict. Balanced, a day of the game counts as a month, so the rent comes every day; several trades in one day bring a bonus. The prizes of races stay as they are.
- *At a glance*, on the panel and in the *Bank*: what a day costs, where the money came from and what it went for, what an hour of your work brings, and a goal told in hours of work. Set yourself a *budget* a day; a letter sums up each week.
- What you can't pay stays open. After two days it is *late*, after four a *debt collector* may come: pay, take instalments, or walk away.
- Pay in ten thousand dollars or more that nobody can explain, and the bank *investigates*. Show your payslips, tell a story, send a lawyer or wait. What was held always comes back.
- *Tax return* once a week: drives for work and goods come off. Round it up and three in ten are looked at.
- *Car insurance:* sit in the damaged car and report it. An expert comes and pays, and the premium goes up.
- *Driving test* with speed limit, red lights, your lane and parking. With *Licence and wallet* on, the tests are done there.
- On the *phone*: *Bank*, *Invest* (deposits and six shares, which move a little with what the city talks about), *Taxes* and *Licences* (car, boat, pilot, gun). With *Injuries* you get real hospital bills.

</details>

#### Planner

A calendar for all mods, three ideas each morning, six ways to follow and a diary that writes itself.

- **Switch on:** *MODS › Library › Better Life › Planner*
- **Keys:** no key yet: What could I do today?
- **Connected:** 🟢 yes. What it counts comes from the other mods. Without them the calendar, driving and the diary of your ways still work.
- **State:** In testing. Passes its automatic code test. Not yet played in the game.
- **Version:** 0.2.0, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- Mods write their dates here: court, a regular customer, rent. *About six real minutes* before one you are asked whether you want to be led there. A game hour takes 2 to 7 real minutes; the planner learns the real pace.
- Every morning after six there are *three ideas*: some work, a person, a surprise. Take one on the mod's page, with its key or on the phone. Leaving them costs nothing.
- *Six ways* with five steps each: home, work, people, street, driving, collecting. They bring titles and new things in the planner, never money. A step once done stays done.
- The *diary* writes a few lines for every game day: money, jobs, deeds, court, big news, how far you went. It keeps 30 days and can be saved as a text file.
- Write a *date of your own* for the place where you stand.
- With *Phone apps* everything is on your phone too: Browser, then Planner.

</details>

#### Work

One board for every job, five ranks, and a name that opens the good offers.

- **Switch on:** *MODS › Library › Better Life › Work*
- **Needs:** *SETTINGS › Labs*, experimental spawning for boxes, a car to wash and people; without it some small jobs are left out
- **Keys:** none
- **Connected:** 🟢 yes.
- **State:** In testing. Passes its automatic code test. Not yet played in the game.
- **Version:** 0.3.0, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- Pick a job on the phone (*Browser, Job board*) or on the mod's page. The mod it belongs to starts.
- *Reliability* goes from 0 to 100: a job well done lifts it a little, one you break off costs more. The good offers want a good name.
- Some jobs want papers: a clean record, few points, a pilot's licence.
- *Small jobs* need nothing but you: carry crates, sweep a yard, keep watch, wash a car, see somebody home.
- Ranks open more of them, then large jobs and at last your own firm with up to three helpers.
- From a reliability of 70 there is a pick of the day, which pays more when you do it well.
- Your work record is in *Documents*. With *Economy & money balancer* every wage is on a payslip and in the taxes.

</details>

#### Licence and wallet

Earn your driving licence with a theory test and a test drive, and carry all your papers in a wallet on the phone.

- **Switch on:** *MODS › Library › Better Life › Licence and wallet*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the examiner beside you
- **Keys:** none
- **Connected:** 🟢 yes. The examiner judges speed, lights, crashes and tasks; lanes and indicators cannot be read safely and are not judged.
- **State:** In testing. Passes its automatic code test. Short run in the game on 2026-12-24, with this version: 46 checks passed, 0 failed. The run was ended before this test was through. Nobody has played it by hand yet.
- **Version:** 0.2.0, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- First you choose: *I have a licence already*, then nothing changes, or *I want to earn it*. Without one you can still drive, only the police see it differently.
- *Theory*: ten questions, eight have to be right. The *learner's book* has all the rules and what they cost.
- *Test drive*: sit at the wheel, stand still and start it on the phone. The line at the top says what to do. The third mistake ends it, a crash at once. *Lessons* are single tasks of the test. Nobody fails one.
- Classes of their own for motorcycles, lorries and buses, boats and aircraft. One switch makes the driving licence good for everything on the road.
- At *twelve points* the licence is gone for a week, for new drivers at *six*. A *driving course* takes four away.
- A licence runs out after 28 game days (14, 56 or never, as you like). You *renew* it without a test.
- The *Wallet* on your phone shows your ID card, licences, car papers, insurance, bank card, health card and tickets, and can hold your licence out at a stop.
- It works alone. With *Economy & money balancer* the fees are bills; with *Police Supremacy*, *Traffic rules*, *Traffic stop* and *Record and court* points and suspensions follow.

</details>

#### Phone apps

Mail, contacts, a browser and all your documents on the phone. The bank, taxes and licences come with Economy.

- **Switch on:** *MODS › Library › Better Life › Phone apps* (on as soon as Better Life is on)
- **Keys:** <kbd>K</kbd> puts the apps in the place of the game's phone while it is out (*ME › View*)
- **Connected:** 🟢 yes. Who rings speaks in text, without a voice, and there are no pictures of cars or people.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 84 checks passed, 0 failed. The key, the pages and the question before paying worked in the game, and only one phone was on the screen at a time. When a mod called, our phone closed; whether it also closes for a call of the game was not tried. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.3.0, new in 1.0.0
- **Ideas and data:** Own work. Where the phone's glass is on the screen was learned from VISE and phone-kit.

<details><summary>How it works</summary>

- Take the game's phone out and press *K*: ours stands in its place. Close it, or get a call, and the game's phone is back.
- *Mail*: letters of the bank, the offices and whoever sends you a bill. From a letter you get straight to the app it is about.
- *Contacts*: whoever you can call right now. Missed calls and the mailbox stand at the top.
- When somebody rings you have up to three answers, at the wheel a yes or no. Rather quiet? Switch *Let people ring* off.
- *Browser*: calendar, jobs, news, your garage, notes of places, and pages of the city, such as homes for sale and the prices of the clinics.
- *Small ads*: buy a thing, wait for the post, sell it on. Look at the stars first: some parcels never come.
- *Documents*: licences, contracts, payslips and reports of all parts as papers.
- *Bank*, *Invest*, *Taxes* and *Licences* come with *Economy & money balancer*, more apps with *Market apps*, *Licence and wallet*, *Home and sleep*, *Rides*, *Backroom* and *City services*.
- The calls and the own apps of the game's phone stay as they are. Key and size: *ME › View*.

</details>

#### Small businesses

Open up to three small shops of your own, with goods, staff, a name and trouble.

- **Switch on:** *MODS › Library › Better Life › Small businesses*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the people in the shop
- **Keys:** no key yet: Collect the till here
- **Connected:** 🟡 partly. What is still missing: no shop to walk into: the building stays as it is, and goods and most of the staff's work are on paper.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 128 checks passed, 0 failed. Untested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.4.0, new in 1.0.0
- **Ideas and data:** Own work. The idea comes from Los Santos RED for GTA V.

<details><summary>How it works</summary>

- Stand where the shop shall be and open a food stand, a kiosk, a car wash, a bar or a night club.
- It earns by the *hour of the game's clock* while it is open and has *goods*. Order them, or *fetch them yourself* by car for less. The money waits *in the till*.
- *Prices and staff:* cheap or dear, simple or good goods, and people who work for you. Not everybody is honest.
- *People in the shop* (in testing): somebody behind the counter, up to two customers, a robber.
- Each day something may happen: the health office, a burst pipe, an old customer. Two answers, on the page or in *Contacts*.
- *Serve customers yourself:* six in about three minutes, give each what fits. That brings tips and a better name.
- A full till draws *robbers*. Be there in time, or talk to them.
- Three shops with a good name can carry one brand. With *Economy & money balancer* the income is taxed.

</details>

#### Backroom

A made-up black market on your phone: goods, cars to find, people you get to know.

- **Switch on:** *MODS › Library › Better Life › Backroom*
- **Needs:** *SETTINGS › Labs*, experimental spawning for what it puts into the world
- **Keys:** none
- **Connected:** 🟡 partly. What is still missing: most deals are still messages: a seller stands there in person only from the third good deal on.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 38 checks passed, 1 failed. Failed: the car you buy stood 13 degrees askew to the road. That was its first run in the game. Untested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.3.0, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- Four to seven offers a day in the app. *Cash only*, and you pay first. Then fetch the parcel beside a road before the *time* is up.
- Look at the *trust* of the seller: 60 % means that four of ten parcels are empty.
- Eight sellers with a field and a manner. Good deals make them trust you, being late does not.
- *Haggle*, or buy *on credit*: dearer, due after a day of the game.
- After three good deals you can meet in person at night. Look around first: some meetings are a trap, and you can turn back.
- They look for one car a day. Some have to be whole, or come by night.
- *Heat* grows with what you buy. The more, the more often a parcel is from the police. It falls each day.
- What a big job or your dog brings home is kept for you: sold at once, or for more to a buyer by the road.
- With *Economy & money balancer* there are papers that are none. With *Police Supremacy* an officer may look at them closely.
- Off at first: a *fence* who takes valuables and things you have twice.

</details>

#### Friends

Up to six people you got to know in the street. They have a life of their own, and time for you.

- **Switch on:** *MODS › Library › Better Life › Friends*
- **Needs:** *SETTINGS › Labs*, experimental spawning for meeting a friend
- **Keys:** no key yet: Yes, let's meet, Get to know somebody
- **Connected:** 🟡 partly. What is still missing: a talk on the phone is one line of text, and most of what you do together at a place is a message; friends cannot work in your shops or visit you in prison.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 138 checks passed, 0 failed. Untested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.4.0, new in 1.0.0
- **Ideas and data:** Own work. The idea comes from Buddy Control for GTA V.

<details><summary>How it works</summary>

- Stand next to somebody in the street and choose *Get to know the person next to me* on the page.
- Each has a *nature*, a *job*, two likes and a birthday. The job helps you once in three game days.
- *Meet up* at a real cafe, bar, sight, range or track (*Map markers*). They ask you two small things there.
- They call you, too, to meet or because they need you: ten real minutes for it. No is fine, letting it ring is not.
- Time together makes the friendship grow and calms your *nerves* (*Needs*). Standing them up, or bringing the police along, does not. Whoever you forget for too long is gone.
- Good friends lend you money and introduce somebody. From 75 they would work for you (*Crew*). They come along on a *Night out*.
- *Talk on the phone* works without experimental spawning.

</details>

#### Rides

A taxi app on the phone: a real cab with a driver comes, you sit in the back, it drives you there.

- **Switch on:** *MODS › Library › Better Life › Rides*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** none
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 60 checks passed, 4 failed. Failed: both cabs it called in the street, beside a divided road. They were put closer to you once, as they should be, and still did not come within 78 seconds; you pay nothing then. With the test build of 2026-12-22 two of two cabs came by themselves, 9 and 13 m from you: one drove 1.4 km and stopped 13 m from the goal, the ride with the other was skipped. With the version in this release one cab was called on the evening of 2026-12-24: it came 444 m in 49 seconds, was put closer once, stopped 22 m from you, and you rode along in the back.
- **Version:** 0.3.0, new in 1.0.0
- **Ideas and data:** Own work. The values of the drive order and the look of the cab are findings of Kerosene.

<details><summary>How it works</summary>

- Take the phone out, open our apps and choose *Rides*. Say where to: your *waypoint*, a home, a clinic, or the nearest food, shop or hotel. The places come from the part *Map markers*.
- Choose *Cab*, *Comfort* or *Luxury*. The page shows the way, the price and how long the cab needs. You pay when you sit in it.
- On the way one key offers *Skip the ride* and *Get out here*. Skipping moves the clock on. The phone works too while somebody else drives.
- *The driver* has a name and something to say, and asks two short questions. Give somebody four or five stars three times, and they always come, for a little less.
- Rain and the rush hour make it dearer. A *shared ride* costs less: somebody sits in front and gets out half way.
- *For somebody else:* send a cab for a friend, your partner or somebody you know by name.
- To one of your homes there is a *moving van*, too. With a firm of your own in *Taxi fares* one of your cars comes for less.

</details>

#### Night out

An evening of about thirty real minutes: something to eat, a bar, a club, and the way home.

- **Switch on:** *MODS › Library › Better Life › Night out*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the friend and the doorman
- **Keys:** none
- **Connected:** 🟢 yes. The evening takes place in front of the buildings, and drinks and dinner are not to be seen.
- **State:** In testing. Passes its automatic code test. Not yet played in the game.
- **Version:** 0.3.0, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- Press *Go out tonight* from 18:00 on, once a game day. With *Friends* up to two of them come, one in person. With *Map markers* the places are real ones.
- At each stop you make one small choice, within the budget you set.
- A doorman stands at the bar and the club: no mask, no uniform, not dirty, not bleeding. After five evenings they know you.
- You can dance, and somebody new may want to swap numbers.
- Drinks count in *Needs*. Alcohol can be switched off.
- Home by cab (*Rides*), on foot, or at the wheel. Nobody gets in with a drunk driver.
- You can leave at any time, and it costs nothing.

</details>

#### Outdoors

Put up a tent, cook, sit by the fire, sleep, watch animals and move on in the morning.

- **Switch on:** *MODS › Library › Better Life › Outdoors*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** none
- **Connected:** 🟢 yes. There is no list of what you fish: the game does not tell a mod what was caught.
- **State:** In testing. Passes its automatic code test. Not yet played in the game.
- **Version:** 0.3.0, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- Buy gear (three sets) and provisions on the page. Better gear sleeps better in the rain and lasts longer.
- Walk at least 60 m from any road and away from shops, then press *Put up the camp here*.
- At the fire: cook, sit down, tell a story, sleep, pack up. A friend, your partner or the dog make it better.
- Rain puts the fire out. In a park a ranger comes by: a permit, pack up, or a fine.
- At night somebody may sneak around the tent. A dog chases them off.
- *Animals I have seen* fills by itself: kind, place, hour, and your best photo from *Photo mode*.
- What you leave standing costs a part of the gear.

</details>

#### Market apps

Four apps for the phone: buy cars new, used or at auction, order groceries, and play with a made-up coin.

- **Switch on:** *MODS › Library › Better Life › Market apps*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the cars and the driver who brings things
- **Keys:** no key yet: Bring my car here
- **Connected:** 🟡 partly. What is still missing: cars come to the road, never into a garage; there are no pictures of them; the bidders at the auction exist on paper only.
- **State:** In testing. Passes its automatic code test. Not yet played in the game.
- **Version:** 0.3.0, new in 1.0.0
- **Ideas and data:** Own work. The prices are a rule of our own.

<details><summary>How it works</summary>

- *Forecourt:* 164 new cars in twelve classes. Pay at once or in daily instalments. Three missed ones and the car is fetched back.
- A new car is ready after three minutes. Call it with the app, the row or a key: it stands at the road near you or at your waypoint.
- *Used cars* have a condition, miles and sometimes hidden faults. Look the car over, drive it for three minutes, bargain twice: what you find brings the price down.
- Your cars keep parts, condition, miles and last place. One of them is on the road at a time. A wreck stays yours and can be put right.
- *Gavel:* three to six lots each day of the game. What the others would pay is fixed before the first bid. Name your limit and the app bids for you; you pay when you win. Sell your own cars there, with a reserve if you like.
- *Conch:* a made-up coin with news, a chart and limit orders. It goes up as much as down and each deal has a fee: on average you lose.
- *Larder:* food for the kitchen of *Needs*, snacks, drinks and bandages for your bag. A driver brings them, or a box stands beside you. Baskets can be kept or ordered again by themselves.

</details>

#### Hardcore

A harder game with a goal: one life, a rule book for all strict parts, and challenges.

- **Switch on:** *MODS › Library › Better Life › Hardcore*
- **Keys:** <kbd>Delete</kbd> Seatbelt on / off
- **Connected:** 🟢 yes. A crash without the seatbelt costs health; you are not thrown out of the car.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 108 checks passed, 0 failed. Hardly tested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.5.1, first in 0.10.0
- **Ideas and data:** Own work, after the wishes of players in 2026.

<details><summary>How it works</summary>

- Makes the game harder and more real. Pick *Realistic* or *Hardcore* on its page.
- You heal slowly or not at all, limp when badly hurt and run out of breath sooner. *Headshots kill.*
- *One life*: begin a run. It counts days, money and deeds until you die. Death ends the run only, *your saves stay as they are*.
- *Challenges* for a run: no firearm, never at the wheel, start from zero. You get one warning.
- The *rule book* sets how strict *Needs*, *Injuries*, *Firefights*, *Police Supremacy* and *Economy & money balancer* are, with one step. Each can be changed on its own page afterwards.
- In a car, <kbd>Delete</kbd> fastens your seatbelt. Without it a hard crash costs you health: the faster you were, the more.
- The police remember the *car you fled in* and fine you for speeding when they see it. Dying costs a hospital bill.
- In testing, off at first: *Guns can jam*. After 90 shots clean them on the page.
- Every part has its own switch; changing one makes the level *Custom*. *Off* puts everything back.

</details>

#### Body feedback

Your state shows: sweat, wet clothes, a heartbeat at the screen's edges, and a view that sways, shivers or drifts.

- **Switch on:** *MODS › Library › Better Life › Body feedback*
- **Keys:** none
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 125 checks passed, 1 failed. Failed: the swaying view did not show on 2026-12-24 either, although it uses another camera shake now. Untested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.4.0, new in 1.0.0
- **Ideas and data:** Own work. Which camera shake moves the view on this build is a finding of Kerosene. The flags of a person come from the GTA VI data dumps of DurtyFree, what the game's functions do from the readings of rage.tools.

<details><summary>How it works</summary>

- Your state shows on your character and on the screen: sweat, wet clothes, a heartbeat when you are badly hurt.
- The *view sways* when you are out of breath, shivers when you are cold, and drifts when it is too hot or you are drunk. Only the strongest sign shows. It is in testing.
- With *Injuries* and *Needs* on, a hurt arm and frayed nerves make your aim unsteady.
- Every piece has its own switch on its page. Blood, the game's low-health look, the bleeding flag and the limp are in testing.

</details>

#### Firefights

How a gun fight plays, as three profiles, with opponents who can lose their nerve.

- **Switch on:** *MODS › Library › Better Life › Firefights*
- **Keys:** none
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 80 checks passed, 0 failed. Untested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.3.0, new in 1.0.0
- **Ideas and data:** Own work. What the game's functions are called comes from the GTA VI NativeDB (CC BY 4.0) and the readings of rage.tools.

<details><summary>How it works</summary>

- Three profiles for how a gun fight plays: Film (they miss a lot, you last), Street (even), Serious (a few hits end it).
- It sets how well they aim, how fast they fire, how much they take and what their weapons do to you, for the people in a fight with you.
- Opponents have *nerves*: the wounded may run, the last one may *give up*, one may *call for help*: stop the call within five seconds. Gangs, guards and passers-by differ. The police never give up.
- After the fight walk up to whoever gave up or is wounded: *bandage* them, *ask them out* or let them go. People remember it, also when you leave somebody lying there.
- Each piece can be set on its own on the part's page; Off puts the game's values back.

</details>

### The city

#### City traffic

Drivers answer your lights, mind you in their way and want accidents settled. Ambulance and police at an accident, parking tickets, sirens, rush hour, traffic events.

- **Switch on:** *MODS › Library › Better Life › City traffic*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the ambulance and the patrol car at an accident
- **Keys:** <kbd>Page Up</kbd> Flash the car ahead
- **Connected:** 🟡 partly. What is still missing: nobody honks. A thief who is arrested is fetched by a patrol car of *City services* or led away on foot.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 198 checks passed, 0 failed. Untested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.6.0, new in 1.0.0
- **Ideas and data:** Own work. The idea of flashing at the car ahead comes from Nosee's Flash to pass.

<details><summary>How it works</summary>

- Press <kbd>Page Up</kbd> behind somebody: your lights flash at the car ahead. Some *speed up* or *move over*, some *brake* or get angry. Creep along in front of somebody and *they* flash at you.
- You hit a car? The driver gets out. *Stand by them*: pay, report it to the insurance, argue, or ask somebody who saw it. Or drive off and hope nobody noted your plate.
- Somebody is *hurt*? Stay with them: an ambulance and a patrol car drive up (in testing). If you leave, it is a hit and run.
- *Parking* (in testing): a car left standing in the road gets a ticket after ten minutes, and the third one in a week costs a point. Beside the road and in the car parks it is safe.
- *Being towed* is off at first: your car then stands locked at the nearest car park until you pay.
- With a *siren* on, the cars ahead make way. *Rush hour* on the page fills the streets by the time of day, and one part of town is worse than the rest: the news say why.
- *Traffic events:* a broken-down car, road rage, a hitchhiker, a car thief. They are marked on your map, the task is at the top.
- In testing: whoever is arrested wears *handcuffs you can see*, until they are taken off. This needs *SETTINGS › Labs*, experimental spawning.

</details>

#### Street life

Things happen to people around you, and each part of town makes up its own mind about you.

- **Switch on:** *MODS › Library › Better Life › Street life*
- **Needs:** *SETTINGS › Labs*, experimental spawning for people who come back and a runaway dog
- **Keys:** no key yet: Say yes in an event, Start an event now
- **Connected:** 🟡 partly. What is still missing: most of what people say is text only, the voice has a greeting, a thank you and an insult. A thief who is arrested is fetched by a patrol car of *City services* or led away on foot.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 225 checks passed, 2 failed. Failed, both in one scene with a hungry stranger: the check answered one picture too early. It is mended. Hardly tested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.7.0, first in 0.10.0
- **Ideas and data:** Own work. The idea of gangs that remember you comes from Los Santos RED for GTA V.

<details><summary>How it works</summary>

- Now and then something happens near you, with people *already in the street*. They are marked on your map; the task is at the top. There are sixteen kinds, each with a switch.
- *Purse snatcher:* catch them on foot. *Fight:* aim, or stand between them. *Fainted:* stand by them for 6 s. *Lost tourist:* walk them to the marker.
- *Musician, drunk, confused, quarrel, charity, proposal, open car:* go to them and choose. There are two or three ways out, and not every one is nice.
- *Each part of town* has its own opinion of you. Only what somebody sees counts, and a day later the parts next door have heard of it. A good name pays better and brings help, a bad one brings muggers.
- Whom you helped or caught may *come back* a day or two later: with a present, a request, work, or an old grudge.
- *Gangs* remember you as well. Hurt one of them and they turn on you; presents and parcels make friends. Jobs and six ranks are in testing and off at first.
- Try one: *Start an event now* on the panel. In a busy street it works best.
- In testing: whoever is arrested wears *handcuffs you can see*, until they are taken off. This needs *SETTINGS › Labs*, experimental spawning.

</details>

#### People answer

Passers-by speak up, with the game's own voices, about what you do and what they see of you, and you can answer them.

- **Switch on:** *MODS › Library › Better Life › People answer*
- **Keys:** no key yet: My horn key, Answer them: friendly, Answer them: cheeky
- **Connected:** 🟡 partly. What is still missing: your answer is one of two tones, a talk is a click of its own (*Conversations*); without that part they forget you when the game closes; for honking you must set your horn key.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 42 checks passed, 0 failed. That was its first run in the game. Untested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.2.0, new in 1.0.0
- **Ideas and data:** Own work. How to ask the game for a recorded line was learned from VISE.

<details><summary>How it works</summary>

- Passers-by say something that fits: when you run into them, aim at them, save them, or when you are hurt, wanted or drive a fast car.
- They see more than that: your dog, new clothes, a mask, a car in pieces, what this part of town thinks of you, and what *City news* writes.
- They speak with the game's own voices. Where a voice has no such line, a short text stands beside the person.
- Answer them: set *Answer them: friendly* and *Answer them: cheeky* on the page. You have eight seconds.
- They remember you for a while: be rude or kind in the talk menu and meet them again.
- With *Conversations* on, the text beside a person fits who they are. Nobody made for the story says anything.
- It is rare on purpose. *How talkative* and *Pause after a remark* on the page change that, and each reason has its own switch.
- For the horn, set *My horn key* to the key you honk with.

</details>

#### Conversations

Talk to anybody in the street: they react to you, some become people you know, and some have a story to tell. Also plays written conversations for missions of your own.

- **Switch on:** *MODS › Library › Better Life › Conversations*
- **Needs:** *SETTINGS › Labs*, experimental spawning for people you know who come to an appointment
- **Keys:** a short right click with empty hands, then 1 to 9 · no key yet: Talk key, besides the right click, Talk through the car window
- **Connected:** 🟡 partly. What is still missing: only who told you their name remembers you when the game closes; new sentences are text, the voice says short recorded lines only; no gestures while they speak.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 354 checks passed, 0 failed. People who ran away, fought back and raised their hands were seen working in it, and so were the answers, the time, the way to a place, nine postures, walking with you and the call to the police. The patrol car that takes somebody away did not come in that run, see [City services](#city-services). Hardly tested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.4.0, new in 1.0.0
- **Ideas and data:** Own work. The names of the postures and how to ask for a recorded line were learned from VISE. Taking the line that fits the most of what is true is an idea Valve showed at GDC 2012.

<details><summary>How it works</summary>

- What people say fits who they are, the hour, the weather and what you did.
- Empty hands, look at somebody up to nine metres away and click the right mouse button *briefly*. Hold it and it stays the game's own focus.
- Answer with 1 to 9, the arrows or the mouse; a sign › opens more answers. Walking away or a second right click ends it. In a mission everybody is left to the game.
- Whoever tells you their name is *known*: you meet them at their usual place at the same hour, or by appointment. They are in *Contacts* on the phone. Be kind and they walk with you or give you their number; insult them and some of them hit back.
- *Ask something*, then *Let me ask you something else*: rumours, work, or what worries them. Some have a *story*, told over three to five meetings.
- *Talk through the car window*: stop beside somebody and press the key you set.
- Somebody at the phone after a threat? You have *ten seconds* to talk to them again, or to leave.
- Ask for the way: with *Map markers* on, a real place nearby is named and the arrow leads you there.
- In police clothes there is *Police business*: papers, a witness, an arrest. The patrol car of *City services* takes them away. With that part off, nobody can be arrested in a talk.
- Your own lines go into *my_lines.txt* in the part's folder. For authors: *docs/lua-api.md*, Talking to people and Conversations, and the mod in *examples/small-mission*.
- In testing: whoever is arrested wears *handcuffs you can see*, until they are taken off. This needs *SETTINGS › Labs*, experimental spawning.

</details>

#### Police Supremacy

The police do police work: they stop, fine and arrest, you and others, and they do not forget.

- **Switch on:** *MODS › Library › Better Life › Police Supremacy*
- **Needs:** *SETTINGS › Labs*, experimental spawning for checkpoints
- **Keys:** no key yet: Pay the witness
- **Connected:** 🟢 yes. Whoever is arrested is fetched by a patrol car of *City services* or led away on foot by the officer. Giving yourself up is a fine, or a sentence when *Prison* is on.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 237 checks passed, 1 failed. Failed: the police uniform from close up; the check was too strict and is mended. Your own arrest as a scene ran through on 2026-12-22, 2026-12-23 and 2026-12-24 (cuffs, the officer walks you to the patrol car, the ride, the station, a sentence; switched off on the way; running away). Untested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.9.0, new in 1.0.0
- **Ideas and data:** Own work. How to tell that the phone is out was learned from ViceTweaks, and what a few unnamed functions of the game answer from VISE. The idea of a stop with papers and a fine comes from Better Traffic Laws and PullMeOverRemade for GTA V.

<details><summary>How it works</summary>

- Speeding, a crash, the phone in your hand, alcohol or a *stolen car* count when an officer *sees* it. You are pulled over: stop and stay in the car.
- With *Traffic stop* on, the officer comes to your window and you can talk. Without it the check of papers, breath and seatbelt runs by itself. Then it is a warning or a *fine*.
- Everything goes into your *record*: what, where, and who saw it. Small things are forgotten after seven days of the game, middle ones after twenty. The same again costs more. It is in *Documents* on your phone.
- What you do not pay brings two reminders, then a *warrant*: the next stop ends in an arrest. Pay on the page or on the phone, and it is gone.
- Officers have names and know you again in their district.
- People who fight or steal cars near an officer are *arrested*. Only somebody who shoots is shot at. A patrol car of *City services* fetches them, or the officer leads them off on foot.
- No officer near? Then only a *witness* can call them, and that takes 12 seconds: aim at the red marker, or pay them. Nobody saw it: no stars.
- One or two stars? Put the gun away and *stand still* near an officer: a fine instead of a fight. With *Prison* on you are asked: the fine or a sentence.
- In testing, off at first: *Arrest as a scene*. An officer cuffs you, another one walks you to the patrol car of *City services*, and it takes you to the police station of Hamlet. The whole way, a short part or none, and one key skips the rest. Run, shoot or get out, and the stars are back.
- In testing, off at first: *checkpoints at night* with lamps you see from afar, officers who also *chase others*, a whole *police uniform* that fools them, and *other clothes* that shake them off.
- In testing: whoever is arrested wears *handcuffs you can see*, until they are taken off. This needs *SETTINGS › Labs*, experimental spawning. With *Arrest as a scene* you wear them, too.
- With *Economy & money balancer* on, fines become bills; with *Licence and wallet* points go on your licence.

</details>

#### Prison

After an arrest, if you say yes: a sentence in Hamlet with a real day in it, people who deal with you, bail at any time, and probation afterwards.

- **Switch on:** *MODS › Library › Better Life › Prison*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the people in the yard and the infirmary
- **Keys:** no key yet: Pay bail
- **Connected:** 🟡 partly. What is still missing: the rooms of the prison itself: everything indoors is the hall of the police station, and the infirmary is a furnished corner of a warehouse.
- **State:** Passes its automatic code test. A first stage. Complete run in the game on 2026-12-24, with the finished 1.0.0: 229 checks passed, 0 failed. It went through the whole course: station, yard, the six things to do, bail, a sentence served to its end, a death in custody and an arrest. The station stayed quiet for 30 seconds, and the yard gave no stars in 60. Nobody has played a sentence by hand yet. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.6.0, new in 1.0.0
- **Ideas and data:** Own work. Places and times are our own measurements in the game. The police stations are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- After an arrest you are asked whether you want to serve a sentence in *Hamlet*. Say no, and nothing happens. Give yourself up to *Police Supremacy*, and the choice is the sentence or the fine. *Record and court* can send you here, too.
- A day in there is ten real minutes, on the prison's own clock: *roll call, breakfast, work, yard, dinner, lock-up*. A short sentence begins shortly before the yard.
- Walk to a symbol and use it. *Work* has several steps, brings a wage and makes the sentence shorter. Good *conduct* does so as well.
- In the yard are a guard and two of four inmates. The *bully* may ask for money: call the guard, pay, stand firm or walk away. Weapons and fights raise the *alarm*. One call a day, and with a longer sentence a visit.
- *Pay bail* ends it at any time. You are asked first, and it is real money.
- While you serve, *Never wanted* and *Police ignore you* are on, and afterwards as they were before.
- If you die in there, the game does what it always does and takes what it always takes. Then you wake up in the *infirmary*, and the sentence goes on.
- After ten minutes or more there is *probation*: report twice at a police station, no weapon in front of officers, one evening at home. A second breach goes to court. You can end it on the page.
- In testing, off at first: *ways out of the prison*, *more people in the yard*, and *an old enemy* who looks for you.
- *Stop it* always takes you back to where you were, at once. So does switching this part off. *Try it* shows all of it without an arrest, and bail is free then.

</details>

#### Record and court

What you do gets a date, a lawyer and a verdict, and it stays in your hands until the end.

- **Switch on:** *MODS › Library › Better Life › Record and court*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the witness
- **Keys:** none
- **Connected:** 🟡 partly. What is still missing: the hearing is four questions at the entrance of the courthouse; nobody has proven that one can get into its hall.
- **State:** In testing. Passes its automatic code test. Short run in the game on 2026-12-24, with this version: 78 checks passed, 0 failed. Nobody has played it by hand yet.
- **Version:** 0.3.0, new in 1.0.0
- **Ideas and data:** Own work. The courthouses and law firms are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- A *middle* or *severe* offence, or the third small one within five days of the game, brings a *summons* by mail. It is in *Documents* on your phone.
- The paper shows the *chance of a conviction* and everything it is made of. What you do before the hearing changes it.
- Hire a *lawyer* at a law firm or by phone, pay the *damage*, or talk to the *witness* near the place where it happened. A bribe comes out every third time.
- A photo shows you? Take a *photo of the place* with *Photo mode*, or keep the diary of *Planner*.
- Be at the courthouse *in time*, clean and with no gun in your hand. The hearing is four short questions.
- No time? Pay to bring it *forward*, or let it be decided *in writing* without you.
- The verdict: free, a fine, community service (*City jobs*), probation, a driving ban, a course (*Traffic rules*) or prison (*Prison*). *Not guilty* brings your fine back.
- A small fine you find unfair? *Appeal* within seven days.
- *Try it: a hearing now* has no consequences.

</details>

#### Traffic stop

A patrol car stops you, the officer comes to your window, and what you answer matters.

- **Switch on:** *MODS › Library › Better Life › Traffic stop*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** no key yet: Stop this
- **Connected:** 🟢 yes. *Police Supremacy* and *Traffic rules* hand their stops over to it. Whether your lights are on cannot be read, so nobody asks about them.
- **State:** In testing. Passes its automatic code test. Not yet played in the game.
- **Version:** 0.3.0, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- An officer saw you speed, or they only want to see your papers. A patrol car comes up behind you with its light on: pull over to the right and stop. Slow down and you get more time.
- Stay in the car. One officer walks to your window, the other one waits by the patrol car.
- Be polite, joke, argue or say nothing. The panel shows how much patience is left. Calm officers forgive more, strict ones do not laugh, new ones overlook things, tired ones want to go home. They remember you for the rest of the day.
- They look at your licence, registration and insurance, at tyres, windows and the seatbelt. Sometimes there is a breath test, sometimes they ask to look into the car. You may say no.
- No valid licence: first a fine and a day of the game to show one, then the car stays where it is, the third time you are arrested.
- Too much to drink or a stolen car: you do not drive on. The car stays yours and is marked on the map. When it stands in the way it is put beside the road, by a tow truck with *City services*.
- You can offer money. Few take it, and when one does not, it gets dearer.
- Do not stop and you get one more warning, then it is on your record. A star only comes when you switch on *Driving off brings a star*.
- *Stop this* ends it at any time, and nothing comes of it. *Test: a general check* shows you one at once.
- Off at first: checkpoints at the side of the road.

</details>

#### Traffic rules

The road's own speed limit on the screen, offences with points, speed cameras, and a mark for how you drive.

- **Switch on:** *MODS › Library › Better Life › Traffic rules*
- **Keys:** none
- **Connected:** 🟢 yes. *Police Supremacy* and *Traffic stop* pull you over, *Licence and wallet* and *Economy & money balancer* keep the points, *Record and court* can order the course, *Cruise control* takes the limit.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 93 checks passed, 0 failed. The road's own speed limit and the game's six counters were confirmed in the game on 2026-12-22. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.5.1, new in 1.0.0
- **Ideas and data:** Own work. What the game's functions are called comes from the GTA VI NativeDB (CC BY 4.0) and the readings of rage.tools. The places of the cameras are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- Roads have their own *speed limit*: the game knows it, and this part shows it on the screen.
- Speeding, a red light, the pavement, driving against the traffic, hitting a car or a person and driving drunk are offences. An *officer has to see it*.
- *Traffic stop* sends the officer to your window. Without it *Police Supremacy* pulls you over, and without both you get a ticket.
- *Speed cameras*: thirty stand in the same places, three move every day. A flash, and an hour or two of the game later a *letter* with the fine and the points.
- Seven clean days of the game take *three points* off. The *driving course* on the page takes four: emergency stop, keep the limit, drive backwards.
- *How you drive* is a mark from 0 to 100. With a good one the fines by letter cost less, with a bad one more.
- Every offence has its own switch on the part's page. In testing, off at first: turning without an indicator.

</details>

#### City rhythm

Streets follow the clock, the weekday, the rain and the kind of place: empty at night, busy at rush hour, lively on the beach, full around a match.

- **Switch on:** *MODS › Library › Better Life › City rhythm*
- **Keys:** none
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 36 checks passed, 1 failed. Failed: *the streets empty slowly*. That check counts pictures instead of time and fails by itself when the frame rate is low, so it says little about the mod. Untested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.3.0, new in 1.0.0
- **Ideas and data:** Own work. The parts of town and what kind each is are our own list; the shopping centres and the stadiums are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0). What the game's functions for crowds do comes from the readings of rage.tools.

<details><summary>How it works</summary>

- The streets follow the clock, the weather and the kind of place: empty at four in the morning, busy at rush hour, quiet in the rain, lively on the beach at night, dead at a shopping centre after closing time.
- At the *weekend* the night ends two hours later and the beach is full by day, while the offices are half empty (in testing).
- On some days there is a *match* in a stadium or a *market* at a shopping centre. Around it the streets stay full; the page and the news say where (in testing).
- It only thins people and traffic out, never adds to what the game puts there.

</details>

#### City news

The city talks about what really happened: a page in your phone's browser, fed by all the other mods.

- **Switch on:** *MODS › Library › Better Life › City news*
- **Keys:** none
- **Connected:** 🟢 yes. An interview is a panel, nobody comes with a camera.
- **State:** In testing. Passes its automatic code test. Not yet played in the game.
- **Version:** 0.3.0, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- On your phone: *Browser*, then *City news*. The page in the menu shows the same.
- Up to five stories a day of the game, the weightiest first. What *nobody saw* is not in the paper, and nothing is made up.
- At first you are *somebody*. Then they know your car, then what you wear, in the end your name. Quiet days let them forget.
- An *interview*, once a day: the calm way lifts your name in that part of town, the loud way makes you known.
- A bad story can disappear for money, once in three days. A story that is *wrong* can be corrected for nothing.
- The *tip of the day* is true: a job somebody offers now, or something for sale.

</details>

#### Storm season

Bad weather matters: a warning, windows to secure, people who need help, and a bill afterwards.

- **Switch on:** *MODS › Library › Better Life › Storm season*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the people who need help
- **Keys:** none
- **Connected:** 🟡 partly. What is still missing: boards, sandbags, branches and broken windows cannot be seen: you see the work and the bill, not the things.
- **State:** In testing. Passes its automatic code test. Not yet played in the game.
- **Version:** 0.3.0, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- This part never changes the weather; it waits for the storms the game brings. *It begins with* says which weather counts.
- A *storm warning* gives you about two minutes. Go to the door of your homes and shops and *secure the windows*, or call *Storm repairs* on the phone.
- Every minute of the storm costs money where the windows are open. Secured places are nearly safe.
- Out there people need help: boards, sandbags, a way to a dry place. They are marked on the map.
- Afterwards repair the damage at the door yourself for less. After two days a builder does it and sends the bill.
- For a while there is the job *Clean up after the storm* on the board of *Work*.
- *Storm drill* on the page shows it all, without damage.

</details>

#### Hospital

Hurt? An ambulance comes, two medics look after you, and a doctor treats you at one of thirteen hospitals.

- **Switch on:** *MODS › Library › Better Life › Hospital*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** none
- **Connected:** 🟡 partly. What is still missing: the doctor stands outside the building, there is no stretcher; two of the thirteen hospitals have rooms in the game's data, and going in is unproven and off.
- **State:** In testing. Passes its automatic code test. Not yet played in the game.
- **Version:** 0.2.0, new in 1.0.0
- **Ideas and data:** Own work. The positions are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- *Call an ambulance* on the mod's page or on the phone. A driver and two medics come, walk over and look after you. Stand still meanwhile.
- Then choose: *ride with them* in the back, be *there at once*, or stay. During the ride one key takes you there or lets you out.
- At the hospital the doctor asks three times: *examination* (a quick look or an X-ray), *treatment* (dressings, full treatment, or a night in bed) and what you take home. Every answer shows its price, and time passes.
- *Break it off* whenever you like. Only what was done is on the bill, and an examination counts for two more days.
- With *Economy & money balancer* a health insurance pays its part. Without it you pay from your wallet, and what is missing is written off.
- Somebody lies hurt? *Get them to a hospital*: by ambulance, or in your own car. It costs nothing, and you can *visit* them for three days.
- Thirteen hospitals are *red markers* on the map (with *Injuries* on, its clinics are the same places). A doctor stands outside.
- In testing, off at first: *Go inside* and *Wake up in hospital after dying*.

</details>

#### City services

The public side of the city: ambulance, fire service, patrol car, a real bus, counters with somebody at them, lost property, and crimes you can report.

- **Switch on:** *MODS › Library › Better Life › City services*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the vehicles and people
- **Keys:** none
- **Connected:** 🟡 partly. What is still missing: no water comes from the firefighters' hose; the counters sell only the day pass; the railway is a dark screen.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 205 checks passed, 4 failed. Failed: the patrol car that takes somebody away did not come. It started 186 m away beside a divided road, got stuck twice and gave up; it has not been seen working since the test builds of 2026-12-22 and 2026-12-23. Seen working in that run: the ambulance came and helped, and the patrol car of your own arrest drove you to the station. The fire engine with its crew came and put the fire out in a later run the same day. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.6.0, new in 1.0.0
- **Ideas and data:** Own work. What makes up a siren with its lights, how the vehicles look and the hose are findings of HelpMe, LPDFR and VI-MP.

<details><summary>How it works</summary>

- The city on your phone: take it out, press *K* and open *City*. Without *Phone apps* the same is on the mod's page.
- *Ambulance:* two paramedics drive to you: stand still. A health insurance pays its part of the price. When a wound needs a clinic they offer to take you there. With *Hospital* on, that part takes over from there.
- *Fire service:* comes when something burns near you, or when you call it. It costs nothing.
- *Patrol car:* it fetches people who were arrested, one car at a time, and you when you give yourself up and *Arrest as a scene* is on in *Police Supremacy*. When the game arrests you by itself during that scene and takes money for it, the money goes back into your account.
- *Report a crime* (in testing): fight, shots, theft, fire or somebody hurt. A patrol car comes and the officer asks once more. The result is in your mail the next day. Only what really happened near you in the last two minutes counts: a false report is fined, unless you take it back.
- *Counters* (in testing): outside the open town hall, tax office and police station somebody stands with a clipboard. Take a number and wait until it is called. A day pass costs less there than on the phone.
- *Lost property:* hand in at a counter what you found and do not want to keep. The owner may leave a reward. After three days without one it is yours.
- *Bus and rail:* stand within 120 m of a station and choose where to. A bus drives up (in testing): get on, and one key skips the rest of the way. When none comes, the picture goes dark for a moment and the clock moves on.
- *Vehicles for the other mods* (in testing): a tow truck, a mechanic, a delivery or a debt collector drives up when another mod asks.
- Without experimental spawning all of it goes the short way. Stations and offices come from the part *Map markers*: switch it on.

</details>

### Driving

#### Cruise control

Numpad 9 holds the speed you drive at, numpad + and - change it; brake and it is off. It can keep to the limit and keep its distance, too.

- **Switch on:** *MODS › Library › Better Life › Cruise control* (on as soon as Better Life is on)
- **Keys:** <kbd>Num 9</kbd> Cruise control on / off · <kbd>Num +</kbd> Faster · <kbd>Num -</kbd> Slower · no key yet: Resume
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 88 checks passed, 0 failed. Hardly tested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.5.0, in VINCØ since 0.9.0
- **Ideas and data:** Own work. The idea, and the function of the game that sets the speed, come from VISE's example of a cruise control.

<details><summary>How it works</summary>

- Get into a car, drive, and press <kbd>Num 9</kbd>: the car holds this speed. <kbd>Num +</kbd> and <kbd>Num -</kbd> change it. How much one press is, you set on its page.
- It works from *20 kph* on, up to 290 kph, and says so when you are too slow.
- Want to overtake? Press the gas: it lets you, and comes back to the set speed when you let go.
- The brake, the handbrake, leaving the car, a crash or an engine that stops switches it off, at once. *Resume* takes the last speed up again.
- *Keep to the limit of the road* (in testing, off at first): never faster than the road allows, with a margin of your choice.
- *Keep a distance to the car ahead* (in testing, off at first): slows down behind a slower car, to a standstill if it stops. It does not see around bends: keep your foot near the brake.
- The *speed limiter* works the other way round: you drive, but never faster than the set speed.

</details>

#### Car care

A car uses fuel, gets dirty and wears out, and it remembers what it has been through. Fuel stations, 41 workshops, a mechanic who comes to you, a can, a car wash, indicators.

- **Switch on:** *MODS › Library › Better Life › Car care*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the mechanic, with *City services* on
- **Keys:** no key yet: Fill up, or use a can, Roadside service, Indicator left, Indicator right
- **Connected:** 🟡 partly. What is still missing: worn brakes brake as before; there are no hazard lights.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 146 checks passed, 0 failed. A badly worn engine runs on. Untested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.3.1, new in 1.0.0
- **Ideas and data:** Own work. What the game's functions are called comes from the GTA VI NativeDB (CC BY 4.0) and the readings of rage.tools.

<details><summary>How it works</summary>

- The fuel gauge shows in the Mod meters widget and on the speedometer. Fill up at a fuel station (*Map markers* leads you there) or anywhere from a can.
- A worn engine misfires and loses speed; worn tyres slide in the rain. Old oil and a flat battery make themselves known too (in testing).
- *Workshops* (in testing): stop at one of the 41 and choose: oil, brakes, battery, tyres, rain tyres, or everything. A cheap one leaves a little wear, a first-class one costs more.
- *Roadside service* (in testing): a mechanic drives up in a van and looks into the engine bay. Stay with the car; you pay when it is done. Without *City services* and experimental spawning it is done at once.
- *Its life:* distance, wear, crashes and services are written down for each car.
- Indicators: give the two keys on the part's page a key of your choice. What counts, and how fast, is set there too.

</details>

#### Route arrows

The GPS route as arrows on the road ahead, and the next turn in words.

- **Switch on:** *MODS › Library › Better Life › Route arrows*
- **Keys:** no key yet: Whole way / only near turns
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 50 checks passed, 0 failed. Seen in the game on 2026-12-20. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.4.1, in VINCØ since 0.9.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- Set a waypoint on the map: glowing 3D arrows show the way *on the road* in front of you.
- They follow the game's own GPS route. The *next turn* is brighter, and at the bottom it says left or right, the street and how far it is (in testing).
- Shortly before the goal you read what is there, whether it is usually open, and where you can park (in testing). This needs *Map markers*.
- The whole way or only near turns, how far ahead, shape, size, height and floating: all on its page.

</details>

#### Street race

Races on tracks the mod makes for you or you record: rivals, time trial, elimination, drift, a league with a season, prize money and stakes.

- **Switch on:** *MODS › Library › Better Life › Street race*
- **Needs:** *SETTINGS › Labs*, experimental spawning for rivals
- **Keys:** no key yet: New track: go, Race this track, Start / finish recording
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 153 checks passed, 0 failed. Hardly tested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.6.0, first in 0.10.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- *New track: go* on the panel makes a track from the road you stand on. Stop at the start and the countdown runs.
- Arrows show the next checkpoint, the box on top your time, the *limit* and two small *tasks*. The prize, more for each rival behind you, and the tasks are paid at the end. Two prize races each game day, then for honour or a stake.
- *What you drive* (in testing): a race against up to five rivals who drive fair, a time trial against your best time, *elimination*, or *drift* with points.
- *Next race of the season* (in testing): eight rivals with a car, a way of their own and a memory. Eight races, one table.
- *Stake* (in testing): money, or the car itself. It is taken at the start; giving up loses it.
- Off at first: *Night races bring the police*.
- Your own track: *Record a new track*, drive it, then *Finish the track here*. *Turn the track round* makes a second one the other way. *Share tracks* writes all of them to a text file and reads those of a friend.

</details>

#### Car trade

Look at used cars, find what is wrong with them, put them right and sell them at a profit.

- **Switch on:** *MODS › Library › Better Life › Car trade*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** none
- **Connected:** 🟢 yes. The yard with your cars exists on paper; the car itself comes to you.
- **State:** In testing. Passes its automatic code test. Short run in the game on 2026-12-24, with this version: 100 checks passed, 0 failed. Nobody has played it by hand yet.
- **Version:** 0.3.0, new in 1.0.0
- **Ideas and data:** Own work. What a car is worth is our own rule, by its kind.

<details><summary>How it works</summary>

- Four ads a day, on the phone (*Browser, Used cars*) or on the mod's page. A sentence in the ad may be a hint.
- Go and look: car and seller wait by a road near you. There are five things to check and time for two.
- What you find speaks for you when you ask for less. Ask twice in vain and they drive away.
- Do the papers not fit? Then the car is stolen: the police fetch it sooner or later, and it goes on your record.
- An expert finds every fault, the workshop puts right what you know of, and you wash it yourself.
- Put an ad in the paper: a low price brings three people, a high one only one. Say what is wrong and they take less off.
- Two cars at once, three days each. After that a dealer takes it for less than it is worth.

</details>

#### Speedometer and trip computer

Speed, distance, time and average at the wheel, and a logbook of your drives.

- **Switch on:** *MODS › Library › Better Life › Speedometer and trip computer* (on as soon as Better Life is on)
- **Keys:** none
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 30 checks passed, 0 failed. Untested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.4.1, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- Get in and drive somewhere. The speed shows from the first metre. *Set the trip to zero* and everything else about it is on its own page.
- *Logbook* (in testing): a minute after you got out, the drive is written down: from, to, distance, time. Drives under 200 m are left out.
- A drive during a job counts as *work*. On the page, or in the phone's Documents, you can say it yourself.
- *This car in all* adds up what you have driven with each model.

</details>

### On the screen

#### Status display

Health, stamina, focus and your needs in one widget, or only what is missing.

- **Switch on:** *MODS › Library › Better Life › Status display* (on as soon as Better Life is on)
- **Keys:** none
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 23 checks passed, 0 failed. Untested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.4.1, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- Health, stamina, focus and your needs in one widget, with marks for what is bad or good.
- *Only what is missing* keeps the screen empty: a line appears for what stands under 35 %, and goes again when it is well.
- With it come *signs* for sore muscles or good shape, bad nerves and days on probation.
- Everything about it is set on its own page.

</details>

#### Status effects

What your state does to you, with the reason, how long it lasts and what helps.

- **Switch on:** *MODS › Library › Better Life › Status effects* (on as soon as Better Life is on)
- **Keys:** none
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 128 checks passed, 0 failed. Untested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.6.0, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- What your state does to you: well fed, rested and hydrated help, hunger, thirst and tiredness cost you.
- With *Needs* on, *training*, coffee, fast food, a cold, a bad stomach, the heat and your nerves count as well.
- Its page lists every effect with its *cause*, how long it stays and *what helps*.
- Everything about it is set on its own page. *Test* there lets you try the effects.

</details>

#### Weather display

The weather now and the time of day on screen, and what to do about it.

- **Switch on:** *MODS › Library › Better Life › Weather display* (on as soon as Better Life is on)
- **Keys:** none
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 26 checks passed, 0 failed. Untested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.5.1, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- The menu's weather card, or one simple line at a place you choose.
- *Advice*: a jacket for rain, water for the heat, lights for the fog, a roof for the storm. On the page, and on the screen when you want it.
- Everything about it is set on its own page.

</details>

#### Wanted display

The police stars, the way to the next one, and whether the police are after you or only looking.

- **Switch on:** *MODS › Library › Better Life › Wanted display* (on as soon as Better Life is on)
- **Keys:** none
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 19 checks passed, 0 failed. Untested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.4.1, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- The stars, how far it is to the next one, and whether the police are after you or only looking.
- An *arrest warrant* and *probation*, when *Police Supremacy* or *Record and court* keep a record of you.
- Whether the *description* still fits: your clothes and your car as they were when the last star came, or as on the poster of *Bounty*.
- The last two are on the page, and on the screen only when you switch it on.

</details>

#### Weapon display and crosshair

The gun in your hand with calibre and rounds, and a crosshair while the game's own is hidden with its HUD.

- **Switch on:** *MODS › Library › Better Life › Weapon display and crosshair* (on as soon as Better Life is on)
- **Keys:** none
- **Connected:** 🟢 yes. The name of a rare version of a weapon cannot be told from Lua.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 29 checks passed, 0 failed. Untested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.4.1, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- Four choices on its page: the display, the crosshair, its look and its size.
- With *Hardcore* and *Guns can jam*: how dirty your guns are, on the page, and on the screen when you want it.

</details>

#### Enemy health bars

A thin red bar over the head of people you fight. It empties with the health they lose.

- **Switch on:** *MODS › Library › Better Life › Enemy health bars* (on as soon as Better Life is on)
- **Keys:** none
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 40 checks passed, 0 failed. Untested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.4.0, new in 1.0.0
- **Ideas and data:** Own work. How the bones of a person are named is a finding of Riptide.

<details><summary>How it works</summary>

- Armour lies over it in blue and is shot away first.
- Whoever gives up gets a pale bar.
- With a switch, the people you hunt and those who hunt you carry their name over it.
- Everything about it is set on its own page.

</details>

#### Threat arrows

Small red arrows point to people who are fighting you and are out of sight.

- **Switch on:** *MODS › Library › Better Life › Threat arrows* (on as soon as Better Life is on)
- **Keys:** none
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 25 checks passed, 0 failed. Hardly tested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.4.0, first in 0.10.0
- **Ideas and data:** Own work. The idea comes from Riptide.

<details><summary>How it works</summary>

- The nearer they are, the *stronger* the red. One arrow stands for everyone in that direction.
- The game itself says who fights you. Nobody is marked who only looks dangerous.
- *Bounty hunters as they come* and *The dog warns you*: two switches for an amber arrow before the first attack.
- Range, size and how far the arrows are from the middle are sliders on this part's settings page.

</details>

#### Game HUD automatic

Hides the game's own HUD while the Status display is on, and its minimap with it: the game never draws that alone.

- **Switch on:** *MODS › Library › Better Life › Game HUD automatic* (on as soon as Better Life is on)
- **Keys:** none
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 38 checks passed, 0 failed. Untested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 0.5.0, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- *Bring them back in missions* (on): while a mission runs the game's own HUD and minimap are there, only they show the objective.
- *Profiles*: a choice of its own for on foot, in a fight, at the wheel and taking pictures. Off until you switch it on.
- Everything goes back when the part goes off.
- Everything about it is set on its own page.

</details>

#### Map markers

Symbols over hospitals, police, fuel stations and other places near you with their usual hours, your own places with notes, your dates and work, your parked car, and an arrow that leads you there.

- **Switch on:** *MODS › Library › Better Life › Map markers*
- **Keys:** no key yet: Mark this spot
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 109 checks passed, 0 failed. Hardly tested beyond that. The version in this release was extended since and has not run in the game yet.
- **Version:** 1.5.1, in VINCØ since 0.9.0
- **Ideas and data:** Own work. The idea comes from the example mods of ViceHook by Ethan Aldrich. The places are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0). The names of the game's map symbols were learned from leonida-live-map and VISE.

<details><summary>How it works</summary>

- *Mark this spot* on the panel drops a marker where you stand, *Mark my waypoint* where you set your waypoint. Up to 20.
- Give each one a *name*, a *colour* and a *note* that you read when you come there (in testing). *Lead me there* shows an arrow and the distance on the screen.
- Get out of your car and it gets a marker of its own; *Lead me to my car* takes you back.
- *Places in Leonida* finds the nearest hospital, police station, fuel station, bank, shop or sight of 46 kinds, says whether it is usually open (in testing), and leads you there.
- Places near you carry a *symbol* with name and distance: a cross for a hospital, a shield for the police. Switch each kind on or off, change its colour, or *show them on the map*.
- Your *dates* of the next game day and *work* near you have a sign too, when other parts make them (in testing).
- The name of the part of town shows when you get there (in testing). Homes, clinics and race tracks of other mods are listed here as well.

</details>

### For testers

#### Game probe

Reads the game's values into the log and has a row for each open question: a driving test, tries on your car and character, and a list of things to look at in the game.

- **Switch on:** *MODS › Library › Better Life › Game probe*
- **Needs:** *SETTINGS › Labs*, experimental spawning for some of the tries
- **Keys:** <kbd>Y</kbd> Answer yes · <kbd>N</kbd> Answer no
- **Connected:** 🟢 yes. It is a tool: its readings change nothing. Only its *Try* rows change something, your car, your character or the screen, and only when you press them.
- **State:** A tool for testers. Its test only runs the measurements; what they find is in the log. Not yet run in the game in this version.
- **Version:** 0.4.0, new in 1.0.0
- **Ideas and data:** Own work. The names it tries come from the GTA VI NativeDB (CC BY 4.0), the readings of rage.tools and the GTA 6 hash database.

<details><summary>How it works</summary>

- For testers. It asks the game for values and writes the answers to the log, and it has a row for each open question.
- The driving test says on the screen which of the game's counters fired; the Try rows change your car or character and read before and after.
- "Learn what people say" writes down which recorded lines people near you use, each once, with the situation.
- Nothing is read or changed until you press a row on its page. The log is what we need back.

</details>

## Writing your own

The built-in mods use the same Lua API that is open to you. [lua-api.md](lua-api.md) begins with your first mod in five minutes and describes every function. Three [examples](../examples/README.md) are there to be copied: [examples/hello](../examples/hello/README.md), the smallest one and a good start, [examples/parking](../examples/parking/README.md), which works with cars, and [examples/small-mission](../examples/small-mission/README.md), a job with a conversation. How the automatic tests work: [mod-tests.md](mod-tests.md).
