-- The pages of the hall. Each one draws its table with draw.lua and says what can be pressed: a field with `spot` lies on the stage, one
-- without stands in the bar under it, one with `rail` in the strip at the left. What a press does is in main.lua and play.lua.
return function(G, D, P, C, R, PEOPLE)
  local V = {}
  local money, cfg = G.money, G.look
  -- Everybody looks the same each time: clothes, skin, and the number the drawing takes the hair from (odd: long)
  local LOOKS = {Rosa = {0xB0436A, 0xC98F6B, 3}, Walt = {0x3A4A5C, 0xF0C8A6, 2}, Inez = {0xC77416, 0x8D5B3E, 7}, Duke = {0x2F6B4F, 0x6B4230, 4}, Pearl = {0x7B2D8B, 0x8D5B3E, 3},
    Hank = {0x15406E, 0xE8B58F, 6}, Mabel = {0x2F6B4F, 0xF0C8A6, 5}, Cruz = {0x8E1B2D, 0xC98F6B, 8}, Otto = {0x3A4A5C, 0xF0C8A6, 2}, Celeste = {0xB0436A, 0xC98F6B, 1}, ["Big Lenny"] = {0xC77416, 0xE8B58F, 4}}
  local SPOTS = {{250, 430}, {480, 505}, {1040, 505}, {1270, 430}}
  local function felt() return D.FELTS[math.min(cfg.felt, #D.FELTS)][2] end

  -- ---------------------------------------------------------------- what every page has
  local TABS = {{"lobby", "Lobby"}, {"cards", "Blackjack"}, {"wheel", "Roulette"}, {"slots", "Slots"}, {"poker", "Poker"}, {"games", "Games"}}
  local function leaf(tab, title, sub)
    local my, b = G.my(), G.shown()
    local p = {title = title or "VINCØ Casino", sub = sub, right = "Chips " .. money(G.shown().chips), groups = {}}
    for i, t in ipairs(TABS) do p.groups[i] = {id = t[1], text = t[2], open = t[1], chosen = t[1] == tab} end
    p.rail = {title = "VINCØ Casino", sub = "Level " .. b.level.n .. ": " .. b.level.name, sign = "crown", lines = {
      {text = "All visits", right = (b.net < 0 and "-" or "") .. money(math.abs(b.net)), count = b.net > 0 and 1 or 0},
      {text = "Visits", right = tostring(my.visits or 0)},
      {text = "Rounds won", right = b.rounds > 0 and b.won * 100 // b.rounds .. " %" or "-"},
      {text = "Longest streak", right = tostring(b.best)},
      {text = "Left for tonight", right = money(b.left)}}}
    local busy = G.busy()
    p[#p + 1] = {text = "Cash desk", open = "desk", rail = true}
    p[#p + 1] = {text = "Messages", open = "messages", rail = true, right = b.notes > 0 and tostring(b.notes) or nil}
    p[#p + 1] = {text = "Your numbers", open = "stats", rail = true}
    p[#p + 1] = {text = "The odds", open = "odds", rail = true}
    p[#p + 1] = {text = "Look and speed", open = "look", rail = true}
    return p, busy
  end
  V.leaf = leaf
  local function show(p, s)                       -- the stage, and while something moves on it the one button to see its end
    p.scene = s
    if G.busy() then p[#p + 1] = {text = "Show it now", main = true, on = G.skip} end
    return p
  end
  local function person(s, name, x, y, r, more) local l = LOOKS[name] or LOOKS.Walt; s:person(x, y, r, l[1], l[2], l[3], more) end
  local function stakes(p, list, key, note)       -- the chips to choose from, in the bar
    for _, sum in ipairs(list) do p[#p + 1] = {text = money(sum), sub = note and note(sum) or nil, tone = P.stake[key] == sum and "good" or nil, on = function() P.stake[key] = sum end} end
  end
  local function main(p, text, sub, why, on)     -- the large button; without a single chip it leads to the desk
    if why and G.shown().chips == 0 and not G.isShut() then p[#p + 1] = {text = "To the cash desk", sub = "You have no chips", main = true, open = "desk"}
    else p[#p + 1] = {text = text, sub = sub, main = true, why = why, on = on} end
  end
  local function bubble(s, x, y, w, words, colour)
    s:box(x, y, w, 84, 16, 0x16212B) s:ring(x, y, w, 84, 16, D.LINE, 1.5)
    s:put("text", {text = words, x = x + 18, y = y + 24, w = w - 34, h = 80, size = 18, colour = colour or D.PALE})
  end
  local function dealer(s, x, y, r) s:person(x, y, r, 0x151B20, 0xC98F6B, 3, {suit = 1}) end

  -- ---------------------------------------------------------------- the lobby
  function V.lobby()
    local p = leaf("lobby", nil, "Limit for today: " .. money(G.limit()) .. ", still open: " .. money(G.left()))
    local s = D.room(G.anim())
    s:head("crown", "Good evening", G.spoken())
    local tiles = {
      {"cards", "Blackjack", "Three tables, $10 to $1,000", function(x, y) s:disc(x, y + 14, 230, 116, 0x8A5A2B) s:disc(x, y + 12, 214, 102, felt()) s:card(x - 34, y - 6, 58, 1, 1, {turn = -10}) s:card(x + 22, y - 2, 58, 13, 2, {turn = 8}) s:chips(x + 78, y + 34, 18, 0xC02739, 4) end},
      {"wheel", "Roulette", "One zero, $5 to $1,000 a spin", function(x, y) local parts = {} for i = 1, 24 do parts[i] = {text = "", colour = i == 1 and 0x1F8A5B or i % 2 == 0 and 0xC02739 or 0x151C22} end s:put("wheel", {x = x, y = y, r = 82, inner = 34, size = 8, parts = parts, turn = 15}) end},
      {"slots", "Slots", "Three machines, $5 to $100", function(x, y) s:box(x - 92, y - 66, 184, 132, 16, 0x7B2D8B, {to = 0x2B1238}) s:ring(x - 92, y - 66, 184, 132, 16, D.GOLD, 3) for i = -1, 1 do s:box(x + i * 56 - 25, y - 34, 50, 78, 6, 0xF6F3EA) s:sign("seven", x + i * 56, y + 5, 25) end s:glow(x, y - 52, 160, 20, D.GOLD, {pulse = 1400}) end},
      {"poker", "Poker", "Hold'em and video poker", function(x, y) for i, c in ipairs({{10, 2}, {11, 2}, {12, 2}, {13, 2}, {1, 2}}) do s:card(x - 72 + (i - 1) * 36, y + math.abs(i - 3) * 6, 56, c[1], c[2], {turn = (i - 3) * 9}) end s:chips(x - 60, y + 56, 20, 0x2458B8, 5) s:chips(x + 58, y + 56, 20, 0x1C2430, 3) end},
      {"games", "Games", "Dice, ladder, coin, cards, wheel", function(x, y) s:put("dice", {x = x - 40, y = y - 8, w = 74, value = 5, colour = 0xFAFAF5, turn = -12}) s:put("dice", {x = x + 46, y = y + 22, w = 74, value = 6, colour = 0xD7263D, to = 0xFFFFFF, turn = 16}) s:sign("star", x + 40, y - 52, 26, {pulse = 2200}) end},
    }
    for i, t in ipairs(tiles) do
      local x = 24 + (i - 1) * 296
      s:box(x, 108, 282, 296, 20, 0x15202A, {to = 0x0D151C}) s:ring(x, 108, 282, 296, 20, D.LINE, 1.5)
      s:glow(x + 141, 214, 250, 170, D.MINT, {alpha = 0.35})
      t[4](x + 141, 214)
      s:mid(t[2], x + 141, 338, 28) s:mid(t[3], x + 141, 372, 17, D.QUIET)
      p[#p + 1] = {text = t[2], sub = t[3], spot = {x = x, y = 108, w = 282, h = 296}, bare = true, open = t[1]}
    end
    -- the house gives a little, once a night
    local taken = G.gift()
    s:box(24, 424, 578, 130, 20, 0x2A1A33, {to = 0x15101C}) s:ring(24, 424, 578, 130, 20, 0x5B3A6E, 1.5) s:sign("gift", 88, 488, 38, not taken and {pulse = 2600} or {alpha = 0.4})
    s:text("On the house", 148, 468, 26) s:text(taken and "You had it tonight. Until tomorrow" or "Ten dollars in chips, once a night", 148, 504, 18, D.QUIET)
    p[#p + 1] = {text = "Take it", spot = {x = 440, y = 462, w = 142, h = 54}, why = taken, on = G.takeGift}
    -- the level: how often you were at a table, nothing you could buy
    local l = G.level()
    s:box(24, 570, 578, 130, 20, 0x15202A, {to = 0x0D151C}) s:ring(24, 570, 578, 130, 20, D.LINE, 1.5) s:sign("star", 88, 634, 38)
    s:text(l.name, 148, 608, 26) s:text(l.next and l.next - l.rounds .. " rounds to the next level" or "Nobody stands above you", 148, 640, 18, D.QUIET)
    s:box(148, 664, 430, 12, 6, 0x293646) if l.part > 0.02 then s:box(148, 664, 430 * l.part, 12, 6, D.MINT) end
    -- the people at the bar
    s:box(620, 424, 876, 276, 20, 0x15202A, {to = 0x0D151C}) s:ring(620, 424, 876, 276, 20, D.LINE, 1.5) s:text("At the bar", 648, 456, 24)
    s:box(640, 622, 836, 10, 5, 0x8A5A2B)
    local n = 0
    for i, g in ipairs(PEOPLE.guests) do
      local k = G.my().guests[g.id]
      if not (k and k.gone) then
        n = n + 1
        local x = 770 + (n - 1) * 288
        person(s, g.name, x, 562, 60) s:box(x - 90, 624, 180, 4, 2, 0x5B3414)
        s:mid(g.name, x, 650, 21) s:mid(g.sub, x, 677, 15, D.QUIET, {w = 270})
        if G.guestNew(g) then s:box(x + 34, 488, 62, 28, 14, D.MINT) s:mid("New", x + 65, 502, 17, 0x06231C) end
        p[#p + 1] = {text = g.name, sub = g.sub, spot = {x = x - 134, y = 476, w = 268, h = 216}, bare = true, open = "guest/" .. g.id}
      end
    end
    if n == 0 then s:mid("They have all moved on.", 1058, 562, 22, D.QUIET) end
    local shut = G.isShut()
    p[#p + 1] = {text = "Stop for today", why = shut and "The door is closed already" or nil, confirm = "No more games until tomorrow, for both of you?", on = function() G.shut(1) end}
    p[#p + 1] = {text = "Stop for seven days", danger = true, why = shut and G.shutFor() > 1 and "The door is closed already" or nil, confirm = "Seven days without games, for both of you? Nobody can open the door earlier.", on = function() G.shut(7) end}
    return show(p, s)
  end

  -- ---------------------------------------------------------------- blackjack
  V.TABLES = {{name = "Table 1", stakes = {10, 20, 50, 100}, others = 3}, {name = "Table 2", stakes = {25, 50, 100, 250}, others = 2}, {name = "Table 3", stakes = {100, 250, 500, 1000}, others = 1}}
  local HOW = {won = "Won", lost = "Lost", push = "Even", bust = "Over 21", blackjack = "Blackjack"}
  local function suitOf(t, seat, i, rank) return ((t.seed or 1) * 7 + seat * 5 + i * 3 + rank * 2) % 4 + 1 end
  -- When each card comes: in the order they are dealt. Cards that lay there before the last press lie still.
  function V.cardTimes(t, seen)
    local at, k = {}, 0
    local function add(key, more) at[key] = 120 + k * 230; k = k + (more or 1) end
    if not seen then
      for r = 1, 2 do add("1:" .. r) for i in ipairs(t.others or {}) do add("o" .. i .. ":" .. r) end add("d:" .. r) end
    end
    for h, o in ipairs(t.hands) do for i = 1, #o.cards do local key = h .. ":" .. i; if not at[key] and not (seen and seen[key]) then add(key) end end end
    if t.phase == "over" then
      for n, o in ipairs(t.others or {}) do for i = 3, #o.cards do add("o" .. n .. ":" .. i) end end
      at.flip = 120 + k * 230; k = k + 2
      for i = 3, #t.dealer do add("d:" .. i, 1.6) end
    end
    return at, 120 + k * 230 + 420
  end
  function V.cardsSeen(t)
    local seen = {}
    for h, o in ipairs(t.hands) do for i = 1, #o.cards do seen[h .. ":" .. i] = true end end
    return seen
  end
  local function fan(s, t, seat, cards, x, y, w, prefix, times, opt)
    local gap = w * (#cards > 5 and 0.36 or 0.52)
    x = x - gap * (#cards - 1) / 2
    for i, rank in ipairs(cards) do
      local at = times[prefix .. i]
      local more = at and {at = at, ms = 340, from = {x = 1180, y = 236, turn = 90, scale = 0.7}, flip = at + 150} or {}
      if opt and i == 2 then if opt == "down" then more.down, more.flip = true, nil else more.down, more.flip = nil, times.flip; more.early = true end end
      s:card(x + (i - 1) * gap, y, w, rank, suitOf(t, seat, i, rank), more)
    end
    return x + gap * (#cards - 1)
  end
  function V.cards()
    local my = G.my()
    local t, tab = my.hand or G.lastHand(), V.TABLES[P.table or 1]
    local p, busy = leaf("cards", "Blackjack", "The dealer stands on 17. Blackjack pays 3 to 2")
    local anim = G.anim()
    local go = anim.run
    local s = D.room(anim)
    s:head("spade", "Blackjack", "The dealer stands on 17. Blackjack pays 3 to 2")
    dealer(s, 760, 128, 78)
    s:table(felt())
    s:mid("Blackjack pays 3 to 2", 760, 366, 26, D.GOLD, {alpha = 0.75}) s:mid("Insurance pays 2 to 1", 760, 394, 17, D.PALE, {alpha = 0.55})
    s:box(1150, 204, 70, 62, 8, 0x1C2430, {to = 0x0B1014}) s:card(1180, 235, 38, 1, 1, {down = true, turn = 90}) s:ring(1150, 204, 70, 62, 8, D.GOLD, 2)      -- the shoe
    for i, one in ipairs(V.TABLES) do
      local open = my.hand and "After this hand" or nil
      p[#p + 1] = {text = one.name, sub = open == nil and money(one.stakes[1]) .. " to " .. money(one.stakes[#one.stakes]) or nil, tone = i == (P.table or 1) and "good" or nil, why = i ~= (P.table or 1) and open or nil,
        spot = {x = 1010 + (i - 1) * 168, y = 22, w = 158, h = 62}, on = function() if G.my().hand then return false, "Finish this hand first" end P.table = i; P.stake.bj = one.stakes[2]; G.forgetHand() end}
    end
    local times, ends = go and anim.times or {}, go and anim.over or 0
    local seats = t and t.others and #t.others or tab.others
    for i = 1, seats do
      local at, k = SPOTS[({2, 3, 1, 4})[i]], (P.table or 1) * 3 + i + G.day()
      s:disc(at[1], at[2], 128, 96, 0xFFFFFF, {alpha = 0.06}) person(s, P.NAMES[k % #P.NAMES + 1], at[1] - 58, at[2] + 92, 26)
      s:pill(P.NAMES[k % #P.NAMES + 1], at[1] + 22, at[2] + 92)
      if t and t.others then
        local o = t.others[i]
        fan(s, t, 4 + i, o.cards, at[1], at[2], 58, "o" .. i .. ":", times)
        s:money(o.stake, at[1] + 86, at[2] + 26, 15)
        if t.phase == "over" and o.how then s:pill(HOW[o.how], at[1], at[2] - 62, (o.how == "won" or o.how == "blackjack") and 0x1F6B4C or 0x3A2530, {at = ends}) end
      end
    end
    s:ring(640, 418, 240, 176, 26, 0xFFFFFF, 2, {alpha = 0.22})
    if not t then
      s:mid("Place your stake", 760, 506, 24, D.PALE, {alpha = 0.8, pulse = 2400})
    else
      fan(s, t, 9, t.dealer, 760, 270, 84, "d:", times, t.phase == "over" and "up" or "down")
      local own = t.phase == "over"
      s:pill(own and tostring((C.total(t.dealer))) or (C.total({t.dealer[1]})) .. " +", 610, 270, 0x10181E, {at = own and ends or times["d:1"] and times["d:1"] + 320})
      for i, h in ipairs(t.hands) do
        local x = #t.hands == 1 and 760 or i == 1 and 640 or 880
        if #t.hands > 1 and i == t.at and t.phase == "play" then s:glow(x, 506, 260, 240, D.MINT, {pulse = 1500}) end
        local edge = fan(s, t, i, h.cards, x, 506, 92, i .. ":", times)
        local sum, soft = C.total(h.cards)
        local one, drawn = #t.hands == 1, times[i .. ":" .. #h.cards]
        s:pill((soft and sum < 21 and "soft " or "") .. sum, one and edge + 114 or x, one and 460 or 424, sum > 21 and 0x5A1630 or 0x10181E, {at = drawn and drawn + 320})
        s:money(h.stake, x, 616, 24, {ms = go and anim.fresh and 300 or 0, from = go and anim.fresh and {y = 700, alpha = 0} or nil})
        if t.phase == "over" then s:pill(HOW[h.how], one and edge + 114 or x + 78, one and 500 or 616, h.back > h.stake and 0x1F6B4C or h.back == h.stake and 0x2A3948 or 0x5A1630, {at = ends}) end
      end
    end
    bubble(s, 24, 92, 470, "Dana: " .. ((busy and t and t.phase == "over") and "Let us see." or G.spoken()))
    if my.hand and not busy then
      local h = t.hands[t.at]
      if t.phase == "insure" then
        p[#p + 1] = {text = "No insurance", on = function() return G.insure(false) end}
        p[#p + 1] = {text = "Insurance for " .. money(t.stake // 2), why = G.why(t.stake // 2), on = function() return G.insure(true) end}
      else
        p[#p + 1] = {text = "Another card", on = function() return G.act("hit") end}
        p[#p + 1] = {text = "Stand", on = function() return G.act("stand") end}
        if C.can(t, "double") then p[#p + 1] = {text = "Double for " .. money(h.stake), why = G.why(h.stake), on = function() return G.act("double") end} end
        if C.can(t, "split") then p[#p + 1] = {text = "Split for " .. money(h.stake), why = G.why(h.stake), on = function() return G.act("split") end} end
        p[#p + 1] = {text = "What does the book say?", on = G.askBook}
      end
    elseif not busy then
      stakes(p, tab.stakes, "bj")
      main(p, "Deal the cards", money(P.stake.bj), G.why(P.stake.bj), function() return G.deal(P.stake.bj) end)
    end
    if t and t.phase == "over" then s:result(ends, C.staked(t), t.back, #t.hands == 1 and t.hands[1].how == "blackjack" and "Blackjack" or nil, 760, 380) end
    return show(p, s)
  end

  -- ---------------------------------------------------------------- roulette
  V.ORDER = {0, 32, 15, 19, 4, 21, 2, 25, 17, 34, 6, 27, 13, 36, 11, 30, 8, 23, 10, 5, 24, 16, 33, 1, 20, 14, 31, 9, 22, 18, 29, 7, 28, 12, 35, 3, 26}
  V.POCKET = {}
  for i, k in ipairs(V.ORDER) do V.POCKET[k] = i - 1 end
  local INKS = {red = 0xB3202F, black = 0x161D23, green = 0x1F8A5B}
  local WHEEL = {}
  for i, k in ipairs(V.ORDER) do WHEEL[i] = {text = tostring(k), colour = INKS[C.colour(k)]} end
  function V.wheel()
    local r = G.wheel()
    local p, busy = leaf("wheel", "Roulette", "One zero, 37 numbers")
    local anim = G.anim()
    local go = anim.run
    local s = D.room(anim)
    s:head("wheel", "Roulette", "One zero, 37 numbers")
    s:tags({"$5 to $1,000 a spin", "$100 on a number", "The house keeps 2.7 %"}, 1496, 40)
    s:box(14, 104, 1492, 602, 40, 0x8A5A2B, {to = 0x3F2612}) s:box(24, 114, 1472, 582, 32, felt()) s:glow(330, 400, 760, 640, 0xFFFFFF, {alpha = 0.14})
    local spun = r.number ~= nil
    s:put("wheel", {x = 318, y = 404, r = 232, inner = 118, size = 15, raw = true, parts = WHEEL, turn = r.turn, ms = go and 5000 or 0, ball = spun and (r.turn + V.POCKET[r.number] * 360 / 37) % 360 + 360 or nil,
      from = go and {turn = r.from, ball = (r.turn + V.POCKET[r.number] * 360 / 37) % 360 + 360 * 8} or nil})
    if spun then
      local at = go and 5000 or 0
      s:disc(318, 404, 96, 96, INKS[C.colour(r.number)], {at = at, ms = 260, ease = "bounce", from = {scale = 0.2}}) s:mid(tostring(r.number), 318, 404, 46, D.PALE, {at = at})
    end
    -- the last numbers
    if #r.numbers > 0 then s:text("Last numbers", 640, 146, 18, D.QUIET) end
    for i, k in ipairs(r.numbers) do s:box(790 + (i - 1) * 46, 128, 40, 36, 9, INKS[C.colour(k)]) s:mid(tostring(k), 810 + (i - 1) * 46, 146, 19) end
    -- the layout: every field is a bet
    local X, Y, W, H = 700, 186, 58, 78
    local bets, why = r.bets, busy and "The ball is rolling" or nil
    local function field(id, x, y, w, h, text, colour, size)
      local b = C.BET[id]
      s:box(x + 1.5, y + 1.5, w - 3, h - 3, 6, colour or 0x0B3D30) s:ring(x + 1.5, y + 1.5, w - 3, h - 3, 6, 0xD9DED8, 1.5, {alpha = 0.55})
      if text == "red" or text == "black" then s:sign("diamonds", x + w / 2, y + h / 2, 22, {colour = text == "red" and 0xE5383B or 0x11161A}) else s:mid(text, x + w / 2, y + h / 2, size or 22, D.PALE, {raw = b.number ~= nil}) end
      if spun and b.wins(r.number) then s:ring(x + 1.5, y + 1.5, w - 3, h - 3, 6, D.GOLD, 3, {pulse = 1100, at = go and 5100 or 0}) end
      p[#p + 1] = {text = b.number and "Number " .. b.name or b.name, sub = b.pays .. ":1", right = bets[id] and money(bets[id]) or nil, spot = {x = x, y = y, w = w, h = h}, bare = true, why = why, on = function() return G.lay(id) end}
    end
    field("n0", X - W, Y, W, H * 3, "0", INKS.green, 28)
    for k = 1, 36 do field("n" .. k, X + (k - 1) // 3 * W, Y + (2 - (k - 1) % 3) * H, W, H, tostring(k), INKS[C.colour(k)]) end
    for i = 1, 3 do field("column" .. i, X + 12 * W, Y + (3 - i) * H, W, H, "2:1", nil, 17) end
    for i, w in ipairs({"First dozen", "Second dozen", "Third dozen"}) do field("dozen" .. i, X + (i - 1) * 4 * W, Y + 3 * H, 4 * W, 66, w) end
    for i, b in ipairs({{"low", "1 to 18"}, {"even", "Even"}, {"red", "red"}, {"black", "black"}, {"odd", "Odd"}, {"high", "19 to 36"}}) do field(b[1], X + (i - 1) * 2 * W, Y + 3 * H + 66, 2 * W, 66, b[2]) end
    -- the chips lie on top of all fields
    local place = {}
    for _, it in ipairs(p) do if it.spot then place[#place + 1] = it end end
    local names = {}
    for _, b in ipairs(C.BETS) do names[b.number and "Number " .. b.name or b.name] = b.id end
    for _, it in ipairs(place) do
      local id = names[it.text]
      local sum = id and bets[id]
      local low = it.spot.h < 70                  -- in a corner, so that you still read what the field is
      if sum then s:money(sum, it.spot.x + it.spot.w - (low and 17 or 20), low and it.spot.y + 17 or it.spot.y + it.spot.h - 20, low and 15 or 17, {till = go and not C.BET[id].wins(r.number) and 5200 or nil}) end
    end
    s:text(r.all > 0 and "On the table: " .. money(r.all) or "Choose a chip, then a field", 700, 596, 22, D.PALE)
    if r.last then s:result(go and 5100 or 0, r.last.all, r.last.back, nil, 1250, 636, 1050, 648) end
    if not busy then
      for _, c in ipairs({5, 10, 25, 50, 100}) do p[#p + 1] = {text = money(c), tone = c == r.chip and "good" or nil, on = function() G.setChip(c) end} end
      p[#p + 1] = {text = "Take everything back", why = r.all == 0 and "Nothing lies on the table" or nil, on = G.clearBets}
      p[#p + 1] = {text = "Same again", why = not r.again and "There is no last time" or nil, on = G.sameBets}
      main(p, "Spin", r.all > 0 and money(r.all) or nil, r.all == 0 and "Nothing lies on the table" or G.why(r.all), G.spin)
    end
    return show(p, s)
  end

  -- ---------------------------------------------------------------- machines
  local GLOWS = {neon = {0xE5383B, 0x7B2D8B}, vice = {0xFF7A59, 0x7B2D8B}, rush = {0x2C9BE8, 0x15406E}}
  local ROWY = {-1, 0, 1}
  function V.slots()
    local p, busy = leaf("slots", "Slots", "Three machines")
    local anim, last = G.anim(), P.last.slot
    local go = anim.run
    local m = R.MACHINES[P.machine]
    local s = D.room(anim)
    s:head("reels", m.name, m.sub)
    s:tags({#m.lines == 1 and "1 line" or #m.lines .. " lines", string.format("Gives back %.1f %%", R.keeps(m) * 100)}, 1496, 40)
    for i, one in ipairs(R.MACHINES) do             -- the machines to choose from
      local y, c = 104 + (i - 1) * 200, GLOWS[one.id]
      s:box(24, y, 292, 186, 18, c[2], {to = 0x0D151C}) s:ring(24, y, 292, 186, 18, i == P.machine and D.MINT or D.LINE, i == P.machine and 3 or 1.5)
      s:glow(170, y + 76, 240, 130, c[1], {alpha = 0.7, pulse = i == P.machine and 2400 or nil}) s:sign(one.sign, 170, y + 74, 52) s:mid(one.name, 170, y + 156, 24)
      p[#p + 1] = {text = one.name, spot = {x = 24, y = y, w = 292, h = 186}, bare = true, why = busy and i ~= P.machine and "One moment" or nil, on = function() P.machine = i G.calm() end}
    end
    local c = GLOWS[m.id]
    s:box(346, 112, 760, 590, 36, 0x000000, {alpha = 0.5}) s:box(340, 100, 760, 590, 36, c[2], {to = 0x120A18}) s:ring(340, 100, 760, 590, 36, D.GOLD, 4) s:ring(352, 112, 736, 566, 28, c[1], 2, {pulse = 1800})
    -- the window: three reels; what stands out above and below is covered by the machine
    local here = last and last.m == m and last or nil
    for i = 1, 3 do
      local x, stop, was = 400 + (i - 1) * 216, here and here.stops[i] or ({3, 9, 14})[i], here and here.was[i] or nil
      local spins = go and here
      local to = spins and stop - 1 + 20 * (2 + i) or stop - 1
      s:put("reel", {x = x, y = 218, w = 204, h = 330, count = 3, parts = m.reels[i], value = to, ms = spins and 1100 + i * 420 or 0, ease = "both", to = 0x2A1238, from = spins and {reel = was - 1} or nil})
    end
    s:box(340, 104, 760, 114, 30, c[2]) s:box(360, 548, 720, 132, 24, 0x120A18) s:ring(340, 100, 760, 590, 36, D.GOLD, 4)
    s:glow(720, 160, 560, 90, c[1], {pulse = 1600}) s:mid(m.name, 720, 160, 50, D.PALE)
    s:ring(396, 214, 644, 338, 10, D.GOLD, 5)
    for i = 0, 2 do for k = 0, 14 do if (i + k) % 2 == 0 then s:disc(420 + k * 43, 206, 9, 9, D.GOLD, {pulse = 900 + k % 3 * 200}) end end end
    s:line(384, 383, 398, 383, 6, 0xE5383B) s:line(1038, 383, 1052, 383, 6, 0xE5383B)
    if here then
      for n, w in ipairs(here.won) do
        local rows = m.lines[w.line]
        local at = (go and 2450 or 0) + (n - 1) * 60
        for i = 1, w.two and 2 or 3 do
          local x, y = 502 + (i - 1) * 216, 383 + ROWY[rows[i]] * 110
          s:ring(x - 96, y - 50, 192, 100, 14, D.MINT, 4, {at = at, pulse = 700})
          if i < (w.two and 2 or 3) then s:line(x, y, x + 216, 383 + ROWY[rows[i + 1]] * 110, 5, D.MINT, {at = at, alpha = 0.7}) end
        end
      end
    end
    -- the lever goes down with the pull
    s:box(1100, 350, 34, 60, 10, 0x59636B) s:line(1122, 380, 1122, go and 500 or 250, 14, 0xAEB8BE, go and {till = 420} or nil) s:disc(1122, go and 510 or 244, 46, 46, 0xE5383B, go and {till = 420} or nil)
    if go then s:line(1122, 380, 1122, 250, 14, 0xAEB8BE, {at = 420}) s:disc(1122, 244, 46, 46, 0xE5383B, {at = 420, ms = 300, from = {y = 510}}) end
    s:mid("Stake", 470, 586, 18, D.QUIET) s:mid(money(P.lineStake()), 470, 622, 34)
    s:mid("Chips", 720, 586, 18, D.QUIET) s:mid(money(G.shown().chips), 720, 622, 34, D.MINT)
    s:mid("Last win", 970, 586, 18, D.QUIET) if go and here then s:mid("$0", 970, 622, 34, D.GOLD, {till = 2500}) end s:mid(money(here and here.back or 0), 970, 622, 34, D.GOLD, {at = go and here and 2500 or 0})
    -- what it pays
    s:box(1166, 104, 330, 586, 18, 0x15202A, {to = 0x0D151C}) s:ring(1166, 104, 330, 586, 18, D.LINE, 1.5) s:text("It pays", 1190, 136, 24)
    s:right(#m.lines > 1 and "times a line" or "times the stake", 1474, 136, 16, D.QUIET)
    local list = {}
    for sign, k in pairs(m.pays) do list[#list + 1] = {sign, k, 3} end
    for sign, k in pairs(m.two) do list[#list + 1] = {sign, k, 2} end
    table.sort(list, function(a, b) if a[2] ~= b[2] then return a[2] > b[2] end return a[1] < b[1] end)
    for i, l in ipairs(list) do
      local y = 128 + i * 70
      for k = 1, l[3] do s:sign(l[1], 1160 + k * 56, y, 23) end
      s:right(tostring(l[2]), 1474, y, 28, D.GOLD) s:line(1190, y + 35, 1474, y + 35, 1.5, D.LINE)
    end
    if m.wild then s:put("text", {text = "A diamond stands for any sign. Each one doubles what the line pays.", x = 1190, y = 588, w = 284, h = 90, size = 17, colour = D.QUIET}) end
    if here then s:result(go and 2500 or 0, here.stake, here.back, nil, 720, 160, 720, 706) end
    if not busy then
      stakes(p, P.STAKES.slot, "slot")
      main(p, "Spin", money(P.lineStake()), G.why(P.lineStake()), P.pull)
    end
    return show(p, s)
  end

  -- ---------------------------------------------------------------- poker
  local function pokerTabs(p, video)
    p[#p + 1] = {text = "Texas hold'em", tone = not video and "good" or nil, spot = {x = 1130, y = 22, w = 178, h = 52}, on = function() P.video = false G.calm() end}
    p[#p + 1] = {text = "Video poker", tone = video and "good" or nil, spot = {x = 1318, y = 22, w = 178, h = 52}, on = function() P.video = true G.calm() end}
  end
  local SEATS = {{760, 552}, {270, 400}, {760, 232}, {1250, 400}}
  local STREETS = {"Before the flop", "The flop", "The turn", "The river"}
  local function holdem()
    local my = G.my()
    local h = my.poker or P.last.poker
    local p, busy = leaf("poker", "Poker", "Texas hold'em with fixed bets")
    local anim = G.anim()
    local go = anim.run
    local s = D.room(anim)
    s:head("cards", "Texas hold'em", "Fixed bets, three guests, the house takes 5 % of a pot after the flop")
    pokerTabs(p, false)
    s:table(felt(), 90, 150, 1340, 520)
    if not h then
      s:mid("Three seats are taken. One is yours", 760, 400, 30, D.PALE, {alpha = 0.85})
      for i = 2, 4 do person(s, P.NAMES[(G.day() + (i - 1) * 3) % #P.NAMES + 1], SEATS[i][1], SEATS[i][2] - (i == 3 and 40 or 10), 56) end
      for i = 1, 5 do s:ring(548 + (i - 1) * 88, 420, 76, 108, 8, 0xFFFFFF, 2, {alpha = 0.2}) end
    else
      local t = h.t
      local over, first = t.phase == "over", h.from == 0
      local base = first and 900 or 60
      local shown = 0                             -- how many cards of the table lay there before this press
      local when, street = {}, {}
      for n, e in ipairs(t.said) do when[n] = n > h.from and base + (n - h.from - 1) * 520 or nil; if when[n] and not street[e.street] then street[e.street] = when[n] end end
      local ends = go and base + (#t.said - h.from) * 520 or 0
      local oldStreet = h.from > 0 and t.said[h.from].street or 0
      for i, card in ipairs(t.board) do
        local need = i <= 3 and 2 or i == 4 and 3 or 4
        local at = go and need > oldStreet and (street[need] or ends) + (i <= 3 and i * 110 or 0) - 160 or nil
        s:card(586 + (i - 1) * 88, 392, 78, R.rank(card), R.suit(card), at and {at = math.max(0, at), ms = 320, from = {x = 760, y = 200, scale = 0.6}, flip = math.max(0, at) + 160} or nil)
      end
      if #t.board > 0 then ends = ends + 300 end
      s:mid("Pot " .. money(t.pot), 760, 482, 24, D.GOLD, {at = go and ends or 0}) s:mid(STREETS[t.street], 760, 312, 18, D.PALE, {alpha = 0.6})
      s:money(t.pot, 1050, 400, 24, {at = go and ends or 0})
      for i, o in ipairs(t.players) do
        local x, y = SEATS[i][1], SEATS[i][2]
        local won = over and o.won
        if i > 1 then
          person(s, o.name, x, y - (i == 3 and 62 or 74), 46, o.out and {alpha = 0.4} or nil)
          s:pill(o.name, x + (i == 3 and 116 or 0), i == 3 and y - 60 or y - 8, nil)
        end
        local w = i == 1 and 96 or 56
        for k, card in ipairs(o.cards) do
          local cx, cy = x + (k == 1 and -1 or 1) * w * 0.32, i == 1 and y + 18 or i == 3 and y + 20 or y + 56
          local face = i == 1 or t.open and not o.out
          local more = {turn = k == 1 and -5 or 5, alpha = o.out and 0.35 or nil}
          if first and go then more.at, more.ms, more.from = (k - 1) * 440 + i * 100, 300, {x = 760, y = 200, scale = 0.6} end
          if i > 1 then if face then more.early, more.flip = true, go and ends or nil else more.down = true end elseif first and go then more.flip = more.at + 160 end
          s:card(cx, cy, w, R.rank(card), R.suit(card), more)
        end
        if t.button == i then s:disc(x + (i == 1 and 120 or 74), y + (i == 1 and 40 or 30), 28, 28, 0xF6F3EA) s:mid("D", x + (i == 1 and 120 or 74), y + (i == 1 and 40 or 30), 17, 0x151B20, {raw = true}) end
        if t.open and not o.out then s:pill(R.HANDS[o.kind], x + (i == 1 and 190 or i == 3 and 154 or 0), i == 1 and y - 14 or i == 3 and y + 22 or y + 112, won and 0x1F6B4C or 0x10181E, {at = go and ends + 260 or 0}) end
        if won then s:ring(x - (i == 1 and 100 or 70), (i == 1 and y - 58 or i == 3 and y - 26 or y + 8), i == 1 and 200 or 140, i == 1 and 152 or 96, 16, D.GOLD, 4, {at = go and ends + 260 or 0, pulse = 900}) end
      end
      local lastSaid = {}
      for n, e in ipairs(t.said) do lastSaid[e.who] = n end
      for n, e in ipairs(t.said) do if n > h.from or lastSaid[e.who] == n and not over then      -- what they do, one after the other
        local x, y = SEATS[e.who][1] + (e.who == 1 and -200 or e.who == 3 and -150 or 0), e.who == 1 and 560 or e.who == 3 and 172 or 262
        local next_ = nil
        for k = n + 1, #t.said do if t.said[k].who == e.who then next_ = when[k] break end end
        s:pill(P.WORDS[e.what] .. (e.sum and " " .. money(e.sum) or ""), x, y, e.what == "fold" and 0x5A1630 or (e.what == "raise" or e.what == "bet") and 0x7A4A1E or 0x1B2B38, {at = when[n] or 0, till = next_, ms = 200, from = {alpha = 0}})
      end end
      if over then s:result(go and ends + 600 or 0, t.players[1].all, t.back, t.back > t.players[1].all and t.open and R.HANDS[t.players[1].kind] or t.quit and "You folded" or t.back < t.players[1].all and "Another seat takes the pot" or nil, 290, 640) end
    end
    if my.poker and not busy then
      local t = my.poker.t
      local call = R.toCall(t)
      p[#p + 1] = {text = "Fold", danger = true, on = function() return P.poker("fold") end}
      p[#p + 1] = {text = call > 0 and "Call the bet" or "Check", sub = call > 0 and money(call) or nil, on = function() return P.poker("call") end}
      if R.mayRaise(t) then main(p, t.high == 0 and "Bet" or "Raise", money(R.toRaise(t)), nil, function() return P.poker("raise") end) end
    elseif not my.poker and not busy then
      stakes(p, P.STAKES.poker, "poker", function(sum) return "You need " .. money(sum * R.MOST_UNITS) end)
      main(p, "Sit down", "Bets of " .. money(P.stake.poker), G.why(P.stake.poker * R.MOST_UNITS), P.sit)
    end
    return show(p, s)
  end
  local function video()
    local my = G.my()
    local v = my.video or P.last.video
    local p, busy = leaf("poker", "Poker", "Video poker")
    local anim = G.anim()
    local go, s = anim.run, D.room(anim)
    s:head("cards", "Video poker", "Keep what you like, then new cards once. A pair of jacks is the least that pays")
    pokerTabs(p, true)
    s:box(120, 100, 1280, 596, 30, 0x15406E, {to = 0x0A1624}) s:ring(120, 100, 1280, 596, 30, D.GOLD, 4) s:box(150, 126, 1220, 206, 16, 0x08111C)
    local n = 0
    for kind = 10, 2, -1 do                       -- what it pays, the row that won lit up
      local col, row = n % 3, n // 3
      local x, y, lit = 176 + col * 404, 160 + row * 64, v and v.kind == kind and (v.times or 0) > 0
      if lit then s:box(x - 14, y - 26, 392, 52, 10, 0x1F6B4C, {at = go and 900 or 0}) end
      s:text(kind == 2 and "Jacks or better" or R.HANDS[kind], x, y, 22, D.PALE) s:right(money(R.VIDEO[kind] * P.stake.video), x + 364, y, 23, D.GOLD)
      n = n + 1
    end
    for i = 1, 5 do
      local x = 300 + (i - 1) * 230
      if v then
        local card, more = v.cards[i], {}
        if go and (not v.new or v.new[i]) then more = {at = (i - 1) * 120, ms = 280, from = {y = 380, alpha = 0}, flip = (i - 1) * 120 + 160} end
        if my.video and v.held[i] then s:glow(x, 494, 260, 300, D.MINT) end
        s:card(x, 494, 164, R.rank(card), R.suit(card), more)
        if v.held[i] then s:box(x - 56, 622, 112, 38, 19, D.MINT) s:mid("Kept", x, 641, 21, 0x06231C) end
        if my.video then p[#p + 1] = {text = "Card " .. i, sub = "Keep it or not", spot = {x = x - 90, y = 372, w = 180, h = 244}, bare = true, on = function() return P.hold(i) end} end
      else
        s:card(x, 494, 164, 1, 1, {down = true})
      end
    end
    if v and v.back then s:result(go and 1000 or 0, v.stake, v.back, v.back > 0 and R.HANDS[v.kind] or nil, 760, 660, 760, 676) end
    if my.video and not busy then main(p, "Draw", "New cards for the others", nil, P.videoDraw)
    elseif not my.video and not busy then stakes(p, P.STAKES.video, "video") main(p, "Deal the cards", money(P.stake.video), G.why(P.stake.video), P.videoDeal) end
    return show(p, s)
  end
  function V.poker() if P.video then return video() end return holdem() end

  -- ---------------------------------------------------------------- the small games
  local function many(s, x, y) for i, d in ipairs({{-46, 0, 3, -10}, {46, 10, 6, 14}}) do s:put("dice", {x = x + d[1], y = y + d[2], w = 84, value = d[3], colour = i == 1 and 0xFAFAF5 or 0xD7263D, to = i == 2 and 0xFFFFFF or nil, turn = d[4]}) end end
  local SMALL = {{"dice", "Dice duel", "More than the house: double", many}, {"ladder", "Higher or lower", "Step by step, or take the money", "arrows"}, {"coin", "Coin flip", "Heads or tails", "coin"},
    {"ticket", "Scratch card", "Three of a sign", "ticket"}, {"fortune", "Wheel of fortune", "Up to seven times", "wheel"}}
  function V.games()
    local p = leaf("games", "Games", "More than cards")
    local s = D.room(G.anim())
    s:head("star", "Games", "More than cards. Nothing is weighed here either")
    for i, g in ipairs(SMALL) do
      local x, y = 24 + (i - 1) % 3 * 498 + (i > 3 and 249 or 0), 112 + (i - 1) // 3 * 298
      s:box(x, y, 484, 284, 20, 0x15202A, {to = 0x0D151C}) s:ring(x, y, 484, 284, 20, D.LINE, 1.5) s:glow(x + 242, y + 104, 340, 190, i % 2 == 0 and 0xB0436A or D.MINT, {alpha = 0.45})
      if type(g[4]) == "string" then s:sign(g[4], x + 242, y + 102, 68) else g[4](s, x + 242, y + 100) end
      s:mid(g[2], x + 242, y + 210, 28) s:mid(g[3], x + 242, y + 246, 18, D.QUIET)
      p[#p + 1] = {text = g[2], sub = g[3], spot = {x = x, y = y, w = 484, h = 284}, bare = true, open = "games/" .. g[1]}
    end
    return show(p, s)
  end
  local GAME = {}
  local function game(id, tags)
    local g
    for _, one in ipairs(SMALL) do if one[1] == id then g = one end end
    local p, busy = leaf("games", g[2], g[3])
    local anim = G.anim()
    local s = D.room(anim)
    s:head(type(g[4]) == "string" and g[4] or "star", g[2], g[3])
    s:tags(tags, 1496, 40)
    return p, s, busy, P.last[id], anim.run
  end
  function GAME.dice()
    local p, s, busy, r, go = game("dice", {"$10 to $200", "The same: half comes back", "The house keeps 5.6 %"})
    s:table(felt(), 90, 150, 1340, 520)
    s:plate("You", 430, 236, 26, D.PALE) s:plate("The house", 1090, 236, 26, D.PALE) s:plate("against", 760, 400, 24, D.PALE)
    for i = 1, 4 do
      local x, y = ({350, 510, 1010, 1170})[i], ({394, 420, 420, 394})[i]
      local first, at = i < 3, i < 3 and 0 or 350
      s:put("dice", {x = x, y = y, w = 122, value = r and r.dice[i] or i + 1, seed = i * 5, colour = first and 0xFAFAF5 or 0xD7263D, to = not first and 0xFFFFFF or nil, turn = ({-8, 12, -14, 7})[i],
        at = go and at or nil, ms = go and 1000 + i * 60 or nil, early = true, ease = "out", from = go and {x = first and 100 or 1420, y = 620, turn = (first and -1 or 1) * 700} or nil})
    end
    if r then s:plate(tostring(r.you), 430, 546, 52, D.PALE, {at = go and 1100 or 0}) s:plate(tostring(r.house), 1090, 546, 52, D.PALE, {at = go and 1600 or 0}) s:result(go and 1700 or 0, r.stake, r.back, nil, 760, 300) end
    if not busy then stakes(p, P.STAKES.small, "small") main(p, "Roll", money(P.stake.small), G.why(P.stake.small), P.dice) end
    return show(p, s)
  end
  function GAME.coin()
    local p, s, busy, r, go = game("coin", {"$10 to $200", "A win pays 95 cents to the dollar", "The house keeps 2.5 %"})
    s:glow(760, 380, 900, 560, D.GOLD, {alpha = 0.5})
    local function coin(side, more) more = more or {} s:disc(760, 380, 268, 268, 0xB9781A, more) s:disc(760, 380, 244, 244, D.GOLD, more) s:disc(760, 380, 206, 206, 0x7A4A1E, more) s:sign(side == 1 and "crown" or "palm", 760, 380, 78, more) end
    if go and r then
      for i = 0, 11 do                            -- it turns in the air: wide and narrow in turn, the sides change
        local w, a, y = i % 2 == 0 and 244 or 40, i * 120, 380 - math.sin(i / 11 * math.pi) * 190
        s:disc(760, y, w + 20, 264, 0xB9781A, {at = a, till = a + 120}) s:disc(760, y, w, 244, D.GOLD, {at = a, till = a + 120})
        if w > 100 then s:disc(760, y, 206, 206, 0x7A4A1E, {at = a, till = a + 120}) s:sign(i % 4 == 0 and "crown" or "palm", 760, y, 78, {at = a, till = a + 120}) end
      end
      coin(r.side, {at = 1440})
    else coin(r and r.side or 1) end
    s:plate("Heads: the crown", 330, 380, 26, D.PALE, {alpha = r and not go and r.side == 1 and 1 or 0.8}) s:plate("Tails: the palm", 1190, 380, 26, D.PALE, {alpha = r and not go and r.side == 2 and 1 or 0.8})
    if r then s:result(go and 1700 or 0, r.stake, r.back, nil, 760, 604) end
    if not busy then
      stakes(p, P.STAKES.small, "small")
      local why = G.why(P.stake.small)
      local other = r and r.wanted == 2 and 1 or 2   -- the side of the last throw is the large button
      local function side(n) return n == 1 and "The crown" or "The palm", money(P.stake.small), why, function() return P.coin(n) end end
      local text, sub, no, on = side(other)
      p[#p + 1] = {text = text, sub = sub, why = no, on = on}
      main(p, side(3 - other))
    end
    return show(p, s)
  end
  function GAME.ladder()
    local my = G.my()
    local p, s, busy, r, go = game("ladder", {"$10 to $200", "The same card loses", "The house keeps 4 % of a step"})
    local l = my.ladder or r
    s:table(felt(), 90, 150, 1340, 520)
    if l then
      if l.before then s:card(560, 410, 150, l.before, l.beforeSuit, {alpha = 0.6}) end
      s:card(l.before and 800 or 760, 410, 190, l.card, l.suit, go and {ms = 360, from = {x = 1250, y = 240, scale = 0.6}, flip = 260} or nil)
      s:text("Step " .. l.steps, 1060, 330, 24, D.QUIET) s:text(money(l.back or l.sum), 1060, 390, 58, l.back == 0 and D.BAD or D.GOLD, {at = go and 760 or 0})
      if l.back then s:result(go and 850 or 0, l.stake, l.back, l.taken and "Well taken" or nil, 1180, 540) end
    else
      s:card(760, 410, 190, 1, 1, {down = true}) s:mid("Ace is low, king is high", 760, 588, 22, D.PALE, {alpha = 0.7})
    end
    if my.ladder and not busy then
      for _, one in ipairs({{true, "Higher"}, {false, "Lower"}}) do
        local pays = P.ladderPays(one[1])
        p[#p + 1] = {text = one[2], sub = pays and "makes " .. money(pays) or nil, why = not pays and "That cannot be" or nil, on = function() return P.ladderStep(one[1]) end}
      end
      main(p, "Take the money", money(l.sum), nil, P.ladderTake)
    elseif not my.ladder and not busy then stakes(p, P.STAKES.small, "small") main(p, "Turn a card", money(P.stake.small), G.why(P.stake.small), P.ladderStart) end
    return show(p, s)
  end
  function GAME.ticket()
    local my = G.my()
    local p, s, busy, r, go = game("ticket", {"$10 to $200", "Three of a sign win", "Gives back 97 %"})
    local t = my.ticket or r
    s:box(296, 110, 560, 580, 26, 0x7B2D8B, {to = 0x2B1238}) s:ring(296, 110, 560, 580, 26, D.GOLD, 4) s:mid("Three of a sign win", 576, 146, 26, D.GOLD)
    for i = 1, 9 do
      local x, y = 336 + (i - 1) % 3 * 166, 178 + (i - 1) // 3 * 166
      s:box(x, y, 150, 150, 16, 0xF6F3EA, {to = 0xD8D3C6})
      if t then
        local win = t.back and t.times > 0 and t.fields[i] == t.sign
        if t.open[i] then s:sign(t.fields[i], x + 75, y + 75, 50) if win then s:ring(x, y, 150, 150, 16, D.MINT, 6, {pulse = 900}) end end
        if not t.open[i] or go and t.fresh and t.fresh[i] then
          local gone = t.open[i] and {ms = 240, early = true, from = {alpha = 1}, alpha = 0} or nil
          s:box(x, y, 150, 150, 16, 0xAEB8BE, gone and {ms = 240, from = {alpha = 1}, alpha = 0} or {to = 0x6F7B84}) if not gone then s:mid("$", x + 75, y + 75, 60, 0x8B979F) end
        end
        if my.ticket and not t.open[i] then p[#p + 1] = {text = "Field " .. i, spot = {x = x, y = y, w = 150, h = 150}, bare = true, on = function() return P.scratch(i) end} end
      else s:box(x, y, 150, 150, 16, 0xAEB8BE, {to = 0x6F7B84}) end
    end
    s:box(900, 110, 330, 580, 20, 0x15202A, {to = 0x0D151C}) s:ring(900, 110, 330, 580, 20, D.LINE, 1.5) s:text("Three of these", 926, 146, 22)
    for i, one in ipairs(R.TICKETS) do local y = 132 + i * 84 s:sign(one[3], 962, y, 28) s:right(money(one[1] * (t and t.stake or P.stake.small)), 1204, y, 28, D.GOLD) end
    if t and t.back then s:result(go and 600 or 0, t.stake, t.back, nil, 1065, 400, 576, 706) end
    if my.ticket and not busy then main(p, "Scratch everything", nil, nil, function() return P.scratch() end)
    elseif not my.ticket and not busy then stakes(p, P.STAKES.small, "small") main(p, "Buy a card", money(P.stake.small), G.why(P.stake.small), P.ticketBuy) end
    return show(p, s)
  end
  local INK7 = {[0] = 0x1C262E, 0x15406E, 0x5E1A34, [7] = 0xB9781A}
  function GAME.fortune()
    local p, s, busy, r, go = game("fortune", {"$10 to $200", "Twenty fields", "The house keeps 5 %"})
    local parts = {}
    for i, k in ipairs(R.FORTUNE) do parts[i] = {text = k == 0 and "0" or k .. "x", colour = INK7[k]} end
    s:glow(760, 400, 980, 600, D.GOLD, {alpha = 0.4})
    s:put("wheel", {x = 760, y = 412, r = 246, inner = 74, size = 28, raw = true, parts = parts, turn = r and r.turn or 9, ms = go and 4400 or 0, from = go and r and {turn = r.from} or nil})
    s:put("wedge", {x = 760, y = 172, r = 46, a0 = 156, a1 = 204, colour = 0xE5383B, inner = 0}) s:put("wedge", {x = 760, y = 140, r = 64, a0 = 162, a1 = 198, colour = 0xFF6574, inner = 0})
    s:box(40, 172, 420, 88, 16, 0x0B1217, {alpha = 0.8}) s:text("The arrow points to what your stake is worth.", 60, 200, 20, D.QUIET, {w = 380}) s:text("One field pays seven times.", 60, 232, 20, D.QUIET)
    if r then s:plate(r.times .. "x", 1240, 400, 96, r.times > 1 and D.GOOD or D.QUIET, {at = go and 4400 or 0, ms = 300, ease = "bounce", from = {scale = 0.3}, raw = true}) s:result(go and 4500 or 0, r.stake, r.back, nil, 1250, 540) end
    if not busy then stakes(p, P.STAKES.small, "small") main(p, "Turn the wheel", money(P.stake.small), G.why(P.stake.small), P.fortune) end
    return show(p, s)
  end
  V.GAME = GAME
  return V
end
