// What the provider runs. The rules are in reports.mjs, the numbers and the count of the day in counter.mjs.
import { createServer } from "./reports.mjs";

export { DailyCounter } from "./counter.mjs";
const server = createServer();
export default {
  fetch: (request, env) => server.fetch(request, env),
  scheduled: (_event, env, context) => context.waitUntil(server.cleanUp(env)),
};
