# In-game test matrix

What still needs an in-game test, by group: every *Testing* and *Lab* row, and every specified feature. Report results in an issue (game build, layer such as VODKA, what you saw, the log).

| Group | Tab | Feature | Maturity | How to test |
|---|---|---|---|---|
| ME | Vitals | Put me right | Testing | For when something has left you stuck: takes off handcuffs, lets go of you when you are held in place, makes you visible, lets the police and  everybody else se |
| ME | Vitals | Revive › DOWNED | Lab | Revive from downed requested 0x604D19A4CFF22B27(player): the game revives only a 'downed' ped (death state 4) and clears the state. |
| ME | Vitals | Revive › DEAD | Lab | Only if IS_ENTITY_DEAD reports the player dead: RESURRECT_PED + REVIVE_INJURED_PED, then a normal heal. |
| ME | Vitals | [Training level › SET](Feature-specifications#metraining-set) | Stable | Note your level, set another, look at the game's page of your state, set the old one. |
| ME | Vitals | [Training level › MAX](Feature-specifications#metraining-max) | Stable | As Training level › SET. |
| ME | Vitals | [Training level › LOW](Feature-specifications#metraining-low) | Stable | As Training level › SET. |
| ME | Vitals | [Freeze training (never drops)](Feature-specifications#metraining-freeze) | Stable | Switch it on, let two days of the game pass, compare the levels. |
| ME | Moves | Dance › Style | Lab | The game's own dances. |
| ME | Moves | Dance › Strength | Lab | Low Medium High Full Not every style has all four: then the nearest one is taken. |
| ME | Moves | Dance › DANCE | Lab | TASK_START_SCENARIO_IN_PLACE_HASH(player, scenario, 0, TRUE, 0, -1.0, FALSE), as Play emote does. |
| ME | Wanted | Lock wanted level | Lab | Wanted level locked at  Wanted level unlocked Keeps the wanted level you have when switching ON: once a second it is set back (CLEAR +  VI_RAISE_PLAYER_WANTED_L |
| ME | Wanted | [Clear my crime record](Feature-specifications#wantedcrime-record) | Lab | Commit a crime, use the row, watch what the police do. |
| ME | Wanted | Police dispatch off | Lab | While this is on the game gives you no stars, whatever you do. |
| ME | Wanted | No crime reports | Lab | 0xD41C3E867A5D4652(TRUE) every 0.5 s, FALSE when OFF. |
| ME | Look | Character height | Lab | Makes the character you play smaller or taller, 80 to 130 % of their own height. |
| ME | Look | Other person: who | Lab | The person you aim at Selected on People My bodyguards Whom 'Change them now' is for. |
| ME | Look | Other person: height | Lab | 90 to 130 % of their own height, through the same function as your own height. |
| ME | Look | Other person: fat | Lab | The fat controls of their whole body. |
| ME | Look | Other person: muscle | Lab | The muscle controls of their whole body. |
| ME | Look | Other person: change them now | Lab | Gives them the three values above. |
| ME | Look | Other people: back to their own | Lab | Everybody you changed gets their own height and body again. |
| ME | Look | Use the game's own switch flags | Lab | Test (2026-12-13): body changes call CHANGE_PLAYER_PED with (FALSE, TRUE, FALSE), the values the game's own  lead switch passes. |
| ME | Look | Hulk form › TRANSFORM | Lab | hulk form The big body of a story mission. |
| ME | Look | Character replacer: Jason | Lab | Plays Jason as the chosen person, kept permanently: there is no native that swaps a story character's  model, so the body change above is used and re-applied wh |
| ME | Look | Character replacer: Lucia | Lab | As the Jason row, for Lucia - for example Lucia as Mandy. |
| ME | Look | Uniform goes on as | Testing | Clothes only Whole look Clothes only (normal, since 2026-12-21): your face, hair and body stay, only the officer's clothes and gear go on. |
| ME | Look | [Unlock the uniform pieces in your wardrobe](Feature-specifications#meuniform-pieces) | Released | Use the row, open the wardrobe at home. |
| ME | Look | Character editor | Testing | One screen for everything about the character you play: the wardrobe, fat, muscle and six body parts, saved looks  (body and clothes together) and playing as so |
| ME | Look | Wardrobe studio | Testing | One screen to dress your character: what you wear on the left, seven body places, the pieces as pictures. |
| ME | Look | Wardrobe at clothes shops | Testing | Off Beside the game's Instead of the game's In a clothes shop a key opens the wardrobe studio right there: your own clothes or the whole catalogue, on your char |
| ME | Look | Key for our wardrobe and workshop | Testing | Opens the wardrobe in a clothes shop and the workshop at a repair shop, while its hint is on the screen. |
| ME | View | Clean recording mode | Testing | VINCO: clean recording mode ON VINCO: clean recording mode OFF For screenshots and videos: with the menu closed nothing VINCO draws is on screen - no widgets, n |
| ME | View | Hide the game's HUD | Testing | HUD The game's own HUD phase is not drawn while this is ON (render phase 30 is left out; the game is  only changed while a phase is hidden). |
| ME | View | No value twice | Testing | Health, stamina, focus, armour, the stars and the gun stand on the screen once only: while the game's own HUD is up, ours leave them out, and the Status widget  |
| ME | View | Hide the game's minimap | Testing | minimap The game's radar phase (render phase 2) is not drawn while this is ON. |
| ME | View | Game prompts with the HUD hidden | Testing | Never While the game asks for a key The game draws its key prompts together with its HUD. |
| ME | View | Pickup hint in our look | Testing | The game's key hint for picking something up (cigarettes, a bottle) in the look of our own hints, beside you. |
| ME | View | Crosshair | Testing | Off While the game's HUD is hidden Always The game draws its crosshair in the same layer as the rest of its HUD: hide that and the crosshair is gone as well. |
| ME | View | Hit marker | Testing | Off While the game's HUD is hidden Always A small cross in the middle of the screen when your shot hit the person you aim at, larger and red when they go down. |
| ME | View | Money widget | Testing | Off When the amount changes Always Wallet and bank account as the game keeps them, and for a few seconds what was just paid or earned,  green or red. |
| ME | View | Compass widget | Testing | Off On A slim compass at the top centre, where the game's own bar sits: the tape turns with the direction you  look in, with the heading in degrees, the game's  |
| ME | View | Street names | Testing | Off When the street changes Always The road you are on, the crossing road and the part of town, under the compass or in its place at the top centre. |
| ME | View | Clock widget | Testing | Off The game's time The game's time and yours The time and the day in the game, with a line for how far the day or the night has come. |
| ME | View | Finds widget | Testing | Off What you get What comes and goes What came into your bag, for a few seconds and by the game's own names: food, things you find, tools, guns. |
| ME | View | Carried weapons widget | Testing | Off When you change weapons Always on foot The weapons you have with you and their rounds, the one in your hand marked: the weapon wheel in short. |
| ME | View | Swim, climb and fall widget | Testing | Off On Appears only when you need it. |
| ME | View | Flight and boat widget | Testing | Off On At the controls of an aircraft: the horizon, your height, how fast you climb or sink, heading, landing gear, engine and hull, and a  warning when the gro |
| ME | View | Cabin widget | Testing | Off When something changes Always in a vehicle Who sits where in your vehicle, what the radio plays (unless the Radio widget is on) and what you tow. |
| ME | View | Names on the world map | Testing | Off On (in testing) |
| ME | View | Rear-view widget | Testing | Off In a vehicle A rear-view mirror on the screen: the vehicles and people behind you, where they are and how close, and  with the drawn view also buildings, wa |
| ME | View | Rear-view picture | Testing | Real mirror Drawn view Simple blocks Small cars Real mirror: a mirror object of the game hangs about five metres ahead of the camera and reflects what is  behin |
| ME | View | Real mirror: picture | Lab | Reflection The game's mirror picture What the wide interior mirror shows. |
| ME | View | Real mirror: steadying | Lab | Reckoned ahead Set in every picture How the mirror is kept in its place while you drive. |
| ME | View | Mod meters widget | Testing | Bars that Lua mods set, up to six, in a box of their own: hunger, thirst and rest of Better Life's Needs. |
| ME | View | Status widget | Testing | Your character's state in one place: health, stamina and focus from the game, then the bars of the mods  (hunger, thirst and rest from Needs), and small marks f |
| ME | View | Status widget: story values | Testing | Hidden Fold out to the right Fold out to the left Fold out below Fold out above Their own widget The relationship and the two criminal profiles as a part of the |
| ME | View | Skin for all widgets | Testing | Gives every widget the same look in one step. |
| ME | View | What is shown when | Testing | As before Calm Little Everything Which displays stand on the screen in which situation. |
| ME | View | Notification style | Testing | Panels Cards as before Notifications look like this now Panels: results low in the middle, news in a corner, warnings at the top, each in its own place and clea |
| ME | View | Talk and message windows | Testing | Small and see-through As before How questions, calls, what somebody says, news, results, warnings, job lines and the guide card look. |
| ME | View | Tips of the game | Testing | Off In our look The game's own The boxes with advice that the game shows while you play. |
| ME | View | Hints of VINCO and its mods | Testing | In our look The game's own box Hints, tips and short messages of the mods: as a note of ours, or in the boxes of the game as before. |
| ME | View | Training results | Testing | Also in our look Only the game's own Strength, cardio and focus: a note of ours with the level and a bar when a workout counts or a level comes or goes. |
| ME | View | Phone apps | Testing | Apps of the mods on the phone: the game's phone key opens them, and so does a tap on their own key. |
| ME | View | Phone size | Testing | Larger As before Larger, each app by itself The phone our apps are on. |
| ME | View | Screens of the mods | Testing | Shops, cash machines and counters of the mods as windows of their own, with mouse, keyboard or pad. |
| ME | View | Screens for shops | Testing | Those that lie over a shop of the game. |
| ME | View | Screens for cash machines | Testing | Those that lie over a cash machine of the game. |
| ME | View | Screens for other places | Testing | Those that open where the game has no screen of its own, such as a counter or a workshop of a mod. |
| ME | View | Shop windows | Testing | As designed Card Strip Full page How large the windows of shops, counters and machines are. |
| ME | View | How solid small windows are | Testing | 0 % 10 % 20 % 30 % 40 % 50 % 60 % 70 % 80 % 90 % 100 % How dense the ground of the small windows is: shops as a card or a strip, and what is  said and reported  |
| ME | View | Warning lights in the speedometer | Testing | Small lights in the dial: the engine (amber when it is off, red when it is badly damaged), a burst tyre and the  handbrake. |
| ME | View | Wanted widget | Testing | Off While wanted Always The police stars, a bar that fills on the way to the next star (the game's own wanted score) and what the police  know: red and breathin |
| ME | View | Police sight | Lab | Off On The card of the Wanted widget also shows, with no star yet, whether an officer near you sees you: grey eye, somebody is near but  does not look; coloured |
| ME | View | Weapon widget | Testing | Off While a gun is in hand Always The gun in your hand: name, class, calibre and fire mode, the rounds in the magazine, the spare ones and a bar for  the magazi |
| ME | View | Radio widget | Testing | Off When the song changes Always Station, title and artist of your own radio, or of the program on this PC it follows. |
| ME | View | Arrange widgets on the screen | Testing | Shows every widget that is on with a frame instead of the menu (all of them when none is on). |
| ME | View | Put all in order | Testing | Widgets: all in order Every widget goes to the place it has by itself: compass, rear view and stars at the top in the middle, money, weapon and finds on the rig |
| ME | View | Minimap | Testing | Off Always Only in a vehicle A map of our own: the streets around you, your route with the next turn, your waypoint and the markers of the mods,  police, enemie |
| ME | View | Minimap: hide the game's own | Testing | While our minimap is on, the game's setting Small map is Off. |
| ME | View | Minimap: closer before a turn | Testing | At the wheel, some seconds before the next turn of your route, the map comes closer, and goes back after it. |
| ME | View | Minimap: water | Testing | Sea, lakes and canals. |
| ME | View | Reversing camera: parking lines | Testing | Off Fixed lines Fixed lines and your path Lines on the road behind your car, as wide as it is: red up to 0.8 m, amber up to 2 m, green up to 4 m. |
| ME | View | Night vision | Lab | The green picture of the game's night vision goggles (its screen look EquipmentNightVision). |
| INVENTORY | Weapons | [Weapon set › GIVE](Feature-specifications#weaponsgive-set) | Stable | As EVERY WEAPON. |
| INVENTORY | Weapons | [Give weapons › EVERY WEAPON](Feature-specifications#weaponsgive-every) | Stable | Save, use the row, save in another place, load both and compare the wheel. |
| INVENTORY | Weapons | Fire modes | Testing | A gun that fires as long as you hold the trigger can also fire bursts of three or single shots. |
| INVENTORY | Weapons | Next fire mode | Testing | For the gun in your hand: automatic, burst of three, single shots, and round again. |
| INVENTORY | Weapons | Fire modes in missions too | Testing | Without it every gun fires as the game has it while a mission runs, and when it is not known whether one does. |
| INVENTORY | Weapons | Weapon damage | Lab | Off x2 x5 x10 x50 x100 Your weapon in hand hurts more. |
| INVENTORY | Items & money | [Cash › ADD](Feature-specifications#moneywallet) | Stable | Add a small amount, look at the money, save, load, look again. |
| INVENTORY | Items & money | [Bank › DEPOSIT](Feature-specifications#moneydeposit) | Stable | Deposit a small amount, look into the bank app, save, load, look again. |
| INVENTORY | Items & money | [Food and drinks: top up](Feature-specifications#moneywallet-items) | Released | Note the number of one drink, use the row, look into the bag. |
| VEHICLE | This vehicle | [Repair › REPAIR](Feature-specifications#vehiclerepair) | Stable | Crash a car until it smokes, open the menu, VEHICLE › This vehicle › REPAIR. Then try it on foot. |
| VEHICLE | This vehicle | [Repair › CLEAN](Feature-specifications#vehicleclean) | Stable | Steal a car, VEHICLE › This vehicle › CLEAN, drive into a workshop. |
| VEHICLE | This vehicle | [Fix tyres](Feature-specifications#vehiclefix-tyres) | Stable | Shoot a tyre, get in, VEHICLE › This vehicle › Fix tyres. |
| VEHICLE | This vehicle | [Back on its wheels](Feature-specifications#vehicleflip-upright) | Stable | Roll a car onto its roof, stay in it, VEHICLE › This vehicle › Back on its wheels. |
| VEHICLE | This vehicle | [Explode](Feature-specifications#vehicleexplode) | Stable | Sit in a car you do not need, VEHICLE › This vehicle › Explode. Then try it on foot. |
| VEHICLE | This vehicle | [Indestructible](Feature-specifications#vehicleindestructible) | Stable | Switch on, crash into a wall at speed, shoot the car; then switch off and repeat. |
| VEHICLE | This vehicle | Car alarms off | Testing | The alarm of the car you are in or getting into is switched off the moment it sounds (IS_VEHICLE_ALARM_ACTIVATED,  then SET_VEHICLE_ALARM FALSE; checked four ti |
| VEHICLE | This vehicle | No explosion on contact | Lab | SET_ALLOW_VEHICLE_EXPLODES_ON_CONTACT(vehicle, FALSE), TRUE when OFF - so it does not blow up when it hits  something. |
| VEHICLE | This vehicle | Reinforced vehicle | Lab | SET_VEHICLE_STRONG(TRUE) on the current vehicle every 0.5 s. |
| VEHICLE | This vehicle | Survives heavy explosions | Known gap | The explode flag alone had no effect in game. |
| VEHICLE | This vehicle | No homing-missile lock-on | Lab | SET_VEHICLE_ALLOW_HOMING_MISSLE_LOCKON(FALSE) on the current vehicle (native name spelled as in the game). |
| VEHICLE | This vehicle | Horn › SOUND | Testing | Sounds the horn of your vehicle, on foot that of the nearest one within 30 m, and ends by itself. |
| VEHICLE | This vehicle | Blinkers › LEFT | Testing | SET_VEHICLE_INDICATOR_LIGHTS: the car's own blinkers, on until you press it again or choose another. |
| VEHICLE | This vehicle | Blinkers › RIGHT | Testing | As the left one. |
| VEHICLE | This vehicle | Blinkers › HAZARDS | Testing | Both sides at once, by the car's own hazard light. |
| VEHICLE | This vehicle | Your own radio › ON AIR | Testing | A station of your own in the vehicle: music files from a folder of yours, or the program that plays on this PC, Spotify or YouTube in your  browser for example. |
| VEHICLE | This vehicle | Your own radio › BACK | Testing | The beginning of this song; in its first seconds the song before. |
| VEHICLE | This vehicle | Your own radio › PLAY / PAUSE | Testing | Pauses your radio or goes on. |
| VEHICLE | This vehicle | Your own radio › NEXT | Testing | The next song. |
| VEHICLE | This vehicle | Radio: next track on NUM * | Lab | In a vehicle with the menu closed, NUM * jumps five minutes ahead on the station that plays (SKIP_RADIO_FORWARD, the  row below), without a notification; the st |
| VEHICLE | This vehicle | Radio: skip forward | Lab | AUDIO SKIP_RADIO_FORWARD() (0x71D163DA92244226, no arguments): the game moves the station that plays 300  seconds ahead, so another track comes; it does not cha |
| VEHICLE | This vehicle | Radio on and off › ON | Lab | Asks the game to switch the radio on for you (0x5F757FE3CEA9DC72). |
| VEHICLE | This vehicle | Radio on and off › OFF | Lab | Asks the game to switch the radio off for you (0xCCF4C8D984F88D22). |
| VEHICLE | Handling | [Jump](Feature-specifications#vehiclejump) | Stable | Drive on an open road, VEHICLE › Handling › Jump. |
| VEHICLE | Handling | [Stop](Feature-specifications#vehiclestop) | Stable | Drive fast, VEHICLE › Handling › Stop. |
| VEHICLE | Handling | Power control | Testing | Off (full power always) Gentle Strong With a lot of Engine power (or Top speed) the wheels spin and the car hardly steers. |
| VEHICLE | Handling | [Vehicle weight](Feature-specifications#vehiclevehicle-weight) | Lab | Engine power x10, Vehicle weight x2, accelerate from standing; compare with Normal. Read the log line. |
| VEHICLE | Handling | [Speed boost](Feature-specifications#vehiclespeed-boost) | Stable | Drive slowly on a straight road, VEHICLE › Handling › Speed boost. |
| VEHICLE | Handling | Top speed | Lab | Off -50% +25% +50% +75% +100% Moves the vehicle's speed limit (MODIFY_VEHICLE_TOP_SPEED) and gives the engine the power to reach it (x2 to x10;  Engine power ab |
| VEHICLE | Handling | Smooth driving with the keyboard | Testing | Off Light Medium Strong W, S, A and D push the pedals down and turn the wheel in a moment instead of all at once: the accelerator in 0.3, 0.6 or 1 second, the w |
| VEHICLE | Handling | Smooth driving in missions too | Testing | Without it the keys are as the game has them while a mission runs, and when it is not known whether one does. |
| VEHICLE | Handling | Each model drives its own way | Lab | What you keep for a model with the rows below comes back whenever you take the wheel of one, also after a restart. |
| VEHICLE | Handling | Ready set › Ready set | Lab | Grip Drift Heavy As the maker built it Grip: the engine x2 with strong Power control, pressed onto the road x3. |
| VEHICLE | Handling | Ready set › APPLY | Lab | Puts the chosen set on the car you drive until you get out. |
| VEHICLE | Handling | Keep for this model | Lab | Keeps how the car you drive is set now for its model, in VINCO_Driving.ini beside the menu: a ready set you have put on, else the five rows  as they stand. |
| VEHICLE | Handling | Kept models › Kept models | Lab | (nothing kept yet) The models that have something kept, 200 at most, and what it is. |
| VEHICLE | Handling | Kept models › REMOVE | Lab | Cars of this model drive by the rows again, at once when you sit in one. |
| VEHICLE | Handling | [Speedometer](Feature-specifications#hudspeedometer) | Released | Switch on, drive, open and close the pause menu (the gauge hides there). |
| VEHICLE | Handling | Trip computer widget | Testing | Off Small Large The trip computer beside the speedometer, straight on the game without a card. |
| VEHICLE | Handling | Navigation widget | Testing | Off On A banner at the top of the screen while a waypoint is set (hidden once you arrive, back with the next waypoint): the next turn as a symbol in a glowing b |
| VEHICLE | Handling | Navigation look | Testing | Banner Bar Card Banner: as before, on a card of its own. |
| VEHICLE | Handling | [Story meters widget](Feature-specifications#hudstory-meters) | Released | Set to Always; do something that changes a profile (a chase) and watch the bars. |
| VEHICLE | Handling | Arrange widgets on the screen | Testing | Shows every widget that is on with a frame instead of the menu (all of them when none is on). |
| VEHICLE | Handling | [Hide all widgets](Feature-specifications#hudhide-all) | Released | Switch on the speedometer and weather widget, then Hide all widgets: both gone; OFF: both back. |
| VEHICLE | Handling | [Infinite fuel (tank never drops)](Feature-specifications#vehicleinfinite-fuel) | Stable | Switch on, drive a few miles, watch the fuel arc. Confirmed in game 2026-12-20. |
| VEHICLE | Garage | Standout vehicle › Standout vehicle | Lab | Versions the game itself has ready for a normal model, with their own paint and parts, read out of your game: those  with a name first, then all others by model |
| VEHICLE | Garage | Standout vehicle › SPAWN | Lab | Spawns the normal model 7 m in front of you and asks the game for this version of it. |
| VEHICLE | Garage | [Police car to keep (the one you sit in)](Feature-specifications#garagepolice-keep) | Released | Sit in a police car, use the row, park it, save, load. |
| VEHICLE | Garage | [Make this police car mine (siren and look)](Feature-specifications#garagepolice-own) | Released | As Police car to keep. |
| VEHICLE | Garage | [Register as personal vehicle](Feature-specifications#garageregister) | Released | Use it in a car from the street, save, load, look for the car. |
| VEHICLE | Garage | Auto-add my vehicles | Lab | Each time you get into another vehicle, one check: when the game does not call it stolen  (IS_VEHICLE_STOLEN 0x14E9193CDDCCA2CF, inferred) it goes on the list. |
| VEHICLE | Garage | Pictures of your cars | Lab | Your own cars with a picture of their own: in the lists of this page, in the garages and in the Forecourt app. |
| VEHICLE | Garage | [All garages: 10 spots](Feature-specifications#garageten-spots) | Lab | Labs on, switch on, call a car by phone, register a 14th car, save, reload, check the count. |
| VEHICLE | Garage | [Garage copy › COPY](Feature-specifications#garagecopy) | Stable | Park a car in a garage, VEHICLE › Garage › Garage copy: pick car and garage, COPY, save, reload, look in the garage. |
| VEHICLE | Garage | [Garage copy › REMOVE](Feature-specifications#garageremove-copy) | Lab | Make a copy with COPY, then REMOVE the original choice, save, reload: one car left. |
| VEHICLE | Garage | Saved car › SPAWN + GET IN | Testing | Spawns the chosen saved car with all its parts and seats you at the wheel (needs SETTINGS > Labs >  experimental spawning). |
| VEHICLE | Garage | Saved car › UPDATE | Testing | The chosen saved car takes the model, paint and parts of the car you sit in; its name stays. |
| VEHICLE | Workshop | Kind of tyre | Testing | What the tyres are made for: road, sport, slick, drift, off-road and more, for cars also in front or at the rear alone. |
| VEHICLE | Workshop | Stance: where | Testing | Both ends, all wheels Front Rear (ride height) Ride height: both ends, or the front or the rear alone. |
| VEHICLE | Workshop | Stickers › Stickers: place | Testing | (get into a vehicle)  In testing. |
| VEHICLE | Workshop | Stickers › - | Testing | Puts the previous sticker of this place on your vehicle, at once, so you see it behind the menu. |
| VEHICLE | Workshop | Stickers › + | Testing | Puts the next sticker of this place on your vehicle, at once; after the last one comes none. |
| VEHICLE | Workshop | Stickers › REMOVE | Testing | Takes the sticker of this place off your vehicle. |
| VEHICLE | Workshop | Stickers › UNDO | Testing | Every place has again what it had before your first change on this vehicle. |
| VEHICLE | Workshop | Stickers: live picture | Testing | Opens the workshop studio with the list of this place. |
| VEHICLE | Workshop | [Prepare for the workshop (no tracker, registered)](Feature-specifications#garageworkshop-ready) | Released | Steal a car, use the row, drive into a workshop. |
| VEHICLE | Workshop | Interior colour | Lab | Unchanged Black White Red Tan Blue Interior colour:  VEHICLE _SET_INTERIOR_DIRT_COLOUR 0xF572D40E6E37C972(vehicle, r, g, b) (values up to 255; they go into the  |
| VEHICLE | Workshop | Vehicle studio | Testing | Your car on a stage, all parts on a shelf below it. |
| VEHICLE | Workshop | Workshop at repair shops | Testing | Off Beside the game's Instead of the game's At a repair shop, in a car that stands still and is not stolen, a key opens the workshop studio right there: fit par |
| TRAVEL | Go to | Auto-drive: indicators | Testing | Left or right blinks while the car turns, and goes out when it drives straight on. |
| TRAVEL | Go to | Auto-drive: park at the goal | Testing | At the waypoint the car pulls over to the right side of the road, slowly, where nobody stands. |
| TRAVEL | Go to | [Reveal the whole map](Feature-specifications#worldreveal-map) | Stable | Save, use the row, save in another place, load the older save: the fog is back. |
| PEOPLE | Nearby | Talk menu | Testing | Off Short right click Short right click, no hint on the screen On foot with empty hands: look at a person up to four metres away, with no wall or closed door be |
| PEOPLE | Nearby | The game's own talk comes first | Testing | Some people of the street bring an event of the game and wait for one of its two answers. |
| PEOPLE | Nearby | Saved person › BECOME | Testing | You take the saved person's body, the same way as 'Become the person you aim at' (ME > Look); 'Back to my  character' returns. |
| PEOPLE | Nearby | Commands › COWER | Testing | The person cowers for ten seconds. |
| PEOPLE | Crowd | Animals ignore me (hunting) | Lab | Every 0.5 s each animal within 60 m (IS_PED_HUMAN false, never your bodyguards) gets  SET_BLOCKING_OF_NON_TEMPORARY_EVENTS and SET_PED_FLEE_ATTRIBUTES(0): it sh |
| WORLD | Time & weather | Longer sunsets | Testing | Off x2 x3 x5 From an hour before sunset until the sky is dark the game's clock runs slower, you and everybody else do not. |
| WORLD | Time & weather | Longer sunrises too | Testing | The same in the morning, from shortly before sunrise until an hour after it. |
| WORLD | Time & weather | Snow on the ground | Lab | Off Thin Thick The game has a snow cover of its own that it never shows. |
| WORLD | Time & weather | Falling snow | Lab | By the weather A few flakes Snowfall Dense snow Snowflakes instead of rain, whatever the weather is. |
| WORLD | Time & weather | Tracks in the snow | Lab | While snow lies on the ground, wheels leave tracks in it down to the bare ground: yours, those of a trailer and of the cars around  you. |
| WORLD | Time & weather | Ocean waves | Testing | The game's own Flat Light (2) Moderate (4) Rough (6) Gale (8) Storm (10) Hurricane (12) The sea's strength on the Beaufort scale (native 0x077EC09603F21411). |
| WORLD | Time & weather | Water level | Testing | Normal -5 m -2 m +1 m +2 m +3 m +5 m +10 m +20 m Meant to raise or lower all water. |
| WORLD | Time & weather | Wet roads | Lab | By the weather Dry Damp Wet Soaked Wet or dry streets whatever the weather, until By the weather gives them back (native 0xA0A82DD5D52BBF6E). |
| WORLD | Time & weather | Fix game weather | Lab | Mends three faults of the game's weather, which is stuck: always early winter, and weather a mission sets  stays for hours. |
| WORLD | Time & weather | Season | Lab | Follow the story Early winter Late winter Early spring Late spring Early summer Late summer Early autumn Late autumn Follow the story moves the season to where  |
| WORLD | Time & weather | Let go of stuck weather | Lab | Weather a mission left forced goes back to the normal cycle in free roam. |
| WORLD | Time & weather | Timed weather ends properly | Lab | A 3-byte fix in SET_WEATHER_TYPE (mov r8b,1 -> mov r8b,bl at 0x03E95141), undone when off. |
| WORLD | Time & weather | Panel: Weather fix | Lab | Weather fix:  Season now, the story's season, whether a script holds the weather, and what the fix did. |
| WORLD | City | Parked cars | Lab | Game's own x0 (none) x0.25 x0.5 x0.75 x1.25 x1.5 Scales the game's parked-car density live, on top of Traffic: the game's density getter (0x04F566A0) reads a va |
| WORLD | City | Scenario people | Lab | Game's own x0 (none) x0.25 x0.5 x0.75 x1.25 x1.5 Scales the people the game places in scenes (sitting, working, chatting; getter 0x000E9F40), as Parked cars  do |
| WORLD | City | Civil war › Size | Lab | Skirmish (10 troops) Battle (20 troops) War (32 troops) All-out war (48 troops) Apocalypse (60 troops) How many troops the menu keeps alive around you, on top o |
| WORLD | City | Civil war › Shelling | Lab | Off Rare Often Heavy Barrage Salvos of real shells (tank shells, rockets, now and then a dynamite stack; explosion tags of build 1.0.2.1 - before  2026-12-19 th |
| WORLD | City | Civil war › ON | Lab | Two sides fight around you: the state (police and tactical units) against armed rebels from the people around you. |
| WORLD | Build | Interior sets › SCAN | Lab | Finds the interior you stand in (GET_INTERIOR_LOCATION_AND_NAMEHASH) in the local list of 687 interiors  with entity sets and reads every set's state (IS_INTERI |
| WORLD | Build | Interior set › Interior set | Lab | scan an interior first Entity sets of the scanned interior with their state. |
| WORLD | Build | Interior set › ON / OFF | Lab | Switches the selected set: ACTIVATE_INTERIOR_ENTITY_SET(id, set, 0, TRUE) or  DEACTIVATE_INTERIOR_ENTITY_SET(id, set, TRUE), with the game scripts' values; the  |
| WORLD | Build | Spawned by you › AGAIN | Testing | Spawns the last vehicle, person, animal or prop you spawned from a catalogue once more, the same way  (with Spawn and get in you are seated again). |
| WORLD | Build | Spawned by you › DELETE | Lab | DELETE_ENTITY (1 cell) with a pointer to each remembered entity, the convention of earlier GTA titles -  not confirmed for VI; DOES_ENTITY_EXIST is read back an |
| WORLD | Story | [Relationship › SET](Feature-specifications#storyrelationship) | Stable | Note the tier, set another, read it back, set the old one. |
| WORLD | Story | [Jason's criminal status › SET](Feature-specifications#storystatus-jason) | Stable | As Relationship › SET. |
| WORLD | Story | [Lucia's criminal status › SET](Feature-specifications#storystatus-lucia) | Stable | As Relationship › SET. |
| WORLD | Story | [Hold both criminal statuses at the targets](Feature-specifications#storystatus-hold) | Stable | Switch it on, change one with SET, wait ten seconds, switch it off. |
| WORLD | Story | Force mission fail | Lab | God mode, Zero damage and Full damage proofs go OFF, then SET_ENTITY_HEALTH(you, 0). |
| RESEARCH | Discovery | Prop sweep (find props without aiming) | Lab | Every scan casts 24 line probes around you (up to 40 m, the fan turns a little each scan) and records every  object they hit, so props are found while you walk  |
| RESEARCH | Explorer | Focus meter: read | Lab | Read only: VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT(player, slot) for slots 0..3 plus IS_SPECIAL_ABILITY_ENABLED/ ACTIVE; all values to the VINCOHook log (VINCO/log |
| RESEARCH | Explorer | Interior here: read id | Lab | Read only: GET_INTERIOR_FROM_ENTITY(player), IS_VALID_INTERIOR, IS_INTERIOR_READY. |
| SETTINGS | Menu | Menu look | Testing | Classic Studio Modern Switches at once, changes no row and no saved setting. |
| SETTINGS | Menu | Menu skin | Testing | Standard Slate The colours of the menu, on top of the look. |
| SETTINGS | Menu | Mod library | Testing | New Classic New: MODS shows the library, one list of every mod with search, categories, favourites and each mod's  settings in one place. |
| SETTINGS | Menu | Arrange widgets on the screen | Testing | Shows every widget that is on with a frame instead of the menu (all of them when none is on). |
| SETTINGS | Menu | Look of the pause page | Testing | See-through As before pauselook How the pause page of VINCØ looks when the row above is on New. |
| SETTINGS | Menu | How solid the pause page is | Testing | 0 % 10 % 20 % 30 % 40 % 50 % 60 % 70 % 80 % 90 % 100 % pausesolid The ground of the see-through pause page: how much of the game it covers. |
| SETTINGS | Menu | Game pad drives the menu | Testing | OFF by default (the menu is made for mouse and keyboard). |
| SETTINGS | Designs | Skin for all widgets | Testing | Gives every widget the same look in one step. |
| SETTINGS | Designs | Navigation look | Testing | Banner Bar Card Banner: as before, on a card of its own. |
| SETTINGS | Designs | Pickup hint in our look | Testing | The game's key hint for picking something up (cigarettes, a bottle) in the look of our own hints, beside you. |
| SETTINGS | Designs | One by one: arrange widgets | Testing | Shows every widget that is on with a frame instead of the menu (all of them when none is on). |
| SETTINGS | Designs | Notification style | Testing | Panels Cards as before Notifications look like this now Panels: results low in the middle, news in a corner, warnings at the top, each in its own place and clea |
| SETTINGS | Designs | Talk and message windows | Testing | Small and see-through As before How questions, calls, what somebody says, news, results, warnings, job lines and the guide card look. |
| SETTINGS | Designs | Menu look | Testing | Classic Studio Modern Switches at once, changes no row and no saved setting. |
| SETTINGS | Designs | Menu skin | Testing | Standard Slate The colours of the menu, on top of the look. |
| SETTINGS | Designs | Look of the pause page | Testing | See-through As before pauselook How the pause page of VINCØ looks when the row above is on New. |
| SETTINGS | Labs | Weapon damage, second way | Lab | Off x2 x5 x10 x50 x100 SET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER(player, x) every 0.5 s, 1.0 when Off (0xEE484EF528851B79,  ped + float). |
| SETTINGS | System | Light bar of the pad | Lab | The light of a PlayStation 5 pad says what goes on: red and blue in turn while you are wanted, red when you are badly hurt, else your colour. |
| SETTINGS | System | Light bar: your colour | Lab | The colour of the light bar while nothing else goes on. |
| SETTINGS | System | Light bar: brightness | Lab | Low Medium Full How bright the light bar shines, for all its colours. |
| SETTINGS | System | Light bar: red and blue while wanted | Lab | Half a second each, never faster. |
| SETTINGS | System | Light bar: red when badly hurt | Lab | Below a third of your health. |
| SETTINGS | System | Triggers of the pad | Lab | The triggers of a PlayStation 5 pad push back: brake and accelerator at the wheel, a click at the shot of a gun. |
| SETTINGS | System | Triggers: brake and accelerator | Lab | Off Weak Medium Strong How much they push back while you drive. |
| SETTINGS | System | Triggers: click of a gun | Lab | Off Weak Medium Strong The right trigger gives way in the middle, where the shot falls. |
| SETTINGS | System | Triggers: soft when empty | Lab | Without a round in the magazine the click is gone and the trigger is soft. |
| SETTINGS | System | [Save protection](Feature-specifications#savesprotection) | Testing | Load, press Bank › DEPOSIT: the question. Cancel. Set Locked, press it again: the reason. Set Ask. |
| SETTINGS | System | [Mods follow your saves](Feature-specifications#savesstates) | Testing | Save by hand, buy a car from the mod Car trade, load that save: the cars and the money are as they were. |
| SETTINGS | System | [Where you start after loading](Feature-specifications#savesstart-place) | Testing | Save in the open, walk 200 m, load that save: you stand at the first place. The same in a car that drives, and in one that is damaged. Then the other two choices. |
| MODS | Library | Air service | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Arena | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | [Better Life](Feature-specifications#modsroute-arrows) | Testing | Switch on Better Life and its part Route arrows in MODS › Library, set a waypoint, drive through two turns; check the log for 'projection check'. |
| MODS | Library | Big jobs | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Bounty | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Cases | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Chaos | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | City careers | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | City hack | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | City jobs | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Collector | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Come back here | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Courier jobs | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Crew | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Doors | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Film | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Firefights | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Harbour jobs | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Hits and falls | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Match day | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | My boat | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | My plane | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Outbreak | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Partner | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Pet dog | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Photo mode | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Police duty | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Game probe | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Strange Leonida | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Sandbox guns | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Speed records | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Street race | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Taxi fares | Testing | Switch it on in MODS › Library and follow its guide. |
| MODS | Library | Train driver | Testing | Switch it on in MODS › Library and follow its guide. |

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
