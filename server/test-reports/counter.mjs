// The store of the fault reports and the count of the day. The provider runs exactly one copy of this (a Durable Object with SQLite), and it does one
// thing after the other, so what it adds up is right also when many requests come at the same moment. Only reports.mjs reaches it, through the
// binding COUNTER; it has no address of its own. The class kept its name from the time when it only counted, so that a deploy needs no new class.
//
// What it keeps, and nothing else:
//   today     the day and how many requests it had
//   once      the chance number of each request and the hour it came in, for 48 hours. Nothing leads from here to what the request said
//   versions  when a version was opened, how many faults it has, how many were beyond the limit, how much room it takes
//   faults    one row for each fault of a version, with all its numbers in one text: a request costs one write for a fault, not one for each number
//   samples   at most 20 for a fault, under a key made by chance: neither the key nor the order says which came together or when
// No table has row numbers of SQLite (WITHOUT ROWID): those would say what was written one after the other.

/** Requests in one day (UTC), all versions together. Fixed here on purpose, like OPEN_FOR. */
export const DAILY = 500;
/** What one version may take. VALUES: so many different ones of the three fields that come from no list are counted for a fault, the rest as one number: made-up reports cannot blow a row up. */
export const MOST = { faults: 2000, samples: 20, values: { game: 10, native: 50, trail: 300 }, bytes: 32e6 };
/** From so many requests on a fault shows more than its count. */
export const SHOWN_FROM = 3;
/** Hours that a chance number is known, and seconds after its opening in which a version is kept. */
export const ONCE_HOURS = 48, KEEP = 180 * 86400;
/** The free plan gives one object 1 GB. Above this nothing new is taken. */
export const STORED = 900e6;

const SINGLE = ["game", "layer", "native", "thread", "played", "foreign"], STATE = ["on", "mission", "screen", "day", "weather", "stars", "fps", "memory", "menu"];
const SAME = "version = ? AND kind = ? AND code = ? AND at = ?";

export class DailyCounter {
  constructor(ctx, _env, now = () => Math.floor(Date.now() / 1000)) {
    this.storage = ctx.storage, this.sql = ctx.storage.sql, this.now = now;
    const key = "version TEXT NOT NULL, kind TEXT NOT NULL, code TEXT NOT NULL, at TEXT NOT NULL";
    this.sql.exec("CREATE TABLE IF NOT EXISTS today (id INTEGER PRIMARY KEY CHECK (id = 1), day INTEGER NOT NULL, n INTEGER NOT NULL)");
    this.sql.exec("CREATE TABLE IF NOT EXISTS once (once TEXT PRIMARY KEY, hour INTEGER NOT NULL) WITHOUT ROWID");
    this.sql.exec("CREATE TABLE IF NOT EXISTS versions (version TEXT PRIMARY KEY, opened INTEGER NOT NULL, faults INTEGER NOT NULL, rest INTEGER NOT NULL, bytes INTEGER NOT NULL) WITHOUT ROWID");
    this.sql.exec(`CREATE TABLE IF NOT EXISTS faults (${key}, requests INTEGER NOT NULL, times INTEGER NOT NULL, samples INTEGER NOT NULL, numbers TEXT NOT NULL, PRIMARY KEY (version, kind, code, at)) WITHOUT ROWID`);
    this.sql.exec(`CREATE TABLE IF NOT EXISTS samples (${key}, chance TEXT NOT NULL, sample TEXT NOT NULL, PRIMARY KEY (version, kind, code, at, chance)) WITHOUT ROWID`);
  }
  one(text, ...values) {
    return this.sql.exec(text, ...values).toArray()[0];
  }
  async fetch(request) {
    const url = new URL(request.url), said = (value) => new Response(JSON.stringify({ said: value }));
    if (url.pathname === "/look") return said(this.room().said);
    if (url.pathname === "/add") {
      const report = await request.json();
      // All of it or nothing. Nothing in there waits for anything: no other request can come in between.
      return said(this.storage.transactionSync(() => this.add(report)));
    }
    if (url.pathname === "/tidy") return this.storage.transactionSync(() => this.tidy()), said("tidy");
    if (url.pathname === "/read") return this.read(url.searchParams.get("version"));
    return new Response("", { status: 404 });  // also for the questions of the program before this one: it takes that for a fault, and takes no report
  }

