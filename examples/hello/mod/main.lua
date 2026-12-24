-- Hello: the smallest mod that does something you can see, as a start for your own.
-- Example of VINCO (PolyForm Noncommercial 1.0.0). Every function used here stands in docs/lua-api.md.

-- This file runs once, when the mod is loaded: it makes the page and says what is called later.
local page = vh.page("Hello")
local cfg                                                      -- the values of the rows made by page:settings below
local waiting                                                  -- the timer of a hello that is still to come

local function hello()
  waiting = nil
  local count = vh.store.get("count", 0) + 1                   -- 0 as long as nothing is stored
  vh.store.set("count", count)                                 -- in store.json in the folder of this mod: there after a new start, too
  if not cfg.quiet then vh.notify("Hello! That was number " .. count) end
end

-- The button and the key do the same, so they share one function.
local function soon()
  if waiting then vh.cancel(waiting) end                       -- pressed again while one is on its way: only the last one counts
  waiting = nil
  if cfg.delay == 0 then return hello() end
  waiting = vh.after(cfg.delay * 1000, hello)                  -- milliseconds; the game goes on meanwhile
end

page:action("Say hello", soon)
page:help("Shows a message and counts it.")
page:key("say", "Key for hello", "F11", soon)                  -- F11 at first; the player chooses another one on this row
page:status("Said so far", function() return vh.store.get("count", 0) end)

cfg = page:settings({
  {id = "quiet", section = "Settings", label = "Quiet", default = false, help = "Counts without a message."},
  {id = "delay", label = "Wait first", min = 0, max = 10, step = 1, default = 0, unit = "s"},
})

page:action("Start counting again", function()
  vh.store.set("count", 0)
  vh.notify("The next hello is number 1")
end)

-- Runs when the mod is switched off, loaded again or stopped by an error: put back what would stay in the game without you.
-- Here that is nothing, since pages, keys and timers go by themselves; so it only leaves a line in the log.
vh.on_stop(function() vh.log("said hello", vh.store.get("count", 0), "times") end)
