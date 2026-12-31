# Widgets

What VINCØ draws on the game screen, on the phone and on the map: what each display shows, where to switch it on and how sure
we are that it works.

Everything here is a display of VINCØ's own: it is drawn over the game, each one has its own switch, and what is off costs
nothing. The widgets are in one place, *ME › View*. They hide while the menu, the pause menu or a shop is open, and you move and
resize them with the mouse (*Arrange widgets*, below). No value stands there twice, and each display has a good place by itself. What only the driver needs (speedometer, trip computer, navigation, rear view,
reversing camera) stays away while somebody else drives you.

| Widget | What it shows | State |
|---|---|---|
| Speedometer and trip computer | speed, fuel, repair, nitrous, cruise control, speed limit, warning lights | confirmed in game; speed limit sign and warning lights are new and in testing |
| Weather | sky, temperature, what comes next, day and time | confirmed in game |
| Navigation | next turn, distance, time to the waypoint; three looks | confirmed in game; the looks *Bar* and *Card* are new and in testing |
| Trip computer | distance, average speed, driving time and range beside the speedometer, one of them or all four; off by default | new, in testing |
| Status | health, stamina, focus, and hunger, thirst and rest from *Better Life*; story values fold out | in testing |
| Story meters, mod meters | the values of the story and of the Lua mods as widgets of their own, only while the *Status* does not show them | in testing |
| Wanted | stars, the way to the next star, whether the police are after you; *Police sight* [Lab] | in testing |
| Weapon and crosshair | weapon, calibre, fire mode, magazine and spare rounds; a crosshair for when the game's HUD is hidden | in testing |
| Money | wallet, bank and loot together | new, in testing |
| Compass and street names | direction, distance to the waypoint; road, crossing road and part of town | new, in testing |
| Minimap | a map of our own in place of or beside the game's: streets around you, route with the next turn, waypoint, markers of the mods, police, enemies, friends; or a radar without streets | new, in testing |
| Rear view | what is behind you as *Real mirror* (the first choice: a wide interior mirror, a hand mirror or a curved one), *Drawn view*, *Simple blocks* or *Small cars*. The real mirror is a ray-traced reflection of the game and in testing, see [known issues](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/KNOWN-ISSUES.md) | new, in testing; the real mirror was seen working on 2026-12-24 |
| Reversing camera | turns the whole view, with parking lines; *A small picture* should leave your view alone | the whole view is confirmed in game; the small picture stays empty so far, see [known issues](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/KNOWN-ISSUES.md) |
| Clock | time and day of the game, how far the day or the night has come, your own clock | new, in testing |
| Finds | what came into your bag or left it, by the game's own names | new, in testing |
| Carried weapons | the weapons you have with you with their rounds, the one in your hand marked | new, in testing |
| Swim, climb and fall | the air under water, stamina in the water and on a wall, height and speed on the way down | new, in testing |
| Flight and boat | horizon, height, climb, heading, landing gear, engine and hull; depth under a boat | new, in testing |
| Cabin | who sits where, what the radio plays, what you tow | new, in testing |
| Radio | station, title, artist and time of *Your own radio*, or of the program on this PC it follows ([radio.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/radio.md)) | new, in testing |
| Hit marker | a small cross when your shot hit the person you aim at, red when they go down | new, in testing |

The art of the first three is one anti-aliased image (`VINCO_Speedo.png`, rendered by `tools/gen_speedo_atlas.py`).

