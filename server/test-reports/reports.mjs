// The server side of the fault reports: takes what VINCO sends after a yes of the player, and only adds it up. Written for a Cloudflare Worker
// (worker.mjs) and run on this PC by local.mjs and test.mjs. No packages. What a report may say is written in FORMAT.md, and nothing else is taken.
//
//   GET    /v1/open/<version>            may this version send?  -> 200 {ok, version, open, why, now, again_at}
//   POST   /v1/faults                    the faults of a session -> 201 {ok}, or 200 for a request that was taken before, 400 for anything that is
//                                        not the format, or 507 {why: "full_today" or "full", again_at}: no more before that time
//   GET    /v1/faults?version=<version>  all numbers of a version -> only with the secret
//
// A version may send for 7 days from its opening on, by this program's clock (OPEN_FOR). Which versions there are says the operator alone, in the
// environment: SWITCH has to be "on", and VERSIONS names each version with its opening time. Whatever is missing, broken or unknown there is
// closed. No request can change any of it, and no first report opens a version. How to use it: OPERATING.md.
//
// The numbers, their limits and the 500 requests of a day are in counter.mjs. When that does not answer, nothing is taken.
// No IP address is stored or logged. Nothing in here writes a log line that has anything of a request in it.

import { GUARDS, MODS, STEPS, STEPS_WITH } from "./words.mjs";

export const LIMITS = {
  body: 32 * 1024,                 // bytes of one request
  roomFor: 30,                     // seconds in which the answer of the counter to "is there room today" is believed: questions alone must not use up its requests
  perSender: 40,                   // requests in an hour from one address, counted in memory only
  reportsPerSender: 10,            // ... and reports among them; the menu sends 5 at a start at most (kPerStart), and a household may have more than one player
  perHour: 2000,                   // requests in an hour altogether, for each running copy of this program; the free plan has 100,000 a day
  reportsPerHour: 100,             // ... and reports among them
  secret: 32,                      // letters that the secret must have at least
};
/** Seconds that a version is open. Fixed here on purpose: no setting and no request makes it longer. The menu has the same number (kOpenFor). */
export const OPEN_FOR = 7 * 24 * 3600;
const isVersion = (s) => /^\d+\.\d+\.\d+[0-9a-z.-]{0,30}$/.test(s);

const HEADERS = {
  "Cache-Control": "no-store",
  "X-Content-Type-Options": "nosniff",
  "Content-Security-Policy": "default-src 'none'; sandbox; frame-ancestors 'none'",
  "Referrer-Policy": "no-referrer",
};
const json = (status, value) => new Response(JSON.stringify(value) + "\n", { status, headers: { ...HEADERS, "Content-Type": "application/json; charset=utf-8" } });
const no = (status, why) => json(status, { ok: false, why });
const hex = (bytes) => Array.from(new Uint8Array(bytes), (b) => b.toString(16).padStart(2, "0")).join("");
const sha256 = async (bytes) => hex(await crypto.subtle.digest("SHA-256", bytes));

/** The body, or null as soon as it is longer than allowed: what a header says about its length is not believed. */
async function bodyOf(request, most) {
  if (!request.body) return new Uint8Array();
  const reader = request.body.getReader(), parts = [];
  let size = 0;
  for (;;) {
    const { done, value } = await reader.read();
    if (done) break;
    size += value.length;
    if (size > most) {
      await reader.cancel().catch(() => {});
      return null;
    }
    parts.push(value);
  }
  const all = new Uint8Array(size);
  let at = 0;
  for (const p of parts) all.set(p, at), at += p.length;
  return all;
}

/** Who counts as one sender: an IPv4 address, or the /64 of an IPv6 one, because one connection has all addresses in it. */
function senderOf(address) {
  if (!address.includes(":") || address.includes(".")) return address;
  const [front, back] = address.toLowerCase().split("::"), groups = front ? front.split(":") : [], rest = back ? back.split(":") : [];
  if (back !== undefined) while (groups.length + rest.length < 8) groups.push("0");
  return [...groups, ...rest].slice(0, 4).map((g) => g.replace(/^0+(?=.)/, "")).join(":");
}

