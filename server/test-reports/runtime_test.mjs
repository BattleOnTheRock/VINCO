// The server in the provider's own runtime, on this PC only: the real worker.mjs, run by "wrangler dev --local" with its storage in a temporary folder.
// Not part of the normal tests, because it needs wrangler, which this project does not bring along.
//
//   node server/test-reports/runtime_test.mjs <folder in which wrangler is installed> [<reportsruntest.exe>]
//
// With the second one the menu's own sending runs against it, too. It never logs in and puts nothing online: --local, and a settings folder of its own, so
// that a login on this PC is not even seen. What wrangler asks the internet for by itself (new versions, usage counts, a sample of location data) is
// switched off.
import { spawn, spawnSync } from "node:child_process";
import { mkdtempSync, readdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { createServer } from "node:net";
import { tmpdir } from "node:os";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

import { fault, largest, report } from "./sample_report.mjs";

const [tools, menu] = process.argv.slice(2);
if (!tools) throw new Error("say in which folder wrangler is installed");
const here = dirname(fileURLToPath(import.meta.url)), work = mkdtempSync(join(tmpdir(), "vinco-worker-"));
const port = await new Promise((done) => { const s = createServer().listen(0, "127.0.0.1", () => { const p = s.address().port; s.close(() => done(p)); }); });
const now = () => Math.floor(Date.now() / 1000), stamp = (t) => new Date(t * 1000).toISOString().replace(/\.\d+Z$/, "Z");
const OPEN = 7 * 86400, ID = "1.0.0-preview-alpha", BIG = "1.0.1", secret = "made up for this test only 0123456789", opened = stamp(now() - 60), ends = now() + 150;
const slashes = (s) => s.replaceAll("\\", "/"), windows = process.platform === "win32", quoted = (s) => (windows ? `"${s.replace(/"/g, '\\"')}"` : s);
// The class as it was before the fault reports: one table, and the ways take, give and look. The test begins with it, as the live server does.
writeFileSync(join(work, "before.mjs"), `export class DailyCounter {
  constructor(ctx) {
    this.sql = ctx.storage.sql;
    this.sql.exec("CREATE TABLE IF NOT EXISTS today (id INTEGER PRIMARY KEY CHECK (id = 1), day INTEGER NOT NULL, n INTEGER NOT NULL)");
  }
  async fetch() {
    this.sql.exec("INSERT INTO today (id, day, n) VALUES (1, ?, 1) ON CONFLICT (id) DO UPDATE SET n = n + 1", Math.floor(Date.now() / 86400000));
    return new Response(JSON.stringify({ taken: true, room: true, day: Math.floor(Date.now() / 86400000) }));
  }
}
export default { fetch: (request, env) => (new URL(request.url).pathname === "/nothing" ? new Response("", { status: 404 }) : env.COUNTER.get(env.COUNTER.idFromName("all")).fetch("https://counter/take", { method: "POST" })) };
`);
// The real worker. Only for this test a header can say who sends and take the counter away, one way reaches the tables, and the rows that were written are
// added up as the provider counts them. The number of reports in an hour is raised, so that the day's 500 can be reached, and each question reaches the counter.
writeFileSync(join(work, "after.mjs"), `import worker, { DailyCounter as Real } from "${slashes(join(here, "worker.mjs"))}";
import { LIMITS } from "${slashes(join(here, "reports.mjs"))}";
LIMITS.reportsPerHour = 1e6;
LIMITS.roomFor = 0;
export class DailyCounter extends Real {
  constructor(ctx, env) {
    super(ctx, env);
    const real = this.sql, used = (this.used = { written: 0, read: 0 });
    this.sql = {
      exec(...a) {
        const cursor = real.exec(...a), rows = cursor.toArray();
        used.written += cursor.rowsWritten, used.read += cursor.rowsRead;
        return { toArray: () => rows };
      },
      get databaseSize() { return real.databaseSize; },
    };
  }
  async fetch(request) {
    if (new URL(request.url).pathname !== "/test") return super.fetch(request);
    const used = { ...this.used }, rows = this.sql.exec(await request.text()).toArray(), bytes = this.sql.databaseSize;
    this.used.written = this.used.read = 0;
    return new Response(JSON.stringify({ used, rows, bytes }));
  }
}
export default {
  async fetch(request, env) {
    const from = request.headers.get("X-Test-From");
    if (new URL(request.url).pathname === "/test") return env.COUNTER.get(env.COUNTER.idFromName("all")).fetch("https://counter/test", { method: "POST", body: await request.text() });
    if (from) request = new Request(request), request.headers.set("CF-Connecting-IP", from);
    return worker.fetch(request, request.headers.has("X-Test-No-Counter") ? { ...env, COUNTER: undefined } : env);
  },
  scheduled: (...all) => worker.scheduled(...all),
};
`);
const example = JSON.parse(readFileSync(join(here, "wrangler.example.jsonc"), "utf8").replace(/^\s*\/\/.*$/gm, "").replace(/([,}\]])\s*\/\/.*$/gm, "$1"));
const settings = (name) => {
  const file = join(work, name + ".jsonc");
  writeFileSync(file, JSON.stringify({ ...example, main: slashes(join(work, name + ".mjs")), vars: { SWITCH: "on", VERSIONS: JSON.stringify({ [ID]: { opened }, [BIG]: { opened }, "0.9.0": { opened: stamp(now() - OPEN) }, "0.9.1": { opened: stamp(ends - OPEN) }, "0.9.2": { opened, closed: true } }) } }));
  return file;
};
writeFileSync(join(work, ".dev.vars"), `READ_SECRET="${secret}"\n`);
const env = { ...process.env, WRANGLER_SEND_METRICS: "false", WRANGLER_HIDE_BANNER: "true", CLOUDFLARE_CF_FETCH_ENABLED: "false", XDG_CONFIG_HOME: work, WRANGLER_LOG_PATH: join(work, "logs"), CI: "1" };
for (const name of Object.keys(env)) if (/^(CLOUDFLARE_(API|ACCOUNT|EMAIL)|CF_)/i.test(name)) delete env[name];

