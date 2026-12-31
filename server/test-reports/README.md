# Test reports: the server

Takes the fault reports that players of VINCØ have agreed to send, and only adds them up. A report is made of fixed codes: words from closed lists,
numbers with steps, places in a program. What it may say is written in `FORMAT.md`; anything else is refused as a whole. No log is sent or kept.
It is written for a Cloudflare Worker with one Durable Object, on the free plan, and needs no packages.

The menu knows this server by `kAddress` in `menu/test_reports.h`. A build without a release time (`menu/release_time.h`) sends nothing, and the server takes nothing for a version that has not been opened.

Contact for questions: info.vinco@gmx.de

| File | What it is |
|---|---|
| `FORMAT.md` | what a report may say, and what the server does with it |
| `reports.mjs` | the server's rules: who may send, and the check of every field |
| `words.mjs` | the closed lists of the format, the same as in the menu |
| `counter.mjs` | the numbers, their limits and the count of the day: the Durable Object |
| `worker.mjs` | what the provider runs: requests, and the clean-up every hour |
| `wrangler.example.jsonc` | an example of the settings, without any id |
| `memory_store.mjs`, `local.mjs` | the Durable Object in memory and a web server, for this PC only (127.0.0.1) |
| `test.mjs`, `sample_report.mjs` | the tests, and reports for them |
| `runtime_test.mjs` | the same worker in the provider's own runtime on this PC; needs a folder with wrangler |
| `open_version.py` | prepares opening or closing a version; shows it only, unless `--write` |
| `check_server.py` | asks the server: this version open, an invented one refused, later locked |
| `read_reports.py` | fetches the numbers of a version, checks them and writes an overview in German |
| `OPERATING.md` | how to run it, step by step |

```
node test.mjs             the tests, with a clock of their own and no network
node test.mjs --measure   the processor time of the largest request as well
node local.mjs 8080       the server on this PC, everything in memory
```

## What it does

- `GET /v1/open/<version>`: whether this version may send, with the server's time. The menu asks this first.
- `POST /v1/faults`: one report, 32 KB at most. 201: taken. 200: taken before. 400: not the format; the menu does not send it again. A request is taken
  wholly or not at all.
- `GET /v1/faults?version=<version>`: all numbers of a version, only with `Authorization: Bearer <READ_SECRET>`. A fault shows nothing but its count until it
  came in 3 requests.
- **Seven days.** A version is open for 7 days from the time in `VERSIONS` on, and only while `SWITCH` is `on`. The 7 days are fixed in
  `reports.mjs`. Both settings come from the environment; no request changes them. Missing, broken or unknown means closed. A report that is still
  on its way when the time ends is not counted.
- **500 a day**, all versions together. Then the answer is 507 with `"why": "full_today"` and `again_at`, the next 00:00 UTC. The question about the version
  says it, too. A storage that is full answers the same way with `"why": "full"`. When the counter does not answer, nothing is taken (503).
- **Ten reports an hour from one sender**, and 40 requests of any kind. An IPv6 connection counts as one sender with all its addresses (/64). More than that
  gets 429, "later". Players behind one address share the ten.
- **Every hour** the clean-up deletes the chance numbers (`once`) after 48 hours, and everything about a version 180 days after its opening. Reading refuses
  such a version even before that.
- No IP address is stored or logged. To limit how often somebody asks, a hash of the address with a salt that changes every hour is kept in memory, never in the
  storage. Nothing of a request is ever logged.

## What it keeps

One Durable Object with SQLite and five tables. None has row numbers, except the one of the day: they would say what was written one after the other.

| Table | A row |
|---|---|
| `today` | the day and how many requests it had |
| `once` | the chance number of a request and the hour it came in. Nothing leads from here to the numbers |
| `versions` | when a version was opened, how many faults it has, how many were beyond the 2,000, how much room it takes |
| `faults` | one for each fault of a version. All its numbers stand in one text, so a request writes one row for a fault, not one for each number |
| `samples` | at most 20 for a fault, under a key made by chance |

Three fields come from no closed list: `game`, `native` and the number of a `row:`. For a fault 10 different versions of the game, 50 natives and 300 steps are
counted by name, the rest as one number. A version may take 32 MB of numbers and samples; after that it counts on, without new samples and new words. Both keep made-up reports from
filling the storage.

## A full day and the free plan

Read on 2026-12-26; look again before relying on it. The limits of a day begin anew at 00:00 UTC. Rows written and read are measured in the provider's runtime on
a PC, with the largest report (`runtime_test.mjs`).

| | Allowed | 500 requests of 5 faults | Everything else |
|---|---|---|---|
| Rows written | 100,000 a day | 500 x 13 = 6,500 | chance numbers deleted: 500. A version deleted after 180 days: at most 5,000 for each of its 7 days, 35,000 |
| Rows read | 5 million a day | 500 x 11 = 5,500 | clean-up about 36,000; reading a version at most about 22,000 |
| Requests to the object | 100,000 a day | 500 | questions of the menus: one in 30 seconds for each running copy of the Worker, 2,880 a day |
| Time of the object | 13,000 GB-s a day | | awake all day long it would be 86,400 s x 0.128 GB = 11,060 |
| Storage | 1 GB for an object, 5 GB for the account | at most 16 MB a day | nothing new is taken above 900 MB |
| Processor time of a request | 10 ms for the Worker, 30 s for the object | the check of 32 KB | `node test.mjs --measure` says it for a PC; it has to stay far below 10 ms |

At most 13 rows: one each for the day, the chance number and the version, and two for a fault (its numbers, a sample).

Sources: developers.cloudflare.com, `/durable-objects/platform/pricing/`, `/durable-objects/platform/limits/`, `/workers/platform/limits/`,
`/d1/platform/pricing/` (how rows are counted), `/durable-objects/api/sqlite-storage-api/`, `/durable-objects/reference/durable-objects-migrations/`.

## Deletion

Nobody can find "the reports of this person": there is no name, no receipt and no link from a sender to a number. Somebody who asks by mail gets this honest answer,
and the date on which everything about the version goes. The overview of `read_reports.py` says that date; delete your copies on the same day.

A log that a player sends **by e-mail** goes another way: you see the address, and no clean-up knows about it. `OPERATING.md` says what to do.

## What only the live server can show

1. **Processor time**: whether the 10 ms of the free plan hold there. The page of the Durable Objects says 30 s for the object, and does not say whether the free plan
   has less.
2. **Where it lies**: with Cloudflare, possibly outside the EU. It is encrypted at rest, with keys that Cloudflare holds.
3. **The provider's own records**: it sees the IP address of every request. What it logs itself, for how long, and what can be switched off,
   belongs into the privacy text. `observability` is off in the example; check that nothing else (Logpush, tail, analytics) is on. And a contract for
   processing on your behalf. The storage of an object can be brought back to any moment of the past 30 days
   (point-in-time recovery, `/durable-objects/api/sqlite-storage-api/`; the page names no way to switch it off). So what the clean-up deletes, the chance numbers
   too, is out of reach for this program at once, and at the provider up to 30 days later. The privacy text has to say so.
4. **Rate limits**: they count in memory, for each running copy of the Worker on its own. They slow a careless client down and stop no attack. Somebody
   who wants to can use up the 500 of a day with made-up reports from a few addresses, and make numbers up. Then the real ones wait for the next day.
   A rate limiting rule of the provider in front of `/v1/*` is the real brake.
5. **`CF-Connecting-IP`**: that the provider sets it and a client cannot.
6. **Settings**: that a changed `SWITCH` or `VERSIONS` reaches every place of the provider within minutes.
