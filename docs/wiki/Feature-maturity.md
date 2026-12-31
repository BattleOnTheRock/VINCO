# Feature maturity

One set of levels for the menu list, the README and this wiki. The level is read from each row's own text in the menu source (`tools/list_features.py`), so it never claims more than the menu says.

| Level | Meaning | Rows |
|---|---|---|
| **Known gap** | the row text says it had no effect in game | 1 |
| **Lab** | experimental, locked until SETTINGS › Labs › Experimental features is ON | 80 |
| **Stable** | confirmed in game (the row text records the date) | 255 |
| **Testing** | released, the row text says it is in testing | 104 |
| **Released** | released, no in-game confirmation recorded yet | 201 |

**Risk** is separate: *risky* rows can change the rest of the playthrough and ask before they run (25 rows).

A row moves up when its in-game test passes and the row text records the date (*Testing* or *Released* → *Stable*); a Lab row leaves Labs only after an in-game test with a log line that proves the effect.

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
