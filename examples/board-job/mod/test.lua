-- Test of the example "board-job". Runs without the game: docs/mod-tests.md.
local at
local function stage()
  at = {x = 0, y = 0, z = 5}
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return at end)
  T.fakeVh("mission", function() return false end)
  T.fakeVh("road_near", function(p) return {x = p.x, y = p.y, z = p.z}, 90 end)
  T.purse(100)
  T.later(function() T.press("Give it up") end)
end

T.case("the board asks", function()
  stage()
  T.mark()
  T.emit("job_ask", {})
  T.wait(100)
  local times, offer = T.sent("job_offer")
  T.ok("one offer with everything the board shows", times == 1 and offer.from == "board-job" and offer.pay == 180 and offer.ok == true, vh.json.encode(offer or {}))
end)

T.case("taken from the board, delivered, paid once", function()
  stage()
  T.emit("job_take", {from = "somebody-else", id = "parcel"})
  T.wait(600)
  T.ok("the job of another mod is not ours", T.says("Now") == "free", T.says("Now"))
  T.emit("job_take", {from = "board-job", id = "parcel"})
  T.wait(600)
  T.ok("on the way, with a line", T.says("Now") == "on the way" and T.task("parcel") ~= nil, tostring(T.task("parcel")))
  T.mark()
  at = T.need("run").goal
  T.wait(1200)
  local times, v = T.sent("job_over")
  T.ok("told once, five stars", times == 1 and v.good and v.stars == 5 and v.pay == 180, vh.json.encode(v or {}))
  T.ok("paid", T.purse() == 280, tostring(T.purse()))
end)

T.case("too late", function()
  stage()
  T.press("Take the errand")
  T.mark()
  T.need("run").from = vh.ticks() - 299000         -- one second is left
  T.wait(2500)
  local _, v = T.sent("job_over")
  T.ok("over without pay", v and not v.good and T.purse() == 100 and T.says("Now") == "free", vh.json.encode(v or {}))
end)

T.case("the player refused the money", function()
  stage()
  T.fakeVh("allowed", function(group) return group ~= "cash" end)
  T.press("Take the errand")
  at = T.need("run").goal
  T.wait(1200)
  T.ok("done all the same, it says why there is nothing", T.purse() == 100 and T.told("without pay"), T.effects())
end)
