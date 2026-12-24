-- Who somebody is, told from the name of their model, and how they are by nature. Plain Lua without a call of the game, so any
-- mod can copy this file. VINCO, PolyForm Noncommercial 1.0.0.
--   local people = load(vh.read_file("people.lua"), "=people")()
--   people.read("a_f_o_ca_touristsnowbird_mixed_mixed_mid_00")  ->  {kind = "tourist", woman = true, old = true, ...}
--   people.nature(tostring(ped))                                ->  "easy", "chatty": the same person stays the same
--   people.name(tostring(ped), true)                            ->  a first name for her, always the same one
-- A street model is called a_f_x_aa_touristbeachpop_mixed_mixed_mid_00: a = passer-by, s = at work, g = gang; m, f, o = man,
-- woman, other; x, y, m, o = any age, young, middle, old; aa = everywhere or a part of the state; the theme; the money (low,
-- mid, high). The words come from the 939 kinds of people in our own list of the
-- game's models (VINCO_ModelNames.tsv).

local M = {}

-- The first match counts. kind: one word for what they are; also: more words that are true for them.
-- s_ people first by their work, then everybody by the theme of their clothes.
local WORK = {
  {"policedispatch", "police"}, {"policeambient", "police"}, {"police", "police"}, {"sheriff", "police"}, {"swat", "police"}, {"tacticallight", "police"},
  {"tacticalheavy", "police"}, {"trooper", "police"}, {"detective", "police"},
  {"coastguard", "soldier"}, {"navy", "soldier"}, {"army", "soldier"}, {"military", "soldier"},
  {"firefight", "fire"}, {"emt", "medic"}, {"medic", "medic"}, {"nurse", "medic"}, {"doctor", "medic"}, {"paramedic", "medic"},
  {"securityguard", "guard"}, {"privatesecurity", "guard"}, {"staffsecurity", "guard"}, {"bouncer", "guard"}, {"security", "guard"}, {"armored", "guard"},
  {"guard", "guard"},
  {"taxidriver", "driver"}, {"driverbus", "driver"}, {"deliverydriver", "driver"}, {"postalworker", "driver"}, {"valet", "driver"}, {"rydeme", "driver"},
  {"trucker", "driver"}, {"parkingattendant", "driver"},
  {"barista", "shop"}, {"shopkeeper", "shop"}, {"bankteller", "shop"}, {"restaurant", "shop"}, {"waiter", "shop"}, {"waitress", "shop"}, {"bartender", "shop"},
  {"cashier", "shop"}, {"hotelstaff", "shop"}, {"airline", "shop"}, {"clerk", "shop"}, {"barstaff", "shop"}, {"gymstaff", "shop"}, {"marinastaff", "shop"},
  {"stripclub", "party"}, {"clubdj", "party"},
  {"officeworker", "office"},
  {"genmech", "worker"}, {"mechanic", "worker"}, {"construction", "worker"}, {"warehouse", "worker"}, {"cleaner", "worker"}, {"landscap", "worker"},
  {"farmworker", "worker"}, {"contractor", "worker"}, {"janitor", "worker"}, {"dock", "worker"},
}
local THEME = {
  {"touristbeach", "tourist", "beach"}, {"touristsexy", "tourist", "beach"}, {"touristnightlife", "tourist", "party"}, {"tourist", "tourist"}, {"snowbird", "tourist"},
  {"vagrant", "poor"}, {"homeless", "poor"}, {"junkie", "poor", "odd"}, {"tweaker", "poor", "odd"}, {"unstable", "poor", "odd"},
  {"criminalscammer", "crook", "seller"}, {"criminal", "crook"}, {"protest", "local", "angry"},
  {"sugardaddy", "rich", "party"}, {"wealthy", "rich"}, {"bigshot", "rich"}, {"yacht", "rich", "beach"}, {"plasticsurgery", "rich"}, {"entrepreneur", "rich", "seller"},
  {"artbuyer", "rich", "artist"}, {"golfer", "rich", "sport"}, {"celebrity", "rich"},
  {"corporate", "office"},
  {"vicecityphony", "party", "vain"}, {"sugarbaby", "party", "vain"}, {"nightlife", "party"}, {"raver", "party"}, {"partyredneck", "party", "rural"}, {"clubber", "party"},
  {"hypebeast", "street", "vain"}, {"hiphop", "street", "music"}, {"streetwear", "street"}, {"skate", "street", "sport"}, {"townersstreet", "street"},
  {"streetartist", "artist", "street"}, {"hipster", "artist"}, {"artist", "artist"}, {"rydeme", "driver"},
  {"activewear", "sport"}, {"fitness", "sport"}, {"yoga", "sport"}, {"basketball", "sport", "street"}, {"cyclist", "sport"}, {"sportsfan", "sport", "fan"},
  {"rural", "rural"}, {"trailerpark", "rural", "poor"}, {"gladesmen", "rural"}, {"hunter", "rural"}, {"fishing", "rural", "fisher"}, {"mudpark", "rural", "party"},
  {"motorcycle", "rural", "biker"}, {"farm", "rural"},
  {"retiree", "local", "old"}, {"nudist", "local", "odd"}, {"beachpop", "beach"}, {"beach", "beach"}, {"swim", "beach"},
}
local WORKS = {police = true, soldier = true, fire = true, medic = true, guard = true, driver = true, shop = true, worker = true}

