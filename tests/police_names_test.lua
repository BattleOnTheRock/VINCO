-- police.lua of Better Life over all names of people the game has (VINCO_ModelNames.tsv): who counts as police and who does not. The file
-- lies in several mods (tests/stage_copies_test.py compares them all; two are looked at here), because a part reads only its own folder: the copies must be the same, be used, and be allowed to be read.
-- Run: lua tests/police_names_test.lua <mods-builtin/scripts/better-life/parts> <VINCO_ModelNames.tsv>
local PARTS = {"hardcore", "traffic-law"}
local failed, checks = 0, 0
local function expect(ok, what)
  checks = checks + 1
  if not ok then failed = failed + 1 end
  print((ok and "ok    " or "FAIL  ") .. what)
end
local function read(path)
  local file = assert(io.open(path, "rb"))
  local text = file:read("a")
  file:close()
  return (text:gsub("\r\n", "\n"))
end

local first = read(arg[1] .. "/" .. PARTS[1] .. "/police.lua")
for _, part in ipairs(PARTS) do
  local folder = arg[1] .. "/" .. part .. "/"
  expect(read(folder .. "police.lua") == first, part .. ": its police.lua is the same as in " .. PARTS[1])
  expect(read(folder .. "main.lua"):find('vh.read_file("police.lua")', 1, true) ~= nil, part .. ": uses it")
  expect((read(folder .. "manifest.ini"):match("\npermissions[^\n]*") or ""):find("files", 1, true) ~= nil, part .. ": may read files")
end

-- Every name of a person that holds one of these letters is looked at: it is police, or it stands in the list of those who are not.
-- A new name of a later game version that fits neither fails here, so that somebody decides.
local LETTERS = {"polic", "cop", "swat", "deput", "sheriff", "tactical", "trooper", "marshal"}
local OTHERS = {
  "^s_m_x_aa_coastguardtactical%l+_%d+$",                      -- the coast guard is not the police
  "^s_m_x_aa_securityguardgolfmarshal_%d+$", "^cs_fire_marshal$",
  "^ex_discopa_m_%d+$", "^m_air_scope_m_%d+$",                 -- the letters by chance
}
local WANTED = {"policeambient", "policedispatch", "policebeach", "policebike", "policeboat", "policeairport", "policehelicopter", "policelighttactical", "policeairporttacticallight",
                "tacticallight", "tacticalheavy", "armoredswat", "lightarmoredswat", "mmcops", "copsc", "deputy", "dirtycop", "dirtycops"}
local isPolice, namedPolice = load(first, "=police")()({model_key = function(p) return p.key end, model_name = function(key) return key ~= 0 and "s_m_x_ca_policeambient_00" or nil end})
local people, police, kinds, open, wrong = 0, 0, {}, {}, {}
for line in read(arg[2]):gmatch("[^\n]+") do
  local name = line:match("^ped\t[^\t]*\t[^\t]*\t([^\t]+)")
  if name then
    people = people + 1
    local other, letters = false, false
    for _, pattern in ipairs(OTHERS) do other = other or name:find(pattern) ~= nil end
    for _, part in ipairs(LETTERS) do letters = letters or name:find(part, 1, true) ~= nil end
    if namedPolice(name) then
      police = police + 1
      for word in name:gmatch("[^_]+") do kinds[word] = true end
      if other or not letters then wrong[#wrong + 1] = name end
    elseif letters and not other then open[#open + 1] = name end
  end
end
expect(people > 2000, people .. " names of people read")
expect(police >= 110 and police <= 150, police .. " of them are police")
expect(#wrong == 0, "nobody else is taken for police: " .. table.concat(wrong, " "))
expect(#open == 0, "nobody is left out without a reason: " .. table.concat(open, " "))
for _, word in ipairs(WANTED) do expect(kinds[word], "the game has them and they count: " .. word) end
expect(isPolice({key = 5}) and isPolice({key = 5}), "a person by the model")
-- The group of the game: officers without such a name count, those who guard a prison do not (2026-12-29).
do
  local names = {[1] = "a_m_y_someone_00", [2] = "s_m_m_guard_prison_00", [3] = "s_f_x_vc_policedispatch_00", [4] = "s_m_x_aa_securityguardprison_00"}
  local cop = load(first, "=police")()({model_key = function(p) return p.key end, model_name = function(key) return names[key] end, native = function(name, p) return p.group end})
  local COP = 0xA49E591C
  expect(cop({key = 1, group = COP}) and cop({key = 1, group = COP - 0x100000000}), "of the group COP, signed or not: an officer")
  expect(not cop({key = 1, group = 7}) and cop({key = 9, group = COP}) and not cop({key = 9, group = 7}), "the same model outside the group: no; a model without a name: the group decides")
  expect(not cop({key = 2, group = COP}) and not cop({key = 4, group = COP}), "guards: no")
  expect(cop({key = 3, group = COP}) and cop({key = 3, group = 7}), "those the game sends out: officers (2026-12-30)")
end
expect(isPolice({}) == false and isPolice({key = 0}) == false, "no model, or one without a name: no")

print(string.format("police_names_test: %s (%d checks, %d failed)", failed == 0 and "PASS" or "FAIL", checks, failed))
os.exit(failed == 0 and 0 or 1)
