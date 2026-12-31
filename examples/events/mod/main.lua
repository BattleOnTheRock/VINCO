-- Messages between mods: tell everybody something, answer, ask, and have a way of your own when nobody is there.
-- Example of VINCO (PolyForm Noncommercial 1.0.0). All events of our own mods: docs/lua-api.md, "Events between the mods".
local ID <const> = "events-example"
local page = vh.page("Mods that talk to each other")
local heard = {}                                               -- name of a mod -> its version

-- 1. Say something to everybody. The value can be anything JSON holds: texts, numbers, true and false, lists.
local function hello() vh.emit("hello_mods", {from = ID, version = vh.mod.version}) end

-- 2. Listen. Whatever comes from others can be wrong, so look at the kind of every field.
vh.on("hello_mods", function(_, v)
  if type(v) ~= "table" or type(v.from) ~= "string" or v.from == ID then return end       -- you hear yourself, too
  heard[v.from] = tostring(v.version or "?")
  vh.emit("hello_back", {to = v.from, from = ID})              -- 3. Answer. Everybody hears it, so it says for whom it is
end)
vh.on("hello_back", function(_, v)
  if type(v) == "table" and v.to == ID and type(v.from) == "string" then heard[v.from] = heard[v.from] or "?" end
end)

-- 4. Ask, and wait for the answer only so long: the part "Map markers" of Better Life may be off, and then nobody answers.
local asked                                                    -- the timer of the question that is open
local function done(text)
  if not asked then return end                                 -- an answer that came too late, or a second one
  vh.cancel(asked)
  asked = nil
  vh.notify(text)
end
vh.on("place_found", function(_, v)
  if type(v) ~= "table" or v["for"] ~= ID then return end      -- somebody else has asked
  local first = type(v.list) == "table" and v.list[1]
  done(type(first) == "table" and "Not far from here: " .. tostring(first.name) or "There is nothing near here")
end)
local function ask()
  if asked then return end
  asked = vh.after(1500, function() done("Nobody knows: switch on Map markers in Better Life") end)
  vh.emit("place_find", {["for"] = ID, from = 0, to = 800, most = 1})
end

page:action("Say hello to all mods", hello)
page:action("What is near here?", ask)
page:help("The part Map markers of Better Life answers, when it is on.")
page:status("Heard from", function()
  local names = {}
  for name in pairs(heard) do names[#names + 1] = name end
  table.sort(names)
  return #names > 0 and table.concat(names, ", ") or "nobody yet"
end)
vh.after(1000, hello)                                          -- not at once: others may be loaded after this one