let good = 0, bad = 0;
const check = (what, ok, note = "") => (ok ? ++good : (++bad, console.log("FAIL", what, note)));
const at = `http://127.0.0.1:${port}`, wait = (ms) => new Promise((r) => setTimeout(r, ms));
let person = 0;  // each request of this test comes from another made-up sender, or it would run into the limit for one
const sender = () => ({ "X-Test-From": `198.51.${100 + (++person >> 8)}.${person & 255}` });
const send = async (body, version = ID, headers = {}) => {
  const r = await fetch(at + "/v1/faults", { method: "POST", body: typeof body === "string" ? body : JSON.stringify(body), headers: { ...sender(), "Content-Type": "application/json", "X-Vinco-Version": version, ...headers } });
  return { status: r.status, ...(await r.json()) };
};
const get = async (way, key, more = {}) => { const r = await fetch(at + way, { headers: { ...sender(), ...more, ...(key ? { Authorization: "Bearer " + key } : {}) } }); return { status: r.status, headers: r.headers, text: await r.text() }; };
const open = async (version, more) => JSON.parse((await get("/v1/open/" + version, "", more)).text);
const read = async (version = ID) => JSON.parse((await get("/v1/faults?version=" + version, secret)).text);
const sql = async (text) => (await fetch(at + "/test", { method: "POST", body: text })).json(), number = async (text) => Object.values((await sql(text)).rows[0])[0];
const python = (script, ...args) => { const r = spawnSync("python", ["-I", "-B", join(here, script), ...args], { encoding: "utf8", env: { ...process.env, READ_SECRET: secret, PYTHONIOENCODING: "utf-8" } }); return { code: r.status, out: r.stdout + r.stderr }; };

