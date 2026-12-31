# Garage spots: research and experiment

[← VINCØ](../README.md)

A diary of measurements in the game, December 2026. They were made with the versions before 1.0.0. For 1.0.0 the code of the copy and of the money transactions was written
anew from what is written here. The money transactions ran in the game on 2026-12-24 ($100 out of the account, and the amount read back was right); the copy has not run there yet.

Question: can a garage hold more cars than the game gives it?

## What is known (2026-12-14)

- Garages are inventory items named `garage_0N`; the number in the name is the number of parking spots. A parked
  car is an item under the garage item, in the slot `slotid_vehicle_K`; the car's parts are child items of the car.
  (Known from save-garage by NotHGM, which describes saves written by the game, and from worldsmith by worldsmithh as used in
  palmline by Raxu14: [credits](../CREDITS.md#facts-from-projects-under-the-gpl).)
- The item database does not hold the limit: `_ITEMDATABASE_GET_ITEM_MAX_COUNT_IN_SLOT` (`0x1D895AB517F1AF41`)
  returned 0 for every garage item and slot in game (read-only probe, 2026-12-13). A memory patch of an item
  definition is therefore not a way.
- No native puts an item into a given slot under a given parent. palmline does it with the game's own inventory
  transaction, called by address (begin, build an add op, add, submit), and only offers spots `1..N-1` for `N > 1`:
  a hint that spots beyond the size are not shown by the game.

## The experiment (Lab, risky)

*GARAGE › Driving › My vehicles* in the menu of that time (now *VEHICLE › Garage › Garages*), with Labs on:

1. **Garage experiment: list garages and cars** – read only; writes every garage and its parked cars to the log.
2. **Garage experiment: copy a car into an extra spot** – copies a car of the smallest garage that has one, with
   its parts and its car record, into spot `N` of a `garage_0N` (one past the last spot).
3. **Garage experiment: remove cars beyond the limit** – the undo.

Safety:

- Build 1.0.2.1 only. Before any call the first 12 bytes of each game function are compared with
  `game_scarlett_master.exe` (PE timestamp 1794606036); on any difference nothing is called.
- Before every write the save folder `<data>\<title>\saves` (larp: `<layer>\data`; VODKA: its data directory, `%APPDATA%\app.skuza.vodka\data` or `LARP_DATA_DIR`) is copied to `saves.before-vinco-garage-<time>` (since 2026-12-24 to `save-copies` in VINCØ's own folder).
  Without a save folder nothing is written.

| Function | RVA | First bytes |
|---|---|---|
| inventory of an id | `0x050AB0D0` | `48 83 EC 28 E8 17 00 00 00 48 85 C0` |
| begin transaction | `0x02EC2410` | `48 83 EC 28 89 D0 48 8D 54 24 27 44` |
| build add op | `0x02EBA520` | `41 57 41 56 56 57 55 53 48 81 EC 48` |
| add op | `0x015A4F20` | `41 56 56 57 53 48 81 EC 18 02 00 00` |
| drop op | `0x00BFE920` | `41 57 41 56 56 57 53 48 83 EC 20 48` |
| submit | `0x00DAABA0` | `56 57 53 48 83 EC 20 48 89 D6 49 8B` |
| add remove op | `0x01D82990` | `41 56 56 57 53 48 83 EC 68 48 8D 44` |

The way through the game's own inventory transaction was found by **worldsmithh** (worldsmith), and we learned it from palmline by Raxu14. Thank you!
More: [credits](../CREDITS.md#facts-from-projects-under-the-gpl).

## State on 2026-12-16

- The experiment has not been run in game yet: no log line of it and no `saves.before-vinco-garage-*` folder exist, so
  its effect is unproven. Until it is, no garage has more places than the game gives it.
- "Garage slots: read limits" was run twice and got no non-zero answer: the item database does not hold the limit.
- No public project that we looked at extends a garage;
  those that copy cars only use free spots that the garage already shows. That hints that a spot beyond the limit may
  be saved but not shown.

## First run in game (2026-12-17)

- The list found 11 garages (9 x `garage_01`, 2 x `garage_02`, 13 spots), 9 parked cars and 1,456 items. No car was beyond a
  limit.
- The copy went to spot 1 of a `garage_01`. The transaction was accepted (result 0), but no car was found in that spot in
  about a minute of searching, until the game was closed. So the game most likely drops a car beyond the limit. Not proven
  yet: the old code did not write down whether the item turned up somewhere else.
- The search itself held the game for about 2.4 s at a time (a region query before each of about 13,000 reads). Fixed the
  same day: block reads, a 2 s limit, and a clear result line (`NOT KEPT` with the new items elsewhere, or `car item ...`).
- New control row: the same copy into a free spot that a garage does show.

## Second run in game (2026-12-17): the size is a real limit

- Control: a car copied into the free spot 0 of a `garage_01` stayed (1,456 items before, 1,465 after: the car and its 8 parts).
- Beyond the limit: the same order for spot 1 of a `garage_01` was accepted and dropped; not one new item anywhere.
- So the method works, and the number of spots comes from the garage item.

## Next: a larger garage item

`garage_03` exists in game-written saves (the penthouse) in the same slot (`slotid_garage`) of the same kind of container
(`slotid_garage_container`) as `garage_01` (known from save-garage). The row *enlarge a garage to 3 spots* swaps the item
of one garage that has nothing to lose, checks each step, and puts the old item back when the game refuses.
Unknown: whether the interior of a one-car garage has places for more cars.

## Third run in game (2026-12-17): the larger garage item is accepted

- `garage_01` of property `4035403B` was taken out and `garage_03` put in; the game kept it (`FB904456`, 1,465 items before and after).
- Two cars were then copied into its spots 0 and 1 and both were kept with their parts. Spot 1 was refused in a `garage_01`.

## Confirmed in game (2026-12-17)

- The enlarged garage and its cars survive saving, restarting and loading. The interior shows one car only; the game calls the
  others by phone, so the physical place does not matter.
- The game's own line when registering a car read "14/13 vehicles stored".

Where does the 13 come from? At that moment the garages had 8 x 1 + 3 + 2 = 13 spots without the 2 of the safehouse parking, and
15 with it. Before the enlarging it was 11 and 13. So 13 is either the live sum without safehouse parking (then every
enlarged garage raises it by 2 and registering works again), or an old sum that is never updated. One more enlarged garage
decides it: 15 means live.

## Second garage enlarged, by choice (2026-12-17 01:21)

- The list showed 12 cars in 15 spots (13 without the safehouse parking) and 15 saved cars in all: two stood in
  `vehicle_storage_personal` (cars that are out), one in the phone-list storage `D74179C5`.
- The chosen garage (property `D11302F8`) became a `garage_03`; its car, an exact copy of others, left with its 8 parts. The
  first use of removing a car with its parts: all 10 items gone.
- Sums afterwards: 14 saved cars, 15 spots without the safehouse parking (17 with it).

## Where the 13 comes from (2026-12-17)

After enlarging two garages, saving, restarting and loading, the game still showed "13/13 vehicles stored". A read of the running
game's memory (nothing written) found the reason:

- Property table at image+`0x07BD5BE8` (pointer, u16 count 27), `0x90` bytes each: `+0x00` name label, `+0x08` property, `+0x0C`
  kind, `+0x48` entries, `+0x58` places (pointer, u16 count, u16 capacity), `+0x68` activation. (Table address and strides
  are known from vi-natives by ragetools; its offsets start 8 bytes later.)
- A place is `0x40` bytes: `+0x00` name, `+0x04` id, `+0x10` x y z, `+0x20` heading, `+0x24` type, `+0x2C` flags.
- Type `0x4A9327BF` is a parking spot: one `slotid_vehicle_0` in each one-car garage, `_0` and `_1` in the two-car garage and in
  the safehouse parking, plus one `valet_parking`. Without the valet spot the 11 owned properties have exactly 13.

So the number belongs to the property, not to the garage item. This also explains why only one car stands inside an enlarged
garage. The row *the game counts the new spots* gives those properties a longer copy of the list.

## Where the size is stored (2026-12-17, read only)

Two earlier statements in this file were wrong: the item database does hold the limit, and the probe of 2026-12-13 got zeros only
because its arguments were shifted by one.

- Item database: pointer at image+`0x0ABB75A0`; sorted table at `+0x58` (pointer, u16 count), `0x68` bytes an entry: item hash at
  `+0x00`, item info at `+0x08` (pointer to the record, then the hash again). The record holds the slots the item offers at
  `+0x18` / `+0x20` (12 bytes each) and the slots it fits into at `+0x28` / `+0x30` (4 bytes each).
- The game has five garage items: `garage_01`, `garage_02`, `garage_03`, `garage_05` and **`garage_10`**, each offering
  `slotid_vehicle_0` .. `N-1`. All 388 items that fit into a vehicle spot fit into `slotid_vehicle_0` .. `_19`.
- An inventory item knows its type only by one pointer (`+0x38`) to the item info. No second copy of the hash was found.

*All garages: 10 spots* changes that pointer to the info of `garage_10`; the cars stay under the garage item. It also gives the
properties their longer place list, but only while the player is more than 300 m away (off again within 250 m), so that the game
does not place cars in the walls of a small garage.

## Open

1. Do all 10 spots work, and do they survive saving, restarting and loading?
2. Is there a limit of about 40 cars in all?
3. *Remove the copy* in game.
