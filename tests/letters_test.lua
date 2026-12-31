-- letters.lua outside the game: an answer counts once, and for the one it was given by.
--   lua tests/letters_test.lua <a folder with letters.lua>
local file = assert(io.open(arg[1] .. "/letters.lua", "rb"))
local text = file:read("a")
file:close()
local failed, checks = 0, 0
local function expect(ok, what) checks = checks + 1; if not ok then failed = failed + 1; print("FAIL  " .. what) end end

local who, hears, said, got = "jason", {}, {}, {}
local vh = {
  on = function(name, fn) hears[name] = hears[name] or {} table.insert(hears[name], fn) end, emit = function(name, v) said[#said + 1] = {name, v} end,
  after = function() end, every = function() end, on_stop = function() end, log = function() end, ticks = function() return 0 end,
}
local function say(name, v) for _, fn in ipairs(hears[name] or {}) do fn(name, v) end end
local L = load(text, "=letters")()(vh, "home", {who = function() return who end, date = function() end, undate = function() end, day = function() return 10 end})
L.answered(function(id, what) got[#got + 1] = who .. ":" .. id .. ":" .. what end)
local function answer(what) say("letter_answer", {from = "home", id = "rent", answer = what}) return table.concat(got, " ") end

L.send{id = "rent", sender = "Landlord", subject = "Rent", text = "Pay", answers = {{id = "yes", text = "Yes"}}}
who = "lucia" L.send{id = "rent", sender = "Landlord", subject = "Rent", text = "Pay", answers = {{id = "yes", text = "Yes"}}}
expect(answer("yes") == "lucia:rent:yes", "Lucia answers hers") expect(answer("no") == "lucia:rent:yes", "only once")
who = "jason" expect(answer("no") == "lucia:rent:yes jason:rent:no", "Jason's is still open") expect(answer("yes") == "lucia:rent:yes jason:rent:no", "his only once as well")
L.send{id = "rent", sender = "Landlord", subject = "Rent", text = "Again"} L.drop("rent") expect(answer("yes") == "lucia:rent:yes jason:rent:no", "nobody waits any more")
L.send{id = "rent", sender = "Landlord", subject = "Rent", text = "Again"} expect(answer("yes") == "lucia:rent:yes jason:rent:no jason:rent:yes", "a new letter of the same name")
print((failed == 0 and "PASS" or "FAIL") .. ": " .. checks .. " checks, " .. failed .. " failed")
if failed > 0 then error("letters_test failed") end
