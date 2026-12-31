// The layers themselves, in Lua. They stand on the functions of vh alone, so every permission is asked as for any other mod. What `host` has is
// in foreign_scripts.cpp.
// old names on purpose, whole file: it names the loaders those mods were made for

// ---- what Luau has and Lua does not ----
const char kLuauWords[] = R"LUA(
local G = ...
function G.__each(t, state, at)
    if type(t) ~= "table" then return t, state, at end
    local mt = getmetatable(t)
    if type(mt) == "table" and mt.__call then return t, state, at end
    return next, t, nil
end
G.unpack, G.typeof = table.unpack, type
math.pow = math.pow or function(a, b) return a ^ b end
math.log10 = math.log10 or function(x) return math.log(x, 10) end
function math.round(x) return x >= 0 and math.floor(x + 0.5) or math.ceil(x - 0.5) end
function math.sign(x) return x > 0 and 1 or x < 0 and -1 or 0 end
function math.clamp(x, low, high)
    if low > high then error("max must be greater than or equal to min", 2) end
    return math.max(low, math.min(high, x))
end
function math.lerp(a, b, t) return t == 1 and b or a + (b - a) * t end
function table.find(t, value, from)
    for i = from or 1, #t do if t[i] == value then return i end end
end
function table.create(count, value)
    local t = {}
    if value ~= nil then for i = 1, count do t[i] = value end end
    return t
end
function table.clear(t) for k in next, t do t[k] = nil end end
function table.clone(t)
    local c = {}
    for k, v in next, t do c[k] = v end
    return setmetatable(c, getmetatable(t))
