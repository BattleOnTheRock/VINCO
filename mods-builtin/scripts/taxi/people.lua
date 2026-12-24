-- The regulars of Taxi fares, what they tell over five rides, why others ride, and what they ask on the way. Own texts of VINCO.
local P = {}

-- models: the look of the first time; the mod keeps it. case: the fifth ride hands a story to the part Cases ("case_open").
P.REGULARS = {
  {id = "rosa", name = "Rosa", models = {"a_f_o_aa_genpopretireecasual_mixed_mixed_mid_00"}, story = {
    "I visit my sister. She fell off a ladder, at seventy-one. Picking mangoes!",
    "My sister is better. Now she tells the nurses how to cook rice.",
    "They want her to rest. She has sold her ladder and bought a taller one.",
    "She comes home tomorrow. I have hidden the ladder at my place.",
    "All is well again. These mangoes are for you. Do not ask how we got them."}},
  {id = "marcus", name = "Marcus", models = {"a_m_y_aa_streetwear_casual_mixed_mid_00"}, story = {
    "I play the trumpet. Every night in a bar where nobody listens.",
    "Yesterday somebody listened. She left a card. Now I am afraid to call.",
    "I called. She runs a club. I play for her on Friday, one song.",
    "One song became nine. My lip hurts, and I cannot stop smiling.",
    "They put my name on the door. Say it at the bar, you drink for free. Something soft, you drive."}},
  {id = "elena", name = "Elena", models = {"a_f_x_aa_genpopcuban_casual_mixed_mid_00"}, story = {
    "I clean offices at night and study by day. Wake me when we are there.",
    "Anatomy. Two hundred and six bones, and I feel every one of them.",
    "The exam is on Thursday. Ask me something. No, better not.",
    "I passed. I have told everybody in the lift, and now I tell you.",
    "First day at the hospital. Next time somebody carries you in, ask for me."}},
  {id = "walt", name = "Walt", models = {"a_m_x_aa_genpopfishing_casual_mixed_mid_00"}, story = {
    "I am selling my boat. Forty years at sea, and now my knees decide.",
    "A young fellow wanted her. He asked where the television goes. Not to him.",
    "My daughter says I should keep her. My daughter does not pay for the paint.",
    "There was a girl at the jetty. She knew every knot. I said a price, and then half of it.",
    "She takes me out on Sundays. I sit in front and complain. Best job I ever had."}},
  {id = "dana", name = "Dana", models = {"a_f_x_aa_wealthymansion_casual_mixed_mid_00"}, case = "The brother who did not come home", story = {
    "My brother has not called for a week. He forgets things. It is probably nothing.",
    "His flat is tidy. Too tidy. He never washed a cup in his life.",
    "The police wrote it down and smiled. He is a grown man, they said.",
    "Somebody has used his card, far from here. He does not even drive.",
    "I found this in his coat: an address and a time. I dare not go. Would you look into it?"}},
  {id = "tito", name = "Tito", models = {"a_m_x_aa_genpopcuban_casual_mixed_mid_00"}, story = {
    "Eleven years I cook in other people's kitchens. Smell my jacket. Onions.",
    "I have seen a place. Small, with a terrible floor. I love it.",
    "The bank said no. My aunt said yes. My aunt is worse than the bank.",
    "We open on Saturday. I have twelve chairs and thirty cousins.",
    "Full house, every night. My aunt sits at the till and frightens the guests. Come and eat."}},
  {id = "june", name = "Juno", models = {"a_f_y_aa_streetwear_casual_mixed_mid_00"}, story = {
    "Two weeks of holiday, and then back to the rain. Drive slowly, I want to see it all.",
    "My flight left this morning. I was not on it. Please do not tell my mother.",
    "I sell sunglasses on the beach. I am very bad at it.",
    "I have a room now. It has a window and a neighbour with a parrot.",
    "My mother came to fetch me. She sells sunglasses, too. She is very good at it."}},
  {id = "kim", name = "Kim", models = {"a_f_x_aa_pilothobby_casual_mixed_mid_00"}, story = {
    "First flying lesson today. I have been sick twice, and we have not left the ground.",
    "I flew! For nine minutes. My teacher has aged by ten years.",
    "Landing is only falling with good manners, he says. My manners are not good yet.",
    "Tomorrow I fly alone. If you see something wobble in the sky, wave.",
    "I have the licence. One day I will drive you. Over the traffic, not through it."}},
}

-- Why somebody rides; kinds: what stands in stops.txt. time and tip: times those of the fare. from, to: hours of the day.
P.REASONS = {
  {id = "flight", kinds = {"plane"}, time = 0.85, tip = 0.35, say = "My flight does not wait. Neither do I."},
  {id = "hotel", kinds = {"hotel"}, time = 1.0, tip = 0.15, say = "I check in today. My feet have checked out already."},
  {id = "clinic", kinds = {"hospital"}, time = 0.9, tip = 0.2, say = "I have an appointment at the hospital. On time, please, but gently."},
  {id = "club", kinds = {"club"}, time = 1.0, tip = 0.3, from = 21, to = 4, say = "They only let you in before the queue gets long."},
  {id = "bar", kinds = {"bar"}, time = 1.1, tip = 0.1, from = 17, to = 2, say = "My friends are there already. I can hear them from here."},
}

-- Short questions at the wheel. yes and no: what the answer does to the tip.
P.TALKS = {
  {ask = "Nice time for a ride, is it not?", a = "It is", b = "I am working", yes = 1, no = 0},
  {ask = "May I open the window a little?", a = "Go ahead", b = "Rather not", yes = 1, no = -1},
  {ask = "Do you mind if I make a call?", a = "Not at all", b = "I do", yes = 1, no = -1},
  {ask = "Is there a quicker way than this?", a = "I know one", b = "This is the one", yes = 0, no = 1},
  {ask = "Do you do this every day?", a = "Every day", b = "Now and then", yes = 1, no = 1},
  {ask = "My back hurts. Can you mind the bumps?", a = "Of course", b = "I am no doctor", yes = 1, no = -1},
  {ask = "Shall I tell you about my divorce?", a = "Go on", b = "Please do not", yes = 1, no = 0},
  {ask = "You will not tell anybody where I went?", a = "Never", b = "Depends", yes = 1, no = -1},
  {ask = "Is it always this full on the roads?", a = "Always", b = "Only with you", yes = 0, no = 1},
  {ask = "Can you wait while I look for my purse?", a = "Take your time", b = "Hurry up", yes = 1, no = -1},
}

-- What somebody would like to ride in; vans: by the names of the models, open: a car whose roof opens, clean: no dents
P.WISHES = {
  {id = "vans", say = "I have six suitcases. A van would have been nice."},
  {id = "open", say = "I had hoped for a car without a roof."},
  {id = "clean", say = "I only ride in cars without a scratch."},
}
P.VANS = {"youga", "journey", "moocher", "trotter", "burrito", "rumpo", "shifter", "shuttle", "minivan", "speedo", "vivanite", "voyager"}
return P
