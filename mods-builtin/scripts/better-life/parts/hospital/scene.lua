-- Hospital, its ambulance at a scene of the city (City services, "incident_state"): police, fire service and medics at one place.
--   not safe yet    "hospital_ask" with incident = the id of the scene: while that is "open" the ambulance stops a little away, the medics get out and
--                   wait beside it ("hospital_state" waiting). At "safe" they go. Nobody says anything for twelve seconds: then as anywhere else
--   several hurt    whoever is not badly hurt is dressed where they are, and the same medics look after the next one of the scene
--   helped before   somebody you gave first aid ("aid", the bandage of Injuries) is better off: less to do for the medics, and they say so
return function(vh, H)
  local K = {}
  local SILENT, LINGER, LIGHT = 12000, 9000, 45  -- ms without a word; ms the medics stay for the next one; hurt below this needs no ride
  local AWAY = 32                                -- metres: where the ambulance stops while it is not safe
  local scenes, spare, aided = {}, nil, {}
  vh.on("aid", function(_, v) if type(v) == "table" and type(v.who) == "string" then aided[v.who] = vh.ticks() end end)
  vh.on("incident_state", function(_, v)
    if type(v) ~= "table" or v.id == nil then return end
    scenes[tostring(v.id)] = v.state ~= "over" and v.state ~= "refused" and {state = v.state, hurt = tonumber(v.hurt) or 0, at = vh.ticks()} or nil
  end)
  local function scene(c)
    local s = c and c.incident ~= nil and scenes[tostring(c.incident)]
    return s and vh.ticks() - s.at < SILENT and s or nil
  end
  function K.open(c) local s = scene(c) return s ~= nil and s.state == "open" end
  function K.orders(c, o)                        -- what the crew has to know besides
    o.waits = function() return not c.cared and K.open(c) and AWAY or nil end      -- dressed already: into the ambulance and away, that is the quickest
    o.pulled = function() if c.state == "care" then c.state, c.knelt, c.down = "coming", nil, nil end end      -- shots while they knelt there
  end
  function K.step(c, u)                          -- while they come: -> what the line at the top says, or nil
    if not u then return end
    if u.state == "holding" then
      if c.said ~= "waiting" then H.tell(c, "waiting") H.log("the medics wait beside their ambulance: it is not safe") end
      return "The medics wait until it is safe"
    end
    if c.said == "waiting" then H.tell(c, "coming") H.log("it is safe: the medics go") end
  end
  function K.helped(c) return c.who == "person" and c.ped ~= nil and vh.ticks() - (aided[tostring(c.ped)] or -1e9) < 900000 end
  function K.begin(c)                            -- they kneel beside somebody: were you there before them?
    if not K.helped(c) or c.praised then return end
    c.praised = true
    c.hurt = math.max(5, c.hurt - 25)
    H.log("somebody you helped before the medics came")
    vh.notify(({"Medic: you did this? Good. That bought them time", "Medic: whoever dressed that knew what to do. It makes our work easier"})[vh.ticks() % 2 + 1])
    vh.emit("calm", {by = 0.1})
  end
  function K.here(c) return c.incident ~= nil and c.who == "person" and c.hurt < LIGHT end      -- dressed where they are, no ride
  function K.stay(c, u)                          -- done with this one: is there another one at the scene?
    local s = scene(c)
    spare = s and s.hurt > 0 and {unit = u, incident = tostring(c.incident), till = vh.ticks() + LINGER} or nil
    return spare ~= nil
  end
  function K.lingers(u, now)                     -- the crew asks whether it may go home
    if not spare or spare.unit ~= u then return false end
    if now < spare.till then return true end
    spare = nil
    return false
  end
  function K.take(o)                             -- the next one of the same scene: the crew that is still there, or nil
    local k = spare
    if not k or o.incident == nil or k.incident ~= tostring(o.incident) or k.unit.state ~= "working" or vh.ticks() > k.till then return end
    spare = nil
    return k.unit
  end
  function K.forget() scenes, spare, aided = {}, nil, {} end
  return K
end
