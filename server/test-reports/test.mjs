// node test.mjs             the server's rules, with a clock of the test's own and no network
// node test.mjs --measure   the processor time of the largest report as well; on a PC that has nothing else to do
import { existsSync, readFileSync } from "node:fs";
import { DatabaseSync } from "node:sqlite";

import { DAILY, KEEP, MOST, SHOWN_FROM, STORED } from "./counter.mjs";
import { memoryCounter } from "./memory_store.mjs";
import { createServer, LIMITS, OPEN_FOR, reportOf, stateOf } from "./reports.mjs";
import { chance, fault, largest, report } from "./sample_report.mjs";
import * as words from "./words.mjs";
import worker from "./worker.mjs";

let passed = 0, failed = 0;
const check = (what, ok, note = "") => (ok ? ++passed : (++failed, console.log("FAIL: " + what, note)));
const V = "1.0.0-preview-alpha", W = "1.1.0", iso = (t) => new Date(t * 1000).toISOString().replace(".000Z", "Z");
const HOUR = 3600, DAY = 86400, SECRET = "a secret only for this test, long enough", bytesOf = (s) => new TextEncoder().encode(s);
const NO_LIMITS = { perSender: 1e9, reportsPerSender: 1e9, perHour: 1e9, reportsPerHour: 1e9 };
const same = (a, b) => JSON.stringify(a) === JSON.stringify(b);

function world({ limits = NO_LIMITS, db } = {}) {
  const w = { time: Math.floor(1_800_000_000 / DAY) * DAY + 5 * HOUR + 1234 };
  const now = () => w.time, store = memoryCounter({ now, db }), opened = { opened: iso(w.time) };
  const env = { COUNTER: store, READ_SECRET: SECRET, SWITCH: "on", VERSIONS: JSON.stringify({ [V]: opened, [W]: opened }) };
  const server = createServer({ now, limits: { ...LIMITS, ...limits } });
  const ask = async (method, way, { body, headers = {}, ip = "203.0.113.7" } = {}) => {
    const answer = await server.fetch(new Request("https://reports.test" + way, { method, body, headers: { "CF-Connecting-IP": ip, ...headers } }), env), text = await answer.text();
    let value = null;
    try { value = JSON.parse(text); } catch { /* no answer of ours */ }
    return { status: answer.status, text, value, headers: answer.headers };
  };
  /** BODY: a report, or the text itself. */
  const send = (body, { version = V, ip, headers } = {}) => ask("POST", "/v1/faults", { body: typeof body === "string" || body instanceof Uint8Array ? body : JSON.stringify(body), ip, headers: { "Content-Type": "application/json", "X-Vinco-Version": version, ...headers } });
  const read = (version = V) => ask("GET", "/v1/faults?version=" + version, { headers: { Authorization: "Bearer " + SECRET } });
  const faults = async (version) => (await read(version)).value.faults;
  const rows = (table) => store.db.prepare(`SELECT * FROM ${table}`).all(), taken = () => rows("today")[0]?.n ?? 0;
  return Object.assign(w, { store, env, server, ask, send, read, faults, rows, taken, open: (v = V, more) => ask("GET", "/v1/open/" + v, more) });
}
const empty = (w) => ["today", "once", "versions", "faults", "samples"].every((t) => w.rows(t).length === 0);
const counts = (all) => all.reduce((m, a) => ((m[a.status] = (m[a.status] ?? 0) + 1), m), {});

