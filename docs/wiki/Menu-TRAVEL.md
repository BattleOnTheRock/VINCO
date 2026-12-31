# Menu: TRAVEL

Every row of this group as the menu shows it. **Maturity**: see [[Feature maturity|Feature-maturity]]. **Spec**: the feature's specification with acceptance criteria, where written.

## Go to

**Teleport**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Map waypoint › TELEPORT | action | Stable | normal | – |
| Map waypoint › AUTO-DRIVE | action | Stable | normal | – |
| Teleport on map click | toggle | Stable | normal | – |
| Undo last teleport | action | Stable | normal | – |
| Place › Place | choice | Stable | normal | – |
| Place › GO | action | Stable | normal | – |
| Get into the closest vehicle | action | Stable | normal | – |
| Visit the other character | action | Released | normal | – |

**Auto-drive**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Auto-drive: cruise around | action | Stable | normal | – |
| Auto-drive style | choice | Stable | normal | – |
| Auto-drive speed | choice | Stable | normal | – |
| Auto-drive: indicators | toggle | Testing | normal | – |
| Auto-drive: park at the goal | toggle | Testing | normal | – |
| Stop auto-drive | action | Released | normal | – |

**Short moves**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Teleport to where I look | action | Stable | normal | – |
| Step 5 m › FORWARD | action | Stable | normal | – |
| Step 5 m › UP | action | Stable | normal | – |
| Step 5 m › DOWN | action | Stable | normal | – |
| Onto the ground ahead › Ground teleport distance | choice | Stable | normal | – |
| Onto the ground ahead › GO | action | Stable | normal | – |
| Fly through everything | toggle | Stable | normal | – |

**Map**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Show the whole map (fog hidden) | toggle | Released | normal | – |
| Reveal the whole map | action | Stable | risky | [`world.reveal-map`](Feature-specifications#worldreveal-map) |

## Places

**Saved positions**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Save this position › WITH A NAME | action | Stable | normal | – |
| Save this position › QUICK | action | Stable | normal | – |
| Forget a position › Position to forget | choice | Released | normal | – |
| Forget a position › FORGET | action | Stable | normal | – |

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
