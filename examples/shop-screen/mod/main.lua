-- Fruit stall: a small shop with a screen of its own, as a start for shops, cash machines and counters.
-- Example of VINCO (PolyForm Noncommercial 1.0.0). Every function used here stands in docs/lua-api.md, "Screens".

local FRUIT = {                                                -- what there is; a price is in dollars
  {id = "mango", name = "Mango", sub = "Ripe today", price = 3, group = "fresh", tag = "Ripe"},
  {id = "papaya", name = "Papaya", sub = "Half a kilo", price = 5, group = "fresh"},
  {id = "lime", name = "Key limes", sub = "A net of ten", price = 4, was = 6, group = "fresh"},
  {id = "melon", name = "Watermelon", sub = "A whole one", price = 8, group = "fresh", lock = "Sold out until tomorrow"},
  {id = "orange", name = "Orange juice", sub = "Pressed while you wait", price = 6, group = "juice"},
  {id = "coconut", name = "Coconut water", sub = "In its shell", price = 7, group = "juice"},
}
local page = vh.page("Fruit stall")
local cfg                                                      -- the values of the rows below
local basket, receipt = {}, nil                                -- id -> how many; what was bought last, until it is put away

-- The bag is only a number in the store of this mod. A real one could use vh.give_item.
local function bag() return vh.store.get("bag", 0) end

local function sum()                                           -- the lines of the basket, what they cost, how many things
  local lines, total, things = {}, 0, 0
  for _, f in ipairs(FRUIT) do
    local n = basket[f.id] or 0
    if n > 0 then
      lines[#lines + 1] = {text = f.name, count = n, right = n * f.price}
      total, things = total + n * f.price, things + n
    end
  end
  return lines, total, things
end

local function pay()
  local lines, total, things = sum()
  local paid, why = vh.cash_take(total)
  if not paid then return false, why end                       -- false and a reason: the player reads it on the screen
  vh.store.set("bag", bag() + things)
  basket, receipt = {}, {title = "Fruit stall", lines = lines, total = total, text = "Thank you, come again", on = function() receipt = nil end}
end

-- The page, asked when the screen opens, after each press and once a second. It only reads: what changes something is in the functions.
local function view()
  local lines, total = sum()
  local p = {title = "Fruit stall", sub = "Everything from Leonida", right = "$" .. (vh.cash() or 0),
    groups = {{id = "fresh", text = "Fresh fruit"}, {id = "juice", text = "Juice"}},
    basket = {lines = lines, total = total, pay = pay, why = #lines == 0 and "Nothing in it yet" or nil},
    receipt = receipt}
  for _, f in ipairs(FRUIT) do
    p[#p + 1] = {text = f.name, sub = f.sub, price = f.price, old_price = f.was, tag = f.tag, group = f.group, lock = f.lock, most = 9,
      count = basket[f.id] or 0, on_count = function(n) basket[f.id] = n end}
  end
  return p
end

-- Two screens with the same page: one stands by itself, the other lies over a shop of the game.
local function closed(why)
  basket, receipt = {}, nil
  vh.log("the stall was closed:", why)                         -- closed, mission, danger, gone, scene or off
end
local stall = vh.screen{id = "stall", name = "Fruit stall", place = "Your own stall", look = "shelf", icon = "bag", colour = 0x3E7F5B, view = view, on_close = closed}
local over = vh.screen{id = "over", name = "Fruit stall", look = "shelf", icon = "bag", colour = 0x3E7F5B, over = "shop_menu", view = view, on_close = closed}

local function open()
  if not stall then return vh.notify("There is no room for another screen") end
  local ok, why = vh.screen_open(stall)
  if not ok then vh.notify("The stall stays shut: " .. why) end
end
page:key("open", "Open the stall", "F11", open)                -- a key, since the screen cannot open while the menu is up
page:status("Fruit in your bag", bag)
cfg = page:settings({
  {id = "over", section = "Settings", label = "Over the game's shops too", default = false, help = "Any shop of the game sells fruit then. Only to try it out."},
})

-- The game's own screens: this one opened or closed.
vh.on("game_screen", function(_, v)
  if cfg.over and over and type(v) == "table" and v.name == "shop_menu" and v.open then vh.screen_open(over) end
end)