end
local frozen = setmetatable({}, {__mode = "k"})
function table.freeze(t) frozen[t] = true return t end
function table.isfrozen(t) return frozen[t] == true end
function string.split(text, by)
    by = by or ","
    local out, from = {}, 1
    if by == "" then for i = 1, #text do out[i] = text:sub(i, i) end return out end
    while true do
        local a, b = text:find(by, from, true)
        if not a then out[#out + 1] = text:sub(from) return out end
        out[#out + 1], from = text:sub(from, a - 1), b + 1
    end
end
local M = 0xFFFFFFFF
local function n32(x) return math.tointeger(x // 1) & M end
local bit = {}
function bit.band(...) local r = M for _, x in ipairs({...}) do r = r & n32(x) end return r end
function bit.bor(...) local r = 0 for _, x in ipairs({...}) do r = r | n32(x) end return r end
function bit.bxor(...) local r = 0 for _, x in ipairs({...}) do r = r ~ n32(x) end return r end
function bit.btest(...) return bit.band(...) ~= 0 end
function bit.bnot(x) return ~n32(x) & M end
function bit.lshift(x, by) if by < 0 then return bit.rshift(x, -by) end return by > 31 and 0 or (n32(x) << by) & M end
function bit.rshift(x, by) if by < 0 then return bit.lshift(x, -by) end return by > 31 and 0 or n32(x) >> by end
function bit.arshift(x, by)
    x = n32(x)
    if by <= 0 then return bit.lshift(x, -by) end
    by = math.min(by, 31)
    return x & 0x80000000 == 0 and x >> by or ((x >> by) | (M << (32 - by))) & M
end
function bit.lrotate(x, by) by = by % 32 x = n32(x) return ((x << by) | (x >> (32 - by))) & M end
function bit.rrotate(x, by) return bit.lrotate(x, -by) end
function bit.extract(x, from, width) return (n32(x) >> from) & ((1 << (width or 1)) - 1) end
function bit.replace(x, value, from, width)
    local mask = ((1 << (width or 1)) - 1)
    return (n32(x) & ~(mask << from) & M) | ((n32(value) & mask) << from)
end
G.bit32 = bit
)LUA";

// ---- require ----
const char kRequire[] = R"LUA(
local host, G, extra = ...
local loaded, loading = {}, {}
function G.require(name)
    if type(name) ~= "string" then error("require takes the name of a module", 2) end
    if loaded[name] ~= nil then return loaded[name] end
    if loading[name] then error('the module "' .. name .. '" asks for itself in a circle', 2) end
    local text, where = host.module(name)
    if not text then error('the module "' .. name .. '" cannot be loaded: ' .. where, 2) end
    local run, why = load(text, "@" .. where, "t")
    if not run then error(why, 0) end
    loading[name] = true
    local value = run(name)
    loading[name] = nil
    if value == nil then value = true end
    loaded[name] = value
    return value
end
)LUA";

// ---- vise ----
const char kVise[] = R"LUA(
local host, vh, G = ...
local vise = {}
local ticks, huds, byes, asked = {}, {}, {}, {}
local starting, drawing = true, false

local keys = {SPACEBAR = 0x20, CONTROL = 0x11, LCONTROL = 0xA2, RCONTROL = 0xA3, LCTRL = 0xA2, RCTRL = 0xA3, CTRL = 0x11, SHIFT = 0x10, LSHIFT = 0xA0, RSHIFT = 0xA1,
    ALT = 0x12, MENU = 0x12, LALT = 0xA4, LMENU = 0xA4, RALT = 0xA5, RMENU = 0xA5, ENTER = 0x0D, RETURN = 0x0D, ESC = 0x1B, ESCAPE = 0x1B, TAB = 0x09, BACKSPACE = 0x08,
    BACK = 0x08, PAUSE = 0x13, CAPSLOCK = 0x14, CAPS = 0x14, UP = 0x26, DOWN = 0x28, LEFT = 0x25, RIGHT = 0x27, HOME = 0x24, END = 0x23, PAGEUP = 0x21, PGUP = 0x21,
    PAGEDOWN = 0x22, PGDN = 0x22, INSERT = 0x2D, INS = 0x2D, DELETE = 0x2E, DEL = 0x2E, SPACE = 0x20, MULTIPLY = 0x6A, ADD = 0x6B, SUBTRACT = 0x6D, DECIMAL = 0x6E,
    DIVIDE = 0x6F, LMB = 1, MOUSE1 = 1, RMB = 2, MOUSE2 = 2, MMB = 4, MOUSE3 = 4, XBUTTON1 = 5, MOUSE4 = 5, XBUTTON2 = 6, MOUSE5 = 6}
for i = 0, 9 do keys["NUMPAD" .. i], keys["NUM" .. i], keys[tostring(i)] = 0x60 + i, 0x60 + i, 0x30 + i end
for i = 1, 24 do keys["F" .. i] = 0x6F + i end
for i = 0, 25 do keys[string.char(65 + i)] = 65 + i end
local toldKey = {}
local function code(key)
    if type(key) == "number" then return key >= 1 and key <= 255 and key // 1 or nil end
    local name = tostring(key):upper()
    local vk = keys[name] or vh.key_code(name)
    if not vk and not toldKey[name] then toldKey[name] = true vh.log('there is no key "' .. name .. '"') end
    return vk
end
local function down(key)
    local vk = code(key)
    return vk ~= nil and vh.key_down(math.tointeger(vk))
end

-- Functions that tell the time, wait, and hear of the end
local function wait(ms)
    ms = tonumber(ms) or 0
    if not coroutine.isyieldable() then error("WAIT works inside a function given to vise.on_tick", 2) end
    coroutine.yield(math.max(0, math.min(ms, 60000)))
end
G.WAIT, vise.wait = wait, wait
function vise.log(first, second) vh.log(tostring(second ~= nil and second or first)) end
function vise.on_tick(fn)
    if type(fn) ~= "function" then error("vise.on_tick takes a function", 2) end
    if not starting then error("vise.on_tick works while the script starts", 2) end
    ticks[#ticks + 1] = {fn = fn, due = 0}
end
function vise.on_unload(fn) byes[#byes + 1] = fn end
function vise.joaat(text) return vh.joaat(text) end
function vise.platform() return "windows" end
function vise.version() return {version = "VINCO " .. vh.version(), abi_major = 1, abi_minor = 3, engine = _VERSION} end
vise.time = {
    now = function(fields) return os.time(fields) end,
    date = function(format, at) return os.date(format, at and at // 1) end,
    clock = function() return os.clock() end,
    diff = function(a, b) return os.difftime(a, b) end,
}
vise.hot = {keep = function() end, take = function() return nil end}

-- The game's own functions
local native = {}
function native.available() return true end
function native.resolve(name) return host.native_id(tostring(name)) end
function native.handle_valid(handle) return type(handle) == "string" and #handle == 16 and handle ~= ("\0"):rep(16) end
function native.call(target, sig, ...)
    if starting then error("vise.native.call works from vise.on_tick on, not while the script starts", 2) end
    if drawing then error("vise.native.call does not work in a function that draws", 2) end
    return host.native(host.native_name(target), sig, ...)
end
vise.native = native

vise.input = {
    is_key_down = function(vk) return type(vk) == "number" and down(vk) or false end,
    is_down = down,
    just_pressed = function(key)
        local vk = code(key)
        if not vk then return false end
        local seen = asked[vk]
        if not seen then local now = vh.key_down(math.tointeger(vk)) seen = {now = now, was = now} asked[vk] = seen end
        return seen.now and not seen.was
    end,
    pad_connected = function() return false end,  -- the layer reads no pad: a script goes on with its keys
    pad_is_down = function() return false end,
    pad_just_pressed = function() return false end,
    pad_axis = function() return 0 end,
}

vise.events = {}
local heard = {}
function vise.events.on(name, fn)
    local id = vh.on(name, function(_, value) starting = false fn(value) end)
    heard[name] = (heard[name] or 0) + 1
    return id
end
function vise.events.off(id) return vh.off(id) end
function vise.events.emit(name, value) vh.emit(name, value) return heard[name] or 0 end

local timers = {}
vise.timer = {
    after = function(ms, fn) local id id = vh.after(math.max(0, ms // 1), function() starting = false timers[id] = nil fn() end) timers[id] = true return id end,
    every = function(ms, fn) local id = vh.every(math.max(1, ms // 1), function() starting = false fn() end) timers[id] = true return id end,
    cancel = function(id) timers[id] = nil return vh.cancel(id) end,
    clear = function() local n = 0 for id in pairs(timers) do if vh.cancel(id) then n = n + 1 end end timers = {} return n end,
}

vise.storage = {
    get = function(key) return vh.store.get(key) end,
    set = function(key, value) if value == nil then vh.store.delete(key) else vh.store.set(key, value) end return true end,
    remove = function(key) local was = vh.store.get(key) ~= nil vh.store.delete(key) return was end,
    clear = function() vh.store.clear() return true end,
    keys = function() local all = vh.store.keys() table.sort(all) return all end,
}

-- Pictures: these functions count in pixels of the window and colours from 0 to 1
local W, H
local function rgba(r, g, b, a)
    local function byte(x) return math.floor(math.max(0, math.min(1, x or 1)) * 255 + 0.5) end
    return byte(r) << 24 | byte(g) << 16 | byte(b) << 8 | byte(a)
end
local kText = 18  -- pixels: a script has no way to say how large its text is
local function needsHud(name) if not drawing then error("vise.ui." .. name .. " works in a function given to vise.ui.on_hud", 3) end end
local ui = {}
function ui.available() return true end
function ui.on_hud(fn) if not starting then error("vise.ui.on_hud works while the script starts", 2) end huds[#huds + 1] = fn end
function ui.viewport_size() local w, h = host.window() return w or 0, h or 0 end
function ui.draw_rect(x, y, w, h, r, g, b, a) needsHud("draw_rect") vh.draw_rect(x / W, y / H, w / W, h / H, rgba(r, g, b, a)) end
function ui.draw_rect_outline(x, y, w, h, r, g, b, a, _, thick)
    needsHud("draw_rect_outline")
    local t, c = math.max(1, thick or 1), rgba(r, g, b, a)
    vh.draw_rect(x / W, y / H, w / W, t / H, c)
    vh.draw_rect(x / W, (y + h - t) / H, w / W, t / H, c)
    vh.draw_rect(x / W, (y + t) / H, t / W, (h - 2 * t) / H, c)
    vh.draw_rect((x + w - t) / W, (y + t) / H, t / W, (h - 2 * t) / H, c)
end
function ui.draw_text(x, y, text, r, g, b, a) needsHud("draw_text") vh.draw_text(tostring(text), x / W, y / H, kText / H, rgba(r, g, b, a), 0) end
function ui.draw_line(x1, y1, x2, y2, r, g, b, a, thick)
    needsHud("draw_line")
    host.line(x1 / W, y1 / H, x2 / W, y2 / H, math.max(1, thick or 1) / H, W / H, rgba(r, g, b, a))
end
function ui.measure_text(text)
    local w, h = host.window()
    if not w then return 0, 0 end
    return host.text_width(tostring(text), kText / h) * w, kText
end
vise.ui = ui

local before
vh.on_frame(function()
    starting = false
    local now = vh.ticks()
    local dt = before and (now - before) / 1000 or 0
    before = now
    for vk, seen in pairs(asked) do seen.was, seen.now = seen.now, vh.key_down(math.tointeger(vk)) end
    for _, t in ipairs(ticks) do
        if now >= t.due then
            if not t.run then t.run = coroutine.create(t.fn) end
            local good, ms = coroutine.resume(t.run, dt)
            if not good then error(ms, 0) end
            if coroutine.status(t.run) == "dead" then t.run, t.due = nil, 0 else t.due = now + (tonumber(ms) or 0) end
        end
    end
    if #huds == 0 then return end
    W, H = host.window()
    if not W then return end
    drawing = true
    for _, fn in ipairs(huds) do fn() end
    drawing = false
end)
vh.on_stop(function() for i = #byes, 1, -1 do byes[i]("removed") end end)

G.vise, G.vh, G.vinco = vise, nil, nil
)LUA";

// ---- functions of ViceHook's vh that ours lacks ----
const char kViceHook[] = R"LUA(
local host, vh, G = ...
local function add(t, name, fn) if rawget(t, name) == nil then t[name] = fn end end

local call = vh.native
vh.native = function(name, ...)
    if type(name) == "number" then name = host.native_name(name) end
    if host.online(name) then error(name .. " belongs to the online world. VINCO is for the story mode and does not call it", 2) end
    return call(name, ...)
end
add(vh, "native_id", function(name) return host.native_id(name) and math.tointeger(tonumber(host.native_id(name))) or nil end)
add(vh, "model_hash", function(name) return vh.joaat(name) end)
add(vh, "on_unload", vh.on_stop)
add(vh, "platform", function() return "windows" end)
add(vh, "text_width", function(text, size) return host.text_width(text, size) end)
local full = vh.screen
vh.screen = function(...) if select("#", ...) == 0 then return host.window() end return full(...) end

add(vh, "draw", {})
add(vh.draw, "rect", function(x, y, w, h, colour) vh.draw_rect(x, y, w, h, colour) end)
add(vh.draw, "text", function(text, x, y, size, colour, align) vh.draw_text(text, x, y, size, colour, align or 0) end)
add(vh.draw, "line", function(x1, y1, x2, y2, width, colour)
    local w, h = host.window()
    host.line(x1, y1, x2, y2, math.max(width or 0, 1 / (h or 1080)), w and w / h or 16 / 9, colour)
end)
add(vh.draw, "poly", function(points, colour) host.poly(points, colour) end)
add(vh.draw, "outline", function(x, y, w, h, thick, colour)
    local ww, wh = host.window()
    local side = thick * (ww and wh / ww or 9 / 16)
    vh.draw_rect(x, y, w, thick, colour)
    vh.draw_rect(x, y + h - thick, w, thick, colour)
    vh.draw_rect(x, y + thick, side, h - 2 * thick, colour)
    vh.draw_rect(x + w - side, y + thick, side, h - 2 * thick, colour)
end)

-- Keys: polled once a frame, and only when somebody asks
local seen, listeners, names, watching = {}, {}, nil, false
local function watch()
    if watching then return end
    watching = true
    vh.on_frame(function()
        for _, one in pairs(seen) do one.was, one.now = one.now, vh.key_down(one.code) end
        if #listeners == 0 then return end
        for name, one in pairs(names) do
            local now = vh.key_down(one.code)
            if now ~= one.now then
                one.now = now
                for _, fn in ipairs(listeners) do fn(name, now) end
            end
        end
    end)
end
add(vh, "key_pressed", function(key)
    local one = seen[key]
    if not one then
        local vk = type(key) == "number" and key or vh.key_code(key)
        if not vk then error('no key is called "' .. tostring(key) .. '"', 2) end
        local now = vh.key_down(vk)
        one = {code = vk, now = now, was = now}
        seen[key] = one
        watch()
    end
    return one.now and not one.was
end)
add(vh, "on_key", function(fn)
    if not names then
        names = {}
        local all = {"SPACE", "TAB", "ENTER", "SHIFT", "CTRL", "ALT", "ESCAPE", "BACKSPACE", "UP", "DOWN", "LEFT", "RIGHT", "HOME", "END", "PAGEUP", "PAGEDOWN", "INSERT", "DELETE"}
        for i = 0, 25 do all[#all + 1] = string.char(65 + i) end
        for i = 0, 9 do all[#all + 1] = tostring(i) all[#all + 1] = "NUMPAD" .. i end
        for i = 1, 12 do all[#all + 1] = "F" .. i end
        for _, name in ipairs(all) do local vk = vh.key_code(name) if vk then names[name] = {code = vk, now = vh.key_down(vk)} end end
    end
    listeners[#listeners + 1] = fn
    watch()
end)

-- The line for a job stands where ours stands, and a subtitle is a tip
local line, till
add(vh.hud, "objective", function(text, seconds)
    line, till = text, (seconds or 0) > 0 and vh.ticks() + seconds * 1000 or nil
    vh.task_line("objective", {left = text})
    if not vh.hud.objective_every then
        vh.hud.objective_every = vh.every(500, function()
            if not line then return end
            if till and vh.ticks() >= till then line = nil vh.task_line("objective") return end
            vh.task_line("objective", {left = line})
        end)
    end
    return true
end)
add(vh.hud, "objective_clear", function() line = nil vh.task_line("objective") return true end)
add(vh.hud, "objective_text", function() return line or "" end)
add(vh.hud, "subtitle", function(text, seconds) return vh.hud.tip(text, seconds or 4) end)

add(vh, "keep", function(name, value) host.keep(name, vh.json.encode({value})) end)
add(vh, "kept", function(name) local text = host.kept(name) return text and vh.json.decode(text)[1] or nil end)
)LUA";
