# Menu: VEHICLE

Every row of this group as the menu shows it. **Maturity**: see [[Feature maturity|Feature-maturity]]. **Spec**: the feature's specification with acceptance criteria, where written.

## This vehicle

**Repair**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Repair › REPAIR | action | Released | normal | [`vehicle.repair`](Feature-specifications#vehiclerepair) |
| Repair › CLEAN | action | Stable | normal | [`vehicle.clean`](Feature-specifications#vehicleclean) |
| Fix tyres | action | Released | normal | [`vehicle.fix-tyres`](Feature-specifications#vehiclefix-tyres) |
| Flip upright | action | Released | normal | [`vehicle.flip-upright`](Feature-specifications#vehicleflip-upright) |
| Auto repair | toggle | Released | normal | – |
| Explode | action | Released | normal | [`vehicle.explode`](Feature-specifications#vehicleexplode) |

**Protection**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Indestructible | toggle | Released | normal | [`vehicle.indestructible`](Feature-specifications#vehicleindestructible) |
| Seatbelt (never fall off) | toggle | Released | normal | – |
| Car alarms off | toggle | Testing | normal | – |
| No explosion on contact | toggle | Lab | normal | – |
| Reinforced vehicle | toggle | Lab | normal | – |
| Survives heavy explosions | toggle | Known gap | normal | – |
| No homing-missile lock-on | toggle | Lab | normal | – |
| Invisible vehicle | toggle | Released | normal | – |

**Doors, lights, engine**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Engine › START | action | Released | normal | – |
| Engine › KEEP OFF | toggle | Stable | normal | – |
| Police siren on / off | action | Released | normal | – |
| Locks › LOCK | action | Released | normal | – |
| Locks › UNLOCK | action | Released | normal | – |
| Locks › HOTWIRE | action | Stable | normal | – |
| Doors › OPEN | action | Released | normal | – |
| Doors › CLOSE | action | Released | normal | – |
| Lights › ON | action | Released | normal | – |
| Lights › NORMAL | action | Released | normal | – |
| Radio: next track on NUM * | toggle | Lab | normal | – |
| Radio: skip forward | action | Lab | normal | – |
| Panel: Model ID | action | Released | normal | – |

## Handling

**Controls**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Left click does not accelerate | toggle | Released | normal | – |
| Jump | action | Released | normal | [`vehicle.jump`](Feature-specifications#vehiclejump) |
| Vehicle jump key | choice | Testing | normal | – |
| Stop | action | Released | normal | [`vehicle.stop`](Feature-specifications#vehiclestop) |
| No gravity | toggle | Stable | normal | – |

**Speed**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Engine power | choice | Released | normal | – |
| Power control | choice | Testing | normal | – |
| Vehicle weight | choice | Testing | normal | [`vehicle.vehicle-weight`](Feature-specifications#vehiclevehicle-weight) |
| Speed boost | action | Released | normal | [`vehicle.speed-boost`](Feature-specifications#vehiclespeed-boost) |
| Top speed | choice | Lab | normal | – |

**Speedometer, trip and navigation**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Speedometer | toggle | Released | normal | [`hud.speedometer`](Feature-specifications#hudspeedometer) |
| Speedometer look | choice | Released | normal | – |
| Speedometer position | choice | Released | normal | – |
| Cruise control keys | toggle | Released | normal | – |
| Cruise control on / off | action | Released | normal | – |
| Trip computer (NUM 3) | toggle | Released | normal | – |
| Navigation widget | choice | Testing | normal | – |
| Story meters widget | choice | Testing | normal | [`hud.story-meters`](Feature-specifications#hudstory-meters) |
| Arrange widgets on the screen | action | Released | normal | – |
| Weather widget size | choice | Released | normal | – |
| Speedometer size | choice | Released | normal | – |
| Navigation widget size | choice | Released | normal | – |
| Story meters size | choice | Released | normal | – |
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

**Police and service**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Police and service version › Police & service version | choice | Released | normal | – |
| Police and service version › SPAWN | action | Released | normal | – |
| Police look on this car (stays a normal car) | action | Released | risky | – |
| Police car to keep (the one you sit in) | action | Released | risky | – |
| Make this police car mine (siren and look) | action | Released | risky | – |

**My vehicles**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Register as personal vehicle | action | Released | normal | – |
| My vehicle › My vehicle | choice | Released | normal | – |
| My vehicle › SPAWN | action | Released | normal | – |
| My vehicle › + GET IN | action | Released | normal | – |
| My vehicle › REMOVE | action | Released | normal | – |
| Add the vehicle I sit in | action | Released | normal | – |
| Auto-add my vehicles | toggle | Lab | normal | – |
| No key needed for spawned vehicles | toggle | Released | normal | – |
| Spawn a copy of my vehicle | action | Released | normal | – |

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
| Save this car with its parts | row | Released | normal | – |
| Saved car › Saved car | row | Released | normal | – |
| Saved car › SPAWN + GET IN | row | Released | normal | – |
| Saved car › UPDATE | row | Released | normal | – |
| Forget a saved car › Car to forget | row | Released | normal | – |
| Forget a saved car › FORGET | row | Released | normal | – |
| Panel: Garages and cars | action | Stable | normal | – |

## Workshop

**Parts**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Prepare for the workshop (no tracker, registered) | action | Released | normal | – |
| Upgrade › Upgrade | choice | Stable | normal | – |
| Upgrade › INSTALL | action | Stable | normal | – |
| Interior colour | choice | Lab | normal | – |

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
