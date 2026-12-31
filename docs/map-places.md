# Places on the world map

The map of the pause menu shows few of the shops, services and sights of the state, and it says the name of none. With *Places on the world map* the menu draws them on it: a symbol for each place, a card with its name when you point at it, and a legend. In testing.

## For players

The row is in the menu beside *Names on the world map*:

| Choice | What you see |
|---|---|
| Off | the game's map as it is |
| Symbols and names | the places, and the card when you point at one |
| With our own list | the same, with our list of the kinds at the left, where the game has its own (from the start) |
| Symbols with legend | the same, with the legend at the lower left |

* **Zoomed out** there are fewer symbols and small dots between them; the closer you zoom, the more. Close by the symbols carry their names where there is room.
* **Point at a place** with the mouse or the pad: a card says its name, what it is, a note such as the usual hours, and whether you can walk in. When more places stand in the same spot, it says how many.
* **A mint ring with a small door**: you can walk in.
* **Our own list** (in testing) lies over the game's list at the left and takes the clicks on itself. Click a kind to show or hide it, *only* to see it alone, *>* for its places with the nearest first, *Walk-in* for the places you can walk into. *The game's list* brings back the game's own, with its missions and what is new, and *Our list* ours. What you chose is kept in `VINCO_MapKinds.txt`. A destination is set as before: point at the place and use the key the game shows.
* **The legend** lists what is in the picture now, with how many there are. When there are very many kinds it names the most frequent ones and counts the rest.

The places come from mods. *Better Life > Map markers* gives about 2,400 of them, and on wish nearly 6,000 things to find and to do; on its page *World map* you choose the kinds. What there is to find is off at first, so that nothing is given away. Without such a mod nothing is drawn.

The map is only read, nothing of the game is changed. In a version of the game whose map the menu cannot read, the row is grey and says so.

## For authors

```lua
vh.map_places("stands", {
  {name = "Sal's Ice", x = 120, y = -340, icon = "cup", colour = "orange", group = "Ice cream", note = "usually open until 20:00"},
  {name = "Harbour Books", x = 180, y = -300, icon = "book", colour = "purple", group = "Book shops", inside = true},
})
```

| Field | |
|---|---|
| `name` | up to 60 letters; not translated. Without one the card shows the group |
| `x`, `y` | where it is in the world |
| `icon` | one of the symbols of `vh.draw_icon`; `pin` when left out |
| `colour` | one of the ten words of `vh.marker_colour`; `light_blue` when left out |
| `group` | the word in the legend, up to 40 letters. The legend shows the symbol and the colour of the first place of a group: give all of them the same |
| `note` | one short line, up to 80 letters |
| `inside` | `true`: you can walk in |

`group` and `note` go through the menu's translations. A list stays until you give another one with the same key, take it away with `nil`, or your mod ends. 12,000 places of all mods together.

**Which ones are seen when there is no room for all**: the rare kinds first, so that the one hospital of a district is not lost among its restaurants, and within a kind those you can walk into. Moving the map never swaps a symbol for a dot, only zooming does.
