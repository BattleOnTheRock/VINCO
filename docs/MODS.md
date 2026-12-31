# The built-in mods

VINCØ brings **32 single Lua mods** and the bundle **Better Life with 59 parts**. Version 1.0.0 has 20 and 49 of them; each block says which are newer. This page has one block for each: what it does, how to switch it on, its keys, its state, and where ideas and data came from.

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

**The count:** 63 mods and parts are connected 🟢, 28 partly 🟡, none is only groundwork 🔴. The line *Connected* in each block says what is missing. The code was read for it; whether a mod has been tested stands in the line *State*.

The talk menu is part of the menu and no mod. It is 🟡 partly connected. What is still missing: without *Conversations* small talk is one of a few fixed lines without a voice; without it people also forget you when the game closes; who comes along does so on foot only.

**Please read this first**

- What a mod keeps for you (cars, homes, jobs, licences) belongs to your save: load an older one, and the mods are back at that point too (*SETTINGS › System › Mods follow your saves*; in testing).
- These mods are my own work, written for VINCØ. Where an idea, a finding or a list came from somebody else, the block says so in the line *Ideas and data*. No code of others is in them. Thanks to everybody named there: [CREDITS.md](../CREDITS.md); the licences of the lists and the open data: [NOTICE.md](../NOTICE.md).
- They have the same licence as the menu: free to use, not for sale. [In plain words](../LICENSE-EXPLAINED.md).
- All of them have been through their checks in the game; most of what they do has **still not been watched by a person**. They pass their automatic code tests: 26,352 checks passed, 0 failed, 232 can only be answered by the game.
- A check in the game presses a switch or sets a value and reads the result. It does not play the mod.
- **The line *State* has two kinds of numbers.** *Complete run* is the one of the finished 1.0.0 on 2026-12-24, with the parts that tried a mod in the street. *Its own test ran in the game* is newer, between 26 and 30 December 2026, with the test builds of 1.1. Rules that need no game are left out of some of these runs. What is dated earlier was seen with the test builds of December 2026.
- **New since 1.0.0:** 23 of the mods below are not in it, and nearly all the others grew. Every mod has been through its own test in the game since; most were changed again afterwards, and the line *State* says so.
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

