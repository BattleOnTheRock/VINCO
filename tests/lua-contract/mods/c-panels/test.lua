T.noSweep = true
-- A limit: at least what a mod may do today (least), and there is an end (most). undo gives each one back.
local function capped(what, least, most, make, undo)
  local ids, ok, id = {}, true, nil
  while ok and #ids <= most do ok, id = pcall(make, #ids + 1) if ok then ids[#ids + 1] = id or #ids + 1 end end
  T.ok(what, #ids >= least and #ids <= most, #ids)
  for _, i in ipairs(ids) do undo(i) end
end
local function fails(what, f, ...) local ok, e = pcall(f, ...) T.ok(what, not ok and type(e) == "string", ok and "no error" or e) end
T.case("notes", function()
  vh.note("A plain note") T.ok("a text", T.told("A plain note"))
  vh.note({kind = "receipt", title = "Shop", text = "Bread", amount = "$3", seconds = 5}) T.ok("title, text, amount", T.told("Shop: Bread $3"), T.notices())
  for _, k in ipairs({"info", "alarm", "error"}) do T.ok("kind " .. k, (pcall(vh.note, {kind = k, text = "x"}))) end
  T.mark() vh.note({text = ("ä"):rep(200)})
  T.ok("300 bytes at most, never half a character", #T.notices() <= 300 and #T.notices() >= 296 and utf8.len(T.notices()) ~= nil, #T.notices())
  fails("no text", vh.note, {title = "x"}) fails("an unknown kind", vh.note, {kind = "big", text = "x"}) fails("nothing", vh.note)
  vh.notify("A notice") T.ok("notify", T.told("A notice")) fails("notify without a text", vh.notify)
end)
T.case("the job line", function()
  vh.task_line("job", {left = "Bring it", mid = "120 m", right = "$50", progress = 0.5, warn = true})
  local text, l = T.task("job")
  T.ok("stands there", text == "Bring it | 120 m | $50" and l.progress == 0.5 and l.warn == true, text)
  vh.task_line("job", {left = "Go", progress = 7}) T.ok("again: the new one; progress up to 1", select(2, T.task("job")).left == "Go" and select(2, T.task("job")).progress == 1)
  vh.task_line("job") T.ok("away", T.task("job") == nil)
  vh.task_line("fades", {left = "x"}) vh.wait(1300) T.ok("not told again for a second: away", T.task("fades") == nil) vh.task_line("fades")
  fails("no table", vh.task_line, "job", 5)
  capped("24 names or more", 24, 500, function(i) vh.task_line("n" .. i, {left = "x"}) end, function(i) vh.task_line("n" .. i) end)
end)
T.case("a prompt", function()
  local n = 0
  local id = vh.prompt({text = "Open", price = "$5", at = {x = 1, y = 2, z = 3}, radius = 2, on_use = function(...) n = n + 1 + select("#", ...) end})
  T.ok("an id", math.type(id) == "integer")
  local p = T.panel() T.ok("what it says", p.kind == "prompt" and p.text == "Open" and p.options[1].right == "$5")
  T.answer("use") T.answer("use") T.ok("used twice, it stays; no values", n == 2, n)
  vh.note_close(id) T.ok("closed", T.panel() == nil) T.ok("closing again is no fault", (pcall(vh.note_close, id)) and (pcall(vh.note_close)))
  fails("no function", vh.prompt, {text = "x"}) fails("no text", vh.prompt, {on_use = print}) fails("no table", vh.prompt, "x")
  capped("16 prompts or more", 16, 500, function(i) return vh.prompt({text = "p" .. i, at = {x = 0, y = 0, z = 0}, on_use = print}) end, vh.note_close)
end)
T.case("questions", function()
  local got
  local function answer(id, why) got = {id, why, n = 1} end
  vh.talk({name = "Ann", text = "Well?", level = 3, options = {"Yes", {id = "no", text = "No", right = "N", why = "", danger = true}, {id = "dear", text = "Buy", why = "too dear"}}, on_answer = answer})
  local p = T.panel() T.ok("talk", p.kind == "talk" and p.name == "Ann" and #p.options == 3 and p.options[1].id == "1" and p.options[2].id == "no" and p.options[3].why == "too dear")
  T.answer("no") T.ok("the id comes, no reason", got[1] == "no" and got[2] == nil) T.ok("the question is over", T.panel() == nil)
  vh.call({name = "Bob", text = "Come?", on_answer = answer}) T.ok("call has yes and no", #T.panel().options == 2 and T.panel().options[1].text == "Yes" and T.panel().options[2].text == "Not now")
  T.answer(nil, "timeout") T.ok("no choice: nil and why", got[1] == nil and got[2] == "timeout")
  vh.decide({title = "Sure?", text = "It costs", confirm = "Pay", on_answer = answer}) T.ok("decide without options: yes", T.panel().options[1].id == "yes" and T.panel().options[1].text == "Pay")
  T.answer("yes") T.ok("yes", got[1] == "yes")
  local id = vh.talk({text = "x", options = {"a"}, on_answer = answer}) got = nil vh.note_close(id) vh.wait(100) T.ok("closed by the mod: not called", got == nil and T.panel() == nil)
  T.ok("without a function", math.type(vh.call({text = "x"})) == "integer") T.answer("yes")
  fails("nothing to say", vh.talk, {options = {"a"}}) fails("ten answers", vh.talk, {text = "x", options = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10"}}) fails("seven to decide", vh.decide, {text = "x", options = {"1", "2", "3", "4", "5", "6", "7"}})
  fails("an answer without a text", vh.talk, {text = "x", options = {{id = "a"}}})
  local a, b, c = vh.note_keys() T.ok("three key names", type(a) == "string" and type(b) == "string" and type(c) == "string")
end)
T.case("the phone", function()
  local path, pressed
  vh.phone_app({id = "app", name = "App", icon = "bank", colour = 0x112233, view = function(p) path = p return {title = "Page " .. p, "A text", {text = "Row", sub = "below", right = "$1", open = "two"}, {kind = "button", text = "Press", on = function(d) pressed = d end}} end})
  local page, words = T.phone("app", "one") T.ok("the view is asked with the path", path == "one" and page.title == "Page one" and words:find("Row; below; $1", 1, true) ~= nil, words)
  page[3].on(1) T.ok("a button", pressed == 1)
  do
    local got = {}
    vh.phone_app({id = "blocks", name = "Blocks", view = function() return {title = "Blocks", {kind = "switch", text = "Light", is = true, on = function() got[1] = true end},
      {kind = "choice", text = "Show", fields = {{"All", "3"}, {"Boats"}}, chosen = 2, on = function(n) got[2] = n end}, {kind = "notice", text = "Late", sub = "Pay it", tone = "warn"},
      {kind = "button", text = "Buy", half = true, on = print}, {kind = "button", text = "Sell", half = true, on = print}, {kind = "card", text = "Paper", paper = true, fields = {{"Number", "7"}}}} end})
    local p, w = T.phone("blocks") T.ok("switch, choice, notice, halves and a paper", #p == 6 and w:find("Late", 1, true) ~= nil, w) p[1].on(0) p[2].on(1) T.ok("their presses", got[1] and got[2] == 1)
    vh.phone_remove("blocks")
  end
  T.ok("badge and open", (pcall(vh.phone_badge, "app", 5)) and vh.phone_open("app", "x") == false)
  T.ok("a call with the phone away: nil", vh.phone_call({name = "Ann", text = "Well?", options = {"Yes"}}) == nil)
  if T.in_phone then
    local got T.in_phone(true) T.ok("a call on the glass", vh.phone_call({name = "Ann", text = "Well?", options = {{id = "a", text = "Yes"}, "No"}, on_answer = function(id, why) got = tostring(id) .. " " .. tostring(why) end}) ~= nil and T.panel().kind == "phone_call")
    T.answer("a") vh.wait(100) T.ok("its answer", got == "a nil", got) T.in_phone(false)
  end
  fails("a call of nobody", vh.phone_call, {text = "Well?", options = {"Yes"}}) fails("a call without an answer", vh.phone_call, {name = "Ann"})
  T.ok("the same id again replaces it", (pcall(vh.phone_app, {id = "app", view = function() return {title = "New"} end})) and T.phone("app").title == "New")
  vh.phone_remove("app") fails("removed", T.phone, "app") T.ok("again is no fault", (pcall(vh.phone_remove, "app")))
  fails("no id", vh.phone_app, {view = print}) fails("no view", vh.phone_app, {id = "x"}) fails("no table", vh.phone_app, "x")
  capped("12 apps or more", 12, 100, function(i) vh.phone_app({id = "a" .. i, view = print}) end, function(i) vh.phone_remove("a" .. i) end)
end)
T.case("somebody is spoken to", function()
  local v = T.need("talked") T.ok("nobody yet", v == nil)
  T.ok("the mod takes them", T.talk(nil) == true)
  fails("on_talk wants a function or nil", vh.on_talk, 5)
end)
