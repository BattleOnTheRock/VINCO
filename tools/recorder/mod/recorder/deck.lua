-- The panel as a card of glass over the game: Record, Cut (clips and film), Cameras & rides, Settings. Everything on it is drawn here, on the
-- stage of a hall (docs/lua-api.md); what it does lies in main.lua, cameras.lua and drives.lua.
return function(R)
  local cfg = R.cfg
  local W, H = 1260, 470
  local INK, SOFT, DIM, GLOW, CARD, UP, LINE, RED = 0xF2F6FA, 0xC4D0DC, 0x9FB0C0, 0x2EE6DC, 0x101E2A, 0x182B3A, 0x2B6A75, 0xFF6B78
  local first, clip, camera, ride = {clips = 1, film = 1, cameras = 1, rides = 1}, nil, 1, 0      -- what is in view, and what is chosen; ride 0: just driving about
  local S, P                                    -- the things of the stage and the page that is being made

  -- ---- the parts
  local function put(t) S[#S + 1] = t end
  local function item(t, x, y, w, h) t.spot, t.bare = {x = x, y = y, w = w, h = h}, true P[#P + 1] = t end
  local function say(x, y, text, size, colour, align, w, raw) put{"text", x = x, y = y, text = text, size = size or 20, colour = colour or SOFT, align = align, w = w, raw = raw} end
  local function para(x, y, w, text) put{"text", x = x, y = y, w = w, h = 120, text = text, size = 19, colour = SOFT} end
  local function line(x, y, x2, y2, colour, thick) put{"line", x = x, y = y, x2 = x2, y2 = y2, colour = colour or GLOW, thick = thick or 2.4} end
  local function plate(x, y, w, h, lit, r)
    put{"box", x = x, y = y, w = w, h = h, r = r or 12, colour = lit and 0x0F3B44 or CARD}
    put{"ring", x = x, y = y, w = w, h = h, r = r or 12, thick = lit and 2 or 1.5, colour = lit and GLOW or LINE}
  end
  local function field(x, y, label, value, on, why, wide, at)      -- a choice: each click is the next one, left and right go both ways
    at, wide = at or 150, wide or 240
    say(x, y + 24, label, 20, INK, nil, at - 12)
    plate(x + at, y, wide, 48)
    say(x + at + 18, y + 24, value, 20, why and DIM or INK, nil, wide - 60)
    line(x + at + wide - 32, y + 20, x + at + wide - 24, y + 28, why and DIM) line(x + at + wide - 24, y + 28, x + at + wide - 16, y + 20, why and DIM)
    item({kind = "step", text = label, right = value, why = why, on = function(way) on(way < 0 and -1 or 1) R.save() end}, x + at, y, wide, 48)
  end
  local function switch(x, y, w, label, is, fn, why)
    say(x, y + 22, label, 20, INK, nil, w - 74)
    put{"box", x = x + w - 58, y = y + 6, w = 58, h = 32, r = 16, colour = is and 0x159A94 or UP}
    put{"ring", x = x + w - 58, y = y + 6, w = 58, h = 32, r = 16, thick = 1.5, colour = is and GLOW or LINE}
    put{"disc", x = x + w - (is and 16 or 42), y = y + 22, w = 22, h = 22, colour = why and DIM or 0xFFFFFF}
    item({kind = "button", text = label, why = why, on = function() fn(not is) R.save() end}, x, y, w, 44)
  end
  local function slider(x, y, w, label, value, share, on, slide, why)
    say(x, y + 14, label, 20, INK, nil, w - 120) say(x + w, y + 14, value, 20, GLOW, "right")
    local at = math.max(0, math.min(1, share)) * w
    put{"box", x = x, y = y + 37, w = w, h = 6, r = 3, colour = 0x2A3E4D}
    if at > 6 then put{"box", x = x, y = y + 37, w = at, h = 6, r = 3, colour = GLOW} end
    put{"disc", x = x + at, y = y + 40, w = 22, h = 22, colour = 0xFFFFFF} put{"disc", x = x + at, y = y + 40, w = 12, h = 12, colour = 0x159A94}
    item({kind = "step", text = label, right = value, why = why, on = function(way) on(way < 0 and -1 or 1) R.save() end,
      on_slide = function(s) slide(math.max(0, math.min(1, s))) R.save() end}, x, y + 26, w, 28)
  end
  local function button(x, y, w, text, on, o)
    o = o or {}
    local h, main = o.h or 48, o.main and not o.why
    if main then put{"box", x = x, y = y, w = w, h = h, r = 12, colour = 0x5CF2E9, to = 0x1FB9B1} else plate(x, y, w, h, o.lit) end
    if o.danger then put{"ring", x = x, y = y, w = w, h = h, r = 12, thick = 1.5, colour = RED} end
    say(x + w / 2, y + h / 2, text, 20, o.why and DIM or main and 0x04201E or o.danger and RED or INK, "centre", w - 20, o.raw)
    item({kind = "button", text = o.name or text, why = o.why, confirm = o.confirm, danger = o.danger, on = on, open = o.open}, x, y, w, h)
  end
  local function arrow(x, y, way, name, on)      -- to what is not in view
    if not on then return end
    plate(x, y, 40, 56)
    line(x + 20 - way * 5, y + 18, x + 20 + way * 5, y + 28) line(x + 20 + way * 5, y + 28, x + 20 - way * 5, y + 38)
    item({kind = "button", text = name, on = on}, x, y, 40, 56)
  end
  local function chips(list, now)                -- the parts of a tab
    local x = 36
    for _, c in ipairs(list) do
      local on = c[1] == now
      plate(x, 18, 176, 40, on, 20)
      say(x + 88, 38, c[2], 20, on and GLOW or SOFT, "centre", 156)
      item({kind = "button", text = c[2], open = not on and c[1] or nil, on = function() end}, x, 18, 176, 40)
      x = x + 188
    end
    return x
  end
  local function bin(x, y, name, on, confirm)
    put{"line", x = x + 10, y = y + 13, x2 = x + 30, y2 = y + 13, thick = 2, colour = SOFT} line(x + 16, y + 9, x + 24, y + 9, SOFT, 2)
    line(x + 13, y + 13, x + 14, y + 31, SOFT, 2) line(x + 27, y + 13, x + 26, y + 31, SOFT, 2) line(x + 14, y + 31, x + 26, y + 31, SOFT, 2)
    item({kind = "button", text = name, confirm = confirm, danger = confirm and true or nil, on = on}, x, y, 40, 40)
  end
  local function pages(name, count, room) first[name] = math.max(1, math.min(first[name], math.max(1, count - room + 1))) return first[name] end
  local function cleaned(t, most) return (t:gsub("[|%c]", " ")):sub(1, most) end

  -- What the menu keeps of a key is its name or its Windows number: 36 is Home. Another number says nothing to anybody, so it is left away.
  local NAMES = {[8] = "Backspace", [13] = "Enter", [32] = "Space", [33] = "Page up", [34] = "Page down", [35] = "End", [36] = "Home", [45] = "Insert", [46] = "Delete"}
  local function keyName(key)
    local code = math.tointeger(tonumber(key))
    if type(key) == "string" and (not code or #key == 1) then return key end
    if not code or code == 0 then return "" end
    if code >= 112 and code <= 135 then return "F" .. code - 111 end
    if code >= 48 and code <= 57 or code >= 65 and code <= 90 then return string.char(code) end
    if code >= 96 and code <= 105 then return "Num " .. code - 96 end
    return NAMES[code] or ""
  end

  -- ---- Record
  local function record()
    local films, is = R.films(), R.there()
    local why = not films and R.busy() or nil
    put{"glow", x = 190, y = 180, w = 330, h = 330, colour = films and RED or GLOW, alpha = why and 0.25 or 0.9, pulse = films and 1600 or nil}
    put{"disc", x = 190, y = 180, w = 212, h = 212, colour = why and LINE or films and RED or GLOW} put{"disc", x = 190, y = 180, w = 201, h = 201, colour = 0x0B1620}
    put{"disc", x = 190, y = 180, w = 184, h = 184, colour = films and 0x3A1820 or 0x0F3B44}
    if films then put{"box", x = 156, y = 146, w = 68, h = 68, r = 10, colour = RED}
    else put{"shape", x = 190, y = 180, points = {-26, -42, 48, 0, -26, 42}, colour = why and DIM or 0xFFFFFF} end
    item({kind = "button", text = films and "Stop and save" or "Start recording", why = why, on = films and R.stop or R.start}, 84, 74, 212, 212)
    local key = keyName(vh.store.get("key.record", "F9"))
    if key ~= "" then plate(158, 312, 64, 34, false, 8) say(190, 329, key, 19, INK, "centre", 60, true) end
    say(190, 368, films and "Stop and save" or "Start recording", 21, INK, "centre", 300)

    local fixed = films and "Not while it records" or nil
    local function choice(x, y, label, name, list, says)
      field(x, y, label, says[cfg[name]], function(way) cfg[name] = (cfg[name] - 1 + way) % #list + 1 end, fixed)
    end
    choice(400, 50, "Shape", "shape", R.SHAPE, R.SHAPES)
    choice(400, 118, "Size", "height", R.HEIGHT, {"1080p", "1440p", "2160p"})
    choice(400, 186, "Pictures a second", "fps", {30, 60}, {"30", "60"})
    choice(400, 254, "Folder", "folder", R.PLACE, R.PLACE)
    say(550, 322, R.FOR[cfg.shape], 18, DIM, nil, 240)
    if cfg.shape > 1 then switch(400, 346, 390, "The picture follows you", cfg.follow, function(v) cfg.follow = v end, R.followWhy()) end
    line(828, 50, 828, 350, 0x1E4A54, 1.5)
    switch(866, 50, 356, "Sound of the game", cfg.sound, function(v) cfg.sound = v end, fixed)
    switch(866, 118, 356, "Mouse pointer", cfg.pointer, function(v) cfg.pointer = v end, fixed)
    switch(866, 186, 356, "New clips go into the film", cfg.collects, function(v) cfg.collects = v end)
    local last = R.clips()[1]
    if films then                                 -- while it films: the two things you may want then, with their keys
      local function act(y, text, on, id, o)
        button(866, y, 356, text, on, o)
        local k = keyName(vh.store.get("key." .. id, ""))
        if k ~= "" then plate(1144, y + 7, 64, 34, false, 8) say(1176, y + 24, k, 19, INK, "centre", 60, true) end
      end
      act(246, R.rests() and "Go on" or "Pause", R.pause, "pause", {lit = R.rests()})
      act(306, "Mark this moment", R.moment, "moment")
      for i = 1, math.min(12, R.program.moments) do put{"disc", x = 872 + (i - 1) * 16, y = 370, w = 9, h = 9, colour = 0xF2C56B} end
    elseif last then
      put{"image", x = 866, y = 254, w = 160, h = 90, name = R.pictureAt(last, last.length * 0.3), colour = UP}
      put{"ring", x = 866, y = 254, w = 160, h = 90, r = 6, thick = 1.5, colour = LINE}
      say(1044, 278, "Last clip", 18, DIM) say(1044, 304, R.clock(last.length), 21, INK, nil, nil, true)
      item({kind = "button", text = "Last clip", open = "clips/" .. last.id, on = function() end}, 866, 254, 356, 90)
    end
    plate(36, 404, W - 72, 46, false, 10)
    put{"disc", x = 62, y = 427, w = 12, h = 12, colour = films and RED or is and 0x57E2A5 or 0xF2C56B}
    say(80, 427, films and (R.rests() and "Paused" or "Recording") or is and "Ready to record" or "Start vinco-recorder.exe with a double click: it lies in mods\\scripts\\recorder. Leave its window open.", 19, INK, nil, films and W - 460 or is and W - 460 or W - 140)
    if is and R.program.file ~= "" then say(W - 54, 427, R.program.file, 18, DIM, "right", 300, true) end
  end

  -- ---- Cut
  local function cutTabs(now) return chips({{"clips", "Clips"}, {"film", "Film"}}, now) end
  local function clipsPage(id)
    local all = R.clips()
    if id then
      clip = id
      for i, c in ipairs(all) do if c.id == id and (i < first.clips or i > first.clips + 4) then first.clips = i end end
    end
    local c = clip and R.clip(clip) or all[1]
    clip = c and c.id
    local x = cutTabs("clips")
    say(x + 12, 38, #all == 0 and "None yet" or #all .. " in your folder", 19, DIM)
    if not c then
      say(W / 2, 210, "No clip yet", 28, INK, "centre") say(W / 2, 252, "What you record stands here with its picture.", 20, SOFT, "centre")
      return
    end
    local from1 = pages("clips", #all, 5)
    arrow(20, 110, -1, "Clips before", from1 > 1 and function() first.clips = from1 - 5 end)
    arrow(W - 60, 110, 1, "Clips after", from1 + 5 <= #all and function() first.clips = from1 + 5 end)
    for k = 0, 4 do
      local one = all[from1 + k]
      if one then
        local px, on, at = 76 + k * 224, one.id == clip, R.place(one.id)
        put{"image", x = px, y = 76, w = 208, h = 117, name = R.pictureAt(one, one.length * 0.3), colour = UP}
        put{"ring", x = px, y = 76, w = 208, h = 117, r = 6, thick = on and 3 or 1.5, colour = on and GLOW or LINE}
        put{"box", x = px + 136, y = 164, w = 66, h = 24, r = 6, colour = 0x0A131C} say(px + 169, 176, R.clock(one.length), 17, INK, "centre", nil, true)
        if at then put{"box", x = px + 6, y = 82, w = 34, h = 26, r = 6, colour = GLOW} say(px + 23, 95, tostring(at), 18, 0x04201E, "centre", nil, true) end
        say(px + 104, 208, R.when(one.id), 18, on and INK or SOFT, "centre", 208, true)
        item({kind = "button", text = "Clip " .. one.id, on = function() clip = one.id end}, px, 76, 208, 144)
      end
    end
    -- its beginning and its end, over its own pictures
    local from, to, text = R.cutOf(clip)
    local L, len, y = 76, 680, 262
    say(L, 246, "Shorten", 20, INK) say(L + len, 246, R.fine(from) .. " - " .. R.fine(to) .. "   (" .. R.clock(to - from) .. ")", 19, GLOW, "right", 400, true)
    for k = 0, 7 do put{"image", x = L + k * 85, y = y + 4, w = 85, h = 60, name = R.pictureAt(c, (k + 0.5) * c.length / 8), colour = UP} end
    local a, b = L + from / c.length * len, L + to / c.length * len
    if a > L + 1 then put{"box", x = L, y = y + 4, w = a - L, h = 60, r = 0, colour = 0x0A131C, alpha = 0.78} end
    if b < L + len - 1 then put{"box", x = b, y = y + 4, w = L + len - b, h = 60, r = 0, colour = 0x0A131C, alpha = 0.78} end
    put{"ring", x = a, y = y + 2, w = math.max(12, b - a), h = 64, r = 6, thick = 3, colour = GLOW}
    for _, hx in ipairs{a, b} do put{"box", x = hx - 7, y = y - 4, w = 14, h = 76, r = 7, colour = 0xFFFFFF} line(hx, y + 24, hx, y + 44, 0x159A94, 3) end
    for _, m in ipairs(c.moments or {}) do put{"disc", x = L + m / c.length * len, y = y + 2, w = 12, h = 12, colour = 0xF2C56B} end      -- what you marked while it filmed
    local mid = math.max(L + 24, math.min(L + len - 24, (a + b) / 2))
    local function tenth(v) return math.floor(v * 10 + 0.5) / 10 end
    local function begin(v) R.setCut(clip, "from", math.max(0, math.min(to - 0.5, tenth(v)))) end
    local function finish(v) R.setCut(clip, "to", math.max(from + 0.5, math.min(c.length, tenth(v)))) end
    local w1, x2, w2 = mid - L + 14, mid, L + len + 14 - mid
    item({kind = "step", text = "It begins here", on = function(way) begin(from + way * 0.1) end, on_slide = function(s) begin((s * w1 - 14) / len * c.length) end}, L - 14, y - 4, w1, 76)
    item({kind = "step", text = "It ends here", on = function(way) finish(to + way * 0.1) end, on_slide = function(s) finish((x2 + s * w2 - L) / len * c.length) end}, x2, y - 4, w2, 76)
    say(L, 356, "Drag the two marks. With the arrow keys: 0.1 s each.", 18, DIM, nil, len)
    if c.moments and #c.moments > 0 then button(L + len - 260, 394, 260, "To the next moment", function() R.toMoment(clip) end) end
    say(L, 384, c.w .. " x " .. c.h .. "   " .. R.clock(c.length), 18, DIM, nil, nil, true)

    local cx, cw, at = 806, 416, R.place(clip)
    say(cx, 246, "Caption", 20, INK)
    plate(cx, 262, cw, 50)
    say(cx + 18, 287, text ~= "" and text or "Write something", 20, text ~= "" and INK or DIM, nil, cw - 70, text ~= "")
    line(cx + cw - 40, 298, cx + cw - 24, 279, GLOW, 4) line(cx + cw - 44, 303, cx + cw - 40, 298, SOFT, 2)
    local mine = clip
    item({kind = "button", text = "Caption", on = function()
      R.ask("Caption of this clip", text, function(t) R.setCut(mine, "text", cleaned(t, 100)) end, "clips/" .. mine)
    end}, cx, 262, cw, 50)
    if at then
      field(cx, 328, "Its place", at .. " of " .. #cfg.film, function(way)
        local to_ = at + way
        if cfg.film[to_] then cfg.film[at], cfg.film[to_] = cfg.film[to_], mine end
      end, nil, 236, 180)
      button(cx, 394, cw, "Take it out of the film", function() table.remove(cfg.film, at) R.save() end)
    else
      button(cx, 394, cw, "Take it into the film", function() cfg.film[#cfg.film + 1] = mine R.save() end, {main = true, why = #cfg.film >= 40 and "40 clips at most" or nil})
    end
  end
  local function filmPage()
    local sum, one, odd = cfg.title ~= "" and 3 or 0, R.clip(cfg.film[1]), 0
    for _, id in ipairs(cfg.film) do
      local from, to = R.cutOf(id)
      sum = sum + to - from
      if R.shapeOf(R.clip(id)) ~= R.shapeOf(one) then odd = odd + 1 end
    end
    cutTabs("film")
    say(36, 96, "Title", 20, INK)
    plate(186, 72, 350, 48)
    say(204, 96, cfg.title ~= "" and cfg.title or "none", 20, cfg.title ~= "" and INK or DIM, nil, 300, cfg.title ~= "")
    item({kind = "button", text = "Title at the beginning", on = function()
      R.ask("Title of the film", cfg.title, function(t) cfg.title = cleaned(t, 80) R.save() end, "film")
    end}, 186, 72, 350, 48)
    field(36, 140, "Soft change", R.SOFT[cfg.soft] == 0 and "none" or R.SOFT[cfg.soft] .. " s", function(way) cfg.soft = (cfg.soft - 1 + way) % #R.SOFT + 1 end, nil, 350)
    field(36, 208, "Steady picture", R.STEADYS[cfg.steady], function(way) cfg.steady = (cfg.steady - 1 + way) % #R.STEADYS + 1 end, nil, 350)
    say(186, 276, "Takes the shaking out, cuts the edges", 17, DIM, nil, 350)
    if odd > 0 then say(36, 316, odd .. " of another shape than the first will be left out.", 18, 0xF2C56B, nil, 500) end
    local joins = R.program.state == "joins"
    button(36, 350, 500, joins and "The film is being made" or "Make the film", R.make, {main = true, h = 62, why = R.busy() or #cfg.film == 0 and "It has no clip" or nil})
    say(286, 438, "It is saved beside your clips.", 18, DIM, "centre", 500)

    local X, w, rows = 580, 644, 5
    say(X, 38, "In this order", 20, INK) say(X + w, 38, #cfg.film .. " clips, " .. R.clock(sum), 20, GLOW, "right")
    if #cfg.film == 0 then
      plate(X, 72, w, 350)
      say(X + w / 2, 220, "The film is empty", 24, INK, "centre") say(X + w / 2, 258, "Choose a clip under Clips and take it into the film.", 19, SOFT, "centre", w - 40)
      return
    end
    local from1 = pages("film", #cfg.film, rows)
    for k = 0, rows - 1 do
      local i = from1 + k
      local id = cfg.film[i]
      local c = id and R.clip(id)
      if c then
        local y = 66 + k * 70
        local from, to, text = R.cutOf(id)
        plate(X, y, w, 62)
        for _, dx in ipairs{16, 24} do for _, dy in ipairs{22, 31, 40} do put{"disc", x = X + dx, y = y + dy, w = 4, h = 4, colour = DIM} end end
        say(X + 50, y + 31, tostring(i), 21, GLOW, "centre", nil, true)
        put{"image", x = X + 74, y = y + 6, w = 89, h = 50, name = R.pictureAt(c, from), colour = UP}
        say(X + 180, y + 31, text ~= "" and text or R.when(id), 20, INK, nil, w - 330, true)
        say(X + w - 62, y + 31, R.clock(to - from), 20, SOFT, "right", nil, true)
        item({kind = "button", text = "In the film " .. i, open = "clips/" .. id, on = function() end,
          on_move = function(to_) local at, goal = R.place(id), from1 + to_ - 1 if at and cfg.film[goal] then table.remove(cfg.film, at) table.insert(cfg.film, goal, id) R.save() end end}, X, y, w - 54, 62)
        bin(X + w - 48, y + 11, "Take out " .. i, function() local at = R.place(id) if at then table.remove(cfg.film, at) R.save() end end)
      end
    end
    if #cfg.film > 1 then say(X, 438, "Drag a clip to move it", 18, DIM, nil, 400) end
    if from1 > 1 then button(X + w - 220, 420, 48, "<", function() first.film = from1 - rows end, {h = 38, name = "Clips before", raw = true}) end
    if from1 + rows <= #cfg.film then button(X + w - 164, 420, 48, ">", function() first.film = from1 + rows end, {h = 38, name = "Clips after", raw = true}) end
    button(X + w - 108, 420, 108, "Empty it", function() cfg.film = {} R.save() end, {h = 38, name = "Empty the list", confirm = "Take all clips out of the film? The clips stay."})
  end

  -- ---- Cameras & rides
  local function allowed()
    if R.may() then return true end
    say(W / 2, 170, "Needs your permission", 28, INK, "centre")
    para(230, 215, 800, "Cameras and rides use functions of the game, and you have not allowed that yet. In the menu: MODS > Library > Recorder, then switch on: All functions of the game.")
  end
  local function worldTabs(now) return chips({{"cameras", "Cameras"}, {"rides", "Rides"}}, now) end
  local function list(name, count, room, draw)     -- at the left, with arrows when it is longer than its room
    local from1 = pages(name, count, room)
    for k = 0, room - 1 do if from1 + k <= count then draw(from1 + k, 76 + k * 58) end end
    if from1 > 1 then button(36, 76 + room * 58, 60, "<", function() first[name] = from1 - room end, {h = 34, name = "Before", raw = true}) end
    if from1 + room <= count then button(104, 76 + room * 58, 60, ">", function() first[name] = from1 + room end, {h = 34, name = "After", raw = true}) end
  end
  local function row(x, y, w, text, sub, on, press, name)
    plate(x, y, w, 50, on)
    say(x + 18, y + 25, text, 20, on and INK or SOFT, nil, w - 150) say(x + w - 16, y + 25, sub, 18, on and GLOW or DIM, "right", 130)
    item({kind = "button", text = name, on = press}, x, y, w, 50)
  end
  local function camerasPage(want)
    if not allowed() then return end
    local M, all = R.cameras, cfg.cams
    camera = math.max(1, math.min(want or camera, math.max(1, #all)))
    worldTabs("cameras")
    list("cameras", #all, 4, function(i, y)
      local c = all[i]
      row(36, y, 360, c.name, c.on and (c.tele and "zoom" or c.mm .. " mm") or "off", i == camera, function() camera = i end, "Camera no. " .. i)
    end)
    button(36, 356, 360, "Set up a camera", function() R.leave(function() M.place() end) end, {main = #all == 0, why = #all >= 24 and "There is room for 24 cameras" or nil})
    line(432, 76, 432, 446, 0x1E4A54, 1.5)
    local c = all[camera]
    if not c then
      say(828, 180, "None stands yet", 28, INK, "centre")
      para(508, 215, 640, "Set one up at a corner, on a roof, beside the road. Drive past: it wakes, follows you and hands over to the next.")
    else
      say(468, 38, c.name, 24, INK, nil, 500, true)
      slider(468, 76, 350, "Wakes within", c.wake .. " m", (c.wake - 10) / 140, function(way) c.wake = math.max(10, math.min(150, c.wake + way * 5)) end,
        function(s) c.wake = math.floor((10 + s * 140) / 5 + 0.5) * 5 end)
      if c.tele then
        local size = c.size or 9
        slider(468, 146, 350, "Height of the picture at you", size .. " m", (size - 3) / 27, function(way) c.size = math.max(3, math.min(30, size + way)) end,
          function(s) c.size = math.floor(3 + s * 27 + 0.5) end)
      else
        local at, most = 1, #M.LENSES
        for j, mm in ipairs(M.LENSES) do if mm <= c.mm then at = j end end
        slider(468, 146, 350, "Lens", c.mm .. " mm", (at - 1) / (most - 1), function(way) c.mm = M.LENSES[math.max(1, math.min(most, at + way))] end,
          function(s) c.mm = M.LENSES[math.floor(1 + s * (most - 1) + 0.5)] end)
      end
      switch(866, 76, 356, "It films", c.on, function(v) c.on = v end)
      switch(866, 128, 356, "Follows you", c.follow, function(v) c.follow = v end)
      switch(866, 180, 356, "Zooms to keep you as large", c.tele, function(v) c.tele = v end)
      local i = camera
      button(468, 246, 370, "Look through it for 5 seconds", function() M.look(i) end, {main = true})
      button(852, 246, 370, "Put it somewhere else", function() R.leave(function() M.place(i) end) end)
      button(468, 306, 370, "Name", function() R.ask("Name of the camera", c.name, function(t) if t ~= "" then c.name = t:sub(1, 40) R.save() end end, "cameras/" .. i) end)
      button(852, 306, 370, "Take it away", function() M.remove(i) end, {danger = true, confirm = "Take this camera away?"})
    end
    switch(468, 394, 350, "They film when you come near", cfg.camsOn, function(v) cfg.camsOn = v end)
    switch(866, 394, 356, "Show where they stand", cfg.showCams, function(v) cfg.showCams = v end)
  end
  local function route(x, y, w, h, stops)          -- where the stops lie to each other, north at the top
    plate(x, y, w, h)
    if #stops == 0 then return say(x + w / 2, y + h / 2, "No stop yet", 19, DIM, "centre") end
    local a, b, c, d = 1e9, -1e9, 1e9, -1e9
    for _, s in ipairs(stops) do a, b, c, d = math.min(a, s.x), math.max(b, s.x), math.min(c, s.y), math.max(d, s.y) end
    local scale = math.min((w - 60) / math.max(1, b - a), (h - 52) / math.max(1, d - c))
    local function at(s) return x + w / 2 + (s.x - (a + b) / 2) * scale, y + h / 2 - (s.y - (c + d) / 2) * scale end
    for i = 2, #stops do local x1, y1 = at(stops[i - 1]) local x2, y2 = at(stops[i]) line(x1, y1, x2, y2, 0x159A94, 3) end
    for i, s in ipairs(stops) do
      local px, py = at(s)
      put{"disc", x = px, y = py, w = 26, h = 26, colour = GLOW} say(px, py, tostring(i), 17, 0x04201E, "centre", nil, true)
    end
  end
  local function ridesPage(want)
    if not allowed() then return end
    local M, all = R.drives, cfg.rides
    ride = math.max(0, math.min(want or ride, #all))
    local runs = M.running()
    worldTabs("rides")
    list("rides", #all + 1, 4, function(k, y)
      local r = all[k - 1]
      row(36, y, 360, r and r.name or "Drive about for a while", r and #r.stops .. " stops" or cfg.about.minutes .. " min", k - 1 == ride, function() ride = k - 1 end, "Ride no. " .. (k - 1))
    end)
    button(36, 356, 360, "Plan a new one", function()
      local i, why = M.new()
      if not i then return i, why end
      ride, first.rides = i, i
    end, {why = #all >= 20 and "There is room for 20" or nil})
    line(432, 76, 432, 446, 0x1E4A54, 1.5)
    local r = all[ride] or cfg.about
    local own = r ~= cfg.about
    say(468, 38, own and r.name or "Drive about for a while", 24, INK, nil, 420, own)
    if runs then button(980, 18, 242, "End the ride", function() M.stop() end, {danger = true, h = 44})
    else button(980, 18, 242, "Start the ride", function() R.leave(function() M.start(r) end) end, {main = true, h = 44, why = own and #r.stops == 0 and "It needs a stop" or nil}) end
    slider(468, 76, 350, "Pace", M.pace(r.kph), (r.kph - 20) / 140, function(way) r.kph = math.max(20, math.min(160, r.kph + way * 10)) end, function(s) r.kph = math.floor(2 + s * 14 + 0.5) * 10 end)
    switch(468, 142, 350, "Film it", r.film, function(v) r.film = v end)
    if own then
      local i = ride
      switch(468, 190, 350, "Begin again at the end", r.again, function(v) r.again = v end)
      button(468, 246, 170, "Name", function() R.ask("Name of the ride", r.name, function(t) if t ~= "" then r.name = t:sub(1, 40) R.save() end end, "rides/" .. i) end)
      button(648, 246, 170, "Delete", function() table.remove(all, i) ride = i - 1 R.save() end, {danger = true, confirm = "Delete this ride?", name = "Delete this ride"})
      route(866, 76, 356, 150, r.stops)
      button(866, 236, 173, "Mark on the map", function() return M.addMark(r) end, {name = "Add the mark on the map"})
      button(1049, 236, 173, "Where I am", function() return M.addHere(r) end, {name = "Add the place where you are"})
      local last = r.stops[#r.stops]
      if last then
        say(866, 316, #r.stops .. ". " .. last.name, 19, INK, nil, 300, true)
        bin(1182, 296, "Take out the last stop", function() table.remove(r.stops) R.save() end)
      end
    else
      slider(468, 196, 350, "For", r.minutes .. " min", (r.minutes - 1) / 29, function(way) r.minutes = math.max(1, math.min(30, r.minutes + way)) end, function(s) r.minutes = math.floor(1 + s * 29 + 0.5) end)
      para(866, 96, 356, "No goal, as the traffic does. The car drives, you film.")
    end
    line(468, 344, 1222, 344, 0x1E4A54, 1.5)
    switch(468, 362, 350, "Changing views round the car", cfg.views, function(v) cfg.views = v end)
    slider(866, 358, 356, "A new view every", cfg.viewS .. " s", (cfg.viewS - 3) / 27, function(way) cfg.viewS = math.max(3, math.min(30, cfg.viewS + way)) end, function(s) cfg.viewS = math.floor(3 + s * 27 + 0.5) end)
    for k, key in ipairs{"W", "A", "S", "D"} do plate(430 + k * 38, 420, 32, 32, false, 7) say(446 + k * 38, 436, key, 18, INK, "centre", nil, true) end
    say(632, 436, "gives you the wheel back at once", 18, DIM, nil, 580)
  end

  -- ---- Settings
  local function settings()
    local fixed = R.films() and "Not while it records" or nil
    say(36, 38, "The film", 22, GLOW) say(660, 38, "The panel", 22, GLOW)
    line(630, 30, 630, 440, 0x1E4A54, 1.5)
    slider(36, 76, 540, "Bit rate", cfg.mbit == 0 and "By itself" or cfg.mbit .. " Mbit", cfg.mbit / 200, function(way) cfg.mbit = math.max(0, math.min(200, cfg.mbit + way * 10)) end,
      function(s) cfg.mbit = math.floor(s * 20 + 0.5) * 10 end, fixed)
    say(36, 146, "More looks better in fast pictures and needs more room.", 17, DIM, nil, 540)
    field(36, 176, "Encoding", cfg.hevc and "HEVC (H.265)" or "H.264", function() cfg.hevc = not cfg.hevc end, fixed, 300, 240)
    say(36, 238, "HEVC makes smaller files. Not every program can open them.", 17, DIM, nil, 540)
    say(36, 259, "A film in HEVC is lost when the recorder crashes.", 17, DIM, nil, 540)
    slider(36, 286, 540, "White of an HDR screen", cfg.white .. " nits", (cfg.white - 60) / 340, function(way) cfg.white = math.max(60, math.min(400, cfg.white + way * 10)) end,
      function(s) cfg.white = 60 + math.floor(s * 34 + 0.5) * 10 end, fixed)
    say(36, 356, "Only with HDR in Windows: lower makes the film brighter.", 17, DIM, nil, 540)
    switch(660, 76, 562, "New clips go into the film", cfg.collects, function(v) cfg.collects = v end)
    switch(660, 128, 562, "Show where the cameras stand", cfg.showCams, function(v) cfg.showCams = v end)
    button(660, 196, 562, "The panel as a plain list", function() R.leave(function() cfg.old = true R.save() R.open("record") end) end)
    say(660, 268, "Back again: in the menu, on the page Recorder.", 18, DIM, nil, 562)
    button(660, 392, 562, "Put everything back", function()
      for k, v in pairs{height = 2, fps = 2, sound = true, pointer = false, folder = 1, shape = 1, soft = 2, steady = 2, follow = true, collects = false, mbit = 0, hevc = false, white = 140} do cfg[k] = v end
      R.save()
    end, {why = fixed, confirm = "Put the settings of the recorder back? Clips, film, cameras and rides stay."})
  end

  local PAGES = {record = record, clips = clipsPage, film = filmPage, cameras = function(rest) camerasPage(tonumber(rest)) end, rides = function(rest) ridesPage(tonumber(rest)) end, settings = settings}
  local TABS = {{"record", "Filming"}, {"clips", "Cut", "film"}, {"cameras", "Cameras & rides", "rides"}, {"settings", "Settings"}}
  local shown, turn = nil, 0
  return function(path)
    local name, rest = tostring(path or ""):match("^(%a+)/?(.*)$")
    if not PAGES[name] then name, rest = "record", "" end
    if shown ~= path then shown, turn = path, turn + 1 else rest = "" end      -- what the way asks for is chosen once; after that you choose
    local films, is = R.films(), R.there()
    P = {title = "Recorder", right = films and "Records  " .. R.clock(R.program.seconds) or is and "Ready" or "Not running", groups = {}}
    S = {clock = 1, deck = {w = W, h = H, tone = films and "bad" or is and "good" or "warn"}}
    P.scene = S
    for i, t in ipairs(TABS) do P.groups[i] = {id = t[1], text = t[2], open = t[1], on = t[1] == name or t[3] == name} end
    PAGES[name](rest ~= "" and rest or nil)
    return P
  end
end
