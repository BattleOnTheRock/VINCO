# Feature specifications

Each feature gets a short specification with clear acceptance criteria. Source: [`specs/features.toml`](https://github.com/BattleOnTheRock/VINCO/blob/main/specs/features.toml). Features that change the save carry three more criteria (what is written, after a reload, undo).

41 features are specified so far (rows of the menu and built-in mods); the other rows show *–* on the menu pages. Every new feature gets one.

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

## garage.police-keep

*Garage › Police car to keep (the one you sit in)*

| Property | Definition |
|---|---|
| Feature ID | `garage.police-keep` |
| Expected behaviour | Registers the police car you sit in as yours, without its trackers. |
| Preconditions | You sit in a police car. |
| Success condition | The car can be kept in a garage. |
| Failure behaviour | Not in a police car: a note. With Save protection on Locked, or after your No: the reason, nothing changes. |
| Side effects | None known. |
| Risk | Risky |
| Supported builds | 1.0.2.1 |
| Written into the save | Most likely which cars are yours (nobody has checked it yet). |
| After a save and reload | Not checked. |
| Undo | None in the menu: an older save or the copy of your saves. |
| In-game test | Sit in a police car, use the row, park it, save, load. |
| Spec checked against the code | 2026-12-24 |

## garage.police-own

*Garage › Make this police car mine (siren and look)*

| Property | Definition |
|---|---|
| Feature ID | `garage.police-own` |
| Expected behaviour | Takes over the police car with its siren and look. |
| Preconditions | You sit in a police car. |
| Success condition | The siren works for you and the car stays. |
| Failure behaviour | Not in a police car: a note. With Save protection on Locked, or after your No: the reason, nothing changes. |
| Side effects | None known. |
| Risk | Risky |
| Supported builds | 1.0.2.1 |
| Written into the save | Most likely which cars are yours (nobody has checked it yet). |
| After a save and reload | Not checked. |
| Undo | None in the menu: an older save or the copy of your saves. |
| In-game test | As Police car to keep. |
| Spec checked against the code | 2026-12-24 |

## garage.register

*Garage › Register as personal vehicle*

| Property | Definition |
|---|---|
| Feature ID | `garage.register` |
| Expected behaviour | Makes the vehicle you use one of your own. |
| Preconditions | You are in a vehicle. |
| Success condition | The game marks the car as yours. |
| Failure behaviour | Not in a vehicle: a note, nothing else. With Save protection on Locked, or after your No: the reason, nothing changes. |
| Side effects | Trackers stay; Repair › CLEAN takes them off. |
| Risk | Risky |
| Supported builds | 1.0.2.1 |
| Written into the save | Most likely which cars are yours (nobody has checked it yet). |
| After a save and reload | Not checked. |
| Undo | None in the menu: an older save or the copy of your saves. |
| In-game test | Use it in a car from the street, save, load, look for the car. |
| Spec checked against the code | 2026-12-24 |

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

## garage.workshop-ready

*Workshop › Prepare for the workshop (no tracker, registered)*

| Property | Definition |
|---|---|
| Feature ID | `garage.workshop-ready` |
| Expected behaviour | Cleans the vehicle and registers it in one go. |
| Preconditions | You are in a vehicle. |
| Success condition | A workshop accepts the car. |
| Failure behaviour | Not in a vehicle: a note. With Save protection on Locked, or after your No: the reason, nothing changes. |
| Side effects | None known. |
| Risk | Normal |
| Supported builds | 1.0.2.1 |
| Written into the save | The owner, the stolen mark and the trackers of a car you keep. |
| After a save and reload | As Repair › CLEAN. |
| Undo | None in the menu; a car you do not keep is not in the save. |
| In-game test | Steal a car, use the row, drive into a workshop. |
| Spec checked against the code | 2026-12-24 |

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

## me.training-freeze

*Vitals › Freeze training (never drops)*

| Property | Definition |
|---|---|
| Feature ID | `me.training-freeze` |
| Expected behaviour | Keeps the training at the values it has. |
| Preconditions | The game's record of your training was found. |
| Success condition | The levels do not drop after days without a workout. |
| Failure behaviour | The reason as a note, the values run on. With Save protection on Locked, or after your No: the reason, nothing changes. |
| Side effects | Workouts still count upwards as the row's text says. |
| Risk | Normal |
| Supported builds | 1.0.2.1 |
| Written into the save | The kept levels, whenever the game would lower them. |
| After a save and reload | The kept values are in the save; the switch itself is the menu's. |
| Undo | Switch it off: from then on the game counts again. What it kept stays. |
| In-game test | Switch it on, let two days of the game pass, compare the levels. |
| Spec checked against the code | 2026-12-24 |

## me.training-low

*Vitals › Training level › LOW*

| Property | Definition |
|---|---|
| Feature ID | `me.training-low` |
| Expected behaviour | Sets the training to level 1, after a question. |
| Preconditions | The game's record of your training was found. |
| Success condition | The game shows level 1. |
| Failure behaviour | The reason as a note, nothing is written. With Save protection on Locked, or after your No: the reason, nothing changes. |
| Side effects | The question says when a fifth level would be lost. |
| Risk | Normal |
| Supported builds | 1.0.2.1 |
| Written into the save | The levels, points and workouts of the training. |
| After a save and reload | Kept after a save and reload. |
| Undo | Training level › SET with the level of before; a fifth level only with an older save. |
| In-game test | As Training level › SET. |
| Spec checked against the code | 2026-12-24 |

## me.training-max

*Vitals › Training level › MAX*

| Property | Definition |
|---|---|
| Feature ID | `me.training-max` |
| Expected behaviour | Sets the training to level 4. |
| Preconditions | The game's record of your training was found. |
| Success condition | The game shows level 4. |
| Failure behaviour | The reason as a note, nothing is written. With Save protection on Locked, or after your No: the reason, nothing changes. |
| Side effects | A fifth level is left as it is. |
| Risk | Normal |
| Supported builds | 1.0.2.1 |
| Written into the save | The levels, points and workouts of the training. |
| After a save and reload | Kept after a save and reload. |
| Undo | Training level › SET with the level of before. |
| In-game test | As Training level › SET. |
| Spec checked against the code | 2026-12-24 |

## me.training-set

*Vitals › Training level › SET*

| Property | Definition |
|---|---|
| Feature ID | `me.training-set` |
| Expected behaviour | Sets strength, cardio and focus to the chosen level, and health and stamina with it. |
| Preconditions | The game's record of your training was found. |
| Success condition | The game shows the level. |
| Failure behaviour | The reason as a note, nothing is written. With Save protection on Locked, or after your No: the reason, nothing changes. |
| Side effects | The other character's training stays. |
| Risk | Normal |
| Supported builds | 1.0.2.1 |
| Written into the save | The levels, points and workouts of the training. |
| After a save and reload | Kept after a save and reload. |
| Undo | The same row with the level of before. |
| In-game test | Note your level, set another, look at the game's page of your state, set the old one. |
| Spec checked against the code | 2026-12-24 |

## me.uniform-pieces

*Look › Unlock the uniform pieces in your wardrobe*

| Property | Definition |
|---|---|
| Feature ID | `me.uniform-pieces` |
| Expected behaviour | Puts the pieces of uniforms into your wardrobe as owned. |
| Preconditions | You are in the world. |
| Success condition | The wardrobe at home shows the pieces. |
| Failure behaviour | The reason as a note. With Save protection on Locked, or after your No: the reason, nothing changes. |
| Side effects | None known. |
| Risk | Risky |
| Supported builds | 1.0.2.1 |
| Written into the save | The clothes you own. |
| After a save and reload | Kept after a save and reload. |
| Undo | None in the menu: an older save or the copy of your saves. |
| In-game test | Use the row, open the wardrobe at home. |
| Spec checked against the code | 2026-12-24 |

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

## money.deposit

*Items & money › Bank › DEPOSIT*

| Property | Definition |
|---|---|
| Feature ID | `money.deposit` |
| Expected behaviour | Books the chosen amount into your account, as a deposit of the game's own. |
| Preconditions | You are in the world, not in the middle of a save. |
| Success condition | The bank app of the game shows the new balance. |
| Failure behaviour | The reason as a note, nothing is booked. With Save protection on Locked, or after your No: the reason, nothing changes. |
| Side effects | Later limits and payouts of the story may be off. |
| Risk | Risky |
| Supported builds | 1.0.2.1 |
| Written into the save | The balance of the account. |
| After a save and reload | Kept after a save and reload. |
| Undo | Spend it. Else an older save or the copy of your saves. |
| In-game test | Deposit a small amount, look into the bank app, save, load, look again. |
| Spec checked against the code | 2026-12-24 |

## money.wallet

*Items & money › Cash › ADD*

| Property | Definition |
|---|---|
| Feature ID | `money.wallet` |
| Expected behaviour | Books the chosen amount into your wallet, through the game's own inventory. |
| Preconditions | You are in the world, not in the middle of a save. |
| Success condition | The money on the screen grows by the amount. |
| Failure behaviour | The reason as a note, nothing is booked. With Save protection on Locked, or after your No: the reason, nothing changes. |
| Side effects | Later limits and payouts of the story may be off. |
| Risk | Risky |
| Supported builds | 1.0.2.1 |
| Written into the save | The money in your wallet. |
| After a save and reload | Kept after a save and reload. |
| Undo | Spend it. Else an older save or the copy of your saves. |
| In-game test | Add a small amount, look at the money, save, load, look again. |
| Spec checked against the code | 2026-12-24 |

## money.wallet-items

*Items & money › Food and drinks: top up*

| Property | Definition |
|---|---|
| Feature ID | `money.wallet-items` |
| Expected behaviour | Fills the food and drinks in your bag up. |
| Preconditions | You are in the world, not in the middle of a save. |
| Success condition | The bag of the game shows more of them. |
| Failure behaviour | The reason as a note, nothing is booked. With Save protection on Locked, or after your No: the reason, nothing changes. |
| Side effects | Only the things named. |
| Risk | Normal |
| Supported builds | 1.0.2.1 |
| Written into the save | The things in your bag. |
| After a save and reload | Kept with the save that is made afterwards. |
| Undo | Use them up. Else an older save or the copy of your saves. |
| In-game test | Note the number of one drink, use the row, look into the bag. |
| Spec checked against the code | 2026-12-24 |

## saves.protection

*System › Save protection*

| Property | Definition |
|---|---|
| Feature ID | `saves.protection` |
| Expected behaviour | Asks once before the first change after a load that stays in your save (Ask), refuses all of them (Locked), or does nothing (Off). It holds for rows, row keys and Lua mods. |
| Preconditions | None. |
| Success condition | Ask: a question with what stays, and YES, THIS SESSION. Locked: the row says why it does nothing. |
| Failure behaviour | The saves cannot be copied: nothing is changed, a note says why. |
| Side effects | Before the first change of a session the save folder is copied into VINCO's own folder; the newest ten copies stay. |
| Risk | Normal |
| Supported builds | 1.0.2.1 |
| In-game test | Load, press Bank › DEPOSIT: the question. Cancel. Set Locked, press it again: the reason. Set Ask. |
| Spec checked against the code | 2026-12-24 |

## saves.start-place

*System › Where you start after loading*

| Property | Definition |
|---|---|
| Feature ID | `saves.start-place` |
| Expected behaviour | After every load, also at the start of the game, you stand where the game was saved: the same place and direction, with the same view, health, armour, weapon in hand and its ammunition. If you were driving, you sit in your car with its damage, dirt, flat tyres and open doors, and it goes on as fast as it was once you see it. No key is needed. |
| Preconditions | The game has saved once with this version, and Mods follow your saves is on. |
| Success condition | The loading page goes and you stand where you saved. The page Saves says "Taken back to where you saved". |
| Failure behaviour | You stay where the game put you, and a note, the page Saves or the log says why. |
| Side effects | Nothing is written into the save. The car is a copy unless the game gave yours back; the copy needs experimental spawning. In a mission and with the police after you, nothing is done. |
| Risk | Normal |
| Supported builds | 1.0.2.1 |
| In-game test | Save in the open, walk 200 m, load that save: you stand at the first place. The same in a car that drives, and in one that is damaged. Then the other two choices. |
| Spec checked against the code | 2026-12-26 |

## saves.states

*System › Mods follow your saves*

| Property | Definition |
|---|---|
| Feature ID | `saves.states` |
| Expected behaviour | Keeps the data of all mods with every save of the game and brings it back when that save is loaded. |
| Preconditions | The game has saved at least once while VINCO ran. |
| Success condition | After loading an older save, what you bought from a mod later is gone, and a note says so. |
| Failure behaviour | The save is not known: the mods keep what they have, and those that sell something ask. |
| Side effects | Settings and keys of the mods stay. The data from before the load can be put back on the page Saves. |
| Risk | Normal |
| Supported builds | 1.0.2.1 |
| In-game test | Save by hand, buy a car from the mod Car trade, load that save: the cars and the money are as they were. |
| Spec checked against the code | 2026-12-24 |

## story.relationship

*Story › Relationship › SET*

| Property | Definition |
|---|---|
| Feature ID | `story.relationship` |
| Expected behaviour | Sets once how Jason and Lucia stand to each other, after a question. |
| Preconditions | The value can be read. |
| Success condition | Relationship now shows the new tier. |
| Failure behaviour | A note, nothing is written. With Save protection on Locked, or after your No: the reason, nothing changes. |
| Side effects | Scenes of the story may be other ones. |
| Risk | Risky |
| Supported builds | 1.0.2.1 |
| Written into the save | The tier of the relationship. |
| After a save and reload | Most likely kept (nobody has checked it yet). |
| Undo | The same row with the tier of before, which Relationship now shows. |
| In-game test | Note the tier, set another, read it back, set the old one. |
| Spec checked against the code | 2026-12-24 |

## story.status-hold

*Story › Hold both criminal statuses at the targets*

| Property | Definition |
|---|---|
| Feature ID | `story.status-hold` |
| Expected behaviour | Writes both statuses again whenever the game changes them. |
| Preconditions | Both values can be read. |
| Success condition | Both rows with the status now stay at the targets. |
| Failure behaviour | A note, the switch stays off. With Save protection on Locked, or after your No: the reason, nothing changes. |
| Side effects | What depends on the status may be other than in the story. |
| Risk | Risky |
| Supported builds | 1.0.2.1 |
| Written into the save | Both criminal statuses. |
| After a save and reload | Most likely kept (nobody has checked it yet). |
| Undo | OFF writes the values of before back. |
| In-game test | Switch it on, change one with SET, wait ten seconds, switch it off. |
| Spec checked against the code | 2026-12-24 |

## story.status-jason

*Story › Jason's criminal status › SET*

| Property | Definition |
|---|---|
| Feature ID | `story.status-jason` |
| Expected behaviour | Sets Jason's criminal status once, after a question. |
| Preconditions | The value can be read. |
| Success condition | Jason criminal status now shows it. |
| Failure behaviour | A note, nothing is written. With Save protection on Locked, or after your No: the reason, nothing changes. |
| Side effects | What depends on the status may be other than in the story. |
| Risk | Risky |
| Supported builds | 1.0.2.1 |
| Written into the save | Jason's criminal status. |
| After a save and reload | Most likely kept (nobody has checked it yet). |
| Undo | The same row with the status of before. |
| In-game test | As Relationship › SET. |
| Spec checked against the code | 2026-12-24 |

## story.status-lucia

*Story › Lucia's criminal status › SET*

| Property | Definition |
|---|---|
| Feature ID | `story.status-lucia` |
| Expected behaviour | Sets Lucia's criminal status once, after a question. |
| Preconditions | The value can be read. |
| Success condition | Lucia criminal status now shows it. |
| Failure behaviour | A note, nothing is written. With Save protection on Locked, or after your No: the reason, nothing changes. |
| Side effects | What depends on the status may be other than in the story. |
| Risk | Risky |
| Supported builds | 1.0.2.1 |
| Written into the save | Lucia's criminal status. |
| After a save and reload | Most likely kept (nobody has checked it yet). |
| Undo | The same row with the status of before. |
| In-game test | As Relationship › SET. |
| Spec checked against the code | 2026-12-24 |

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

## wanted.crime-record

*Wanted › Clear my crime record*

| Property | Definition |
|---|---|
| Feature ID | `wanted.crime-record` |
| Expected behaviour | Clears the crimes the game has noted for you. |
| Preconditions | Labs on. |
| Success condition | Nobody has seen the effect yet. |
| Failure behaviour | Labs off: the row is locked. With Save protection on Locked, or after your No: the reason, nothing changes. |
| Side effects | Not known. |
| Risk | Normal |
| Supported builds | 1.0.2.1 |
| Written into the save | Most likely your crime record (nobody has checked it yet). |
| After a save and reload | Not checked. |
| Undo | None in the menu: an older save or the copy of your saves. |
| In-game test | Commit a crime, use the row, watch what the police do. |
| Spec checked against the code | 2026-12-24 |

## weapons.give-every

*Weapons › Give weapons › EVERY WEAPON*

| Property | Definition |
|---|---|
| Feature ID | `weapons.give-every` |
| Expected behaviour | Gives you every weapon of the weapon wheel. |
| Preconditions | You are in the world, on foot or in a vehicle. |
| Success condition | The wheel shows them; a note names the number. |
| Failure behaviour | A note says how many the game refused. With Save protection on Locked, or after your No: the reason, nothing changes. |
| Side effects | Money and goods stay. |
| Risk | Normal |
| Supported builds | 1.0.2.1 |
| Written into the save | Most likely the weapons you own (nobody has checked it yet). |
| After a save and reload | Not checked. |
| Undo | None in the menu: an older save or the copy of your saves. |
| In-game test | Save, use the row, save in another place, load both and compare the wheel. |
| Spec checked against the code | 2026-12-24 |

## weapons.give-set

*Weapons › Weapon set › GIVE*

| Property | Definition |
|---|---|
| Feature ID | `weapons.give-set` |
| Expected behaviour | Gives you the weapons of the chosen set. |
| Preconditions | You are in the world. |
| Success condition | The wheel shows them. |
| Failure behaviour | A note says how many the game refused. With Save protection on Locked, or after your No: the reason, nothing changes. |
| Side effects | Money and goods stay. |
| Risk | Normal |
| Supported builds | 1.0.2.1 |
| Written into the save | Most likely the weapons you own (nobody has checked it yet). |
| After a save and reload | Not checked. |
| Undo | None in the menu: an older save or the copy of your saves. |
| In-game test | As EVERY WEAPON. |
| Spec checked against the code | 2026-12-24 |

## world.reveal-map

*Go to › Reveal the whole map*

| Property | Definition |
|---|---|
| Feature ID | `world.reveal-map` |
| Expected behaviour | Uncovers the whole map, after a question. |
| Preconditions | You are in the world. |
| Success condition | No fog is left on the map. |
| Failure behaviour | A note says that it did not work. With Save protection on Locked, or after your No: the reason, nothing changes. |
| Side effects | Show the whole map (fog hidden) only hides the fog and changes no save. |
| Risk | Risky |
| Supported builds | 1.0.2.1 |
| Written into the save | Which places count as discovered. |
| After a save and reload | Most likely kept (nobody has checked it yet). |
| Undo | None in the menu: an older save or the copy of your saves. |
| In-game test | Save, use the row, save in another place, load the older save: the fog is back. |
| Spec checked against the code | 2026-12-24 |

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
