-- The measurements, one after the other. Whether a posture runs or a thing stays is the game's answer: it goes into the log and
-- the value log, and nothing here fails because of it. What fails is a measurement that breaks off or leaves something behind.
T.noSweep = true
local M = T.need("measure")
local function run(id, most, shots)
  M.poseShot = shots and function(name) T.shot(name) end or nil
  M.results = {}
  M.start(id)
  local ended = T.till(most, function() return M.busy == nil end)
  M.poseShot = nil
  local got = false
  for what, text in pairs(M.results) do got = got or not text:find("broke off", 1, true); T.value("measure " .. what, text) end
  T.ok(id .. ": measured to the end", ended and got, M.results[id] or "no answer")
end
T.case("which postures run", function()
  run("poses", 240000, true)
  local ran, of = 0, 0
  for name, ok in pairs(M.poses) do of = of + 1; if ok then ran = ran + 1 end; T.value("posture " .. name, ok) end
  T.game("half of the postures run or more", ran * 2 >= of and of > 0, ran .. " of " .. of)
end)
T.case("how many people", function() run("crowd", 40000) end)
T.case("things stand", function() run("things", 15000, true) end)
T.case("something in the hand", function() run("attach", 15000, true) end)
T.case("passengers", function() run("seats", 25000, true) end)
T.case("names of the town", function() run("areas", 15000) end)
T.case("animals", function() run("animals", 5000) end)
T.case("what the mods pay is added up", function()
  T.emit("income", {from = "taxi", what = "a fare", sum = 120, kind = "wage"}); T.wait(200)
  T.emit("income", {from = "taxi", what = "a fare", sum = 80, kind = "wage"}); T.wait(200)
  T.ok("both", T.says("Paid by the mods so far"):find("taxi $200", 1, true) ~= nil, T.says("Paid by the mods so far"))
end)