{ // taking and adding up
  const w = world(), one = report(V), a = await w.send(one);
  check("a report is taken", a.status === 201 && same(a.value, { ok: true }));
  check("the example of FORMAT.md, with its spaces and lines", (await w.send(JSON.stringify(report(V), null, 2))).status === 201);
  check("each word of the format is taken", (await Promise.all([
    ...["vodka", "cnf", "other"].map((layer) => report(V, [fault()], { layer })), ...["1", "1.0.2.1", "12345678901234567890", "unknown"].map((game) => report(V, [fault()], { game })),
    ...["nil", "call", "type", "args", "memory", "time", "other"].map((code) => report(V, [fault({ kind: "script", code, at: "better-life/main:412" })])),
    ...words.GUARDS.map((code) => report(V, [fault({ kind: "guard", code, at: "wheel" })])), report(V, [fault({ mods: words.MODS })]), ...words.STEPS.map((step) => report(V, [fault({ trail: [[step, "5s"]] })])),
    ...Object.entries(words.STEPS_WITH).map(([step, behind]) => report(V, [fault({ trail: behind.slice(0, 30).map((b) => [`${step}:${b}`, "5s"]) })])), ...["250", "500", "1000", "3000"].map((code) => report(V, [fault({ kind: "stall", code, at: "game+ffffffff" })])),
    ...["hook+1", "studio+12345678", "game+0", "layer+a", "windows+b", "other"].map((at) => report(V, [fault({ at, stack: [at] })])), report(V, [fault({ stack: [], mods: [], trail: [], native: "none", count: 999 })]),
    ...Object.entries({ on: "foot car bike boat plane heli other unknown", mission: "yes no unknown", screen: "play load film pause unknown", day: "day night unknown", weather: "clear clouds rain storm fog other unknown", stars: "0 1-2 3+ unknown", fps: "0-30 30-60 60+ unknown", memory: "ok low unknown", menu: "open closed unknown" })
      .flatMap(([s, words]) => words.split(" ").map((word) => report(V, [fault({ state: { [s]: word } })]))),
    ...["0-5", "5-30", "30-120", "120+"].map((played) => report(V, [fault({ played })])), ...["0", "1-3", "4+"].map((foreign) => report(V, [fault({ foreign })])),
    report(V, [fault({ trail: [["row-own", "long"], ["row:00000000", "long"], ["mod-on:pet", "long"], ["row-own", "5s"]] })]),
  ].map((r) => w.send(r)))).every((r) => r.status === 201));

  const v = world();
  await v.send(report(V, [fault({ count: 3 })])), await v.send(report(V, [fault({ count: 4, thread: "other", state: { on: "foot" }, mods: ["arena", "pet"], trail: [["garage", "30s"], ["garage", "5s"]] })]));
  let [f] = await v.faults();
  check("two requests: the fault and in how many it came, nothing else", same(f, { kind: "crash", code: "c0000005", at: "menu+1a2b30", requests: 2 }), JSON.stringify(f));
  await v.send(report(V, [fault({ native: "none" }), fault({ at: "menu+1" })], { game: "1.0.3", layer: "cnf" }));
  const all = await v.faults();
  [f] = all;
  check("three: all numbers", all.length === 2 && f.requests === 3 && f.times === 8 && same(f.numbers.on, [["car", 2], ["foot", 1]]) && same(f.numbers.thread, [["menu", 2], ["other", 1]]) &&
    same(f.numbers.native, [["3fef770d40960d5a", 2], ["none", 1]]) && same(f.numbers.mods, [["arena", 1], ["pet", 3], ["taxi", 2]]) && same(f.numbers.played, [["30-120", 3]]) && same(f.numbers.foreign, [["1-3", 3]]), JSON.stringify(f));
  check("... game and layer, too, for each fault of the request", same(f.numbers.game, [["1.0.2.1", 2], ["1.0.3", 1]]) && same(f.numbers.layer, [["cnf", 1], ["vodka", 2]]) && same(JSON.parse(v.rows("faults").find((r) => r.at === "menu+1").numbers).layer, [["cnf", 1]]));
  check("... a step counts once in a trail", same(f.numbers.trail, [["enter-car", 2], ["garage", 3], ["mod-on:taxi", 2], ["row:1f3a90bc", 2]]));
  check("... and the samples, with what the format says and no more", f.samples.length === 3 && f.samples.every((s) => same(Object.keys(s).sort(), ["mods", "native", "stack", "state", "thread", "trail"])));
  check("... the rare one beside it still shows its count only", same(Object.keys(all[1]), ["kind", "code", "at", "requests"]) && SHOWN_FROM === 3);
  check("another version knows nothing of it", (await v.faults(W)).length === 0);
  const kept = JSON.stringify(["today", "versions", "faults", "samples"].map((t) => v.rows(t)));
  check("no sample says game or layer, and the chance number stands nowhere beside the numbers", !JSON.stringify(v.rows("samples")).match(/vodka|cnf|1\.0\.[23]/) && v.rows("once").length === 3 && !v.rows("once").some((r) => kept.includes(r.once)));
  check("the chance number stands beside an hour, not a time", v.rows("once").every((r) => same(Object.keys(r), ["once", "hour"]) && r.hour === Math.floor(v.time / HOUR)));
  for (const t of ["once", "versions", "faults", "samples"]) check(`${t}: no row numbers that say what came after what`, v.store.db.prepare("SELECT sql FROM sqlite_master WHERE name = ?").get(t).sql.endsWith("WITHOUT ROWID"));
}
{ // everything wrong once
  const w = world(), many = (n, make) => Array.from({ length: n }, (_, i) => make(i)), long = "a".repeat(41);
  const f = (change) => report(V, [fault(change)]), without = (o, name) => { const { [name]: _, ...rest } = o; return rest; };
  const wrong = [
    ["format", ...[0, 2, "1", null, true, [1]].map((format) => report(V, [fault()], { format }))],
    ["once", ...["", "9f2c51d07be3a84", "9f2c51d07be3a8461", "9F2C51D07BE3A846", "9f2c51d07be3a84g", 1, null].map((once) => report(V, [fault()], { once }))],
    ["menu", ...["", W, "1.0", null, 1].map((menu) => report(V, [fault()], { menu }))],
    ["game", ...["", ".", "1.", "1..2", "1.0a", "123456789012345678901", "Unknown", 1, null].map((game) => report(V, [fault()], { game }))],
    ["layer", ...["", "VODKA", "vodka ", "larp", 1, null].map((layer) => report(V, [fault()], { layer }))],
    ["faults", ...[[], {}, null, "x", [null], [[]], many(6, (i) => fault({ at: "menu+" + i })), [fault(), fault()]].map((faults) => report(V, faults))],
    ["kind", ...["", "Crash", "constructor", "__proto__", 1, null, ["crash"]].map((kind) => f({ kind }))],
    ["code of a crash", ...["", "c000005", "c00000055", "C0000005", "nil", 5].map((code) => f({ code }))],
    ["code of a script", ...["", "c0000005", "Nil", "error", null].map((code) => f({ kind: "script", code, at: "pet/main:1" }))],
    ["code of a guard", ...["", "Wheel", "1wheel", "a b", "a_b", "constructor", "my-name-is-ann", long, null].map((code) => f({ kind: "guard", code, at: "wheel" }))],
    ["code of a stall", ...["251", "", "2000", 250].map((code) => f({ kind: "stall", code }))],
    ["at of a crash", ...["", "menu", "menu+", "menu+123456789", "menu+XYZ", "menu+1A", "vinco+1", "other+1", "menu+1 ", "pet/main:1", "C:\\Users", null, 1].map((at) => f({ at }))],
    ["at of a stall", ...["wheel", "other+0"].map((at) => f({ kind: "stall", code: "250", at }))],
    ["at of a script", ...["pet", "pet/main", "pet/main:", "pet/main:0", "pet/main:-1", "pet/main:012", "pet/main:123456", "pet/main.lua:1", "Pet/main:1", "a/b/main:1", "../main:1", "somebody-elses/main:1", long + "/main:1", "menu+1"].map((at) => f({ kind: "script", code: "nil", at }))],
    ["at of a guard", ...["", "menu+1", "Wheel", long].map((at) => f({ kind: "guard", code: "weather", at }))],
    ["native", ...["", "None", "3fef770d40960d5", "3FEF770D40960D5A", 0, null].map((native) => f({ native }))],
    ["thread", ...["", "game", null].map((thread) => f({ thread }))],
    ["stack", ...[null, "menu+1", {}, ["menu"], ["menu+1", null], [["menu+1"]], many(13, () => "menu+1")].map((stack) => f({ stack }))],
    ["count", ...[0, -1, 1000, 1.5, "1", null, true, 1e300].map((count) => f({ count }))],
    ["played", ...["", "0", "120", 30, null].map((played) => f({ played }))],
    ["state", ...[null, [], "car", {}, without(fault().state, "fps"), { ...fault().state, extra: "ok" }].map((state) => ({ ...report(V), faults: [{ ...fault(), state }] }))],
    ...Object.keys(fault().state).map((s) => ["state." + s, ...["", "Unknown", "yes ", null, 0, ["ok"], {}].map((value) => f({ state: { [s]: value } }))]),
    ["mods", ...[null, "pet", {}, ["taxi", "pet"], ["pet", "pet"], ["Pet"], ["constructor"], ["somebody-elses"], ["pet mod"], [long], [1], ["__proto__"], many(65, () => "pet")].map((mods) => f({ mods }))],
    ["foreign", ...["", "2", "4", 0, null].map((foreign) => f({ foreign }))],
    ["trail", ...[null, {}, "garage", ["garage"], [["garage"]], [["garage", "5s", "5s"]], [["garage", "10s"]], [["garage", 5]], [["Garage", "5s"]], [["constructor", "5s"]], [["mod-on", "5s"]], [["mod-on:somebody-elses", "5s"]], [["garage:pet", "5s"]], [["page:my-page", "5s"]], [["studio:home", "5s"]], [["", "5s"]], [["mod-on:", "5s"]], [["mod-on:a:b", "5s"]], [["mod-on:Pet", "5s"]], [["mod-on:" + long, "5s"]], [["row", "5s"]], [["row:", "5s"]],
      [["row:1f3a90b", "5s"]], [["row:1f3a90bcd", "5s"]], [["row:my-boat", "5s"]], [["row:1F3A90BC", "5s"]], [["garage", "5s"], ["pause", "long"]], many(31, () => ["garage", "5s"])].map((trail) => f({ trail }))],
    ...Object.keys(report(V)).map((name) => ["without " + name, without(report(V), name)]), ...Object.keys(fault()).map((name) => ["a fault without " + name, report(V, [without(fault(), name)])]),
    ["one field more", report(V, [fault()], { name: "me" }), f({ note: "hello" }), report(V, [fault()], { "": 1 })],
    ["one wrong fault among five", report(V, [...many(4, (i) => fault({ at: "menu+" + i })), fault({ thread: "x" })])],
  ];
  let sent = 0;
  for (const [what, ...bodies] of wrong) for (const body of bodies) ++sent, check(`wrong: ${what}`, (await w.send(body)).status === 400, JSON.stringify(body).slice(0, 200));

  const good = JSON.stringify(report(V)), put = (a, b) => (check("the test changes the text: " + a, good.includes(a)), good.replace(a, b));
  const texts = {
    "nothing": "", "no JSON": "hello", "cut off": good.slice(0, -1), "two of them": good + good, "null": "null", "a list": `[${good}]`, "a number": "1", "a string": '"x"',
    "a field twice, the same": put('"format":1', '"format":1,"format":1'), "a field twice, a bad one hidden behind a good one": put('"format":1', '"layer":"<script>","format":1'),
    "a field twice in a fault": put('"kind":"crash"', '"kind":"boo","kind":"crash"'), "a field twice in the state": put('"on":"car"', '"on":"at home","on":"car"'), "a field twice, one with spaces before its colon": put('"format":1', '"format" \n:1,"format":1'),
    "__proto__": put('"format":1', '"__proto__":{"format":1}'), "__proto__ as one more": put('"format":1', '"format":1,"__proto__":{"x":1}'), "constructor as one more": put('"format":1', '"format":1,"constructor":{}'), "a field written with an escape": put('"format"', '"\\u0066ormat"'),
    "an escape in a value": put('"vodka"', '"vod\\u006ba"'), "a letter beyond ASCII": put('"vodka"', '"v\u00f8dka"'), "a letter beyond ASCII between": put('"format"', '\u00a0"format"'), "a mark at the beginning": "\ufeff" + good, "a zero": put('"vodka"', '"vodka\0"'),
    "a line end in a value": put('"vodka"', '"vodka\n"'), "count as 1.0": put('"count":1', '"count":1.0'), "count as 1e0": put('"count":1', '"count":1e0'), "count as a huge number": put('"count":1', '"count":1' + "0".repeat(400)), "count with a zero before it": put('"count":1', '"count":01'),
    "count as minus zero": put('"count":1', '"count":-0'), "NaN": put('"count":1', '"count":NaN'), "a comma at the end": put(']}', '],}'), "a note": put('"format"', '/**/"format"'), "single quotes": good.replaceAll('"', "'"),
    "a list in a list": put('["pet","taxi"]', '[["pet"],"taxi"]'), "brackets 16,000 deep": "[".repeat(16000) + "]".repeat(16000), "objects 5,000 deep": '{"a":'.repeat(5000) + "1" + "}".repeat(5000), "quotation marks only": '"'.repeat(32768), "colons": '"":'.repeat(10000),
  };
  for (const [what, text] of Object.entries(texts)) ++sent, check("attack: " + what, (await w.send(text)).status === 400);
  ++sent, check("attack: bytes that are no UTF-8", (await w.send(new Uint8Array([...bytesOf(good.slice(0, -1)), 0xff, 0x7d]))).status === 400);
  ++sent, check("attack: packed", (await w.send(new Uint8Array([0x1f, 0x8b, 8, 0, 0, 0, 0, 0]))).status === 400);
  for (const type of ["", "text/plain", "application/gzip", "application/json; charset=utf-8"]) check("another type: " + type, (await w.send(good, { headers: { "Content-Type": type } })).status === 400);
  for (const version of ["", "1.0", "../x", "__proto__"]) check("no version in the header: " + version, (await w.send(good, { version })).status === 400);
  check("the header and the report name different versions", (await w.send(good, { version: W })).status === 400);
  check(`nothing of all that (${sent}) was kept, not even its number`, empty(w));
  check("... and the answer says nothing about it", same((await w.send(put('"vodka"', '"<script>"'))).value, { ok: false, why: "not the format" }));

  const fits = good + " ".repeat(LIMITS.body - good.length), big = largest(V);
  check("exactly 32 KB", (await w.send(fits)).status === 201);
  check("one byte more", (await w.send(fits + " ")).status === 400);
  const pieces = (n) => new ReadableStream({ start(c) { for (let i = 0; i < n; ++i) c.enqueue(new Uint8Array(500).fill(32)); c.close(); } });
  const endless = await w.server.fetch(new Request("https://reports.test/v1/faults", { method: "POST", body: pieces(200), duplex: "half", headers: { "Content-Type": "application/json", "X-Vinco-Version": V } }), w.env);
  check("too long without saying so", endless.status === 400);
  check("the largest report that the format allows fits into the 32 KB", big.length === LIMITS.body && (await w.send(big)).status === 201, big.length);
  check("the numbers in the text of the format are these", LIMITS.body === 32768 && reportOf(bytesOf(good)) !== null);
}
{ // the lists are the menu's
  const menu = (name) => new URL("../../menu/" + name, import.meta.url), text = (name) => readFileSync(menu(name), "utf8").replace(/\/\/.*$/gm, "");
  if (!existsSync(menu("fault_steps.h"))) console.log("left out: comparing words.mjs with menu/fault_steps.h (it is not there)");
  else {
    const steps = text("fault_steps.h"), listOf = (t, name) => [...(t.match(new RegExp(name + "\\[\\] = \\{([^}]*)\\}"))?.[1] ?? "").matchAll(/"([^"]*)"/g)].map((m) => m[1]);
    const missing = (what, ours, theirs) => check(`words.mjs has all ${what} of the menu`, theirs.length > 0 && theirs.every((w) => ours.includes(w)), theirs.filter((w) => !ours.includes(w)).join(" ") || "none found in the menu");
    missing("guards", words.GUARDS, listOf(steps, "kGuards")), missing("studios", words.STUDIOS, listOf(steps, "kStudios")), missing("pages", words.PAGES, listOf(steps, "kPages")), missing("mods", words.MODS, listOf(text("mod_grants.h"), "kOwnMods"));
    const named = { nothing: words.STEPS, mod: words.MODS, page: words.PAGES, studio: words.STUDIOS }, all = [...steps.matchAll(/\{"([a-z-]+)", Behind::(\w+),/g)];
    check("words.mjs has all steps of the menu, each with the same behind it", all.length > 30 && all.every(([, step, behind]) => (behind === "nothing" ? words.STEPS.includes(step) : behind === "row" ? step === "row" : words.STEPS_WITH[step] === named[behind])), all.filter(([, s]) => !words.STEPS.includes(s) && !(s in words.STEPS_WITH)).map((m) => m[1]).join(" "));
  }
}
{ // the same request again, and many at once
  const w = world(), one = report(V), again = JSON.stringify(one);
  const rush = await Promise.all(Array.from({ length: 30 }, () => w.send(again)));
  check("the same one 30 times at once: taken once, confirmed 29 times", same(counts(rush), { 200: 29, 201: 1 }) && w.taken() === 1 && w.rows("faults")[0].requests === 1 && same(rush.find((r) => r.status === 200).value, { ok: true }));
  check("... also for another version: the number is known", (await w.send({ ...one, menu: W }, { version: W })).status === 200 && (await w.faults(W)).length === 0);
  w.time += 46 * HOUR;
  await w.server.cleanUp(w.env);
  check("46 hours later it is still known", (await w.send(again)).status === 200);
  w.time += 2 * HOUR;
  check("48 hours later it is not, and counts anew", (await w.send(again)).status === 201 && w.rows("once").length === 1);
  w.time += 48 * HOUR;
  await w.server.cleanUp(w.env);
  check("... the clean-up takes it away, and nothing else", w.rows("once").length === 0 && w.rows("faults")[0].requests === 2);

  const v = world();
  await Promise.all(Array.from({ length: 200 }, (_, i) => v.send(report(V, [fault({ count: 2, state: { on: i % 4 ? "car" : "foot" } }), fault({ at: "menu+" + (i % 10) })]))));
  const [f, ...rest] = await v.faults();
  check("200 at once: every one is in the numbers", f.requests === 200 && f.times === 400 && same(f.numbers.on, [["car", 150], ["foot", 50]]) && rest.length === 10 && rest.every((r) => r.requests === 20) && v.taken() === 200);
  check("20 samples of a fault and no more", f.samples.length === 20 && MOST.samples === 20 && v.rows("samples").length === 20 * 11);
}
{ // wholly or not at all
  const w = world();
  await w.send(report(V));
  const real = w.store.one.sql, before = JSON.stringify(["today", "once", "versions", "faults", "samples"].map((t) => w.rows(t)));
  for (const at of ["INSERT INTO samples", "INSERT INTO faults", "INSERT INTO versions", "INSERT INTO once", "INSERT INTO today"]) {
    let left = at === "INSERT INTO faults" || at === "INSERT INTO samples" ? 2 : 1;  // for a fault: not at the first one, when some of it is written already
    w.store.one.sql = { exec: (text, ...values) => { if (text.startsWith(at) && --left === 0) throw new Error("database or disk is full: SQLITE_FULL"); return real.exec(text, ...values); }, databaseSize: 1 };
    const one = report(V, [fault(), fault({ at: "menu+1" }), fault({ at: "menu+2" })]), a = await w.send(one);
    w.store.one.sql = real;
    check(`"${at}" fails in the middle: not now, no word of why, and nothing of it is there`, a.status === 503 && same(a.value, { ok: false, why: "not now, try again later" }) && JSON.stringify(["today", "once", "versions", "faults", "samples"].map((t) => w.rows(t))) === before);
  }
}
{ // 2,000 faults of a version, and the room it may take
  const w = world(), five = (n) => report(V, Array.from({ length: 5 }, (_, i) => fault({ at: "menu+" + (n * 5 + i).toString(16), stack: [], trail: [], mods: [] })));
  for (let n = 0; n < 400; ++n) await w.send(five(n));
  check("2,000 different faults are kept", w.rows("faults").length === 2000 && MOST.faults === 2000 && (await w.read()).value.rest === 0);
  await w.send(report(V, [fault({ at: "menu+0" }), fault({ at: "hook+1" }), fault({ at: "hook+2" })]));
  const { value } = await w.read();
  check("... then the known ones go on, and the rest is one number", w.rows("faults").length === 2000 && value.rest === 2 && value.faults[0].at === "menu+0" && value.faults[0].requests === 2);
  check("... another version is not touched by it", (await w.send(report(W), { version: W })).status === 201 && (await w.faults(W)).length === 1);

  const v = world(), wild = (i) => report(V, [fault({ native: chance(), trail: Array.from({ length: 30 }, (_, k) => ["row:" + (i * 30 + k).toString(16).padStart(8, "0"), "long"]) })], { game: "1.0." + i });
  for (let i = 0; i < 60; ++i) await v.send(wild(i));
  await v.send(report(V, [fault({ trail: [["row:00000000", "5s"]] })], { game: "1.0.0" }));
  const [f] = await v.faults();
  check("made-up numbers cannot blow a fault up: the first ones are counted, the rest as one number", f.requests === 61 && f.numbers.game.length === MOST.values.game && f.numbers.native.length === MOST.values.native && f.numbers.trail.length === MOST.values.trail && same(f.numbers.more, { game: 50, native: 11, trail: 50 }), JSON.stringify(f.numbers.more));
  check("... those that are known go on", same(f.numbers.game[0], ["1.0.0", 2]) && f.numbers.trail[0][0] === "row:00000000" && f.numbers.trail[0][1] === 2);
  v.store.db.exec(`UPDATE versions SET bytes = ${MOST.bytes}`);
  await v.send(report(V, [fault({ at: "menu+5" })]));
  check("a version that has used up its room counts on, without samples", v.rows("faults").length === 2 && v.rows("samples").length === 20);
}
{ // 500 a day
  const w = world();
  w.time = Math.floor(w.time / DAY) * DAY + DAY - 10, w.env.VERSIONS = JSON.stringify({ [V]: { opened: iso(w.time - 60) }, [W]: { opened: iso(w.time - 60) } });
  const some = (n, version = V) => Promise.all(Array.from({ length: n }, () => w.send(report(version), { version }))), one = report(V);
  check("490 are taken", counts([await w.send(one), ...(await some(489))])[201] === 490);
  await w.send(one), await w.send("rubbish"), await w.send(report("0.9.0"), { version: "0.9.0" });
  const rush = await some(40, W), midnight = Math.floor(w.time / DAY) * DAY + DAY;
  check("40 at once around the limit, of another version: exactly ten; the same again and rubbish took no place", same(counts(rush), { 201: 10, 507: 30 }) && w.taken() === DAILY && DAILY === 500 && w.rows("once").length === 500);
  const no = await w.send(report(V));
  check("number 501: its own answer, with the next 00:00 UTC", no.status === 507 && no.value.why === "full_today" && no.value.open === false && no.value.version === V && no.value.again_at === midnight && no.value.now === w.time);
  const asked = await w.open();
  check("the question says it, too", asked.status === 200 && asked.value.open === false && asked.value.why === "full_today" && asked.value.again_at === midnight);
  check("one that was taken is still confirmed", (await w.send(one)).status === 200);
  w.time = midnight - 1;
  check("a second before midnight", (await w.send(report(V))).status === 507 && (await w.open()).value.open === false);
  w.time = midnight;
  check("a new day in UTC, for the question at once", (await w.open()).value.open === true && (await w.send(report(V))).status === 201);
  check("... has 500 of its own", same(counts(await some(510)), { 201: 499, 507: 11 }));
  w.time = midnight - 5;
  check("a clock that goes back begins no new day", (await w.send(report(V))).status === 507);

  const s = world(), real = s.store.one.sql;
  s.store.one.sql = { exec: (...a) => real.exec(...a), databaseSize: STORED };
  const full = await s.send(report(V));
  check("the storage is full: said before anything is written, with the time to ask again", full.status === 507 && full.value.why === "full" && full.value.again_at % DAY === 0 && full.value.again_at > s.time && (await s.open()).value.why === "full" && empty(s) && STORED < 1e9);
}
{ // the counter of the version before: the object is there already, with one table
  const db = new DatabaseSync(":memory:"), day = world().time;
  db.exec("CREATE TABLE today (id INTEGER PRIMARY KEY CHECK (id = 1), day INTEGER NOT NULL, n INTEGER NOT NULL)");
  db.prepare("INSERT INTO today VALUES (1, ?, 498)").run(Math.floor(day / DAY));
  const w = world({ db });
  check("an old database: its count of the day goes on", same(counts([await w.send(report(V)), await w.send(report(V)), await w.send(report(V))]), { 201: 2, 507: 1 }) && w.taken() === 500);
  const again = world({ db });
  check("... and the tables are there when the object starts again", again.rows("faults")[0].requests === 2 && (await again.open()).value.why === "full_today");
  const old = (value) => ({ idFromName: () => 0, get: () => ({ fetch: async () => new Response(value) }) }), v = world();
  v.env.COUNTER = old('{"taken":true,"room":true,"day":1}');
  check("while a deploy is under way: the new program and the old object, nothing is taken", (await v.send(report(V))).status === 503 && (await v.open()).status === 503);
  check("... and the old program and the new object", (await w.store.get().fetch("https://counter/take", { method: "POST" })).status === 404);
}
{ // 180 days
  const w = world(), start = w.time;
  await w.send(report(V)), await w.send(report(V)), await w.send(report(V));
  w.time = start + 5 * DAY, w.env.VERSIONS = JSON.stringify({ [W]: { opened: iso(w.time) } });
  await w.send(report(W), { version: W });
  w.time = start + KEEP - 1;
  await w.server.cleanUp(w.env);
  check("a version that is long closed can be read until its 180 days are over", KEEP === 180 * DAY && (await w.faults()).length === 1 && (await w.read()).value.opened === start);
  w.time = start + KEEP;
  check("180 days after its opening nothing is shown any more, even before the clean-up", (await w.faults()).length === 0 && (await w.read()).value.opened === null);
  await w.server.cleanUp(w.env);
  check("... then everything of it is gone, and the other version stays", ["versions", "faults", "samples"].every((t) => w.rows(t).length === 1 && w.rows(t)[0].version === W));
  w.time += 5 * DAY;
  await w.server.cleanUp(w.env);
  check("... until its own time", ["versions", "faults", "samples", "once"].every((t) => w.rows(t).length === 0));
  const v = world();
  await v.send(report(V)), v.time += KEEP, v.env.VERSIONS = JSON.stringify({ [V]: { opened: iso(v.time) } });
  await v.send(report(V));
  check("a version opened anew after that time begins at nothing", (await v.faults())[0].requests === 1 && v.rows("samples").length === 1 && v.rows("versions")[0].opened === v.time);
}
{ // reading
  const w = world(), way = "/v1/faults?version=" + V, yes = { Authorization: "Bearer " + SECRET };
  await w.send(report(V));
  const got = await w.read();
  check("with the secret, as data that no browser shows as a page", got.status === 200 && got.headers.get("Content-Type").startsWith("application/json") && got.headers.get("X-Content-Type-Options") === "nosniff" && got.headers.get("Content-Security-Policy").includes("sandbox") && got.headers.get("Cache-Control") === "no-store");
  for (const headers of [{}, { Authorization: "Bearer" }, { Authorization: "Bearer wrong" }, { Authorization: SECRET }]) check("no secret, no reading", (await w.ask("GET", way, { headers })).status === 401 && (await w.ask("GET", "/v1/faults", { headers })).status === 401);
  for (const secret of [undefined, "", "short"]) {
    w.env.READ_SECRET = secret;
    check("no proper secret in the environment: nobody reads", (await w.ask("GET", way, { headers: { Authorization: "Bearer " + secret } })).status === 401);
  }
  w.env.READ_SECRET = SECRET;
  for (const bad of ["", "?version=", "?version=x", "?version=1.0.0'--", `?version=${V}&version=${W}`, `?version=${V}&x=1`]) check("no version named: " + bad, (await w.ask("GET", "/v1/faults" + bad, { headers: yes })).status === 400);
  check("a version nobody knows", same((await w.read("3.0.0")).value, { ok: true, version: "3.0.0", opened: null, rest: 0, faults: [] }));
  w.env.SWITCH = "off";
  check("reading works when everything is stopped", (await w.faults()).length === 1);
  check("the ways that are gone", (await w.ask("GET", "/v1/reports", { headers: yes })).status === 404 && (await w.ask("POST", "/v1/reports", { body: "x" })).status === 404 && (await w.ask("DELETE", "/v1/reports/" + "0".repeat(32))).status === 404);
  check("other ways and other words", (await w.ask("GET", "/")).status === 404 && (await w.ask("GET", "/v1/faults/x")).status === 404 && (await w.ask("PUT", "/v1/faults", { body: "x" })).status === 405 && (await w.ask("DELETE", "/v1/faults")).status === 405);
}
{ // limits of an hour
  const w = world({ limits: { perSender: 3, perHour: 8 } }), from = async (ip) => (await w.send(report(V), { ip })).status;
  check("one sender: three requests an hour", (await from("198.51.100.1")) === 201 && (await from("198.51.100.1")) === 201 && (await from("198.51.100.1")) === 201 && (await from("198.51.100.1")) === 429);
  check("who is over the own limit takes nothing from the others", (await from("198.51.100.2")) === 201);
  for (const n of [3, 4, 5, 6]) await from("198.51.100." + n);
  check("all together: eight an hour", (await from("198.51.100.7")) === 429);
  w.time += HOUR;
  check("an hour later it goes on", (await from("198.51.100.1")) === 201);

  const v = world({ limits: {} }), line = async (ip, n) => { const all = []; for (let i = 0; i < n; ++i) all.push((await v.send(report(V), { ip })).status); return all.join(" "); }, times = (s, n) => Array(n).fill(s).join(" ");
  check("one address: ten reports an hour, the other five come later", LIMITS.reportsPerSender === 10 && (await line("198.51.100.1", 15)) === times(201, 10) + " " + times(429, 5));
  const late = await v.send(report(V), { ip: "198.51.100.1" });
  check("... the refusal is a plain not now, not one of a version or a day", late.status === 429 && late.value.ok === false && !late.value.version && !late.value.again_at && v.taken() === 10);
  check("... asking still works there", (await v.open(V, { ip: "198.51.100.1" })).value.open === true);
  check("one IPv6 connection is one sender, however the address is written", (await line("2001:db8:0:7::1", 5)) === times(201, 5) && (await line("2001:0db8:0:7:a:b:c:d", 6)) === times(201, 5) + " 429" && (await line("2001:db8:0:8::1", 1)) === "201" && (await line("2001:db8::7:0:0:1", 1)) === "201");
  const h = world({ limits: { reportsPerHour: 2 } });
  for (const n of [1, 2]) await h.send(report(V), { ip: "198.51.100." + n });
  check("reports in an hour, all together; asking still works", (await h.send(report(V))).status === 429 && (await h.open()).status === 200);
}
{ // the 7 days and the operator's switches
  const at = Date.parse("2027-03-26T18:00:00Z") / 1000;  // the clocks change to summer time in these seven days: it does not matter
  const env = (versions, SWITCH = "on") => ({ SWITCH, VERSIONS: typeof versions === "string" ? versions : JSON.stringify(versions) });
  const good = env({ [V]: { opened: "2027-03-26T18:00:00Z" }, "1.1.0": { opened: "2027-03-26T18:00:00Z", closed: true } });
  check("7 days, fixed in the code", OPEN_FOR === 604800);
  check("a second before the opening, at it, a second before the end, at the end, long after", stateOf(good, V, at - 1) === "closed" && stateOf(good, V, at) === "open" &&
    stateOf(good, V, at + OPEN_FOR - 1) === "open" && stateOf(good, V, at + OPEN_FOR) === "over" && stateOf(good, V, at + 1e8) === "over");
  check("closed early by the operator: over", stateOf(good, "1.1.0", at + 5) === "over");
  check("unknown versions are closed", ["1.0.0", "0.9.0", "", "__proto__", "constructor", "1.0.0-Preview-Alpha"].every((v) => stateOf(good, v, at + 5) === "closed"));
  for (const s of [undefined, "", "off", "ON", "true", true, "on "]) check("the master switch is not exactly on", stateOf({ ...good, SWITCH: s }, V, at + 5) === "closed");
  const broken = [undefined, "", "{", "null", "[]", "7", '"x"', { [V]: null }, { [V]: "2027-03-26T18:00:00Z" }, { [V]: {} }, { [V]: { opened: 1 } }, { [V]: { opened: "2027-03-26" } }, { [V]: { opened: "2027-02-30T18:00:00Z" } },
    { [V]: { opened: "2027-03-26T18:00:00+01:00" } }, { [V]: { opened: "2027-03-26T18:00:00Z", closed: "yes" } }, { [V]: { opened: "2027-03-26T18:00:00Z", days: 30 } }, { [V]: { opened: "2027-03-26T18:00:00Z" }, x: { opened: "2027-03-26T18:00:00Z" } }];
  for (const b of broken) check("broken or missing settings close everything: " + JSON.stringify(b), stateOf({ SWITCH: "on", VERSIONS: b === undefined ? b : env(b).VERSIONS }, V, at + 5) === "closed");

  const w = world(), yes = await w.open();
  check("asked by a version: yes, with the server's time", yes.status === 200 && yes.value.ok && yes.value.open === true && yes.value.version === V && yes.value.now === w.time);
  check("asked by an unknown one, or without one", (await w.open("0.9.0")).value.open === false && (await w.open("0.9.0")).value.why === "closed" && (await w.open("")).status === 400 && (await w.open("x")).status === 400);
  const unknown = await w.send(report("0.9.0"), { version: "0.9.0" });
  check("a report of a version that is not in the list: refused, and that opens nothing", unknown.status === 403 && unknown.value.why === "closed" && (await w.open("0.9.0")).value.open === false && empty(w));
  w.time += OPEN_FOR - 1;
  check("a second before the end: taken", (await w.send(report(V))).status === 201);
  let more = false;
  const slow = new ReadableStream({ pull(c) { if (more) return c.close(); c.enqueue(bytesOf(JSON.stringify(report(V)))), more = true, w.time += 1; } }, { highWaterMark: 0 });
  const late = await w.server.fetch(new Request("https://reports.test/v1/faults", { method: "POST", body: slow, duplex: "half", headers: { "Content-Type": "application/json", "X-Vinco-Version": V } }), w.env);
  check("a report that is under way when the time ends: refused as over, not counted", late.status === 403 && more && (await late.json()).why === "over" && w.taken() === 1);
  const over = await w.send(report(V));
  check("after it: over", over.status === 403 && over.value.why === "over" && over.value.version === V && (await w.open()).value.why === "over");
  for (const [method, way] of [["PUT", "/v1/open/" + V], ["POST", "/v1/open/" + V], ["DELETE", "/v1/open/" + V], ["POST", "/v1/versions"], ["PUT", "/v1/faults"]])
    await w.ask(method, way, { body: method === "DELETE" ? undefined : '{"opened":"2099-01-01T00:00:00Z"}', headers: { Authorization: "Bearer " + SECRET } });
  check("no request opens it again, not even with the secret", (await w.open()).value.why === "over");
  const s = world();
  s.env.SWITCH = "off";
  check("everything stopped: no version is open, nothing is taken", (await s.open()).value.why === "closed" && (await s.send(report(V))).status === 403 && empty(s));
}
{ // the counter away or broken
  const says = (value, status = 200) => ({ idFromName: () => 0, get: () => ({ fetch: async () => new Response(value, { status }) }) });
  for (const broken of [undefined, {}, says("{}"), says("x"), says("null"), says('{"said":"tidy"}'), says('{"said":["taken"]}'), says('{"said":"room"}', 500), { idFromName: () => 0, get: () => ({ fetch: async () => { throw new Error("away"); } }) }]) {
    const v = world();
    v.env.COUNTER = broken;
    const a = await v.send(report(V)), q = await v.open(), r = await v.read();
    check("the counter is missing or broken: nothing is taken, nothing is shown", a.status === 503 && q.status === 503 && r.status === 503 && q.value.ok === false);
  }
}
{ // no address anywhere
  const lines = [], real = { ...console };
  for (const k of ["log", "info", "warn", "error", "debug"]) console[k] = (...a) => lines.push(a.join(" "));
  const w = world(), ip = "203.0.113.99";
  await w.send(report(V), { ip }), await w.send("hello", { ip });
  const all = JSON.stringify(["today", "once", "versions", "faults", "samples"].map((t) => w.rows(t)));
  w.env.COUNTER = null;
  const fault = await w.send(report(V), { ip });
  Object.assign(console, real);
  check("the address is in no table", !all.includes(ip));
  check("nothing is logged, not in a fault either, and the answer says nothing about it", lines.length === 0 && fault.status === 503 && fault.value.why === "not now, try again later");
}
{ // a crowd from outside: what it can use up, and what it cannot
  const w = world({ limits: { perHour: 8 } });
  for (let i = 0; i < 8; ++i) await w.open(V, { ip: "198.51.100." + i });
  const before = w.server.known();
  let refused = 0;
  for (let i = 0; i < 300; ++i) refused += (await w.open(V, { ip: "203.0.113." + i })).status === 429;
  check("the hour is used up: strangers are refused, and no note of them is kept", before === 8 && refused === 300 && w.server.known() === 8);
  check("... who was here before is still known, and still over the limit of all", (await w.open(V, { ip: "198.51.100.1" })).status === 429 && w.server.known() === 8);
  w.time += HOUR;
  check("... the next hour begins with nobody", (await w.open(V, { ip: "203.0.113.1" })).status === 200 && w.server.known() === 1);

  const v = world(), real = v.env.COUNTER, asked = { look: 0, add: 0 };
  v.env.COUNTER = { idFromName: real.idFromName, get: (id) => ({ fetch: (url, init) => (++asked[new URL(url).pathname.slice(1)], real.get(id).fetch(url, init)) }) };
  let open = 0;
  for (let i = 0; i < 200; ++i) open += (await v.open()).value.open === true;
  check("200 questions in a moment cost the counter one request, not 200", open === 200 && asked.look === 1 && LIMITS.roomFor >= 10 && LIMITS.roomFor <= 60);
  v.time += LIMITS.roomFor;
  check("... after that time it is asked again", (await v.open()).value.open === true && asked.look === 2);
  check("... a report never goes by that word: the counter is asked for each", (await v.send(report(V))).status === 201 && (await v.send(report(V))).status === 201 && asked.add === 2);
  v.time = Math.floor(v.time / DAY) * DAY + DAY + 5;
  check("... a day that begins is asked about", (await v.open()).value.open === true);
  const all = await Promise.all(Array.from({ length: DAILY + 1 }, () => v.send(report(V))));
  check("... and when a report finds the day full, the next question says so at once", counts(all)[201] === DAILY && (await v.open()).value.why === "full_today");
  const looks = asked.look;
  for (let i = 0; i < 200; ++i) await v.open();
  check("... a crowd on a full day costs the counter nothing more", asked.look === looks);
}
{ // what the provider calls
  const now = () => Math.floor(Date.now() / 1000), env = { COUNTER: memoryCounter({ now }) };
  env.COUNTER.db.prepare("INSERT INTO once VALUES ('0', ?)").run(Math.floor(now() / HOUR) - 48);
  let waits;
  worker.scheduled({}, env, { waitUntil: (p) => (waits = p) });
  await waits;
  check("the Worker's hourly call cleans up", env.COUNTER.db.prepare("SELECT count(*) AS n FROM once").get().n === 0);
  check("the Worker answers", (await worker.fetch(new Request("https://reports.test/"), env)).status === 404);
}
if (process.argv.includes("--measure")) {
  const ms = async (n, what) => { const from = process.cpuUsage(); for (let i = 0; i < n; ++i) await what(i); const { user, system } = process.cpuUsage(from); return ((user + system) / 1000 / n).toFixed(2) + " ms"; };
  const bodies = Array.from({ length: 200 }, (_, i) => bytesOf(largest(V, i % 40))), w = world();
  for (let i = 0; i < 100; ++i) reportOf(bodies[i % 200]);
  console.log(`measured: a report of ${bodies[0].length} bytes, checked: ${await ms(200, (i) => reportOf(bodies[i]))} of processor time (the Worker's share: 10 ms are allowed)`);
  console.log(`measured: checked and added up, one after the other: ${await ms(200, (i) => w.send(bodies[i]))}`);
  console.log(`measured: brackets 16,000 deep refused: ${await ms(200, () => reportOf(bytesOf("[".repeat(32768))))}, 32 KB of quotation marks: ${await ms(200, () => reportOf(bytesOf('"'.repeat(32768))))}`);
}
console.log(`${failed ? "FAIL" : "PASS"}: ${passed} passed, ${failed} failed`);
process.exit(failed ? 1 : 0);
