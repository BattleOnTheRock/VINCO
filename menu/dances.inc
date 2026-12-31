// made by tools/dances.py out of data/dances.tsv: do not edit here
struct Dance { const char* scenario; uint32_t hash; int style, strength; bool man, woman; int after; };
const char* const kDanceStyles[] = {"Hip-hop", "Latin", "Rock", "Techno", "Hands in the air", "Rock, with a drink", "Latin, with a drink", "Awkward", "Tipsy"};
const Dance kDances[] = {
    {"stand_dance_hiphop_low", 0x24B4D1A8u, 0, 1, true, true, 3000},
    {"stand_dance_hiphop_med", 0x2D4B22B4u, 0, 2, true, true, 3000},
    {"stand_dance_hiphop_high", 0xA9227024u, 0, 3, true, true, 3000},
    {"stand_dance_latin_low", 0x77B9DB1Cu, 1, 1, true, true, 3000},
    {"stand_dance_latin_med", 0x562CB17Du, 1, 2, true, true, 3000},
    {"stand_dance_latin_high", 0xC8C29E86u, 1, 3, false, true, 3000},
    {"stand_dance_rock_low", 0x34958448u, 2, 1, true, true, 3000},
    {"stand_dance_rock_med", 0x6BDDE801u, 2, 2, true, true, 3000},
    {"stand_dance_rock_high", 0x7801796Bu, 2, 3, true, true, 3000},
    {"stand_dance_rock_max", 0x2FA1F412u, 2, 4, true, true, 3000},
    {"stand_dance_techno_low", 0x431C74E2u, 3, 1, true, true, 3000},
    {"stand_dance_techno_med", 0x7785B0CEu, 3, 2, true, true, 3000},
    {"stand_dance_techno_high", 0xAF92DD46u, 3, 3, true, true, 3000},
    {"stand_dance_techno_max", 0xFC243571u, 3, 4, true, true, 3000},
    {"stand_dance_techno_handsinair_low", 0xBC467459u, 4, 1, true, true, 3000},
    {"stand_dance_techno_handsinair_med", 0xB99AA242u, 4, 2, true, true, 3000},
    {"stand_dance_techno_handsinair_high", 0xC3ED327Fu, 4, 3, true, true, 3000},
    {"stand_dance_techno_handsinair_max", 0x456735B1u, 4, 4, true, true, 3000},
    {"stand_dance_rock_drink_low", 0x1C597AC0u, 5, 1, true, true, 3000},
    {"stand_dance_rock_drink_med", 0xF07EF94Fu, 5, 2, true, true, 3000},
    {"stand_dance_rock_drink_high", 0xDDE17995u, 5, 3, true, true, 3000},
    {"stand_dance_rock_drink_max", 0x4C3FB54Fu, 5, 4, true, true, 3000},
    {"stand_dance_latin_drink_low", 0xF5477A44u, 6, 1, false, true, 3000},
    {"stand_dance_latin_drink_med", 0xCF4E5ECEu, 6, 2, false, true, 3000},
    {"stand_dance_techno_cringe_med", 0x9C030B20u, 7, 2, true, false, 3000},
    {"stand_dance_techno_cringe_high", 0x92372543u, 7, 3, true, false, 3000},
    {"stand_dance_techno_cringe_max", 0x554C8154u, 7, 4, true, false, 3000},
    {"stand_dance_drunk_med", 0x49BEC0A6u, 8, 2, false, true, 3000},
    {nullptr, 0, -1, 0, false, false, 0},  // the end; also there when nothing is offered
};
