-- Storm season, getting ready and sitting it out.
--   R.tell(state)        "storm_state" for everybody else: warning, on, over, calm. A drill is told to nobody
--   R.door(name)         your windows are shut and there is time left: a storm kit, sandbags, or the neighbours' windows
--   R.dark()             the power is out while you are at one of your places: once in a storm, what do you do?
--   R.things(tag, at)    real sandbags, boards and rubbish where you work: own switch, off, in testing. R.less(tag) takes one away
-- H: {S, st = function, cfg = function, places = function, save, doWork, log, drill = function, pay = function(sum, what) -> ok}
return function(vh, H)
  local S = H.S
  local R = {}
  local KIT = 45

  function R.tell(state)
    if H.drill() then return end
    local st = H.st()
    vh.emit("storm_state", {state = state, name = (st.level or 0) >= 3 and "hurricane" or "storm", level = st.level or 0})
  end

  -- ---------------------------------------------------------------- the storm kit and the last minutes before it
  function R.kit() return math.floor(tonumber(H.st().kit) or 0) end
  function R.buy()
    if R.kit() > 0 then return vh.notify("You have a storm kit") end
    local sum = S.cost(KIT)
    if not H.pay(sum, "storm kit") then return vh.notify("That costs $" .. sum) end
    H.st().kit = 1
    H.save()
    vh.note{kind = "receipt", title = "Storm kit", text = "Water, tins and a lantern", amount = "$" .. sum}
  end
  function R.door(name)
    local st = H.st()
    if st.phase ~= "warned" then return end
    local options = {{id = "bags", text = "Pile sandbags at the door", why = st.secured[name] == "bags" and "They lie there already" or nil},
      {id = "help", text = "Help the neighbours with their windows", why = st.neighbours and "Theirs are shut" or nil}}
    if R.kit() == 0 then options[#options + 1] = {id = "kit", text = "Buy water, tins and a lantern", right = "$" .. S.cost(KIT)} end
    options[#options + 1] = {id = "in", text = "That will do"}
    R.panel = vh.decide{title = name, text = "The windows are shut. There is still time.", options = options, confirm = "Choose", cancel = "Not now", seconds = 30, on_answer = function(id)
      R.panel = nil
      if id == "kit" then R.buy()
      elseif id == "bags" then
        H.doWork("Piling sandbags", 8, "box_down", function()
          if H.st().secured[name] then H.st().secured[name] = "bags" H.save() end
          H.log("sandbags at %s", name)
          vh.notify("The water stays outside")
        end)
      elseif id == "help" then
        H.doWork("Securing their windows", 8, "glass", function()
          H.st().neighbours = true
          H.save()
          if not H.drill() then S.deed("storm_help", {points = 2, seen = "witness"}) end
          vh.emit("calm", {by = 0.1})
          vh.notify("They will not forget that")
        end)
      end
    end}
  end

  -- ---------------------------------------------------------------- the power is out
  local function home()                          -- one of your places, close by
    local p = S.me()
    if not p or S.car(p) then return end
    local here = S.pos(p)
    for name, h in pairs(H.places()) do if S.far(h, here) < 40 then return name end end
  end
  function R.dark()
    local st = H.st()
    if st.dark or st.phase ~= "storm" or (st.minutes or 0) < 2 or R.panel or not H.cfg().dark or not S.mayCall() then return end
    local name = home()
    if not name then return end
    local kit = R.kit() > 0
    st.dark = true
    H.save()
    S.called()
    H.log("the power is out at %s, storm kit: %s", name, tostring(kit))
    R.panel = vh.decide{title = "The power is out", text = "The whole street is dark. The wind pulls at the roof.", confirm = "Choose", cancel = "Wait", seconds = 40, options = {
        {id = "light", text = "Light the lantern and open a tin", why = not kit and "You have no storm kit" or nil},
        {id = "door", text = "Knock at the neighbours' door"},
        {id = "wait", text = "Sit in the dark and wait"}}, on_answer = function(id)
      R.panel = nil
      if id == "light" and R.kit() > 0 then
        H.st().kit = 0
        H.save()
        local p = S.me()
        if p and S.free() and S.canPose("eat") then S.pose(p, "eat") vh.after(8000, function() if S.me() == p then S.still(p) end end) end
        vh.emit("fed", {food = 0.4, drink = 0.4, kind = "meal", what = "beans from a tin"})
        vh.emit("calm", {by = 0.2})
        vh.emit("diary_line", {from = "storm", text = "Sat out the storm with a lantern and a tin of beans"})
        vh.notify("It is almost cosy")
      elseif id == "door" then
        if not H.drill() then S.deed("storm_help", {points = 2, seen = "witness"}) end
        vh.emit("calm", {by = 0.1})
        vh.emit("diary_line", {from = "storm", text = "Sat with the neighbours while the power was out"})
        vh.notify("They have candles, and you have company")
      else
        vh.emit("calm", {by = -0.1})
        vh.notify("Every noise is louder in the dark")
      end
    end}
  end
  function R.close() if R.panel then vh.note_close(R.panel) R.panel = nil end end
  function R.fresh() local st = H.st() st.neighbours, st.dark = nil, nil end      -- a new storm

  -- ---------------------------------------------------------------- things you can see
  local SETS = {
    heap = {{"prop_am_sandbag_01a", 0, 0, 0}, {"prop_am_sandbag_01b", 0.7, 0.1, 40}, {"prop_am_sandbag_01c", 0.3, 0.6, 90}},
    boards = {{"prop_am_plywood_stack_01a", 1.6, 0.4, 0}},
    rubbish = {{"prop_am_rub_debris_01a", 0, 0, 0}, {"prop_am_rub_debris_02a", 0.9, 0.5, 70}},
    ready = {{"prop_am_sandbag_01a", 0.9, 0, 0}, {"prop_am_sandbag_01d", 1.6, 0, 0}, {"prop_am_plywood_stack_02a", 2.6, 0.3, 90}},
  }
  R.sets = SETS
  local up = {}                                  -- tag -> {set, at, key}
  function R.away(tag) local u = up[tag] up[tag] = nil if u then S.strike(u.set) end end
  function R.clear() for tag in pairs(up) do R.away(tag) end end
  function R.things(tag, at, key)
    key = key or string.format("%.0f %.0f", at.x, at.y)
    if up[tag] and up[tag].key == key then return end
    R.away(tag)
    if not H.cfg().things then return end
    local u = {key = key}
    up[tag] = u
    vh.after(0, function()
      local list = {}
      for i, t in ipairs(SETS[tag]) do list[i] = {model = t[1], at = {x = at.x + t[2], y = at.y + t[3], z = at.z}, heading = math.rad(t[4])} end
      local set = S.things(list)
      if up[tag] ~= u then return S.strike(set) end
      u.set = set
      for _, e in ipairs(set or {}) do vh.native("OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY", e, true, true) end
      H.log("things, %s: %d of %d stand", tag, set and #set or 0, #list)
    end)
  end
  function R.less(tag)                           -- you carried one of them away
    local set = up[tag] and up[tag].set
    local e = set and table.remove(set)
    if e and S.there(e) then vh.release(e) end
  end
  function R.count(tag) local u = up[tag] return u and u.set and #u.set or 0 end
  function R.ready()                             -- once a second: what lies at the door of a place you made safe
    local st, p = H.st(), S.me()
    local at, key
    if p and H.cfg().things and (st.phase == "warned" or st.phase == "storm") then
      local here = S.pos(p)
      for name, h in pairs(H.places()) do if st.secured[name] == "bags" and S.far(h, here) < 60 then at, key = h, name end end
    end
    if at then R.things("ready", at, key) elseif up.ready then R.away("ready") end
  end
  return R
end