  /** Is there room today? DAY and N: the count to go on from. */
  room() {
    const today = Math.floor(this.now() / 86400), row = this.one("SELECT day, n FROM today WHERE id = 1");
    const n = row && row.day >= today ? row.n : 0, day = Math.max(today, row?.day ?? 0);  // a clock that goes back does not begin a new day
    return { day, n, said: n >= DAILY ? "full_today" : this.sql.databaseSize >= STORED ? "full" : "room" };
  }
  /** One request that reports.mjs has checked, field by field. */
  add({ version, opened, once, game, layer, faults }) {
    const now = this.now(), hour = Math.floor(now / 3600);
    const known = this.one("SELECT hour FROM once WHERE once = ?", once);
    if (known && hour - known.hour < ONCE_HOURS) return "again";
    const room = this.room();
    if (room.said !== "room") return room.said;

    let v = this.one("SELECT opened, faults, rest, bytes FROM versions WHERE version = ?", version);
    if (v && now - v.opened >= KEEP) this.forget(version), v = undefined;
    const before = JSON.stringify(v);
    v ??= { opened, faults: 0, rest: 0, bytes: 0 };
    for (const f of faults) this.count(version, v, { ...f, game, layer });  // the request says these two once, for all its faults
    if (JSON.stringify(v) !== before) this.sql.exec("INSERT INTO versions (version, opened, faults, rest, bytes) VALUES (?, ?, ?, ?, ?) ON CONFLICT (version) DO UPDATE SET faults = excluded.faults, rest = excluded.rest, bytes = excluded.bytes", version, v.opened, v.faults, v.rest, v.bytes);
    this.sql.exec("INSERT INTO once (once, hour) VALUES (?, ?) ON CONFLICT (once) DO UPDATE SET hour = excluded.hour", once, hour);
    this.sql.exec("INSERT INTO today (id, day, n) VALUES (1, ?, ?) ON CONFLICT (id) DO UPDATE SET day = excluded.day, n = excluded.n", room.day, room.n + 1);
    return "taken";
  }
  count(version, v, f) {
    const key = [version, f.kind, f.code, f.at];
    const row = this.one(`SELECT requests, times, samples, numbers FROM faults WHERE ${SAME}`, ...key);
    if (!row && v.faults >= MOST.faults) return void ++v.rest;
    if (!row) ++v.faults;

    const all = row ? JSON.parse(row.numbers) : { more: { game: 0, native: 0, trail: 0 } }, full = v.bytes >= MOST.bytes;
    /** Each of WORDS once more. In the order of the alphabet, so that not even that says which came first. */
    const add = (field, words) => {
      const there = new Map(all[field]), most = MOST.values[field] ?? Infinity;  // a Map: "constructor" is a word like any other
      let left = false;
      for (const w of new Set(words))
        if (there.has(w) || !(field in MOST.values) || (!full && there.size < most)) there.set(w, (there.get(w) ?? 0) + 1);
        else left = true;
      if (left) ++all.more[field];
      all[field] = [...there].sort(([a], [b]) => (a < b ? -1 : 1));
    };
    for (const field of SINGLE) add(field, [f[field]]);
    for (const field of STATE) add(field, [f.state[field]]);
    add("mods", f.mods);
    add("trail", f.trail.map(([step]) => step));  // in how many trails, not how often in one of them
    const numbers = JSON.stringify(all);
    v.bytes += numbers.length - (row?.numbers.length ?? 0);

    let samples = row?.samples ?? 0;
    if (samples < MOST.samples && !full) {
      const { stack, trail, mods, native, thread } = f, state = Object.fromEntries(STATE.map((s) => [s, f.state[s]]));  // in our order, not in the sender's
      const sample = JSON.stringify({ stack, trail, state, mods, native, thread });
      this.sql.exec("INSERT INTO samples (version, kind, code, at, chance, sample) VALUES (?, ?, ?, ?, ?, ?)", ...key, crypto.randomUUID(), sample);
      ++samples, v.bytes += sample.length;
    }
    if (row) this.sql.exec(`UPDATE faults SET requests = ?, times = ?, samples = ?, numbers = ? WHERE ${SAME}`, row.requests + 1, row.times + f.count, samples, numbers, ...key);
    else this.sql.exec("INSERT INTO faults (version, kind, code, at, requests, times, samples, numbers) VALUES (?, ?, ?, ?, 1, ?, ?, ?)", ...key, f.count, samples, numbers);
  }

  forget(version) {
    for (const table of ["samples", "faults", "versions"]) this.sql.exec(`DELETE FROM ${table} WHERE version = ?`, version);
  }
  /** Every hour. */
  tidy() {
    const now = this.now();
    this.sql.exec("DELETE FROM once WHERE hour <= ?", Math.floor(now / 3600) - ONCE_HOURS);
    for (const { version } of this.sql.exec("SELECT version FROM versions WHERE opened <= ?", now - KEEP).toArray()) this.forget(version);
  }

  /** Everything about a version that may be seen, one fault after the other, so that it never lies in the memory as a whole. The texts go out as they are kept. */
  *page(version) {
    const v = this.one("SELECT opened, rest FROM versions WHERE version = ? AND opened > ?", version, this.now() - KEEP);
    yield `{"ok":true,"version":${JSON.stringify(version)},"opened":${v?.opened ?? null},"rest":${v?.rest ?? 0},"faults":[`;
    const keys = v ? this.sql.exec("SELECT kind, code, at FROM faults WHERE version = ? ORDER BY requests DESC, kind, code, at", version).toArray() : [];
    let first = true;
    for (const { kind, code, at } of keys) {
      const f = this.one(`SELECT requests, times, numbers FROM faults WHERE ${SAME}`, version, kind, code, at);
      if (!f) continue;  // deleted while this was being read
      const name = JSON.stringify({ kind, code, at, requests: f.requests }).slice(0, -1), comma = first ? "" : ",";
      first = false;
      if (f.requests < SHOWN_FROM) {
        yield `${comma}${name}}`;
        continue;
      }
      const samples = this.sql.exec(`SELECT sample FROM samples WHERE ${SAME}`, version, kind, code, at).toArray();
      yield `${comma}${name},"times":${f.times},"numbers":${f.numbers},"samples":[${samples.map((s) => s.sample).join()}]}`;
    }
    yield "]}\n";
  }
  read(version) {
    const parts = this.page(version), bytes = new TextEncoder();
    const body = new ReadableStream({
      pull(to) {
        const { done, value } = parts.next();
        if (done) to.close();
        else to.enqueue(bytes.encode(value));
      },
    });
    return new Response(body, { headers: { "X-Said": "faults" } });
  }
}
