-- Car dealers, the people: ten houses of the map with somebody in front, each with a name, a way of dealing and a memory, and one man
-- without a house. What they remember of you is kept for each character ("mem" in the store). No game in here.

return function(vh, H)
  local P = {}
  -- top: what they put on the price list; most: how far they go down; extra: what they rather give than money; look: how much they take off
  -- for a car of yours; push: they show what is above your budget; odds: how easily they give in, out of 100
  P.TEMPERS = {
    honest = {top = 1.00, most = 0.05, look = 1.00, odds = 60, text = "Says what is so. Little to bargain, nothing hidden."},
    proud = {top = 1.02, most = 0.02, look = 0.97, odds = 35, extra = true, text = "Never lowers the price of a good car, but throws something in."},
    sly = {top = 1.07, most = 0.12, look = 0.93, odds = 50, push = true, text = "Begins high. Whoever pays the first price has paid too much."},
    eager = {top = 1.03, most = 0.08, look = 1.02, odds = 70, push = true, text = "Wants to sell today. Get up, and the price comes after you."},
    tired = {top = 1.02, most = 0.07, look = 1.00, odds = 55, late = true, text = "Counts the hours. In the evening things go faster."},
    warm = {top = 1.01, most = 0.06, look = 1.04, odds = 55, extra = true, text = "Likes people more than cars. Remembers whoever comes back."},
  }
  -- The name of the house as Map markers knows it, who stands there, and what they sell (the classes of Market apps)
  P.HOUSES = {
    {id = "coil", place = "Coil Dealership", who = "Dana Whitlock", woman = true, temper = "honest", sells = {"lux", "sport"}, hello = "Good day. Take your time, I am not going anywhere."},
    {id = "gallivanter", place = "Gallivanter Dealership", who = "Preston Hale", temper = "proud", sells = {"suv", "lux"}, hello = "Welcome. We do not do bargains here. We do cars."},
    {id = "karin", place = "Karin Dealership", who = "Mei Tanaka", woman = true, temper = "warm", sells = {"every", "suv"}, hello = "Hello! Coffee is over there. What are we looking for?"},
    {id = "marlin", place = "Marlin Motors", who = "Buck Tolliver", temper = "tired", sells = {"pickup", "van", "offroad"}, hello = "Afternoon. If it carries something, I have it."},
    {id = "fisher", place = "Paul Fisher Autos", who = "Vivian Cole", woman = true, temper = "proud", sells = {"super", "sport", "lux"}, hello = "Look with your eyes first, please. Then we talk."},
    {id = "status", place = "Status Auto Imports", who = "Nico Ferrante", temper = "sly", sells = {"sport", "every", "bike"}, hello = "My friend! I have exactly the car for you. I always have."},
    {id = "sunrise", place = "Sunrise Premium Autos", who = "Estelle Moran", woman = true, temper = "warm", sells = {"classic", "muscle", "lux"}, hello = "Good to see a face that likes old cars. You do like them?"},
    {id = "vapid", place = "Vapid Dealership (Southside)", who = "Hank Dorado", temper = "eager", sells = {"muscle", "pickup", "every"}, hello = "Come in, come in! What do I have to do to put you into a car today?"},
    {id = "westview", place = "Westview Motors", who = "Lucille Grant", woman = true, temper = "honest", sells = {"every", "van", "muscle"}, used = true, hello = "Most of ours have had an owner. I tell you what I know of each."},
    {id = "ubermacht", place = "Übermacht Showroom", who = "Conrad Voss", temper = "sly", sells = {"lux", "sport", "suv"}, hello = "You have taste, I can see that. Shall we see whether you have the money?"},
  }
  -- Without a house, without a guarantee, without a receipt unless you ask for one
  P.RUDY = {id = "rudy", place = "Rudy's back yard", who = "Rudy Vance", temper = "sly", yard = true, sells = {"every", "pickup", "van", "muscle", "bike"}, hello = "You are not from the office, are you? Good. Cash, keys, goodbye. That is how I work."}
  P.BY = {rudy = P.RUDY}
  for _, h in ipairs(P.HOUSES) do P.BY[h.id] = h end
  function P.temper(h) return P.TEMPERS[h.temper] end
  function P.house(place) for _, h in ipairs(P.HOUSES) do if h.place == place then return h end end end
  function P.model(h)
    if h.woman then return {"a_f_x_aa_genpop_casual_mixed_mid_00", "a_f_y_aa_streetwear_casual_mixed_mid_00"} end
    return {"a_m_y_aa_genpop_casual_mixed_mid_00", "a_m_y_aa_streetwear_casual_mixed_mid_00"}
  end

  -- ---------------------------------------------------------------- what they remember of you
  local HER = {"Audrey Pell", "Rita Mendes", "Joan Harker", "Tessa Quill"}
  local HIM = {"Walter Finch", "Omar Reyes", "Craig Dunmore", "Luis Barrera"}
  for _, h in pairs(P.BY) do h.first = {h.who, h.woman} end
  local function fill(h, m)                      -- m.heirs: so many who stood there have died
    local k = math.tointeger(tonumber(m.heirs)) or 0
    if h.heirs == k then return end
    h.heirs = k
    if k == 0 then h.who, h.woman = h.first[1], h.first[2] else h.woman = (k + #h.id) % 2 == 0 or nil h.who = (h.woman and HER or HIM)[(k + #h.id) // 2 % 4 + 1] end
  end
  function P.died(h)                             -- the house stays shut for ten days, then somebody else stands there who does not know you, and does not like what happened
    local m = P.of(h)
    m.heirs, m.met, m.bought, m.like, m.cold = (tonumber(m.heirs) or 0) + 1, 0, 0, -2, H.S.day() + 10
    m.shut = m.cold
    fill(h, m)
    H.save()
  end
  function P.shut(h) local m = P.of(h) return H.S.day() < (tonumber(m.shut) or 0) end
  function P.of(h)                               -- {met, bought, like (-5 to 5), day = last visit, cold = no deals until that day}
    local mem = H.my().mem
    local m = type(mem[h.id]) == "table" and mem[h.id] or {}
    mem[h.id] = m
    m.met, m.bought, m.like = tonumber(m.met) or 0, tonumber(m.bought) or 0, tonumber(m.like) or 0
    fill(h, m)
    return m
  end
  function P.like(h, by) local m = P.of(h) m.like = math.max(-5, math.min(5, m.like + by)) H.save() return m.like end
  function P.level(h) local l = P.of(h).like return l <= -3 and 1 or l < 0 and 2 or l < 2 and 3 or l < 4 and 4 or 5 end
  function P.regular(h) return math.min(0.045, P.of(h).bought * 0.015) end      -- off the price for whoever has bought here before
  function P.greet(h)
    local m = P.of(h)
    if m.like <= -3 then return "You again. Let us keep it short." end
    if m.bought >= 2 then return "My favourite customer. For you there is a price of its own, you know that." end
    if m.bought == 1 then return "There you are again! How does it drive?" end
    if m.met > 0 then return "Back again. Have you slept on it?" end
    return h.hello
  end
  function P.knows(h) local m = P.of(h) return m.met == 0 and "You have never talked" or m.met < 2 and m.bought == 0 and "You have talked once" or P.temper(h).text end
  function P.price(h, o)                         -- what they say about a price
    local t = h.temper
    if o == "yes" then return ({honest = "All right. That is as far as it goes without me paying for your car.", proud = "Once. Because it is you.", sly = "You are killing me. But fine.", eager = "Done! Do we have a deal?", tired = "Fine. Then we are both home earlier.", warm = "Because I like you. Do not tell my boss."})[t] end
    if o == "no" then return ({honest = "No. The price is right, and I would rather lose you than lie to you.", proud = "This is not a market stall.", sly = "Impossible. My children have to eat.", eager = "I would if I could, believe me.", tired = "No. Next question.", warm = "I am sorry. I really cannot."})[t] end
    if o == "last" then return "That was my last word, and you have heard it." end
    if o == "gone" then return ({honest = "Then not. My door is open tomorrow.", proud = "As you wish.", sly = "You will come back. They all come back.", eager = "Wait! No? Then tomorrow!", tired = "Goodbye then.", warm = "No hard feelings. Come by again."})[t] end
  end
  return P
end
