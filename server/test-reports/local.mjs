// The server on this PC, for trying it out and for tests/reportsruntest.cpp:   node local.mjs [port]
// It listens on 127.0.0.1 only, keeps everything in memory and prints one line, "ready <port>". Port 0 or none: a free one.
// READ_SECRET, SWITCH and VERSIONS come from the environment. With --exit-with-input it ends when its input ends, so that a test leaves none behind.
import http from "node:http";
import { Readable } from "node:stream";

import { memoryCounter } from "./memory_store.mjs";
import { createServer } from "./reports.mjs";

const now = () => Math.floor(Date.now() / 1000);
const env = { COUNTER: memoryCounter({ now }), READ_SECRET: process.env.READ_SECRET, SWITCH: process.env.SWITCH, VERSIONS: process.env.VERSIONS };
const server = createServer({ now });
setInterval(() => server.cleanUp(env), 3600_000).unref();

const web = http.createServer(async (from, to) => {
  const headers = new Headers();
  for (const [name, value] of Object.entries(from.headers)) headers.set(name, String(value));
  headers.set("CF-Connecting-IP", "127.0.0.1");
  const hasBody = from.method !== "GET" && from.method !== "HEAD";
  const answer = await server.fetch(new Request("http://127.0.0.1" + from.url, { method: from.method, headers, body: hasBody ? Readable.toWeb(from) : undefined, duplex: "half" }), env);
  to.writeHead(answer.status, Object.fromEntries(answer.headers));
  to.end(Buffer.from(await answer.arrayBuffer()));
});
web.listen(Number(process.argv[2]) || 0, "127.0.0.1", () => console.log("ready " + web.address().port));
if (process.argv.includes("--exit-with-input")) process.stdin.on("end", () => process.exit(0)).resume();
