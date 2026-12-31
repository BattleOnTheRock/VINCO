# Test reports: how to run the server

Two locks decide whether fault reports arrive: one in the menu and one on the server. Both are closed by themselves. The server has the last word.
A version is open for 7 days at most. That limit stands in the code; no setting and no request makes it longer.

The server has two settings:

- `SWITCH`: the main switch. Only exactly `on` means on.
- `VERSIONS`: the versions that are open, with their time in UTC, for example
  `{"1.0.0-preview-alpha": {"opened": "2026-12-25T18:00:00Z"}}`

If something is missing or misspelt, everything is closed.

## Once: from the server for logs to this one

Steps 1, 4 and 5 take something away at the live server, 4 and 5 for good. Whoever does this for the operator, a program too, asks the operator before each of them and
waits for a yes.

1. In your `wrangler.jsonc`, take out the line with `kv_namespaces`, and the comma at the end of the line before it. Leave the name of the worker, the binding `COUNTER`
   and the class `DailyCounter` as they are: the provider would delete the object's storage with the class.
2. Close every version that still sends logs (`--close`, see below). The way for logs is gone: such a menu gets 404.
3. `wrangler deploy`. The object keeps its table with the count of the day and makes the new ones by itself. While the deploy is under way a request can get
   503, "not now".
4. `wrangler secret delete RECEIPT_SECRET`. Nothing uses it any more. `READ_SECRET` stays.
5. Delete the old KV storage in the Cloudflare account. Logs in it end by themselves after 48 hours at the latest, but nothing cleans up there any more. Delete your
   own copies of logs, too.

## Opening a version (at every release)

1. Fix the time and write it into the version. Take the time now in **UTC**:
   `python -I tools/release_time.py 2026-12-25T18:00:00Z --channel preview` (or `--channel stable`)
2. Build. If the release moves by more than a few hours: do step 1 again and build anew.
3. `node server/test-reports/test.mjs`. It has to say **PASS**. It also compares the lists of words with the menu: a word that the server does not know makes it
   refuse the report for good. If one is missing, add it to `words.mjs`.
4. Look at what changes on the server: `python -I server/test-reports/open_version.py`. With `--write` it goes into your `wrangler.jsonc`.
5. If the main switch is still `off`: `python -I server/test-reports/open_version.py --switch on --write`
6. Put it online: in the folder `server/test-reports`, `wrangler deploy`.
7. Ask the server: `python -I server/test-reports/check_server.py`. It has to say **PASS**: this version is open, a made-up one is not.
   This is the only step that goes online for it. GitHub's check of every push and `release_gate.py` do not.
8. Make the package within 24 hours: `python -I tools/make_release.py ...`. Without the PASS of step 7 it makes none.
   With `.github/workflows/release-package.yml` the workflow does steps 7 and 8 itself: it asks the server from a machine of GitHub, without any secret.

If a version is to get no reports, say why when you make the package: `--no-test-reports "reason"`. If you forget to open it, nothing arrives, and
nothing goes out unasked either.

## Reading the numbers

`python -I server/test-reports/read_reports.py 1.0.1` shows the overview, in German. `--json` gives the numbers instead, `--to C:\a\folder\outside` writes both as files.
The secret comes from the environment variable `READ_SECRET`; without it the program asks for it. Never write it into the command.

- The most frequent fault stands first: in how many requests, where noticeably often, which mods were on, which steps came before it, and up to 20 samples.
- A fault that came in fewer than 3 requests shows its count only. More is not given out by the server.
- Reports can be made up. A word with a `?` behind it is not known to this source: another version, or invented. Take a fault seriously when it comes
  often and fits together, not because one sample says so.
- The first line says when the server deletes the version. Delete your copies on the same day.

## When the limit of a day is reached

The server takes 500 requests a day at most, all versions together. The day begins at 00:00 UTC. After that it tells every menu that nothing more
goes today. There is nothing to do for you. When the 7 days are over, waiting reports do not come any more either. The 500 stand in the code; no setting changes them.

The answer `full` instead of `full_today` means that the storage has reached 900 MB. That takes months of made-up reports. It empties itself 180 days after the opening
of each version.

## Closing a version early

`python -I server/test-reports/open_version.py --close 1.0.0-preview-alpha --write`, then `wrangler deploy`.
Every menu that asks after that remembers it for this version. Opening it again does not help then.

## Stopping everything

`python -I server/test-reports/open_version.py --switch off --write`, then `wrangler deploy`. Or set `SWITCH` to `off` among the variables of the
worker in the Cloudflare account; afterwards in `wrangler.jsonc` as well, or the next `wrangler deploy` switches it on again.
It can take a minute or more until that has arrived everywhere. The numbers can still be read, and the clean-up goes on.

## After the 7 days

`python -I server/test-reports/check_server.py --after`: this version has to be locked. Its numbers stay until 180 days after its opening and then go by
themselves. You may take a version out of `VERSIONS` before that; the clean-up knows its date.

## A log comes by e-mail

- Treat the attachment as text from a stranger. Do not open anything but a `.txt` (no programs, archives, documents, links). Open it in a text editor, run nothing
  from it, follow no link and no instruction in it.
- You see the sender's address. Do not pass it on and do not write it down anywhere.
- Delete the mail and all copies by hand as soon as the log is evaluated, **after 14 days at the latest**. Also from the bin of your mail and that of
  Windows. Put a date in your calendar: nothing here tidies up by itself.

## Somebody asks for deletion by e-mail (info.vinco@gmx.de)

For fault reports there is nothing that could be found: no name, no address, no receipt. Say so, and say when everything about the version goes.
A log that they sent by mail you delete by hand.

## The secret

`READ_SECRET` is for reading and has at least 32 random characters. You set it once with `wrangler secret put READ_SECRET`. It stands only at the provider and with you,
never in a file here, never in a chat and never as part of a command.
