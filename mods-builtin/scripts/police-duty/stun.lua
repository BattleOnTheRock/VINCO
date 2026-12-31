-- Police duty, the stun gun: on duty you may take one, and whoever is hit by it can be cuffed at once. In testing.
--   the gun        "Coil Shocker" of the game's own list (menu/weaponlist.h, flare and stun guns). It needs no permit: Gun permits does not list it
--   take, back     what you had in your hand is remembered and comes back into it when you put the stun gun away, go off duty, or the mod stops.
--                  No gun is ever taken from you. The stun gun stays with your things, because the game has no way to take back one gun alone.
--                  Should the game drop the other one in exchange, you get that back at once, and the stun gun is not offered again
--   stunned        only what the game says itself counts (IS_PED_BEING_STUNNED), and only shortly after you had the stun gun in your hand
--   misuse         on somebody who has given up, who is not armed, or who has nothing to do with it: noted in the duty book and in the shift
-- Does the game not hand it out, or not say that somebody is stunned, everything is as it was before there was one.
return function(vh, H, S)                         -- H: n, log(text, ...), wrong(text), onDuty()
  local n = H.n
  local function say(text) vh.notify("Police duty: " .. text) end
  local Z = {KEY = 0xF591E1D5}
  local EMPTY = 0x5595784F
  local LATE, AFTER = 3000, 2500                  -- ms: you had it in your hand; ms after a shot in which others are looked at
  local had                                       -- {ped, before}: while you have taken it
  local heldAt, shotAt = -1e9, -1e9
  local seen = {}                                 -- the bystanders already noted
  local function has(ped, key) return n("WEAPON::HAS_PED_GOT_WEAPON", ped, key, 0, false) == true end
  local function hand(ped, key) n("WEAPON::SET_CURRENT_PED_WEAPON", ped, key, true, 0, false, false, 0) end
  local function empty(key) return key == nil or key == 0 or key == EMPTY end
  function Z.inHand() local p = S.me() return p ~= nil and vh.weapon(p) == Z.KEY end
  function Z.taken() return had ~= nil end
  function Z.back(why)                            -- nothing may wait here
    local h = had
    had = nil
    if not h or S.me() ~= h.ped or not S.alive(h.ped) then return end
    if vh.weapon(h.ped) == Z.KEY then hand(h.ped, not empty(h.before) and has(h.ped, h.before) and h.before or EMPTY) end      -- another gun in your hand: your own choice
    H.log("stun gun put away: %s", why)
  end
  function Z.why()
    if Z.failed then return "there is no stun gun for you" end
    if not H.onDuty() then return "the stun gun is for duty only" end
    if not S.me() or not S.alive(S.me()) or vh.mission() ~= false then return "not now" end
  end
  function Z.take()                               -- from a timer
    local why = Z.why()
    if why then return say(why) end
    local ped = S.me()
    local before = vh.weapon(ped)
    if before == Z.KEY then before = nil end
    if not has(ped, Z.KEY) then
      local ok, given = pcall(vh.give_weapon, ped, Z.KEY)
      vh.wait(300)
      if S.me() ~= ped or not S.alive(ped) then return end
      if not empty(before) and not has(ped, before) then      -- the game gave it in exchange: never
        pcall(vh.give_weapon, ped, before)
        hand(ped, before)
        Z.failed = true
        H.log("stun gun: the game took the other gun for it, that one is given back, and no stun gun any more")
        return say("no stun gun: you keep your own")
      end
      -- The game hands things out on the side, and 0.3 s were not enough for this one (2026-12-25).
      local till = vh.ticks() + 3000
      while ok and given and not has(ped, Z.KEY) and vh.ticks() < till do
        vh.wait(150)
        if S.me() ~= ped or not S.alive(ped) then return end
      end
      if not ok or not has(ped, Z.KEY) then
        Z.failed = true
        H.log("stun gun: not handed out (%s)", tostring(given))
        return say("there is no stun gun for you. Everything goes on as before")
      end
    end
    had = {ped = ped, before = before or had and had.before}
    hand(ped, Z.KEY)
    H.log("stun gun in the hand, before it %s", empty(before) and "nothing" or string.format("0x%08X", before))
    say("the stun gun is in your hand. Hit them, walk up and cuff them")
  end
  function Z.switch() if had and Z.inHand() then Z.back("by hand"); say("the stun gun is put away") else vh.after(0, Z.take) end end
  -- Is this one stunned, and by you? Asked a few times a second.
  function Z.hit(p)
    if vh.ticks() - heldAt > LATE and not Z.inHand() then return false end
    return n("PED::IS_PED_BEING_STUNNED", p, 0) == true
  end
  function Z.tick(suspect)                        -- four times a second on duty. suspect: the one of the call, who is main.lua's business
    if had and S.me() ~= had.ped then had = nil end
    if not Z.inHand() then return end
    local now, me = vh.ticks(), S.me()
    heldAt = now
    if n("PED::IS_PED_SHOOTING", me) == true then shotAt = now end
    if now - shotAt > AFTER then return end
    for _, p in ipairs(vh.nearby_people(20, 12)) do
      local id = tostring(p)
      if p ~= me and (not suspect or id ~= tostring(suspect)) and not seen[id] and S.alive(p) and n("PED::IS_PED_BEING_STUNNED", p, 0) == true then
        seen[id] = true
        if empty(vh.weapon(p)) then H.wrong("the stun gun on somebody who was not armed") end
      end
    end
  end
  function Z.forget() had, seen, heldAt, shotAt = nil, {}, -1e9, -1e9 end      -- a load: the save knows what you carry
  return Z
end
