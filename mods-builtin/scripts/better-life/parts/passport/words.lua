-- The words of the stamp book: the round trips, what each stamp says, and the guests of a tour with their wishes.
--   TRIPS   id, name, the office's letter when it is done
--   SAY     sight -> what the stamp says; and what a guide could tell instead: MORE beautiful than true
--   GUESTS  wish: calm (no racing, no bumps), photo (a picture at a stop), food (a place to eat on the way), truth, story (they want it colourful),
--           time (they have a plane). hint: how they show it, never the word itself
return {
  LOOKS = {                                       -- the same as in the stories of Cases
    woman = {"a_f_x_aa_genpop_casual_mixed_mid_00", "a_f_y_aa_nightlife_casual_mixed_mid_00"}, man = {"a_m_y_aa_genpop_casual_mixed_mid_00"},
    old_woman = {"a_f_o_aa_genpopretireecasual_mixed_mixed_mid_00"}, old_man = {"a_m_o_aa_genpopretireecasual_mixed_mixed_mid_00"},
    office_woman = {"s_f_x_aa_officeworkermid_00"}, office_man = {"s_m_x_aa_officeworkermid_00"},
  },
  TRIPS = {
    {id = "beach", name = "Along the beach", letter = "Sand in the shoes counts as proof. Well walked!"},
    {id = "downtown", name = "Downtown on foot", letter = "Six stamps and not one parking ticket. Or did you hide it?"},
    {id = "walls", name = "Pictures and walls", letter = "You have looked at more art today than our whole office this year."},
    {id = "swamp", name = "Into the wet country", letter = "We are glad that you have come back in one piece."},
    {id = "keys", name = "Down to the last key", letter = "Further south there is only water. You have seen everything we have down there."},
    {id = "capri", name = "Capri, there and back", letter = "The people of Capri say you greeted. They do not say that about everybody."},
    {id = "gellhorn", name = "Behind Port Gellhorn", letter = "Hardly anybody has these six. We had to look for the ink."},
    {id = "mountain", name = "Up the mountain", letter = "Our best wishes to your knees."},
  },
  SAY = {
    ["Large Lure"] = "The fish that would bite here is better left alone.", ["Iguana"] = "It does not move. That is the difference to the others.", ["Blanco Memorial"] = "Somebody lays fresh flowers here. Nobody knows who.",
    ["Neptune Rises"] = "He has been coming out of the sea for years and is not finished yet.", ["Washington Beach Welcome Mural"] = "Welcome, says the wall. The parking meter sees it differently.", ["Vice Museum of Art"] = "Cool inside, quiet inside. Both are worth the entry.",
    ["Leonida Point"] = "The ships pass so close that one wants to wave.", ["Sculpture"] = "It has no name. The city has forgotten to ask.", ["Pixel Fountain"] = "Square water. The children do not mind.",
    ["Palaestra Tower"] = "Lean back until your hat falls off.", ["Spire Theatre"] = "The best seat is the one behind nobody with a tall head.", ["Genesis Harlan Concert Hall"] = "Even the doors close in tune here.",
    ["Mural"] = "Yesterday it was grey here.", ["Etna Gallery"] = "The smallest picture is the dearest.", ["Redford Gallery"] = "Please do not touch. Somebody has touched it.", ["State Gallery"] = "Paid for by everybody, seen by few. Now by you.",
    ["Giles Hunt Creative Arts Center"] = "Behind these windows somebody has just had an idea.", ["The Moorhouse Gallery"] = "One room, one bench, one afternoon.",
    ["Vice City Sign"] = "Everybody takes a picture here. Now you have a stamp as well.", ["Marshland Animal Park"] = "They look at you as if you were the one behind the fence.", ["Sequoia Theater"] = "In the wet country, and yet the seats are dry.",
    ["Watson Bay Visitor Center"] = "A map, a toilet, and a warning about everything outside.", ["Grassrivers Visitor Center"] = "Grass as far as one can see, and something moves in it.",
    ["Corsair Key"] = "Whoever hid something here had a good reason.", ["Beach Party Site"] = "The party is over. The bottle opener is still there.", ["Fingerpost"] = "It points to where you come from.", ["Fatal Incursion Plaque"] = "Read it slowly. Then look at the water.",
    ["Welcome Sign"] = "Welcome to Capri. The sign means it.", ["Elegance"] = "The name is written larger than the prices.", ["Beacon Circle Park"] = "All roads lead here, and then round once more.", ["Capri Concert Hall"] = "One hears the sea in the quiet passages.", ["Old Liberty Pizzeria"] = "The oven is older than the cook.",
    ["Welcome to Port Gellhorn Sign"] = "Somebody has shot at it. It still says welcome.", ["Port Gellhorn Town Hall"] = "Take a number. Take a seat. Take your time.", ["Gellhorn Drive-In Theatre"] = "Wound-down windows and somebody else's popcorn.", ["Port Gellhorn Cinema"] = "The film changes on Thursdays. The carpet never.",
    ["Carousell Hill"] = "Up here one turns round by oneself.", ["The Monument of Leonidan Supremacy"] = "A lot of stone for so little modesty.",
    ["Mount Kalaga"] = "Higher up there is only weather.", ["Waterfall"] = "It talks all the time and never repeats itself.", ["Tallaloko Amphitheater"] = "Speak quietly. The last row can hear you.", ["Motorcycle Memorial"] = "Engines off. That is how one does it here.",
    ["Stone Hills Sawmill"] = "It smells of resin and early mornings.", ["Manifest Canyon"] = "Call something down. It answers politely.",
  },
  MORE = {"They say a sailor buried his wooden leg here. On Sundays one can hear it walking.", "This was a present from a queen. She wanted it back, that is why there is a fence.", "Whoever turns round three times here comes back within a year.",
    "Eleven films were shot on this spot. In all of them somebody falls into the water.", "At night the whole thing is taken in and washed."},
  TRUE = {"It was built, forgotten, and found beautiful again. That is how it goes with most things here.", "The people from round here come on weekdays. That says enough.", "The best thing about it is the way here. You have just seen it.",
    "Nobody agrees on how old it is. The man at the kiosk has a number, but he changes it.", "Look at the edges. That is where one sees who worked on it."},
  GUESTS = {
    {id = "berta", name = "Berta", look = "old_woman", wish = "calm", hint = "Berta holds on to the handle before you have started.", good = "Berta has slept a little. That is a compliment.", bad = "Berta has said a prayer at every bend."},
    {id = "winston", name = "Winston", look = "old_man", wish = "truth", hint = "Winston has a guidebook with forty bookmarks in it.", good = "Winston has written down three things that are not in his book.", bad = "Winston has shown you the page. Twice."},
    {id = "joy", name = "Joy", look = "woman", wish = "photo", hint = "Joy cleans the glass of her phone.", good = "Joy has a new picture beside her name.", bad = "Joy has forty pictures of the back of a seat."},
    {id = "paul", name = "Paul", look = "man", wish = "food", hint = "Paul asks whether it smells of onions here, or whether he only wishes it did.", good = "Paul has sauce on his shirt and is happy.", bad = "Paul has eaten the sweets from your glove box."},
    {id = "kim", name = "Kim", look = "office_woman", wish = "time", hint = "Kim looks at the clock, then at the road, then at the clock.", good = "Kim catches her plane.", bad = "Kim's plane flies without her."},
    {id = "otis", name = "Otis", look = "office_man", wish = "story", hint = "Otis tells everybody that he works in insurance and would like to hear something exciting for once.", good = "Otis will tell your stories at the office for years.", bad = "Otis has fallen asleep during the facts."},
  },
}
