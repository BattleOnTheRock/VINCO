# Widgets

Three small displays for the game screen, each switched on on its own, all in the same rounded, see-through glass and
drawn from one anti-aliased image (`VINCO_Speedo.png`, rendered by `tools/gen_speedo_atlas.py`): the speedometer with
cruise control and trip computer, the navigation banner and the weather widget. They hide while the menu, the pause
menu or a shop is open; drag and resize them with *Arrange widgets* (see below).

![Speedometer with cruise control, the navigation banner and the weather widget](https://raw.githubusercontent.com/BattleOnTheRock/VINCO/main/docs/images/hud-speedometer.webp)

<sub>Composed from the widgets' own image with the game's layout (`tools/render_hud_showcase.py`), values of a sample drive.</sub>

### Route arrows on the road

The built-in Lua mod **Route arrows** (*MODS › Built-in*, off until you switch it on; since 0.8.0) puts the game's GPS
route on the road as glowing 3D arrows while a waypoint is set, the next turn bigger and brighter – chevrons or arrows,
flat on the road or floating, the whole way or only near turns. Since 0.8.1 its page has sliders for size and height
(bigger and taller by default) and a camera lead against jitter. Off, it costs nothing. In testing.

| Night | Day, in the rain |
|---|---|
| ![Route arrows at night on the highway, with the story meters, weather widget, navigation banner and speedometer](https://raw.githubusercontent.com/BattleOnTheRock/VINCO/main/docs/images/route-arrows-night.webp) | ![Route arrows in the rain, leading into the exit lane](https://raw.githubusercontent.com/BattleOnTheRock/VINCO/main/docs/images/route-arrows-day.webp) |

<sub>In-game screenshots, 2026-12-20. Top left: the new *Story meters* widget.</sub>

### Speedometer with cruise control

*VEHICLE › Handling › Speedometer, trip and navigation*

- A round glass dial while you drive: the ring fills with your speed up to **the car's own top speed** and turns from
  mint to white to red; above 200 the scale reads in tens, like a rev counter.
- The speed in the middle, in **kph or mph** (*Widget units*).
- Two small arcs: **fuel** (left, red under 20 %) and **repair** (right, the lower of engine and body, red under 30 %).
- A **NOS** badge when nitrous is fitted, blue while it burns.
- **Cruise control inside the gauge:** NUM 9 holds the speed you drive at, NUM + / NUM − change it by 10; braking (S or
  Space), leaving the car or a crash end it, W overtakes and letting go returns to the set speed. Its messages appear in
  the gauge, never as notifications.
- **Trip computer** in the same pill while the cruise control is off: NUM 3 steps through trip distance, average speed,
  driving time and range (an estimate from the fuel used; the game has no consumption value); NUM 3 held for a second
  starts a new trip.
- Three positions (bottom right, bottom centre, right middle); the old one-line speed stays as *Speedometer look*.
- The game has no known native for engine revs or the gear, so the ring shows speed rather than a guess.

### Weather widget

*WORLD › Time & weather › Weather widget*

- A symbol for the sky, an **estimated temperature** (the game has none: from the in-game month, hour and sky), the
  weather now, what it turns into and how far along, the day of the week, the time and the wind.
- In the game, in the menu (a card on *Home*) or both; any of the four corners.
- **Units like the game** by default (Vice City is in the US: °F, mph and miles unless the game is set to metric), or
  °C, kph and km, or °F, mph and miles; the speedometer, the trip computer, the navigation widget, the session stats
  and the built-in Lua mods follow (`vh.units()`).
- Rain with the sun out (the game's *shower clear*) has its own symbol, and so has the middle of a change between sun
  and rain.
- Reads once a second and repaints only when a shown value changes.

### Navigation widget

*VEHICLE › Handling › Speedometer, trip and navigation*

- A **banner at the top of the screen** while a waypoint is set (it hides once you arrive and comes back with the next waypoint): the **next turn** as a symbol in a glowing badge, the
  **distance to the turn**, the instruction (*Turn right*, *Bear left*, *Make a U-turn* …) with the **distance left**,
  and a bar that fills as the turn comes closer. On the right: the **time to the waypoint** at your current speed, or
  the turn right after this one when it follows closely.
- A small **arrow** points where the road takes you, from the car's nose in a vehicle (from the camera on foot), and
  moves smoothly every frame.
- **The game's own route:** the game's route natives answer only for mission routes, so the widget reads your
  waypoint's route from the game's GPS data (a fixed read path found in the game code; a few times a second, at most
  256 route points). It is there within moments of setting the waypoint. Turns are worked out from the route's shape;
  street names are not available. Without a route it shows the direct distance. *In testing.*
- Readable in any light: dark glass, a little denser by day, white text with a soft rim, the mint ring and arrow.
- Can be moved with *Arrange widgets*. Resource-friendly: nothing without a waypoint; the arrow is worked out from the
  copied route without extra game calls.

### Arrange widgets

*VEHICLE › Handling › Arrange widgets on the screen*

- Shows the weather widget, the speedometer and the navigation widget with frames instead of the menu: **drag them with
  the mouse** wherever you like. **+ / -** make the one under the mouse bigger or smaller, R puts it back, ENTER or F4
  keeps, ESC cancels.
- **Sizes:** *Weather widget size*, *Speedometer size* and *Navigation widget size* (60 to 160 %, text and art alike)
  in the same section, or + / - while arranging.
- Places and sizes are kept in `ViceMenu_Widgets.ini` beside the menu, as screen fractions (any resolution). **Keep
  that file when you update.** *Put all widgets back* returns them to their default places and sizes.

### Session stats

*Home*, under the weather card

- Play time (in the world only), distance driven and on foot, top speed, money earned and spent, wanted levels shaken
  off and deaths, for **this session** and **all time**.
- Read once a second; nothing in the game changes. Teleports, loads and arrests count neither as distance nor as an
  escape; money the menu pays in counts as earned.
- The all-time totals are kept in `ViceMenu_Stats.ini` beside the menu. **Keep that file when you update**, or they
  start again at zero. *SETTINGS › System › Reset the session stats* sets them back.

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
