-- The gun shop. guns.txt says what it carries. Before a gun is sold the law is asked: "gun_buy" {key, name, class, price, from} ->
-- "gun_buy_answer" {key, ok, why, wait}; nobody answers within a second: allowed. "gun_law" tells of a ban.
--   the gun          vh.give_weapon; looked for a moment later (WEAPON::HAS_PED_GOT_WEAPON), and the money comes back when it is not there
--   ammunition       WEAPON::SET_PED_AMMO_BY_TYPE. The game only does it with a reason (ITEM_ADD_REASON as the fourth value): 97 became 100 with
--                    it and stayed 97 without (measured on 2026-12-25). It stops at what you can carry: what did not fit is paid back. The
--                    magazine itself is never touched
--   not here         parts and buying your guns: no function for that can be called from Lua. The workshop of the menu fits parts
return function(vh, H)
  local W = {}
  local my, S, cfg, T, P, G = H.my, H.S, H.cfg, H.till, H.people, H.goods
  my.hold = type(my.hold) == "table" and my.hold or {}      -- key -> the day it may be fetched
  local LIST, CLASSES = {}, {}
  for line in (vh.read_file("guns.txt") or ""):gmatch("[^\r\n]+") do
    local hash, name, class, price, box = line:match("^(0x%x+) | (.-) | (.-) | (%d+) | (%d+)$")
    if hash then
      if not CLASSES[class] then CLASSES[class] = true; CLASSES[#CLASSES + 1] = class end
      LIST[#LIST + 1] = {key = math.tointeger(tonumber(hash)), id = hash, name = name, class = class, price = tonumber(price), box = tonumber(box)}
    end
  end
  W.list = LIST
  local law, lawAt = {}, -1e9
  vh.on("gun_law", function(_, v) if type(v) == "table" then law, lawAt = v, vh.ticks() end end)
  local function known() return H.fresh(lawAt, 60000) end
  local function has(g) local p = S.me() return p and H.n("WEAPON::HAS_PED_GOT_WEAPON", p, g.key, 0, false) or false end
  W.has = has
  local function used(v, g) return g.box > 0 and H.mix(v.place.key, S.day(), g.id, "used") % 9 == 0 end      -- one or two a day
  local function price(v, g)
    local p = G.price(g.price, "gun", v.place) * P.factor(v)
    return math.max(1, math.floor((used(v, g) and p * 0.6 or p) + 0.5)), used(v, g) and math.floor(p + 0.5) or nil
  end
  function W.lock(v, g)
    if g.box > 0 and known() and type(law.ban) == "table" then return "You are not allowed to buy a gun" .. (tonumber(law.ban.left) and " for " .. law.ban.left .. " more days" or "") .. (law.ban.why and ": " .. tostring(law.ban.why) or "") end
    local day = my.hold[g.id]
    if day and day > S.day() then return "It is put aside for you. Come back in " .. day - S.day() .. " days" end
    if v.no and v.no[g.id] then return v.no[g.id] end
    if has(g) == true then return "You have one already" end
    if g.box > 0 and cfg.enough and (tonumber(P.body().drunk) or 0) >= 0.4 then return "Not while you have been drinking" end
  end
  local asked                                     -- {v, g, at, sum}: waiting for the law
  local WORDS = {none = "No permit", applied = "Applied for", valid = "Valid", rests = "Rests", expired = "Run out"}
  local function sell(v, g, sum)
    local why = T.pay{sum = sum, what = g.name, kind = "shop", how = v.how, done = function(ok, no)
      v.paying = nil
      if not ok then return P.broke(v, no) end
      my.hold[g.id] = nil
      local me = S.me()
      local got = me and vh.has("give_weapon") and vh.give_weapon(me, g.key)
      if got == false or not me or got == nil then
        H.log("%s not given", g.name)
        T.back(sum, "Not handed over: " .. g.name)
        return H.tell("I can't hand it over. You get your money back", "bad")
      end
      v.receipt = {title = v.place.name, lines = {{text = g.name, right = H.money(sum)}}, total = H.money(sum)}
      P.bought(v, sum)
      vh.note{kind = "receipt", title = v.place.name, text = g.name, amount = "- " .. H.money(sum)}
      H.refresh()
      vh.after(3000, function()
        if S.me() ~= me or has(g) ~= false then return end      -- it is there, or it cannot be told
        H.log("%s was paid and is not there: %d dollars back", g.name, sum)
        T.back(sum, "Not handed over: " .. g.name)
      end)
      return {gun = g.key}
    end}
    if why then v.paying = nil; return P.broke(v, why) end
    if v.paying then H.tell("The card is being checked ...") end
  end
  function W.buy(v, g)
    if v.paying or asked then return end
    local why = W.lock(v, g)
    if why then return H.tell(why, "bad") end
    local sum = price(v, g)
    why = T.why(sum, v.how)
    if why then return P.broke(v, why) end
    v.paying = true
    local this = {v = v, g = g, sum = sum}
    asked = this
    H.tell(g.box > 0 and "Let me check your papers ..." or "One moment ...")
    vh.emit("gun_buy", {key = g.key, name = g.name, class = g.class, price = sum, from = H.ID})
    vh.after(1000, function() if asked == this then asked = nil; if H.visit == v then sell(v, g, sum) else v.paying = nil end end end)      -- nobody minds
  end
  vh.on("gun_buy_answer", function(_, a)
    local q = asked
    if not q or type(a) ~= "table" or a.key ~= q.g.key then return end
    asked = nil
    if H.visit ~= q.v then q.v.paying = nil return end      -- you have left: nothing is bought
    if a.ok then
      if (tonumber(a.wait) or 0) > 0 then vh.notify(q.g.name .. ": it is yours, but not released yet. Leave it at home until then") end
      return sell(q.v, q.g, q.sum)
    end
    q.v.paying = nil
    local wait = math.floor(tonumber(a.wait) or 0)
    local text = tostring(a.why or "Your papers are not in order")
    if wait > 0 then
      my.hold[q.g.id] = S.day() + wait
      S.date("gun-" .. q.g.id, "Fetch the " .. q.g.name .. " at " .. q.v.place.name, S.day() + wait, 12, q.v.place)
      H.save()
      text = text .. ". I put it aside, come back in " .. wait .. " days"
    else q.v.no = q.v.no or {}; q.v.no[q.g.id] = text end
    H.log("%s refused: %s", q.g.name, text)
    H.tell(text, "bad")
  end)

  -- ---------------------------------------------------------------- ammunition
  local ADD = 0xBC9403C8                           -- ITEM_ADD_REASON
  local BOX = {Pistol = 50, Revolver = 24, Shotgun = 20, ["Tactical Rifle"] = 40, ["Sniper Rifle"] = 10, ["Assault Rifle"] = 60}
  local function ammo(g)                           -- the kind of ammunition it takes, and how much of it you carry
    local p = S.me()
    local kind = p and H.n("WEAPON::GET_PED_AMMO_TYPE_FROM_WEAPON", p, g.key)
    if not kind or kind == 0 then return end
    return kind, tonumber((H.n("WEAPON::GET_PED_AMMO_BY_TYPE", p, kind)))
  end
  function W.box(v, g)
    if v.paying then return end
    local kind, before = ammo(g)
    if not kind or not before then return H.tell("I have none for that one", "bad") end
    if known() and type(law.ban) == "table" then return H.tell("Not while you are banned from buying guns", "bad") end
    local n, sum = BOX[g.class] or 20, math.max(1, math.floor(G.price(g.box, "gun", v.place) * P.factor(v) + 0.5))
    v.paying = true
    local why = T.pay{sum = sum, what = "ammunition", kind = "shop", how = v.how, done = function(ok, no)
      v.paying = nil
      if not ok then return P.broke(v, no) end
      local me = S.me()
      local _, now = ammo(g)
      before = now or before
      if me then H.n("WEAPON::SET_PED_AMMO_BY_TYPE", me, kind, math.floor(before) + n, ADD) end
      P.bought(v, sum)
      H.refresh()
      vh.after(700, function()
        local _, after = ammo(g)
        H.log("ammunition for %s: %s before, %s after, %d bought", g.name, tostring(before), tostring(after), n)
        if after and after <= before then         -- a full pocket, or the game does not take it this way
          T.back(sum, "Ammunition not handed over")
          H.tell("You can't carry more of these. Money back", "bad")
        elseif after and after < before + n then   -- a part of the box
          T.back(math.max(1, math.floor(sum * (before + n - after) / n + 0.5)), "Ammunition not handed over")
          H.tell("Only " .. math.floor(after - before) .. " of them fit. The rest is paid back")
        end
      end)
      return {ammo = kind, count = math.floor(before) + 1}
    end}
    if why then v.paying = nil; return P.broke(v, why) end
  end

  -- ---------------------------------------------------------------- the page
  local k = H.BY.gun
  local function bars(g, mine)                    -- only what the game says
    local me = S.me()
    local a = me and tonumber((H.n("WEAPON::GET_MAX_AMMO_IN_CLIP", me, g.key)))
    local b = me and mine and tonumber((H.n("WEAPON::GET_MAX_AMMO_IN_CLIP", me, mine.key)))
    if not a or a <= 0 or a > 500 then return end
    return {{"Magazine", H.clamp(a / 60, 0, 1), b and b > 0 and H.clamp(b / 60, 0, 1) or nil}}
  end
  function k.enter(v) vh.emit("gun_law_ask", {from = H.ID}) v.no = {} end
  function k.view(v, path)
    local p = {title = v.place.name, groups = {}}
    local at = path:match("^g(%d+)$")
    at = at and CLASSES[tonumber(at)]
    for i, c in ipairs(CLASSES) do p.groups[i] = {text = c, open = "g" .. i, on = c == at} end
    p.groups[#p.groups + 1] = {text = "Ammunition", open = "ammo", on = path == "ammo"}
    if at then
      local mine
      for _, g in ipairs(LIST) do if g.class == at and not mine and has(g) == true then mine = g end end
      for _, g in ipairs(LIST) do
        if g.class == at then
          local lock = W.lock(v, g)
          local sum, new = price(v, g)
          p[#p + 1] = {text = g.name, picture = g.key, price = sum, old_price = new, tag = new and "Used" or has(g) == true and "Yours" or nil, lock = lock, why = lock or T.why(sum, v.how), bars = g.box > 0 and bars(g, mine) or nil,
            sub = new and "Second hand, checked and clean" or nil, confirm = "Buy the " .. g.name .. " for " .. H.money(sum) .. "?", on = function() W.buy(v, g) end}
        end
      end
      return p
    end
    if path == "ammo" then
      for _, g in ipairs(LIST) do
        if g.box > 0 and has(g) == true then
          local _, c = ammo(g)
          local sum = math.max(1, math.floor(G.price(g.box, "gun", v.place) * P.factor(v) + 0.5))
          p[#p + 1] = {kind = "button", text = "For the " .. g.name, sub = (BOX[g.class] or 20) .. " rounds" .. (c and ", you carry " .. math.floor(c) or ""), right = H.money(sum), why = c == nil and "I have none for that one" or T.why(sum, v.how), on = function() W.box(v, g) end}
        end
      end
      if #p == 0 then p[1] = {kind = "text", text = "Ammunition is sold for the guns you carry. You have none of these."} end
      return p
    end
    if known() then
      local c = type(law.classes) == "table" and law.classes or {}
      local fields = {}
      for _, x in ipairs({{"own", "Own"}, {"carry", "Carry"}, {"hunting", "Hunting"}, {"guard", "Guard"}, {"collector", "Collector"}}) do if WORDS[c[x[1]]] then fields[#fields + 1] = {x[2], WORDS[c[x[1]]]} end end
      if #fields > 0 then p[#p + 1] = {kind = "card", text = "Your papers", fields = fields} end
      if type(law.ban) == "table" then p[#p + 1] = {kind = "text", tone = "bad", text = W.lock(v, LIST[1]) or ""} end
    end
    for _, g in ipairs(LIST) do
      if used(v, g) and #p < 6 then
        local sum, new = price(v, g)
        p[#p + 1] = {text = g.name, sub = "Second hand, " .. g.class, picture = g.key, price = sum, old_price = new, tag = "Used", lock = W.lock(v, g), why = W.lock(v, g) or T.why(sum, v.how), confirm = "Buy the " .. g.name .. " for " .. H.money(sum) .. "?", on = function() W.buy(v, g) end}
      end
    end
    p[#p + 1] = {kind = "section", text = "In the case"}
    for i, c in ipairs(CLASSES) do p[#p + 1] = {text = c, open = "g" .. i} end
    p[#p + 1] = {text = "Ammunition", open = "ammo"}
    p[#p + 1] = {kind = "text", tone = "quiet", text = "Sights, barrels and grips: the weapon workshop of the menu fits them."}
    p[#p + 1] = T.ways(v)
    p[#p + 1] = P.talkRow(v)
    return p
  end
  function k.special(v) for _, g in ipairs(LIST) do if used(v, g) then return "Somebody brought in a " .. g.name .. ". Used, but good. " .. H.money((price(v, g))) .. "." end end end
  return W
end
