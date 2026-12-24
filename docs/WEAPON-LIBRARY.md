# Weapon library

[← VINCØ](../README.md)

The weapon catalogue of the menu: *INVENTORY › Weapons › Weapon catalogue*.

## What it shows

The weapons of the running game as cards, with name, class and picture. Classes stand on the left, NUM / searches by name or class. The base is a list of 117
weapons that comes with VINCØ (`menu/weaponlist.h`), so that the menu can check a weapon before the game has loaded its own catalogue. What a newer version of the game adds
comes from that catalogue. A weapon without a picture shows a drawn sign instead.

The list has 14 headings: pistols, revolvers, flare and stun guns, submachine guns, assault rifles, tactical rifles, sniper rifles, shotguns, machine guns, launchers, grenades
and bombs, melee weapons, sports and games, tools and gadgets. Each weapon stands under exactly one of them, by its class in the game. The page *Give Weapon* has the same headings.

- *Give every weapon* and the four weapon sets leave out sports things and tools: with one of them given, choosing "unarmed" kept switching to it. *Give all* under their heading gives them.
- Five single pieces are only given by their own row: *Girardi ES18 Burst*, *Wrench 2*, *Small Football*, *Small Golf Putter* and *Easter Egg Ball*. They are second pieces of a thing, or made for one mission.

## What the buttons do

| Button | What happens |
|---|---|
| **Equip** | takes a weapon into your hand that you **already own**. The menu asks the game first whether you own it; if not, it says so and changes nothing |
| **Give** [Lab] | asks the game to put the weapon into your inventory, the way the game itself hands things out. Then the menu looks for some seconds whether you own it and tells you the result. Locked until *SETTINGS › Labs* is on |

**When the game refuses,** nothing is added. The message says so, and the log has the answer of the game. It can be busy with something else (a mission, a scene, a load);
try again when you walk about freely. The rows *Give weapons* on the same tab give a set, a group or all weapons the same way, one after the other.

Parts, finishes and named versions are on *Customize weapon* and in the weapon studio: [UNIQUE-HASHES.md](UNIQUE-HASHES.md).

## Existing collections

The game has four collections of its own. In a test on 2026-12-13 it ignored them for the player's character, so the menu gives weapon by weapon instead.

| Preset | Description shown in menu | What the SDK exposes |
|---|---|---|
| Basic | General starter collection | Collection key only; not the individual item list |
| Gunslinger | Sidearm-focused collection by name | Collection key only; not the individual item list |
| Heavy | Heavy-weapon collection by name | Collection key only; not the individual item list |
| Stealth | Stealth-oriented collection by name | Collection key only; not the individual item list |

The descriptions identify the preset theme implied by the collection identifier. They are not a
claim that the underlying collection has been reverse-enumerated item by item.

## What the menu does not promise

A weapon is known to the game by a key, and a key can change or disappear with a new version of the game. The menu supports build 1.0.2.1 and asks the game before it uses
a key. On another build a weapon may be missing or refused.
