-- Licence and wallet, the papers of the offices: identity card, passport and fishing licence, and the states every card of the wallet has.
--   states     valid, runs out soon, run out, withdrawn, lost, provisional, forged (and blocked, when somebody orders in your name). One list
--              for all cards, so that each says the same in the same words. A card that is valid, about to run out or provisional counts
--   identity   everybody has one. Date of birth and number are made up for each character and stay; the address is the one the town hall has,
--              else your home (event "address"). It runs out, can be lost, and a new one is a provisional paper first
--   passport   ordered with an identity card that counts, three days in the making. It proves who you are while the card is away
--   fishing    bought at once with a paper that says who you are. What asks for it: water.lua
-- Kept in my.own, for each character: {days, born, roll, home, town, id, passport, fishing, water}. days count also before you have chosen
-- whether you have a driving licence. Each card: {since, left, card = "here", "lost" or "paper", paper = days, making = days, hold = days}.
-- A picture of yourself is on the identity card once you had one taken (portrait.lua); until then the place for it shows a sign (face).

return function(vh, S, H)
  local Q = {}
  Q.KIND = {
    id = {name = "Identity card", office = "Citizens' office", letter = "L", days = 112, renew = 25, again = 30},
    passport = {name = "Passport", office = "Passport office", letter = "A", days = 168, first = 130, renew = 110, again = 60, wait = 3},
    fishing = {name = "Fishing licence", office = "Wildlife office", letter = "F", days = 28, first = 17, renew = 17, again = 5},
  }
  Q.ORDER = {"id", "passport", "fishing"}
  local STATE = {valid = {"valid", "good"}, soon = {"runs out soon", "warn"}, expired = {"run out", "bad"}, withdrawn = {"withdrawn", "bad"}, lost = {"lost", "bad"}, provisional = {"provisional", "warn"},
                 forged = {"forged", "warn"}, blocked = {"blocked", "bad"}, making = {"being made", "warn"}, none = {"none", "quiet"}}
  local COUNTS = {valid = true, soon = true, provisional = true}
  local SOON = 3
  local MONTH = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"}

  -- c: {left, card, making, hold, forged, blocked}, or nil: there is none. -> the state, its word, its tone
  function Q.state(c)
    local s = not c and "none" or c.forged and "forged" or (c.making or 0) > 0 and "making" or (c.hold or 0) > 0 and "withdrawn" or c.left and c.left < 1 and "expired" or c.blocked and "blocked"
      or c.card == "lost" and "lost" or c.card == "paper" and "provisional" or c.left and c.left <= SOON and "soon" or "valid"
    return s, STATE[s][1], STATE[s][2]
  end
  -- The game counts its years from 1970 (seen on 2026-12-30: 15 April 1970). Written down it is 56 more: 2026 has the same weekdays and leap years.
  function Q.date(day)                            -- S.day() the other way round: 12 May 1994
    local era = day // 146097
    local doe = day - era * 146097
    local yoe = (doe - doe // 1460 + doe // 36524 - doe // 146096) // 365
    local doy = doe - (365 * yoe + yoe // 4 - yoe // 100)
    local mp = (5 * doy + 2) // 153
    local m = mp < 10 and mp + 3 or mp - 9
    local year = yoe + era * 400 + (m <= 2 and 1 or 0)
    if S.day() < 730485 then year = year + 56 end  -- today is before March 2000: the birthday goes with it
    return string.format("%d %s %d", doy - (153 * mp + 2) // 5 + 1, MONTH[m], year)
  end

  -- ---------------------------------------------------------------- what is kept
  local function hash(what) return vh.joaat(what .. tostring(H.who())) & 0x7FFFFFFF end
  local function whole(v) return math.floor(tonumber(v) or 0) end
  function Q.own()
    local my = H.my()
    if not my then return nil end
    local o = my.own
    if type(o) ~= "table" then o = {} my.own = o end
    o.days = whole(o.days)
    if type(o.water) ~= "table" then o.water = {} end
    if type(o.id) ~= "table" then                 -- the first look at it: whoever begins at nothing has a new one, all others have had theirs for a while
      local ago = vh.better and vh.better.fresh and vh.better.fresh() and 0 or 5 + hash("since") % 40
      o.id = {since = o.days - ago, left = Q.KIND.id.days - ago, card = "here"}
    end
    if not tonumber(o.born) then o.born = S.day() - (25 + hash("age" .. whole(o.roll)) % 12) * 365 - hash("born" .. whole(o.roll)) % 365 end
    return o
  end
  function Q.another()                            -- another date of birth
    local o = Q.own()
    o.roll, o.born = whole(o.roll) + 1, nil
    Q.own()
    H.changed()
  end
  local function runs() return H.cfg.papers ~= false end
  function Q.of(k)                                -- a card as Q.state wants it
    local o = Q.own()
    local c = o and o[k]
    if type(c) ~= "table" then return nil end
    return {left = runs() and tonumber(c.left) or nil, card = c.card, making = c.making, hold = c.hold, blocked = k ~= "fishing" and H.my().blocked == true or nil}
  end
  function Q.counts(k) return COUNTS[(Q.state(Q.of(k)))] == true end
  function Q.known() return Q.counts("id") or Q.counts("passport") end      -- can you say who you are

  -- ---------------------------------------------------------------- the address: the town hall's word first, then your home
  vh.on("address", function(_, v)
    local o = type(v) == "table" and type(v.name) == "string" and Q.own()
    if not o then return end
    local at = (v.name .. (type(v.area) == "string" and v.area ~= "" and ", " .. v.area or "")):sub(1, 40)
    while not utf8.len(at) do at = at:sub(1, -2) end
    if o.home ~= at then o.home = at H.save() end
  end)
  function Q.town(list)                           -- the documents of City services: is an address registered?
    local o, at = Q.own(), nil
    if not o then return end
    for _, d in ipairs(list) do if type(d) == "table" and d.id == "address" and type(d.sub) == "string" and d.sub ~= "" then at = d.sub:sub(1, 40) end end
    if o.town ~= at then o.town = at H.save() end
  end
  function Q.address() local o = Q.own() return o.town or o.home or "no fixed address" end
  function Q.sign()                               -- A. Rivera
    local name = H.holder()
    local first, last = name:match("^(%S+).*%s(%S+)$")
    if not first then return name end
    return first:sub(1, (utf8.offset(first, 2) or 2) - 1) .. ". " .. last
  end
  function Q.number(letter, every)                -- new papers have other numbers
    return string.format("%s%d-%04d", letter, vh.joaat("licence" .. tostring(H.who())) % 90 + 10, (vh.joaat(letter .. tostring(H.who()) .. (H.my().serial or "")) % 8999) + (every or 1))
  end
  function Q.since(c) return Q.date(S.day() - math.max(0, Q.own().days - whole(c.since))) end
  function Q.till(left) return not left and "never" or Q.date(S.day() + left) end

  -- ---------------------------------------------------------------- the cards
  function Q.card(k)
    local c, kind = Q.own()[k], Q.KIND[k]
    if type(c) ~= "table" then return nil end
    local s, word, tone = Q.state(Q.of(k))
    local made = s ~= "making"
    local f = {{"Born", Q.date(Q.own().born)}, {"Number", made and Q.number(kind.letter) or "-"}}
    f[3] = k == "id" and {"Address", Q.address()} or k == "passport" and {"Nationality", "United States"} or {"Good for", "Fresh and salt water"}
    f[4], f[5] = {"State", "Leonida"}, {"Issued by", kind.office}
    f[6], f[7] = {"Issued on", made and Q.since(c) or "-"}, {"Valid until", made and Q.till(runs() and c.left or nil) or "-"}
    f[8] = {"Signature", Q.sign()}
    return {kind = "card", paper = true, face = k == "id" and H.portrait and H.portrait.whose() or k ~= "fishing" or nil, text = kind.name, sub = H.holder(), right = word, tone = tone, fields = f}, s
  end

  -- ---------------------------------------------------------------- order, renew, lose
  local function days(d) return H.days(d) end
  local function mail(k, subject, text) vh.emit("mail", {from = "licence", sender = Q.KIND[k].office, subject = subject, text = text, app = "licence.wallet", path = k}) end
  local function say(k, text) vh.notify(Q.KIND[k].office .. ": " .. text) end
  function Q.whyNot(k)                            -- why no first one can be had
    local o = Q.own()
    if type(o[k]) == "table" then return "You have one" end
    if k == "fishing" and whole(o.water.ban) > 0 then return "Nobody gives you one for " .. days(o.water.ban) end
    if k == "passport" and not Q.counts("id") then return "First put your identity card in order" end
    if not Q.known() and not (H.my().mode and H.status("car") == "valid") then return "They want to see who you are" end
    return nil
  end
  function Q.order(k)
    local kind = Q.KIND[k]
    local why = Q.whyNot(k)
    if why then say(k, why) return false end
    if not H.pay(kind.first, kind.name, kind.office) then return false end
    local o = Q.own()
    o[k] = {since = o.days, left = kind.days, card = "here", making = kind.wait}
    say(k, kind.wait and "your passport is being made. It comes in three days" or "your licence is in the wallet")
    H.changed()
    return true
  end
  function Q.whyNoRenew(k)
    local c = Q.of(k)
    if not c or (c.making or 0) > 0 then return "There is nothing to renew" end
    if (c.hold or 0) > 0 then return "It is withdrawn" end
    if c.card == "lost" then return "Order a new card first" end
    if not c.left then return "It does not run out" end
    return c.left > 5 and "Not before the last five days" or nil
  end
  function Q.renew(k)
    local kind = Q.KIND[k]
    if Q.whyNoRenew(k) or not H.pay(kind.renew, kind.name, kind.office) then return false end
    local o = Q.own()
    o[k].since, o[k].left = o.days, kind.days
    S.undate("paper." .. k)
    say(k, "renewed")
    H.changed()
    return true
  end
  function Q.lose(k)
    local c = Q.own()[k]
    if type(c) ~= "table" or c.card == "lost" or (c.making or 0) > 0 then return end
    c.card, c.paper = "lost", nil
    H.changed()
  end
  function Q.again(k)
    local c, kind = Q.own()[k], Q.KIND[k]
    if type(c) ~= "table" or c.card ~= "lost" or not H.pay(kind.again, kind.name, kind.office) then return false end
    c.card, c.paper = "paper", 3
    say(k, "here is a provisional paper. The new card comes in three days")
    H.changed()
    return true
  end
  function Q.reissue()                            -- another name or other numbers: a new identity card
    local o = Q.own()
    o.id = {since = o.days, left = Q.KIND.id.days, card = "paper", paper = 3}
  end

  -- ---------------------------------------------------------------- the days
  function Q.dates()                              -- for the calendar of Planner
    local o = runs() and Q.own()
    for _, k in ipairs(o and Q.ORDER or {}) do
      local c = type(o[k]) == "table" and o[k]
      if c and tonumber(c.left) and c.left > 0 and c.left <= SOON and not c.making then S.date("paper." .. k, "Renew: " .. Q.KIND[k].name, S.day() + c.left, 12) end
    end
  end
  function Q.day()
    local o = Q.own()
    if not o then return end
    o.days = o.days + 1
    if whole(o.water.ban) > 0 then o.water.ban = o.water.ban > 1 and o.water.ban - 1 or nil end
    for _, k in ipairs(Q.ORDER) do
      local c, kind = o[k], Q.KIND[k]
      if type(c) == "table" then
        if (c.making or 0) > 0 then
          c.making = c.making > 1 and c.making - 1 or nil
          if not c.making then c.since = o.days mail(k, "Your passport", "Here it is. Sign it, and keep it in a dry place.") say(k, "your passport is there") end
        elseif runs() and tonumber(c.left) and c.left > 0 then
          c.left = c.left - 1
          if c.left == SOON and H.cfg.remind then mail(k, kind.name .. " runs out", kind.name .. ": it is valid for 3 more days. You renew it in your wallet.") vh.notify(kind.name .. ": runs out in 3 days")
          elseif c.left == 0 then mail(k, kind.name .. " has run out", kind.name .. ": it is not valid any more. You renew it in your wallet.") vh.notify(kind.name .. ": has run out") end
        end
        if (c.hold or 0) > 0 then
          c.hold = c.hold > 1 and c.hold - 1 or nil
          if not c.hold then mail(k, "Your fishing licence", "The time is over. Your fishing licence counts again.") end
        end
        if (c.paper or 0) > 0 then
          c.paper = c.paper > 1 and c.paper - 1 or nil
          if not c.paper and c.card == "paper" then c.card = "here" mail(k, "Your card", "Here is your new card. Put it away safely.") end
        end
      end
    end
    Q.dates()
  end

  -- ---------------------------------------------------------------- in the wallet
  function Q.notes(add)                           -- what runs out or is missing
    for _, k in ipairs(Q.ORDER) do
      local c = Q.of(k)
      local s, word, tone = Q.state(c)
      if s == "soon" then add(Q.KIND[k].name .. ": " .. days(c.left) .. " left", tone, k)
      elseif s == "expired" or s == "withdrawn" or s == "lost" then add(Q.KIND[k].name .. ": " .. word, tone, k) end
    end
  end
  local ABOUT = {id = "Whoever lives in Leonida has one. It says who you are at every office.", passport = "It proves who you are wherever the identity card does, also while that one is lost.",
                 fishing = "Whoever holds a rod in Leonida needs it. The wildlife office looks now and then, on the bank and on the water."}
  function Q.rows(k, p)                           -- the rows under the card
    local kind, c, s = Q.KIND[k], Q.own()[k], (Q.state(Q.of(k)))
    local function add(it) p[#p + 1] = it end
    local function money(sum) return "$" .. S.cost(sum) end
    if s ~= "none" then add((Q.card(k))) end
    add{kind = "text", text = ABOUT[k]}
    if s == "none" then
      return add{kind = "button", text = "Order it", right = money(kind.first), why = Q.whyNot(k), confirm = kind.name .. " for " .. money(kind.first) .. "?", on = function() Q.order(k) end}
    end
    if s == "making" then return add{kind = "text", text = "It comes in " .. days(c.making) .. "."} end
    if s == "withdrawn" then return add{kind = "text", text = "Withdrawn for " .. days(c.hold) .. ". After that it is valid again by itself.", tone = "bad"} end
    if s == "blocked" then return add{text = "Orders in your name", tone = "bad", open = "theft"} end
    if c.card == "lost" then
      add{kind = "text", text = "The card is lost. Order a new one: you get a provisional paper at once, the card comes in three days."}
      return add{kind = "button", text = "Order a new card", right = money(kind.again), confirm = "Order a new card for " .. money(kind.again) .. "?", on = function() Q.again(k) end}
    end
    if c.card == "paper" then add{kind = "text", text = "Until your card is there, the provisional paper counts. The card comes in " .. days(c.paper or 1) .. "."} end
    if runs() then add{kind = "button", text = "Renew it", right = money(kind.renew), why = Q.whyNoRenew(k), confirm = "Renew it for " .. money(kind.renew) .. "?", on = function() Q.renew(k) end} end
    add{kind = "button", text = "Show it", on = function() Q.show(k) end}
    if c.card == "here" then add{text = "I have lost my card", tone = "quiet", confirm = "Report the card as lost? You need a new one then.", on = function() Q.lose(k) end} end
  end
  local SAID = {valid = "valid", soon = "valid", provisional = "valid", forged = "valid", withdrawn = "suspended", expired = "expired", lost = "valid", blocked = "valid", making = "none", none = "none"}
  function Q.said(k) return SAID[(Q.state(Q.of(k)))] end      -- in the words of the event "licence"
  function Q.show(k)
    local s = (Q.state(Q.of(k)))
    if s == "none" or s == "making" or s == "lost" or s == "blocked" then return vh.notify("Wallet: there is no card to show") end
    vh.emit("paper_shown", {from = "licence", kind = k, state = Q.said(k), forged = false, card = Q.own()[k].card, name = H.holder()})
    vh.notify("You hold it out: " .. Q.KIND[k].name)
  end
  function Q.tell()                               -- for the event "licence"
    local t = {}
    for _, k in ipairs(Q.ORDER) do t[k] = Q.counts(k) and "valid" or Q.said(k) == "valid" and "lost" or Q.said(k) end
    return t
  end
  return Q
end
