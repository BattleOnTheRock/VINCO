-- The panel of vinco-recorder.exe. The program films and cuts, this mod only tells it what to do: take.txt and cut.txt go to the program, recorder.txt
-- comes back from it once a second and clips.txt when its list of films changes. Nothing here starts a program.
--   cameras.lua   cameras you set up in the world       drives.lua   rides the car does by itself       deck.lua   how the panel looks
--   follow.lua    where in the picture stands what matters, for films that are cut out of it (aim.txt)
local HEIGHT, FPS, FOLDER = {1080, 1440, 2160}, {30, 60}, {"videos", "desktop"}
local SHAPE = {"wide", "upright", "portrait", "square"}
local SHAPES = {"Wide", "Upright 9:16", "Portrait 4:5", "Square 1:1"}
local FOR = {"YouTube", "Shorts, TikTok, Reels", "Instagram, Facebook", "Instagram, Facebook"}
local STEADY, STEADYS = {0, 0.04, 0.08}, {"Off", "Normal", "Strong"}      -- the share of the picture it may cost at each edge
local PLACE, SOFT = {"Videos\\VINCO", "Desktop\\VINCO"}, {0, 0.25, 0.5, 1}
local function now() return (vh.clock()) / 1000 end
local cfg = vh.store.get("cfg.panel", nil) or vh.store.get("panel", nil) or {}      -- "panel": its first version
for k, v in pairs{height = 2, fps = 2, sound = true, pointer = false, folder = 1, shape = 1, soft = 2, title = "", collects = false, steady = 2, follow = true, camsOn = true, showCams = true,
                  views = false, viewS = 8, mbit = 0, hevc = false, white = 140, old = false} do if cfg[k] == nil then cfg[k] = v end end
cfg.cams, cfg.rides, cfg.film, cfg.cuts = cfg.cams or {}, cfg.rides or {}, cfg.film or {}, cfg.cuts or {}
cfg.away = cfg.away or {}                        -- clips of the film that are not to be seen just now: sign -> place
cfg.about = cfg.about or {name = "Drive about", kph = 50, minutes = 5, film = true, stops = {}}
cfg.collect = nil                                -- until 2026-12-29 every new clip went into the film by itself
local function save() vh.store.set("cfg.panel", cfg) end

local films, number, wants = false, 0, 0
local waited, filmed = nil, false                -- since when it has waited, true: said; there is a picture in this film
local rests, moments, began = false, 0, false    -- paused by you; how many moments you marked in this film; the program has begun with it
local program = {beat = nil, at = -100, state = "", seconds = 0, file = "", moments = 0, whys = nil, why = ""}
-- What the program says went wrong, as a word: the sentence for it, and whether the film is over with it.
local WHY = {
  disk = "Recording stopped: less than 2 GB are free on the disk",
  size = "Recording stopped: the game's window has another shape now",
  broken = "Recording stopped: the recorder could not go on. recorder-log.txt in its folder says why",
  start = "The recorder could not begin. recorder-log.txt in its folder says why",
  folder = "The folder for the films cannot be made",
  h264 = "The graphics card makes no HEVC film of this size: it is in H.264",
  hevc = "The graphics card makes no H.264 film of this size: it is in HEVC",
  slow = "No encoder of the graphics card was free: the processor made the film, and it may stutter",
  sound = "The film has no sound: Windows did not give the sound of the game",
  cut = "The film could not be made. recorder-log.txt in its folder says why"}
local clips, byId, known = {}, {}, nil           -- the program's list, the newest first: {id, w, h, length}
local deck, classic, up, menu = nil, nil, false, false      -- the panel in its new look, and as it was until 2026-12-30
local function screen() return cfg.old and classic or deck end
local R = {cfg = cfg, save = save, native = function(name, ...) return vh.native(name, ...) end}
function R.may() return vh.allowed("natives") end      -- cameras and rides need it; recording, clips and the film do not

local function tell(state)
  local ok = pcall(vh.write_file, "take.txt", string.format("VINCO take 1\nstate %s\nnumber %d\nwhole 1\nheight %d\nfps %d\nsound %d\npointer %d\nfolder %s\nshape %s\nmbit %d\nhevc %d\nwhite %d\nfollow %d\npause %d\nmoments %d\n",
    state, number, HEIGHT[cfg.height], FPS[cfg.fps], cfg.sound and 1 or 0, cfg.pointer and 1 or 0, FOLDER[cfg.folder], SHAPE[cfg.shape], cfg.mbit, cfg.hevc and 1 or 0, cfg.white,
    R.follow.wanted() and 1 or 0, rests and 1 or 0, moments))
  if not ok then vh.notify("The recorder cannot be told: the folder of this mod cannot be written") end
  return ok
