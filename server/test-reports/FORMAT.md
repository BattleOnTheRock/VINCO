# The fault report, format 1

What the menu sends after a yes, and all the server takes. The menu (`menu/fault_report.h`), the server (`reports.mjs`) and the reader
(`read_reports.py`) keep to this page. Whatever is not written here is refused as a whole, not repaired.

**The rule behind it:** every value is a word from a fixed list, a number with steps, or a place in a program. No free text, no name, no path, no
place on the map, no time of day, no amount of money, no name of a mod that is not ours, no identifier of a PC, an account or a session.

## One request

`POST /v1/faults`, `Content-Type: application/json`, header `X-Vinco-Version` as today, body at most 32 KB, UTF-8, only ASCII letters in it.
One request holds the faults of one session, 1 to 5 of them. It goes at the next start of the game.

```json
{
  "format": 1,
  "once": "9f2c51d07be3a846",
  "menu": "1.0.1",
  "game": "1.0.2.1",
  "layer": "vodka",
  "faults": [{
    "kind": "crash",
    "code": "c0000005",
    "at": "menu+1a2b30",
    "native": "3fef770d40960d5a",
    "thread": "menu",
    "stack": ["menu+1a2b30", "menu+9f10", "game+88a1c4"],
    "count": 1,
    "played": "30-120",
    "state": {"on": "car", "mission": "no", "screen": "play", "day": "night", "weather": "rain", "stars": "0", "fps": "30-60", "memory": "ok", "menu": "open"},
    "mods": ["taxi", "pet"],
    "foreign": "1-3",
    "trail": [["mod-on:weather", "long"], ["enter-car", "5m"], ["row:1f3a90bc", "30s"], ["garage", "5s"]]
  }]
}
```

| Field | Values |
|---|---|
| `once` | 16 hex letters, made anew by chance for every request and used for one thing: a request that is sent again because its answer was lost is not counted twice. The server keeps it apart from everything else, for 48 hours |
| `menu` | as `X-Vinco-Version`; both must be the same |
| `game` | digits and dots, at most 20 letters, or `unknown` |
| `layer` | `vodka` `cnf` `other` |
| `kind` | `crash` the game went down; `script` one of our mods ended with an error; `guard` the menu switched something off by itself or found that something was not put back; `stall` the menu held the game for longer than 250 ms, after at least 10 s of play in one piece: loading does not count |
| `code` | crash: 8 hex letters. script: `nil` `call` `type` `args` `memory` `time` `other`. guard: a name from the menu's own list, form W. stall: `250` `500` `1000` `3000` (at least so many ms) |
| `at` | crash and stall: form P. script: `mod-id/file:line`, mod-id is one of ours, file is `main` or another file of that mod, form W. guard: form W |
| `native` | 16 hex letters or `none` |
| `thread` | `menu` `other` |
| `stack` | at most 12 of form P, newest first; may be empty |
| `count` | 1 to 999, the same fault in the same session |
| `played` | minutes: `0-5` `5-30` `30-120` `120+` |
| `state.on` | `foot` `car` `bike` `boat` `plane` `heli` `other` |
| `state.mission` | `yes` `no` |
| `state.screen` | `play` `load` `film` `pause` |
| `state.day` | `day` `night` |
| `state.weather` | `clear` `clouds` `rain` `storm` `fog` `other` |
| `state.stars` | `0` `1-2` `3+` |
| `state.fps` | `0-30` `30-60` `60+` |
| `state.memory` | `ok` `low` (less than 10 % of the PC's memory free) |
| `state.menu` | `open` `closed` |
| `mods` | ids of our own mods that were on, at most 64, each once, sorted, form W |
| `foreign` | how many mods of others were on: `0` `1-3` `4+` |
| `trail` | at most 30 steps, oldest first: a step and how long before the fault: `5s` `30s` `5m` `long` |

Every `state` value may also be `unknown`. All fields are there, always; no others.

- **Form P**, a place in a program: `menu` `hook` `studio` `game` `layer` `windows` `other`, then `+` and 1 to 8 hex letters: the distance from the
  start of that module. `other` always stands alone, without a distance: nothing is said about programs that are not ours, the game's, the layer's or Windows'.
- **Form W**, a word: `[a-z][a-z0-9-]{0,39}`.
- **A step** is a word from the list in `menu/fault_steps.h`, for some with `:` and a word behind it (`mod-on:taxi`), or `row:` and 8 hex letters.
- **`row:`** is a row of the menu that was pressed: FNV-1a, 32 bits, of its English label, and only when that label is fixed text of the program.
  A row that shows something the player named, or a row of somebody else's mod, is the step `row-own`. The reader finds the label again in `lang/de.txt`.

## What the server does with it

- It checks every field against this page. One mistake, and nothing of the request is taken (400).
- It adds up, for each version, `kind`, `code` and `at` (together: the fault): how often; how often with each value of `game`, `layer`, `native`, `thread`, `played`,
  `state`, `foreign`, each mod and each step of the trail.
- It keeps at most 20 samples of a fault: `stack`, `trail`, `state`, `mods`, `native`, `thread`. A sample has no time, no sender and no link to the others of its request.
- It gives the reader samples and the numbers beside the count only for faults that came in at least 3 requests. Until then only fault and count.
- At most 2,000 different faults for a version, then only those that are known are counted, and the rest as one number.
- 500 requests in a day, all versions together. A version is open for 7 days, as before. 180 days after its opening everything about a version is deleted.
- All of it lies in the one Durable Object. There is no report that could be looked up, given back or deleted alone.

| Answer | |
|---|---|
| `201 {ok:true}` | taken |
| `200 {ok:true}` | the same `once` again: was taken before |
| `400` | not this format: the menu does not send it again |
| `403`, `507`, `429`, `503` | as before: over or closed, full today, too often, not now |

`GET /v1/open/<version>` stays as it is. `GET /v1/faults?version=<version>` gives everything about a version, only with the secret.
`POST /v1/reports`, receipts and the KV storage are gone.
