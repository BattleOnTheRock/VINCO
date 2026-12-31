-- Bounty, a price on you: somebody you hurt puts up money, and people come for it. Not the police's money, and nothing you can earn.
-- Jason and Lucia each have a price of their own. The first two come a few hours of the game later at the earliest, then others once a
-- day, also days later, until the time is up, you paid it off, or they got you. Your face is known: other clothes do not help.
--   where it comes from   a violent matter that was seen (the event "offence", from Police Supremacy and others), or a chase of three
--                         stars and more. The same matter counts once
--   the way out           pay it off (poster page), pay the two before you (they leave, and tell nobody for two days), or sit it out
-- In testing: not seen in the game yet. Off until you switch it on.
return function(vh, S, P, whose, H)               -- H: cfg(), log(...), model = names, busy() -> the other price needs the hunters
  local C = {}
  local MOST, FIRST, AGAIN = 10000, 300, 1200     -- dollars; minutes of the game until the first come, and between two visits
  local NAMES = {"a family from the coast", "somebody with money and a long memory", "a man who lost more than his car", "friends of somebody you hurt", "a shop owner"}
  local seen = {}                                 -- matters that were counted
  local mine                                      -- the two on their way are after this price
  local tryAt = 0
  local asked                                     -- the panel with their question: it goes when they do

  local function clean(c)
    if type(c) ~= "table" or type(c.sum) ~= "number" or type(c.since) ~= "number" or type(c.till) ~= "number" then return nil end
    c.next, c.visits, c.by = tonumber(c.next) or c.since, tonumber(c.visits) or 0, tostring(c.by or NAMES[2])
    return c
  end
  local function get() return clean(whose.get("price")) end
  local function put(c) whose.set("price", c or false) end    -- false and not nil: nothing of an older time is taken over again
  function C.is() return get() ~= nil end
  function C.sum() local c = get() return c and c.sum or 0 end
  function C.left() local c = get() return c and math.max(0, math.ceil((c.till - S.minute()) / 1440)) or 0 end
  function C.off() return S.cost(math.floor(C.sum() * 1.2)) end              -- what it costs to be left alone

  function C.add(sum, why)                        -- more on you
    if not H.cfg().price then return false end
    local c, now = get(), S.minute()
    local new = c == nil
    c = c or {sum = 0, since = now, by = NAMES[math.random(#NAMES)], visits = 0, next = now + FIRST + math.random(0, 240)}
    c.sum = math.min(MOST, c.sum + sum)
    c.till = now + H.cfg().days * 1440
    put(c)
    H.log("a price on %s: $%d, because of %s", whose.now() or "you", c.sum, tostring(why))
    if new then
      vh.notify(string.format("Bounty: word is that %s pays $%d for you", c.by, c.sum))
      S.news(string.format("Somebody is said to have put $%d on a head", c.sum), {kind = "crime"})
    else vh.notify(string.format("Bounty: the price on you rises to $%d", c.sum)) end
    return true
  end
  function C.offence(v)                           -- a matter somebody saw
    if type(v) ~= "table" or v.violent ~= true or v.seen == "nobody" or v.own == true then return end      -- own: they began it
    local grade, key = tonumber(v.grade) or 2, tostring(v.id or "")
    if key ~= "" and (seen[key] or 0) >= grade then return end
    local more = grade - (seen[key] or 0)
    seen[key] = grade
    C.add(more * 400 + math.random(0, 6) * 50, tostring(v.what or "violence"))
  end
  function C.chase(stars) if stars >= 3 then C.add(stars * 250, "a chase of " .. stars .. " stars") end end

  local function over(text, how)
    put(nil)
    if mine then mine = nil; P.stop(how) end
    H.log("the price is gone: %s", how)
    if text then vh.notify("Bounty: " .. text) end
  end
  function C.pay()
    if not C.is() then return false end
    local sum = C.off()
    local from = (vh.cash() or 0) >= sum and vh.cash_take or vh.bank_take
    local ok, why = from(sum, "A price on you paid off")
    if not ok then vh.notify("Bounty: not paid - " .. tostring(why)) return false end
    vh.emit("expense", {from = "bounty", what = "a price on you", sum = sum, kind = "dark", t = S.minute()})
    over("they have their money, and nobody looks for you any more", "paid off")
    return true
  end
  function C.died() if mine then over("they got you. Somebody has earned the money", "they got you") end end
  function C.forget() seen = {} if C.is() then over(nil, "forgotten") end end

  -- ---------------------------------------------------------------- they come
  local function later(minutes) local c = get() if c then c.next = S.minute() + minutes put(c) end end
  local function met()
    local u = P.running()
    if not u or not mine then return end
    local c = get()
    if not c then return P.leave(u, "left") end
    local quiet, first = S.cost(math.max(50, math.floor(c.sum * 0.4))), u.people[1]
    local shown = vh.talk{ped = first and first.ped, name = "Bounty hunter", urgent = true, seconds = 20,
      text = c.visits > 1 and string.format("Others came before us, we heard. $%d is still a lot of money.", c.sum) or string.format("You have made somebody angry. $%d angry.", c.sum),
      options = {{id = "pay", text = "Pay them to forget you", right = "$" .. quiet}, {id = "run", text = "Run for it"}, {id = "fight", text = "Fight them", danger = true}},
      on_answer = function(id)
        asked = nil
        if P.running() ~= u or not mine then return end      -- the question of an earlier visit
        if id == "pay" then
          local ok, why = ((vh.cash() or 0) >= quiet and vh.cash_take or vh.bank_take)(quiet, "Bounty hunters")
          if ok then
            vh.emit("expense", {from = "bounty", what = "bounty hunters", sum = quiet, kind = "dark", t = S.minute()})
            later(2 * 1440 + math.random(0, 600))
            H.log("paid $%d, quiet for two days", quiet)
            vh.notify("Bounty: they never saw you. Others will ask in a few days")
            return P.leave(u, "left")
          end
          vh.notify("Bounty: " .. tostring(why) .. ". They do not take promises")
        end
        if id == "run" then return P.back(u) end
        P.fight(u)
      end}
    asked = shown
    if not shown then P.leave(u, "left") end
  end
  function C.come()                               -- from a timer; true: they are on their way
    local c = get()
    if not c then return false end
    local who = whose.now()
    local u, why = P.send{model = H.model, weapon = H.cfg().armed and "weapon_pistol" or nil, arrived = met,
      over = function(how)
        local was = mine
        mine = nil
        if asked then local id = asked asked = nil vh.note_close(id) end
        if was ~= who or whose.now() ~= who or not C.is() then return end
        if how == "beaten" then vh.notify("Bounty: these two have had enough. The price stays") elseif how == "lost" then vh.notify("Bounty: they have lost you, for today") end
        H.log("a visit is over: %s", how)
      end}
    if not u then tryAt = vh.ticks() + 120000 H.log("nobody comes for the price: %s", tostring(why)) return false end
    mine = who
    c.visits = c.visits + 1
    c.next = S.minute() + AGAIN + math.random(0, 480)
    put(c)
    S.called(true)
    H.log("visit %d for $%d", c.visits, c.sum)
    return true
  end
  function C.watch()                              -- every five seconds
    local c = get()
    if not c then return end
    local now = S.minute()
    if now < c.since - 60 then                    -- an older save: all of it moves with the clock
      local by = c.since - now
      c.since, c.till, c.next = now, c.till - by, c.next - by
      put(c)
    end
    if now >= c.till then return over("nobody pays for you any more", "its time is up") end
    if not H.cfg().price or H.busy() or P.running() or now < c.next or vh.ticks() < tryAt or not S.mayHarm(20) then return end
    vh.after(0, C.come)
  end
  whose.turn(function() if mine then mine = nil P.stop("the other one is played") end end)
  function C.running() return mine ~= nil end

  function C.poster()                             -- items for the page
    local c = get()
    if not c then return {} end
    return {{kind = "head", text = "SOMEBODY PAYS FOR YOU"},
      {kind = "card", text = string.format("$%d", c.sum), fields = {{"Put up by", c.by}, {"Days left", tostring(C.left())}, {"Came for it so far", tostring(c.visits)}}},
      {kind = "text", text = "They know your face, so other clothes do not help. Every day somebody else may try."},
      {kind = "button", text = "Pay it off", right = "$" .. C.off(), act = "payoff", confirm = "Pay the money, so that nobody comes any more?"}}
  end
  return C
end
