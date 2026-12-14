# Garage spots: research and experiment

Question: can a garage hold more cars than the game gives it?

## What is known (2026-12-14)

- Garages are inventory items named `garage_0N`; the number in the name is the number of parking spots. A parked
  car is an item under the garage item, in the slot `slotid_vehicle_K`; the car's parts are child items of the car.
  (Facts from game-written saves documented by NotHGM/save-garage, and from worldsmith by worldsmithh as used in
  Raxu14/palmline.)
- The item database does not hold the limit: `_ITEMDATABASE_GET_ITEM_MAX_COUNT_IN_SLOT` (`0x1D895AB517F1AF41`)
  returned 0 for every garage item and slot in game (read-only probe, 2026-12-13). A memory patch of an item
  definition is therefore not a way.
- No native puts an item into a given slot under a given parent. palmline does it with the game's own inventory
  transaction, called by address (begin, build an add op, add, submit), and only offers spots `1..N-1` for `N > 1`:
  a hint that spots beyond the size are not shown by the game.

## The experiment (Lab, risky)

*GARAGE › Driving › My vehicles*, with Labs on:

1. **Garage experiment: list garages and cars** – read only; writes every garage and its parked cars to the log.
2. **Garage experiment: copy a car into an extra spot** – copies a car of the smallest garage that has one, with
   its parts and its car record, into spot `N` of a `garage_0N` (one past the last spot).
3. **Garage experiment: remove cars beyond the limit** – the undo.

Safety:

- Build 1.0.2.1 only. Before any call the first 12 bytes of each game function are compared with
  `game_scarlett_master.exe` (PE timestamp 1794606036); on any difference nothing is called.
- Before every write the save folder `<game>\data\<title>\saves` is copied to `saves.before-vinco-garage-<time>`.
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

Method: worldsmith by worldsmithh (GPL-3.0), as used in Raxu14/palmline. The code in `menu/garage_items.h` and
`menu/menu.cpp` is VINCØ's own.

## Open

In-game test: list → copy → save → reload → look in the garage (does the extra car show, can it be taken out?) →
list again. Report the log lines in an issue.
