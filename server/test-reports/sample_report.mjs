// Reports for the tests: test.mjs, runtime_test.mjs and, as "node sample_report.mjs <version>", tests/report_tools_test.py. Nothing of the server uses it.
import { randomBytes } from "node:crypto";
import { pathToFileURL } from "node:url";

import { MODS } from "./words.mjs";

export const chance = () => randomBytes(8).toString("hex");
const STATE = { on: "car", mission: "no", screen: "play", day: "night", weather: "rain", stars: "0", fps: "30-60", memory: "ok", menu: "open" };
/** The fault of FORMAT.md, with other values where CHANGE says so. */
export const fault = ({ state, ...change } = {}) => ({
  kind: "crash", code: "c0000005", at: "menu+1a2b30", native: "3fef770d40960d5a", thread: "menu", stack: ["menu+1a2b30", "menu+9f10", "game+88a1c4"], count: 1, played: "30-120",
  state: { ...STATE, ...state }, mods: ["pet", "taxi"], foreign: "1-3", trail: [["mod-on:taxi", "long"], ["enter-car", "5m"], ["row:1f3a90bc", "30s"], ["garage", "5s"]], ...change,
});
export const report = (version, faults = [fault()], change = {}) => ({ format: 1, once: chance(), menu: version, game: "1.0.2.1", layer: "vodka", faults, ...change });
/** One with everything as long and as many as the format allows; with another N its places, natives and rows are others. In spaces up to 32 KB. */
export const largest = (version, n = 0) => {
  const hex = (i) => (n * 1000 + i).toString(16).padStart(8, "0");
  const text = JSON.stringify(report(version, Array.from({ length: 5 }, (_, i) => fault({
    at: "windows+" + hex(i), native: chance(), thread: "other", count: 999, stack: Array(12).fill("windows+ffffffff"), mods: MODS.slice(0, 64),
    state: Object.fromEntries(Object.keys(STATE).map((s) => [s, "unknown"])), trail: Array.from({ length: 30 }, (_, k) => [k % 2 ? "row:" + hex(i * 30 + k) : "page:vehicle-this-vehicle", "long"]),
  }))));
  return text.replaceAll(",", ", ").padEnd(32768);
};
if (import.meta.url === pathToFileURL(process.argv[1] ?? "").href) {
  const version = process.argv[2], many = (n, change) => Array.from({ length: n }, () => report(version, [fault(change)]));
  // four crashes, three of them in a car, and one fault that came once: too rare for more than its count
  process.stdout.write(JSON.stringify([...many(3), ...many(1, { state: { on: "foot" } }), ...many(1, { kind: "stall", code: "500", at: "hook+10" })]));
}
