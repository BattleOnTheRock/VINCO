# Menu: WORLD

Every row of this group as the menu shows it. **Maturity**: see [[Feature maturity|Feature-maturity]]. **Spec**: the feature's specification with acceptance criteria, where written.

## Time & weather

**Time**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Hour › +1 H | action | Stable | normal | – |
| Time of day › 07:00 | action | Stable | normal | – |
| Time of day › 12:00 | action | Stable | normal | – |
| Time of day › 19:00 | action | Stable | normal | – |
| Time of day › 00:00 | action | Stable | normal | – |
| Stop the clock | toggle | Stable | normal | – |
| Same time as your PC | toggle | Stable | normal | – |
| Game speed | choice | Stable | normal | – |

**Weather**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Weather › Weather | choice | Released | normal | – |
| Weather › APPLY | action | Released | normal | – |
| Weather › NORMAL | action | Released | normal | – |
| Weather stays like this | toggle | Released | normal | – |
| Weather widget | choice | Released | normal | – |
| Widget position | choice | Released | normal | – |
| Widget units | choice | Released | normal | – |

**Water and roads**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Ocean waves | choice | Testing | normal | – |
| Water level | choice | Testing | normal | – |
| Wet roads | choice | Lab | normal | – |
| Water and roads: back to normal | action | Released | normal | – |

**Weather fix**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Fix game weather | toggle | Lab | normal | – |
| Season | choice | Lab | normal | – |
| Let go of stuck weather | toggle | Lab | normal | – |
| Timed weather ends properly | toggle | Lab | normal | – |
| Rain | choice | Released | normal | – |
| Wind speed | choice | Released | normal | – |
| Game weather list › Game weather list | choice | Released | normal | – |
| Game weather list › APPLY | action | Released | normal | – |
| Panel: Weather fix | action | Lab | normal | – |

## City

**Events**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Lightning › FLASH | action | Stable | normal | – |
| Lightning › STRIKE | action | Stable | normal | – |
| Change gravity | toggle | Stable | normal | – |
| Gravity | choice | Released | normal | – |
| Gravity for | choice | Stable | normal | – |
| Clear the area (50 m) | action | Stable | normal | – |
| Explosion ahead | action | Stable | normal | – |

**Traffic and population**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Traffic | choice | Released | normal | – |
| Pedestrians | choice | Stable | normal | – |
| Parked cars | choice | Lab | normal | – |
| Scenario people | choice | Lab | normal | – |
| Rails without trains | toggle | Released | normal | – |
| Water without boats | toggle | Released | normal | – |

**Riot and war**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Riot › Intensity | choice | Released | normal | – |
| Riot › ON | toggle | Released | normal | – |
| Crowd (riot and war) | choice | Released | normal | – |
| Fighters may attack me | toggle | Released | normal | – |
| Civil war › Size | choice | Lab | normal | – |
| Civil war › Shelling | choice | Lab | normal | – |
| Civil war › ON | toggle | Lab | risky | – |

## Build

**Interiors**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Interior sets › SCAN | action | Lab | normal | – |
| Interior set › Interior set | choice | Lab | normal | – |
| Interior set › ON / OFF | action | Lab | risky | – |

**Spawned by you**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Spawned by you › AGAIN | action | Testing | normal | – |
| Spawned by you › LIST | action | Released | normal | – |
| Spawned by you › DELETE | action | Lab | normal | – |

**Props**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| › Open the prop model catalogue | action | Released | normal | – |

**Prop editor**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Selected prop › Prop | row | Released | normal | – |
| Selected prop › REFRESH | row | Stable | normal | – |
| Move (map axes) › Step | row | Released | normal | – |
| Move (map axes) › +X | row | Stable | normal | – |
| Move (map axes) › −X | row | Stable | normal | – |
| Move (map axes) › +Y | row | Stable | normal | – |
| Move (map axes) › −Y | row | Stable | normal | – |
| Move (map axes) › UP | row | Released | normal | – |
| Move (map axes) › DOWN | row | Released | normal | – |
| Turn › LEFT | row | Stable | normal | – |
| Turn › RIGHT | row | Stable | normal | – |
| Turn › TILT FWD | row | Stable | normal | – |
| Turn › TILT BACK | row | Stable | normal | – |
| Turn › ROLL L | row | Stable | normal | – |
| Turn › ROLL R | row | Stable | normal | – |
| Turn › LEVEL | row | Stable | normal | – |
| Delete › THIS PROP | row | Stable | normal | – |
| Delete › ALL MINE | row | Released | normal | – |
| Prop sets › Prop set | row | Released | normal | – |
| Prop sets › LOAD | row | Stable | normal | – |
| Prop sets › SAVE ALL | row | Stable | normal | – |

## Story

**Characters**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Relationship now | row | Released | normal | – |
| Jason criminal status now | row | Released | normal | – |
| Lucia criminal status now | row | Released | normal | – |
| Fetch the other character | action | Released | normal | – |
| Relationship › Relationship target | choice | Released | normal | – |
| Relationship › SET | action | Stable | risky | – |
| Jason's criminal status › Jason target | choice | Released | normal | – |
| Jason's criminal status › SET | action | Stable | risky | – |
| Lucia's criminal status › Lucia target | choice | Released | normal | – |
| Lucia's criminal status › SET | action | Stable | risky | – |
| Hold both criminal statuses at the targets | toggle | Stable | risky | – |

**Missions**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Freeze mission timers | toggle | Stable | risky | – |
| Force mission fail | action | Lab | risky | – |
| Panel: Story status | action | Released | normal | – |

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
