# Menu: VEHICLE

Every row of this group as the menu shows it. **Maturity**: see [[Feature maturity|Feature-maturity]]. **Spec**: the feature's specification with acceptance criteria, where written.

## This vehicle

**Repair**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Repair › REPAIR | action | Stable | normal | [`vehicle.repair`](Feature-specifications#vehiclerepair) |
| Repair › CLEAN | action | Stable | normal | [`vehicle.clean`](Feature-specifications#vehicleclean) |
| Fix tyres | action | Stable | normal | [`vehicle.fix-tyres`](Feature-specifications#vehiclefix-tyres) |
| Back on its wheels | action | Stable | normal | [`vehicle.flip-upright`](Feature-specifications#vehicleflip-upright) |
| Auto repair | toggle | Stable | normal | – |
| Explode | action | Stable | normal | [`vehicle.explode`](Feature-specifications#vehicleexplode) |

**Protection**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Indestructible | toggle | Stable | normal | [`vehicle.indestructible`](Feature-specifications#vehicleindestructible) |
| Always strapped in | toggle | Stable | normal | – |
| Car alarms off | toggle | Testing | normal | – |
| No explosion on contact | toggle | Lab | normal | – |
| Reinforced vehicle | toggle | Lab | normal | – |
| Survives heavy explosions | toggle | Known gap | normal | – |
| No homing-missile lock-on | toggle | Lab | normal | – |
| Invisible vehicle | toggle | Stable | normal | – |

**Doors, lights, engine**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Engine › START | action | Released | normal | – |
| Engine › KEEP OFF | toggle | Stable | normal | – |
| Police siren on / off | action | Released | normal | – |
| Locks › LOCK | action | Stable | normal | – |
| Locks › UNLOCK | action | Stable | normal | – |
| Locks › HOTWIRE | action | Stable | normal | – |
| Doors › OPEN | action | Stable | normal | – |
| Doors › CLOSE | action | Stable | normal | – |
| Lights › ON | action | Released | normal | – |
| Lights › NORMAL | action | Released | normal | – |
| Horn › Horn: how | choice | Released | normal | – |
| Horn › SOUND | action | Testing | normal | – |
| Blinkers › LEFT | action | Testing | normal | – |
| Blinkers › RIGHT | action | Testing | normal | – |
| Blinkers › HAZARDS | action | Testing | normal | – |

**Radio**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Your own radio › ON AIR | toggle | Testing | normal | – |
| Your own radio › BACK | action | Testing | normal | – |
| Your own radio › PLAY / PAUSE | action | Testing | normal | – |
| Your own radio › NEXT | action | Testing | normal | – |
| Radio: next track on NUM * | toggle | Lab | normal | – |
| Radio: skip forward | action | Lab | normal | – |
| Radio on and off › ON | action | Lab | normal | – |
| Radio on and off › OFF | action | Lab | normal | – |
| Panel: Model ID | action | Released | normal | – |

## Handling

**Controls**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Left click does not accelerate | toggle | Released | normal | – |
| Jump | action | Stable | normal | [`vehicle.jump`](Feature-specifications#vehiclejump) |
| Vehicle jump key | choice | Stable | normal | – |
| Stop | action | Stable | normal | [`vehicle.stop`](Feature-specifications#vehiclestop) |
| No gravity | toggle | Stable | normal | – |
| Grip | choice | Stable | normal | – |

**Speed**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Engine power | choice | Released | normal | – |
| Power control | choice | Testing | normal | – |
| Vehicle weight | choice | Lab | normal | [`vehicle.vehicle-weight`](Feature-specifications#vehiclevehicle-weight) |
| Speed boost | action | Stable | normal | [`vehicle.speed-boost`](Feature-specifications#vehiclespeed-boost) |
| Top speed | choice | Lab | normal | – |

**Keyboard**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Smooth driving with the keyboard | choice | Testing | normal | – |
| Smooth driving in missions too | toggle | Testing | normal | – |

**For each model**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Each model drives its own way | toggle | Lab | normal | – |
| Ready set › Ready set | choice | Lab | normal | – |
| Ready set › APPLY | action | Lab | normal | – |
| Keep for this model | action | Lab | normal | – |
| Kept models › Kept models | choice | Lab | normal | – |
| Kept models › REMOVE | action | Lab | normal | – |

**Speedometer, trip and navigation**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Speedometer | toggle | Released | normal | [`hud.speedometer`](Feature-specifications#hudspeedometer) |
| Speedometer look | choice | Released | normal | – |
| Speedometer position | choice | Released | normal | – |
| Cruise control keys | toggle | Stable | normal | – |
| Cruise control on / off | action | Stable | normal | – |
| Trip computer (NUM 3) | toggle | Released | normal | – |
| Trip computer widget | choice | Testing | normal | – |
| Navigation widget | choice | Testing | normal | – |
| Navigation look | choice | Testing | normal | – |
| Story meters widget | choice | Released | normal | [`hud.story-meters`](Feature-specifications#hudstory-meters) |
| Arrange widgets on the screen | action | Testing | normal | – |
| Hide all widgets | toggle | Released | normal | [`hud.hide-all`](Feature-specifications#hudhide-all) |
| Put all widgets back | action | Released | normal | – |

**Fuel and nitro**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Infinite fuel (tank never drops) | toggle | Stable | normal | [`vehicle.infinite-fuel`](Feature-specifications#vehicleinfinite-fuel) |
| Keep the tank full (refill) | toggle | Stable | normal | – |
| Nitrous capacity | choice | Stable | normal | – |
| Infinite nitro | toggle | Stable | normal | – |
| Panel: Fuel and nitrous | action | Released | normal | – |

## Garage

**By name**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Spawn by name or key | action | Stable | normal | – |

**Standout vehicles**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Standout vehicle › Standout vehicle | choice | Lab | normal | – |
| Standout vehicle › SPAWN | action | Lab | normal | – |

**Police and service**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Police and service version › Police & service version | choice | Released | normal | – |
| Police and service version › SPAWN | action | Stable | normal | – |
| Police look on this car (stays a normal car) | action | Released | risky | – |
| Police car to keep (the one you sit in) | action | Released | risky | [`garage.police-keep`](Feature-specifications#garagepolice-keep) |
| Make this police car mine (siren and look) | action | Released | risky | [`garage.police-own`](Feature-specifications#garagepolice-own) |

**My vehicles**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Register as personal vehicle | action | Released | risky | [`garage.register`](Feature-specifications#garageregister) |
| My vehicle › My vehicle | choice | Released | normal | – |
| My vehicle › SPAWN | action | Stable | normal | – |
| My vehicle › + GET IN | action | Stable | normal | – |
| My vehicle › REMOVE | action | Stable | normal | – |
| Add the vehicle I sit in | action | Stable | normal | – |
| Auto-add my vehicles | toggle | Lab | normal | – |
| Pictures of your cars | toggle | Lab | normal | – |
| Delete the pictures of your cars | action | Released | normal | – |
| No key needed for spawned vehicles | toggle | Released | normal | – |
| Spawn a copy of my vehicle | action | Stable | normal | – |

**Garages**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| All garages: 10 spots | toggle | Lab | risky | [`garage.ten-spots`](Feature-specifications#garageten-spots) |
| Garage copy › Car | choice | Released | normal | – |
| Garage copy › Into | choice | Released | normal | – |
| Garage copy › COPY | action | Stable | risky | [`garage.copy`](Feature-specifications#garagecopy) |
| Garage copy › REMOVE | action | Lab | risky | [`garage.remove-copy`](Feature-specifications#garageremove-copy) |

**Saved cars**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Save this car with its parts | action | Stable | normal | – |
| Saved car › Saved car | choice | Released | normal | – |
| Saved car › SPAWN + GET IN | action | Testing | normal | – |
| Saved car › UPDATE | action | Testing | normal | – |
| Forget a saved car › Car to forget | choice | Released | normal | – |
| Forget a saved car › FORGET | action | Stable | normal | – |
| Panel: Garages and cars | action | Stable | normal | – |

## Workshop

**Stance and tyres**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Tyres › Tyre set | choice | Released | normal | – |
| Tyres › FIT | action | Stable | normal | – |
| Kind of tyre | choice | Testing | normal | – |
| Stance › Stance | choice | Released | normal | – |
| Stance › - | action | Stable | normal | – |
| Stance › + | action | Stable | normal | – |
| Stance › UNDO | action | Stable | normal | – |
| Stance: where | choice | Testing | normal | – |

**Stickers**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Stickers › Stickers: place | choice | Testing | normal | – |
| Stickers › - | action | Testing | normal | – |
| Stickers › + | action | Testing | normal | – |
| Stickers › REMOVE | action | Testing | normal | – |
| Stickers › UNDO | action | Testing | normal | – |
| Stickers: live picture | action | Testing | normal | – |

**Parts**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Prepare for the workshop (no tracker, registered) | action | Released | normal | [`garage.workshop-ready`](Feature-specifications#garageworkshop-ready) |
| Upgrade › Upgrade | choice | Stable | normal | – |
| Upgrade › INSTALL | action | Stable | normal | – |
| Interior colour | choice | Lab | normal | – |
| Vehicle studio | action | Testing | normal | – |
| Workshop at repair shops | choice | Testing | normal | – |

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