// ---- FORMAT.md, field by field
const W = "[a-z][a-z0-9-]{0,39}", P = "(?:(?:menu|hook|studio|game|layer|windows)\\+[0-9a-f]{1,8}|other)";
const form = (text) => { const r = new RegExp(`^(?:${text})$`); return (v) => typeof v === "string" && r.test(v); };
const list = (most, fits) => (v) => Array.isArray(v) && v.length <= most && v.every(fits);
const rising = (v) => v.every((x, i) => i === 0 || v[i - 1] < x);
/** An object with exactly these fields, each as its check wants it. */
const exactly = (fields) => {
  const names = Object.keys(fields);
  return (v) => typeof v === "object" && v !== null && !Array.isArray(v) && Object.keys(v).length === names.length && names.every((n) => Object.hasOwn(v, n) && fields[n](v[n]));
};
const isPlace = form(P), isMod = form(MODS.join("|")), isGame = form("\\d+(?:\\.\\d+)*|unknown");
const CODE = { crash: form("[0-9a-f]{8}"), script: form("nil|call|type|args|memory|time|other"), guard: form(GUARDS.join("|")), stall: form("250|500|1000|3000") };
const AT = { crash: isPlace, script: form(`(?:${MODS.join("|")})/${W}:[1-9]\\d{0,4}`), guard: form(W), stall: isPlace };
const isStep = form([...STEPS, "row:[0-9a-f]{8}", ...Object.entries(STEPS_WITH).map(([step, behind]) => `${step}:(?:${behind.join("|")})`)].join("|")), AGO = ["long", "5m", "30s", "5s"];  // oldest first
const STATE = {
  on: form("foot|car|bike|boat|plane|heli|other|unknown"), mission: form("yes|no|unknown"), screen: form("play|load|film|pause|unknown"), day: form("day|night|unknown"),
  weather: form("clear|clouds|rain|storm|fog|other|unknown"), stars: form("0|1-2|3\\+|unknown"), fps: form("0-30|30-60|60\\+|unknown"), memory: form("ok|low|unknown"), menu: form("open|closed|unknown"),
};
const FAULT = {
  kind: (v) => typeof v === "string" && Object.hasOwn(CODE, v), code: (v) => typeof v === "string", at: (v) => typeof v === "string",  // the last two by their kind, below
  native: form("[0-9a-f]{16}|none"), thread: form("menu|other"), stack: list(12, isPlace), count: (v) => Number.isInteger(v) && v >= 1 && v <= 999, played: form("0-5|5-30|30-120|120\\+"),
  state: exactly(STATE), mods: (v) => list(64, isMod)(v) && rising(v), foreign: form("0|1-3|4\\+"),
  trail: (v) => list(30, (s) => Array.isArray(s) && s.length === 2 && isStep(s[0]) && AGO.includes(s[1]))(v) && v.every((s, i) => i === 0 || AGO.indexOf(v[i - 1][1]) <= AGO.indexOf(s[1])),
};
const isFault = exactly(FAULT);
const REPORT = {
  format: (v) => v === 1, once: form("[0-9a-f]{16}"), menu: (v) => typeof v === "string" && isVersion(v), game: (v) => isGame(v) && v.length <= 20, layer: form("vodka|cnf|other"),
  // Each fault once: the same one again in a session is what "count" is for.
  faults: (v) => list(5, (f) => isFault(f) && CODE[f.kind](f.code) && AT[f.kind](f.at))(v) && v.length >= 1 && new Set(v.map((f) => `${f.kind} ${f.code} ${f.at}`)).size === v.length,
};
const isReport = exactly(REPORT);
/** The report in these bytes, or null when anything in it is not as FORMAT.md says. */
export function reportOf(bytes) {
  const text = new TextDecoder("utf-8", { ignoreBOM: true }).decode(bytes);
  // No value of the format needs a letter beyond ASCII or a backslash. Without a backslash a string ends at the next quotation mark, so the
  // text can be looked at before it is parsed: outside of strings there are only brackets, commas, colons and plain digits.
  if (!/^[\x20-\x5b\x5d-\x7e\t\r\n]*$/.test(text)) return null;
  let names = 0;
  const rest = text.replace(/"[^"]*"([ \t\r\n]*:)?/g, (_, colon) => (colon && ++names, '"'));
  if (!/^[\s{}[\],:"\d]*$/.test(rest)) return null;
  let report;
  try {
    report = JSON.parse(text);
  } catch {
    return null;
  }
  // The parser keeps the last of two fields with the same name and says nothing. So the names that were written are counted, too.
  const wanted = (n) => Object.keys(REPORT).length + n * (Object.keys(FAULT).length + Object.keys(STATE).length);
  return isReport(report) && names === wanted(report.faults.length) ? report : null;
}

/** "2026-12-25T18:00:00Z" as seconds since 1970, or null for anything else and for days that do not exist. */
function utc(text) {
  if (typeof text !== "string" || !/^\d{4}-\d\d-\d\dT\d\d:\d\d:\d\dZ$/.test(text)) return null;
  const at = Date.parse(text);
  return Number.isFinite(at) && new Date(at).toISOString() === text.replace("Z", ".000Z") ? at / 1000 : null;
}
/** What the operator has set. One mistake anywhere in it, and nothing is open: better closed than open by accident. */
export function versionsOf(env) {
  if (env.SWITCH !== "on" || typeof env.VERSIONS !== "string") return null;
  let all;
  try {
    all = JSON.parse(env.VERSIONS);
  } catch {
    return null;
  }
  if (!all || typeof all !== "object" || Array.isArray(all)) return null;
  const versions = new Map();
  for (const [name, v] of Object.entries(all)) {
    const opened = utc(v?.opened);
    if (!isVersion(name) || opened === null || Object.keys(v).some((k) => k !== "opened" && k !== "closed") || !["undefined", "boolean"].includes(typeof v.closed)) return null;
    versions.set(name, { opened, closed: v.closed === true });
  }
  return versions;
}
/** "open", "over" (for good: the 7 days are gone, or the operator has closed it) or "closed" (not now, or not known). */
export function stateOf(env, version, now) {
  const v = versionsOf(env)?.get(version);
  if (!v || !(now >= v.opened)) return "closed";
  return v.closed || now - v.opened >= OPEN_FOR ? "over" : "open";
}

const isSecret = (s) => typeof s === "string" && s.length >= LIMITS.secret;
/** Asks the one counter. What is no clear answer is a fault, and then nothing is taken. */
async function counter(env, what, value) {
  const answer = await env.COUNTER.get(env.COUNTER.idFromName("all")).fetch("https://counter/" + what, { method: "POST", body: value && JSON.stringify(value) });
  if (answer.status !== 200) throw new Error("the counter is broken");
  if (what.startsWith("read?")) {
    if (answer.headers.get("X-Said") !== "faults") throw new Error("the counter is broken");
    return answer.body;
  }
  const said = (await answer.json())?.said, may = { look: ["room", "full_today", "full"], add: ["taken", "again", "full_today", "full"], tidy: ["tidy"] };
  if (!may[what].includes(said)) throw new Error("the counter is broken");
  return said;
}

/** NOW gives seconds since 1970; a test hands over a clock of its own. LIMITS: the ones above, a test may take smaller ones. */
export function createServer({ now = () => Math.floor(Date.now() / 1000), limits = LIMITS } = {}) {
  // Who asked how often, for this hour, in memory only and under a hash with a salt that is made anew every hour and never leaves this
  // program: the address itself is not even kept here.
  let hour = -1, salt = "", all = 0, reports = 0, senders = new Map(), room = { said: "", until: 0 };
  async function tooOften(request) {
    const h = Math.floor(now() / 3600);
    if (h !== hour) hour = h, salt = hex(crypto.getRandomValues(new Uint8Array(16))), all = 0, reports = 0, senders = new Map();
    const key = await sha256(new TextEncoder().encode(salt + senderOf(request.headers.get("CF-Connecting-IP") ?? "")));
    // The hour is used up: a sender nobody has seen yet is refused without a note of it. Else a crowd of addresses would fill the memory
    // of this program until the provider starts it anew, and with that every count here began at nothing.
    if (all >= limits.perHour && !senders.has(key)) return true;
    const report = request.method === "POST", sender = senders.get(key) ?? { all: 0, reports: 0 };
    senders.set(key, sender);
    // First the sender's own limits: whoever is over them takes nothing from the others.
    if (++sender.all > limits.perSender || (report && ++sender.reports > limits.reportsPerSender)) return true;
    return ++all > limits.perHour || (report && ++reports > limits.reportsPerHour);
  }
  /** What the menu reads: is this version open? The same answer comes when a report is refused for it. */
  const says = (env, version, status = 200) => {
    const state = stateOf(env, version, now()), open = state === "open";
    return json(status, open ? { ok: true, version, open, now: now() } : { ok: true, version, open, why: state, now: now() });
  };
  const midnight = () => (Math.floor(now() / 86400) + 1) * 86400;
  /** Not today: the 500 of the day are here (full_today), or the storage has no room (full). Both are asked again after the next 00:00 UTC. */
  const full = (version, why, status = 507) => json(status, { ok: true, version, open: false, why, now: now(), again_at: midnight() });
  // The counter is asked once in roomFor seconds, however many menus ask: each question to it is one of its requests of the day, and a
  // crowd of questions alone could use them up. A report is never taken or refused on this word: that says the counter itself.
  const heard = (said) => (room = { said, until: Math.min(now() + limits.roomFor, midnight()) }).said;
  async function maySend(env, version) {
    if (stateOf(env, version, now()) !== "open") return says(env, version);
    const said = now() < room.until ? room.said : heard(await counter(env, "look"));
    return said === "room" ? says(env, version) : full(version, said, 200);
  }
  async function take(request, env) {
    const version = request.headers.get("X-Vinco-Version") ?? "", wrong = () => no(400, "not the format");
    if (!isVersion(version)) return wrong();
    if (stateOf(env, version, now()) !== "open") return says(env, version, 403);  // before a single byte of the report is read
    if (request.headers.get("Content-Type") !== "application/json" || Number(request.headers.get("Content-Length") ?? 0) > limits.body) return wrong();
    const body = await bodyOf(request, limits.body), report = body && reportOf(body);
    if (!report || report.menu !== version) return wrong();
    if (stateOf(env, version, now()) !== "open") return says(env, version, 403);  // it was open when the report began to come
    const { once, game, layer, faults } = report, { opened } = versionsOf(env).get(version);
    const said = await counter(env, "add", { version, opened, once, game, layer, faults });
    if (said === "taken" || said === "again") return json(said === "taken" ? 201 : 200, { ok: true });
    return full(version, heard(said));
  }

  /** The secret comes from the environment. Without one, or with a short one, nobody can read anything. */
  async function mayRead(request, secret) {
    if (!isSecret(secret)) return false;
    const encode = (s) => new TextEncoder().encode(s);
    const [a, b] = await Promise.all([sha256(encode(request.headers.get("Authorization") ?? "")), sha256(encode("Bearer " + secret))]);
    let differs = 0;
    for (let i = 0; i < a.length; ++i) differs |= a.charCodeAt(i) ^ b.charCodeAt(i);
    return differs === 0;
  }
  async function show(url, env) {
    const [version, ...more] = url.searchParams.getAll("version");
    if (more.length || [...url.searchParams.keys()].length !== 1 || !isVersion(version ?? "")) return no(400, "no version");
    return new Response(await counter(env, "read?version=" + encodeURIComponent(version)), { headers: { ...HEADERS, "Content-Type": "application/json; charset=utf-8" } });
  }

  return {
    async fetch(request, env) {
      try {
        const url = new URL(request.url), way = url.pathname;
        const asks = way.startsWith("/v1/open/") ? way.slice("/v1/open/".length) : null;
        if (asks === null && way !== "/v1/faults") return no(404, "nothing here");
        if (await tooOften(request)) return no(429, "too often, try again later");
        if (asks !== null) return request.method === "GET" && isVersion(asks) ? await maySend(env, asks) : no(400, "no version");
        if (request.method === "POST") return await take(request, env);
        if (request.method !== "GET") return no(405, "not possible");
        return (await mayRead(request, env.READ_SECRET)) ? await show(url, env) : no(401, "not for you");
      } catch {
        return no(503, "not now, try again later");  // a quota of the day is used up, or a fault. No word about what: it could have something of the request in it
      }
    },
    /** Every hour: the chance numbers after 48 hours, and all about a version 180 days after its opening. */
    cleanUp: (env) => counter(env, "tidy"),
    /** For the tests: how many senders this hour has a note of. */
    known: () => senders.size,
  };
}
