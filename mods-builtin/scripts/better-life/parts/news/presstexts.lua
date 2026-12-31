-- What the two papers write about a story that goes on (stories.lua). The Leonida Observer is sober and asks for your side, Vice Flash is loud
-- and gives people names. They differ in tone, never in what is true. VINCO, PolyForm Noncommercial 1.0.0.
-- Every line is a whole sentence. {area} the part of town, {n} a number or the right thing, {m} the wrong one, {sum} money, {name} a series, {nick} what
-- the loud paper calls you, {who} and {who2} you, as far as the paper knows you ({who2} is never the one who does something).
-- [1] is for one, [2] for more than one, where there are two.
local P = {}

P.papers = {sober = "Leonida Observer", loud = "Vice Flash"}
P.people = {sober = "Ines Calder", loud = "Rocco Vane"}      -- who writes for them: the one is fair, the other wants a headline

-- What a story is about: kind for the others ("headlines"), weight of its first line, crime: the police look for somebody
P.kinds = {
  murder = {kind = "crime", weight = 8, crime = true}, shooting = {kind = "crime", weight = 6, crime = true}, robbery = {kind = "crime", weight = 5, crime = true},
  arson = {kind = "crime", weight = 5, crime = true}, hit_and_run = {kind = "traffic", weight = 5, crime = true}, assault = {kind = "crime", weight = 4, crime = true},
  violence = {kind = "crime", weight = 4}, crash = {kind = "traffic", weight = 2}, fire = {kind = "city", weight = 3}, collapse = {kind = "people", weight = 1}, rescue = {kind = "people", weight = 3},
  storm = {kind = "weather", weight = 4}, match = {kind = "sport", weight = 2},
}

-- ---------------------------------------------------------------- headlines: of the first line by what happened, later by what is new
P.head = {
  sober = {
    murder = "A death, and open questions", shooting = "Shots in the street", robbery = "A robbery, and no arrest yet", arson = "Somebody lit a fire",
    hit_and_run = "A driver did not stop", assault = "Somebody was attacked", violence = "Violence in the street", crash = "An accident on the road",
    fire = "A fire in the city", collapse = "Somebody collapsed", rescue = "Somebody is trapped",
    warning = "A storm is on its way", on = "The storm is here", over = "The storm is over", after = "The day after the storm", match = "The match is over",
    finds = "What forensics found", said = "What people say", tape = "Asked at the tape", caught = "An arrest", known = "The police know who it was", cold = "The file is closed",
    silence = "Still no answers", week = "One week later", fix = "A correction", yours = "The other side of it", lie = "It was not true", threat = "Threats against this paper",
    cause = "It was no accident", clear = "Help came in time", verdict = "The court has decided", series = "The same again", picture = "A picture of the place", letter = "A letter to the paper",
  },
  loud = {
    murder = "Dead! And nobody knows why", shooting = "Bang! The street takes cover", robbery = "Hands up, money gone!", arson = "Who plays with matches here?",
    hit_and_run = "Crash! And gone!", assault = "Fists instead of words!", violence = "It got loud out there!", crash = "Bang! And then the horns",
    fire = "Fire! Fire!", collapse = "Down, just like that!", rescue = "Stuck, and no way out!",
    warning = "Hold on to your hats!", on = "The sky is falling down!", over = "We are still here!", after = "Who has seen my roof?", match = "What a match!",
    finds = "Look what they found!", said = "Now somebody talks!", tape = "Into our microphone!", caught = "Got them!", known = "They know who it was!", cold = "The police give up!",
    silence = "Hello? Police? Anybody?", week = "Forgotten? Not by us!", fix = "All right, we were wrong", yours = "Now they talk to us!", lie = "Caught lying!", threat = "They threaten us! Us!",
    cause = "On purpose!", clear = "It is over!", verdict = "The hammer has fallen!", series = "Again! And again!", picture = "We have the picture!", letter = "Somebody writes to us!",
  },
}