![Speedometer with cruise control, the navigation banner and the weather widget](https://raw.githubusercontent.com/BattleOnTheRock/VINCO/main/docs/images/hud-speedometer.webp)

<sub>Composed from the widgets' own image with the game's layout (`tools/render_hud_showcase.py`), values of a sample drive.</sub>

## Route arrows on the road

**Route arrows**, a part of the built-in Lua mod *Better Life* (*MODS › Library*, off until you switch it on; since 0.8.0), puts the game's GPS
route on the road as glowing 3D arrows while a waypoint is set, the next turn bigger and brighter – chevrons or arrows,
flat on the road or floating, the whole way or only near turns. Since 0.8.1 its page has sliders for size and height
(bigger and taller by default) and a camera lead against jitter. Off, it costs nothing. In testing.

| Night | Day, in the rain |
|---|---|
| ![Route arrows at night on the highway, with the story meters, weather widget, navigation banner and speedometer](https://raw.githubusercontent.com/BattleOnTheRock/VINCO/main/docs/images/route-arrows-night.webp) | ![Route arrows in the rain, leading into the exit lane](https://raw.githubusercontent.com/BattleOnTheRock/VINCO/main/docs/images/route-arrows-day.webp) |

<sub>In-game screenshots, 2026-12-20. Top left: the new *Story meters* widget.</sub>

They lie on your side of the road, rise and fall with it, light up some seconds before a turn and end in a mark at the goal (in testing).

## Minimap

*ME › View › Minimap*

- A map drawn by VINCØ. No picture of the game is used: while you play, the menu asks the game where the nearest road is, some hundred times
  around you, and puts the streets together from the answers. They stay in memory while you are near and are never written to the disk. Houses
  are missing, because the game says nothing about them, and so are the game's own mission markers.
- *Roads* or *Radar*, round or a rounded square, turning with your view, with your vehicle, or north up. It leans back while you drive.
- Your route with the next turn, your waypoint, the markers of the mods, police while they look for you, enemies, guards and partner.
- Only what you marked waits at the edge: your waypoint and the nearest five of your own markers, with their distance. Everything else is shown while it lies on the map. Where signs would lie on each other the nearest is shown, with a small number for those behind it. (in testing)
- The zoom follows you softly: closer on foot, wider at speed, closer before a turn, wider in the air. Each has a switch. *Look around for 8 seconds* and *Zoom* can have a key. (in testing)
- *Hide the game's own* switches the game's setting *Small map* off while ours is on. In a mission the game's map comes back, because only it has
  the mission's markers. What the setting was before is kept in `VINCO_GameMap.ini` and given back when you switch ours off, when the menu goes,
  and at the next start after a crash. If the file is there and the menu is gone for good, set *Small map* in the game's settings yourself.
- Off it costs nothing. On it asks for at most 160 millionths of a second a tick, 80 once the streets around you are known.

## Speedometer with cruise control

*VEHICLE › Handling › Speedometer, trip and navigation*

A ring that fills with your speed up to **the car's own top speed**, fuel and car as bars below it (in testing). The round glass dial is the look from before: arrange the widgets, click it, *As it looked before*. The same goes for weather, navigation and story meters.

- A round glass dial while you drive: the ring fills with your speed up to **the car's own top speed** and turns from
  mint to white to red; above 200 the scale reads in tens, like a rev counter.
- The speed in the middle, in **kph or mph** (*Widget units*).
- Two small arcs: **fuel** (left, red under 20 %) and **repair** (right, the lower of engine and body, red under 30 %).
- A **NOS** badge when nitrous is fitted, blue while it burns.
- **Cruise control inside the gauge:** NUM 9 holds the speed you drive at, from 20 kph or 15 mph on; below that it says so and stays off. NUM + / NUM −
  change the speed by 10 while it holds. Braking (S or Space), leaving the car, a crash, a stopped engine or an empty tank end it; W overtakes and
  letting go returns to the set speed. A change of the unit changes the number, not the car. Its messages appear in the gauge
  (in the gauge's place when there is none, for example on foot), never as notifications.
- **Trip computer** in the same pill while the cruise control is off: NUM 3 steps through trip distance, average speed,
  driving time and range (an estimate from the fuel used; the game has no consumption value); NUM 3 held for a second
  starts a new trip. As a **display of its own** (*Trip computer widget*, below) it leaves this line.
- Three positions (bottom right, bottom centre, right middle); the old one-line speed stays as *Speedometer look*.
- The game has no known native for engine revs or the gear, so the ring shows speed rather than a guess.

## Weather widget

*WORLD › Time & weather › Weather widget*

- A symbol for the sky, an **estimated temperature** (the game has none: from the in-game month, hour and sky), the
  weather now, what it turns into and how far along, the day of the week, the time and the wind.
- In the game, in the menu (a card on *Home*) or both; any of the four corners, or *By itself*: top left, or where it goes well with the others.
- **Units like the game** by default (Vice City is in the US: °F, mph and miles unless the game is set to metric), or
  °C, kph and km, or °F, mph and miles; the speedometer, the trip computer, the navigation widget, the session stats
  and the built-in Lua mods follow (`vh.units()`).
- Rain with the sun out (the game's *shower clear*) has its own symbol, and so has the middle of a change between sun
  and rain.
- Reads once a second and repaints only when a shown value changes.

## Navigation widget

*VEHICLE › Handling › Speedometer, trip and navigation*

- A **banner at the bottom in the middle** while a waypoint is set (it hides once you arrive and comes back with the next waypoint): the **next turn** as a symbol in a glowing badge, the
  **distance to the turn**, the instruction (*Turn right*, *Bear left*, *Make a U-turn* …) with the **distance left**,
  and a bar that fills as the turn comes closer. On the right: the **time to the waypoint** at your current speed, or
  the turn right after this one when it follows closely.
- A small **arrow** points where the road takes you, from the car's nose in a vehicle (from the camera on foot), and
  moves smoothly every frame.
- **The game's own route:** the game's route natives answer only for mission routes, so the widget reads your
  waypoint's route from the game's GPS data (a fixed read path found in the game code; a few times a second, at most
  256 route points). It is there within moments of setting the waypoint. Turns are worked out from the route's shape;
  street names are not available. Without a route it shows the direct distance.
- Readable in any light: dark glass, a little denser by day, white text with a soft rim, the mint ring and arrow.
- **Two more looks** (*Navigation look*, in testing), without a card: words and symbols stand straight on the game with a soft shadow.
  *Bar* is a quiet line at the top, below the compass and above the mirror. *Card* is small, at the bottom in the middle.
  Both show everything at once: the next turn, how close it is, the turn after it, the distance left and the time.
  *Banner* is the look from before and stays the first choice.
- Can be moved with *Arrange widgets*. Resource-friendly: nothing without a waypoint; the arrow is worked out from the
  copied route without extra game calls.

## Trip computer widget

*VEHICLE › Handling › Speedometer, trip and navigation*, in testing, off by default

- **Small:** one value, NUM 3 steps through distance, average speed, driving time and range. **Large:** all four at once.
  NUM 3 held for a second starts a new trip.
- No card: it stands straight on the game beside the speedometer. While it is on, the speedometer leaves its own trip line
  out, so no value is there twice.
- Only while you drive yourself. *Arrange widgets* moves it and sets its size, colours and opacity like any other.
- Navigation, trip computer, radio and speedometer stand at least 24 pixels (at 1080p) apart when they stand by themselves.

## Playing without the game's own HUD

*ME › View › Hide the game's HUD* takes all of the game's display away at once; the game has no switch for single parts of it. Its
minimap goes with it, because the game draws that only together with its HUD. When the map comes back for a mission, a widget you had put at its
place steps aside until the map is gone; your place is kept. What you
need instead is there as widgets, all of them off at first. *Better Life › Game HUD automatic* can do it by itself, and brings everything back while a mission
runs, because only the game shows its objective. New since 1.0.0 and untested in the game:

- **No value twice** (on at the start): while the game's HUD is up, ours leave out health, stamina, focus, armour, the stars and the gun. The
  *Status widget* then shows only what the game does not have, such as food, drink and sleep.
- **Clock**: time and weekday of the game. A line shows how far the day or the night has come; the sun turns into the moon at eight in the
  evening. On request with the clock of your computer beside it.
- **Finds**: *+2 Burger* for six seconds when something comes into your bag, on request also what goes. Looks into the bag every two
  seconds; after a load or a change of character it starts from what is there. Money has its own widget.
- **Carried weapons**: up to six rows, guns first, then what is thrown, then the rest. For four seconds when you change weapons, or always on
  foot. It asks the game for eight weapons ten times a second, so a weapon you just picked up can take two seconds to appear.
- **Swim, climb and fall**: only there while you do it. Under water the air that is left, with the depth. The game has a number for it that nobody has
  seen at work yet: where it moves, it counts, else the widget counts down from 30 seconds and learns from the moment it starts to hurt.
- **Flight and boat**: only at the controls. The horizon, height above the ground or the water and above the sea, metres a second or feet a minute up and
  down, heading, landing gear of a plane, engine and hull; *Sinking fast* and *Pull up* when the ground comes too fast. In a boat the depth below, amber
  from 1.5 m on.
- **Cabin**: a small plan of the seats, *3 / 5*, the radio and the trailer. The name of a song or station only where the game has words for it.
- **Hit marker** (*ME › View › Crosshair*): looks at the health of the person you aim at, so a shot without aiming is not marked.

**Not possible**: the words of the game's own mission objectives, its messages and missed calls, the place chosen in its weapon wheel, the revs and the gear
of a car. The game gives no plugin an answer to these. When a mission needs its text, bring the game's display back with the same row, or keep *Game
prompts with the HUD hidden* on.

## One value, one place

In testing. When two displays know the same value, one of them has it:

| Value | Where it stands | Else |
|---|---|---|
| Hunger, thirst, rest and all other values of the mods | *Status* | *Mod meters*, only for whoever has the status off |
| The story's values | *Status* (*Story values in the status*) | *Story meters* |
| Stars | *Wanted* | *Status* |
| Fuel, seat belt, speed limit | *Speedometer* | a mod's own display |
| Time | *Clock* | *Weather*, then *Compass* |
| Street and part of town | under the *Compass* (*Street names*) | under the *Minimap* |
| Next turn | *Navigation* | at the edge of the *Minimap* |
| The song | *Radio* | *Cabin* |
| Stamina in the water and on a wall | *Status* | *Swim, climb and fall* |
| Wallet and bank | *Money* | the card of *Economy* |

A mod that sets values and finds no display for them switches the *Status* on, once, and says so. Lua mods ask the menu with `vh.shown` and leave theirs away
([lua-api.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md)).

**By themselves** the displays stand like this: compass, rear view and stars at the top in the middle; money, weapon and finds on the right; weather and clock at the
top left; the map and the status at the bottom left; the next turn, what you do in the water and in the air at the bottom in the middle; the speedometer at the bottom right. Those
that are off leave no hole. Whatever stands in the middle stands exactly there, at every size and in every look. Notifications, questions and the guide card go below what is there.

## In the setup

The setup on the launch screen has three steps for the displays, before you choose your mods. In testing.

- **What do you want to see?** Four sets, and below them every display with a switch of its own. *Standard*: your body, your weapon, the car and a compass, no
  minimap. *Standard with help*: the same with a minimap, arrows on the road, markers in the world and warnings. *Only the game's own*: nothing of ours.
  *Everything*: all there is.
- **How should it look?** Every design drawn, and the one you choose large on a sample of the screen. One press gives everything the same; below it the speedometer, the
  navigation, the crosshair, the messages and the menu one by one. Go on without a choice and nothing is changed. Later: *SETTINGS › Designs*.
- **Where should it be?** An empty screen with your displays on it. Drag one with the mouse, or choose it with SPACE and move it with the arrow keys. It catches on edges, on its
  neighbours and on the middle. If there is no room, it goes back. *Put in order* arranges all of them again, *Put my places back* undoes that.
- **If you have displays already**, the steps begin with them, at your places and in your sizes. Go through without a change and nothing is changed. A button takes you
  back to how it is now.
- When the game has loaded, the displays stand as you left them there. Change them at any time on *ME › View* or with *Arrange widgets*.
- The setup needs a mouse or a keyboard. A controller does not work there yet.

## Arrange widgets

*VEHICLE › Handling › Arrange widgets on the screen*

- Shows the weather widget, the speedometer and the navigation widget with frames instead of the menu: **drag them with
  the mouse** wherever you like. **+ / -** make the one under the mouse bigger or smaller, R puts it back, ENTER or F4
  keeps, ESC cancels.
- Widgets **catch** on the screen edges, the middle and each other (*Widget magnet*); a line shows where. Near the **middle** a widget centres itself and stays
  centred when its size or look changes; *centred* stands at its name. ALT moves freely.
- **O**, or the button *Put all in order*, brings each to the place it has by itself; sizes and looks stay. The same row is on *ME › View*.
- **Click a widget** and a panel opens at its edge: **opacity**, **size** (60 to 160 %) and **look** – *VINCØ*, *Game
  dark*, *Game light*, *No background*, *Glass*, *Pulse*, *Slate* or *Modern*. **Shown** says when it stands there, see below. In testing.
- **Modern** is the look every display starts with, for new players and for whoever never chose one: night blue with cyan, a fine rim, larger numbers
  that stand still while they change, and signs for fuel, damage, wallet and bank. If you chose a look for even one display, all of yours stay as
  they are. All twenty displays have it. Not seen in the game yet.
- **Slate** is the look of the shop windows and conversations: a thin ground that lets the game through, a fine line, rounded bars, and the menu's
  colours (*Dark*, *Light*, *High contrast*). The ground is denser by day than at night. **Weather, speedometer, status, wanted level, weapon, compass
  and minimap do not have it**: with *Skin for all widgets* on *Slate* they keep the look they have. Not seen in the game yet.
- **Widget motion** (*Off*, *Calm*, *Full*): bars and amounts glide, widgets fade in and out, a bar shows what it just lost.
  *Widgets step back when idle* fades a widget nothing has changed about. In testing.
- Places, sizes and looks are kept in `VINCO_Widgets.ini` in `mods\VINCO`, as screen fractions (any resolution). An update leaves
  that file alone. *Put all widgets back* returns them to their default places, sizes and looks.

## What is shown when

*ME › View › What is shown when*, in testing

- **Calm** (new players start with it): what you need now stands there, the rest is faint or away. In a fight that is your health, your
  weapon and the stars; at the wheel the speed, the way and the mirror; while somebody talks to you hardly anything.
- **Little**: only what matters at this moment, nothing faint. **Everything**: all of it, always. **As before**: every widget by its own row
  alone; whoever already has settings keeps this.
- What becomes important comes at once and stays a few seconds: low health, a change of money, a new street, a turn ahead, the last
  rounds in the magazine. What is no longer needed goes softly and not before a second has passed, so nothing flickers.
- There is a limit to how much stands there at once. When it is reached, the less important step back first.
- **News wait** during a fight, a chase, a talk or a call and come afterwards, the newest three. Results, warnings and jobs
  never wait. A question waits as before while you fight or drive.
- **For a single widget**: *Arrange widgets on the screen*, click it, *Shown*: *By situation*, *When needed* or *Always*. That counts more
  than the row.
- What Lua mods draw follows by itself, their warnings and countdowns excepted (`vh.scene`, `vh.draw_as` in the Lua API).
- While a panel waits for your answer nothing changes on the screen. In a scene, a shop, the pause menu and clean mode nothing of ours stands
  there at all.

The rules of *Calm*, each display by itself; what matters at the moment comes in spite of them, and the limit may take some away. From
inside the car our mirror stays away, the car has its own; with bare hands there is no weapon card.

| What | on foot, calm | on foot, armed | fight | wanted, on foot | driving | chase | passenger | flying | boat | swimming |
|---|---|---|---|---|---|---|---|---|---|---|
| Weather | yes | faint | – | – | faint | – | yes | yes | yes | – |
| Speedometer | – | – | – | – | yes | yes | – | yes | yes | – |
| Navigation | yes | yes | faint | yes | yes | yes | – | yes | yes | faint |
| Story meters | faint | faint | – | – | faint | – | faint | faint | faint | – |
| Mod meters | yes | faint | faint | faint | faint | faint | yes | faint | faint | faint |
| Status | faint | yes | yes | yes | faint | faint | faint | faint | faint | faint |
| Wanted (without stars) | faint | faint | faint | yes | faint | yes | faint | faint | faint | faint |
| Weapon | – | yes | yes | – | – | – | – | – | – | – |
| Money | faint | faint | – | faint | faint | faint | faint | faint | faint | – |
| Compass, street | yes | yes | faint | yes | faint | faint | faint | yes | yes | yes |
| Rear view | – | – | – | – | yes | yes | – | – | – | – |
| Guide card | yes | yes | – | – | yes | – | yes | yes | yes | yes |
| Talk hint at a person | yes | – | – | – | – | – | – | – | – | – |
| Mods: displays | yes | yes | faint | faint | yes | faint | yes | yes | yes | faint |
| Mods: marks in the world | yes | yes | faint | faint | yes | faint | yes | yes | yes | yes |
| Mods: arrows of the way | yes | yes | faint | yes | yes | yes | – | yes | yes | yes |
| Mods: enemy bars, threats | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes |
| Mods: effects over the screen | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes |
| Mods: warnings, countdowns | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes |

| What | talk, a question | call | phone | the game talks | mission | prison | idle | driving, from inside | dark, asleep | arrested | dead |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Weather | – | faint | – | – | faint | faint | faint | faint | – | – | – |
| Speedometer | – | – | – | – | – | – | – | yes | – | – | – |
| Navigation | faint | yes | faint | yes | yes | – | yes | yes | – | – | – |
| Story meters | faint | – | – | faint | – | – | – | faint | – | – | – |
| Mod meters | – | faint | – | – | faint | yes | faint | faint | – | – | – |
| Status | – | faint | – | faint | faint | faint | – | faint | – | – | – |
| Wanted (without stars) | – | – | – | – | faint | faint | – | faint | – | faint | – |
| Weapon | – | – | – | – | – | – | – | – | – | – | – |
| Money | faint | – | – | – | faint | faint | – | faint | – | – | – |
| Compass, street | – | faint | – | faint | faint | faint | faint | faint | – | – | – |
| Rear view | – | – | – | – | – | – | – | – | – | – | – |
| Guide card | – | – | – | – | yes | yes | yes | yes | – | – | – |
| Talk hint at a person | – | – | – | – | – | yes | yes | – | – | – | – |
| Mods: displays | – | faint | faint | faint | yes | yes | faint | yes | – | – | – |
| Mods: marks in the world | – | faint | faint | faint | yes | yes | yes | yes | – | – | – |
| Mods: arrows of the way | faint | yes | faint | yes | yes | yes | yes | yes | – | – | – |
| Mods: enemy bars, threats | faint | faint | faint | yes | yes | yes | yes | yes | – | – | – |
| Mods: effects over the screen | faint | yes | yes | yes | yes | yes | yes | yes | yes | yes | – |
| Mods: warnings, countdowns | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes |

**For whoever builds a widget**: it registers its kind with one line, `vhscene::add` in `menu/hud_scene.h`: its name, its rank (0 to 100),
the room it takes, how much of it may be there on foot, driving, as a passenger, flying, in a boat and swimming, and in each of the fourteen
situations. `appear(widget, ...)` then asks by itself. `scenetest --table` prints the table of all of them.

## Notifications and questions

*ME › View*, in testing

- Every kind of message has its own place: the **result** of something you did low in the middle, **news** in the corner you
  choose (*Notification place*), **warnings** at the top, the **job** you are on as a line under the game's compass.
- When somebody asks you something, the panel stands **beside them**, never over their face. Choose with 1 to 9, the arrows
  and Enter, or the mouse. Esc or walking on closes it, and that is never a yes.
- **Calls and offers** leave you the wheel: J is yes, N is no. A **prompt** (such as filling up) shows its key, E. All three
  keys can be changed.
- *Panel text size*, *Panel time* and *Amount of messages* set how large, how long and how much. *Notification style › Cards as
  before* brings the old cards back.
- At most **two notes at a time** stand on the screen, whoever tells them (*Amount of messages › Everything*: three). A danger and the
  answer to your key go first; other news wait their turn, keep away during a fight, a chase, a mission and a question, and are
  left out when they say nothing new or would come too late. Money, questions, job lines and the hint for a key always show.
  Everything that was said can be read again on the phone: *Today › Past notes*.
- All of it is **small and see-through**: only the patch behind the words is dense, and nothing lies over your own figure. *Talk and
  message windows › As before* brings the larger, solid look back, at once. *How solid small windows are* sets how much of the game you
  see through them, together with the windows of the shops. The hint for a key looks the same in both.

## Apps on the phone

*ME › View › Phone apps*, in testing; the apps come from *Better Life*

- A tap on K (you can change the key) takes the phone out of your pocket with our apps on it. The game's own phone is not seen, and
  closing ours puts it away again. That way is new and was not seen in the game yet.
- With the game's phone out as always, the same key stands beside it: it puts our apps in the
  place of the game's phone, so only one phone is on the screen. Its calls start story missions, so a call, or putting it away, closes ours
  at once, and the game's phone is back. That only one phone is on the screen was seen in the game on 2026-12-22. That a call closes ours was not seen yet with a call of the game; one made by a mod closed it on 2026-12-24.
- **Bank**: account, bills, a loan by your credit score, insurance, bookings, paying from the account. **Invest**: savings, an index
  fund, fixed deposits and six invented shares with a chart. **Taxes**: what you owe and what comes next.
- **Licences**: your driving licence as a card, a boating and a pilot licence you get by a real test, a gun permit after a check,
  the papers of your cars, and what would happen if the police stopped you now.
- **Mail**: bills, reminders and answers of the offices. **Contacts**: the roadside service, a clinic, your friends, your shops, a taxi
  home. **Browser**: the motor vehicle office, homes for sale, prices of the clinics, your day at a glance.
- **Rides** (switch the part on): a cab with a driver comes and takes you to your waypoint, a home, a clinic or the nearest shop.
  **Backroom** (switch the part on): a made-up black market with new offers every day, parcels beside the road, and a risk.
- **Documents**: your rental contract, insurance, loan, tax assessments, deeds, medical report and police record as papers, with the
  figures the mods really use. What can be ended, you end there.
- **Homes** (switch the part *Home and sleep* on): 60 homes with filters, viewings, mortgages and offers for your own.
- **City** (switch the part *City services* on): a real ambulance, the fire service, bus and rail between the stations of the map, offices and their hours.
- **My wallet** (switch the part *Licence and wallet* on): your driving licence and your other papers as cards.
- **Forecourt**, **Gavel**, **Larder**, **Conch** (switch the part *Market apps* on): new and used cars, a car auction, groceries, a made-up coin. These five
  have not been opened in the game yet.
- **Fifteen apps with tabs** since 2026-12-30: *Phone*, *Mail*, *IDs and papers*, *Money*, *Home*, *Cars*, *On the move*, *City*, *Shopping*, *Today*, *Work*, *Browser*, *Backroom*, *Outdoors* and *Hangar*. The apps named here stand in them as
  tabs; an app whose parts are off is not there. Q and E turn the tabs, the arrows and Enter choose, Backspace goes back. The home screen shows the clock, the date, the weather and the part of town of the game.
- **Past notes** under *Today* are the last thirty things the mods told you, since the start of the game.
- *Phone size › As before* brings the smaller phone back, *Larger, each app by itself* the larger one without tabs. The letters of the larger ones follow *Panel text size*. The new home screen was not seen in the game yet.
- **Writing** is done on the phone itself, such as the name on your papers: just type, Enter keeps it, Esc cancels.
- **Calls** ring on its glass while you hold it: up and down choose an answer, Esc hangs up. With the phone away a call is the small card as before.
- A **question** of a mod waits until you put the phone away, with all its time. What cannot wait, such as an arrest or a fight, closes the phone at once.
- What an app tells you stands for four seconds at the top of the phone. All of this is new and was not seen in the game yet.
- Arrows, Enter and Backspace, or the mouse. What costs money asks first. Not while you drive; a passenger may.
- Other Lua mods can add apps of their own (`vh.phone_app`, see [lua-api.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md)).

## Names on the world map

*ME › View › Names on the world map*, in testing, on from the start

- The map of the pause menu gets the names of **towns, districts, waters, motorways and streets**, turned with their
  streets; the closer you zoom, the more. English, German and Spanish where a name has a translation.
- The game's map is only read and never changed. For game version 1.0.2.1 only; on another the row is grey and says why.
- The names are text files in `mods\VINCO\mapnames`: change them, translate them or add a pack of your own while the
  game runs. How: [map-names.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/map-names.md).

## Places on the world map

*ME › View › Places on the world map*, in testing: *Off*, *Symbols and names*, *Symbols with legend* (from the start)

- The shops, services and sights your mods know get a **symbol** on the map of the pause menu. Far out there are fewer of them and
  small dots; the closer you zoom, the more, and close by they carry their names.
- **Point at one** with the mouse or the pad: a card says its name, what it is, a note such as the usual hours, and whether you can
  walk in. Those places have a mint ring and a small door.
- The **legend** at the lower left lists what is in the picture, with how many there are.
- *Better Life > Map markers* gives about 2,400 places; its page chooses the kinds. For other mods: [map-places.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/map-places.md).

## Session stats

*Home*, under the weather card

- Play time (in the world only), distance driven and on foot, top speed, money earned and spent, wanted levels shaken
  off and deaths, for **this session** and **all time**.
- Read once a second; nothing in the game changes. Teleports, loads and arrests count neither as distance nor as an
  escape; money the menu pays in counts as earned.
- The all-time totals are kept in `VINCO_Stats.ini` in `mods\VINCO`; without that file they start again at zero. *SETTINGS › System › Reset the session stats* sets them back.

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