**Single mods:** [Air service](#air-service) · [Arena](#arena) · [Big jobs](#big-jobs) · [Bounty](#bounty) · [Cases](#cases) · [Chaos](#chaos) · [City careers](#city-careers) · [City hack](#city-hack) · [City jobs](#city-jobs) · [Collector](#collector) · [Come back here](#come-back-here) · [Courier jobs](#courier-jobs) · [Crew](#crew) · [Doors](#doors) · [Film](#film) · [Firefights](#firefights) · [Harbour jobs](#harbour-jobs) · [Hits and falls](#hits-and-falls) · [Match day](#match-day) · [My boat](#my-boat) · [My plane](#my-plane) · [Outbreak](#outbreak) · [Partner](#partner) · [Pet dog](#pet-dog) · [Photo mode](#photo-mode) · [Police duty](#police-duty) · [Sandbox guns](#sandbox-guns) · [Speed records](#speed-records) · [Strange Leonida](#strange-leonida) · [Street race](#street-race) · [Taxi fares](#taxi-fares) · [Train driver](#train-driver)

**Better Life, your life:** [First week](#first-week) · [Two lives](#two-lives) · [Needs](#needs) · [Inventory](#inventory) · [Injuries](#injuries) · [Bleeding out](#bleeding-out) · [Home and sleep](#home-and-sleep) · [Neighbours](#neighbours) · [Economy & money balancer](#economy--money-balancer) · [Planner](#planner) · [Work](#work) · [Licence and wallet](#licence-and-wallet) · [Gun permits](#gun-permits) · [Phone apps](#phone-apps) · [Small businesses](#small-businesses) · [Backroom](#backroom) · [Friends](#friends) · [Rides](#rides) · [Night out](#night-out) · [Casino night](#casino-night) · [Your channel](#your-channel) · [Stamp book](#stamp-book) · [Outdoors](#outdoors) · [Camper van](#camper-van) · [Market apps](#market-apps) · [Shops and counters](#shops-and-counters) · [Hardcore](#hardcore) · [Body feedback](#body-feedback)

**Better Life, the city:** [City traffic](#city-traffic) · [Street life](#street-life) · [People answer](#people-answer) · [Conversations](#conversations) · [Police Supremacy](#police-supremacy) · [Crime scene](#crime-scene) · [Prison](#prison) · [Record and court](#record-and-court) · [Court office](#court-office) · [Traffic stop](#traffic-stop) · [Traffic rules](#traffic-rules) · [City rhythm](#city-rhythm) · [City news](#city-news) · [Storm season](#storm-season) · [Hospital](#hospital) · [City services](#city-services)

**Better Life, driving:** [Cruise control](#cruise-control) · [Car care](#car-care) · [Route arrows](#route-arrows) · [Car trade](#car-trade) · [Car dealers](#car-dealers) · [Speedometer and trip computer](#speedometer-and-trip-computer)

**Better Life, on the screen:** [Status display](#status-display) · [Status effects](#status-effects) · [Weather display](#weather-display) · [Wanted display](#wanted-display) · [Weapon display and crosshair](#weapon-display-and-crosshair) · [Enemy health bars](#enemy-health-bars) · [Threat arrows](#threat-arrows) · [Game HUD automatic](#game-hud-automatic) · [Map markers](#map-markers)

## Single mods

### Air service

Orders for a helicopter or a plane that you fly yourself, with a grade for every flight.

- **Switch on:** *MODS › Library › Air service*
- **Needs:** *SETTINGS › Labs*, experimental spawning for a machine from the company, the people you search for and guests
- **Keys:** none
- **Connected:** 🟢 yes.
- **State:** In testing. Passes its automatic code test. Its own test ran in the game on 2026-12-26: 131 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.5.1, new in 1.0.0
- **Ideas and data:** Own work. The airfields, landing pads, sights and hospitals are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- Take an order on the panel or on the board of *Work*: sights, freight between the airfields, urgent goods to a hospital roof (helicopter only), a search for somebody missing.
- Fly to the yellow marker; the line at the top shows the way and the time. For goods you land in the circle and stand still.
- *Five stars* for a calm flight, a soft landing near the middle and being on time.
- *Ranks* by orders flown: 8 for medium machines, 20 for night flights, 40 for big machines, 70 for tours over three airfields.
- No machine? At a landing pad or an airfield the company puts one there for a part of your pay.
- Your flight log with the hours in the air lies with your documents on the phone.
- In testing, off at first: guests who climb in for a sightseeing flight.
- It looks for a free place before it puts a vehicle down, and says so when there is none.

</details>

### Arena

Waves of opponents at a quiet place of your choice, with one of three helps between them.

- **Switch on:** *MODS › Library › Arena*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** none
- **Connected:** 🟢 yes. It gives you no weapon and no armour. The stake is real money of the game; what you win goes to *Economy & money balancer*.
- **State:** In testing. Passes its automatic code test. Its own test ran in the game on 2026-12-26: 102 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.4.1, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- Go to a field, a beach or an empty car park and press *Start here* on the mod's panel. Three come at a time, out of your sight.
- After each wave you pick a help: full health, a magazine that does not run empty, one opponent fewer, worse aim or a longer rest.
- *Kind of fight:* waves, *hold the place* (three minutes within 12 m, the clock stands while you are outside) or *against the clock* (as many as you can in three minutes). Medals in bronze, silver and gold.
- *Champions*, on at first: every fifth wave, or every eighth opponent of the other two, somebody who takes twice as much and aims better.
- *Stake*, none at first: $100, $500 or $1,000. Bronze gives it back, silver 1.6 times, gold 2.4 times. *Fists only* and *No helps* each add a quarter of it.
- Five *places of your own*, each with its best marks.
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
- **State:** In testing. Passes its automatic code test. Its own test ran in the game on 2026-12-27: 81 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.6.2, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- Choose one on the page and look at the place: a lonely road on your map.
- *Prepare:* a getaway car, the tool, photos (*Photo mode*) or half a minute of watching. Each one makes it easier.
- Press *Plan the strike* there: quietly by night, fast at gunpoint, or loudly. How many stars that brings is said before you choose.
- Bring your *Crew*: a talker keeps the guards busy, a driver wins time, and each of them gets a share.
- Get away and lose the police. You may leave with less.
- The loot goes through *Backroom*. Without it a buyer pays you.
- *Call it off* costs nothing.
- It looks for a free place before it puts a vehicle down, and says so when there is none.

</details>

### Bounty

Get away from the police and take the price on your head, or leave it there and watch it grow. A bail office gives you people to look for.

- **Switch on:** *MODS › Library › Bounty*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the people of the bail office and for the hunters
- **Keys:** none
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 56 checks passed, 0 failed. Its own test ran in the game on 2026-12-27: 193 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.7.1, in VINCØ since 0.9.0
- **Ideas and data:** Own work. The first rules, a price for each star that is paid when you get away, come from the "Bounties" example of Kerosene.

<details><summary>How it works</summary>

- Get wanted, stay ahead of the police for at least 20 seconds, then lose them. The price is shown at the top.
- You are paid for the *most stars* you had and for *every minute*. Changing cars on the way and escaping again within ten minutes bring more. Dying or an arrest ends the run.
- *Let it stand*: the price grows each game day, for three days at most. There is a poster of you in the Browser of the phone, and *bounty hunters* may come: give them their share, run or fight.
- In other clothes and without the car of the poster nobody finds you.
- *Bail office*: three people to look for each game day. Go to the marker, ask passers-by, and stop them. Alive pays in full, dead much less.
- In testing, off at first: *a price on you*. Hurt somebody before witnesses, or have three stars and more, and somebody pays for you. Jason and Lucia each have their own price. Two people come once a day, days later too, until you pay it off or its time is up. The violent matters come from *Police Supremacy*; without it only the chases count.
- With *City services* a patrol car fetches whoever gave up. With *Cases* there is sometimes more behind it.
- *Awards* for an escape without a shot and for one on foot. The amounts and your records are on the mod's panel.
- While one of its fights runs, *Gun permits* lets every gun pass.

</details>

### Cases

Small crime stories to solve, written in plain text files, so that players can write their own.

- **Switch on:** *MODS › Library › Cases*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** no key yet: The case file
- **Connected:** 🟢 yes. What people say is text, without a voice.
- **State:** In testing. Passes its automatic code test. Its own test ran in the game on 2026-12-27: 388 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.6.3, new in 1.0.0
- **Ideas and data:** Own work, the stories too. The places are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- Every two game days somebody gets in touch. Say yes, not now, or start a case on the mod's page.
- You talk, look round, wait, take photos and *follow people at 15 to 40 metres*. Too close or too far leads to another way, not to the end.
- *What you know* stands in the notebook and on the phone, with its source: from whom, where, how sure. Lay *two facts beside each other*: they fit, or one of them is a lie. That brings new questions.
- *The case file* is the notebook as one window: the case, what you know, who is suspected and why, and the list of stories. Open it on the mod's page or with a key of your own.
- Ten cases with 52 different ends. The decision at the end stays: money, your name in the street, the news. Days later *somebody of an old case* may turn up.
- A case can be put aside at any time and goes on from the same step, after a load as well.
- With *Pet dog* you can let the dog look: it goes ahead to the right place. With *Map markers* there are more places to choose from.
- *Write your own*: `howto.txt` in the mod's folder explains all kinds of steps, *Check the stories* names every fault with its line. A story can run nothing on your computer.
- Stories can also hold places *you have to find yourself*, with up to three hints, certain hours and marks other stories see: `howto.txt`.
- Two cases have *suspects* with a reason, a chance and a story. Name somebody only with a fact that proves it. The wrong name costs you something, but the case goes on.
- Look at a place *piece by piece*, read through a phone, watch a door, ask the neighbours at the right hour, follow somebody who looks round.
- In testing: a *crime scene that stays unsolved* (with *Crime scene*) becomes a case. The place and the traces are the real ones, who it was is made up. If it was you, you can let it go cold or give yourself up.

</details>

### Chaos

Tornado, black hole, meteor shower and earthquake, for as long as you set and only when you start them.

- **Switch on:** *MODS › Library › Chaos*
- **Keys:** no key yet: Start / stop it
- **Connected:** 🟡 partly. What is still missing: the look: tornado, black hole and meteors are simple shapes drawn by the menu, without the game's effects or sound.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 60 checks passed, 0 failed. Its own test ran in the game on 2026-12-28: 95 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.5.2, new in 1.0.0
- **Ideas and data:** Own work. The idea comes from the chaos mods of GTA V.

<details><summary>How it works</summary>

- Choose one on the mod's panel, set power, reach and time, and press *Start it*. It ends by itself.
- *Storm evening*: three to five of them with pauses, each announced, with points for every minute you get through and a best mark. Each evening has a number, and the same number brings the same evening again.
- *What it moves*: only the look, cars only, or cars and people.
- You and your car are left alone unless you switch *My car and I are not safe* on.
- Afterwards the hurt are reported to *City jobs* and *Hospital*, and *City news* has it.
- *Stop* ends it at once. So does dying, or a mission that begins. Autosave can keep what happened to your cars.
- While one of its fights runs, *Gun permits* lets every gun pass.

</details>

### City careers

Five careers to live on: postal worker, process server, security guard, refuse collector and lorry driver. With an evening school.

- **Switch on:** *MODS › Library › City careers*
- **Needs:** nothing. *SETTINGS › Labs*, experimental spawning for the vehicle of your firm and the people at the doors; without it you take your own car and hear voices
- **Keys:** none
- **Connected:** 🟢 yes. With *Work* the careers stand on its board, you can be employed, and guards and lorry drivers need a course first. With *Licence and wallet* a lorry needs its licence. With *City rhythm* helping is done there.
- **State:** In testing. Passes its automatic code test, a whole shift of each career included. Its own test ran in the game on 2026-12-27: 205 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.3.0, new after 1.0.0
- **Ideas and data:** Own work. The post offices, depots, schools and places to help are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- Pick a career on the mod's page or on the *Job board* of your phone. A shift takes about twenty minutes: report for work, go from stop to stop, bring everything back.
- *Things come up* on the way, at least three in a shift out of six for each career. Listen, then answer. How well you did is three tenths of your pay.
- *One decision* in each shift nobody sees: an envelope with money, a crate that is to vanish, barrels in the bin. Your boss may hear of it, and says so at the next shift. Some of it costs money or a warning, some of it brings thanks.
- *Process server:* read what the sheet says about the person, ask, and only then hand the paper over. Not everybody gives the right name.
- *Five ranks* in each career: harder things, long tours, one mistake that is overlooked, and somebody you train who carries half.
- No career pays more than a sixth above the others.
- A mission, a death or a load only interrupts a shift. You go on where you were, until the end of the next day, or have it settled.
- Some firms look at your record before they take you, and say why when they do not.
- *Evening school* from six to ten: book-keeping, law, engines and dealing with people, three lessons each, one an evening. Each finished subject is worth three percent more pay in every career.
- *Helping* at a food bank or on the beach brings no money. After three times somebody speaks up for you, also before a judge and for a pardon.
- Your boss remembers the last shift and speaks to you about it at the next one. Give your word, and you are asked about it in the evening. Drunk you are sent home. Without a licence the shift ends, and you are paid as far as you got. *New, tested outside the game only.*

</details>

### City hack

Your phone against the city: stall cars, upset cash machines.

- **Switch on:** *MODS › Library › City hack*
- **Needs:** nothing
- **Keys:** no key yet: Look for a signal
- **Connected:** 🟢 yes. *Police Supremacy* writes it down when you are traced.
- **State:** Passes its automatic test outside the game. Its own test ran in the game on 2026-12-27: 88 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.2.1, new after 1.0.0
- **Ideas and data:** Own work. The places of the cash machines come from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- Stand before a car or a cash machine and look for a signal. Then remember the digits and pick the right row.
- *Stall the engine*: it is off for some seconds. *Car alarms* have a switch and are off: in the game none was heard or seen yet.
- A *cash machine* drops a few notes, each one once in two days. The game's own machine goes on working.
- Each hack takes battery and leaves a *trace*. From 60 % on it may lead the police to you. It fades with the hours.
- Five ranks: longer and further, police cars from the third on, every car around you from the fourth on.
- Cars of a mission, trains, boats and whatever is in the air are never touched.

</details>

### City jobs

Work for the city as firefighter, paramedic, bus driver or in the breakdown service.

- **Switch on:** *MODS › Library › City jobs*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** no key yet: Start work / end of shift
- **Connected:** 🟢 yes. Incidents of *City services* reach you as calls.
- **State:** In testing. Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 102 checks passed, 0 failed. Its own test ran in the game on 2026-12-30: 768 checks passed, 0 failed. Hardly played by hand yet.
- **Version:** 0.10.1, new in 1.0.0
- **Ideas and data:** Own work. The idea is that of the service jobs in earlier GTA games. The hospitals and the bus stops are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- Choose the job on the mod's panel and press *Start work*. A shift is four hours of the game and ends with a sheet: calls, how they went, pay.
- **Fire service** (in testing): a fire has several places that grow, jump with the wind and come back from embers. Walk round it, give the first order, then fight it with extinguisher, hose or foam. One colleague helps, two from rank 3 on. Between the fires: somebody trapped, a smell of gas, false alarms, the alarm of a shop, trees on the road after a storm. Afterwards you look for what lit it; a series of fires can be solved. Each call has a grade with its reason on the sheet.
- *Patient* (in testing): thirteen kinds of cases. Look, ask, measure and treat out of your bag while the patient's state goes on. What the caller says is not always right, and the wrong thing does harm. Then decide: home, hospital, calmly or with the siren, or another ambulance. The doctor asks what you gave, and a day later you hear what became of them.
- *Bus:* fifteen lines along 123 real stops, with a timetable. Too late and too early both count as mistakes. Where no line is near, the stops are anywhere on the road.
- *Breakdown:* find one of three causes and repair the car, or have it towed for less money.
- The right vehicle pays more: *VEHICLE › Garage › Police and service version*.
- *Ranks* by calls done: 6 for the night rate, 15 for big call-outs, 30 to be asked before each call, 50 for the control room, where you send the crews of *City services*.
- With *Work* the jobs stand on its board. Community service from *Record and court* is served here: calls without pay.
- In testing, off at first: the siren switched on for you, and kneeling beside the patient.
- It looks for a free place before it puts a vehicle down, and says so when there is none.
- In testing: with a crime in your register there is no fire, ambulance or bus work, and the page says until when. The breakdown service takes everybody.
- *The fire station* (in testing): a firefighter can begin and end the shift at one of 17 stations. Signed off there, it brings a tenth on top, $400 at most. When the hours are over you have ten minutes to bring the sheet back.
- Every job at the wheel asks for a licence. A police stop rests the deadline, an arrest ends the shift. Riders on the bus speak up after a heavy hit. A storm brings more patients and breakdowns. *New, tested outside the game only.*
- *Not everybody is easy* (in testing): somebody refuses, somebody is angry, a relative stands in the way, and one lonely person rings again and again.
- *Unsafe places and several hurt* (in testing): wait at the corner until it is safe, sort before you treat, and take calls from incidents of *City services*.
- A hospital fills the bag: after a hand-over by itself, else stop near one and press the key. Cases with alcohol and drugs can be switched off.

</details>

### Collector

Which cards, treasures, things to read, films and valuables you have, and which are missing, straight from the game.

- **Switch on:** *MODS › Library › Collector*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the collector in person
- **Keys:** none
- **Connected:** 🟡 partly. What is still missing: the mod brings no places where things lie, only the names, the spots of your own finds, and what lists of friends tell it.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 60 checks passed, 0 failed. What there is to find comes live out of the game since this version, in the language you play in and without a list of ours; nobody has compared its counts with the bag by hand yet. Its own test ran in the game on 2026-12-27: 214 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.8.0, new in 1.0.0
- **Ideas and data:** Own work. What there is, and its names, come out of the running game, in the language you play in. The idea of asking the game comes from Leonida Map Tracker. The pawn shops are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- Counts what is in your bag, and remembers what you *once had*: that stays ticked, sold or not.
- *What is missing* lists the names, and *Give me something to look for* picks one as your goal.
- A full group gives a title, and once some money when a new find completes it.
- Each find is noted with place, day and hour. Show them on the map, or write them into a text file.
- *The collector in person*, off at first: once a game day somebody at a pawn shop wants one of your things. Sell, haggle or swap, and look closely before you swap.
- The mod brings no list of places. *Places from friends* (in testing): put a friend's `my-finds.txt` into the folder of the mod as `finds-1.txt`, up to `finds-5.txt`. It leads you to the nearest thing you miss, or plays *hot and cold* without an arrow. It works between languages.
- *Exhibition* (in testing): show your full groups at the museum for three days. Visitors pay, at most $300 a day for you, and nothing leaves your bag.
- *Treasure maps*: three riddles, one after the other, and something in the ground at the last place. Give it back, take it to the museum or sell it. Five maps, each once.

</details>

### Come back here

After a load the menu itself takes you to where you saved, at once and without a key. This mod adds what else you had, says what happened so far, and asks first if you want it to.

- **Switch on:** *MODS › Library › Come back here*
- **Needs:** *SETTINGS › Labs*, experimental spawning for bringing your vehicle back
- **Keys:** <kbd>Num *</kbd> Yes, take me back
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 77 checks passed, 1 failed. Failed: the message that names the key when no question is possible after a load. It came as a hint, and the check looked for a notice only; it is mended. Its own test ran in the game on 2026-12-27: 138 checks passed, 0 failed. Hardly played by hand yet.
- **Version:** 0.6.1, new in 1.0.0
- **Ideas and data:** Own work. The idea comes from gta6-load-where-saved.

<details><summary>How it works</summary>

- *Where you start*, on the mod's panel and in *SETTINGS › System › Where you start after loading*, has three choices:
  - *Where you saved, at once* (normal): the menu keeps your place, direction, view, weapon and car in the moment the game saves, and puts you back there after the load, behind the loading page. This works without the mod, too.
  - *Where the game puts you*: nothing is changed.
  - *Ask me*: the mod asks. Press <kbd>Num *</kbd> in time and you are back; do nothing and nothing changes.
- A save from before this version has no place yet. Then the mod asks, with the place it noted itself.
- While you play it notes the place, your car, the gun in your hand, the time, the weather and your waypoint; each has its own switch.
- *What happened so far*: a card with place, money, who was with you, what was open and the next date of your *Planner*.
- *Home*, *a place of your own* and *the last ten places* are on the mod's panel.
- How long it waits and *Without asking* are there, too.
- It never notes a place while the police are after you or a mission runs, and never acts after dying or a character switch.
- It looks for a free place before it puts a vehicle down, and says so when there is none.

</details>

### Courier jobs

Bring goods and parcels to people before the time runs out, alone, on a tour or with a firm of your own.

- **Switch on:** *MODS › Library › Courier jobs*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** no key yet: Let the office choose, Drive a tour
- **Connected:** 🟢 yes. The box in your hands has a switch of its own, off at first and not seen in the game yet.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 104 checks passed, 0 failed. Its own test ran in the game on 2026-12-27: 336 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.9.1, in VINCØ since 0.9.0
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
- In testing, off at first: *The box is really there*. Pick it up at the shop, carry it to the car, take it out again, ring the bell and hand it over. A pallet is loaded as before.
- A police stop rests your deadline. When your car is searched, hot goods are found and gone, and their owner writes to you. Without a licence you ride a bicycle or walk. In a storm you get more time and more pay. *New, tested outside the game only.*

</details>

### Crew

Your own group of up to four people who keep their names, looks, guns and a trade each. They work for you.

- **Switch on:** *MODS › Library › Crew*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** <kbd>Num /</kbd> Call the crew / send them home · no key yet: Wait here / come along, The driver picks me up, The driver takes me to my waypoint, Talk the police down
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 104 checks passed, 0 failed. Its own test ran in the game on 2026-12-27: 260 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.8.2, new in 1.0.0
- **Ideas and data:** Own work. The idea comes from bodyguard mods for GTA V.

<details><summary>How it works</summary>

- Aim at someone in the street, then press *Aimed person joins* on the mod's panel. <kbd>Num /</kbd> brings everyone, and sends them home.
- *Trades:* the driver brings a car and takes you to your waypoint, the medic stops a bleeding, the talker takes a star away once a game day, the shooter hits more often.
- *Wages* for each game day with you, asked for with yes or no, or as a bill with *Economy & money balancer*. Whoever is not paid, left standing or shot likes you less, and goes in the end.
- *Right click* on one of them: a bonus, wages, how they feel. From 60 of 100 they have a request, and learn a second trade for it.
- *Quiet* never shoots, *Defend* shoots back, *Attack* also goes for the person you aim at, *Do not kill* uses fists until the other one gives up.
- Whoever falls is missing for a game day. They ride with you, and with *Own car* the rest follow in a second one.
- They can race against you (*Street race*) and join *Big jobs*.
- It looks for a free place before it puts a vehicle down, and says so when there is none.
- They have something to say about a heavy bump. *New, tested outside the game only.*

</details>

### Doors

Every real door gets a key: lock it or unlock it when you stand before it.

- **Switch on:** *MODS › Library › Doors*
- **Needs:** nothing
- **Keys:** the key at the door. No key yet: Lock or unlock the next door
- **Connected:** 🟢 yes. *Home and sleep* leaves a door shut that you locked yourself.
- **State:** Passes its automatic test outside the game. Its own test ran in the game on 2026-12-27: 57 checks passed, 0 failed. Hardly played by hand yet.
- **Version:** 0.3.0, new after 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- Stand before a door: the key locks or unlocks it. Both wings of a double door go together.
- *Unlock all doors around you* and *Lock all doors around you* reach every real door within 30 m.
- A door that stands open is locked as soon as it has fallen shut.
- It also asks doors that the game never opens by itself. Whether they obey is not known yet; behind some of them is nothing. A door that does not obey says so and is left alone.
- In testing, off at first: *Places the story keeps shut, too*. The game keeps a list of shops, flats and halls that are closed until the story opens them. With the door, the place behind it opens as well, one at a time, and it is shut again behind you.
- 60 m behind you each door gets back the lock it had. You can switch that off.
- In a mission nothing is changed. Painted doors stay as they are.

</details>

### Film

Smooth camera rides for your own clips. Your recording program (OBS, Windows, NVIDIA) does the recording.

- **Switch on:** *MODS › Library › Film*
- **Needs:** nothing
- **Keys:** No key yet: Film on / off. While you set points the keys on the left of the screen are the mod's, on keyboard and controller
- **Connected:** 🟡 partly. It holds the clock and the weather of the menu during a take. *Photo mode* and *Freecam* have to be off.
- **State:** Passes its automatic test outside the game. Its own test ran in the game on 2026-12-28: 31 checks passed, 0 failed. Hardly played by hand yet.
- **Version:** 0.1.0, new after 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- *Set the points* on the panel, close the menu: the camera is yours and you stand still. <kbd>W</kbd> <kbd>A</kbd> <kbd>S</kbd> <kbd>D</kbd> and the mouse, <kbd>Space</kbd> and <kbd>Q</kbd> up and down, <kbd>Shift</kbd> fast, <kbd>Alt</kbd> slow.
- <kbd>E</kbd> sets a point, 2 to 20 of them, up to 150 m from you. A line shows the way between them.
- <kbd>Left</kbd> and <kbd>Right</kbd> choose a point, <kbd>Up</kbd> and <kbd>Down</kbd> change its value, <kbd>Tab</kbd> goes to the next one: time, lens, pace of the world, length of the whole ride (1 to 60 seconds).
- <kbd>P</kbd> is a preview from the chosen point. <kbd>R</kbd> records: a countdown, a black moment, the ride, a black moment. <kbd>R</kbd> again is the next take, the same way.
- *What the film shows* (new, not seen in the game yet): *Nothing but the picture*, as it comes. *The displays of the mods*: widgets, arrows and bars stay, notes and the game's own display are away. *Everything*: notes, questions, guides, your phone and the game's display too. The points, the line, the countdown and the keys of *Film* are never in it. *Clean recording mode* has to be off for the last two. The mirror in the car and *Reversing camera* rest while another camera is on.
- What VINCØ draws lies in a window of its own over the game. A recording program films it only when it records the **screen**; one that takes just the game or its window records without it.
- *Tell a recorder*: writes `take.txt` into the folder of the mod when a take is ready, on and off, for a program that can wait for a file. Off unless you switch it on.
- On the panel: gentle start and end, one speed all the way, black bars, a camera held by hand, clock and weather standing still, a ready circle round you or a standing vehicle.
- *Your rides* keeps 30 of them. Each can be written into a small text file and read from one. In it are the name, numbers and the place, nothing about you.
- <kbd>Escape</kbd> ends it, always. So do damage, the police, a mission, your phone, a load and the menu, and everything goes back as it was.
- Whether your recording program films the black bars is not known yet: try it first. The camera goes through walls.

</details>

### Firefights

How a gun fight plays, as three profiles, with opponents who can lose their nerve.

- **Switch on:** *MODS › Library › Firefights*
- **Keys:** none
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 80 checks passed, 0 failed. Its own test ran in the game on 2026-12-27: 284 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.6.1, new in 1.0.0
- **Ideas and data:** Own work. What the game's functions are called comes from the GTA VI NativeDB (CC BY 4.0) and the readings of rage.tools.

<details><summary>How it works</summary>

- Three profiles for how a gun fight plays: Film (they miss a lot, you last), Street (even), Serious (a few hits end it).
- It sets how well they aim, how fast they fire, how much they take and what their weapons do to you, for the people in a fight with you.
- Opponents have *nerves*: the wounded may run, the last one may *give up*, one may *call for help*: stop the call within five seconds. Gangs, guards and passers-by differ. The police never give up.
- After the fight walk up to whoever gave up or is wounded: *bandage* them, *ask them out* or let them go. People remember it, also when you leave somebody lying there.
- Each piece can be set on its own on the part's page; Off puts the game's values back.
- In testing: each opponent has a *nerve* of their own. It depends on who they are and what they carry, never on looks. Hits, a friend who falls, being alone or your gun on them wear it down: they fall back, hide, run or give up.
- In testing: several *work together*: a shout for help, one goes round you, one helps a wounded friend, one runs to a parked car.
- In testing: the *wounded* limp, aim badly, sit down against a wall, call out or beg.
- In testing: *the street reacts*: some duck, run to a door, film or call the police, cars drive away, and for half a minute it is quieter.
- In testing: who gave up can *wait for the police* (with *City services*), the wounded can get an *ambulance* (with *Hospital*). Shooting somebody who gave up is murder when somebody sees it.

</details>

### Hits and falls

People around you react to where they are hit and from which side: they flinch, hold the wound, trip, go down and get up again.

- **Switch on:** *MODS › Library › Hits and falls*
- **Needs:** nothing
- **Keys:** none
- **Connected:** 🟢 yes. It leaves alone whom another mod is busy with.
- **State:** Passes its automatic test outside the game. Its own test ran in the game on 2026-12-27: 153 checks passed, 0 failed. Hardly played by hand yet.
- **Version:** 0.1.0, new after 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- A light hit makes them flinch or hold the wound. A bad one in the leg takes the leg away, one in the belly bends them over, and whoever is hit in the leg while running trips. Several hits in a row make the knees give way.
- On the ground they hold the place and crawl a little, then the game stands them up again. They are slow for a while. Falls from a height, cars, explosions, fire and the stun gun have their own ways.
- *How strongly*, *How often* and *How long* can be set, and every reaction has its own switch.
- You, Jason and Lucia, people of the story and your bodyguards are left alone. In a mission nothing happens. Nobody gets more health than the game gives them.
- In testing: which movement belongs to which hit is a first choice.

</details>

### Match day

An invented football league at the four stadiums of the map, with a club of your own.

- **Switch on:** *MODS › Library › Match day*
- **Needs:** *SETTINGS › Labs*, experimental spawning for two supporters at the gate
- **Keys:** none
- **Connected:** 🟡 partly. The match is a page and a line at the top: no players run on the pitch.
- **State:** In testing. Passes its automatic code test. Its own test ran in the game on 2026-12-26: 72 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.3.0, new after 1.0.0
- **Ideas and data:** Own work, clubs and results too. The places are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- Six clubs, ten rounds a season, Wednesday 19:00 and Saturday 15:00. A load changes no result.
- Buy a ticket in front of the stadium. The match runs with the clock of the game, about four real minutes.
- The stand has a neighbour, and things happen beside you. At half time there is a bet among friends, $50 at most, at fair odds.
- Three matches make you a member. After the season the members vote, and the next season is different for it.
- People in the street talk about your club, also when you have changed it.
- With *City rhythm* the streets around the stadium are full. Table and results stand in the *Browser* of the phone.
- After the whistle people around the stadium cheer or cross their arms, and the city talks about the result. In a storm the gates stay shut and your ticket is paid back. *New, tested outside the game only.*

</details>

### Outbreak

The undead in the city you know: one short night, or a campaign with a shelter, survivors and supplies.

- **Switch on:** *MODS › Library › Outbreak*
- **Needs:** nothing. Save by hand before you begin
- **Keys:** none. *Start tonight* and *Stop* are on the mod's page; people, boxes and doors show the key to press when you stand there.
- **Connected:** 🟡 partly. Several mods of Better Life hold still while it runs, and it thins out the traffic and the people of the menu for that time.
- **State:** Passes its automatic test outside the game. Its own test ran in the game on 2026-12-27: 82 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.5.0, new after 1.0.0
- **Ideas and data:** Own work. The names of the guns come from gta6-hash-database (MIT, [NOTICE.md](../NOTICE.md)).

<details><summary>How it works</summary>

- *Save by hand first.* Outside and on foot, press *Start tonight* for one night, or *Begin a new campaign* for day after day.
- One of them is slow and no problem. Your *noise* brings the others: shots, running, engines. Whoever they catch gets up as one of them, unless you help in time. Medicine lowers your own infection.
- In the campaign you search rooms and cars by day, make a *shelter* and sleep there from 19:00 on. Survivors call on the *radio*, and two of them go along. Whoever dies outside is dead for good.
- Below 15 % of your health you are overwhelmed. What that costs depends on the difficulty.
- *Stop* ends it at any time and gives you your clock, weather, streets, health and ammunition back. The campaign waits in its place.

</details>

### Harbour jobs

Work on the water: goods, boats, people, fish.

- **Switch on:** *MODS › Library › Harbour jobs*
- **Needs:** *SETTINGS › Labs*, experimental spawning for boats and people
- **Keys:** none
- **Connected:** 🟢 yes. What you catch is a message and pay, no fish to be seen. *Map markers* leads you to the harbour that pays the most.
- **State:** In testing. Passes its automatic code test. Its own test ran in the game on 2026-12-27: 145 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.5.2, new in 1.0.0
- **Ideas and data:** Own work. The marinas, boat ramps and coast guard stations are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- *Goods by boat* from jetty to jetty; stop at each until it is loaded or unloaded. At night, from rank 3, it pays more, but keep away from the coast guard.
- *Bring a boat over:* one lies in the water at a marina and has to go to another. You need no boat of your own.
- *Somebody in the water*, from rank 2: come close, slow down, pull them out, bring them ashore.
- *Fishing trip:* three quiet spots far from the jetties; the further out, the bigger the catch.
- *The catch* is ten kinds of fish, by the hour and by how far out you are. It goes on ice, loses freshness after three hours of the game, and each harbour pays its own price each day. The *Fishing book* keeps your best ones. *Sell the catch yourself* is on at first; off, it is paid with the trip.
- *Engine trouble*, from rank 2: a boat out there does not start. Come alongside, listen to the engine and choose what it needs.
- Knocks, a late arrival and too much speed at the jetty cost stars, and stars are money.
- *Ranks* by jobs done: 8 for rescues and repairs, 20 for night deliveries, 40 for large boats, 70 for tours over three jetties.
- In testing, off at first: guests on your fishing trips.

</details>

### My boat

A boat of your own that lies where you left it, with a berth and repairs.

- **Switch on:** *MODS › Library › My boat*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** no key yet: Drop or weigh the anchor
- **Connected:** 🟢 yes. What it costs is in *Economy & money balancer*, and *Map markers* leads you to a marina. A dock of your own comes from *Home and sleep*; without it there are the marinas.
- **State:** Passes its automatic test outside the game. Its own test ran in the game on 2026-12-27: 152 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.3.3, new after 1.0.0
- **Ideas and data:** Own work. The marinas come from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- Seven boats, bought at a marina. Jason and Lucia each have their own.
- It stays where you leave it: no garage, no calling, and no mark on the map unless you want one.
- The anchor drops by itself when you get out.
- A *berth* is rented by the week. In it nothing happens to the boat. Anywhere else there are knocks now and then. At a dock of your own the boat lies safe and free of charge.
- Repairs at any marina, by how bad it is. A boat that sank can be raised.

</details>

### My plane

Planes and helicopters of your own on a rented stand, with a pass for the airfield.

- **Switch on:** *MODS › Library › My plane*
- **Needs:** *SETTINGS › Labs*, experimental spawning, for people and vehicles; the game's phone for its app *Hangar* (the mod's own page does the same without it)
- **Keys:** none
- **Connected:** 🟢 yes. The pilot licence comes from *Licence and wallet*, else from *Economy & money balancer*, else from a short examination of its own. On property of yours from *Home and sleep* a plane stands free of charge.
- **State:** Passes its automatic test outside the game. Its own test ran in the game on 2026-12-26: 188 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.3.3, new after 1.0.0
- **Ideas and data:** Own work. Airfields and helipads: *Open GTA 6 Map* and *GTA VI Landmarks Data*, CC BY 4.0.

<details><summary>How it works</summary>

- Ten planes and five helicopters, $68,000 to $890,000. Jason and Lucia each have their own, up to four.
- You buy with a *pilot licence*. The app says what is missing and leads to the test. For lessons and the flight test an airfield brings out a *school plane*.
- A new plane waits on a stand at the airfield you choose: ten airfields, and a strip on the water for those that float. Helicopters may also rent one of eight helipads, once you have flown there.
- It stays *where you leave it*, over saves and restarts. No garage, no calling, no mark on the map unless you want one.
- The *stand rent* is booked every day, by size and airfield. Not paid: a letter, and after three days a chain. Pay, and it is free at once. It is never lost.
- In the open it gets marks now and then. After three days you are warned, after a week it is towed to the nearest airfield, at your cost. Both can be switched off.
- *The pass*: while a plane of yours stands on a paid stand, you may be on that airfield. Show the pass at the gate first, to the guard or at the intercom; flying in, the tower knows your plane. It holds until you leave.
- The pass covers *no crime*. A shot, a fight, a weapon pointed at somebody, somebody run over or a stolen vehicle ends it, brings stars, and the gate stays shut for two hours of the game.
- Not known yet: whether the pass really keeps the guards of the game quiet. If stars come all the same, the mod says so and leaves it there.
- Repairs at any airfield, insurance by the day, rebuilding after a wreck, selling. Fuel is not counted, the game has none.
- In a mission nothing is made, moved or let go.

</details>

### Partner

Somebody to live with: they stay with you, fight for you, drive you, and have a mood of their own.

- **Switch on:** *MODS › Library › Partner*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** <kbd>Num 0</kbd> Call / dismiss partner · <kbd>Num 1</kbd> Follow me · <kbd>Num 2</kbd> Wait here · <kbd>Num 3</kbd> Attack my target · <kbd>Num 4</kbd> Hold my target at gunpoint · <kbd>Num 6</kbd> Emergency call on my target · <kbd>Num 8</kbd> Save this vehicle's spot · no key yet: Talk, Drive me to my waypoint
- **Connected:** 🟢 yes. The person you call the police on is fetched by a patrol car of *City services*. Without it two officers appear on foot and lead them away.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 136 checks passed, 0 failed. The patrol car for the person you called the police on did not get through in that run, see [City services](#city-services). Its own test ran in the game on 2026-12-27: 258 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.10.2, in VINCØ since 0.9.0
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
- It looks for a free place before it puts a vehicle down, and says so when there is none.
- When you must not drive, whoever is with you offers to take the wheel, to your waypoint or home. *New, tested outside the game only.*

</details>

### Pet dog

Your own dog: it follows you, rides along, fetches, learns tricks and defends you.

- **Switch on:** *MODS › Library › Pet dog*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** <kbd>Num 5</kbd> Stay / follow again · no key yet: Call my dog, Fetch, Get my target, Search, The trick it knows best, Throw the ball
- **Connected:** 🟡 partly. What is still missing: with *Fetch* the dog runs ahead and back but carries nothing you can see; what it finds is a message.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 95 checks passed, 0 failed. Its own test ran in the game on 2026-12-27: 218 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.8.1, in VINCØ since 0.9.0
- **Ideas and data:** Own work. The idea comes from the dog mods for GTA V: Pets V, DogDog and MyDog.

<details><summary>How it works</summary>

- Open *MODS › Library › Pet dog* and press *Call my dog*. Eight breeds to choose from. <kbd>Num 5</kbd>: your dog stays, and follows again.
- *Tricks:* practise with a treat. A trick works in 20 of 100 at first and in 95 after 20 tries. What it has learned stays. Postures your game does not have leave the list by themselves.
- *Hunger, thirst and exercise* run down only while it is with you and never harm it. Below 25 % it does not always listen.
- *Search:* it takes up a trail to a wallet, a sealed packet or a missing person.
- It goes for whoever attacks you, and growls at strangers with a weapon. Aim at someone and press *Get my target*.
- Badly hurt it stays at home for a game day; the Animal Hospital makes it well at once, for money.
- A *cat* can live at your home (*Home and sleep*). Stroking it calms you.
- In testing: *Throw the ball*. It brings the ball back and drops it before you; the key beside it throws again.
- In testing, off at first: *Has its own ways*. It runs to the car, sits or sniffs while you stand around, rolls itself dry after the rain, fears shots until it trusts you, and sleeps when you are at home at night.
- Somebody in the street may ask whether they can pet it (with *People answer*). Say yes: it sits down and they kneel before it. *New, tested outside the game only.*

</details>

### Photo mode

Freezes the world and gives you a free camera for a good picture. And it pays.

- **Switch on:** *MODS › Library › Photo mode*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the famous one and their bodyguard
- **Keys:** <kbd>Home</kbd> Photo mode on / off · <kbd>Page Down</kbd> Next screen filter · no key yet: Shutter, Self-timer
- **Connected:** 🟢 yes. A mod cannot save a picture: the album is a list, the picture itself you take with your own screenshot key.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 31 checks passed, 0 failed. Seen working in the game on 2026-12-21. Its own test ran in the game on 2026-12-27: 121 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.6.1, first in 0.10.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- Press <kbd>Home</kbd>: the world stops and the camera is yours, fly with the freecam keys. <kbd>Page Down</kbd> changes the screen filter. <kbd>Home</kbd> again and everything is back as it was.
- The *self-timer* on the mod's panel lets the world run on for a few seconds first: time for a jump.
- Give *Shutter* a key: it works with and without photo mode and tells you what is in the picture, with a mark from 1 to 5.
- The mark counts how large the subject is, whether it is in the middle and whether something hides it.
- *Orders:* three each game day from a magazine, an estate agent, a racing team, an animal park or a gossip paper, paid by the mark.
- *The famous one* has a bodyguard. Take the picture and get 50 m away, or pay them.
- The *album* keeps the last thirty as a list.
- *Before and after*: the same picture once more, later, on another day or in the rain. Both stand side by side in the album.

</details>

### Police duty

Be the police: the radio sends you after suspects, to quarrels, to missing people and to traffic stops, in shifts and with ranks that open new tasks.

- **Switch on:** *MODS › Library › Police duty*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** no key yet, choose your own on the mod's page: The duty desk, Call me now, Send backup, Spike strip ahead, Half a roadblock ahead, Stun gun: take or put away, Stop the car ahead, Check vehicle, Speed radar: hold or clear, Siren on my car. Each of them is a row on the page as well.
- **Connected:** 🟡 partly. What is still missing: backup is two officers on foot who appear near the suspect, and the one by patrol car is off at first and not seen in the game yet; the radio is text only.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 94 checks passed, 0 failed. The patrol car for the suspect did not get through in that run, see [City services](#city-services). Its own test ran in the game on 2026-12-30: 567 checks passed, 1 failed. The one that failed: the handcuffs on you were not seen within ten seconds. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.14.7, in VINCØ since 0.9.0
- **Ideas and data:** Own work. The police stations are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- Switch *On duty* on in the mod's panel, or press *Call me now*. The suspect is marked red on your map.
- *Aim* at the suspect within 25 m or catch them on foot. When their hands are up, *walk up close* to cuff them. Let them get 30 m away and they run again.
- A patrol car of *Better Life › City services* fetches the ones you cuffed. Without it your backup leads them away on foot. In testing: when no car gets through they stay where they are, in their cuffs, and it is asked three times more.
- In testing: *your backup* makes arrests too. An officer who reaches somebody unarmed cuffs them, and you are paid. A suspect who is badly hurt goes to a hospital first (*Hospital*). A gunman you were sent after is your work: *Police Supremacy* writes nothing down for that fight, and the stars for it go, unless somebody else is hurt.
- *Armed* suspects fight back; an unarmed one who dies pays nothing. In a vehicle you also get *car chases*: box the car in or make it crash.
- *Bring them down*: somebody unarmed runs and you sprint right behind them, within about 3 m: the words show with the key to press. They fall and lie for about six seconds. Be beside them by then and the hands go up; are you further off, some of them run on. Miss, and you wait eight seconds for the next try. It is not offered with a car, water or a drop ahead, nor when you are badly hurt yourself.
- *Spike strip ahead*: only in a car chase. From the second minute on it shows in your car while you are within 150 m behind them; the row and the key do the same. The radio looks for a place 100 to 200 m ahead, and the strip lies there a few seconds before they arrive. Their tyres go flat and they get slower. Yours do, too, when you drive over it. It works once in a chase. The radio says so when there is no strip: the place does not suit, somebody else would drive over it first, you look right at it, you are too far behind, or a roadblock is on its way. Then try again after 20 seconds.
- *Order a tow truck* (in testing): on duty, the broken cars that stand in the road within 45 m of you are towed. The car of a driver you arrested is fetched by itself. It costs nothing and needs *City services*.
- *Half a roadblock ahead*: only in a car chase, from its first moment on, by the row or the key. A patrol car and six cones close half the road ahead, the other half stays open for everybody else. They give up, brake or drive round it. After a minute of the chase a spike strip may lie on the open half: that is the one of this chase. It works once in a chase, not in a mission, and the radio says when the place does not suit.
- *Check vehicle*: look at a car within 40 m, or drive behind it. After a few seconds the radio names model and colour, says what the plate looks like and what is on file: nothing, a licence that ran out, papers of another car, an owner who is wanted, or stolen. The same car always gets the same answer, and a stop finds the same.
- *Speed radar*: at the wheel, while no call is running, a line shows the speed and the limit. While you drive it measures the car ahead, while you stand the one you look at. When somebody is too fast the number is held, and *Stop the car you measured* shows (from Senior officer on). *Speed radar: hold or clear* holds a number by hand. How much too fast counts is a setting.
- *Tell them something*: go up to an officer who came for you. *Come with me*, *Wait here*, *Watch them for me* (somebody in cuffs) or *Thank you, you can go* counts for all of them within 12 m. An armed suspect who is free comes first.
- *Give them orders*: after a chase the car stands and the driver is still in it, or somebody has their hands up. From 6 to 30 m away tell them: engine off, get out, turn round, down on the ground. Say the first word within six seconds, or they get out and run. Every order they follow makes it less likely that they run or shoot.
- *The duty desk*: one window for calls, shift, duty book and who got away, with the same things as the rows of the page.
- *Another car than the one you wanted*: the radio may describe a stolen car. *What does the radio look for* reads it out again, and *Stop the car that fits the description* shows behind one that does.
- *Search whoever you arrest* (in testing, on at first): 20 seconds after the cuffs. What you find belongs into the evidence bag. Money you may keep, but somebody may see it. It brings a fourth question in the report.
- The *duty book* (in testing) keeps your last 20 cases and six awards, and writes them into a text file.
- After an arrest come three questions for your *report*. Two hours of the game later there is a verdict: all answers right bring more money.
- *Calm calls* are no hunt: a quarrel, a shoplifter, somebody missing, a car on the wrong spot, somebody who needs help. Listen first, then decide. Right decisions lift your *standing*, mistakes cost.
- A *shift* begins and ends at one of 20 police stations and lasts 15 real minutes. It is paid by the minute, on top of the calls. When you are shot down or load a save the shift is over, and you are told.
- Every ten arrests promote you, and a rank opens more: Senior officer *traffic stops*, Corporal *a case a day* (*Cases*), Sergeant *your dog* (*Pet dog*), Lieutenant *a checkpoint*, Captain *another unit takes your call*. With something open in your own record these tasks stay closed.
- In testing, off at first: *Backup comes by patrol car*, two officers with a siren from a road out of your sight. When the car does not get through they come on foot.
- In testing, off at first: the *siren* on your own car, and *a checkpoint of your own* with four cones.
- In testing: whoever is arrested wears *handcuffs you can see*, until they are taken off. This needs *SETTINGS › Labs*, experimental spawning.
- It looks for a free place before it puts a vehicle down, and says so when there is none.
- In testing: with a conviction the police do not take you, and the page says why and what helps.
- In testing: a shift begins and ends at the desk *inside*, at all 20 stations. Only Hamlet has rooms in the game, the others borrow them, so the map shows you there meanwhile. You come out where you went in, and your car is held until then. When it does not work, it is done outside.
- In testing: at Hamlet you walk in yourself, by the barred door on the north side. It is unlocked for you and locked again behind you. *New, tested outside the game only.*
- In testing: *take prisoners in yourself*. Is your car near when the cuffs are on, a key beside them puts them onto your back seat and calls the patrol car off. Drive to the nearest station and hand them over: an officer comes out, and you are paid by the distance. Leave them alone and they run. Now and then somebody offers you money to let them go; that costs standing.
- In testing: a shift gives you a *uniform* (only the clothes, and off again afterwards) and a *duty car* beside the road near the station, with a siren. Wrecked, it costs standing. Both have a switch.
- In testing: on duty a *stun gun* is there for you: *Stun gun: take or put away* on the page, or your key for it. What you held before comes back. Not in a mission. Whoever it hits is cuffed at once. On somebody who has given up or is not armed it is a mistake in your duty book. Somebody armed who is brought in alive pays twice as much as a dead one and lifts your standing.
- *Calls with a witness*: about every second call has no red marker. Ask what they looked like and where they went, look for them in the district, and speak to them. Words come before force: calm, order or warn. Some of them did nothing.
- *Who got away* stays on a list, with name and look. They turn up again. When a chase hurts others the radio asks you to break it off.
- *An inquiry after a shot*: three questions, and the facts are known. Not justified: the shift is over, for the worst some days without duty. A talk at a desk takes one day off.
- *A shift with a beginning and an end*: a word at the desk, one person to look for, sometimes two calls at once, a last call, and what became of them.
- *Incidents with the other services* (with *City services*): close the road, hear two witnesses, look at the place, write down the cause.
- In testing: after an act of violence or a fire that was set, *call forensics*: with *Crime scene* on the place is closed off, and the road opens when they have finished.

</details>

### Sandbox guns

Three toys for your weapon: ragdoll, freeze and gravity.

- **Switch on:** *MODS › Library › Sandbox guns*
- **Keys:** <kbd>Num .</kbd> Use the gun · no key yet: Next gun, Put down gently
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 68 checks passed, 0 failed. Its own test ran in the game on 2026-12-27: 172 checks passed, 0 failed. Hardly played by hand yet.
- **Version:** 0.6.1, first in 0.10.0
- **Ideas and data:** Own work. The idea comes from Riptide.

<details><summary>How it works</summary>

- Pick *ragdoll*, *freeze* or *gravity* on the mod's panel or with a key.
- *Ragdoll:* aim at someone and press <kbd>Num .</kbd>: they fall over. A shot works too.
- *Freeze:* the person or car stops where it is. Once more lets it go.
- *Gravity:* <kbd>Num .</kbd> grabs what you aim at and it floats in front of you. <kbd>Num .</kbd> again throws it where you look.
- *Small tasks* with a best mark: a car into a circle, somebody floating for 30 seconds, cars on top of each other.
- *Everything back* puts what you took back to where it stood.
- You, your car, the other character and bodyguards are never touched. Experimental: switch the mod off if anything misbehaves.
- While one of its fights runs, *Gun permits* lets every gun pass.

</details>

### Speed records

Keeps your best speed, sprint, quarter mile, braking distance and longest jump for every car, class and street, with medals, a task each day and duels at the lights.

- **Switch on:** *MODS › Library › Speed records*
- **Keys:** no key yet: Drag run, Challenge the car beside you
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 47 checks passed, 0 failed. Its own test ran in the game on 2026-12-26: 145 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.6.2, in VINCØ since 0.9.0
- **Ideas and data:** Own work. The idea comes from VISE's example mods.

<details><summary>How it works</summary>

- Just drive: the mod keeps your best values for *every model*, *every class* and the fastest *streets*.
- *Bronze, silver and gold* are measured against what the car can do, so a van can win gold as well (in testing). Each game day has a small *task*; the panel shows it.
- Rebuilding a car? Press *Remember it as it is now* first, and see afterwards what it has brought (in testing).
- *Quarter mile from the lights*: stand still, close the menu, go when *GO!* appears. Moving early is a jump start.
- *Challenge the car beside you* (in testing): stand side by side at the lights. 300 m, for honour or for a stake you choose in the settings.

</details>

### Strange Leonida

Eight riddles at real places of the map, without arrows, and one more for whoever solves them all.

- **Switch on:** *MODS › Library › Strange Leonida*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the people at some of the places
- **Keys:** none
- **Connected:** 🟢 yes. What people say is text, without a voice.
- **State:** In testing. Passes its automatic code test. Its own test ran in the game on 2026-12-27: 132 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.2.0, new after 1.0.0
- **Ideas and data:** Own work, the riddles too; none of them is a secret of the game. The places are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- Old tapes of a radio show describe places. Read, think, go there. There is no distance and no marker.
- Some places want a certain hour, or want you on foot. If something is wrong, you are told what.
- At a place somebody often wants something from you. What you decide there stays, and comes up again.
- Hints are free and get clearer; the last one names the part of the map. After that you can be shown the place.
- Write your own riddles in plain text files: `howto.txt` in the folder of the part. A riddle is text and can run nothing.
- In English, German and Spanish. Jason and Lucia solve them together.

</details>

### Street race

Races on tracks the mod makes for you or you record: rivals with tempers, a rematch, time trial, elimination, drift, a league with a season, prize money and stakes.

- **Switch on:** *MODS › Library › Street race*
- **Needs:** *SETTINGS › Labs*, experimental spawning for rivals
- **Keys:** no key yet: New track: go, Race this track, Start / finish recording
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 153 checks passed, 0 failed. Its own test ran in the game on 2026-12-27: 321 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.10.0, first in 0.10.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- *New track: go* on the panel makes a track from the road you stand on. Stop at the start and the countdown runs. The others line up where there is room; when there is none, the start waits.
- Arrows show the next checkpoint, the box on top your time, the *limit* and two small *tasks*. The prize, more for each rival behind you, and the tasks are paid at the end. Two prize races each game day, then for honour or a stake.
- *What you drive* (in testing): a race against up to five rivals who drive fair, a time trial against your best time, *elimination*, or *drift* with points.
- *Next race of the season* (in testing): eight rivals with a car, a temper and a memory. Eight races, one table. *Look at a rival* tells you about your last race.
- *Beto* (in testing) is in your contacts and finds you a rival. Drive to the end and his word on you grows, and with it the stakes. Whoever lost to you may ask for a rematch.
- *Stake* (in testing): money, or the car itself. It is taken at the start; giving up, getting out or dying loses it. A mission, an arrest or a load gives it back.
- Off at first: *Night races bring the police*.
- Your own track: *Record a new track*, drive it, then *Finish the track here*. *Turn the track round* makes a second one the other way. *Share tracks* writes all of them to a text file and reads those of a friend.
- A car from *Market apps* that you lose in a race is really gone; an open loan stays yours. *New, tested outside the game only.*

</details>

### Taxi fares

Drive people around the city and get paid, one fare or a whole shift, up to a firm of your own.

- **Switch on:** *MODS › Library › Taxi fares*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** no key yet: Start / end my shift, Ask for a fare
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 112 checks passed, 0 failed. Its own test ran in the game on 2026-12-26: 306 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.8.1, in VINCØ since 0.9.0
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
- A police stop rests your deadline. After a heavy crash passengers want to get out or are hurt; with a dead engine or an empty tank they take another cab after 30 seconds. A storm brings more fares and better pay. Now and then somebody leaves something on the back seat and rings the next day. *New, tested outside the game only.*

</details>

### Train driver

Drive the city's trains yourself, freely or by a timetable between real stations.

- **Switch on:** *MODS › Library › Train driver*
- **Keys:** <kbd>Page Up</kbd> Faster · <kbd>Page Down</kbd> Slower · <kbd>End</kbd> Whistle
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 55 checks passed, 0 failed. Its own test ran in the game on 2026-12-27: 165 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.5.1, first in 0.10.0
- **Ideas and data:** Own work. The stations are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- Get on a train, or press *Take me to the nearest train* on the mod's panel while one is within 120 m.
- <kbd>Page Up</kbd> and <kbd>Page Down</kbd> set the speed, <kbd>End</kbd> sounds the whistle. The bar at the bottom shows the set and the real speed.
- *Begin a run* (in testing): real stations by a timetable. The bar says the next one, how far it is and when you are due.
- You are paid for each stop: on time, at the right place, braked softly, and slow when the signal says so. The wage comes at the end of the run, or when you get off.
- From the second time on, the timetable of a stretch is your own average.
- On the panel: stop at stations or not, leave the station now, top speed and an indestructible train.
- In testing, off at first: people who wait at the platform.
- In testing: *Ride along*. Choose one to six stations, buy a ticket or do not, and the game drives. Somebody may talk to you, and an inspector may want to see your ticket.
- Five *ranks* by the stops you made, each lifts the wage by 5 %. Drive softly: from three stops on, content passengers give a tip.
- In testing, off at first: *The control room calls* with slow stretches, signals at danger and somebody on the track. A call you follow brings $20 more, a missed one $20 less.

</details>

## Better Life

Many small parts for a more real and more comfortable game: displays, needs, cruise control and more.

- **Switch on:** *MODS › Library › Better Life*. 12 of the 59 parts are on from the start, the others off.
- **Ready-made choices:** *Only the displays*, *Everyday life*, *Full role play*, *Creator's Choice* or *Everything off* on its panel. *Full role play* has the police, the roads, the money, work and the people of the city; a part marked experimental is in none of these. *Creator's Choice* is everything that belongs to an ordinary life, a few experimental parts among it, with the job mods, *Police duty*, *Cases*, *My boat*, *My plane*, *Partner*, *Pet dog*, *Hits and falls* and *Doors* beside it; the setup has it as a kind of game. *Your round is missing* says what of your choice is off, one press switches it on, and *Back to my own switches* undoes it.
- **What belongs together:** *MODS › Library* shows on every mod and part what it needs, what it does more with and who needs it, each with a switch. Before you switch off something others use, it asks.
- **Experimental:** where a part is unfinished, its switch says so, and what is missing. How the parts hang together: [Better Life, part by part](BETTER-LIFE.md).
- **Your own selection:** every part is a complete mod in its own folder under `scripts/better-life/parts`. Copy one to `scripts` to run it by itself, or delete the ones you do not want.
- **State:** the panel passes its automatic code test; complete run in the game on 2026-12-24, with the finished 1.0.0: 109 checks passed, 0 failed. The parts have their own line below. Its own test ran in the game on 2026-12-27: 404 checks passed, 0 failed. Parts of it have changed since.
- **Ideas and data:** Own work. How its test in the game reads the phone and what a person is saying was learned from VISE and ViceTweaks.

<details><summary>How it works</summary>

- Several small mods in one, for a more real and more comfortable game. Each part has its *own switch* on the mod's panel.
- The displays, *Crosshair*, *Enemy health bars*, *Threat arrows*, *Cruise control*, *Phone apps*, *Status effects* and *Bleeding out* are on from the start. *Route arrows*, *Needs* and *Hardcore* are off until you switch them on.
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
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 124 checks passed, 0 failed. The rain was measured in the game: soaked after 30 minutes of its clock, after 50 with an army jacket. A night in the rain made you freeze after 70 minutes and gave you a cold after 130, with the jacket after 100 and 170. Heat was not tried. Its own test ran in the game on 2026-12-26: 263 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.14.2, new in 1.0.0
- **Ideas and data:** Own work, except for one list: which things of the game are food or drink comes from the lists of Kerosene (MIT, [NOTICE.md](../NOTICE.md#kerosenes-lists)); what each of them gives is our own. How the game says that it is cold or hot was read by rage.tools. The ideas of frayed nerves and of looks that people notice come from Dark Future for Cyberpunk 2077 and Kingdom Come: Deliverance II.

<details><summary>How it works</summary>

- *Hunger, thirst* and *tiredness* run down with the game's clock. The bars are on your screen.
- A *snack* holds three hours, *fast food* fills and makes you sluggish, a *proper meal* holds long, and what you *cook* yourself is good for the nerves. Three different meals in a row hold longer.
- *Coffee* keeps you awake for four hours, then you get tired twice as fast.
- *Cook* one of seven recipes in a home of yours with a kitchen, or *order* food to where you are: a car brings it when *City services* is on.
- *Training* (strength, stamina, lungs) takes twenty seconds, once a day of the game's clock each. A gym or the training corner at home brings more. Next day you are sore.
- Hours in the *rain* bring a *cold*, a long run in the *midday sun* makes you dizzy, old food or raw meat gives you a *bad stomach*. A roof, shade, water, medicine or a clinic help.
- Sleep three nights at the *same time* and you tire more slowly. Six to eight hours fill the rest bar (*Home and sleep*).
- Fights and the police fray your *nerves*: your aim trembles. *Blood and dirt* show, too: swim or take a shower at home. Blood also fades by itself within two days.
- *Smoking* and *drinking* can become a habit, with a craving and three days to get free of it. Both are *off* until you switch them on.
- You choose how strict it is: display only, gentle, realistic or deadly. *Realistic* is set at the start. There a bar that stays empty makes you *pass out*: after three hours of the clock without water, six without food, four without sleep. Hours are gone, somebody may have been at your pockets, and with *Economy & money balancer* the paramedics send a bill. Only *deadly* can kill you. Both warn you first. *New, tested outside the game only.*
- With *Home and sleep* there is one kitchen: what you cook at home comes out of this larder. *New, tested outside the game only.*

</details>

#### Injuries

Wounds where you were hit: bleeding, a slow leg, broken bones. They heal step by step, with bandages, clinics and a bill.

- **Switch on:** *MODS › Library › Better Life › Injuries*
- **Keys:** <kbd>End</kbd> Hold to press on the wound · no key yet: Put on a bandage
- **Connected:** 🟡 partly. What is still missing: a clinic of this part is a panel, and a treatment is a dark screen. The ambulance and the doctor come with *Hospital*.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 91 checks passed, 0 failed. Its own test ran in the game on 2026-12-27: 273 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.10.8, new in 1.0.0
- **Ideas and data:** Own work. The positions of the clinics are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0). Ideas from GunShot Wound 2 and Dynamic Body Damage System for GTA V.

<details><summary>How it works</summary>

- Shots, stabs, falls and crashes leave *wounds* that stay: they bleed, slow you down or make you shake, down to death.
- Bleeding? Stand still and hold <kbd>End</kbd> to *press on the wound*. After five seconds small wounds close.
- A *bandage* (the game's *Gauze*) halves the bleeding. *Painkillers*, *Adrenaline* and a *First Aid Kit* from your bag work too.
- Twelve clinics are *red markers* on the map. Go there and *Talk to the nurse*: a menu with every treatment opens, each has its price. With *Hospital* on, the doctor inside the building does it, and the marker is only for your follow-up.
- Every wound goes from fresh to treated, healing and good. A *splint* lets a broken bone heal: ten minutes on *Light*, half a day of the game on *Realistic*, two days on *Hard*. *Running* on it sets it back, a good sleep helps. On a shot or broken leg you only jog: you *sprint* again in the last quarter of the healing.
- After surgery or a set bone there is a free *follow-up* the next day. Miss it and nothing is lost.
- With *Hospital* on, an *ambulance* fetches you when it is bad, and a *doctor* treats you there, step by step.
- Somebody lies unconscious in front of you? A prompt offers one of your *bandages*. People remember it.
- Died? You wake up near a clinic, with a *hospital bill*. With *Economy & money balancer* on, unpaid bills become debts.
- It also runs in *missions*, so go prepared. *Light* never kills you by bleeding.
- While *Hospital* looks after you, nothing bleeds and the clinics leave you alone.
- Whom you bandage in the street is somebody you know afterwards (with *Conversations*).
- With *Hospital* on, the voice on the emergency line helps: pressing on a wound halves its bleeding. Leave out the tablets of the hospital, and the check-up heals only half as much (in testing).

</details>

#### Inventory

One window for what you carry: pockets, a backpack, quick places and the ground beside you.

- **Switch on:** *MODS › Library › Better Life › Inventory*
- **Needs:** nothing. *Needs* for eating and *Injuries* for bandages and medicine; without them the game's own wheel does it as before
- **Keys:** no key yet: Open and close it
- **Connected:** 🟢 yes. Cars come from *Market apps*, homes from *Home and sleep*, papers from every part that has some.
- **State:** Off by default. Its automatic test passes outside the game. Its own test ran in the game on 2026-12-27: 102 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.1.1, new after 1.0.0
- **Ideas and data:** Own work. Which good is food, drink or medicine comes from the names in the gta6-hash-database by NotHGM (MIT), which sign a tool or a find gets from the names in the lists of Kerosene (MIT, [NOTICE.md](../NOTICE.md#kerosenes-lists)); the symbols are ours.

<details><summary>How it works</summary>

- Give *Open and close it* a key on the part's page, or open the window there.
- Point at a thing to read about it. *Drag* it to another place, or press Space, choose the place and press Space again. With a controller: X, then A.
- *Pockets* take small things, the *backpack* medium ones as well. The six *quick places* are for a sidearm, two long guns, something for close up and two small things. Keys 1 to 6 put a thing there.
- *Enter* uses it: a gun goes into your hand, food is eaten, a bandage is put on. *T* splits a pile, *R* sorts everything, *Delete* puts it down. It asks first, and the thing lies there for a day of the game.
- Too many things? Nothing is lost. What the game gives you always arrives, in a row of its own.
- *Key ring*: your cars and your homes, and the way there. *Papers*: licences, contracts and what you collect.
- The window closes by itself in a mission, in a scene, when you die, and when an officer who is after you sees you.
- Guns are only shown and taken in the hand. The game's own weapon wheel stays as it is.

</details>

#### Bleeding out

You do not die at once: you lie on the ground first, and somebody can still call an ambulance.

- **Switch on:** *MODS › Library › Better Life › Bleeding out*. It is on as soon as Better Life is; *Bleed out instead of dying at once* on its page switches only this off.
- **Keys:** <kbd>Space</kbd> Hold to give up, only while you lie there
- **Connected:** 🟢 yes. *Hospital* sends the ambulance that takes you along, without it *City services* does. *Injuries*, *Needs* and *Hardcore* stop at the same point instead of killing you, and *Police Supremacy* does not arrest you while you lie there.
- **State:** In testing. Passes its automatic code test. Short run in the game on 2026-12-24, with the version of 1.0.0: 15 checks passed, 0 failed. Its own test ran in the game on 2026-12-26: 17 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.4.1, new in 1.0.0
- **Ideas and data:** Own work. The hospitals are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- A hit costs what it always did. Only the last one does not kill: you go down, nobody shoots at you any more, and you can only look around.
- The line at the top shows how long you have: five minutes, or two, three or ten. The picture turns red, and the less time there is the darker it gets.
- *An officer* who sees you takes the stars away and calls an ambulance. In testing: with *Police Supremacy* on they wait outside the hospital afterwards. *Passers-by* who see you come closer, and one of them phones; that takes a little longer. Where nobody is, nobody calls.
- The ambulance looks after you where you lie, and the clock stands still. Then it takes you to the nearest hospital, and the bill comes as ever. When none gets through, or without *Hospital*, the picture goes dark and you are there.
- Time over, or you give up: it is the game's own death with its own screen, and you wake up in hospital. Only that counts as a death for the other mods.
- *In a car* you stay in your seat, and the medics get you out. *In water*, *in a burning car* or in the air the game's own death comes.
- Never in a mission, in custody, under arrest, or with *God mode* or *Zero damage* on.
- **What it cannot do:** a hit of more than ten times the health you have left still kills at once. The game has no known way to let you fall limp, so you lie down in a posture. Body armour may last longer than usual.
- *Test: go down now* shows it to you without a scratch.
- In testing: each thing you do for the voice on the emergency line of *Hospital* gives you ten seconds more, three times at most.

</details>

#### Home and sleep

Buy, furnish and sell more than fifty homes, with tenants, neighbours and burglars who are people, and sleep: at home, in the car or in the street.

- **Switch on:** *MODS › Library › Better Life › Home and sleep*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the people at the door and furniture you can see
- **Keys:** <kbd>Num 7</kbd> Sleep now · no key yet: Go home, Call my animals, Furnish this home, Wait, or stop waiting
- **Connected:** 🟡 partly. What is still missing: sleep and shower are a dark screen; most homes have no rooms you can walk into, those that do are a switch in testing; the things of a building site are off and not seen in the game yet; many homes have no door that opens; where exactly a plane or a boat stands on your land, and whether its buildings open, is not seen in the game yet.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 208 checks passed, 0 failed. The agency, the app, the keys at the door and homes that need work were part of it. The real doors were not: the four homes it looked at have none with a lock. Seen on 2026-12-22: the door of a motel room is found. Its own test ran in the game on 2026-12-27: 763 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.24.0, in VINCØ since 0.9.0
- **Ideas and data:** Own work. The positions of the homes and of the land come from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0); their names, prices and texts are ours. How the game's real doors can be read was learned from Vice Living by pictoe, with ideas from it and from Homestead, The Savehouse Mod, SH-Mod and Sleep In Car for GTA V. The names behind the pieces of furniture were found with gta6-hash-database and the lists of Kerosene (both MIT, [NOTICE.md](../NOTICE.md)); choice, groups and prices are our own.

<details><summary>How it works</summary>

- More than fifty homes all over Leonida are for sale. The app *Homes* on your phone has them all: filter, *Go and see it*, remember, buy, or *sell* yours.
- *Before you buy* (in testing): meet the agent at the door, look around by day and in the evening, and order a *survey*: homes have hidden faults that cost you later or lower the price now. *Make an offer* with a reason, reserve a home for three days, or bid at a *forced sale*. Somebody else may want the same home.
- Prices rise and fall by part of town, with the news and with your name there.
- Pay in full, or take a *mortgage* with down payment and days of your choice, and one instalment a day. Missed ones are warned of step by step; after five the bank takes the home.
- Bought by phone, the *keys* wait at the door: take them once, from then on *Go home* brings you there. Or make any spot your home with *Make this spot my home*, up to five of them.
- *Furnish* it: good bed, kitchen, medicine cabinet, alarm, training corner, place for a dog, and a *safe* for your cash. Furniture you can see, in three styles, is in testing and off at first.
- The *Sandbar House* in Key Lento has rooms you walk through, and you choose from seven *furnishings* (in testing): swept out, plain, for a family, an artist's studio and others. The game has these things itself; no file is changed. Its furniture was switched in the game on 2026-12-25 in a trial; choosing it here has not run in the game yet.
- Four *trailers* in Port Gellhorn and two small *flats*, in Hamlet and Thacker Manor, have rooms of the game behind their own front door. All six were walked into in the game on 2026-12-30; buying one and living there was not seen yet. More homes with rooms are behind the switch *Homes with rooms, in testing*.
- A home *wears* (in testing). Repair it yourself or send builders, modernise it, add a workshop corner, a studio to let, cameras or panels.
- Homes you are not at bring in *rent* every game day at noon. *Find a tenant*: three people ask. Good references pay on time, no references offer more and may not pay. Or let it to *guests by the night* who leave stars.
- *Neighbours* have a mood. Friendly ones drive burglars off and take your groceries in, loud tenants and late parties annoy them. A safe without an alarm may attract *burglars*: if you are near, you have two minutes to catch one at the door. In testing: one who puts their hands up stays until the patrol car is there, as long as you do.
- *Sell* through the agent or by yourself: buyers come to your door. Or give a home in part exchange for a dearer one. Seven steps from a room to a villa and a collection over 18 parts of town each bring a title.
- Press <kbd>Num 7</kbd> to sleep. The clock moves on and you wake up rested, with a morning report. Not while you are wanted, in a fight or driving. *Where* you sleep matters: at home every hour counts, in the car less, in the *rain* hardly any. In the street somebody may wake or rob you.
- *Wait*, *new, tested outside the game only:* a small window, an app on the phone and a key once you give it one: 15 minutes, 1, 3 or 6 hours, until morning, noon, evening or midnight, or until the next date your mods know of. The clock runs on fast in front of your eyes while you stand, sit or are in a parked car. The same key, a step away, danger, a mission or a hurt stops it. It is no sleep: you get hungry and tired, and a business counts these hours like hours slept.
- *Lie low*, *new, tested outside the game only:* wanted, and behind your own door or alone in a room, the stars go one by one, each after the time you set (120 s). Did an officer see you go in, somebody knocks first: talk to them, keep still, or you look different by now. Leaving, a shot, new stars or an officer who sees you ends it. Never in a mission. At a home you cannot enter you stay at its door, and it takes half as long again.
- In testing: with a conviction in your register the deposit is two or three times as large and a mortgage wants more of your own money, until somebody *vouches* for you. A seller may back out: with *Court office* you sue for the deposit.
- A car you leave before the house or in the driveway simply stands there. With *Market* nobody steals it so near to your door.
- *Land, water and air* (in testing): the same agency sells 31 other places. One private airfield, helipads, stands at small airfields, docks, boathouses, shop units and plots of land, with mortgage, survey, builders and forced sales like a home.
- Your own planes (*My plane*) and boats stand there *free of charge*. Go there, stop where one should stand and choose the spot. The page of the place says what stands there, and the page of a home which of your cars.
- Strangers ask for your land for a few days: a flying club, a baker, a family with a tent. Ask what for, ask for a quarter more, or say no. Who pays in cash and says little may bring the police. *Cameras at the gate* keep that off you.
- Once a day you can *walk round it*. It wears less, and now and then you find something. Or let the place out for good: then nothing of yours stands there free.
- Nobody has stood at these places yet. The ground is checked when you are there, and buildings the game keeps shut stay shut: the page says so.
- Up to two of your own friends come to your party, and you can talk to them (with *Friends*). A night in a hotel, a tent or a hospital bed has the same morning report. The report, the ideas of the *Planner* and the question how the day begins are one note. Eating at home takes what is in the larder of *Needs*; nothing there: toast. *New, tested outside the game only.*

</details>

#### Neighbours

Four to six people around each of your homes, with a name, a temper and a memory.

- **Switch on:** *MODS › Library › Better Life › Neighbours*
- **Needs:** *Home and sleep* and a home of yours; *SETTINGS › Labs*, experimental spawning for the one outside your door
- **Keys:** none
- **Connected:** 🟢 yes. They vouch for you, or against you, at the police, for a gun permit, a home and a pardon. *City services* carries their letters, *Court office* hears a quarrel, *Home and sleep* a neighbour who watches the house.
- **State:** In testing. Passes its automatic code test. Its own test ran in the game on 2026-12-26: 124 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.2.0, new after 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- At most one new thing a day: noise, a car before the drive, a parcel, money that is lent, a ladder, tomatoes, a hedge. A letter asks what you say; everything has an answer on the phone.
- A strict one never forgets the noise, a kind one takes every hand twice as well. What they remember stands in *Documents*, *Neighbours*.
- Once a day one of them stands outside. *Talk* to them: at the door it counts more than on the phone.
- Every two weeks a *street party*: bring something, sit with somebody, say a word, or send a cake.
- From 60 of 100 on they speak for you and keep an eye on the house, below 30 they speak against you.
- A *quarrel* can be settled: say sorry, pay a mediator, or meet in court. A car left in the middle of the street gets a remark.
- Without a home the page says what to do first.

</details>

#### Economy & money balancer

Taxes, living costs, bills, investments, a car that needs papers. Money gets a meaning.

- **Switch on:** *MODS › Library › Better Life › Economy & money balancer*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the insurance expert and the debt collector
- **Keys:** none
- **Connected:** 🟢 yes. Its shares and funds follow a market of its own; the money you put in and take out is real.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 371 checks passed, 0 failed. Its own test ran in the game on 2026-12-26: 783 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.10.1, new in 1.0.0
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
- *How your income is taxed* (in testing): employed, and it comes off each wage; self-employed, and you settle once a week; or once a day as before. *Income tax in bands* makes high earners pay a higher share.
- An *audit* (in testing) is a talk: three questions, and your payslips and your logbook are the answers. A story can be believed, or cost more.
- *Loans with a purpose* (in testing): a car or a business. Your registered shops stand as security. Not used for what they were meant for, they get dearer.
- Open bills can be paid in *instalments*. If nothing is paid at all: a letter, part of the wages, the savings, then a car of *Market apps*. Never your home. A *plan with a trustee* ends it after ten days.
- Four more insurances: liability, legal, loss of work and business.
- A car you bought wants *papers*: register it on the phone or at a counter of *City services*.
- *Account book* (in testing): every booking of every mod with a receipt, in four pots: cash, account, tied up, unexplained. After loading a save the bank compares it with your money and asks once if something does not fit. It never books anything by itself.
- Money nobody can explain can go to the *laundrette* (in testing): back the next day into the account, less a fifth, and taxed. Sometimes the police are quicker.
- *Loans with a purpose* now also for a home; your mortgage counts.
- *Car insurance:* an accident it pays for makes the premium dearer, with a letter; each week takes a step off again. Not your fault, and it stays. Drive well with *Traffic rules* on, and it is 15 % less. *New, tested outside the game only.*

</details>

#### Planner

A calendar for all mods, three ideas each morning, six ways to follow and a diary that writes itself.

- **Switch on:** *MODS › Library › Better Life › Planner*
- **Keys:** no key yet: What could I do today?
- **Connected:** 🟢 yes. What it counts comes from the other mods. Without them the calendar, driving and the diary of your ways still work.
- **State:** In testing. Passes its automatic code test. Its own test ran in the game on 2026-12-26: 364 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.7.2, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- Mods write their dates here: court, a regular customer, rent. *About six real minutes* before one you are asked whether you want to be led there. A game hour takes 2 to 7 real minutes; the planner learns the real pace.
- Every morning after six there are *three ideas*: some work, a person, a surprise. Take one on the mod's page, with its key or on the phone. Leaving them costs nothing.
- *Six ways* with five steps each: home, work, people, street, driving, collecting. They bring titles and new things in the planner, never money. A step once done stays done.
- The *diary* writes a few lines for every game day: money, jobs, deeds, court, big news, how far you went. It keeps 30 days and can be saved as a text file.
- Write a *date of your own* for the place where you stand.
- With *Phone apps* everything is on your phone too: Browser, then Planner.
- Set a *goal with money* (in testing): so many dollars in so many days. The diary says what a day brought and what it cost.
- In testing: *The long way*. Eight chapters from a motel room to a house, something of your own and a boat, a plane or a piece of land. It is off until you begin it on its page.
  - Each chapter has two to five ways, one is enough. It counts what you do in other mods, and what you own already. If nothing that is on can fulfil a chapter, the page says what to switch on, and you may leave it out.
  - Seven questions, asked by people who wait somewhere, by letter, in *Contacts* and on the page. What you answer comes back later.
  - Jason and Lucia go it together. With *Two lives* the other one hears of it.
  - Rest or end it at any time. What you own, your titles and what people gave you stay.
  - The people stand at real places with *Map markers* and *SETTINGS › Labs*, experimental spawning. Without them everything goes by letter and page.
- With *Home and sleep* the ideas stand in its morning report. A new job, a raise and a lost job stand in the diary. *New, tested outside the game only.*

</details>

#### Work

One board for every job, five ranks, a steady job with a boss, courses, and a job centre that knows you.

- **Switch on:** *MODS › Library › Better Life › Work*
- **Needs:** *SETTINGS › Labs*, experimental spawning for boxes, a car to wash, and the people and the vehicle of the courses; without it some small jobs are left out and the courses have a voice instead of a person
- **Keys:** none
- **Connected:** 🟢 yes. The careers themselves are in *City careers*; without it the firms for taxis, parcels, the city and the yard remain. Without *Record and court* or *Police Supremacy* nobody asks about convictions.
- **State:** In testing. Passes its automatic code test, thirty days of a steady job included. Its own test ran in the game on 2026-12-27: 328 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.7.2, new in 1.0.0
- **Ideas and data:** Own work. The rules of the unemployment pay are made up, loosely after those of Florida. The six community centres are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- Pick a job on the phone (*Browser, Job board*) or on the mod's page, or ask *Corinne Vale* in your contacts. The mod it belongs to starts.
- *Reliability* goes from 0 to 100: a job well done lifts it a little, one you break off costs more, and each change has a reason you can read. The good offers want a good name.
- *A steady job:* apply on the phone or at a job centre and answer three questions. Then you have a contract, a boss with a name and a temper, a trial and a next shift, three in a week. Do that job on the day, and the shift counts. Taxi fares, parcels and small jobs count as well: three fares, three parcels or two small jobs are a shift.
- A missed shift first brings a word, then a warning, then the end, and a reference that says so. Five shifts done in a row, and it is forgotten. A mission or a holiday of the city only moves the shift.
- *Call in sick* twice in two weeks, take a *day off* for four shifts done, *talk about your pay*, or *hand in your notice*: through your boss in the contacts, or on the mod's page.
- *What you keep quiet about* in the interview may come out some shifts later. Some firms take you with a conviction when you say it.
- *Job centres* have a counter in six community centres (in testing), open from eight to six. *Corinne Vale* names three firms that suit you, vouches for you when your name is good, and has *unemployment pay*: after four days of work, for six days, against something you do for it. Who worked and says no may be found out.
- *Courses:* forklift, first aid, guard, lorry and catering, about ten minutes each, with questions and things to do. The second try costs half.
- *After prison* those firms come first that do not ask, for seven days, and one course is free.
- How strict it all is follows the tone you chose for *Better Life*, or your own setting: *relaxed* means a shift whenever you like on the day, *strict* means on time.
- *Small jobs* need nothing but you: carry crates, sweep a yard, keep watch, wash a car, see somebody home. Three watches done well make a *contract as a guard*, which *Gun permits* asks for; a steady job as a guard does the same.
- Ranks open more of them, then large jobs and at last your own firm with up to three helpers.
- From a reliability of 70 there is a pick of the day, which pays more when you do it well. From 60, with five jobs done, there is a *reference* in Documents.
- A wage your wallet has no room for is kept for you. With *Economy & money balancer* every wage is on a payslip and in the taxes.
- In hospital or with a real cold your shift is moved, and a cell is forgiven once. Drunk you are sent home; filthy or bloody brings a remark, then trouble. A storm moves the shift of post, papers, refuse, freight and yard. *New, tested outside the game only.*
- In testing: the boss accepts a *sick note* of the hospital, and it costs none of your sick days.

</details>

#### Licence and wallet

Earn your driving licence with a theory test and a test drive, and carry all your papers in a wallet on the phone.

- **Switch on:** *MODS › Library › Better Life › Licence and wallet*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the examiner beside you
- **Keys:** none
- **Connected:** 🟢 yes. The examiner judges speed, lights, crashes and tasks; lanes and indicators cannot be read safely and are not judged.
- **State:** In testing. Passes its automatic code test. Short run in the game on 2026-12-24, with the version of 1.0.0: 46 checks passed, 0 failed. The run was ended before this test was through. Its own test ran in the game on 2026-12-30: 428 checks passed, 0 failed. The picture on the identity card is new and has only been tested outside the game. Hardly played by hand yet.
- **Version:** 0.8.0, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- First you choose: *I have a licence already*, then nothing changes, or *I want to earn it*. Without one you can still drive, only the police see it differently.
- *Theory*: ten questions, eight have to be right. The *learner's book* has all the rules and what they cost.
- *Test drive*: sit at the wheel, stand still and start it on the phone. The line at the top says what to do. The third mistake ends it, a crash at once. *Lessons* are single tasks of the test. Nobody fails one.
- Classes of their own for motorcycles, lorries and buses, boats and aircraft. One switch makes the driving licence good for everything on the road.
- At *twelve points* the licence is gone for a week, for new drivers at *six*. A *driving course* takes four away.
- A licence runs out after 28 game days (14, 56 or never, as you like). You *renew* it without a test.
- The *Wallet* on your phone shows your ID card, licences, car papers, insurance, bank card, health card and tickets, and can hold your licence out at a stop.
- In testing: the *identity card* has your name, date of birth, address, number, who issued it and when, how long it is valid, and your signature. The address is the one of the town hall, else your home. The driving licence has the same lines, and a back with classes, points and probation.
- In testing: a picture of you on the *identity card*. It is a **placeholder**, and the card says so on it. *Take a picture* on the page of the card, or on the page of this part: a plain wall stands behind you for the moment, a soft light comes from the front, and a camera looks at your face. If the ground does not come out plain, there is no picture and you read why. One each for Lucia and Jason, only when you ask for it. It stays on this PC in the folder *id-pictures* beside the menu, goes into no report, and *Delete the picture* takes it away. Without one the card shows a sign.
- In testing: a real *passport*. You order it with an identity card that is in order, and it comes in three days. It says who you are while the card is lost.
- In testing: a *fishing licence* for $17. With a rod in your hand beside water, on a fishing trip of *Harbour jobs* or after a catch in your log of *Outdoors*, a ranger or their boat looks at it now and then: the first time a warning, then $50, the third fine takes it for a week. On duty with *Police duty* you ask the anglers for theirs. With *Fishing licence* on *Light* nobody asks.
- Every card says the same: valid, runs out soon, run out, withdrawn, lost, provisional or forged. Your *hunting licence* from *Gun permits* or *Outdoors* is in the wallet, too.
- It works alone. With *Economy & money balancer* the fees are bills; with *Police Supremacy*, *Traffic rules*, *Traffic stop* and *Record and court* points and suspensions follow.
- In testing: the *citizen file*: who you are, what is open to you now, what is closed and why.
- In testing: *somebody orders in your name*. A shop writes about something you never bought: say so, *report* it, *block* your papers and get *new ones*. At the counter it is quicker and cheaper than on the phone. Who does nothing is sued.
- A *new name* from the town hall comes onto your papers by itself. The citizen file also says who speaks against you.
- In testing: the *pilot licence* has ten questions of its own and a real flight test: take off, climb, hold your height, turn round, land where you began. The five are lessons, too.

</details>

#### Gun permits

Guns need a permit: a course that is a small story, an application, a shooting range, and a ban for whoever does harm.

- **Switch on:** *MODS › Library › Better Life › Gun permits*, then choose *Register what is there* or *Begin at nothing*
- **Needs:** *Phone apps* for the pages on the phone, *Map markers* to be led to a shop; *SETTINGS › Labs*, experimental spawning, for the people at the counter and the range
- **Keys:** none
- **Connected:** 🟢 yes. *Licence and wallet*, *Economy & money balancer*, *Weapon display*, *Firefights*, *Threat arrows* and *Shops and counters* know it. *Police Supremacy*, *Traffic stop* and *Record and court* ask it what a gun you carry means, and tell it of every ban.
- **State:** Passes its automatic code test. Its own test ran in the game on 2026-12-26: 202 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.3.1, new after 1.0.0
- **Ideas and data:** Own work. The names of the guns come from gta6-hash-database (MIT), the places from GTA VI Landmarks Data (gtadb.org) and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- Five permits: *handgun*, *carry*, *hunting*, *guard*, *collector*. Knives, tools and flare guns stay free, launchers and grenades are forbidden.
- Course, application, letter; ten hits at a shooting range for the carry permit. Each new gun is released after a short wait.
- *Your guns* lists each one: class, since when, state. Report there what is lost or stolen.
- In the street a gun belongs in the holster. In the hand it brings a warning, the second time five days without the right to carry.
- Three matters with the police in seven days: your permits rest until an appointment. A conviction with violence or a gun is a *gun ban*. A course, people who vouch for you and the court shorten it, a pardon ends one for good.
- Three modes: *Consequences only*, *Locked* (you may defend yourself), *Strict*.
- No gun is ever deleted. Switching the part off frees everything, and *Lift a gun ban now* ends any ban. Missions are free.
- A ban from before you switched the part on is told again, with what is left of it.

</details>

#### Phone apps

Mail, contacts, a browser and all your documents on the phone. The bank, taxes and licences come with Economy.

- **Switch on:** *MODS › Library › Better Life › Phone apps* (on as soon as Better Life is on)
- **Keys:** a tap on <kbd>K</kbd> takes the phone out with our apps; with the game's phone in your hand it changes to ours (*ME › View*)
- **Connected:** 🟢 yes. Who rings speaks in text, without a voice, and there are no pictures of cars or people.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 84 checks passed, 0 failed. The key, the pages and the question before paying worked in the game, and only one phone was on the screen at a time. When a mod called, our phone closed; whether it also closes for a call of the game was not tried. Its own test ran in the game on 2026-12-26: 142 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.5.2, new in 1.0.0
- **Ideas and data:** Own work. Where the phone's glass is on the screen was learned from VISE and phone-kit.

<details><summary>How it works</summary>

- Tap *K*: the phone comes out of your pocket with our apps, and closing them puts it away again. The game's own phone stays on the game's key; from there *K* changes to ours. A call goes first.
- *Mail*: letters of the bank, the offices and whoever sends you a bill. From a letter you get straight to the app it is about.
- *Contacts*: whoever you can call right now. Missed calls and the mailbox stand at the top.
- When somebody rings you have up to three answers, at the wheel a yes or no. Rather quiet? Switch *Let people ring* off.
- *Browser*: calendar, jobs, news, your garage, notes of places, and pages of the city, such as homes for sale and the prices of the clinics.
- *Small ads*: buy a thing, wait for the post, sell it on. Look at the stars first: some parcels never come.
- *Documents*: licences, contracts, payslips and reports of all parts as papers.
- *Bank*, *Invest*, *Taxes* and *Licences* come with *Economy & money balancer*, more apps with *Market apps*, *Licence and wallet*, *Home and sleep*, *Rides*, *Backroom* and *City services*.
- The calls and the own apps of the game's phone stay as they are. Key and size: *ME › View*.
- Cars and things are shown with their picture where the menu's library has one.

</details>

#### Small businesses

Open up to three small shops of your own, with goods, staff, a name and trouble.

- **Switch on:** *MODS › Library › Better Life › Small businesses*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the people in the shop
- **Keys:** no key yet: Collect the till here
- **Connected:** 🟡 partly. What is still missing: no shop to walk into: the building stays as it is, and the goods are on paper. The counter of the town hall needs *City services*; without it you register by phone.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 128 checks passed, 0 failed. Its own test ran in the game on 2026-12-26: 444 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.8.2, new in 1.0.0
- **Ideas and data:** Own work. The idea comes from Los Santos RED for GTA V.

<details><summary>How it works</summary>

- Stand where the shop shall be and open a food stand, a kiosk, a car wash, a bar or a night club.
- *Register it* at the town hall, or by phone for a quarter more. Too late means a letter, then a fine, then the town does it and sends the bill. No shop is ever closed for good.
- *A licence for alcohol:* a bar and a club need it, a stand or a kiosk earns 8 % more with it. Does your record speak against it? Then it can run in the name of somebody who works for you.
- It earns by the *hour of the game's clock* while it is open and has *goods*. Order them, or *fetch them yourself* by car for less. The money waits *in the till*.
- *Staff with troubles* (in testing): they ask for a rise, fall ill, take from the till or fear for the job. You hire them in a short talk. Not everybody is honest.
- *Customers with names:* regulars who tell you things, and complaints, not all of them true. Answer in the shop or in *Contacts*.
- *Checks:* somebody looks at the till or the kitchen. Be there, be honest, have it cleaned, or try something else.
- *A bad week* is felt: the supplier wants more, and the letter gives the reason.
- *Serve customers yourself:* six in about three minutes, give each what fits. That brings tips and a better name.
- A full till draws *robbers*. Be there in time, or talk to them.
- Three shops with a good name can carry one brand. With *Economy & money balancer* the income is taxed.
- In testing: a *street stall*. A permit from the town hall, a dozen pieces of goods, and people who name a price: take it, ask for more, or send them away. Without a permit an inspector may come. A dozen customers a day.
- In a storm your shops are shut and nobody robs them. A robbery while you are in a cell, in hospital or at work is told to you afterwards, and less is gone. *New, tested outside the game only.*

</details>

#### Backroom

A made-up black market on your phone: goods, cars to find, people you get to know.

- **Switch on:** *MODS › Library › Better Life › Backroom*
- **Needs:** *SETTINGS › Labs*, experimental spawning for what it puts into the world
- **Keys:** none
- **Connected:** 🟢 yes. Sellers come in person when there is room for one more; without room or spawning the place works the same with nobody to be seen.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 38 checks passed, 1 failed. Failed: the car you buy stood 13 degrees askew to the road. That was its first run in the game. Its own test ran in the game on 2026-12-26: 206 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.6.2, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- Four to seven offers a day in the app. *Cash only*, and you pay first. Then fetch the parcel beside a road before the *time* is up.
- Look at the *trust* of the seller: 60 % means that four of ten parcels are empty.
- *Meet in person*, from the first deal on: by day for the full price, at night for less. Look around first: some meetings are a trap, and you can turn back.
- *They remember you:* a tip, a cold wait, a quarrel over the price, a late payment. Who likes you tells you a true name, what is wanted tomorrow, and warns you before a trap. An envelope makes up for a lot.
- *Haggle*, or buy *on credit*: dearer, due after a day of the game.
- They look for one car a day. Some have to be whole, or come by night. The buyer comes for it.
- *Heat* grows with what you buy. The more, the more often a parcel is from the police. It falls each day.
- What a big job or your dog brings home is kept for you: sold at once, or for more to a buyer by the road.
- With *Economy & money balancer* there are papers that are none. With *Police Supremacy* an officer may look at them closely.
- Off at first: a *fence* who takes valuables and things you have twice.
- In testing: their trust follows your register, and a car you buy here stands where the seller waits. It comes without papers, and an officer may know it as stolen.

</details>

#### Friends

Up to six people you got to know in the street. They have a life of their own, and time for you.

- **Switch on:** *MODS › Library › Better Life › Friends*
- **Needs:** *SETTINGS › Labs*, experimental spawning for meeting a friend
- **Keys:** no key yet: Yes, let's meet, Get to know somebody
- **Connected:** 🟡 partly. What is still missing: what friends say is text without a voice; a hand in your shop needs *Shops*, a visit in prison needs *Prison*; meeting them needs experimental spawning.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 138 checks passed, 0 failed. Its own test ran in the game on 2026-12-27: 306 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.7.0, new in 1.0.0
- **Ideas and data:** Own work. The idea comes from Buddy Control for GTA V.

<details><summary>How it works</summary>

- Stand next to somebody in the street and choose *Get to know the person next to me* on the page.
- Each has a *nature*, a *job*, two likes and a birthday. The job helps you once in three game days.
- *Meet up* at a real cafe, bar, sight, range or track (*Map markers*). They ask you two small things there.
- They call you, too, to meet or because they need you: ten real minutes for it. No is fine, letting it ring is not.
- Time together makes the friendship grow and calms your *nerves* (*Needs*). Standing them up, or bringing the police along, does not. Whoever you forget for too long is gone.
- Good friends lend you money and introduce somebody. From 75 they would work for you (*Crew*). They come along on a *Night out*.
- *Talk on the phone* works without experimental spawning.
- Going home, a cab, a hospital, a cell or a storm end a meeting without loss. Sleep through one, and they tell you when you talk the next time. They notice a cab you paid for, a meal you cooked, your new job, and a job you lost after they vouched for you. When the bank takes your last home, your best friend (from 50 of 100) offers a sofa for three nights. *New, tested outside the game only.*

</details>

#### Rides

A taxi app on the phone: a real cab with a driver comes, you sit in the back, it drives you there.

- **Switch on:** *MODS › Library › Better Life › Rides*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** none
- **Connected:** 🟢 yes. Some cabs do not get through to you beside a divided road. They then offer to wait where they stand.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 60 checks passed, 4 failed. Failed: both cabs it called in the street, beside a divided road. They were put closer to you once, as they should be, and still did not come within 78 seconds; you pay nothing then. With the test build of 2026-12-22 two of two cabs came by themselves, 9 and 13 m from you: one drove 1.4 km and stopped 13 m from the goal, the ride with the other was skipped. With the version in this release one cab was called on the evening of 2026-12-24: it came 444 m in 49 seconds, was put closer once, stopped 22 m from you, and you rode along in the back. Its own test ran in the game on 2026-12-26: 240 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.6.0, new in 1.0.0
- **Ideas and data:** Own work. The values of the drive order and the look of the cab are findings of Kerosene.

<details><summary>How it works</summary>

- Take the phone out, open our apps and choose *Rides*. Say where to: your *waypoint*, a home, a clinic, or the nearest food, shop or hotel. The places come from the part *Map markers*.
- Choose *Cab*, *Comfort* or *Luxury*. The page shows the way, the price and how long the cab needs. You pay when you sit in it.
- On the way one key offers *Skip the ride* and *Get out here*. Skipping moves the clock on. The phone works too while somebody else drives.
- *The driver* has a name and something to say, and asks two short questions. Give somebody four or five stars three times, and they always come, for a little less.
- Rain and the rush hour make it dearer. A *shared ride* costs less: somebody sits in front and gets out half way.
- *For somebody else:* send a cab for a friend, your partner or somebody you know by name.
- To one of your homes there is a *moving van*, too. With a firm of your own in *Taxi fares* one of your cars comes for less.
- *No way through to you?* The cab waits where it stands. Walk to it for a fifth less, send another one, or call it off.
- On the phone you can ask for a faster pace, or set a new waypoint and go there instead. After a clearly wrong turn part of the fare comes back.
- The drivers remember you and rate you, too. Under 3.2 stars a ride costs 10 % more.
- When a ride is cut short by a death, the police, a mission or a load, the fare for the way not driven comes back.
- The cab waits up to 12 seconds for whoever is with you. In a storm it takes longer and costs 75 % more; in a hurricane nobody drives. *New, tested outside the game only.*

</details>

#### Night out

An evening of about thirty real minutes: something to eat, a bar, a club, and the way home.

- **Switch on:** *MODS › Library › Better Life › Night out*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the friend and the doorman
- **Keys:** none
- **Connected:** 🟢 yes. The evening takes place in front of the buildings. You eat and drink with your hands; plates and glasses are not to be seen.
- **State:** In testing. Passes its automatic code test. Its own test ran in the game on 2026-12-26: 101 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.6.0, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- Press *Go out tonight* from 18:00 on, once a game day. With *Friends* up to two of them come, one in person. With *Map markers* the places are real ones.
- At each stop you make one small choice, within the budget you set.
- A doorman stands at the bar and the club: no mask, no uniform, not dirty, not bleeding. After five evenings they know you.
- You can dance, and somebody new may want to swap numbers.
- Drinks count in *Needs*. Alcohol can be switched off.
- Home by cab (*Rides*), on foot, or at the wheel. Nobody gets in with a drunk driver.
- You can leave at any time, and it costs nothing.
- Going home or to bed ends the evening, and so does a storm. The next morning you hear where you left the car, with the way there or a cab. The car stays where it is. *New, tested outside the game only.*

</details>

#### Outdoors

Put up a tent, cook, sit by the fire, sleep, watch animals and move on in the morning.

- **Switch on:** *MODS › Library › Better Life › Outdoors*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** none
- **Connected:** 🟢 yes. There is no list of what you fish: the game does not tell a mod what was caught.
- **State:** In testing. Passes its automatic code test. Its own test ran in the game on 2026-12-26: 190 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.7.2, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- Buy gear (three sets) and provisions on the page. Better gear sleeps better in the rain and lasts longer.
- Walk at least 60 m from any road and away from shops, then press *Put up the camp here*.
- At the fire: cook, sit down, tell a story, sleep, pack up. A friend, your partner or the dog make it better.
- Rain puts the fire out. In a park a ranger comes by: a permit, pack up, or a fine.
- At night somebody may sneak around the tent. A dog chases them off.
- *Animals I have seen* fills by itself: kind, place, hour, and your best photo from *Photo mode*.
- What you leave standing costs a part of the gear.
- The app *Outdoors*: follow tracks slowly and against the wind, a daily order of the *Wildlife office*, report a hurt animal, a hike with three stops and stamps, a log of what you fished.
- *Hunting has rules* (a switch, off): seasons, a number a day, protected animals, a course and class J of *Gun permits*. Shot something wrong? Ring the rangers yourself and pay half. A kill that is not clearly yours is never held against you.
- Meat goes into the pan, home, to a neighbour or to a kitchen.
- Camp sites have a fee box and, in the evening, sometimes a neighbour.

</details>

#### Camper van

A motorhome or a van of yours is a small home: sleep, cook, a box for your things, at a camp site or wild.

- **Switch on:** *MODS › Library › Better Life › Camper van*
- **Needs:** *Market apps* and a van bought there; *SETTINGS › Labs*, experimental spawning
- **Keys:** no key yet: What to do at the van
- **Connected:** 🟡 partly. *Home and sleep* does the night, *Outdoors* knows the camp sites and your permit, *Map markers* where they are. Without *Outdoors* every place is wild camping. What is still missing: you never see the inside, a night is a dark screen.
- **State:** In testing. Passes its automatic code test. Its own test ran in the game on 2026-12-27: 72 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.1.0, new after 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- The *'78 Journey*, the *'83 Moocher* and the *'95 Trotter* are motorhomes and ready as they are. A *Youga*, *Youga XL*, *Burrito*, *Rumpo*, *Speedo* or *Shifter* you *fit out* once.
- Park it, get out and use the key at its side: sleep, cook, open the box, or change clothes in the menu's wardrobe. From the seat the row on the page does the same.
- *Sleep* counts as at home: the hours of the Sleep page, health and the morning report.
- A *camp site* takes its fee once a day. The camping permit of the town hall, your own plot or a home of yours beside it: free.
- *Wild* it costs nothing, but in the morning an officer may knock, or a ranger in a park. Pay, talk your way out once, or have it written down. They remember the place for a week. How often is a setting, 0 is never.
- The *box* takes 30 things in a motorhome, 15 in a van, and belongs to that very van. Sold or swapped: your things come back to you. Stolen for good, scrapped or seized: they are gone, and you are told what was in it.
- The van stays where you left it. This part never moves it, calls it or marks it on the map.

</details>

#### Market apps

Five apps for the phone: buy cars new, used or at auction, find them again, order groceries, and play with a made-up coin.

- **Switch on:** *MODS › Library › Better Life › Market apps*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the cars and the people who bring things
- **Keys:** none
- **Connected:** 🟡 partly. What is still missing: there are no pictures of the cars; the auction is an app, not a hall you can enter; nobody brings a car, and the game's garages are not used yet.
- **State:** In testing. Passes its automatic code test. Its own test ran in the game on 2026-12-26: 397 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.8.2, new in 1.0.0
- **Ideas and data:** Own work. The prices are a rule of our own.

<details><summary>How it works</summary>

- *Forecourt:* 164 new cars in twelve classes. Pay at once or in daily instalments. Three missed ones and the car is fetched back.
- *Used cars* have a condition, miles and sometimes hidden faults. Look the car over, drive it for three minutes, ask why it is for sale, bargain twice.
- *Gavel:* three to six lots each day of the game. Name your limit and the app bids for you; you pay when you win. Sell your own cars there, with a reserve if you like.
- *The bidders* are twelve people who come again. What each would pay is fixed before the first bid. Ask them, bluff, or promise somebody the next lot. Some say less than they mean; empty words and broken promises are remembered.
- *Conch:* a made-up coin with news, a chart and limit orders. It goes up as much as down and each deal has a fee: on average you lose.
- *Larder:* food for the kitchen of *Needs*, snacks, drinks and bandages for your bag. A driver brings them and remembers a tip, or a box stands beside you. Baskets can be kept or ordered again by themselves.
- A new car waits for you at a dealer's after three minutes, an auction car at the pick-up place. *Show me the way* leads you there. A used one stands where you looked at it.
- *Your cars stay where you park them*, over nights, saves and restarts, with parts, paint and condition. The nearest three stand in the world. There is no marker unless you switch it on; the app names the part of town.
- *Theft* has its own switch: seldom, more at night and near gangs, never at your home. Report it in the app; the police find the car within three days, or the insurance pays. With *Police Supremacy* its police do the search.
- *Locator:* shows where your cars stand, but only those with a *tracker*. Newer and dearer models have one from the factory. A workshop fits one into the others: 6 % of the car's price, at least $4,000, or 11 % and at least $9,000 with an alarm.
- A stolen car with a tracker sends its place, unless the thief finds the tracker first. Fetch it yourself, or report it and the police have it the next day.
- A car in the water or out of reach can be *recovered* to a workshop for a fee. A wreck stays yours and can be put right. With *Economy* and an insured car you get a letter and choose: repair with a share of your own, or the payout, less what is open at the bank. At the spot you can call a tow truck (*City services*) and a cab home (*Rides*).
- A towed car stays locked until you pay, also when you come back later. A car lost in a *Street race* is off your list. *New, tested outside the game only.*

</details>

#### Shops and counters

Cash machines, fuel pumps, shops, the bank, hotels and hire cars get pages of our own, with people behind the counter who remember you. Over 800 rooms that the game only shows behind glass can be walked into.

- **Switch on:** *MODS › Library › Better Life › Shops and counters*
- **Needs:** *Map markers* on, it knows the places. *Car care* for fuel, charging and the wash, *Economy & money balancer* for loan, savings and bills, *SETTINGS › Labs*, experimental spawning for hire cars
- **Keys:** no key; a prompt where you stand still, and the arrow keys on the page
- **Connected:** 🟡 partly. What is still missing: weapon parts and selling your own guns; the game does not say which shop it is, so you may have to say it once.
- **State:** Passes its automatic code test. Its own test ran in the game on 2026-12-30: 857 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.11.2, new after 1.0.0
- **Ideas and data:** Own work. The names of the guns come from gta6-hash-database (MIT), what the game's functions are called comes from the GTA VI NativeDB (CC BY 4.0) and the readings of rage.tools.

<details><summary>How it works</summary>

- The kinds have a switch each: cash machine, fuel station, charging point, car wash, supermarket, snack bar, restaurant, bar, pharmacy, electronics shop, gun shop, pawn shop, bank counter, hotel desk, car rental. Off is the game's own menu, or nothing, as before. In a mission it is always the game's own. The rooms you walk into have one switch for all of them.
- *Which shop is it?* Over the game's own shop menu ours only comes where food and drink are sold, at a counter whose place we know. Clothes shops, gun shops and all others keep the game's menu. When it is wrong, choose *This is not right* on the page; it is remembered for that spot.
- *Fuel:* three grades, the sum runs while you fill, stop at any time, pay at the pump or inside. Driving off without paying is an offence. You can go back and settle it.
- *Shops:* the game's own goods and some of ours, opening hours, sold out, specials, stamp cards. What you eat there goes to *Needs*, the rest into your bag. Alcohol and medicine have rules you can switch off.
- *Rooms you walk into:* the game shows a furnished room behind many windows and doors and lets nobody in. At over 800 of them a key at the front takes you in, behind a dark moment. You walk between the furniture, somebody stands behind the counter, sometimes there are guests, and the key at the door leads out. With stars, in a mission or after a load you stand at the front again. Nothing in the game's files is changed: invisible blocks of the game hold you while you are near, and go when you leave. The game leaves these rooms dark by day, so there is light of our own while you are inside.
- *What is in there:* cafés, fast food, small shops, clothes (to look at, nothing is sold there yet), hair, tattoos, books, gifts, tools, electronics, pharmacies, supermarkets, jewellers, pawn shops and somebody who buys what has no papers; hotels, and flats and motel rooms you can take for the night.
- *Offices:* the counter shows what your other parts have for it. The driving school does the theory test (*Licence and wallet*), the insurance office the contracts of the bank (*Economy & money balancer*), a practice dresses wounds like a clinic (*Injuries*), a law firm has your court matters (*Record and court*), the job office the job board (*Work*), the estate agent the homes for sale (*Home and sleep*), the town office your letters (*City services*). Without that part the person at the desk says so.
- *Beside a real shop:* where a real counter of the game serves you, the small rooms of the same kind within 300 m step back. Small clothes shops, hairdressers and tattoo studios do so beside the game's own ones. The switch *Also beside a real shop of that kind* brings them back.
- *At a real counter* you are served while somebody works there: about 150 banks, shops and restaurants, nine souvenir shops, four hotel receptions, and the desks of the town hall, a lawyer, an insurance office and a job agency. On 2026-12-30 staff stood at nearly all that were tried; *Vetiver Minimarket* and the *Grayson Motel* had nobody.
- *On the map:* *Map markers* shows the rooms, with a legend and the name when you point at one.
- *People* have a name, a mood and a memory. Regulars pay a little less. Whoever is threatened or insulted serves you coldly or not at all, until you make up for it.
- *Gun shop:* asks *Gun permits* first when that part is on, and says why not. The *pawn shop* wants to know where a thing comes from.
- Whatever cannot be handed over is paid back.
- Prices are in `prices.txt` in the part's folder, with a rule for each kind of shop and part of town. It also says which of the game's goods lie in which shop. Where the rooms are is in `rooms.txt`, how each kind of room is laid out in `plans.txt`.
- The counters close in a storm. Hotels, pharmacies and machines stay open. *New, tested outside the game only.*

</details>

#### Hardcore

A harder game with a goal: one life, a rule book for all strict parts, and challenges.

- **Switch on:** *MODS › Library › Better Life › Hardcore*
- **Keys:** <kbd>Delete</kbd> Seatbelt on / off
- **Connected:** 🟢 yes. A crash without the seatbelt costs health; you are not thrown out of the car.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 108 checks passed, 0 failed. Its own test ran in the game on 2026-12-27: 204 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.7.2, first in 0.10.0
- **Ideas and data:** Own work, after the wishes of players in 2026.

<details><summary>How it works</summary>

- Makes the game harder and more real. Pick *Realistic* or *Hardcore* on its page.
- You heal slowly or not at all, get slow when badly hurt and run out of breath sooner. *Headshots kill.*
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
- **Connected:** 🟢 yes. *Stand as you feel* is off and not seen in the game yet.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 125 checks passed, 1 failed. The swaying view, which never showed before, is built anew: the mod turns the view a little itself, and in that run the picture moved two to three times as far as when calm. Only on foot. Its own test ran in the game on 2026-12-27: 207 checks passed, 1 failed. The one that failed: one of its three ways of walking was not the usual one. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.7.2, new in 1.0.0
- **Ideas and data:** Own work. The flags of a person come from the GTA VI data dumps of DurtyFree, what the game's functions do from the readings of rage.tools.

<details><summary>How it works</summary>

- In testing, new: *the picture shows how you are*, on from the start. Dark edges when you are badly hurt or bleed, a blur when you are dizzy, a haze when you are drunk, bluish when you freeze. One at a time, slowly, never over a scene, a mission or somebody else's look.
- Your state shows on your character and on the screen: sweat, wet clothes, a heartbeat when you are badly hurt.
- The *view sways* when you are out of breath, shivers when you are cold, and drifts when it is too hot or you are drunk. Only the strongest sign shows, and only on foot.
- With *Injuries* and *Needs* on, a hurt arm and frayed nerves make your aim unsteady.
- Every piece has its own switch on its page. Blood, the game's low-health look and the bleeding flag are in testing.

</details>

### The city

#### City traffic

Drivers answer your lights, mind you in their way and want accidents settled. Ambulance and police at an accident, parking tickets, sirens, rush hour, traffic events.

- **Switch on:** *MODS › Library › Better Life › City traffic*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the ambulance and the patrol car at an accident
- **Keys:** <kbd>Page Up</kbd> Flash the car ahead
- **Connected:** 🟡 partly. What is still missing: the other drivers cannot honk, the game has no function we know for it. A thief who is arrested is fetched by a patrol car of *City services* or led away on foot.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 198 checks passed, 0 failed. Its own test ran in the game on 2026-12-26: 362 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.12.0, new in 1.0.0
- **Ideas and data:** Own work. The idea of flashing at the car ahead comes from Nosee's Flash to pass.

<details><summary>How it works</summary>

- Press <kbd>Page Up</kbd> behind somebody: your lights flash at the car ahead. Some *speed up* or *move over*, some *brake* or get angry. Creep along in front of somebody and *they* flash at you.
- You hit a car? The driver gets out. *Stand by them*: pay, report it to the insurance, argue, or ask somebody who saw it. Or drive off and hope nobody noted your plate.
- Somebody is *hurt*? Stay with them: an ambulance and a patrol car drive up (in testing). If you leave, it is a hit and run.
- *Parking* (in testing): a car left standing in the road gets a ticket after ten minutes, and the third one in a week costs a point. Beside the road and in the car parks it is safe.
- *Cars wait behind me* (in testing, off at first): at a red light, a stop sign, a closed crossing or behind a car that stands, the drivers behind you do not honk and do not pull out, 40 s at most. Whether the game's own switch for it does that has not been measured yet.
- *Being towed* is off at first: your car then stands locked at the nearest car park until you pay. With *City services* a tow truck comes and takes it along (in testing).
- With a *siren* on, the cars ahead make way. *Rush hour* on the page (off at first) fills the streets by the time of day, and one part of town is worse than the rest: the news say why.
- *Traffic events:* a broken-down car, road rage, a hitchhiker, a car thief. They are marked on your map, the task is at the top.
- In testing: whoever is arrested wears *handcuffs you can see*, until they are taken off. This needs *SETTINGS › Labs*, experimental spawning.
- *A parked car* you hit hard: get out and leave a note under its wiper, or drive on. With people near, its owner and the police may write to you a day later. Leave a hurt driver behind, and it is four points, a charge when somebody saw it, and a letter. While a storm is over the city nobody quarrels about a scratch. *New, tested outside the game only.*
- In testing: *an accident of others* as a fifth traffic event. Get out and look: some are only shaken, some need a doctor, some are stuck, and one car in five smells of fuel. Pulling somebody out makes it worse, unless it burns. Drive past, and somebody else calls.

</details>

#### Street life

Things happen to people around you, and each part of town makes up its own mind about you.

- **Switch on:** *MODS › Library › Better Life › Street life*
- **Needs:** *SETTINGS › Labs*, experimental spawning for people who come back and a runaway dog
- **Keys:** no key yet: Say yes in an event, Start an event now
- **Connected:** 🟡 partly. What is still missing: most of what people say is text only, the voice has a greeting, a thank you and an insult. A thief who is arrested is fetched by a patrol car of *City services* or led away on foot.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 225 checks passed, 2 failed. Failed, both in one scene with a hungry stranger: the check answered one picture too early. It is mended. Its own test ran in the game on 2026-12-27: 502 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.12.1, first in 0.10.0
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
- *The street remembers:* on the next three days those who stand where you did something good or bad turn to you, film or wave, once a day. In a storm nobody makes music or proposes, but more people need help; around a stadium after a match it gets loud. The one whose purse you brought back may come and thank you. *New, tested outside the game only.*
- *Panic is catching:* somebody runs away from danger, and a few beside them run too, fewer the further off they stand. It ends by itself. Whom the game sent running, helpers, guards, gangs and people of the story are left alone. *New, tested outside the game only.*
- *Passers-by film you:* shots, a fight, a good deed or a long jump may end in a clip. Aim at whoever films, or walk up to them, and there is none. Otherwise people know you from it for some days: they wave, step aside, or ring the police once. Waiting and other clothes help. *New, tested outside the game only.*

</details>

#### People answer

Passers-by speak up, with the game's own voices, about what you do and what they see of you, and you can answer them.

- **Switch on:** *MODS › Library › Better Life › People answer*
- **Keys:** no key yet: My horn key, Answer them: choose what to say, Answer them: friendly, Answer them: cheeky
- **Connected:** 🟡 partly. What is still missing: the answers are text without a voice; whether the game's own horn key is read has not been seen in the game.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 42 checks passed, 0 failed. That was its first run in the game. Its own test ran in the game on 2026-12-26: 93 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.5.0, new in 1.0.0
- **Ideas and data:** Own work. How to ask the game for a recorded line was learned from VISE.

<details><summary>How it works</summary>

- Passers-by say something that fits: when you run into them, aim at them, save them, or when you are hurt, wanted or drive a fast car.
- They see more than that: your dog, new clothes, a mask, a car in pieces, what this part of town thinks of you, and what *City news* writes.
- They speak with the game's own voices. Where a voice has no such line, a short text stands beside the person.
- Answer them: give *Answer them: choose what to say* a key on the page. You have eight seconds: friendly, a joke, sorry, cheeky or cold. *Answer them: friendly* and *Answer them: cheeky* are keys of their own for those two.
- They remember you for a while: be rude or kind in the talk menu and meet them again.
- With *Conversations* on, the text beside a person fits who they are. Nobody made for the story says anything.
- It is rare on purpose. *How talkative* and *Pause after a remark* on the page change that, and each reason has its own switch.
- For the horn, set *My horn key* to the key you honk with.
- They notice blood, drink and dirt on you (with *Needs*). When somebody asks whether they may pet your dog, you can say yes. *New, tested outside the game only.*

</details>

#### Conversations

Talk to anybody in the street: they react to you, some become people you know, and some have a story to tell. Also plays written conversations for missions of your own.

- **Switch on:** *MODS › Library › Better Life › Conversations*
- **Needs:** *SETTINGS › Labs*, experimental spawning for people you know who come to an appointment
- **Keys:** a short right click with empty hands, then 1 to 9 · no key yet: Talk key, besides the right click, Talk through the car window
- **Connected:** 🟡 partly. What is still missing: new sentences are text, the voice says short recorded lines only; gestures while they speak are built, but off and not seen in the game yet.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 354 checks passed, 0 failed. People who ran away, fought back and raised their hands were seen working in it, and so were the answers, the time, the way to a place, nine postures, walking with you and the call to the police. The patrol car that takes somebody away did not come in that run, see [City services](#city-services). Its own test ran in the game on 2026-12-26: 484 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.7.0, new in 1.0.0
- **Ideas and data:** Own work. The names of the postures and how to ask for a recorded line were learned from VISE. Taking the line that fits the most of what is true is an idea Valve showed at GDC 2012.

<details><summary>How it works</summary>

- What people say fits who they are, the hour, the weather and what you did.
- Empty hands, look at somebody up to *four metres* away and click the right mouse button *briefly*. A wall, a closed door or a pane between you rules it out; a counter, a desk or a car does not. The game's own focus on them stays away, except for people of the story or of an event.
- Answer with 1 to 9, the arrows or the mouse; a sign › opens more answers. Walking away or a second right click ends it. In a mission everybody is left to the game.
- Whoever tells you their name is *known*: you meet them at their usual place at the same hour, or by appointment. They are in *Contacts* on the phone. Be kind and they walk with you or give you their number; insult them and some of them hit back.
- *Ask something*, then *Let me ask you something else*: rumours, work, or what worries them. Some have a *story*, told over three to five meetings.
- *Talk through the car window*: stop beside somebody and press the key you set.
- Somebody at the phone after a threat? You have *ten seconds* to talk to them again, or to leave.
- Ask for the way: with *Map markers* on, a real place nearby is named and the arrow leads you there.
- In police clothes there is *Police business*: papers, a witness, an arrest. The patrol car of *City services* takes them away. With that part off, nobody can be arrested in a talk.
- Your own lines go into *my_lines.txt* in the part's folder. For authors: *docs/lua-api.md*, Talking to people and Conversations, and the mod in *examples/small-mission*.
- In testing: whoever is arrested wears *handcuffs you can see*, until they are taken off. This needs *SETTINGS › Labs*, experimental spawning.
- Whoever *saw* what you did, good or bad, speaks to you about it for ten minutes. They also know of a storm, a holiday, payday, the match, your followers, and what the paper wrote about you once it knows your face. When somebody you know dies, the others speak of it for three days and their family writes. *New, tested outside the game only.*

</details>

#### Police Supremacy

The police do police work: they stop, fine and arrest, you and others, and they do not forget.

- **Switch on:** *MODS › Library › Better Life › Police Supremacy*
- **Needs:** *SETTINGS › Labs*, experimental spawning for checkpoints
- **Keys:** no key yet: Pay the witness
- **Connected:** 🟢 yes. Whoever is arrested is fetched by a patrol car of *City services* or led away on foot by the officer. Giving yourself up is a fine, or a sentence when *Prison* is on.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 237 checks passed, 1 failed. Failed: the police uniform from close up; the check was too strict and is mended. Your own arrest as a scene ran through on 2026-12-22, 2026-12-23 and 2026-12-24 (cuffs, the officer walks you to the patrol car, the ride, the station, a sentence; switched off on the way; running away). Its own test ran in the game on 2026-12-30: 89 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.19.2, new in 1.0.0
- **Ideas and data:** Own work. How to tell that the phone is out was learned from ViceTweaks, and what a few unnamed functions of the game answer from VISE. The idea of a stop with papers and a fine comes from Better Traffic Laws and PullMeOverRemade for GTA V.

<details><summary>How it works</summary>

- Speeding, a crash, the phone in your hand, alcohol or a *stolen car* count when an officer *sees* it. You are pulled over: stop and stay in the car.
- With *Traffic stop* on, the officer comes to your window and you can talk. Without it the check of papers, breath and seatbelt runs by itself. Then it is a warning or a *fine*.
- Everything goes into your *record*: what, where, and who saw it. Small things are forgotten after seven days of the game, middle ones after twenty. The same again costs more. It is in *Documents* on your phone.
- What you do not pay brings two reminders, then a *warrant*: the next stop ends in an arrest. Pay on the page or on the phone, and it is gone. In testing: an arrest settles what you still owe as well. A *killing* is not settled with a short sentence after an arrest: while *Record and court* runs, it still goes before the court.
- Officers have names and know you again in their district.
- People who fight or steal cars near an officer are *arrested*. Only somebody who shoots is shot at. A patrol car of *City services* fetches them, or the officer leads them off on foot.
- In testing: whoever *attacks you* is arrested when an officer sees it, also when they run by then. *Fists* in self-defence are no deed; a weapon, or a blow for somebody who runs away, is one.
- No officer near? Then only a *witness* can call them, and that takes 12 seconds: aim at the red marker, or pay them. Nobody saw it: no stars.
- One or two stars? Put the gun away and *stand still* near an officer: a fine instead of a fight. With *Prison* on you are asked: the fine or a sentence. In your first five pursuits you are told how.
- In testing: *they wait at the hospital*. Shot down or dead with stars, you are looked after first. Once you stand outside on foot, an officer arrests you. Drive off before that and it stays an open matter. A switch turns it off.
- In testing: arrested in your car, you get out first. Take too long and you are taken out.
- In testing: *Arrest as a scene*, on from the start since 1.1. You give up or an officer takes hold of you, and it stands in for the game's own arrest screen. An officer cuffs you, another one walks you to the patrol car of *City services*, and it takes you to the police station of Hamlet. The whole way, a short part or none, and one key skips the rest. Run, shoot or get out, and the stars are back.
- In testing, off at first: *checkpoints at night* with lamps you see from afar, officers who also *chase others*, a whole *police uniform* that fools them, and *other clothes* that shake them off.
- In testing: whoever is arrested wears *handcuffs you can see*, until they are taken off. This needs *SETTINGS › Labs*, experimental spawning. With *Arrest as a scene* you wear them, too.
- With *Economy & money balancer* on, fines become bills; with *Licence and wallet* points go on your licence.
- In testing: the *register*: notes, record and convictions, each with the days it has left, what it does and *What can I do?*. The ways out are waiting, good conduct, a course, an appeal, sealing, a pardon or a bribe. If the others began and you stay, it is a note.
- One choice says how strict life is, for all parts: *relaxed*, *serious* or *strict*.
- In testing: a fine another part writes down is asked for once, and the page says what of it is still open. Did you break the rules while the part was off, *Record and court* hands its register over.
- In testing: report a *stolen car*, and within three days a letter says whether it was found. When the town meeting wants *more police*, checks are twice as many while that holds.
- In testing: *who began* counts. Hit back with your fists, and the stars that came with it go; the attacker is arrested. Was it more than fists, stay for 20 seconds: your stars wait, and it is only a note. Leave, and they are back.
- In testing: on duty with *Police duty* your uniform is a real one, and no officer sees through it.
- In testing: *a detective* asks about a middle or severe matter that is open, from the next day on, once for each. Admit it, say nothing, tell a story that is held against your record, or take a lawyer. Too little evidence, and the matter is gone.
- In testing, new: *the police remember you*. Your face, your clothes, your car, and whether a camera filmed you: they know it when the stars are gone, for hours or for days, by what you did. An officer who sees you compares, and then they are after you. The *Wanted widget* shows it with four symbols, also without a star; *Show what they know* hides them, and the police know it all the same.
- In testing, new: *masked and not recognised*, they only investigate: no court, no fine. Your own car leads to you, a stolen one does not. Traces and cameras can still give them your name. Every investigation ends: closed when nobody finds out, and in court after 3, 6 or 14 days at the latest when they know it was you, the longest after a killing.
- In testing, new: *something severe* takes its time. For days nothing may happen; then a detective asks, or they come to arrest you, up to three times. You can offer the detective money: very dear, and it seldom works.
- In testing: *officers ask what you saw* of a fight, a car theft or a crash near you, once a day at most. The truth helps, a lie can be found out.

</details>

#### Crime scene

Where something bad has happened the police close the place off: barriers, forensics, light at night, people who look on, and the press.

- **Switch on:** *MODS › Library › Better Life › Crime scene*
- **Needs:** *City services*, and *SETTINGS › Labs*, experimental spawning, for the officers and the barriers
- **Keys:** none
- **Connected:** 🟢 yes. *City services* sends the vehicles, *City news* prints what was found and said, *Record and court* hears the traces against you, and *Police duty* can call forensics.
- **State:** In testing. Passes its automatic code test. Its own test ran in the game on 2026-12-26: 172 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.2.2, new after 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- It begins when somebody was killed or badly hurt, a fire was set, or after a bad accident, as soon as the place is safe. *What you did yourself* is found later, when nobody looks for you any more.
- *Two officers* put barriers across the road on both sides. Cars slow down, stop and *turn back*. For an ambulance or a fire engine the officer opens the line.
- *Forensics* goes from trace to trace: a small yellow number at each, and what they find stands on your screen when you are near. At night there are *floodlights*.
- *Behind the tape* you are asked to go, twice. Then it costs a fine, and stepping onto the place itself costs more. On duty you may be there.
- People *stop and look*. Rarely one of them makes trouble: a relative, somebody with a camera, a drunk, or one who goes at an officer and is arrested.
- The second officer *asks somebody who saw it*, and that counts like a trace.
- Talk to *the officer* or ask people what happened. You can say what you saw, and when it was you, you can lie or say so.
- *The press* films from behind the tape and asks the officer, somebody who stood there, and you.
- Was it you, and you used a gun? *Pick up the cartridge cases* before anybody comes. A covered face helps against the camera, too.
- Go away and come back within eight hours of the game, and it is still closed. A day or two later there is a *result*: somebody is caught, known, or the file goes into a cupboard. Where somebody died, *candles* stand for three days.
- After a bad accident the road is closed without forensics, until everybody is helped.
- Every piece has a switch of its own, and three buttons on the page try it out.

</details>

#### Prison

After an arrest, if you say yes: a sentence in Hamlet with a real day in it, people who deal with you, bail at any time, and probation afterwards.

- **Switch on:** *MODS › Library › Better Life › Prison*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the people in the yard and the infirmary
- **Keys:** no key yet: Pay bail, The plan of the day
- **Connected:** 🟡 partly. What is still missing: the way into the cell block is a dark moment, and the infirmary is a furnished corner of a warehouse.
- **State:** Passes its automatic code test. A first stage. Complete run in the game on 2026-12-24, with the finished 1.0.0: 229 checks passed, 0 failed. It went through the whole course: station, yard, the six things to do, bail, a sentence served to its end, a death in custody and an arrest. The station stayed quiet for 30 seconds, and the yard gave no stars in 60. Nobody has played a sentence by hand yet. Its own test ran in the game on 2026-12-30: 157 checks passed, 0 failed. Hardly played by hand yet.
- **Version:** 0.14.2, new in 1.0.0
- **Ideas and data:** Own work. Places and times are our own measurements in the game. The names of the guns come from gta6-hash-database (MIT). The police stations are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- After an arrest you are asked whether you want to serve a sentence in *Hamlet*. Say no, and nothing happens. Give yourself up to *Police Supremacy*, and the choice is the sentence or the fine. *Record and court* can send you here, too. In testing: a sentence of the court you do not begin in time stays, with a warrant. Begin it late, or see the bondsman at the court.
- A day in there is ten real minutes, on the prison's own clock: *roll call, breakfast, work, yard, dinner, lock-up*. A short sentence begins shortly before the yard.
- Indoors is the *cell block of the game* itself: a cell with six beds and the day room beside the yard. Seen in the game on 2026-12-30. If it does not come, the hall of the police station stands in for it.
- Walk to a symbol and use it. *Work* has several steps, brings a wage and makes the sentence shorter. Good *conduct* does so as well.
- In the yard are a guard and two of four inmates. The *bully* may ask for money: call the guard, pay, stand firm or walk away. Weapons and fights raise the *alarm*. One call a day, and with a longer sentence a visit.
- *Pay bail* ends it at any time, except after a killing (in testing). You are asked first, and it is real money.
- While you serve, *Never wanted* and *Police ignore you* are on, and afterwards as they were before.
- If you die in there, the game does what it always does and takes what it always takes. Then you wake up in the *infirmary*, and the sentence goes on.
- After ten minutes or more, or a sentence of the court, there is *probation*: report twice at a police station, no weapon in front of officers, one evening at home. A second breach goes to court. You can end it on the page.
- In testing, off at first: *ways out of the prison*, *more people in the yard*, and *an old enemy* who looks for you.
- *Stop it* always takes you back to where you were, at once. So does switching this part off. *Try it* shows all of it without an arrest, and bail is free then.
- In testing: a *probation officer* with a name, two talks, help with finding work and an ear for lies. A *fresh start* with three firms, a parcel and a room. The *bail office* gives three more days, and up to 15 minutes can be served as *day release*, but not for a killing.
- In testing: a sentence begins with the *intake* in the real rooms of the police station of Hamlet. If the game does not let you in, it begins in the hall.
- After the intake an officer walks you into one of the *cells* of the station, the gate shuts, and you sit there until the van leaves. The time counts. *A cell in the station first* switches it off.
- Whoever you hit in there costs you time: 30 seconds more for an inmate, a minute and an entry in your file for a guard, five minutes at most. And you stay in your cell for the rest of the day.
- In testing: at the intake your *weapons* are written down. They stay in your bag, only your hands are empty meanwhile, and at the end you hear that they are yours again.
- In testing: brought in by a patrol car, nobody goes for you while you decide in the hall between the sentence and the fine.

</details>

#### Record and court

What you do gets a date, a lawyer and a verdict, and it stays in your hands until the end.

- **Switch on:** *MODS › Library › Better Life › Record and court*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the witness
- **Keys:** none
- **Connected:** 🟡 partly. What is still missing: the hearing is four questions. You report for it at the real information desk of the Anglin Courthouse, there is no trial to watch.
- **State:** In testing. Passes its automatic code test. Short run in the game on 2026-12-24, with the version of 1.0.0: 78 checks passed, 0 failed. Its own test ran in the game on 2026-12-30: 131 checks passed, 0 failed. Hardly played by hand yet.
- **Version:** 0.9.0, new in 1.0.0
- **Ideas and data:** Own work. The courthouses and law firms are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- A *middle* or *severe* offence, or the third small one within five days of the game, brings a *summons* by mail. It is in *Documents* on your phone.
- The paper shows the *chance of a conviction* and everything it is made of. What you do before the hearing changes it.
- Hire a *lawyer* at a law firm or by phone, pay the *damage*, or talk to the *witness* near the place where it happened. A bribe comes out every third time.
- A photo shows you? Take a *photo of the place* with *Photo mode*, or keep the diary of *Planner*.
- Be at the courthouse *in time*, clean and with no gun in your hand. The hearing is four short questions.
- No time? Pay to bring it *forward*, or let it be decided *in writing* without you.
- The verdict: free, a fine, community service (*City jobs*), probation, a driving ban, a course (*Traffic rules*) or prison (*Prison*). *Not guilty* brings your fine back.
- In testing, new: *something severe* is one of three. A crime costs 5 % of the money you have, a killing 15 %, several dead or an officer 25 %, at least $5,000, $10,000 or $20,000, in three parts. With *Prison* a few minutes come with it, never more than ten at a stretch. *Highest fine* sets the most it may come to, $250,000 at first.
- In testing, new: *probation* is the longer part of it: 6 days, 15 after a killing, 25 after the worst. Convicted again before it is over, you serve the *rest* of the last sentence as well, once: a few minutes more, or a second fine without *Prison*. A small matter does not count, and an appeal you win lifts it.
- In testing, new: what threatens you is shown before the hearing, on the paper in *Documents*, on the page and in the first question.
- A small fine you find unfair? *Appeal* within seven days.
- *Try it: a hearing now* has no consequences.
- In testing: *appeals* within seven days, *jury duty* where your vote counts, and *small claims* about wages or a damage. Without Police Supremacy the register is kept here.
- In testing: a fine you paid before counts towards the one of the court and is never asked for twice. *Not guilty* gives it back, and an open bill falls away.
- In testing: without *Police Supremacy* one pursuit is one matter here, too. On the holidays of *City rhythm* the counter is shut, the phone is not. While *Court office* runs, it has the small claims.
- *Your lawyer in person* (in testing): at a law firm they prepare one thing with you before the hearing: take the photo apart, write to the witness, settle the damage for a third less, or get an early date for half the price. They wait inside when the doors are open, else in front.
- In testing: a penalty order waits up to two days for the *detective*, and whoever admitted it pays 30 % less.

</details>

#### Court office

Somebody owes you money, or wants some from you: a letter, proof, a short hearing, and an end.

- **Switch on:** *MODS › Library › Better Life › Court office*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the other side at the door
- **Keys:** none
- **Connected:** 🟢 yes. *Homes* sends a deposit that was kept back, *Neighbours* a quarrel, *Licence and wallet* an order in your name; *City services* carries the letters and has the counter. Your mods can send a claim, too.
- **State:** In testing. Passes its automatic code test. Its own test ran in the game on 2026-12-26: 105 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.2.0, new after 1.0.0
- **Ideas and data:** Own work. The two courthouses are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- A letter says what it is about and by when to answer. By themselves come: a last wage that was never paid, a repair that did not hold, a dent. At most one in four days.
- Collect *proof*: write it down, take photos where it happened, ask an expert, or somebody who trusts you.
- A *registered demand* costs little, and some pay at once.
- *File it* at the courthouse between 9 and 16 for $30, or by phone for $45 and a day later. The other side may offer to settle at the door.
- The hearing is two or three decisions, in person or on the phone. The end is all of it, half of it or nothing.
- You owe something? Pay it, offer half, or let the court decide. What you cannot pay at once goes in *four parts*. Without a word from you it is decided without you.
- All of it is in *Documents* on your phone, *Small claims*. It is no crime and never comes into the register.

</details>

#### Traffic stop

A patrol car stops you, the officer comes to your window, and what you answer matters.

- **Switch on:** *MODS › Library › Better Life › Traffic stop*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** no key yet: Stop this
- **Connected:** 🟢 yes. *Police Supremacy* and *Traffic rules* hand their stops over to it. The contract of a car just bought counts for three days. Whether your lights are on cannot be read, so nobody asks about them.
- **State:** In testing. Passes its automatic code test. Its own test ran in the game on 2026-12-30: 157 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.8.3, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- An officer saw you speed, or they only want to see your papers. A patrol car comes up behind you with its light on: pull over to the right and stop. Slow down and you get more time.
- Stay in the car. One officer walks to your window, the other one waits by the patrol car.
- Be polite, joke, argue or say nothing. The panel shows how much patience is left. Calm officers forgive more, strict ones do not laugh, new ones overlook things, tired ones want to go home. They *remember you* for weeks: a lie, a warning, a good word.
- They look at your licence, registration and insurance, at tyres, windows and the seatbelt. Sometimes there is a breath test, sometimes they ask to look into the car. You may say no.
- No valid licence: first a fine and a day of the game to show one, then the car stays where it is, the third time you are arrested.
- In testing: whoever arrests you stays with you until the car of the station is there. Run away from that, and it is two stars.
- Too much to drink or a stolen car: you do not drive on. The car stays yours and is marked on the map. Drive it off before the reason is gone, and the next patrol knows: $200 and two points. Afterwards you are offered a cab (*Rides*), or your *Partner* takes the wheel. When it stands in the way it is put beside the road, by a tow truck with *City services*.
- You can offer money. Few take it, and when one does not, it gets dearer.
- Do not stop and you get one more warning, then it is on your record. A star only comes when you switch on *Driving off brings a star*.
- *Stop this* ends it at any time, and nothing comes of it. *Test: a general check* shows you one at once.
- Off at first: checkpoints at the side of the road.
- A ticket is paid at once, its *points wait* until the next game day is over. *Object* to it in the phone's Documents, or cheaper at a counter of *City services*. What you said at the window counts.
- With a *suspended* licence the car stays at once. A broken window costs less if you have it mended and show the car within a day.
- In testing: with something in your register they look into the car more often, a second officer stays beside it, and warnings get rarer. Armed people in your car? Then they ask you, too.
- When you let them look into the car, they find what other mods have hidden there. *New, tested outside the game only.*

</details>

#### Traffic rules

The road's own speed limit on the screen, offences with points, speed cameras, and a mark for how you drive.

- **Switch on:** *MODS › Library › Better Life › Traffic rules*
- **Keys:** none
- **Connected:** 🟢 yes. *Police Supremacy* and *Traffic stop* pull you over, *Licence and wallet* and *Economy & money balancer* keep the points, *Record and court* can order the course, *Cruise control* takes the limit.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 93 checks passed, 0 failed. The road's own speed limit and the game's six counters were confirmed in the game on 2026-12-22. Its own test ran in the game on 2026-12-27: 217 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.9.0, new in 1.0.0
- **Ideas and data:** Own work. What the game's functions are called comes from the GTA VI NativeDB (CC BY 4.0) and the readings of rage.tools. The places of the cameras are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- Roads have their own *speed limit*: the game knows it, and this part shows it on the screen.
- Speeding, a red light, the pavement, driving against the traffic, hitting a car or a person and driving drunk are offences. An *officer has to see it*.
- *Traffic stop* sends the officer to your window. Without it *Police Supremacy* pulls you over, and without both you get a ticket.
- *Speed cameras*: thirty stand in the same places, three move every day. A flash, and an hour or two of the game later a *letter* with the fine and the points.
- Seven clean days of the game take *three points* off. The *driving course* on the page takes four: emergency stop, keep the limit, drive backwards.
- *How you drive* is a mark from 0 to 100. With a good one the fines by letter cost less, with a bad one more.
- Every offence has its own switch on the part's page. In testing, off at first: turning without an indicator.
- The points of a ticket wait. You can object for $40 on the phone or $15 at a counter; the page shows how good your chances are. If the ticket falls, the fine comes back.
- With *Economy* a ticket also names a car that is not registered or not insured, once a game day.
- Jason and Lucia have points of their own.
- *Turning without an indicator* is off at first. It needs the indicators of *Car care* on two keys. *New, tested outside the game only.*

</details>

#### City rhythm

Streets follow the clock, the weekday, the rain and the kind of place: empty at night, busy at rush hour, lively on the beach, full around a match.

- **Switch on:** *MODS › Library › Better Life › City rhythm*
- **Keys:** none
- **Connected:** 🟡 partly. What is still missing: the shops keep their usual hours on a holiday; only offices, courts and steady jobs know it.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 36 checks passed, 1 failed. Failed: *the streets empty slowly*. That check counts pictures instead of time and fails by itself when the frame rate is low, so it says little about the mod. Its own test ran in the game on 2026-12-26: 101 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.6.1, new in 1.0.0
- **Ideas and data:** Own work. The parts of town and what kind each is are our own list; the shopping centres and the stadiums are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0). What the game's functions for crowds do comes from the readings of rage.tools.

<details><summary>How it works</summary>

- The streets follow the clock, the weather and the kind of place: empty at four in the morning, busy at rush hour, quiet in the rain, lively on the beach at night, dead at a shopping centre after closing time.
- At the *weekend* the night ends two hours later and the beach is full by day, while the offices are half empty (in testing).
- On some days there is a *match* in a stadium or a *market* at a shopping centre. Around it the streets stay full; the page and the news say where (in testing).
- It only thins people and traffic out, never adds to what the game puts there.
- The city has a *year* of eight weeks: four holidays with double pay, a payday every second Friday, *race week*, *music week* and *storm season*. The page says what day it is (in testing).
- *Work for nothing*, on its page and in the phone's contacts: the food bank, the animal shelter or the beach, between nine and five. Go to the place and press *Lend a hand*. After three times they give their word for you, before a judge, too.
- When the *town meeting* wants fewer cars, a fifth of them stay at home.
- With a storm warning the streets get emptier, and in the storm hardly anybody is left (with *Storm season*). *New, tested outside the game only.*

</details>

#### Two lives

Jason and Lucia each have a day, a purse and a name of their own, and can do each other a favour.

- **Switch on:** *MODS › Library › Better Life › Two lives*
- **Needs:** *Map markers* and *SETTINGS › Labs*, experimental spawning, for meeting the other one in the city
- **Keys:** none
- **Connected:** 🟡 partly. What is still missing: the day of the one you do not play is told in three lines; meeting them in the city is off at first and not seen in the game yet; how you change between the two is up to the game.
- **State:** In testing. Passes its automatic code test. Its own test ran in the game on 2026-12-26: 96 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.4.0, new after 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- When you change to the other one, three lines tell what they did meanwhile.
- Ask for a *favour* in *Contacts* or on the page: money, groceries, a parcel with bandages, or a word before a judge.
- It is real money: what one gives is missing in the other's pocket the next time you play them.
- Ask too often and give nothing back, and the answer is no. Now and then the other one asks you.
- Each has a name of their own in the city, from what you did as them.
- In testing, off at first: *The other one is out in the city*. They are at a real place for the hour. Ask *Where are you?*, talk, take them along or give them a lift. Never in a mission or with the police after you.

</details>

#### Casino night

A casino hall of our own: blackjack, roulette, slot machines, poker and small games, with the game's money, true odds and a limit that holds.

- **Switch on:** *MODS › Library › Better Life › Casino night*
- **Needs:** nothing
- **Keys:** none
- **Connected:** 🟢 yes. The hall is a page on the screen; the rooms of the casinos and their games are the game's own and stay untouched.
- **State:** In testing. Passes its automatic code test. Its own test ran in the game on 2026-12-26: 314 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.4.0, new after 1.0.0
- **Ideas and data:** Own work. The places are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- Off until you switch it on. No link to anything outside, no real money, no real casino.
- Stand still in front of one of the three casinos between 18:00 and 4:00.
- You set the most you can lose in a day, for Jason and Lucia together. Lower counts at once, higher from the next day of the game, never while you play.
- *Stop for today* and *Stop for seven days* cannot be taken back.
- Blackjack: three tables with other stakes, guests beside you who get cards from the same shoe. Roulette: the wheel turns, 49 fields for your chips, *Same again*. Three slot machines with one, five and three lines. Hold'em with fixed bets against three guests, and video poker. Dice, higher or lower, a coin, a scratch card and a wheel of fortune.
- Nothing is weighed. Blackjack keeps about 0.5 %, played by the book; roulette 2.7 % with one zero; the machines 4 to 6 %; the small games 2.5 to 5.6 %. A test counts every way a machine can stop and plays the rest hundreds of thousands of times.
- The result is known before anything moves. *Show it now* jumps to it, and *Look and speed* can make everything still.
- Your numbers, your longest streak, messages, ten dollars in chips a night on the house. Levels come from rounds, not from money, and only bring colours.
- Dana deals, and three guests have a story each. What you answer has consequences.
- After a big win at night the doorman offers you a cab home (with *Rides*). On foot a mugger may have seen it (with *Street life*), and he asks for more. *New, tested outside the game only.*

</details>

#### Your channel

You become known for what you really did in the city. All of it is made up, nothing goes online.

- **Switch on:** *MODS › Library › Better Life › Your channel*
- **Needs:** nothing
- **Keys:** none
- **Connected:** 🟢 yes. It is a page in the *Browser* of the phone and in the menu; there is no film to see.
- **State:** In testing. Passes its automatic code test. Its own test ran in the game on 2026-12-26: 110 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.3.0, new after 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- A chase you got out of, a long jump, a race won, somebody saved, a good picture: it waits for two days, and you decide whether and how to post it.
- As it was, a bit bigger, or with the credit for others. Whoever exaggerates is found out one day.
- Sponsors pay well and want something silly for it. Whoever breaks the deal pays the advance back.
- Waves of anger last for days. What helps depends on whether they are right.
- Pia, who has followed you from the start, asks for advice. People in the street speak to you, at most one in ten minutes.
- With *Police Supremacy* or *Record and court* the police reads along. This can be switched off.
- Fans and angry people stop and turn to you, and a fan poses for the picture. The bigger your channel, the more people in *Conversations* know you. *New, tested outside the game only.*

</details>

#### Stamp book

Stamps for 44 sights, eight round trips, and tours you lead with guests who all want something.

- **Switch on:** *MODS › Library › Better Life › Stamp book*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the guests
- **Keys:** none
- **Connected:** 🟢 yes. What the guests say is text, without a voice.
- **State:** In testing. Passes its automatic code test. Its own test ran in the game on 2026-12-30: 68 checks passed, 0 failed. Hardly played by hand yet.
- **Version:** 0.2.1, new after 1.0.0
- **Ideas and data:** Own work. The places are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- It was called *Passport* until now. Your stamps and your rank stay. The real passport is in *Licence and wallet*.
- Get out near a sight and stand still for a moment: a stamp. A full round trip brings a small sum, once.
- Lead a tour on a trip you know: up to three guests get into your car. What they want they do not say outright.
- At each stop you tell them the truth or something nicer. A bag that was left behind and a cousin's souvenir shop ask for a decision.
- Stars and five ranks. With *Work* tours stand on its board. The pay lies in the range of other work.
- Calling it off costs a cab. A mission ends a tour for nothing.

</details>

#### First week

A way into Better Life: seven parts, one a day, each with a small task.

- **Start from the beginning:** its row is on the page of Better Life, and the setup offers it too. You begin without identity card, account, licence, home and papers for a car, and get them one after the other. A part that belongs to a step you have not reached yet waits: no bill, no letter, no notice. The app *Next steps* on your phone says what comes next. A step can be left out, and the start can be ended at any time. What you had in Better Life before is kept aside and can come back. Money, cars, homes and story of the game are not touched. In testing.
- **Switch on:** *MODS › Library › Better Life › First week*
- **Keys:** none
- **Connected:** 🟡 partly. What is still missing: it knows seven parts; all others are switched on by hand as before.
- **State:** In testing. Passes its automatic code test. Its own test ran in the game on 2026-12-26: 40 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.2.0, new after 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- In the morning a card says what today is about. *Show me* switches the part on, *Not today* moves it to the end, once.
- The next morning you decide: *keep* it, *later* or *never*. Whatever was on before stays on.
- *End the week* on its page skips all the rest with one click.
- The other way in, *Start from the beginning*, is on the page of *Better Life*: card, account, licence and the rest one after the other.

</details>

#### City news

The city talks about what really happened: a page in your phone's browser, fed by all the other mods.

- **Switch on:** *MODS › Library › Better Life › City news*
- **Keys:** none
- **Connected:** 🟢 yes. An interview is a panel, a call, or somebody at your door.
- **State:** In testing. Passes its automatic code test. Its own test ran in the game on 2026-12-26: 279 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.7.1, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- On your phone: *Browser*, then *City news*. The page in the menu shows the same.
- Up to five stories a day of the game, the weightiest first. What *nobody saw* is not in the paper, and nothing is made up.
- At first you are *somebody*. Then they know your car, then what you wear, in the end your name. Quiet days let them forget.
- An *interview*, once a day: the calm way lifts your name in that part of town, the loud way makes you known.
- A bad story can disappear for money, once in three days. A story that is *wrong* can be corrected for nothing.
- The *tip of the day* is true: a job somebody offers now, or something for sale.
- The weather is written in the morning, and written anew when the sky turns for longer than an hour.
- **Stories that go on** (in testing): a crime, a fire, a storm or a match has one place in the paper and grows: what is known, a day later what forensics found and what people said, then an arrest or silence, a week later one more line.
- **Two papers** tell it: the *Leonida Observer* is sober, *Vice Flash* is loud. Open a headline and read both, day by day. Every third crime is wrong in one thing on the first day and put right on the next.
- *Ines Calder* and *Rocco Vane* write about you. They ring, they are in your contacts, and rarely one of them walks up to you at your home. What you say is printed; a lie comes back when the traces say something else.
- They pay for a good picture of the place, taken with *Photo mode*, and for something you did that nobody saw. A threat is printed, too.
- After something bad a part of town is afraid for some days (event `mood_of_area`), and three cases of a kind get a name.

</details>

#### Storm season

Bad weather matters: a warning, windows to secure, people who need help, and a bill afterwards.

- **Switch on:** *MODS › Library › Better Life › Storm season*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the people who need help
- **Keys:** none
- **Connected:** 🟡 partly. What is still missing: sandbags, boards and rubbish as real things are off and not seen in the game yet; broken windows cannot be seen.
- **State:** In testing. Passes its automatic code test. Its own test ran in the game on 2026-12-26: 258 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.8.1, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- This part never changes the weather; it waits for the storms the game brings. *It begins with* says which weather counts.
- A *storm warning* gives you about two minutes. Go to the door of your homes and shops and *secure the windows*, or call *Storm repairs* on the phone.
- Every minute of the storm costs money where the windows are open. Secured places are nearly safe.
- Out there people need help: boards, sandbags, a way to a dry place. They are marked on the map.
- Afterwards repair the damage at the door yourself for less. After two days a builder does it and sends the bill.
- For a while there is the job *Clean up after the storm* on the board of *Work*.
- *Storm drill* on the page shows it all, without damage.
- *Chase the storm* with a wind meter: measure from 600 m on, not nearer than 150 m. When it turns you have 25 seconds. The weather office or the television pays for numbers and pictures. The game does not say where a storm is strongest; the place on the map is ours.
- *The streets*, in testing, five switches, all off at first: people hurry home, emptier streets, branches and rubbish afterwards, a closed lane, and neighbours who clear up and whom you can help. While *City rhythm* runs it decides how many people and cars there are.
- Whom you helped in the storm is somebody you know afterwards (with *Conversations*).

</details>

#### Hospital

Hurt? An ambulance comes, two medics look after you, and a doctor treats you at one of twelve hospitals.

- **Switch on:** *MODS › Library › Better Life › Hospital*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** none
- **Connected:** 🟡 partly. What is still missing: ten of the twelve hospitals have no rooms in the game and share one hall; bed, drip and wheelchair are off and not seen in the game yet.
- **State:** In testing. Passes its automatic code test. Its own test ran in the game on 2026-12-30: 83 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.9.8, new in 1.0.0
- **Ideas and data:** Own work. The positions are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0).

<details><summary>How it works</summary>

- *Call an ambulance* on the mod's page or on the phone. A driver and two medics come, walk over and look after you. Stand still meanwhile.
- Then choose: *ride with them* in the back, be *there at once*, or stay. During the ride one key takes you there or lets you out. In testing: the people with you wait meanwhile and come to you afterwards.
- At the hospital the doctor asks: *examination* (a quick look or an X-ray), *treatment* (dressings, full treatment, or a night in bed) and what you take home. Every answer shows its price, and time passes.
- *Break it off* whenever you like. Only what was done is on the bill, and an examination counts for two more days.
- With *Economy & money balancer* a health insurance pays its part. Without it you pay from your wallet, and what is missing is written off.
- Somebody lies hurt? *Get them to a hospital*: by ambulance, or in your own car. It costs nothing, and you can *visit* them for three days.
- Twelve hospitals are *red markers* on the map (with *Injuries* on, its clinics are the same places).
- In testing: the doctor sees you *inside*, at all twelve. The ambulance and the short way end in the hall, and at the entrance one key takes you in. Vice City Hospital you may simply walk into. Others may be before you: wait your turn, or pay to be seen at once. Badly hurt, you go first.
- *St. Vitus:* you walk in through its own sliding doors. They are unlocked while you are near on foot and locked again when you are gone. The ambulance still takes the short way. Walked through in the game on 2026-12-30. Should the game refuse to unlock them, two leaves of ours stand in for them until you are gone; the game's own always come back.
- Ten hospitals have no rooms in the game. They use the hall of St. Vitus, so the map shows you there meanwhile. You come out where you went in. When it does not work, the doctor sees you outside.
- In testing: after dying you *wake up in hospital*. $300, and a short check. Not in missions, not in prison. A switch turns it off. With *Injuries* on you are brought here instead of to its clinic, and its bill is the only one.
- In testing: *the way back*. Your car waits where they picked you up. Outside again you are asked: a cab there (*Rides*) or the way on the map (*Map markers*).
- In testing: whoever you bring in your own car or by ambulance comes *into the hall* with you. The doctor asks what you saw, and they stay there until you are gone. When it does not work, they are handed over at the entrance.
- In testing: somebody could not be saved? The next day the hospital writes to you, and you can answer the family or send flowers.
- In testing: badly hurt while the medics look after somebody else, you go first.
- In testing: *somebody stays on the line*. How long the ambulance takes depends on the hour, a storm and other calls, and is said. A voice tells you what to do until then, and doing it helps.
- In testing: *the long way through*. The desk sorts who comes first, the examination may find more than you see, and an operation needs your yes. What you tell the doctor makes it safer. Leaving too early comes back to you hours later. There are no wards in the game: a night is a dark screen with a few words.
- In testing: *what comes after*. A sick note, tablets every twelve hours, a check-up that asks for them, a cast for three days, and donating blood every five days.
- In testing: at an incident of *City services* the medics wait until it is safe, and they notice when you helped before they came.

</details>

#### City services

The public side of the city: ambulance, fire service, patrol car, a real bus, counters with somebody at them, lost property, and crimes you can report.

- **Switch on:** *MODS › Library › Better Life › City services*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the vehicles and people
- **Keys:** none
- **Connected:** 🟡 partly. What is still missing: no water comes from the firefighters' hose; the railway is a dark screen.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 205 checks passed, 4 failed. Failed: the patrol car that takes somebody away did not come. It started 186 m away beside a divided road, got stuck twice and gave up; it has not been seen working since the test builds of 2026-12-22 and 2026-12-23. Seen working in that run: the ambulance came and helped, and the patrol car of your own arrest drove you to the station. The fire engine with its crew came and put the fire out in a later run the same day. Its own test ran in the game on 2026-12-28: 575 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.13.0, new in 1.0.0
- **Ideas and data:** Own work. What makes up a siren with its lights, how the vehicles look and the hose are findings of HelpMe, LPDFR and VI-MP.

<details><summary>How it works</summary>

- The city on your phone: press *K* and open *City*. Without *Phone apps* the same is on the mod's page.
- *Ambulance:* two paramedics drive to you: stand still. A health insurance pays its part of the price. When a wound needs a clinic they offer to take you there. With *Hospital* on, that part takes over from there.
- *Fire service:* comes when something burns near you, or when you call it. It costs nothing.
- *Patrol car:* it fetches people who were arrested, one car at a time, and you when you give yourself up and *Arrest as a scene* is on in *Police Supremacy*. When the game arrests you by itself during that scene and takes money for it, the money goes back into your account. In testing: free again in Hamlet you are asked how you get back, by cab or on your own.
- *Report a crime* (in testing): fight, shots, theft, fire or somebody hurt. A patrol car comes and the officer asks once more. The line at the top says how far the car is, and for somebody hurt an ambulance comes as well. The result is in your mail the next day. Only what really happened near you in the last two minutes counts: a false report is fined, unless you take it back.
- *Counters* (in testing): outside the open town hall, tax office and police station somebody stands with a clipboard. Take a number and wait until it is called. The clerks have names and tempers and *remember you*: a friendly word helps, a number you walk away from does not. A day pass costs less there than on the phone.
- *Lost property:* hand in at a counter what you found and do not want to keep. The owner may leave a reward. After three days without one it is yours.
- *Bus and rail:* stand within 120 m of a station and choose where to. A bus drives up (in testing): get on, and one key skips the rest of the way. When none comes, the picture goes dark for a moment and the clock moves on.
- *Vehicles for the other mods* (in testing): a tow truck, a mechanic, a delivery or a debt collector drives up when another mod asks.
- *Tow service* (in testing, not seen in the game yet): on the page *Tow service* of the City app a truck hooks your car up and drives off with it, to the nearest garage or to your home. Ride along, take a cab, or stay. A garage mends it for $250 more, and it is ready an hour and a half later; you can wait there. The way costs $120 and $40 for each kilometre, more for a large car. A car insurance pays all but $50. When the hook does not hold, the car is fetched later, when nobody looks.
- *Somebody else's car* is towed only when it has broken down. It costs you nothing: the control room asks whether anybody is hurt. Stolen cars are not towed.
- *After an accident* the police have broken cars taken off the road before they leave: two by truck, the others when nobody looks. Your own is never touched. *Your car is towed when you are arrested* is off at first: then a car that stood in the road waits locked at the police station until you pay $180.
- Without experimental spawning all of it goes the short way. Stations and offices come from the part *Map markers*: switch it on.
- *What you need an office for* (in testing) is done at that counter: register a shop or a car, a licence for alcohol, object to a ticket, instalments, the audit. Each part says what it needs; the most urgent comes first.
- *Your address* (in testing) makes you a resident: then there is a *week pass* for bus and rail. A *permit for camping* and an objection to a bill of the city are there as well. The same on the phone, dearer.
- In testing: a *new name*, a permit for a *street stall*, and at the *court office* what stands in your register and what you can do about it, up to a *pardon*. All of it also by phone, dearer or slower.
- In testing: the *post office*. Letters of all parts go through one place, and a day to answer by stands in the planner. A registered letter waits for five days, or is read out on the phone for $9.
- In testing: the *town meeting* every ten days. Go and speak between 17 and 21, or vote in writing. The result holds for ten days: half fare, stalls without a fee, bars that close at midnight, fewer cars, lower rents.
- Offices are *closed on holidays*. The phone never is.
- In testing: at the counter of the police station of *Hamlet* you can go in and report a crime to an officer at the desk. No patrol car comes then.
- In testing: *several services at one place*. After an accident, a fire or an attack, police, fire service and medics know of each other: the police make it safe, the fire service puts it out and frees whoever is stuck, then the medics take the worst one first. When you are on duty yourself, that part is yours, and the city sends its own only when you do not come.
- In testing: *an emergency call for somebody else*. The control room asks what happened, how many are hurt and whether it is dangerous. Say it wrong, and the wrong ones come first. A false alarm is a warning once, then $150.
- The crew of the fire engine works in an order: one looks and keeps people back, the other puts the fire out. They ask you what burnt first and whether somebody is in the car, and a wrong answer costs them time. A fire you lit in front of others is an offence, a second false alarm too (in testing, not seen in the game yet).
- In testing: two officers can close a place off, forensics and the press come in vehicles of their own. They are asked for by *Crime scene* and other mods.

</details>

### Driving

#### Cruise control

Numpad 9 holds the speed you drive at, numpad + and - change it; brake and it is off. It can keep to the limit and keep its distance, too.

- **Switch on:** *MODS › Library › Better Life › Cruise control* (on as soon as Better Life is on)
- **Keys:** <kbd>Num 9</kbd> Cruise control on / off · <kbd>Num +</kbd> Faster · <kbd>Num -</kbd> Slower · no key yet: Resume
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 88 checks passed, 0 failed. Its own test ran in the game on 2026-12-26: 127 checks passed, 0 failed. Hardly played by hand yet.
- **Version:** 0.6.0, in VINCØ since 0.9.0
- **Ideas and data:** Own work. The idea, and the function of the game that sets the speed, come from VISE's example of a cruise control.

<details><summary>How it works</summary>

- Get into a car, drive, and press <kbd>Num 9</kbd>: the car holds this speed. <kbd>Num +</kbd> and <kbd>Num -</kbd> change it. How much one press is, you set on its page.
- It works from *20 kph* on, up to 290 kph, and says so when you are too slow.
- Want to overtake? Press the gas: it lets you, and comes back to the set speed when you let go.
- The brake, the handbrake, leaving the car, a crash or an engine that stops switches it off, at once. *Resume* takes the last speed up again.
- *Keep to the limit of the road* (in testing, off at first): never faster than the road allows, with a margin of your choice.
- *Keep a distance to the car ahead* (in testing, off at first): slows down behind a slower car, to a standstill if it stops. It does not see around bends: keep your foot near the brake.
- The *speed limiter* works the other way round: you drive, but never faster than the set speed. It rests during a mission.

</details>

#### Car care

A car uses fuel, gets dirty and wears out, and it remembers what it has been through. Fuel stations, 41 workshops, a mechanic who comes to you, a can, a car wash, indicators.

- **Switch on:** *MODS › Library › Better Life › Car care*
- **Needs:** *SETTINGS › Labs*, experimental spawning for the mechanic, with *City services* on
- **Keys:** no key yet: Fill up, or use a can, Roadside service, Indicator left, Indicator right, Hazard lights
- **Connected:** 🟡 partly. What is still missing: worn brakes brake as before until you switch on the new row, which nobody has seen in the game yet; a car without hazard lights of its own shows one side at a time.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 146 checks passed, 0 failed. A badly worn engine runs on. Its own test ran in the game on 2026-12-27: 318 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.9.2, new in 1.0.0
- **Ideas and data:** Own work. What the game's functions are called comes from the GTA VI NativeDB (CC BY 4.0) and the readings of rage.tools.

<details><summary>How it works</summary>

- The fuel gauge shows in the Mod meters widget and on the speedometer. Fill up at a fuel station (*Map markers* leads you there). Run dry on the way, and you fetch a can on foot, wait for the roadside service or ask somebody on the pavement. Switched off, a can is always at hand as before.
- A worn engine misfires and loses speed; worn tyres slide in the rain. Old oil and a flat battery make themselves known too (in testing).
- *Workshops* (in testing): stop at one of the 41 and choose: oil, brakes, battery, tyres, rain tyres, or everything. A cheap one leaves a little wear, a first-class one costs more.
- *Roadside service* (in testing): a mechanic drives up in a van and looks into the engine bay. Stay with the car; you pay when it is done. Without *City services* and experimental spawning it is done at once.
- *Its life:* distance, wear, crashes and services are written down for each car.
- *Hazard lights* (in testing) with a key or on the page. They stay on when you get out.
- In testing, each with a switch of its own, off at first: *worn brakes* brake worse, a worn-out engine *breaks down* on the way (look under the bonnet or call the roadside service), and a weak battery makes for *cold starts*.
- Indicators: give the two keys on the part's page a key of your choice. What counts, and how fast, is set there too.
- *A car on its roof or side* (in testing): stand beside the car you drove last when it lies still. Push it back on its wheels in a few seconds, if there is room on the other side and it is not too heavy, or have the roadside service do it for $100, $250 for something heavy. Not in a mission, in water or with the police after you. It has a switch of its own.
- A car from *Market apps* is as worn and as full as it was sold, and storms leave dirt; in a hurricane a branch can fall on a car left outside. *New, tested outside the game only.*

</details>

#### Route arrows

The GPS route as arrows on the road ahead, and the next turn in words.

- **Switch on:** *MODS › Library › Better Life › Route arrows*
- **Keys:** no key yet: Whole way / only near turns
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 50 checks passed, 0 failed. Seen in the game on 2026-12-20. Its own test ran in the game on 2026-12-26: 94 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.6.0, in VINCØ since 0.9.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- Set a waypoint on the map: glowing 3D arrows show the way *on the road* in front of you.
- They lie on your side of the road, up and down with it, and come and go softly. Some seconds before the *next turn* they light up; at the bottom it says left or right, the street and how far it is (in testing).
- Shortly before the goal you read what is there, whether it is usually open, and where you can park (in testing). This needs *Map markers*.
- The whole way or only near turns, how far ahead, shape, size, height and floating: all on its page.
- During missions the arrows rest. A switch on the page brings them back.
- A *mark* stands at the goal (in testing).
- *On your side of the road*, *Light up before a turn* and *A mark at the goal* each have a switch.

</details>

#### Car trade

Look at used cars, find what is wrong with them, put them right and sell them at a profit.

- **Switch on:** *MODS › Library › Better Life › Car trade*
- **Needs:** *SETTINGS › Labs*, experimental spawning
- **Keys:** none
- **Connected:** 🟢 yes. Buyers come to where the car stands.
- **State:** In testing. Passes its automatic code test. Short run in the game on 2026-12-24, with version 0.3.0: 100 checks passed, 0 failed. Its own test ran in the game on 2026-12-27: 231 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.6.1, new in 1.0.0
- **Ideas and data:** Own work. What a car is worth is our own rule, by its kind.

<details><summary>How it works</summary>

- Four ads a day, on the phone (*Browser, Used cars*) or on the mod's page. A sentence in the ad may be a hint.
- Go and look: car and seller wait by a road near you. There are five things to check and time for two.
- What you find speaks for you when you ask for less, and so does the reason why it is for sale. Ask twice in vain and they drive away.
- Who has sold to you before is easier to talk to. Drive off in a test car and that seller never sees you again.
- Do the papers not fit? Then the car is stolen: the police fetch it sooner or later, and it goes on your record.
- An expert finds every fault, the workshop puts right what you know of, and you wash it yourself.
- Put an ad in the paper: a low price brings three people, a high one only one. Say what is wrong and they take less off.
- *Hide a fault* and the buyer may complain a day or two later. Pay for the repair, take the car back, say you did not know, or turn them down and live with the talk.
- *Regulars* pay more, look less and expect 5 % off. That and honest words make a good name, and a good name brings more calls.
- Two cars at once, three days each. They stand where you bought them, then where you park them. After that a dealer takes a car for less than it is worth.

</details>

#### Car dealers

Somebody in front of ten car dealers who talks to you: advice, a test drive, bargaining, your old car in exchange, instalments, a warranty.

- **Switch on:** *MODS › Library › Better Life › Car dealers*
- **Needs:** *Market apps* on, it keeps the papers of your cars. *Map markers* for the places, *SETTINGS › Labs*, experimental spawning for the people and cars. Without the last two everything goes through the app *Showroom*
- **Keys:** none
- **Connected:** 🟡 partly. What is still missing: somebody waits inside only where a door is open and there is a safe place to stand, and the cars on their yards are the game's.
- **State:** In testing. Passes its automatic code test. Its own test ran in the game on 2026-12-26: 91 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.3.0, new after 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- Ten houses, each with a person, a way of dealing and a memory, from 9 to 20 o'clock.
- Ask for advice, look a car over, drive it for three minutes. Bought, it stands in front of the house and you drive it away.
- *Bargain* four ways; each shows its odds. The end of the month and tired people help.
- *Part exchange:* they see crashes and missed services when *Car care* is on.
- Pay at once, in 5, 10 or 20 instalments, or lease a new car and decide at the end. Three missed instalments and the car is fetched.
- The contract is in *Documents* and *Showroom*: temporary plate, warranty, sometimes a recall. A missed service ends the warranty.
- *Rudy* sells cheap cars and does not say everything. Bring somebody who knows engines, and have it in writing: at the small claims court paper counts.
- *Inside* (in testing): where the doors are open and there is a safe place to stand, they wait for you in the house. Else they stand in front, as before.

</details>

#### Speedometer and trip computer

Speed, distance, time and average at the wheel, and a logbook of your drives.

- **Switch on:** *MODS › Library › Better Life › Speedometer and trip computer* (on as soon as Better Life is on)
- **Keys:** none
- **Connected:** 🟢 yes. *Economy* counts the work drives for the tax, also one you change afterwards.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 30 checks passed, 0 failed. Its own test ran in the game on 2026-12-26: 62 checks passed, 0 failed. Hardly played by hand yet.
- **Version:** 0.6.0, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- Get in and drive somewhere. The speed shows from the first metre. *Set the trip to zero* and everything else about it is on its own page.
- *Logbook* (in testing): a minute after you got out, the drive is written down: from, to, distance, time. Drives under 200 m are left out.
- A drive during a job counts as *work*. On the page, or in the phone's Documents, you can say it yourself.
- *This car in all* adds up what you have driven with each model.
- The phone's Documents add up the last 7 days: all, work, and how much of the work is only your word. A drive for a job carries its name.
- Jason and Lucia have a logbook each.

</details>

### On the screen

#### Status display

Health, stamina, focus and your needs in one widget, or only what is missing.

- **Switch on:** *MODS › Library › Better Life › Status display* (on as soon as Better Life is on)
- **Keys:** none
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 23 checks passed, 0 failed. Its own test ran in the game on 2026-12-26: 39 checks passed, 0 failed. Hardly played by hand yet.
- **Version:** 0.6.0, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- Health, stamina, focus and your needs in one widget, with marks for what is bad or good.
- *Only what is missing* keeps the screen empty: a line appears for what stands under 35 %, and goes again when it is well.
- With it come *signs* for sore muscles or good shape, bad nerves and days on probation.
- Everything about it is set on its own page.
- How the menu's own rows stood is kept, so that they come back even after a crash.

</details>

#### Status effects

What your state does to you, with the reason, how long it lasts and what helps.

- **Switch on:** *MODS › Library › Better Life › Status effects* (on as soon as Better Life is on)
- **Keys:** none
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 128 checks passed, 0 failed. Its own test ran in the game on 2026-12-26: 164 checks passed, 0 failed. Hardly played by hand yet.
- **Version:** 0.8.0, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- What your state does to you: well fed, rested and hydrated help, hunger, thirst and tiredness cost you.
- With *Needs* on, *training*, coffee, fast food, a cold, a bad stomach, the heat and your nerves count as well.
- Its page lists every effect with its *cause*, how long it stays and *what helps*.
- Everything about it is set on its own page. *Test* there lets you try the effects.
- After a load and with a new character the effects are set again. In a mission nothing weakens you.
- Jason and Lucia are hungry each for themselves. Several effects at once are one message.

</details>

#### Weather display

The weather now and the time of day on screen, and what to do about it.

- **Switch on:** *MODS › Library › Better Life › Weather display* (on as soon as Better Life is on)
- **Keys:** none
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 26 checks passed, 0 failed. Its own test ran in the game on 2026-12-27: 62 checks passed, 0 failed. Hardly played by hand yet.
- **Version:** 0.8.0, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- The menu's weather card, or one simple line at a place you choose.
- *Advice*: a jacket for rain, water for the heat, lights for the fog, a roof for the storm. On the page, and on the screen when you want it.
- Everything about it is set on its own page.
- *In the air* (in testing): what really falls and blows. Light or heavy rain, a dry spell, wind, fog in patches or all around.
- *Coming next* (in testing): the weather the game has lined up after this one, and how far the change is. The advice looks ahead to a storm or to rain.

</details>

#### Wanted display

The police stars, the way to the next one, and whether the police are after you or only looking.

- **Switch on:** *MODS › Library › Better Life › Wanted display* (on as soon as Better Life is on)
- **Keys:** none
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 19 checks passed, 0 failed. Its own test ran in the game on 2026-12-27: 51 checks passed, 0 failed. Hardly played by hand yet.
- **Version:** 0.6.2, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- The stars, how far it is to the next one, and whether the police are after you or only looking.
- An *arrest warrant* and *probation*, when *Police Supremacy* or *Record and court* keep a record of you.
- Whether the *description* still fits: your clothes and your car as they were when the last star came, or as on the poster of *Bounty*.
- The last two are on the page, and on the screen only when you switch it on.
- How the menu's own rows stood is kept, so that they come back even after a crash.

</details>

#### Weapon display and crosshair

The gun in your hand with calibre and rounds, and a crosshair while the game's own is hidden with its HUD.

- **Switch on:** *MODS › Library › Better Life › Weapon display and crosshair* (on as soon as Better Life is on)
- **Keys:** none
- **Connected:** 🟢 yes. The name of a rare version of a weapon cannot be told from Lua.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 29 checks passed, 0 failed. Its own test ran in the game on 2026-12-26: 48 checks passed, 0 failed. Hardly played by hand yet.
- **Version:** 0.6.0, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- Four choices on its page: the display, the crosshair, its look and its size.
- With *Hardcore* and *Guns can jam*: how dirty your guns are, on the page, and on the screen when you want it.
- With *Gun permits*: whether the gun in your hand has its permit. A switch puts that on the screen.

</details>

#### Enemy health bars

A thin red bar over the head of people you fight. It empties with the health they lose.

- **Switch on:** *MODS › Library › Better Life › Enemy health bars* (on as soon as Better Life is on)
- **Keys:** none
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 40 checks passed, 0 failed. Its own test ran in the game on 2026-12-26: 56 checks passed, 0 failed. Hardly played by hand yet.
- **Version:** 0.5.0, new in 1.0.0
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
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 25 checks passed, 0 failed. Its own test ran in the game on 2026-12-27: 49 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 0.6.1, first in 0.10.0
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
- **Keys:** no key yet: Hold to see the game's (with *Only our displays*)
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 38 checks passed, 0 failed. Its own test ran in the game on 2026-12-26: 104 checks passed, 0 failed. Hardly played by hand yet.
- **Version:** 0.8.0, new in 1.0.0
- **Ideas and data:** Own work.

<details><summary>How it works</summary>

- *Bring them back in missions* (on): while a mission runs the game's own HUD and minimap are there, only they show the objective.
- *Profiles*: a choice of its own for on foot, in a fight, at the wheel and taking pictures. Off until you switch it on.
- Everything goes back when the part goes off.
- Everything about it is set on its own page.
- How the menu's own rows stood is kept, so that they come back even after a crash.
- *Only our displays* (in testing, off): one switch that hides the game's HUD and minimap once ours show health, stars, the weapon and the way. In missions, after a death or an arrest and while you hold a key the game's are back.

</details>

#### Map markers

All shops, services and sights with their names on the map of the pause menu, symbols over those near you with their usual hours, your own places with notes, your dates and work, your parked car, and an arrow that leads you there.

- **Switch on:** *MODS › Library › Better Life › Map markers*
- **Keys:** no key yet: Mark this spot
- **Connected:** 🟢 yes.
- **State:** Passes its automatic code test. Complete run in the game on 2026-12-24, with the finished 1.0.0: 109 checks passed, 0 failed. Its own test ran in the game on 2026-12-27: 185 checks passed, 0 failed. Parts of it have changed since. Hardly played by hand yet.
- **Version:** 1.10.1, in VINCØ since 0.9.0
- **Ideas and data:** Own work. The idea comes from the example mods of ViceHook by Ethan Aldrich. The places are chosen from GTA VI Landmarks Data and Open GTA 6 Map (both CC BY 4.0). The names of the game's map symbols were learned from leonida-live-map and VISE.

<details><summary>How it works</summary>

- *Mark this spot* on the panel drops a marker where you stand, *Mark my waypoint* where you set your waypoint. Up to 20.
- Give each one a *name*, a *colour* and a *note* that you read when you come there (in testing). *Lead me there* shows an arrow and the distance on the screen.
- Get out of your car and it gets a marker of its own; *Lead me to my car* takes you back.
- *All my cars on the map* gives every car you own from *Market apps* a marker (in testing). It is off: usually you have to know where you parked.
- *Places in Leonida* finds the nearest hospital, police station, fuel station, bank, shop or sight of 46 kinds, says whether it is usually open (in testing), and leads you there.
- Places near you carry a *symbol* with name and distance: a cross for a hospital, a shield for the police. In a room only the one you are led to. Switch each kind on or off, change its colour, or *show them on the map*.
- On the map of the pause menu stand about 2,400 places of 46 kinds, each with a symbol and a name (in testing). Point at one for its name, its usual hours and whether you can walk in: those have a mint ring and a small door. The page *World map* chooses the kinds; *Places on the world map* in the menu switches all of it, with or without the legend. What you can walk into comes from the part *Shops*. More: [map-places.md](map-places.md).
- Your *dates* of the next game day and *work* near you have a sign too, when other parts make them (in testing).
- The name of the part of town shows when you get there (in testing). Homes, clinics and race tracks of other mods are listed here as well.
- The nearest five of your markers wait at the edge of the menu's minimap.

</details>

## Mods from others

Put the folder of the mod into `mods\scripts`, then *MODS › Library › Reload all mods*. Nothing is downloaded. In testing: built and tested outside the game, not seen in it yet.

- **What it may do**: the library shows what the mod wants, why, and what it has used. You allow or refuse each point, now or later. A mod that does not say what it wants waits for your answer.
- **It waits**: it needs another mod that is missing, too old or switched off. The library says which, and what to do.
- **Safe start**: hold Backspace while the mods are loaded, and mods from others stay off once. After two starts that ended within a minute this happens by itself.
- **Profiles**: mods, parts and settings in one step, back in one step. A profile is a file in `VINCO_ModProfiles`, to be copied and given away.
- **Order of loading** (in testing): the mods that are switched on, numbered as they are loaded, to be changed with the mouse, with keys or by typing a number. The list is `VINCO_ModOrder.txt` beside the menu, one folder a line. New mods stand at the end. When two mods set the same thing, the later one wins; of two that exclude each other, the first one runs. The parts of Better Life keep their own order inside it. A profile can hold the order as well.
- **Made for other loaders** (in testing): what lies in your mods folder and was not made for VINCØ, with the reason why it does not run and what to do. Scripts for VISE and ViceHook run as normal mods where VINCØ has the functions they use. Plugins for ViceHook, VISE and ScriptHook VI stay off until you switch that file on: a plugin is a program that can do everything on your PC. More: [COMPATIBILITY.md](COMPATIBILITY.md).

## Writing your own

The built-in mods use the same Lua API that is open to you. [lua-api.md](lua-api.md) begins with your first mod in five minutes and describes every function. Twelve small [examples](../examples/README.md) are there to be copied, and [Write your first role play mod](first-mod.md) leads through one step by step. Every function with an example: [lua-reference.md](lua-reference.md). How the automatic tests work: [mod-tests.md](mod-tests.md).
