-- Test of the example "small-mission". Runs without the game: docs/mod-tests.md.
-- The part Conversations is not there: the test sends what it would answer. Where you are is the test's word.
local ID = "small-mission"
local at
local function stage()
  at = {x = 0, y = 0, z = 5}
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return at end)
  T.fakeVh("road_near", function(p) return {x = p.x, y = p.y, z = p.z}, 90 end)      -- degrees, as the host answers
  T.purse(100)
  T.later(function() T.press("Give the job up") end)
end
local function say(how, choice) T.emit("dialogue_over", {id = ID, how = how, choice = choice}) T.wait(400) end

T.case("it asks", function()
  stage()
  T.mark()
  T.press("Ask the nearest person for work")
  T.wait(100)
  local times, talk = T.sent("dialogue")
  T.ok("the conversation is sent", times == 1 and talk.id == ID and #talk.steps == 4, tostring(times))
  T.ok("with a yes and a no", talk and #talk.steps[2].choices == 2 and talk.steps[2].choices[1].id == "yes", "")
end)

T.case("only a yes starts the errand", function()
  stage()
  say("done", "no")
  T.ok("no", T.says("Now") == "no job", T.says("Now"))
  say("closed")
  T.ok("walking away", T.says("Now") == "no job", T.says("Now"))
  T.emit("dialogue_over", {id = "of another mod", how = "done", choice = "yes"})
  T.emit("dialogue_over", "no table")
  T.wait(400)
  T.ok("what others talk about", T.says("Now") == "no job", T.says("Now"))
end)

T.case("in time: paid once", function()
  stage()
  say("done", "yes")
  T.ok("on the way, with a line at the top", T.says("Now") == "on the way" and T.task("job") ~= nil, tostring(T.task("job")))
  T.ok("the place is 400 m away", math.abs(math.sqrt(T.need("job").goal.x ^ 2 + T.need("job").goal.y ^ 2) - 400) < 1, vh.json.encode(T.need("job").goal))
  at = T.need("job").goal
  T.wait(1000)
  T.ok("$150 and over", T.purse() == 250 and T.says("Now") == "no job", tostring(T.purse()))
end)

T.case("too late: no pay", function()
  stage()
  say("done", "yes")
  T.mark()
  T.wait(110000)
  T.ok("still time", T.says("Now") == "on the way", T.says("Now"))
  T.wait(11000)
  T.ok("over without money", T.told("Too late") and T.purse() == 100 and T.says("Now") == "no job", T.notices() .. ", " .. T.purse())
end)

T.case("nobody can talk now", function()
  T.mark()
  T.emit("dialogue_refused", {id = ID, why = "a mission runs"})
  T.wait(100)
  T.ok("it says why", T.told("a mission runs"), T.notices())
end)
