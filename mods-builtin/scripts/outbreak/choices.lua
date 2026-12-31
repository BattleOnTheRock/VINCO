-- The one place for everything only the game can answer. The measuring round (zombie-probe, questions Z1 to Z10) turns a line here, nothing
-- else has to change. What stands here now is the safe way, built only from what has been seen in the game or read out of calls VINCO makes.
return {
  -- Z1, Z2: who the undead are. "people": ordinary passers-by with blood. "mixed": one in three is a figure of the arcade game. "arcade": only those.
  -- A figure that does not come is replaced by an ordinary person at once, and after three times it is not asked for again.
  figures = "people",
  arcade = {"ag_beuz_m_00", "ag_beuz_f_00", "ag_beuz_m_01"},
  people = {"a_m_y_aa_genpop_casual_mixed_mid_00", "a_f_x_aa_genpop_casual_mixed_mid_00", "a_m_x_aa_genpopcuban_casual_mixed_mid_00",
    "a_f_x_aa_genpopcuban_casual_mixed_mid_00", "a_m_y_aa_tourist_casual_mixed_mid_00"},
  sporty = {"a_m_y_aa_streetwear_casual_mixed_mid_00", "a_f_y_aa_streetwear_casual_mixed_mid_00", "a_m_y_aa_hiphop_casual_mixed_mid_00"},
  heavy = {"s_m_x_aa_armoredswat_00", "s_m_x_vd_tacticalheavy_00"},
  -- Stage 5. Infected animals: whether they take orders like people and whether the game lets them fight was never seen. When it does not, the hit is
  -- reckoned as with everybody else. A model that does not come is left out.
  beasts = {"crm_coyote_m_00", "crm_boar_wild_m_00", "crm_raccoon_northern_m_00", "crr_alligator_american_m_00"},
  -- Sounds of ours: the menu cannot play any yet. true: outbreak_sound is sent with what is heard and where, for whoever can play it.
  sounds = false,
  blood = {0xFA2CAD42, 0xD7D636E5, 0x44FEF28F},    -- seen on the player's own body as dark spots

  -- Z3: how they walk. "legs": short stretches with rests between them, needs nothing of the game. "motion": the walking style `style`.
  -- "drunk": the sway with `sway`. Both of these keep the rests as well, so a style that does not load is no loss.
  gait = "legs",
  style = 0x3FDBA102,                              -- drunk
  sway = 0.6,
  -- What TASK_GO_TO_COORD_ANY_MEANS is asked for. Measured: 2.0 is at most 5.7 m/s, 3.0 about 7.0 m/s.
  speeds = {shambler = 1.0, runner = 3.0, caller = 1.0, tank = 1.0, lying = 1.0, swamp = 2.0, beast = 3.0},

  -- Z4: how they hurt you. "auto": the game's own fight, and when nothing has come of it after `patience` ms beside you, a hit is reckoned.
  -- "fight": only the game's. "reckoned": only ours.
  attack = "auto",
  patience = 2500,
  pause = 1800,                                    -- ms between two reckoned hits of the same one
  bite = 0.07,                                     -- share of your full health

  -- Z5: may people of the street be turned (true), or only our own (false)?
  turn_strangers = true,

  -- Z6: how somebody goes down and gets up again. "knock": out cold for the time, then the tasks are cleared. "swap": nothing is shown, they turn at once.
  fall = "knock",

  -- Z7: most of them at once, whatever the settings say, and what the picture may lose (0.85: 15 per cent)
  most = 30,
  around = 40,                                     -- living people round you: with more nobody is made
  keep_frames = 0.85,
  back = 5,                                         -- seconds between two looks at what an earlier night still owes
  known = 20000,                                    -- so long it may take until the menu says which save was loaded
  dark = 1,                                        -- how long the picture stays dark while the world is changed, as a factor
  measure = 3000,                                  -- ms the frames are counted before the start

  -- Z8: entries of the menu's rows Traffic and Pedestrians: 1 none, 2 a quarter, 3 a half. Values between none and all were never measured.
  thin = 3,
  empty = 1,

  -- Z10: the sky, and the looks of the picture by how strong they are wanted
  sky = "fog", day = "am_scattered_clouds_su", storm = "am_thunder_storm",
  look = {night = {"Humidity_highControl_veryHigh", 0.35}, fever = {"Mission_RusWheel_JasonInjured", 0.7}},
}
