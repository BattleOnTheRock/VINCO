-- Police duty, your dog at work (the mod Pet). VINCO (PolyForm Noncommercial 1.0.0), own work. In testing.
--   hold    somebody unarmed runs from you: one key sends the dog. It runs after them and growls, and they give up. It bites nobody
--   sniff   at the window of a car you stopped, or beside somebody in cuffs: the dog goes round them and growls when there is something. What
--           there is was decided before (search.lua): the dog only says it earlier, and you still have to look
-- Events: "dog_work" {from, what = "hold" / "sniff", who, x, y, z, there} -> "dog_worked" {from, what, ok, found}. Only offered while "with" says that
-- a dog is there. No answer within a second and a half that it has begun ("dog_working"): there is none.
return function(vh, H, S)                         -- H: call(), stop(), busy search: search(), say(text), log(text, ...)
  local K = {}
  local pet, petAt, askedAt = false, -1e9, -1e9
  local job                                       -- {what, who, at, begun, done}
  local offer                                     -- {prompt, who, what}
  vh.on("with", function(_, v) if type(v) == "table" and v.kind == "pet" then pet, petAt = (tonumber(v.n) or 0) > 0, vh.ticks() end end)
  function K.dog() return pet and vh.ticks() - petAt < 30000 end
  function K.busy() return job ~= nil end
  local function close() if offer then vh.note_close(offer.prompt) end offer = nil end
  local function over(ok, found)
    local j = job
    job = nil
    if j then j.done(ok == true, found == true) end
  end
  -- who: the person or the car; there: is something there? done(ok, found) is called once.
  function K.order(what, who, there, done)
    if job or not K.dog() or not S.there(who) then return false end
    local p = S.pos(who)
    job = {what = what, who = who, at = vh.ticks(), done = done}
    H.log("the dog is sent: %s", what)
    vh.emit("dog_work", {from = "police-duty", what = what, who = tostring(who), x = p.x, y = p.y, z = p.z, there = there == true})
    return true
  end
  vh.on("dog_working", function(_, v) if job and type(v) == "table" and v.from == "police-duty" then job.begun = true end end)
  vh.on("dog_worked", function(_, v) if job and type(v) == "table" and v.from == "police-duty" then over(v.ok, v.found) end end)
  local function offerHold(c)
    offer = {who = c.suspect, what = "hold", prompt = vh.prompt{text = "Send your dog", entity = c.suspect, radius = 35, on_use = function()
      close()
      if H.call() ~= c or c.state ~= "running" then return end
      c.sent = true
      if not K.order("hold", c.suspect, false, function(ok)
        if H.call() ~= c then return end
        if ok and c.state == "running" then c.dogHas = true; H.say("your dog has them. Walk up and cuff them")
        elseif not ok then H.say("your dog does not get to them") vh.after(15000, function() if H.call() == c then c.sent = nil end end) end
      end) then H.say("there is no dog with you") end
    end}}
    if not offer.prompt then offer = nil end
  end
  local function offerSniff(who, thing)
    local once = who
    offer = {who = who, what = "sniff", prompt = vh.prompt{text = "Let your dog sniff at them", entity = who, radius = 5, on_use = function()
      close()
      K.sniffed = once
      if not K.order("sniff", who, thing ~= "nothing", function(ok, found) H.say(not ok and "your dog does not work now" or found and "your dog growls: they have something on them" or "your dog finds nothing on them") end) then H.say("there is no dog with you") end
    end}}
    if not offer.prompt then offer = nil end
  end
  function K.tick(now)                            -- once a second
    if job and (not job.begun and now - job.at > 1500 or now - job.at > 30000) then
      local none = not job.begun
      vh.emit("dog_work_off", {from = "police-duty"})
      if none then pet = false end
      over(false)
    end
    local c, who, thing = H.call(), H.search()
    if (c or who or H.stop()) and now - askedAt > 5000 then askedAt = now; vh.emit("with_ask", {}) end
    local me = S.me()
    local foot = me and S.alive(me) and not S.car(me)
    local hold = c and c.state == "running" and not c.kind.armed and not c.sent and not c.dogHas and S.alive(c.suspect) and not S.car(c.suspect) and foot and S.far(S.pos(c.suspect), S.pos(me)) < 35 and c.suspect or nil
    local sniff = who and K.sniffed ~= who and foot and who or nil
    if offer and (offer.who ~= (offer.what == "hold" and hold or sniff) or not K.dog() or job) then close() end
    if offer or job or not K.dog() then return end
    if hold then offerHold(c) elseif sniff then offerSniff(sniff, thing) end
  end
  function K.stop()
    close()
    if job then job = nil; vh.emit("dog_work_off", {from = "police-duty"}) end
    K.sniffed = nil
  end
  return K
end