-- ---------------------------------------------------------------- the first line
P.first = {
  sober = {
    murder = {"Somebody was killed in {area}.", "{n} people were killed in {area}."}, shooting = {"There were shots in {area}."}, robbery = {"There was a robbery in {area}."},
    arson = {"Somebody set a fire in {area}."}, hit_and_run = {"A driver hit somebody in {area} and did not stop."}, assault = {"Somebody was attacked in {area}."},
    violence = {"There was violence in {area}."}, crash = {"There was an accident in {area}."}, fire = {"There was a fire in {area}."},
    collapse = {"Somebody collapsed in {area}."}, rescue = {"Somebody was trapped in {area}."},
  },
  loud = {
    murder = {"One dead in {area}, and nobody can say why.", "{n} dead in {area}, and nobody can say why."}, shooting = {"Shots in {area}, as if this was a film."}, robbery = {"In {area} somebody went home with money that is not theirs."},
    arson = {"It burned in {area}, and not by itself."}, hit_and_run = {"First the bang, then the tail lights, and {area} stood there and stared."}, assault = {"In {area} somebody let their fists do the talking."},
    violence = {"In {area} things got out of hand."}, crash = {"In {area} metal met metal."}, fire = {"It burned in {area}, and the whole street could smell it."},
    collapse = {"One moment on two feet, the next on the ground, in the middle of {area}."}, rescue = {"In {area} somebody was stuck and could not get out."},
  },
}
P.dead = {sober = {"One person is dead.", "{n} people are dead."}, loud = {"One will not come home.", "{n} will not come home."}}
P.hurt = {sober = {"One person is hurt.", "{n} people are hurt."}, loud = {"One got hurt!", "{n} got hurt!"}}
P.down = {sober = {"One person lay on the ground afterwards.", "{n} people lay on the ground afterwards."}, loud = {"In the end one was on the ground.", "In the end {n} were on the ground."}}
P.stuck = {sober = {"One person could not get out without help.", "{n} people could not get out without help."}, loud = {"One had to be cut free!", "{n} had to be cut free!"}}
P.tape = {sober = "The police have closed the place off and ask for witnesses.", loud = "There is police tape everywhere, and we stay close to it."}
P.gave_up = {sober = "Somebody had given up already, say people who saw it.", loud = "There were hands in the air, and still it went on!"}
P.began = {sober = "People who saw it say that the others began.", loud = "The others began it? That is what the street says."}
P.helped = {sober = "{who} helped there.", loud = "And who helped? {who}!"}
P.you = {                                          -- as long as they have no name, and with it
  sober = {"Witnesses describe {who2}.", "Witnesses say that it was {who2}."},
  loud = {"The street says it was {who2}.", "Everybody saw it, everybody says it: it was {who2}!"},
}
P.side = {sober = "This paper would like to hear the other side, too."}      -- only the sober one asks
P.nick = {loud = "We have a name for that: \"{nick}\"."}
P.nicks = {murder = "Cold Hand", shooting = "Trigger Finger", robbery = "Long Fingers", arson = "Matchstick", hit_and_run = "Lead Foot", assault = "Big Fist", violence = "Big Fist", other = "Trouble on Legs"}

