-- Injuries, at the clinic and afterwards: a treatment takes its time, the doctor asks how it happened, and wounds are still there after a break.
--   C.time(minutes, caption)  dark for two seconds, and the game's clock moves on
--   C.talk(name, kind)        the doctor's questions (doctor.lua); C.told: what came of it, C.fresh(): the next visit
--   C.save(lists)             what each of the two leads has, with the hour of the game; C.back(): the same again, unless the save is older
-- H: {S, n, me, cfg = function, mission}
return function(vh, H)
  local S, n, me = H.S, H.n, H.me
  local C = {told = nil, busy = nil}
  local questions = load(vh.read_file("doctor.lua"), "=doctor")()(vh)

  -- ---------------------------------------------------------------- time
  function C.time(minutes, caption)
    local ped = me()
    if not ped or C.busy or not H.cfg().time or H.mission() or minutes < 1 then return false end
    C.busy = ped
    vh.after(0, function()
      vh.dim(1, 500, caption)
      n("ENTITY::FREEZE_ENTITY_POSITION", ped, true)
      vh.wait(900)
      if C.busy == ped then n("CLOCK::ADD_TO_CLOCK_TIME", minutes // 60, minutes % 60, 0) vh.wait(1200) end
      C.release()
    end)
    return true
  end
  function C.release()                           -- on every way out: nobody stays in the dark
    local ped = C.busy
    if not ped then return end
    C.busy = nil
    if S.there(ped) then n("ENTITY::FREEZE_ENTITY_POSITION", ped, false) end
    vh.dim(0, 700)
  end

  -- ---------------------------------------------------------------- the questions
  function C.talk(name, kind, done)
    questions.ask{name = name, kind = kind, on_done = function(r)
      C.told = r.asked > 0 and r or nil
      if r.lied then vh.emit("calm", {by = -0.15}) end
      done()
    end}
  end
  function C.fresh() C.told = nil questions.close() end
  function C.factor() return C.told and C.told.clear and 0.9 or 1 end      -- it knows where to look: a tenth less
  function C.verdict()
    local r = C.told
    if not r then return "" end
    if r.lied then return ". The doctor smells the drink: the painkillers will make you sick" end
    if r.wrong then return ". The doctor does not believe a word" end
    return r.clear and ". The doctor knows where to look: a tenth less" or ". You did not tell everything"
  end

  -- ---------------------------------------------------------------- after a break
  local KEEP = {"kind", "part", "name", "bleed", "inner", "severe", "broken", "splint", "bandaged", "lung", "dizzy", "sprain", "done", "zone", "side", "cause", "heavy", "burn"}
  local last
  function C.save(lists, force)                  -- lists: whose -> wounds
    local now = vh.ticks()
    if not force and last and now - last < 30000 then return end      -- each one is a write to the disk; what changes a wound is written at once (force)
    last = now
    local out, some = {}, false
    for who, list in pairs(lists) do
      out[who] = {}
      for i, w in ipairs(list) do
        local c = {}
        for _, k in ipairs(KEEP) do c[k] = w[k] end
        out[who][i], some = c, true
      end
    end
    vh.store.set("course", some and {minute = S.minute(), lists = out} or nil)
  end
  function C.back()                              -- -> whose -> wounds; nil: nothing, or it had not happened yet in this save
    local v = vh.store.get("course", nil)
    if type(v) ~= "table" or type(v.lists) ~= "table" or not H.cfg().stay then return end
    local passed = S.minute() - (tonumber(v.minute) or 1e9)
    if passed < 0 or passed > 7200 then return end
    local out = {}
    for who, list in pairs(v.lists) do
      out[who] = {}
      for _, w in ipairs(type(list) == "table" and list or {}) do
        if type(w) == "table" and type(w.name) == "string" and type(w.kind) == "string" and w.kind ~= "graze" then
          w.bleed, w.at = w.inner and math.min(0.2, tonumber(w.bleed) or 0) or 0, vh.ticks()      -- nobody bleeds to death on a loading screen
          w.bandaged = true
          if H.clean then H.clean(w) end         -- a field that makes no sense goes, the wound stays
          out[who][#out[who] + 1] = w
        end
      end
    end
    return out
  end
  return C
end
