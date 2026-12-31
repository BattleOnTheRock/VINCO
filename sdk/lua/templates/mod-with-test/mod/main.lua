-- My tested mod: settings, one action, and a way without the permission the player may refuse.
vh.settings{title = "My tested mod",
  {id = "gift", label = "How much", min = 50, max = 500, step = 50, default = 100, unit = "$"},
  rows = function(page, cfg)                     -- cfg.gift is what the player chose
    page:action("Give me something", function()
      if not vh.allowed("cash") then return vh.notify("Not possible: you have not allowed it") end
      local ok, why = vh.cash_add(cfg.gift)
      vh.notify(ok and "Here you are" or "That did not work: " .. why)
    end)
  end,
}