-- ---------------------------------------------------------------- the days after
P.finds = {sober = "Forensics have looked at the place in {area}.", loud = "They crawled over the ground in {area}, and look at that."}
P.found = {                                        -- the loud one has its own words; the sober one prints what forensics said, and this only when they said nothing
  sober = {casings = "They found shell cases.", blood = "They found blood.", print = "They found a fingerprint.", tyre = "They found the marks of tyres.", phone = "They found a phone.",
    camera = "They have the pictures of a camera.", cloth = "They found a piece of cloth.", other = "They found traces."},
  loud = {casings = "Shell cases, one beside the other!", blood = "Blood, and the laboratory knows more than it says!", print = "Somebody forgot their gloves!", tyre = "Somebody left in a hurry, and the tyres tell on them!",
    phone = "Somebody lost a phone. Well, well!", camera = "Smile! There was a camera!", cloth = "Who misses a piece of their clothes?", other = "Somebody left more behind than they wanted!"},
}
P.fits = {sober = "The traces speak for {who2}.", loud = "And for whom does all that speak? For {who2}!"}
P.said = {sober = "People in {area} spoke to this paper.", loud = "In {area} nobody can keep quiet, and we listen."}
P.at_tape = {sober = "This paper asked {who2} in {area}.", loud = "We held the microphone in front of {who2} in {area}."}
P.caught = {sober = "The police have arrested somebody for what happened in {area}.", loud = "Click! Handcuffs, for what happened in {area}."}
P.known = {sober = "The police say they know who it was in {area}. They are still looking.", loud = "The police know who it was in {area}. So where are they?"}
P.cold = {sober = "The police have nothing left to go on in {area}. The file goes into a drawer.", loud = "{area}? The police shrug and close the file."}
P.silence = {sober = "Three days later the police have nothing new to say about {area}.", loud = "Three days, and not a word from the police about {area}."}
P.week = {sober = "It is a week since it happened in {area}.", loud = "One week ago {area} held its breath."}
P.week_then = {
  sober = {caught = "Somebody has been arrested for it.", known = "The police know who it was, and have not found them.", cold = "It was never cleared up.", open = "There is still no answer."},
  loud = {caught = "Now it can breathe again.", known = "And whoever did it is still walking about!", cold = "And nobody will ever know. Or do you?", open = "And the police? Not a word."},
}
P.fix = {
  sober = {hurt = "We wrote that {m} people were hurt in {area}, and that was wrong. The right number is {n}.", car = "We wrote about a {m} in {area}. The right car is a {n}.", area = "It happened in {n}, not in {m}."},
  loud = {hurt = "Fine, it was {n}, not {m}. We counted fast.", car = "Fine, a {n}, not a {m}. Cars all look the same at night.", area = "Fine, it was {n}, not {m}. We drove past it."},
}
P.sorry = {sober = "We are sorry for the mistake.", loud = "Everything else was right!"}
P.cause = {sober = "What happened in {area} was done on purpose. The police are looking into it.", loud = "That was no accident in {area}. Somebody wanted it!"}
P.clear = {sober = "Everybody in {area} who needed help has got it.", loud = "It is over in {area}. You can breathe out."}
P.series = {
  sober = {"It is number {n} of this kind within ten days.", "People call it \"{name}\"."},
  loud = {"That makes {n} of them in ten days!", "We call it \"{name}\", and you read it here first."},
}
P.names = {murder = {"The Quiet Cases", "The Long Shadows"}, shooting = {"The Loud Days", "The Hot Barrels"}, robbery = {"The Quick Hands", "The Empty Tills"}, arson = {"The Matchstick Fires", "The Red Nights"},
  hit_and_run = {"The Vanishing Drivers", "The Tail Lights"}, assault = {"The Flying Fists", "The Dark Corners"}}
P.series_over = {sober = "With that, \"{name}\" should be over.", loud = "Goodbye, \"{name}\"!"}
P.verdict = {loud = {free = "Not guilty! {who} walks out of the front door.", prison = "The key turns, and {who} is behind it.", other = "The judge has spoken, and {who} has to listen."}}
P.before = {sober = "This paper wrote about it when it happened in {area}.", loud = "You remember {area}? We do!"}

-- ---------------------------------------------------------------- you and the paper
P.yours = {                                        -- how you answered; good: a story that speaks well of you
  sober = {good_calm = "{who} told us that anybody would have done the same in {area}.", good_loud = "{who} told us about {area} with some pride.", bad_calm = "{who} spoke to us about {area} and is sorry.",
    bad_loud = "{who} told us that they would do it again in {area}.", deny = "{who} told us that it was somebody else in {area}."},
  loud = {good_calm = "{who} says it was nothing. Nothing? {area} says thank you!", good_loud = "{who} says that nobody else could have done it in {area}!", bad_calm = "{who} says sorry to {area}. We will see.",
    bad_loud = "{who} would do it again in {area}, word for word!", deny = "\"Not me\", says {who} about {area}. If you say so!"},
}
P.lie = {
  sober = "{who} told this paper something about {area} that was not true.", loud = "{who} looked us in the eye and lied about {area}!",
}
P.threat = {sober = "{who} tried to keep the story about {area} out of this paper, with threats. Here it is.", loud = "{who} wants us to keep quiet about {area}. We are not good at that!"}
P.letter = {
  sober = {thank = "{who} wrote to us and says thank you for the report about {area}.", explain = "{who} wrote to us and tells what really happened in {area}.", joke = "{who} wrote to us and makes a joke about {area}."},
  loud = {thank = "{who} sends us a thank you for {area}. You are welcome!", explain = "{who} writes a whole page about {area}. We read every line!", joke = "{who} makes jokes about {area}. Somebody has nerves!"},
}
P.picture = {sober = "A reader took a picture of the place in {area}, and we print it.", loud = "Somebody was in {area} with a camera, and now we have it!"}
P.tone = {                                         -- how you treated them shows in how they write
  sober = {good = "What this paper heard from them so far was honest.", bad = "What this paper heard from them before was not true."},
  loud = {good = "Between us: they always have a word for this paper.", bad = "No word for us, as always. So we do the talking!"},
}