end
local function there() return now() - program.at < 4 end
local function place(id) for i, f in ipairs(cfg.film) do if f == id then return i end end end      -- where it stands in the film

local function readClips()
  local text = tostring(vh.read_file("clips.txt") or "")
  if text == known or text:sub(1, 13) ~= "VINCO clips 1" then return end
  local before = known and byId
  known, clips, byId = text, {}, {}
  for id, w, h, s in text:gmatch("\nclip ([tf][%d%-]+) (%d+) (%d+) ([%d%.]+)") do
    local c = {id = id, w = tonumber(w), h = tonumber(h), length = tonumber(s)}
    clips[#clips + 1], byId[id] = c, c
  end
  for id, list in text:gmatch("\nmoments ([tf][%d%-]+)([%d%. ]*)") do
    local c = byId[id]
    if c then c.moments = {} for s in list:gmatch("%d+%.?%d*") do if tonumber(s) < c.length then c.moments[#c.moments + 1] = tonumber(s) end end end
  end
  if before and cfg.collects then                 -- what you filmed just now goes into the film, in this order
    for i = #clips, 1, -1 do
      local id = clips[i].id
      if not before[id] and id:sub(1, 1) == "t" and id > (cfg.newest or "") and not cfg.away[id] and not place(id) and #cfg.film < 40 then cfg.film[#cfg.film + 1] = id end
    end
  end
  -- What the list does not name any more is only set aside, with its place and its cut: the recorder may look into another folder, or a disk
  -- may be away for a while. It comes back by itself.
  if #clips > 0 then
    for i = #cfg.film, 1, -1 do local id = cfg.film[i] if not byId[id] then cfg.away[id] = i table.remove(cfg.film, i) end end
    local back, kept = {}, {}
    for id, at in pairs(cfg.away) do if byId[id] then back[#back + 1] = {id, at} else kept[#kept + 1] = id end end
    table.sort(back, function(a, b) return a[2] < b[2] end)
    for _, b in ipairs(back) do
      cfg.away[b[1]] = nil
      if not place(b[1]) and #cfg.film < 40 then table.insert(cfg.film, math.min(b[2], #cfg.film + 1), b[1]) end
    end
    table.sort(kept)                              -- the oldest first: a hundred are enough
    for i = 1, #kept - 100 do cfg.away[kept[i]] = nil end
    for id in pairs(cfg.cuts) do if not byId[id] and not cfg.away[id] then cfg.cuts[id] = nil end end
  end
  for _, c in ipairs(clips) do if c.id:sub(1, 1) == "t" and c.id > (cfg.newest or "") then cfg.newest = c.id end end
  save()
end
local function look()
  local text = tostring(vh.read_file("recorder.txt") or "")
  local beat = text:match("\nbeat (%d+)")
  if beat and program.beat and beat ~= program.beat then program.at = now() end
  program.beat = beat or program.beat
  program.state, program.seconds = text:match("\nstate (%a+)") or "", tonumber(text:match("\nseconds (%d+)")) or 0
  program.file = text:match("\nfile ([^\n]*)") or ""
  program.moments = tonumber(text:match("\nmoments (%d+)")) or 0
  local whys = tonumber(text:match("\nwhys (%d+)"))
  if whys and program.whys and whys > program.whys then program.why = text:match("\nwhy (%w+)") or "" end      -- said below, once nothing films any more
  program.whys = whys or program.whys
  readClips()
  if films and (program.state == "films" or program.state == "waits" or program.state == "rests") then began = true end
  if films and program.state == "films" then waited, filmed = nil, true end
  if films and program.state == "waits" and not rests and waited ~= true then      -- so nobody plays for half an hour and has no film
    waited = waited or now()
    if now() - waited > 3 then
      waited = true
      vh.notify("The recorder waits: another window lies over the game or is in front of it. It goes on by itself when the game is free")
    end
  end
  if films and not there() then
    films = false
    tell("off")                                    -- should it only have been slow: it must not film on while we say that it does not
    vh.notify(cfg.hevc and "The recorder has ended" or "The recorder has ended. Start it again: it saves what it had filmed")
  end
  if films and program.state == "ready" and (now() - wants > 5 or program.why ~= "" and now() - wants > 1.5) then      -- it stopped by itself: a full disk, the game was away
    films = false
    tell("off")
    if not began and program.why == "" then vh.notify("The recorder did not begin") end
  end
  if not films and program.why ~= "" then
    if WHY[program.why] then vh.notify(WHY[program.why]) end
    program.why = ""
  end
end

local function stop()
  if not films then return end
  films = false
  if not tell("off") then return end
  vh.notify(waited and not filmed and "Nothing was recorded: another window lay over the game or was in front of it all the time" or "Recording saved")
end
local function start()
  if films then return end
  if not there() then return false, "Start vinco-recorder.exe first: a double click is enough" end
  if up then vh.screen_close(screen()) end
  films, number, wants, rests, moments, began, program.why, waited, filmed = true, number + 1, now(), false, 0, false, "", nil, false
  if not tell("ready") then films = false return end                                          -- it makes itself ready while the panel goes
  vh.after(700, function() if films and not tell("on") then films = false end end)            -- the panel is gone from the picture by then
end
local function toggle()
  if films then return stop() end
  local ok, why = start()
  if ok == false then vh.notify(why) end
end
local function pause()                             -- the film goes on later as if nothing had been between
  if not films then return end
  rests = not rests
  tell("on")
end
local function moment()                            -- a place in the film you want to find again
  if not films then return end
  moments = moments + 1
  tell("on")
end
local function open(path)
  local ok, why = vh.screen_open(screen(), path)
  if ok then up = true else vh.notify(tostring(why or "The panel cannot open now")) end
end
R.start, R.stop, R.open, R.films = start, stop, open, function() return films end
R.pause, R.moment, R.rests = pause, moment, function() return rests end
R.panelOpen, R.menuOpen = function() return up end, function() return menu end
function R.refresh() vh.screen_refresh(screen()) end
function R.leave(fn) vh.screen_close(screen()) up = false vh.after(300, fn) end                 -- the panel goes first
function R.ask(title, start_, fn, path)                                                    -- you type over the game, then the panel is back
  R.leave(function() vh.ask_text(title, start_, function(t) fn(t) open(path) end) end)
end
local function part(name) return load(vh.read_file(name .. ".lua"), "=recorder-" .. name)()(R) end
local drives = part("drives")
R.rides = drives.runs
local cameras = part("cameras")
R.drives, R.cameras = drives, cameras
R.follow = part("follow")

-- ------------------------------------------------------------------------------------------------------------------------------- the pages
local function clock(s) return string.format("%d:%02d", s // 60, math.floor(s % 60)) end
local function fine(s) return string.format("%d:%04.1f", s // 60, s % 60) end
local function shapeOf(c) local r = c.w / c.h return r < 0.7 and "9:16" or r < 0.9 and "4:5" or r < 1.1 and "1:1" or "wide" end
local function when(id) local mo, d, h, mi = id:match("^.%d%d%d%d(%d%d)(%d%d)%-(%d%d)(%d%d)") return mo and string.format("%s.%s.  %s:%s", d, mo, h, mi) or id end
local function cutOf(id)
  local c, k = byId[id], cfg.cuts[id] or {}
  local from = math.min(k.from or 0, math.max(0, c.length - 0.5))
  return from, math.max(from + 0.5, math.min(k.to or c.length, c.length)), k.text or ""
end
local function pictureAt(c, s) return "@recorder/" .. c.id .. "-" .. math.max(1, math.min(8, math.floor(s / c.length * 8) + 1)) end
local function setCut(id, what, v) local k = cfg.cuts[id] or {} k[what] = v cfg.cuts[id] = k save() end
-- From one marked moment of a clip to the next: it begins six seconds before it and ends three after it.
local function toMoment(id)
  local c = byId[id]
  local all = c and c.moments or {}
  if #all == 0 then return end
  local function around(m) local from = math.max(0, m - 6) return from, math.max(from + 0.5, math.min(c.length, m + 3)) end
  local from, to, now_ = cutOf(id)
  now_ = 0
  for i, m in ipairs(all) do local a, b = around(m) if math.abs(a - from) < 0.06 and math.abs(b - to) < 0.06 then now_ = i end end
  from, to = around(all[now_ % #all + 1])
  setCut(id, "from", math.floor(from * 10 + 0.5) / 10) setCut(id, "to", math.min(c.length, math.floor(to * 10 + 0.5) / 10))
end
local FOLLOW_NEEDS = "Allow the recorder game functions first: MODS > Library > Recorder"
local function followWhy() return films and "Not while it records" or not R.may() and FOLLOW_NEEDS or nil end
local function busy() return not there() and "The program is not running" or films and "Not while it records" or program.state == "joins" and "It is at work" or nil end

local function make()                            -- cut.txt: the clips by their sign, never a path
  local lines, first = {"steady " .. STEADY[cfg.steady]}, byId[cfg.film[1]]
  if cfg.title ~= "" then lines[#lines + 1] = "title 3 | " .. cfg.title end
  for _, id in ipairs(cfg.film) do
    local from, to, text = cutOf(id)
    lines[#lines + 1] = string.format("clip %s from %.2f for %.2f fade %.2f%s", id, from, to - from, SOFT[cfg.soft], text ~= "" and " | " .. text or "")
  end
  if not first or not pcall(vh.write_file, "cut.txt", table.concat(lines, "\n") .. "\n") then return false, "The list cannot be written" end
  number = number + 1
  if tell("join") then vh.notify("The film is being made. That takes a moment") end
end

local pages = {}
function pages.record(P)
  local is, fixed = there(), films and "Not while it records" or nil
  P.sub = is and (films and "Recording" or "Ready") or "The program is not running"
  if not is then P:row{kind = "text", text = "Start vinco-recorder.exe with a double click: it lies in mods\\scripts\\recorder. Leave its window open."} end
  P:row(films and {kind = "button", text = "Stop and save", danger = true, on = stop} or {kind = "button", text = "Start recording", why = busy(), on = start})
  if films then
    P:row{kind = "button", text = rests and "Go on" or "Pause", on = pause}
    P:row{kind = "button", text = "Mark this moment", right = program.moments > 0 and tostring(program.moments) or nil, on = moment}
  end
  local function turn(text, name, list, says, sub)
    P:row{kind = "step", text = text, sub = sub, right = says[cfg[name]], why = fixed, on = function(way) cfg[name] = (cfg[name] - 1 + (way < 0 and -1 or 1)) % #list + 1 save() end}
  end
  turn("Shape", "shape", SHAPE, SHAPES, FOR[cfg.shape])
  if cfg.shape > 1 then P:turn("The picture follows you", cfg.follow, function(v) cfg.follow = v end, followWhy()) end
  turn("Size", "height", HEIGHT, {"1080p", "1440p", "2160p"})
  turn("Pictures a second", "fps", FPS, {"30", "60"})
  P:turn("Sound of the game", cfg.sound, function(v) cfg.sound = v end, fixed)
  P:turn("Mouse pointer", cfg.pointer, function(v) cfg.pointer = v end, fixed)
  turn("Folder", "folder", FOLDER, PLACE)
  P:step("Bit rate", cfg.mbit == 0 and "By itself" or cfg.mbit .. " Mbit", function(way) cfg.mbit = math.max(0, math.min(200, cfg.mbit + way * 10)) end)
  P:turn("HEVC (H.265): smaller files", cfg.hevc, function(v) cfg.hevc = v end, fixed)
  P:step("White of an HDR screen", cfg.white .. " nits", function(way) cfg.white = math.max(60, math.min(400, cfg.white + way * 10)) end)
  P:turn("New clips go into the film", cfg.collects, function(v) cfg.collects = v end)
end
function pages.clips(P, id)
  local c = id and byId[id]
  if not id then
    P.sub = #clips == 0 and "None yet" or #clips .. " in your folder"
    if #clips == 0 then P.empty = {text = "No clip yet", sub = "What you record stands here with its picture.", icon = "screen"} end
    for _, one in ipairs(clips) do
      local at = place(one.id)
      P:row{text = when(one.id), sub = (one.id:sub(1, 1) == "f" and "Film, " or "") .. clock(one.length) .. ", " .. shapeOf(one), picture = pictureAt(one, one.length * 0.3),
        tag = at and tostring(at) or nil, open = "clips/" .. one.id}
    end
    return
  end
  if not c then return P:row{kind = "text", text = "This clip is gone."} end
  local from, to, text = cutOf(id)
  P.title, P.sub = when(id), clock(to - from) .. " of " .. clock(c.length) .. ", " .. c.w .. " x " .. c.h
  P:row{text = "It begins here", sub = fine(from), picture = pictureAt(c, from)}
  P:row{text = "It ends here", sub = fine(to), picture = pictureAt(c, math.max(0, to - 0.1))}
  local function edge(name, value, by, low, high)
    return function(way) setCut(id, name, math.max(low, math.min(high, math.floor((value + (way < 0 and -by or by)) * 10 + 0.5) / 10))) end
  end
  P:row{kind = "step", text = "Begins", right = fine(from), on = edge("from", from, 1, 0, to - 0.5)}
  P:row{kind = "step", text = "Begins, exactly", right = "0.1 s", on = edge("from", from, 0.1, 0, to - 0.5)}
  P:row{kind = "step", text = "Ends", right = fine(to), on = edge("to", to, 1, from + 0.5, c.length)}
  P:row{kind = "step", text = "Ends, exactly", right = "0.1 s", on = edge("to", to, 0.1, from + 0.5, c.length)}
  P:row{kind = "button", text = "Caption", right = text ~= "" and text:sub(1, 30) or "none", on = function()
    R.ask("Caption of this clip", text, function(t) setCut(id, "text", (t:gsub("[|%c]", " ")):sub(1, 100)) end, "clips/" .. id)
  end}
  if c.moments and #c.moments > 0 then P:row{kind = "button", text = "To the next moment", right = tostring(#c.moments), on = function() toMoment(id) end} end
  local at = place(id)
  P:turn("In the film", at ~= nil, function(v) if v then cfg.film[#cfg.film + 1] = id elseif at then table.remove(cfg.film, at) end end)
  if at then P:step("Its place", at .. " of " .. #cfg.film, function(way)
    local to_ = at + (way < 0 and -1 or 1)
    if cfg.film[to_] then cfg.film[at], cfg.film[to_] = cfg.film[to_], id end
  end) end
end
function pages.film(P)
  local sum, first, odd = cfg.title ~= "" and 3 or 0, byId[cfg.film[1]], 0
  for _, id in ipairs(cfg.film) do
    if byId[id] then
      local from, to = cutOf(id)
      sum = sum + to - from
      if shapeOf(byId[id]) ~= shapeOf(first) then odd = odd + 1 end
    end
  end
  P.sub = #cfg.film == 0 and "Empty" or #cfg.film .. " clips, " .. clock(sum)
  if #cfg.film == 0 then P:row{kind = "text", text = "Click the clips below that belong into the film, in the order you want."} end
  P:row{kind = "button", text = program.state == "joins" and "The film is being made" or "Make the film", why = busy() or #cfg.film == 0 and "It has no clip" or nil, on = make}
  if odd > 0 then P:row{kind = "text", text = odd .. " of another shape than the first will be left out."} end
  P:row{kind = "button", text = "Title at the beginning", right = cfg.title ~= "" and cfg.title:sub(1, 30) or "none", on = function()
    R.ask("Title of the film", cfg.title, function(t) cfg.title = (t:gsub("[|%c]", " ")):sub(1, 80) save() end, "film")
  end}
  P:step("Soft change", SOFT[cfg.soft] == 0 and "none" or SOFT[cfg.soft] .. " s", function(way) cfg.soft = math.max(1, math.min(#SOFT, cfg.soft + way)) end)
  P:row{kind = "step", text = "Steady picture", sub = cfg.steady > 1 and "Takes the shaking out, cuts the edges" or nil, right = STEADYS[cfg.steady],
    on = function(way) cfg.steady = (cfg.steady - 1 + (way < 0 and -1 or 1)) % #STEADY + 1 save() end}
  if #cfg.film > 0 then P:row{kind = "section", text = #cfg.film > 1 and "In this order: drag a clip with the left mouse button to move it" or "In the film"} end
  for i, id in ipairs(cfg.film) do
    local c = byId[id]
    if c then
      local from, to, text = cutOf(id)
      P:row{text = i .. ".  " .. (text ~= "" and text or when(id)), sub = clock(to - from), picture = pictureAt(c, from), open = "clips/" .. id,
        on_move = function(to) local at = place(id) if at and cfg.film[to] then table.remove(cfg.film, at) table.insert(cfg.film, to, id) save() end end}
    end
  end
  if #cfg.film > 0 then P:row{kind = "button", text = "Empty the list", confirm = "Take all clips out of the film? The clips stay.", on = function() cfg.film = {} save() R.refresh() end} end
  local more = false
  for _, c in ipairs(clips) do
    if not place(c.id) and c.id:sub(1, 1) == "t" then
      if not more then more = true P:row{kind = "section", text = "Not in the film: click one to take it in"} end
      local id = c.id
      P:row{text = when(id), sub = clock(c.length) .. ", " .. shapeOf(c), picture = pictureAt(c, c.length * 0.3),
        why = #cfg.film >= 40 and "40 clips at most" or nil, on = function() if not place(id) then cfg.film[#cfg.film + 1] = id save() end end}
    end
  end
end
local function allowed(P)
  if R.may() then return true end
  P.sub = "Needs your permission"
  P:row{kind = "text", text = "Cameras and rides use functions of the game, and you have not allowed that yet. In the menu: MODS > Library > Recorder, then switch on: All functions of the game."}
end
pages.cameras = function(P, rest) if allowed(P) then cameras.page(P, tonumber(rest)) end end
pages.rides = function(P, rest) if allowed(P) then drives.page(P, tonumber(rest)) end end

local TABS = {{"record", "Record"}, {"clips", "Clips"}, {"film", "Film"}, {"cameras", "Cameras"}, {"rides", "Rides"}}
local function view(path)
  local tab, rest = tostring(path or ""):match("^(%a+)/?(.*)$")
  if not pages[tab] then tab, rest = "record", "" end
  local P = {title = "Recorder", right = films and clock(program.seconds) or nil, groups = {}}
  for i, t in ipairs(TABS) do P.groups[i] = {id = t[1], text = t[2], open = t[1], on = t[1] == tab} end
  local made = setmetatable(P, {__index = {
    row = function(p, it) p[#p + 1] = it end,
    step = function(p, text, right, fn) p[#p + 1] = {kind = "step", text = text, right = right, on = function(way) fn(way < 0 and -1 or 1) save() end} end,
    turn = function(p, text, is, fn, why) p[#p + 1] = {kind = "step", text = text, right = is and "On" or "Off", why = why, on = function() fn(not is) save() end} end}})
  pages[tab](made, rest ~= "" and rest or nil)
  return setmetatable(made, nil)
end
classic = vh.screen{id = "recorder-list", name = "Recorder", look = "shelf", window = "card", anytime = true, icon = "screen", view = view, on_close = function() up = false end}
R.HEIGHT, R.SHAPE, R.SHAPES, R.FOR, R.STEADYS, R.PLACE, R.SOFT = HEIGHT, SHAPE, SHAPES, FOR, STEADYS, PLACE, SOFT
R.clock, R.fine, R.shapeOf, R.when, R.cutOf, R.pictureAt, R.setCut, R.busy, R.make, R.place = clock, fine, shapeOf, when, cutOf, pictureAt, setCut, busy, make, place
R.toMoment, R.followWhy = toMoment, followWhy
R.there, R.toggle, R.program, R.clips, R.clip = there, toggle, program, function() return clips end, function(id) return byId[id] end
deck = vh.screen{id = "recorder", name = "Recorder", look = "hall", window = "full", anytime = true, icon = "screen", view = part("deck"), on_close = function() up = false end}

-- --------------------------------------------------------------------------------------------------------------------- the page in the menu
local waits, page, row = false
vh.on("menu_closed", function() menu = false if waits then waits = false page:set(row, false) vh.after(300, open) end end)
vh.on("menu_opened", function() menu, waits = true, false end)

page = vh.page("Recorder")
row = page:toggle("Recorder panel", false, function(on) waits = on if on then vh.notify("Close the menu: the panel opens in the game") end end)
page:no_profile()
page:help("Opens a panel over the game when you close the menu: recording, your clips with pictures, the film out of them, cameras in the world and planned rides.")
page:status("Program", function() return there() and (films and "records" or "ready") or "not running" end)
page:key("panel", "Open the panel", nil, function() open() end)
page:key("record", "Start / stop recording", "F9", toggle)
page:key("pause", "Pause the recording / go on", nil, pause)
page:key("moment", "Mark this moment", nil, moment)
page:key("camera", "Set up a camera", nil, function()
  if not R.may() then return vh.notify(FOLLOW_NEEDS) end
  if not up then cameras.place() end
end)
page:toggle("The panel as a plain list", cfg.old, function(on) if up then vh.screen_close(screen()) up = false end cfg.old = on save() end)
page:info("With frame generation the game can look less smooth while it records. The film has all pictures, up to 60 a second.")
page:info("Recording and cutting need vinco-recorder.exe running beside the game. This mod starts no program.")

if tostring(vh.read_file("take.txt") or ""):find("state on", 1, true) then tell("off") end      -- the game ended in the middle of a film
vh.every(1000, look)
