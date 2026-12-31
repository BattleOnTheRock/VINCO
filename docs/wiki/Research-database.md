# Research database

Every research topic in one place: what is known, what blocks it and what comes next. Source: [`specs/research.toml`](https://github.com/BattleOnTheRock/VINCO/blob/main/specs/research.toml). What we learned from others: [[Credits and licences|Credits-and-licences]]. Natives are never guessed.

## Open (4)

| Topic | Area | Known | Next | Sources |
|---|---|---|---|---|
| **Friendly factions, damage proofs, police dispatch** `friendly-factions` | PEOPLE | Relationship groups and damage multipliers go through functions whose argument values are not all visible; SET_ENTITY_PROOFS takes a flag word with unknown bits. | Log the proof bits one at a time with an in-game test; never guess. | Cheat-table research notes |
| **Content of your own in the game** `game-files` | RESEARCH | The game has functions that swap a model, hide one and put a thing up; the menu uses only these. | Prove in the game what is known from outside of it, first single things, then files. | vicerpf and vicerpf-modloader (MIT), GTA6-Asset-Info (facts only), own read-only measurement of the archives' first bytes |
| **Choose a radio station / radio off** `radio-station` | VEHICLE | 0xBB4785FF35F169D8 was GIVE_WEAPON_COMPONENT_TO_ENTITY, not a radio call (removed). SKIP_RADIO_FORWARD works for 'next' (Lab). | Confirm SKIP_RADIO_FORWARD in the log; look for a set-station native. | NativeDB; in-game log |
| **Engine revs and gear for the speedometer** `engine-revs` | VEHICLE | No native known for revs or the current gear in this build; the gauge uses the speed against the car's top speed. | Look for the values in the vehicle's handling data with a read-only probe. | NativeDB |

## Blocked (3)

| Topic | Area | Known | Next | Sources |
|---|---|---|---|---|
| **Character height / scale** `character-height` | ME | RDR2's _SET_PED_SCALE (0x25ACFC650B65C538) is not in the 1.0.2.1 native table; the NativeDB has no other ped-scale setter. Body shape rows change proportions only. | Watch new NativeDB releases. | GTA VI NativeDB (CC BY 4.0) |
| **Full object-pool scan** `object-pool` | RESEARCH | No verified object iterator for this build; the discovery sweep covers what the rays hit. | Verify a pool iterator against two sources before use. | Pools as gta6-mod-sdk by KillianG reads them, checked for peds and vehicles only |
| **Skip cutscenes** `cutscene-skip` | WORLD | No native in build 1.0.2.1. A table skips cutscenes by editing the anim-scene manager in memory directly. | Look for a script-side way (a native the game's own skip uses) before any memory write. | Cheat-table research notes |

## Solved (3)

| Topic | Area | Known | Next | Sources |
|---|---|---|---|---|
| **Bank balance** `bank` | INVENTORY | Deposits go through the game's own transaction (out of Labs after the save test); DEPOSIT confirmed in game. | - | Learned from gta6master by oakboat (same build) and save-garage by NotHGM (the bank model) |
| **Clothing and the wardrobe** `clothing` | ME | Built through the game's own look and dressing routines (build 1.0.2.1 only, every routine's first bytes checked); 4,831 catalogue items, 4,701 with pictures. | - | Learned from Kerosene; own analysis |
| **Garage size beyond the limit** `garage-size` | VEHICLE | Every garage can use the game's own 10-spot list in place (Lab, risky); a car copy into a free spot is confirmed; enlarged garages survive save and load. | In-game check of All garages: 10 spots after more loads. | Own analysis; learned from save-garage by NotHGM |

## Rejected (1)

| Topic | Area | Known | Next | Sources |
|---|---|---|---|---|
| **Weapon-wheel items and phone contacts** `weapon-wheel` | INVENTORY | Looked at (VISE notes) and left out on purpose on 2026-12-19. | - | The notes of VISE by letilav0 |

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