let child, said = "";
const stop = async () => {
  if (windows && child) spawnSync("taskkill", ["/pid", String(child.pid), "/T", "/F"]);  // the one started here and what it started
  else child?.kill();
  await wait(1500);
};
const start = async (name) => {
  child = spawn("npx", ["--no-install", "wrangler", "dev", "--local", "--ip", "127.0.0.1", "--port", String(port), "--persist-to", quoted(join(work, "state")), "--config", quoted(settings(name)), "--test-scheduled"], { cwd: tools, env, shell: windows });
  child.stdout.on("data", (d) => (said += d)), child.stderr.on("data", (d) => (said += d));
  for (let i = 0; ; ++i) {
    if (i > 120 || child.exitCode !== null) throw new Error("wrangler dev did not start: " + said);
    if (await fetch(at + "/nothing").then((r) => r.status === 404, () => false)) return;
    await wait(500);
  }
};
try {
  await start("before");
  for (let i = 0; i < 3; ++i) await fetch(at + "/v1/reports", { method: "POST" });
  await stop();
  await start("after");
  let count = 3;
  check("the storage of the version before is there, with its count of the day", (await number("SELECT n FROM today")) === count);
  const soon = await open("0.9.1");
  check("open, over, closed early, unknown", (await open(ID)).open === true && (await open("0.9.0")).why === "over" && (await open("0.9.2")).why === "over" && (await open("9.9.9")).why === "closed");

  const one = JSON.stringify(report(ID)), rush = await Promise.all(Array.from({ length: 20 }, () => send(one)));
  check("the same request 20 times at once: taken once", rush.filter((r) => r.status === 201).length === 1 && rush.filter((r) => r.status === 200).length === 19, JSON.stringify(rush.map((r) => r.status)));
  await send(report(ID, [fault({ state: { on: "foot" } })])), count += 2;
  const early = (await get("/v1/faults?version=" + ID, secret)).text;
  check("two requests: count only", JSON.parse(early).faults.length === 1 && !early.includes("samples") && !early.includes("foot"), early);
  await Promise.all(Array.from({ length: 28 }, (_, i) => send(report(ID, [fault({ state: { on: i % 2 ? "car" : "foot" } })])))), count += 28;
  const { faults } = await read();
  check("30 requests, 28 of them at once: all are in the numbers, 20 samples", faults[0].requests === 30 && faults[0].samples.length === 20 && JSON.stringify(faults[0].numbers.on) === '[["car",15],["foot",15]]', JSON.stringify(faults[0].numbers));
  const text = JSON.stringify(report(ID));
  for (const [what, b] of Object.entries({ "no JSON": "hello", "a field twice": text.replace('"format":1', '"format":1,"format":1'), "__proto__": text.replace('"format":1', '"format":1,"__proto__":{}'), "a huge number": text.replace('"count":1', '"count":1e400'), "beyond ASCII": text.replace("vodka", "v\u00f8dka"), "deep brackets": "[".repeat(32000), "a word that is none": text.replace('"car"', '"train"') }))
    check("refused: " + what, (await send(b)).status === 400);
  check("exactly 32 KB", (await send(text + " ".repeat(32768 - text.length))).status === 201), ++count;
  // The server says no before it has read it all and closes the connection. Whether this side still gets to see the answer is a matter of luck.
  const more = await send(text + " ".repeat(32769 - text.length)).catch(() => ({ status: "closed" }));
  check("one byte more is not", [400, "closed"].includes(more.status), more.status);
  check("a version that is over, and packed logs of the menu before", (await send(report("0.9.0"), "0.9.0")).status === 403 && (await fetch(at + "/v1/reports", { method: "POST", body: "x" })).status === 404);
  check("no counter: not now, for a report, a question and reading", (await send(report(ID), ID, { "X-Test-No-Counter": "1" })).status === 503 && (await open(ID, { "X-Test-No-Counter": "1" })).ok === false && (await get("/v1/faults?version=" + ID, secret, { "X-Test-No-Counter": "1" })).status === 503);
  check("reading needs the secret", (await get("/v1/faults?version=" + ID)).status === 401 && (await get("/v1/faults?version=" + ID, "wrong")).status === 401);
  check("... and nothing refused was counted", (await number("SELECT n FROM today")) === count);

  await sql("SELECT 1");
  const from = Date.now();
  for (let n = 0; n < 20; ++n) check("the largest report", (await send(largest(BIG, n % 4), BIG)).status === 201);
  count += 20;
  const { used, bytes } = await sql("SELECT 1");
  console.log(`      20 of the largest reports: ${used.written / 20} rows written and ${used.read / 20} read for each, ${((Date.now() - from) / 20).toFixed(1)} ms each with everything around them; the storage has ${bytes} bytes`);
  check("13 rows at most for a request", used.written <= 20 * 13, used.written);
  const folder = join(work, "read"), tool = python("read_reports.py", ID, "--to", folder, "--local", String(port));
  check("the reading tool: an overview and the numbers as JSON", tool.code === 0 && readdirSync(folder).sort().join() === `faults-${ID}.json,faults-${ID}.txt`, tool.out);
  const large = python("read_reports.py", BIG, "--to", folder, "--local", String(port));
  check("... also of the largest ones", large.code === 0, large.out.slice(-500));

  if (menu) {
    const r = spawnSync(menu, [".", join(work, "menu"), String(port), opened], { encoding: "utf8" }), before = count;
    count = await number("SELECT n FROM today");
    check("the menu's own sending against this runtime", r.status === 0 && count > before, r.stdout + r.stderr);
    console.log(`      the menu: ${count - before} requests, ${r.stdout.trim().split("\n").at(-1)}`);
    const again = python("read_reports.py", ID, "--to", folder, "--local", String(port));
    check("... and the numbers can still be read", again.code === 0, again.out);
  }
  const answers = [];
  for (let i = 0; i < 520; i += 40) answers.push(...(await Promise.all(Array.from({ length: 40 }, () => send(report(ID))))));
  const ok = answers.filter((a) => a.status === 201).length, no = answers.filter((a) => a.status === 507), day = Math.floor(now() / 86400) * 86400 + 86400;
  check("500 a day, 40 at a time: exactly 500, with those of the version before", ok + count === 500 && no.length === 520 - ok, `${ok} + ${count}, ${no.length} refused`);
  check("... number 501 hears why and when", no.every((a) => a.why === "full_today" && a.open === false && a.again_at === day), JSON.stringify(no[0]));
  const asked = await open(ID);
  check("... the question says it, too", asked.open === false && asked.why === "full_today" && asked.again_at === day, JSON.stringify(asked));
  check("... what was taken is still confirmed", (await send(one)).status === 200);

  const hour = Math.floor(now() / 3600);
  await sql(`INSERT INTO once (once, hour) VALUES ('old', ${hour - 48}), ('young', ${hour - 47})`);
  await sql(`UPDATE versions SET opened = ${now() - 180 * 86400} WHERE version = '${BIG}'`);
  const clean = await fetch(at + "/cdn-cgi/handler/scheduled?cron=7+*+*+*+*");
  check("the clean-up runs as the hourly event", clean.status === 200, clean.status);
  await wait(1500);
  check("... takes the old chance numbers away and only those", (await number("SELECT count(*) FROM once WHERE once = 'old'")) === 0 && (await number("SELECT count(*) FROM once WHERE once = 'young'")) === 1);
  check("... and all of a version after 180 days, and only of that", (await number(`SELECT (SELECT count(*) FROM faults WHERE version = '${BIG}') + (SELECT count(*) FROM samples WHERE version = '${BIG}') + (SELECT count(*) FROM versions WHERE version = '${BIG}')`)) === 0 && (await read()).faults.length > 0);
  console.log(`      the storage after that: ${(await sql("SELECT 1")).bytes} bytes`);

  await wait(Math.max(0, ends - now() + 1) * 1000);
  const after = await open("0.9.1");
  check("the seven days end while it runs", soon.open === true && after.open === false && after.why === "over" && (await send(report("0.9.1"), "0.9.1")).status === 403, JSON.stringify([soon, after]));
  const house = [];
  for (let i = 0; i < 12; ++i) house.push((await send(one, ID, { "X-Test-From": "203.0.113.2" })).status);
  check("ten reports of one sender in an hour, then later", house.join() === "200,200,200,200,200,200,200,200,200,200,429,429", house.join());
  let last = 0;
  for (let i = 0; i < 45 && last !== 429; ++i) last = (await get("/v1/open/" + ID, "", { "X-Test-From": "203.0.113.1" })).status;
  check("too many requests of one sender are turned away", last === 429, last);
  check("nothing of a report stands in what the server prints", !/c0000005|enter-car|1a2b30/.test(said) && !said.includes(JSON.parse(one).once) && !said.includes(secret), said);
} catch (e) {
  check("the test ran to its end", false, e.stack + "\n" + said);
} finally {
  await stop();
  rmSync(work, { recursive: true, force: true, maxRetries: 5, retryDelay: 500 });
}
console.log(`runtime_test: ${bad ? "FAIL" : "PASS"} (${good} passed, ${bad} failed)`);
process.exit(bad ? 1 : 0);