-- MODEL: the name of a person's model, or nil when it has none; MAN: what the game says, used when the name does not tell.
function M.read(model, man)
  local p = {kind = "local", age = "grown", money = "mid", area = "aa", model = model or ""}
  local name = string.lower(model or "")
  local group, sex, age, rest = name:match("^([asgu])_([mfo])_([a-z])_(.+)$")
  if not group then group, sex, rest = name:match("^([a-z]+)_([mfo])_(.+)$") end
  local area, theme = (rest or ""):match("^(%l%l)_(.+)$")
  if area then p.area, rest = area, theme end
  rest = rest or name
  if sex == "f" or (sex ~= "m" and man == false) then p.woman = true else p.man = true end
  local function use(list)
    for _, r in ipairs(list) do
      if rest:find(r[1], 1, true) then
        p.kind = r[2]
        for i = 2, #r do p[r[i]] = true end
        return true
      end
    end
  end
  if group == "g" then p.kind, p.gang = "gang", true
  elseif group == "a" then
    if not use(THEME) then p["local"] = true end
    if rest:find("_swim_", 1, true) then p.beach = true end
    if p.kind == "tourist" and rest:find("nightlife", 1, true) then p.party = true end
  elseif group == "s" then
    if not use(WORK) and not use(THEME) then p.kind, p.worker = "worker", true end
  elseif not use(WORK) and not use(THEME) then p["local"] = true end
  p.works = WORKS[p.kind] or nil
  if age == "y" then p.age, p.young = "young", true elseif age == "o" or p.old then p.age, p.old = "old", true end
  if rest:find("_low_", 1, true) or p.poor then p.money = "low" elseif rest:find("_high_", 1, true) or p.rich then p.money = "high" end
  p.broke = p.money == "low" or nil
  p.cuban = rest:find("cuban", 1, true) and true or nil
  return p
end

-- What the panel shows for the kind. English in the code, the menu translates it.
M.LABEL = {tourist = "Tourist", poor = "Down on their luck", crook = "Shady type", rich = "Well-off", office = "Office worker", party = "Night owl", street = "From the block",
  artist = "Creative type", sport = "Sporty", rural = "From the country", beach = "Beach regular", police = "Police", soldier = "In uniform", fire = "Fire service", medic = "Medical staff",
  guard = "Security guard", driver = "Driver", shop = "Staff", worker = "At work", gang = "Gang member", ["local"] = "Local"}

-- ---------------------------------------------------------------------------------------------------- by nature
-- KEY is tostring(ped), "entity 000001D5...:000000...": two numbers. The first throw is the one of the menu's own talk menu
-- (talk_menu.inc, talkTemper), so both of them find the same person easy-going, nervous or hot-headed.
local function numbers(key)
  local a, b = tostring(key):match("(%x+):(%x+)%s*$")
  return tonumber(a or "0", 16) or 0, tonumber(b or "0", 16) or 0
end
function M.throw(key, salt)
  local a, b = numbers(key)
  local h = (a ~ (b * 0x9E3779B97F4A7C15)) * 0xBF58476D1CE4E5B9
  if salt and salt ~= 0 then h = (h ~ (h >> 29)) * 0x94D049BB133111EB + salt * 0x9E3779B97F4A7C15; h = (h ~ (h >> 32)) * 0xBF58476D1CE4E5B9 end
  return ((h >> 40) & 0xFFFFFF) % 100              -- 0 to 99, always the same for the same person
end
function M.nature(key)
  local v, w = M.throw(key), M.throw(key, 1)
  return v < 55 and "easy" or v < 80 and "nervous" or "hot", w < 40 and "chatty" or w >= 75 and "quiet" or nil
end

local MEN = {"Alex", "Andre", "Ben", "Carlos", "Chris", "Danny", "Darnell", "Diego", "Eddie", "Felix", "Frank", "Gus", "Hank", "Hector", "Ivan", "Jake", "Jamal", "Jorge",
  "Kevin", "Leon", "Luis", "Manny", "Marcus", "Mike", "Nate", "Omar", "Oscar", "Pete", "Rafa", "Ray", "Rico", "Sam", "Theo", "Tony", "Vince", "Walt"}
local WOMEN = {"Abby", "Alma", "Amber", "Bea", "Carla", "Carmen", "Dana", "Dee", "Elena", "Ella", "Faye", "Gina", "Gloria", "Hazel", "Ines", "Jade", "Joy", "Kayla",
  "Kim", "Lena", "Lola", "Luz", "Mara", "Mia", "Naomi", "Nina", "Paula", "Rita", "Rosa", "Ruby", "Sasha", "Sofia", "Tess", "Tina", "Vera", "Zoe"}
function M.name(key, woman)
  local list = woman and WOMEN or MEN
  local a = M.throw(key, 2) * 100 + M.throw(key, 3)
  return list[a % #list + 1]
end

return M
