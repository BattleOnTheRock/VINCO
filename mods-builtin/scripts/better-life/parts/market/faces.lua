-- Market apps, the people behind the apps: names, tempers and what they remember of you.
--   the bidders   twelve who come to the auctions of Gavel again and again. Each has a temper, which says how far a word of yours carries
--                 (gavel.lua: ask, bluff, a deal). What you did to them is kept in the store "paddles"
--   the drivers   four who bring what you ordered with Larder, when City services sends somebody
--   the sellers   a reason for each used car, and the right model for the name
-- Nothing here is needed: without room, without spawning and with the setting off it all goes on as text.

return function(vh, H)
  local P = {}
  local S, money = H.S, H.money
  -- bluff: how often they believe you; tells: what they answer when asked what they would give, as a share of the truth; more: what a
  -- bluff seen through makes them add
  P.TEMPERS = {
    cool = {bluff = 0.15, tells = 1.0, more = 0, text = "Keeps cool. Hard to fool, and says what is so."},
    hot = {bluff = 0.45, tells = 1.1, more = 0.05, text = "Hot-headed. Gives up in a rage or bids in one."},
    sly = {bluff = 0.25, tells = 0.7, more = 0.02, text = "Sly. Names far less than is meant."},
    nervous = {bluff = 0.6, tells = 0.95, more = 0, text = "Nervous. A firm word is often enough."},
    proud = {bluff = 0.1, tells = 1.0, more = 0.06, text = "Proud. Tells the truth and never backs down for a word."},
  }
  P.BIDDERS = {
    quill = {"Marta Quill", "nervous"}, boone = {"Harlan Boone", "proud"}, sato = {"Ken Sato", "cool"}, vidal = {"Inez Vidal", "hot"}, pruitt = {"Dale Pruitt", "sly"}, okoro = {"Grace Okoro", "cool"},
    lang = {"Theo Lang", "nervous"}, marsh = {"Bobbie Marsh", "hot"}, castel = {"Rafael Castel", "sly"}, wynn = {"Lorna Wynn", "proud"}, dorsey = {"Pete Dorsey", "nervous"}, zeller = {"Ada Zeller", "sly"},
  }
  P.ORDER = {"quill", "boone", "sato", "vidal", "pruitt", "okoro", "lang", "marsh", "castel", "wynn", "dorsey", "zeller"}
  local mem = vh.store.get("paddles", nil)       -- id -> {met, trust, cold = bluffs that were empty, owe = the lot they left to you}
  if type(mem) ~= "table" then mem = {} end
  P.mem = mem
  function P.save() vh.store.set("paddles", mem) end
  function P.of(id)                              -- what somebody remembers of you
    local m = type(mem[id]) == "table" and mem[id] or {}
    mem[id] = m
    m.met, m.trust, m.cold = tonumber(m.met) or 0, tonumber(m.trust) or 0, tonumber(m.cold) or 0
    return m
  end
  function P.trust(id, by) local m = P.of(id); m.trust = H.clamp(m.trust + by, -4, 4); P.save() return m.trust end
  function P.name(id) return P.BIDDERS[id] and P.BIDDERS[id][1] end
  function P.temper(id) return P.BIDDERS[id] and P.TEMPERS[P.BIDDERS[id][2]] end
  function P.draw(d, count)                      -- that many different ones
    local left, out = {table.unpack(P.ORDER)}, {}
    for i = 1, count do out[i] = table.remove(left, 1 + math.floor(d() * #left)) end
    return out
  end
  function P.knows(id)                           -- one line about somebody, as far as you know them
    local m = P.of(id)
    if m.owe then return "You owe a lot to this one" end
    if m.met == 0 then return "You have never talked" end
    return (m.trust >= 2 and "Likes you. " or m.trust <= -2 and "Cannot stand you. " or "") .. (m.met >= 2 and P.temper(id).text or "You have talked once")
  end

  -- ---------------------------------------------------------------- the drivers of Larder
  local DRIVERS = {"Sam", "Robin", "Jo", "Alex"}
  local DAYS = {"Twelve stops today, and yours is the one with shade.", "A dog on the last stop. I am still faster.", "Everybody orders ice cream at noon and lives an hour away.", "Quiet. I like it quiet."}
  function P.driver(no, tips)                    -- who comes: whoever you were good to comes every other time
    local best
    for _, name in ipairs(DRIVERS) do if (tips[name] or 0) >= 2 and (not best or tips[name] > tips[best]) then best = name end end
    if best and no % 2 == 0 then return best end
    return DRIVERS[no % #DRIVERS + 1]
  end
  function P.hello(name, tips) return (tips[name] or 0) >= 2 and "Hey, good to see you again! Everything is in there, I packed it with care." or (tips[name] or 0) == 1 and "You again, nice. Here is your shopping." or "Here you are, that should be all of it." end
  function P.dayOf(no) return DAYS[no % #DAYS + 1] end

  -- ---------------------------------------------------------------- the sellers of used cars
  local WOMEN = {Marla = true, Gwen = true, Renee = true, Paloma = true, Asha = true, Carmen = true,
    Marisol = true, Teresa = true, Odette = true, Yolanda = true, Pearl = true, Ruth = true}      -- the second line: those of Car trade
  function P.seller(name) return WOMEN[name] and {"a_f_x_aa_genpop_casual_mixed_mid_00", "a_f_y_aa_streetwear_casual_mixed_mid_00"} or {"a_m_y_aa_genpop_casual_mixed_mid_00", "a_m_y_aa_streetwear_casual_mixed_mid_00"} end
  local REASONS = {"We have a second child coming, and it is too small for us now.", "I am moving north and cannot take two cars.", "My brother left it to me. I do not even like driving.", "The bank wants money by the end of the month. That is the truth.",
    "I bought another one last week, and there is one bay in front of the house.", "I work from home now. It only stands about."}
  function P.reason(o) local s = 0 for i = 1, #tostring(o.id) do s = s + tostring(o.id):byte(i) * i end return REASONS[s % #REASONS + 1] end
  function P.pressed(o) return P.reason(o) == REASONS[4] end      -- has to sell: once you know it, the price goes down a little further
  function P.tip(name, sum) return H.book.pay(sum, {kind = "tip", text = "A tip for " .. name, to = name}) end      -- booked like everything else. Answers why not
  H.book.DONE.tip = function(d, ok) if ok then vh.note{kind = "receipt", title = d.to or "Tip", text = "A tip", amount = "- " .. money(d.sum)} end end
  return P
end
