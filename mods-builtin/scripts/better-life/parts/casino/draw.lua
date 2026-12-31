-- How the hall looks: helpers that put things on the stage of 1520 x 720 (docs/lua-api.md, "The stage of a hall"). No money and no rules here.
return function(K)                               -- K(): how long movements last, 1 as planned, 0 not at all
  local D = {MINT = 0x4FF0C0, GOLD = 0xF7C948, PALE = 0xF2F6FA, QUIET = 0xA9B7C4, GOOD = 0x57E2A5, BAD = 0xFF6574, INK = 0x0B1116, LINE = 0x2A3948}
  D.FELTS = {{"Green", 0x0F5A44}, {"Blue", 0x15406E}, {"Wine", 0x5E1A34}, {"Violet", 0x40245F}, {"Black", 0x20282E}}
  local S = {}
  S.__index = S
  function D.stage(clock) return setmetatable({clock = clock}, S) end
  function S:put(kind, t, more)
    t[1] = kind
    if more then for k, v in pairs(more) do t[k] = v end end
    local k = K()
    if k ~= 1 then for _, f in ipairs({"at", "ms", "flip", "till"}) do if t[f] then t[f] = t[f] * k end end end
    t["until"], t.till = t["until"] or t.till, nil
    self[#self + 1] = t
    return t
  end
  function S:box(x, y, w, h, r, colour, more) return self:put("box", {x = x, y = y, w = w, h = h, r = r, colour = colour}, more) end
  function S:ring(x, y, w, h, r, colour, thick, more) return self:put("ring", {x = x, y = y, w = w, h = h, r = r, colour = colour, thick = thick or 2}, more) end
  function S:disc(x, y, w, h, colour, more) return self:put("disc", {x = x, y = y, w = w, h = h or w, colour = colour}, more) end
  function S:glow(x, y, w, h, colour, more) return self:put("glow", {x = x, y = y, w = w, h = h, colour = colour}, more) end
  function S:line(x, y, x2, y2, thick, colour, more) return self:put("line", {x = x, y = y, x2 = x2, y2 = y2, thick = thick, colour = colour}, more) end
  function S:text(text, x, y, size, colour, more) return self:put("text", {text = text, x = x, y = y, size = size, colour = colour or D.PALE}, more) end
  function S:mid(text, x, y, size, colour, more) local t = self:text(text, x, y, size, colour, more); t.align = "centre"; return t end
  function S:right(text, x, y, size, colour, more) local t = self:text(text, x, y, size, colour, more); t.align = "right"; return t end
  function S:sign(name, x, y, r, more) return self:put("sign", {name = name, x = x, y = y, r = r}, more) end
  function S:chips(x, y, r, colour, count, text, more) return self:put("chip", {x = x, y = y, r = r, colour = colour, count = count, text = text}, more) end
  function S:card(x, y, w, rank, suit, more) return self:put("card", {x = x, y = y, w = w, rank = rank, suit = suit, to = D.back}, more) end
  function S:person(x, y, r, colour, skin, seed, more) return self:put("person", {x = x, y = y, r = r, colour = colour, to = skin, seed = seed}, more) end
  function S:pill(text, x, y, colour, more)       -- its middle; the width is a guess from the letters
    local w = 28 + #text * 10.6
    self:box(x - w / 2, y - 15, w, 30, 15, colour or 0x1B2B38, more)
    return self:mid(text, x, y, 18, D.PALE, more)
  end
  function S:plate(text, x, y, size, colour, more) -- words that lie on the open ground: a dark patch behind them, or the bright beach swallows them
    local w, h, o = #text * size * 0.62 + 34, size * 1.75, {}
    for k, v in pairs(more or {}) do o[k] = v end
    o.alpha, o.raw = 0.8, nil
    self:box(x - w / 2, y - h / 2, w, h, math.min(16, h / 2), 0x0B1217, o)
    return self:mid(text, x, y, size, colour, more)
  end
  function D.chipColour(sum) return sum >= 500 and 0x6B3FA0 or sum >= 100 and 0x1C2430 or sum >= 50 and 0xC77416 or sum >= 25 and 0x1F8A5B or sum >= 10 and 0x2458B8 or 0xC02739 end
  function S:money(sum, x, y, r, more) if sum > 0 then return self:chips(x, y, r, D.chipColour(sum), math.min(6, 1 + sum // 50), (sum >= 1000 and sum % 1000 == 0) and sum // 1000 .. "K" or tostring(sum), more) end end

  function D.room(anim)                           -- the hall behind everything: lamps far away, out of focus
    local s = D.stage(anim.clock)
    s.quiet = anim.quiet
    for i, l in ipairs({{120, 70, 0xC77416}, {330, 40, 0x4FF0C0}, {560, 80, 0xC77416}, {980, 50, 0xB0436A}, {1190, 90, 0xC77416}, {1400, 46, 0x4FF0C0}}) do s:glow(l[1], l[2], 150 + i * 12, 70, l[3], {alpha = 0.5}) end
    return s
  end
  function S:head(sign, title, sub)
    self:box(14, 12, 104 + math.max(#title * 17, #sub * 10.4), 78, 18, 0x0B1217, {alpha = 0.8})
    self:sign(sign, 48, 50, 24)
    self:text(title, 88, 36, 34, D.PALE)
    self:text(sub, 88, 70, 19, D.QUIET, {w = 700})
    return self
  end
  function S:tags(list, x, y)                     -- small facts side by side, from the right
    for i = #list, 1, -1 do
      local w = 30 + #list[i] * 8.6
      x = x - w
      self:box(x, y - 16, w, 32, 10, 0x16212B) self:ring(x, y - 16, w, 32, 10, D.LINE, 1.5) self:mid(list[i], x + w / 2, y, 17, D.QUIET)
      x = x - 10
    end
  end
  function S:table(felt, x, y, w, h)              -- a table from above: wood, a line of gold, the felt with light in its middle
    x, y, w, h = x or 50, y or 168, w or 1420, h or 510
    local r = h / 2
    self:box(x + 6, y + 14, w, h, r, 0x000000, {alpha = 0.45})
    self:box(x, y, w, h, r, 0x8A5A2B, {to = 0x3F2612})
    self:box(x + 20, y + 18, w - 40, h - 36, r - 18, 0xD9A441)
    self:box(x + 23, y + 21, w - 46, h - 42, r - 21, felt)
    self:glow(x + w / 2, y + h * 0.45, w * 0.8, h * 0.8, 0xFFFFFF, {alpha = 0.16})
  end
  -- What a round has brought: loud when you won, one quiet line when not. The box stands at X, Y, beside what won; the line at LX, LY.
  function S:result(at, stake, back, words, x, y, lx, ly)
    x, y, lx, ly = x or 760, y or 380, lx or 760, ly or 698
    local net = back - stake
    if self.quiet then return end                 -- you only look in again: that was told already
    if net > 0 then
      local on, gone = {at = at, till = at + 3400}, at + 3400
      self:glow(x, y, 680, 260, D.MINT, {at = at, till = gone, ms = 260, from = {alpha = 0, scale = 0.4}})
      self:box(x - 230, y - 56, 460, 112, 22, 0x10262A, {at = at, till = gone, ms = 260, ease = "bounce", from = {scale = 0.3}, to = 0x0A1418})
      self:ring(x - 230, y - 56, 460, 112, 22, D.MINT, 3, on)
      self:sign("crown", x - 164, y, 40, {at = at + 80, till = gone, ms = 320, ease = "bounce", from = {scale = 0.1}})
      self:mid(words or "You win", x + 44, y - 28, 24, D.PALE, on)
      self:put("text", {x = x + 44, y = y + 16, size = 50, colour = D.GOOD, align = "centre", value = net, at = at, ms = 800, till = gone, from = {value = 0}})
      self:put("burst", {x = x, y = y - 40, r = 330, count = net >= stake * 5 and 80 or 36, seed = self.clock or 1, at = at, ms = 2600})
      self:mid(words or "You win", lx, ly, 20, D.GOOD, {at = gone})
    else
      self:plate(words or (net == 0 and "Even. Your stake comes back" or "The house takes it"), lx, ly, 20, net == 0 and D.QUIET or D.BAD, {at = at})
    end
  end
  return D
end
