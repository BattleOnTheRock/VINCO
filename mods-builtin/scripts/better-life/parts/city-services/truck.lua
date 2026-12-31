-- City services, which vehicle the tow service comes with. Own work. One entry decides: X.USE.
--   real       the game's own towtruck: a flat bed with a winch. Measured on 2026-12-31: 59 m in 10 s, 14 m/s. No body is put on it: every word of the game
--              for a body ("tow" as well) makes a closed box of it, without one the game draws lots, mostly a box (4 beds in 9). So
--              its parts are read, and a box becomes a flat bed by the parts of one (X.bed). The car stands on the bed
--   pickup     bison3800: comes when the real one cannot be made or does not roll. A car hangs at its hook
--   carrier    the pickup drives and is not to be seen, the towtruck is fastened to it. From the time when the real one did not move; not in use
return function(vh, H)
  local n = H.n
  local X = {USE = "real"}
  X.WAYS = {
    pickup = {cars = {{"bison3800"}, {"bison"}}},
    real = {cars = {{"towtruck", heavy = true}, {"bison3800"}, {"bison"}}},      -- heavy: where one would not roll the next is a pickup (crew.lua)
    carrier = {cars = {{"bison3800"}}, shell = "towtruck"},
  }
  local DRIVER = "s_m_x_aa_towtruckdriver_00"
  local function there(e) return e ~= nil and e ~= 0 and n("ENTITY::DOES_ENTITY_EXIST", e) == true end
  local function try(name, ...) local ok, v = pcall(n, name, ...) if ok then return v end end
  -- The flat bed of the real one: {rear, front, z}, in metres from its middle, read off a picture from the side (2026-12-31). nil: a truck without a bed.
  local BED = {rear = -5.2, front = 0.0, z = 0.30}
  local FLAT = 0xE5AD64B7                         -- what stands in the place "truckbed" when it is the flat bed
  local function real(car)
    local ok, key = pcall(vh.model_key, car)
    return ok and key ~= nil and there(car) and key == vh.find_model("towtruck")
  end
  local function bedOf(car)                       -- nil: the game does not say
    local v = try("_UNNAMED::_GET_VEHICLE_CUSTOMIZATION_VALUE_BY_KEY", car, vh.joaat("truckbed"))
    return type(v) == "number" and v ~= 0 and v & 0xFFFFFFFF or nil
  end
  local changed = {}                              -- car as text -> until when its body is not asked for: the game says the old one a moment longer
  function X.deck(car)
    if not real(car) then return nil end
    if vh.ticks() < (changed[tostring(car)] or 0) then return BED end
    local v = bedOf(car)
    return (v == nil or v == FLAT) and BED or nil
  end
  -- All parts of a truck with the flat bed, as the game itself made it (read on 2026-12-31).
  local PARTS =
    "10E5910D 1247CADC 12658DF 14D5CA7F 19ACF96A 19E54102 1A082A9E 1A23786 1AEBDE79 1B246F88 1B4F4A9E 1C06D296 1DC5EED7 202D297 232BE68A 240DEA09 " ..
    "2798DA69 2A99048E 2C6F452A 2E64F7B5 312FCC96 3174597A 33F70E84 34060C1E 39C92275 42F9FBFD 43598A94 44C046E7 44DC2597 4747B671 4B253772 4C4C75AC " ..
    "4C8DBFE7 4F3402E4 5131CA5F 52AB420 56DA48E9 582AE550 5AA7D621 5AFC18DA 5B57D780 5D9DF3EC 5DBE22D4 5E7B5550 5F50F71 61385E2C 670D140A 674D1AA8 " ..
    "683F9392 68BC3B8F 69D30398 6A043B0A 6A194335 6E48E7FB 6E9DF9E4 6EA87D37 6FDFBF3F 7062DED2 721B6413 74151025 74B11AFA 74CAE11C 76CCD1B1 77F205B7 " ..
    "785D7AF9 78A686BB 7A3890C1 7A6EFF2 7BA71410 7D8C9097 80A306CF 818C605F 866734BD 86DC1A2A 88E5EE5 89F88AB3 8B1EA617 8B846DF6 8C93750A 8F6C99F0 " ..
    "8FD33B2 99F16C5D 9C603D28 9D4BF146 9D89FB38 9DBF0777 9F3E274A A31539F1 A63D93E7 A6476245 A98E959D ADCC14 B53C3796 B7EC0DD7 BC9E52E4 BCF151CD " ..
    "C009CBE2 C3598EA2 C37BFB6B CBA0E700 CC77E5BB CD31F242 CDA4098 CDD72D77 D2A86560 D2F9D6BD D4B6F95 D8C8E9C1 D8F61C7F DB7DEFCC DC4AC3FF DC67ECA1 " ..
    "DC70043B DC85D01 DEC53F71 E138BB4 E27A9E34 E30E74A6 E33F9CD7 E5AD64B7 E5AF301 E5BD33D5 E7250C34 EAC207E8 EB3CE8A EDB789E7 EF84A368 F20D3E14 " ..
    "F25D3737 F2CD8E3E F33FD98E F3DD47EF F5AD699F F6F10845 F6F331D F720BF0E F9FE7907 FAE7257C FAE74955 FB76CEB1 FDC9D78A"
  -- Another body than the flat bed: off with what does not belong to it, on with the rest. In the game on 2026-12-31, three times out of three.
  -- true: it has the flat bed.
  function X.bed(car, small)                      -- small: for a measurement, only what stands in the four places that differ to the eye
    if not real(car) then return false end
    local v = bedOf(car)
    if v == nil or v == FLAT then return true end
    if not vh.has("vehicle_parts") or not vh.has("add_part") or not vh.has("remove_part") then return false end
    local list = vh.vehicle_parts(car)
    if type(list) ~= "table" or #list == 0 then return false end
    local want, on = {}, {}
    for word in PARTS:gmatch("%x+") do want[tonumber(word, 16)] = true end
    for _, p in ipairs(list) do on[p & 0xFFFFFFFF] = p end
    if small then
      for _, place in ipairs({vh.joaat("truckbed"), vh.joaat("cargo"), vh.joaat("paint1_colour")}) do
        local now = try("_UNNAMED::_GET_VEHICLE_CUSTOMIZATION_VALUE_BY_KEY", car, place)
        if type(now) == "number" and now ~= 0 then vh.remove_part(car, on[now & 0xFFFFFFFF] or now) end
      end
      for _, k in ipairs({FLAT, 0xDC85D01, 0x8FD33B2, 0x8B846DF6}) do vh.add_part(car, k) end
    else
      for k, p in pairs(on) do if not want[k] then vh.remove_part(car, p) end end
      for k in pairs(want) do if not on[k] then vh.add_part(car, k) end end
    end
    for k, t in pairs(changed) do if vh.ticks() > t then changed[k] = nil end end
    changed[tostring(car)] = vh.ticks() + 3000
    H.log(string.format("tow truck: it came with another body (%X), now it gets the flat bed", v))
    return true
  end
  function X.way() return X.WAYS[X.USE] or X.WAYS.pickup end
  function X.cars() return X.way().cars end

  -- The truck that is seen on the pickup that drives; o.driver = false: nobody in it. Answers what it made, or nil and why. In a timer only.
  function X.wrap(car, shellModel, o)
    local key = vh.find_model(shellModel)
    if not key or not there(car) then return nil, "no such vehicle" end
    local p, way = n("ENTITY::GET_ENTITY_COORDS", car, true), n("ENTITY::GET_ENTITY_HEADING", car) or 0.0
    local shell = vh.spawn_vehicle(key, {x = p.x, y = p.y, z = p.z + 3.0}, way)
    if not shell or shell == 0 then return nil, "it could not be made" end
    if not there(car) then vh.delete(shell) return nil, "the pickup is gone" end
    if o and o.bed then try("_UNNAMED::_APPLY_VEHICLE_PRESET_BY_HASH", shell, o.bed) end
    local a, b = H.hook.box(car), H.hook.box(shell)
    -- Their rear bumpers over one another, and its own wheels on the road.
    local d = {shell = shell, off = {x = 0.0, y = a.low.y - b.low.y, z = b.tall - a.tall + 0.02}, since = vh.ticks()}
    n("ENTITY::SET_ENTITY_COLLISION", shell, false, false, false)
    n("ENTITY::ATTACH_ENTITY_TO_ENTITY", shell, car, 0, d.off, {x = 0.0, y = 0.0, z = 0.0}, false, false, false, false, 2)
    n("ENTITY::SET_ENTITY_VISIBLE", car, false)
    n("VEHICLE::SET_VEHICLE_ENGINE_ON", shell, true, true, false)
    n("VEHICLE::SET_VEHICLE_DOORS_LOCKED", shell, 2)
    if not o or o.driver ~= false then
      local who = vh.find_model(DRIVER)
      local ped = who and vh.spawn_ped(who, {x = p.x + 2, y = p.y + 2, z = p.z + 0.5}, way)
      if ped and ped ~= 0 then
        n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", ped, true)
        if there(shell) then n("PED::SET_PED_INTO_VEHICLE", ped, shell, -1) d.driver = ped else vh.delete(ped) end
      end
    end
    d.health = tonumber(try("ENTITY::GET_ENTITY_HEALTH", shell))
    return d
  end
  -- It becomes a truck that stands there; now: taken away at once instead, where nobody looks.
  function X.unwrap(d, now)
    if not d or d.over then return end
    d.over = true
    for _, e in ipairs({d.driver or 0, d.shell}) do
      if there(e) then
        if now then vh.delete(e)
        else
          if e == d.shell then
            n("ENTITY::DETACH_ENTITY", e, true, true)
            n("ENTITY::SET_ENTITY_COLLISION", e, true, true, false)
            n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", e, true, 0, false)
          else n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", e, false) end
          vh.release(e)
        end
      end
    end
  end
  function X.hit(d)                              -- somebody shot at it or drove into it
    if not d or d.over then return false end
    local h = there(d.shell) and tonumber(try("ENTITY::GET_ENTITY_HEALTH", d.shell))
    return h ~= nil and d.health ~= nil and h < d.health - 5
  end

  -- What crew.lua asks: u has its vehicle, before it drives.
  function X.dress(u)
    X.bed(u.car)
    local w = X.way()
    if not w.shell or not there(u.car) then return end
    if u.shell then X.unwrap(u.shell, true) u.shell = nil end      -- another pickup took over
    local d, why = X.wrap(u.car, w.shell, {bed = w.bed})
    if not d then return H.log("tow truck: not dressed up: " .. tostring(why)) end
    if u.state == "gone" then return X.unwrap(d, true) end
    u.shell = d
  end
  function X.body(u) local d = u.shell if d and not d.over and there(d.shell) then return {body = d.shell, shift = d.off} end return {deck = X.deck(u.car)} end
  -- The job is over, and the pickup drives off with its crew: the truck stays on it until nobody sees them, or somebody hits it. Never a pickup that is
  -- driven and not to be seen: when the truck comes off, the pickup and who sits in it go in the same moment.
  local rolling, ROLL = {}, 180000
  local function off(d, now)
    X.unwrap(d, now)
    for _, e in ipairs(d.men) do if there(e) then if vh.has("take_back") then vh.take_back(e) end vh.delete(e) end end
    if there(d.car) then n("ENTITY::SET_ENTITY_VISIBLE", d.car, true) if vh.has("take_back") then vh.take_back(d.car) end vh.delete(d.car) end
  end
  function X.ended(u)
    local d = u.shell
    if not d then return end
    u.shell = nil
    d.car, d.men, d.till = u.car, {}, vh.ticks() + ROLL
    for _, p in ipairs(u.crew or {}) do if there(p) and n("PED::IS_PED_IN_ANY_VEHICLE", p, false, false, false) == true then d.men[#d.men + 1] = p end end
    if u.driver then d.men[#d.men + 1] = u.driver end
    rolling[#rolling + 1] = d
  end
  function X.rolls(now)                          -- twice a second while one does
    for i = #rolling, 1, -1 do
      local d = rolling[i]
      local unseen = there(d.shell) and not H.S.seen(n("ENTITY::GET_ENTITY_COORDS", d.shell, true))
      if not there(d.car) or not there(d.shell) or unseen or X.hit(d) or now > d.till then table.remove(rolling, i) off(d, unseen) end
    end
  end
  function X.stop() for i = #rolling, 1, -1 do local d = table.remove(rolling, i) off(d, true) end end
  vh.every(500, function() if #rolling > 0 then X.rolls(vh.ticks()) end end)
  return X
end
