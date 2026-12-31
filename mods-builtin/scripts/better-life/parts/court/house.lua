-- house.lua: a room of the part "Shops and counters" for a mod that needs one: the court room, a cell, a classroom. You are brought in behind a dark
-- picture and held there, without a key at the door, until the mod lets go. The same file lies in every mod that uses it (tests/stage_copies_test.py).
--   local G = load(vh.read_file("house.lua"), "=house")()(vh, "my-mod")
--   G.go("court", {spot, people, text}, function(ok, why, spots) end)      spot: where you stand; people: spots where somebody shall stand; text: words of
--                                   the dark picture. Called once, always. Not ok: you stand where you stood. spots: name -> {x, y, z of the floor, h}
--   G.enter("cell", {...})          the same, and waits: ok, why, spots       G.here()   {id, spots} while you are in one
--   G.leave(to, done)               out again: where you came from, or to {x, y, z of the ground, h}
--   G.drop()                        lets go of you on the spot: the mod itself puts you somewhere else, at once and in the dark
--   G.left = function(why) end      you are out, and it was not G.leave: stars, mission, fell, switch, load, dead, moved
-- Is Shops and counters off, or has it no such room, the answer comes after a third of a second: then do it as if there were none.
return function(vh, ID)
  local G = {}
  local ASK, MOST = 350, 40000                    -- ms: for the word which rooms there are; for the whole way in
  local rooms, wait, here, after = {}, nil, nil, nil
  vh.on("inside_state", function(_, v)
    if type(v) ~= "table" or type(v.list) ~= "table" then return end
    rooms = {}
    for _, id in ipairs(v.list) do rooms[id] = true end
  end)
  vh.on("inside_ready", function(_, v)
    if type(v) ~= "table" or v["for"] ~= ID or not wait or wait.id ~= v.id then return end
    local w = wait
    wait = nil
    if v.ok == true then here = {id = w.id, spots = type(v.spots) == "table" and v.spots or {}} else here = nil end
    w.done(v.ok == true, v.why, here and here.spots or {})
  end)
  vh.on("inside_left", function(_, v)
    if type(v) ~= "table" or v["for"] ~= ID or not here then return end
    here = nil
    local fn = after
    after = nil
    if fn then fn() elseif G.left then G.left(v.why) end
  end)
  function G.here() return here end
  function G.go(id, o, done)
    if wait then return done(false, "busy", {}) end
    local w = {id = id, done = done}
    wait, rooms = w, {}
    vh.emit("inside_ask", {})
    vh.after(ASK, function()
      if wait ~= w then return end
      if not rooms[id] then wait = nil return done(false, "no rooms", {}) end
      vh.emit("inside_go", {from = ID, id = id, spot = o.spot, people = o.people, text = o.text})
      vh.after(MOST, function() if wait == w then wait = nil; vh.emit("inside_leave", {from = ID}); done(false, "no answer", {}) end end)
    end)
  end
  function G.enter(id, o)
    local got
    G.go(id, o, function(...) got = {...} end)
    while not got do vh.wait(100) end
    return got[1], got[2], got[3]
  end
  function G.leave(to, done)
    if not here then if done then done() end return end
    after = done or function() end
    vh.emit("inside_leave", {from = ID, to = to})
  end
  function G.drop()
    if not here and not wait then return end
    local w = wait
    here, wait, after = nil, nil, nil
    vh.emit("inside_leave", {from = ID, here = true})
    if w then w.done(false, "dropped", {}) end   -- G.enter waits for it
  end
  vh.every(5000, function() if here then vh.emit("inside_hold", {from = ID}) end end)      -- without this word for twenty seconds the door has a key again
  vh.on_stop(function() if here or wait then vh.emit("inside_leave", {from = ID}) end end)
  return G
end