-- What the two ask you when they ring or stand before you, and what they say to your answer
P.ask = {
  call = {sober = "Ines Calder of the Leonida Observer. We write about you today. Do you have two minutes?", loud = "Rocco Vane, Vice Flash! The whole city reads about you. Give me two minutes?"},
  good = {sober = "Our readers love it. Why did you do that?", loud = "The city wants a hero. Is that you?"},
  bad = {sober = "Our readers want to know. What happened there? I write down your side as you tell it.", loud = "Come on, one sentence for the front page. What happened there?"},
  done = {calm = {sober = "Thank you. It will stand there just as you said it.", loud = "That is all? Well, I will make something of it."}, loud = {sober = "Are you sure? Then that is what I print.", loud = "Ha! That is the headline!"},
    deny = {sober = "I will print that. I will also check it.", loud = "Somebody else, then. We will find out!"}, none = {sober = "That is your right.", loud = "Then we print that you say nothing!"}},
}
P.manner = {[-1] = "Does not believe you any more", [0] = "Does not know you well yet", [1] = "Trusts you"}
-- Why a part of the city is afraid ("mood_of_area"): a sentence for whoever wants to show it
P.why = {murder = "Somebody was killed here.", shooting = "There were shots here.", robbery = "Somebody was robbed here.", arson = "Somebody set a fire here.", hit_and_run = "A driver hit somebody here and drove on.",
  assault = "Somebody was attacked here."}

-- ---------------------------------------------------------------- the storm and the match
P.storm = {
  sober = {warning = "A storm is on its way to the city. The weather office asks everybody to get ready.", on = "The storm has reached the city. Whoever can stays inside.", over = "The storm has moved on."},
  loud = {warning = "It is coming! Bring in the chairs, the dog and the neighbour.", on = "It is here, and it is in a bad mood. Do not even think of going out!", over = "It is gone, and we are not!"},
}
P.storm_after = {
  sober = {"Help had to come out once while it blew.", "Help had to come out {n} times while it blew.", none = "The city got off lightly."},
  loud = {"One time the sirens went, right through the wind!", "{n} times the sirens went, right through the wind!", none = "All that noise, and then nothing!"},
}
P.match = {sober = "The result from the stadium in {area}:", loud = "Hoarse, happy or neither, this is how it ended in {area}:"}
P.streak = {sober = "It is win number {n} in a row for them.", loud = "{n} wins in a row! Who is going to stop them?"}

-- ---------------------------------------------------------------- what people say about it (Conversations): when | what they say | what it does
P.talk = [[
@hello
area_afraid | You gave me a fright. Everybody here is a bit jumpy just now
area_afraid nervous | Please don't come up from behind. Not here. Not this week
area_calm | They got somebody for it. I slept through the night again | mood+1
@late
area_afraid | I don't walk here alone after dark any more. Not since that day
@city
series_on | Everybody has a theory about it. My sister has three
@ask
> [area_afraid/series_on] What happened here, do you know? | once -> press_what
@press_what
area_afraid | It was in both papers. One of them made it sound like a film
area_afraid old | I have lived here for forty years. I never locked the back door before
area_afraid nervous | I don't want to talk about it. I look at everybody twice now
area_afraid hot | And what do the police do? They put up tape!
series_on | It's the same thing again and again. They even gave it a name
* | You read the papers, don't you? I know what they know
]]
P.words = {"area_afraid", "area_calm", "series_on"}

return P
