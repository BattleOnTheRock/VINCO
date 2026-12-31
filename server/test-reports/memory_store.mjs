import { DatabaseSync } from "node:sqlite";

import { DailyCounter } from "./counter.mjs";

/** The Durable Object as the Worker sees it: the real class on SQLite, in memory, for this PC only. DB: a database that is there already. */
export function memoryCounter({ now, db = new DatabaseSync(":memory:") }) {
  const sql = {
    exec: (text, ...values) => { const rows = db.prepare(text).all(...values); return { toArray: () => rows }; },
    get databaseSize() { return db.prepare("SELECT (page_count - freelist_count) * page_size AS n FROM pragma_page_count, pragma_freelist_count, pragma_page_size").get().n; },
  };
  const transactionSync = (work) => {
    db.exec("BEGIN");
    try {
      const result = work();
      db.exec("COMMIT");
      return result;
    } catch (e) {
      db.exec("ROLLBACK");
      throw e;
    }
  };
  const one = new DailyCounter({ storage: { sql, transactionSync } }, {}, now);
  return { db, one, idFromName: (name) => name, get: () => ({ fetch: (url, init) => one.fetch(new Request(url, init)) }) };
}
