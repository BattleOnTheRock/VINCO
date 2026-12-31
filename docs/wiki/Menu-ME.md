# Menu: ME

Every row of this group as the menu shows it. **Maturity**: see [[Feature maturity|Feature-maturity]]. **Spec**: the feature's specification with acceptance criteria, where written.

## Vitals

**Health**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| God mode | toggle | Stable | normal | – |
| Heal completely | action | Stable | normal | – |
| Put me right | action | Testing | normal | – |
| Fast health regeneration | toggle | Stable | normal | – |
| Revive › DOWNED | action | Lab | normal | – |
| Revive › DEAD | action | Lab | normal | – |

**Protection**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Body armour › INFINITE | toggle | Stable | normal | – |
| Body armour › FILL | action | Stable | normal | – |
| Zero damage | toggle | Stable | normal | – |
| Full damage proofs | toggle | Stable | normal | – |
| No ragdoll | toggle | Released | normal | – |

**Skills**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Unlimited stamina | toggle | Stable | normal | – |
| Infinite underwater breath | toggle | Stable | normal | – |
| Focus › Slot | choice | Released | normal | – |
| Focus › INFINITE | toggle | Stable | normal | – |
| Train › Training of | choice | Released | normal | – |
| Train › Skill | choice | Released | normal | – |
| Training level › Level | choice | Released | normal | – |
| Training level › SET | action | Stable | normal | [`me.training-set`](Feature-specifications#metraining-set) |
| Training level › MAX | action | Stable | normal | [`me.training-max`](Feature-specifications#metraining-max) |
| Training level › LOW | action | Stable | normal | [`me.training-low`](Feature-specifications#metraining-low) |
| Freeze training (never drops) | toggle | Stable | normal | [`me.training-freeze`](Feature-specifications#metraining-freeze) |
| Panel: Current values | action | Released | normal | – |
| Panel: How training works | action | Released | normal | – |

## Moves

**Running and jumping**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Fast run › Speed | choice | Released | normal | – |
| Fast run › ON | toggle | Stable | normal | – |
| Run indoors (apartments) | toggle | Stable | normal | – |
| Super jump | toggle | Stable | normal | – |

**Powers**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Catapult into the air | action | Stable | normal | – |
| Shockwave › Radius | choice | Stable | normal | – |
| Shockwave › Strength | choice | Stable | normal | – |
| Shockwave › BLAST | action | Stable | normal | – |
| Stomp on landing | toggle | Stable | normal | – |

**Stealth**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Silent footsteps | toggle | Stable | normal | – |
| Invisible | toggle | Stable | normal | – |
| Hold your position | toggle | Stable | normal | – |

**Emotes**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Emote › Emote | choice | Stable | normal | – |
| Emote › PLAY | action | Stable | normal | – |
| Emote › STOP | action | Stable | normal | – |
| Dance › Style | choice | Lab | normal | – |
| Dance › Strength | choice | Lab | normal | – |
| Dance › DANCE | action | Lab | normal | – |

## Wanted

**Wanted level**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Never wanted | toggle | Stable | normal | – |
| Wanted level › Number of stars | choice | Stable | normal | – |
| Wanted level › SET | action | Stable | normal | – |
| Wanted level › CLEAR | action | Stable | normal | – |
| Allow six stars | toggle | Stable | normal | – |
| Lock wanted level | toggle | Lab | normal | – |
| Clear my crime record | action | Lab | normal | [`wanted.crime-record`](Feature-specifications#wantedcrime-record) |

**Police**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Police ignore you | toggle | Stable | normal | – |
| No police patrols | toggle | Released | normal | – |
| Police dispatch off | toggle | Lab | normal | – |
| No crime reports | toggle | Lab | normal | – |

## Look

**Body**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Clean player (blood, dirt, wet, sweat) | action | Stable | normal | – |
| Character height | choice | Lab | normal | – |
| Body shape › Fat | choice | Stable | normal | – |
| Body shape › Muscle | choice | Stable | normal | – |
| Body shape › RESET | action | Stable | normal | – |
| Body parts › Chest | choice | Stable | normal | – |
| Body parts › Belly | choice | Stable | normal | – |
| Body parts › Hips | choice | Stable | normal | – |
| Body parts › Legs | choice | Stable | normal | – |
| Body parts › Arms | choice | Stable | normal | – |
| Body parts › Back | choice | Stable | normal | – |

**Other people's bodies**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Other person: who | choice | Lab | normal | – |
| Other person: height | choice | Lab | normal | – |
| Other person: fat | choice | Lab | normal | – |
| Other person: muscle | choice | Lab | normal | – |
| Other person: change them now | action | Lab | normal | – |
| Other people: back to their own | action | Lab | normal | – |

**Become someone else**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Become the person you aim at | action | Released | risky | – |
| Block the phone while borrowed | toggle | Released | normal | – |
| Return on arrest or death | toggle | Released | normal | – |
| Use the game's own switch flags | toggle | Lab | normal | – |
| Back to my character | action | Released | normal | – |

**Transform**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Hulk form › TRANSFORM | action | Lab | risky | – |
| Hulk form › UNDO | action | Stable | normal | – |
| Character replacer: Jason | choice | Lab | risky | – |
| Character replacer: Lucia | choice | Lab | risky | – |

**Uniforms**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Uniform goes on as | choice | Testing | normal | – |
| Uniform look › Uniform look | choice | Released | normal | – |
| Uniform look › No. | choice | Released | normal | – |
| Uniform look › WEAR | action | Stable | normal | – |
| Uniform piece › Uniform pieces | choice | Released | normal | – |
| Uniform piece › Uniform piece | choice | Released | normal | – |
| Uniform piece › PUT ON | action | Stable | normal | – |
| Unlock the uniform pieces in your wardrobe | action | Released | risky | [`me.uniform-pieces`](Feature-specifications#meuniform-pieces) |
| Uniform: undo › PIECES OFF | action | Stable | normal | – |
| Uniform: undo › OWN LOOK | action | Stable | normal | – |
| Keep after loads | toggle | Released | normal | – |

**Sets**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Set of clothes and weapons › Set | choice | Released | normal | – |
| Set of clothes and weapons › PUT ON | action | Stable | normal | – |
| Set of clothes and weapons › SAVE | action | Stable | normal | – |

**Wardrobe**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Character editor | action | Testing | normal | – |
| Wardrobe studio | action | Testing | normal | – |
| Wardrobe at clothes shops | choice | Testing | normal | – |
| Key for our wardrobe and workshop | choice | Testing | normal | – |
| › Select a clothing item to inspect it | action | Released | normal | – |
| Panel: Body shape | action | Released | normal | – |

## View

**On screen**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Coordinates on screen | toggle | Stable | normal | – |

**Clean recording**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Clean recording mode | toggle | Testing | normal | – |
| Hide the game's HUD | toggle | Testing | normal | – |
| No value twice | toggle | Testing | normal | – |
| Hide the game's minimap | toggle | Testing | normal | – |
| Game prompts with the HUD hidden | choice | Testing | normal | – |
| Pickup hint in our look | toggle | Testing | normal | – |
| Clean recording key | choice | Released | normal | – |

**Crosshair**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Crosshair | choice | Testing | normal | – |
| Crosshair look | choice | Released | normal | – |
| Crosshair size | choice | Released | normal | – |
| Hit marker | choice | Testing | normal | – |

**Widgets (all in one place)**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Money widget | choice | Testing | normal | – |
| Compass widget | choice | Testing | normal | – |
| Street names | choice | Testing | normal | – |
| Clock widget | choice | Testing | normal | – |
| Finds widget | choice | Testing | normal | – |
| Carried weapons widget | choice | Testing | normal | – |
| Swim, climb and fall widget | choice | Testing | normal | – |
| Flight and boat widget | choice | Testing | normal | – |
| Cabin widget | choice | Testing | normal | – |
| Names on the world map | choice | Testing | normal | – |
| World map: what is named | choice | Released | normal | – |
| World map: names pack | choice | Released | normal | – |
| Places on the world map | choice | Released | normal | – |
| Rear-view widget | choice | Testing | normal | – |
| Rear-view picture | choice | Testing | normal | – |
| Real mirror: model | choice | Released | normal | – |
| Real mirror: picture | choice | Lab | normal | – |
| Real mirror: steadying | choice | Lab | normal | – |
| Hide all widgets | toggle | Stable | normal | – |
| Weather widget | choice | Stable | normal | – |
| Weather widget position | choice | Stable | normal | – |
| Widget units | choice | Stable | normal | – |
| Speedometer | toggle | Stable | normal | – |
| Speedometer look | choice | Released | normal | – |
| Speedometer position | choice | Stable | normal | – |
| Navigation widget | choice | Stable | normal | – |
| Story meters widget | choice | Released | normal | – |
| Mod meters widget | toggle | Testing | normal | – |
| Status widget | toggle | Testing | normal | – |
| Status widget layout | choice | Released | normal | – |
| Status widget: hide full values | toggle | Released | normal | – |
| Status widget: story values | choice | Testing | normal | – |
| Skin for all widgets | choice | Testing | normal | – |
| What is shown when | choice | Testing | normal | – |
| Widget motion | choice | Released | normal | – |
| Widgets step back when idle | toggle | Released | normal | – |
| Notification place | choice | Released | normal | – |
| Notification style | choice | Testing | normal | – |
| Talk and message windows | choice | Testing | normal | – |
| Tips of the game | choice | Testing | normal | – |
| Hints of VINCO and its mods | choice | Testing | normal | – |
| Training results | choice | Testing | normal | – |
| Panel text size | choice | Released | normal | – |
| Panel time | choice | Released | normal | – |
| Amount of messages | choice | Released | normal | – |
| Answer key: yes | choice | Released | normal | – |
| Answer key: no | choice | Released | normal | – |
| Use key at a prompt | choice | Released | normal | – |
| Phone apps | toggle | Testing | normal | – |
| Phone apps key | choice | Released | normal | – |
| Phone size | choice | Testing | normal | – |
| Phone apps size | choice | Released | normal | – |
| Screens of the mods | toggle | Testing | normal | – |
| Screens for shops | toggle | Testing | normal | – |
| Screens for cash machines | toggle | Testing | normal | – |
| Screens for other places | toggle | Testing | normal | – |
| Shop windows | choice | Testing | normal | – |
| How solid small windows are | choice | Testing | normal | – |
| Speed limit sign | toggle | Released | normal | – |
| Warning lights in the speedometer | toggle | Testing | normal | – |
| Wanted widget | choice | Testing | normal | – |
| Police sight | choice | Lab | normal | – |
| Weapon widget | choice | Testing | normal | – |
| Radio widget | choice | Testing | normal | – |
| Arrange widgets on the screen | action | Testing | normal | – |
| Put all in order | action | Testing | normal | – |
| Put all widgets back | action | Stable | normal | – |
| Widget magnet | toggle | Released | normal | – |

**Minimap**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Minimap | choice | Testing | normal | – |
| Minimap: hide the game's own | toggle | Testing | normal | – |
| Minimap: ground | choice | Released | normal | – |
| Minimap: shape | choice | Released | normal | – |
| Minimap: turns with | choice | Released | normal | – |
| Minimap: laid back | choice | Released | normal | – |
| Minimap: zoom | choice | Released | normal | – |
| Minimap: zoom by speed | toggle | Released | normal | – |
| Minimap: closer on foot | toggle | Released | normal | – |
| Minimap: closer before a turn | toggle | Testing | normal | – |
| Minimap: wider in the air | toggle | Released | normal | – |
| Minimap: look around for 8 seconds | action | Released | normal | – |
| Minimap: people | choice | Released | normal | – |
| Minimap: vehicles | toggle | Released | normal | – |
| Minimap: markers of the mods | toggle | Released | normal | – |
| Minimap: next turn | toggle | Released | normal | – |
| Minimap: higher and lower | toggle | Released | normal | – |
| Minimap: street names | toggle | Released | normal | – |
| Minimap: street and district below | toggle | Released | normal | – |
| Minimap: water | toggle | Testing | normal | – |

**Reversing camera**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Reversing camera | choice | Stable | normal | – |
| Reversing camera: picture | choice | Released | normal | – |
| Reversing camera: place | choice | Released | normal | – |
| Reversing camera: size | choice | Released | normal | – |
| Reversing camera: parking lines | choice | Testing | normal | – |
| Reversing camera: starts | choice | Released | normal | – |
| Reversing camera: view | choice | Stable | normal | – |
| Reversing camera: stays | choice | Released | normal | – |
| Reversing camera: not while | choice | Released | normal | – |
| Reversing camera: soft change | toggle | Released | normal | – |

**Camera**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| First-person view | toggle | Stable | normal | – |
| Freecam | toggle | Stable | normal | – |
| Ghost observer | toggle | Stable | normal | – |
| Field of view | choice | Stable | normal | – |
| Wide field of view | choice | Stable | normal | – |
| No idle camera | toggle | Stable | normal | – |
| Stop camera shake | action | Released | normal | – |

**Screen filters**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Vision filter | choice | Stable | normal | – |
| Night vision | toggle | Lab | normal | – |
| Remove the screen filter | action | Stable | normal | – |
| Vignette and screen effects off | toggle | Stable | normal | – |

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
