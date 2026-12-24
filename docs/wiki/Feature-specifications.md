# Feature specifications

Each feature gets a short specification with clear acceptance criteria. Source: [`specs/features.toml`](https://github.com/BattleOnTheRock/VINCO/blob/main/specs/features.toml). Features that change the save carry three more criteria (what is written, after a reload, undo).

18 features are specified so far (rows of the menu and built-in mods); the other rows show *–* on the menu pages. Every new feature gets one.

## garage.copy

*Garage › Garage copy › COPY*

| Property | Definition |
|---|---|
| Feature ID | `garage.copy` |
| Expected behaviour | Copies the chosen car with its parts into a free spot of the chosen garage. |
| Preconditions | The car stands in one of your garages; the chosen garage has a free spot; build 1.0.2.1. |
| Success condition | The copy stands in the garage and stays after a save and a reload. |
| Failure behaviour | No free spot, car not found or unknown build: a notification, nothing is written. |
| Side effects | None beyond the new car in the garage. |
| Risk | Risky |
| Supported builds | 1.0.2.1 |
| Written into the save | A new car entry in your vehicle inventory. |
| After a save and reload | Kept after a save and reload (confirmed in game 2026-12-17). |
| Undo | Garage copy › REMOVE, or the save backup made before the first change of a session. |
| In-game test | Park a car in a garage, VEHICLE › Garage › Garage copy: pick car and garage, COPY, save, reload, look in the garage. |
| Spec checked against the code | 2026-12-20 |

## garage.remove-copy

*Garage › Garage copy › REMOVE*

| Property | Definition |
|---|---|
| Feature ID | `garage.remove-copy` |
| Expected behaviour | Removes the chosen car from its garage while an exact copy is parked in another spot. |
| Preconditions | An exact copy (same car, same parts) stands in another spot; build 1.0.2.1. |
| Success condition | One copy fewer in the garage; the last one always stays. |
| Failure behaviour | No exact copy: a notification, nothing is removed. |
| Side effects | None. |
| Risk | Risky |
| Supported builds | 1.0.2.1 |
| Written into the save | Removes one car entry from your vehicle inventory. |
| After a save and reload | Not yet tested in game. |
| Undo | The save backup made before the first change of a session. |
| In-game test | Make a copy with COPY, then REMOVE the original choice, save, reload: one car left. |
| Spec checked against the code | 2026-12-20 |

## garage.ten-spots

*Garage › All garages: 10 spots*

| Property | Definition |
|---|---|
| Feature ID | `garage.ten-spots` |
| Expected behaviour | Every garage you own uses the game's own 10-spot list; the count of spots grows with it. |
| Preconditions | Labs on; build 1.0.2.1; you own a garage. |
| Success condition | The garage page of the game shows 10 spots; more cars can be registered. |
| Failure behaviour | Unknown build or list not found: a notification, nothing changes. |
| Side effects | Within 250 m of a garage its own count is used, so no car is placed in a wall. |
| Risk | Risky |
| Supported builds | 1.0.2.1 |
| Written into the save | The type of every garage you own. |
| After a save and reload | Re-applied after each load; garages already changed keep 10 spots in the save. |
| Undo | OFF brings the original count back at once; the save backup made first. |
| In-game test | Labs on, switch on, call a car by phone, register a 14th car, save, reload, check the count. |
| Spec checked against the code | 2026-12-20 |

## hud.hide-all

*Handling › Hide all widgets*

| Property | Definition |
|---|---|
| Feature ID | `hud.hide-all` |
| Expected behaviour | Takes every widget off the screen at once; their own settings stay. |
| Preconditions | None. |
| Success condition | No weather, speedometer, navigation or story-meter widget is drawn; OFF brings them back. |
| Failure behaviour | None: it only stops drawing. |
| Side effects | Cruise control keeps working; only its display is hidden. |
| Risk | Normal |
| Supported builds | 1.0.2.1 |
| In-game test | Switch on the speedometer and weather widget, then Hide all widgets: both gone; OFF: both back. |
| Spec checked against the code | 2026-12-20 |

## hud.speedometer

*Handling › Speedometer*

| Property | Definition |
|---|---|
| Feature ID | `hud.speedometer` |
| Expected behaviour | A round gauge at the bottom while you drive: speed, fuel and repair arcs, NOS badge, cruise control and trip computer. |
| Preconditions | You are in a vehicle; the menu, the pause menu and shops are closed. |
| Success condition | The gauge shows and its speed follows the car. |
| Failure behaviour | VINCO_Speedo.png missing: the gauge is not drawn and nothing else breaks. |
| Side effects | None: it only reads values. |
| Risk | Normal |
| Supported builds | 1.0.2.1 |
| In-game test | Switch on, drive, open and close the pause menu (the gauge hides there). |
| Spec checked against the code | 2026-12-20 |

## hud.story-meters

*Handling › Story meters widget*

| Property | Definition |
|---|---|
| Feature ID | `hud.story-meters` |
| Expected behaviour | Three bars: Jason & Lucia's relationship and each one's criminal profile, read once a second. |
| Preconditions | In the world (not on a loading screen). |
| Success condition | The bars show; a changed value is green when it rose and red when it fell. |
| Failure behaviour | Values the game does not give: the bar stays empty; no crash. |
| Side effects | None: it only reads values. |
| Risk | Normal |
| Supported builds | 1.0.2.1 |
| In-game test | Set to Always; do something that changes a profile (a chase) and watch the bars. |
| Spec checked against the code | 2026-12-20 |

## mods.route-arrows

*built-in Lua mod `better-life`*

| Property | Definition |
|---|---|
| Feature ID | `mods.route-arrows` |
| Expected behaviour | With a waypoint set, glowing 3D arrows show the game's GPS route on the road ahead; the next turn bigger and brighter. |
| Preconditions | Better Life and its part Route arrows are switched on; a waypoint with a road route is set; you drive (or 'On foot too'). |
| Success condition | Arrows lie on the lane ahead, follow the route through turns and disappear within 20 m of the waypoint. |
| Failure behaviour | No route: no arrows. Projection checks that disagree with the game's: the game's own projection is used. Older VINCOHook.dll: flat arrows. |
| Side effects | None in the game: it only draws on the overlay. Switched off it costs nothing. |
| Risk | Normal |
| Supported builds | 1.0.2.1 |
| In-game test | Switch on Better Life and its part Route arrows in MODS › Library, set a waypoint, drive through two turns; check the log for 'projection check'. |
| Spec checked against the code | 2026-12-20 |

## vehicle.clean

*This vehicle › Repair › CLEAN*

| Property | Definition |
|---|---|
| Feature ID | `vehicle.clean` |
| Expected behaviour | Makes the vehicle yours: not stolen, owned by you, unlocked, and the six tracker parts removed. |
| Preconditions | You are in a vehicle. |
| Success condition | Workshops accept the car and the police do not react to it as stolen. |
| Failure behaviour | Not in a vehicle: nothing changes. |
| Side effects | Changes the vehicle's state for the rest of the playthrough when it is kept (garage). |
| Risk | Normal |
| Supported builds | 1.0.2.1 |
| Written into the save | The vehicle's owner, stolen flag and tracker parts, when the vehicle is stored in a garage and the game saves. |
| After a save and reload | Kept after a save and reload for a vehicle in a garage (confirmed in game 2026-12-08). |
| Undo | None in the menu; a vehicle you did not keep is not in the save. |
| In-game test | Steal a car, VEHICLE › This vehicle › CLEAN, drive into a workshop. |
| Spec checked against the code | 2026-12-20 |

## vehicle.explode

*This vehicle › Explode*

| Property | Definition |
|---|---|
| Feature ID | `vehicle.explode` |
| Expected behaviour | Blows up the vehicle you are using. |
| Preconditions | You are in a vehicle. |
| Success condition | The vehicle explodes as in the game. |
| Failure behaviour | Not in a vehicle: the note 'Not in a vehicle', nothing explodes. |
| Side effects | The explosion can hurt or kill you and people and cars nearby, as any explosion in the game does. |
| Risk | Normal |
| Supported builds | 1.0.2.1 |
| In-game test | Sit in a car you do not need, VEHICLE › This vehicle › Explode. Then try it on foot. |
| Spec checked against the code | 2026-12-20 |

## vehicle.fix-tyres

*This vehicle › Fix tyres*

| Property | Definition |
|---|---|
| Feature ID | `vehicle.fix-tyres` |
| Expected behaviour | Repairs all tyres (up to eight) of the vehicle you are using. |
| Preconditions | You are in a vehicle. |
| Success condition | Burst or shot tyres are whole again; the car drives straight. |
| Failure behaviour | Not in a vehicle: the note 'Not in a vehicle'. |
| Side effects | Only the tyres; damage elsewhere stays. |
| Risk | Normal |
| Supported builds | 1.0.2.1 |
| In-game test | Shoot a tyre, get in, VEHICLE › This vehicle › Fix tyres. |
| Spec checked against the code | 2026-12-20 |

## vehicle.flip-upright

*This vehicle › Back on its wheels*

| Property | Definition |
|---|---|
| Feature ID | `vehicle.flip-upright` |
| Expected behaviour | Puts the vehicle you are using back on its wheels, keeping its heading. |
| Preconditions | You are in a vehicle. |
| Success condition | The vehicle stands upright, facing the way it faced before. |
| Failure behaviour | Not in a vehicle: the note 'Not in a vehicle'. |
| Side effects | Only the vehicle's tilt and roll; its place and damage stay. |
| Risk | Normal |
| Supported builds | 1.0.2.1 |
| In-game test | Roll a car onto its roof, stay in it, VEHICLE › This vehicle › Back on its wheels. |
| Spec checked against the code | 2026-12-20 |

## vehicle.indestructible

*This vehicle › Indestructible*

| Property | Definition |
|---|---|
| Feature ID | `vehicle.indestructible` |
| Expected behaviour | The vehicle you are using takes no damage while the switch is on. |
| Preconditions | You are in a vehicle. |
| Success condition | Crashes, bullets and fire do not damage it. |
| Failure behaviour | Not in a vehicle: the switch stays on and acts on the next vehicle you use. |
| Side effects | Leaving the vehicle for another one gives the first one its own state back. |
| Risk | Normal |
| Supported builds | 1.0.2.1 |
| In-game test | Switch on, crash into a wall at speed, shoot the car; then switch off and repeat. |
| Spec checked against the code | 2026-12-20 |

## vehicle.infinite-fuel

*Handling › Infinite fuel (tank never drops)*

| Property | Definition |
|---|---|
| Feature ID | `vehicle.infinite-fuel` |
| Expected behaviour | The fuel level of the vehicle you use cannot drop below a full tank while the switch is on. |
| Preconditions | You are in a vehicle with a fuel tank. |
| Success condition | The fuel arc of the speedometer stays full on a long drive. |
| Failure behaviour | Not in a vehicle: nothing happens until you get into one. |
| Side effects | Switching off lets the tank drain normally again. |
| Risk | Normal |
| Supported builds | 1.0.2.1 |
| In-game test | Switch on, drive a few miles, watch the fuel arc. Confirmed in game 2026-12-20. |
| Spec checked against the code | 2026-12-20 |

## vehicle.jump

*Handling › Jump*

| Property | Definition |
|---|---|
| Feature ID | `vehicle.jump` |
| Expected behaviour | Throws the vehicle you are using up into the air, keeping its speed. |
| Preconditions | You are in a vehicle. |
| Success condition | The vehicle jumps about 9 m/s upwards. |
| Failure behaviour | Not in a vehicle: the note 'Not in a vehicle'. |
| Side effects | The landing can damage the vehicle as any jump does. |
| Risk | Normal |
| Supported builds | 1.0.2.1 |
| In-game test | Drive on an open road, VEHICLE › Handling › Jump. |
| Spec checked against the code | 2026-12-20 |

## vehicle.repair

*This vehicle › Repair › REPAIR*

| Property | Definition |
|---|---|
| Feature ID | `vehicle.repair` |
| Expected behaviour | Repairs the vehicle you are using completely: body, engine and petrol tank to full health, dirt cleaned off. |
| Preconditions | You are in a vehicle (driving or as a passenger) or getting into one. |
| Success condition | Dents and broken parts are gone, the engine runs smoothly, the note 'Vehicle repaired' shows. |
| Failure behaviour | Not in a vehicle: the note 'Not in a vehicle', nothing else happens. |
| Side effects | Only the vehicle you are using; other vehicles, the player and the world are unchanged. |
| Risk | Normal |
| Supported builds | 1.0.2.1 |
| In-game test | Crash a car until it smokes, open the menu, VEHICLE › This vehicle › REPAIR. Then try it on foot. |
| Spec checked against the code | 2026-12-20 |

## vehicle.speed-boost

*Handling › Speed boost*

| Property | Definition |
|---|---|
| Feature ID | `vehicle.speed-boost` |
| Expected behaviour | Adds about 15 m/s (54 kph) to the vehicle's forward speed at once. |
| Preconditions | You are in a vehicle. |
| Success condition | The vehicle jumps forward faster. |
| Failure behaviour | Not in a vehicle: the note 'Not in a vehicle'. |
| Side effects | Only the vehicle's speed. |
| Risk | Normal |
| Supported builds | 1.0.2.1 |
| In-game test | Drive slowly on a straight road, VEHICLE › Handling › Speed boost. |
| Spec checked against the code | 2026-12-20 |

## vehicle.stop

*Handling › Stop*

| Property | Definition |
|---|---|
| Feature ID | `vehicle.stop` |
| Expected behaviour | Stops the vehicle you are using at once. |
| Preconditions | You are in a vehicle. |
| Success condition | The vehicle stands still. |
| Failure behaviour | Not in a vehicle: the note 'Not in a vehicle'. |
| Side effects | Only the vehicle's speed; passengers stay in. |
| Risk | Normal |
| Supported builds | 1.0.2.1 |
| In-game test | Drive fast, VEHICLE › Handling › Stop. |
| Spec checked against the code | 2026-12-20 |

## vehicle.vehicle-weight

*Handling › Vehicle weight*

| Property | Definition |
|---|---|
| Feature ID | `vehicle.vehicle-weight` |
| Expected behaviour | Holds the mass of the car you drive at x1.25, x1.5 or x2 of its own; Normal puts its own weight back. |
| Preconditions | You drive a vehicle; the game build matches (the code bytes are checked before use). |
| Success condition | The log says 'vehicle weight: X kg -> Y kg'; the car spins its wheels less under a lot of engine power. |
| Failure behaviour | Another game build or unreadable memory: the row does nothing and the log says why; no crash (guarded reads and writes). |
| Side effects | Only the car you drive; leaving it gives it its own weight back. |
| Risk | Normal |
| Supported builds | 1.0.2.1 |
| In-game test | Engine power x10, Vehicle weight x2, accelerate from standing; compare with Normal. Read the log line. |
| Spec checked against the code | 2026-12-20 |

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
