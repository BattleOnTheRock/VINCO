-- City careers, second file: the five careers as tables. What a stop looks like, what can come up, and the decisions somebody remembers.
--   stops      {what the marker says, what the key says, {{what you do, posture, seconds}, ...}, things = models beside it}
--   scenes     what can come up between two stops: {id, who, text, rank, options = {{what you say, how good it was 0 to 1, what comes of it, then}}}
--              then: {"act", text, posture, seconds}, {"walk", metres, text, key}, {"wait", text, seconds}, {"flee"}, {"tip", dollars}
--   choices    the decision of a shift. Its options can have gain (dollars at once), chance (percent that it is found out), found and fine: what
--              your boss says at the start of the next shift, {text, trouble = what the employer hears, back = dollars, tip = dollars}
--   cases      the papers of the process server: is it them, or not
return {
  postal = {id = "postal", title = "Postal worker", firm = "Go Postal", boss = "Marlene Pike", place = "post", by = 1.0, car = {"boxville", "speedo", "burrito"}, need = {grade = 2}, look = {"s_f_x_aa_postalworker_00", "s_m_x_aa_postalworker_00"},
    names = {"Substitute", "Letter carrier", "Route carrier", "Senior carrier", "Route supervisor"}, count = 8, from = 250, to = 600,
    about = "Letters and parcels, door to door. For early risers with a good memory for names.",
    hello = "Morning. Your street is sorted, the parcels are at the back. Nothing gets left in the rain.", load = {"Load the post", {{"Sort the letters", "notes", 8}, {"Carry the parcels", "box_up", 6}, {"Stow them", "box_down", 6}}}, back = "Hand in the bag",
    stops = {
      {"The next letterbox", "Deliver the post", {{"Find the right letters", "notes", 6}, {"Into the box", "box_down", 4}}},
      {"A parcel for this house", "Carry the parcel", {{"Take it out", "box_up", 5}, {"Put it by the door", "box_down", 5}, {"Write the card", "clipboard", 6}}, things = {"prop_am_box_cardboard_01a"}},
      {"A row of boxes", "Fill the row", {{"Read the names", "notes", 8}, {"Fill the boxes", "shelf", 8}}},
      {"A registered letter", "Ring the bell", {{"Wait at the door", "wait", 6}, {"Fill in the receipt", "clipboard", 8}}},
    },
    scenes = {
      {id = "dog", who = "Voice behind the gate", text = "He does not bite! He only barks at uniforms. Every day.", options = {
        {"Wait until he is on the lead", 1, "It takes a while, but you keep both trouser legs.", {"wait", "Wait at the gate", 12}},
        {"Leave a card and go on", 0.6, "They have to fetch it now. They will not thank you."},
        {"Run for the box", 0.2, "You were fast. He was faster. The letter has teeth marks."}}},
      {id = "wrong", who = "Mr Alder", text = "This is for number 14. I am number 41. It happens every week.", options = {
        {"I will take it over there now", 1, "The right door, and a surprised face.", {"walk", 60, "Number 14", "Put it in the right box"}},
        {"I will put it back into the bag", 0.7, "It goes out again tomorrow."},
        {"You two know each other, do you not?", 0.2, "He looks at you, then at the letter, then closes the door."}}},
      {id = "brother", who = "Man at the door", text = "Registered? For Lena? Give it to me, I am her brother.", rank = 2, options = {
        {"Your card, please, and her signature on the slip", 1, "He has neither. She fetches it herself in the evening, and thanks you."},
        {"I will leave a card for her", 0.9, "He pulls a face. That is allowed.", {"act", "Write the card", "clipboard", 6}},
        {"Here you are, then", 0.1, "She has no brother."}}},
      {id = "lonely", who = "Mrs Quinn", text = "You are the only one who rings here, you know. Is it still so hot outside?", options = {
        {"Sit down for a minute", 1, "She tells you about a ship. You lose a minute and gain a story.", {"wait", "Listen to Mrs Quinn", 20}},
        {"Hot enough. See you tomorrow!", 0.8, "She waves until you are round the corner."},
        {"I have no time for this", 0.3, "The door closes very quietly."}}},
      {id = "rain", who = "Woman on the stairs", text = "The last parcel stood in the sprinkler all day. It was a lamp.", options = {
        {"Look for a dry place", 1, "Under the roof, behind the chair. She nods.", {"walk", 25, "A dry place", "Put the parcel down"}},
        {"Write that down for the office", 0.7, "The office has a drawer for that.", {"act", "Write it down", "notes", 6}},
        {"I only bring them", 0.3, "\"So I see,\" she says."}}},
      {id = "moved", who = "New tenant", text = "They moved out in spring. There is a whole box of their post in here.", options = {
        {"I will send it on", 1, "Three birthday cards and a tax letter find their way after all.", {"act", "Carry the box out", "box_up", 6}},
        {"Write \"moved\" on it", 0.7, "Slow, but by the book."},
        {"Throw it away", 0, "You hear yourself say it, and so does the street."}}},
    },
    choices = {
      {id = "torn", who = "A torn envelope", text = "At the bottom of the bag: an envelope, torn open on one side. Three hundred dollars look out of it. Nobody is about.", options = {
        {"Seal it and report it", 1, "You write down what was in it, to the dollar.", {"act", "Write the report", "notes", 8}, fine = {"The three hundred arrived. She rang me up and cried. This is from her, and I did not see it.", tip = 60}},
        {"Put it in the box as it is", 0.6, "It is not your envelope. You think of it for the rest of the street."},
        {"Keep the money", 0.2, "It weighs nothing at all.", gain = 300, chance = 60, found = {"The inspector was here about an envelope. Three hundred dollars. The bag was yours that day. You pay it back.", trouble = "money missing from a letter", back = 300, grade = 1}, fine = {"Somebody misses three hundred dollars on your street. They will never find out who. You look tired."}}}},
      {id = "notice", who = "Mr Haskell", text = "That is the bank's letter, is it? If it came on Monday, I would have the money. Could it come on Monday?", options = {
        {"I have to bring it today. But there is a number on it, ring them", 1, "He nods. He had hoped, not expected.", fine = {"Haskell rang the bank. They gave him two weeks. He says you told him to."}},
        {"Monday, then", 0.4, "He shakes your hand for too long.", chance = 45, found = {"The bank asks why a registered letter needed four days. I have no answer. You do.", trouble = "a letter held back", grade = 1}, fine = {"Haskell paid on Monday. I do not want to know how he had the time."}},
        {"I never saw you. Here", 0.7, "He stands there with it until you are gone."}}},
    }},

  server = {id = "server", title = "Process server", firm = "Dunmore Process Service", boss = "Ellis Dunmore", place = "law", by = 1.05, need = {grade = 2, licence = "car"}, look = {"s_f_x_aa_officeworkermid_00", "s_m_x_aa_officeworkermid_00"},
    names = {"Runner", "Process server", "Skip tracer", "Senior server", "Partner"}, count = 7, from = 350, to = 850,
    about = "Court papers, handed over in person. Nobody is glad to see you. Ask before you hand anything over.",
    hello = "Seven papers today. Hand them to the right person, not to a likely one. Then write down when and where. A judge reads that.", load = {"Fetch the papers", {{"Read the sheets", "notes", 10}, {"Sign for them", "clipboard", 6}}}, back = "Hand in the affidavits",
    cases = {
      {"Dale Pruitt", "a claim over a loan", "About fifty, drives a blue van, works nights.", "Dale? Never heard of him. I was asleep, I have the late shift.", "My name? Does it matter? The name on the box is old.", "The van? It is blue, so what. Half the street has a blue van.", true},
      {"Rosa Menard", "a summons as a witness", "Teacher, wears a brace on her left hand.", "Rosa lives upstairs. I only water the plants.", "Teresa Lowe. Here, it is on my badge from the clinic.", "A brace? No. She fell off her bike, poor thing. She is up there now.", false},
      {"Curtis Bohannon", "a divorce paper", "Tall, has a parrot that can be heard from the street.", "Curtis moved to the Keys. Yesterday.", "I would rather not say.", "What parrot? That is the television. Quiet, Admiral!", true},
      {"Ines Calloway", "a claim over a fence", "Runs a nail studio from her kitchen.", "You are here about the fence. He sent you, did he?", "Calloway. Ines. And the fence stands where it always stood.", "The studio is closed on this day. For him it is closed on every day.", true},
      {"Terrence Okoro", "a rent matter", "Thirty, plays the trumpet, has a scar on his chin.", "Yes, that is me. Give it here, I sign everything.", "Sure. Terry. Whatever it says there.", "A trumpet? I have a dog. He howls in B flat. What is it worth, that paper?", false},
      {"Gloria Haight", "a subpoena", "Seventy, retired judge, sharp tongue.", "Young person, do you know how many of these I have signed?", "You have it in your hand, in capital letters.", "Sharp? I was fair. Ask those I sent away.", true},
      {"Wayne Tully", "a claim for a broken windscreen", "Mows lawns, drives a green pick-up.", "Wayne is at work. I am his cousin. We look alike.", "Also Wayne. It runs in the family.", "The pick-up is his. I only borrowed it. And the mower. And the shirt with the name on it.", true},
      {"Marisol Vega", "an order to pay", "Works at the ferry, always carries a flask of coffee.", "Marisol is out on the water until eight. I look after her cat.", "Joan. From the second floor. The cat is called Admiral, too, by the way.", "The flask? That is hers. She forgot it, and she will be unbearable all day.", false},
      {"Leland Frost", "a claim over a boat", "Forgets nothing, limps on the left.", "Frost? He sold the house. I am the buyer. Lovely garden.", "It is on the letterbox, is it not? I have not changed it yet.", "I do not limp. That is how one walks on gravel. There is no gravel here? Well.", true},
      {"Pearl Atkins", "a summons as a juror", "Sings in the choir, eighty, very deaf.", "What? A singer? No, thank you, we have a radio!", "Pearl! With a P! Are you from the choir?", "Every Sunday! The second row! What have you got there, the notes?", true},
    },
    scenes = {
      {id = "shut", who = "Voice through the door", text = "There is nobody here!", options = {
        {"Wait across the street", 1, "Ten minutes later somebody who is not there takes out the rubbish.", {"wait", "Watch the door", 20}},
        {"Ask next door", 0.8, "\"Home? Always. He never goes out before six.\"", {"walk", 40, "The neighbour", "Ask the neighbour"}},
        {"Push it under the door", 0.3, "The judge will call that a delivery of paper, not of a paper."}}},
      {id = "nosy", who = "Neighbour with a hose", text = "What did he do? You can tell me. I tell nobody.", options = {
        {"I may not say, and I do not know", 1, "The hose turns back to the roses."},
        {"Something with money", 0.3, "By evening the whole street knows more than you do."},
        {"Ask when he is usually at home", 0.9, "\"After six. You did not hear that from me.\""}}},
      {id = "angry", who = "Man in a bathrobe", text = "Get off my land! I know my rights! I have read all of them!", options = {
        {"Step back to the road and stay calm", 1, "Out here it is a public road. He runs out of rights before you do.", {"walk", 20, "Back to the road", "Stand on the pavement"}},
        {"Read him the paragraph", 0.7, "He listens to the end, which surprises you both."},
        {"Shout back", 0.2, "Two windows open. Somebody is filming."}}},
      {id = "runs", who = "Woman with a suitcase", text = "Me? No. I am only carrying this suitcase. Past you. Quickly.", rank = 2, options = {
        {"Go after her, at a walk", 0.9, "At the corner she stops and laughs. \"All right. Give it to me.\"", {"walk", 80, "She stopped at the corner", "Hand it over"}},
        {"Call her by her name", 1, "She turns round. That was the mistake, and she knows it."},
        {"Let her go", 0.3, "There will be a second visit, and somebody pays for it."}}},
      {id = "child", who = "Boy of nine", text = "Mum says I can sign for everything.", options = {
        {"This one is only for grown-ups. When is she back?", 1, "\"At five.\" He writes it on your sheet himself.", {"act", "Write down the time", "notes", 6}},
        {"Wait here with him", 0.7, "He shows you eleven stickers. Then she comes.", {"wait", "Look at stickers", 20}},
        {"Good. Sign here", 0, "Ellis will frame that affidavit."}}},
      {id = "friend", who = "Somebody you half know", text = "Hey! What are you doing here? You are not here because of me, are you?", options = {
        {"Work. I cannot talk about it", 1, "A pause, then a nod."},
        {"Look at the sheet first", 0.8, "It is not them. You both breathe out.", {"act", "Read the sheet", "notes", 5}},
        {"Tell them who it is about", 0.2, "\"Really? Him?\" It travels faster than you."}}},
    },
    choices = {
      {id = "oneday", who = "Nadia Wells", text = "It is the eviction, I know. My sister comes with a van tomorrow. One day. Please. Write that I was not here.", options = {
        {"Hand it over, and tell her about the legal aid office", 1, "She reads the number twice and puts it into her pocket.", fine = {"A Nadia Wells rang. The legal aid got her a week. She says you were the first who said something useful."}},
        {"I was never here today", 0.4, "She does not thank you. She cries, which is worse.", chance = 45, found = {"You wrote that nobody was at home. The landlord has a camera. That is a false affidavit, and it has my name on it, too.", trouble = "a false affidavit", grade = 1}, fine = {"The Wells paper was a day late. Nobody asked. Do not make a habit of being lucky."}},
        {"Hand it over and go", 0.7, "She folds it without reading it."}}},
      {id = "gutter", who = "The last paper", text = "The last address is a house without a door. Nobody lives there. You could write that you handed it over, and go home.", options = {
        {"Write what you saw", 1, "\"No door. No roof. One cat.\" Ellis likes clear reports.", {"act", "Write the report", "notes", 8}, fine = {"No door, no roof, one cat. The judge laughed and gave us the search for the new address. That is worth something.", tip = 50}},
        {"Ask around for the new address", 1, "Somebody remembers a removal van, and a street.", {"walk", 60, "The kiosk on the corner", "Ask about the house"}},
        {"Write that you handed it over", 0.2, "One line. It looks like all the others.", chance = 65, found = {"You handed a summons to a ruin. The other side had photos. I had to stand there and say sorry.", trouble = "a false affidavit", grade = 1}, fine = {"That last one went through. I have a bad feeling, and I am seldom wrong."}}}},
    }},

  guard = {id = "guard", title = "Security guard", firm = "Bayline Security", boss = "Otto Brandt", place = "site", by = 0.95, need = {grade = 1}, course = "guard", look = {"s_m_x_aa_securityguard_00", "s_f_x_aa_securityguard_00"},
    names = {"Trainee guard", "Guard", "Shift guard", "Shift leader", "Site manager"}, count = 15, from = 50, to = 140, foot = true,
    about = "Rounds, doors and a lot of standing. The course as a guard comes first. You are there to see things, not to fight.",
    hello = "Three rounds. At every point you turn the key in the clock. When something is wrong: look, speak, write it down. In that order.", load = {"Take over the shift", {{"Read the night's book", "notes", 8}, {"Check the radio", "phone", 5}}}, back = "Hand over the keys",
    stops = {
      {"The back door", "Try the door", {{"Try the handle", "guard", 4}, {"Turn the key in the clock", "box_down", 4}}},
      {"The meters", "Read the meters", {{"Read the meters", "clipboard", 8}}},
      {"The corner without a lamp", "Look around", {{"Stand and listen", "guard", 10}}},
      {"The loading ramp", "Check the ramp", {{"Look under the ramp", "inspect", 6}, {"Turn the key in the clock", "box_down", 4}}},
      {"The main entrance", "Stand at the entrance", {{"Stand where people can see you", "guard", 55}}},
    },
    scenes = {
      {id = "noise", who = "A noise", text = "Glass, behind the containers. Then nothing. Then a very small noise.", options = {
        {"Go and look, with the radio in your hand", 1, "A cat, a jar, and an apology in its eyes.", {"walk", 35, "The noise", "Look behind the containers"}},
        {"Call it in first", 0.9, "\"Understood,\" says the radio. Somebody knows where you are now.", {"act", "Speak into the radio", "phone", 5}},
        {"Wait until it stops", 0.3, "It stopped. That is what worries you."}}},
      {id = "papers", who = "Driver with a trolley", text = "Delivery for the third floor. The papers? In the other car.", options = {
        {"Then I will ring the third floor", 1, "They expect nothing. The trolley leaves faster than it came.", {"act", "Ring the third floor", "phone", 8}},
        {"The goods wait here until the papers come", 0.9, "He finds them in his jacket after all."},
        {"Third floor, the lift is on the left", 0.1, "On the third floor nobody ordered a trolley full of empty boxes."}}},
      {id = "paint", who = "Two kids with spray cans", text = "It is art! Your wall was ugly before!", options = {
        {"Cans in the bag, and you help me wipe it off", 1, "They wipe. One of them is good, you have to say.", {"act", "Wipe the wall", "wipe", 12}},
        {"Take their names and write it down", 0.7, "They are both called Nobody, they say.", {"act", "Write it down", "notes", 6}},
        {"Look the other way", 0.3, "In the morning the wall has ears."}}},
      {id = "drunk", who = "Man on the steps", text = "I live here. I think. Is this my street?", options = {
        {"Sit him down and call a cab", 1, "He gives you his hat. You give it back.", {"wait", "Wait for the cab with him", 20}},
        {"Show him the way", 0.7, "He goes the other way, but politely."},
        {"Push him off the steps", 0.1, "He falls slowly, like a tree. The camera has seen it."}}},
      {id = "lost", who = "Visitor with a map", text = "I have been to this door four times. Every time it is you.", options = {
        {"Come, I will take you there", 1, "Two corners, one lift, a grateful smile.", {"walk", 50, "The other entrance", "Show the door"}},
        {"Draw it on the map", 0.9, "Your arrow is better than the architect's.", {"act", "Draw the way", "notes", 6}},
        {"There is a sign", 0.4, "There is. It is wrong."}}},
      {id = "alarm", who = "Alarm panel", text = "Zone four. It beeps. It beeped last week, too, and it was a moth.", rank = 2, options = {
        {"Zone four, on foot", 1, "This time it is an open window, and rain on the carpet.", {"walk", 70, "Zone four", "Close the window"}},
        {"Reset it and listen", 0.6, "Quiet. You go on listening for a while.", {"wait", "Listen", 15}},
        {"Switch the zone off", 0.1, "Now it is quiet everywhere, also where it should not be."}}},
    },
    choices = {
      {id = "sleeper", who = "Somebody by the heating", text = "Do not wake the others. I am gone before six. It is only that it is warm here.", options = {
        {"Ring the shelter and wait with him", 1, "They have a bed. He folds his blanket like a soldier.", {"wait", "Wait for the shelter's van", 20}, fine = {"The shelter rang. The man by the heating has a room now. He asked for your name, I gave it to him."}},
        {"Six o'clock. And no fire", 0.7, "He holds up his empty hands. No fire.", chance = 30, found = {"The cleaners found a camp by the heating. You had the round. The customer wants to know what he pays for.", trouble = "somebody slept on the site"}, fine = {"By the heating it was tidier than before. Strange. I ask no questions."}},
        {"Out. Now", 0.6, "He goes. It is a cold night for this city."}}},
      {id = "crate", who = "Colin from the day shift", text = "The crate comes with me. Broken goods, nobody counts them. Fifty for you, and you were on your round.", options = {
        {"The crate stays, and I write it down", 1, "He puts it down slowly. \"You will not have many friends here.\"", {"act", "Write it in the book", "notes", 8}, fine = {"Nine crates in a month, and yours is the first name in the book that stopped one. Colin does not work here any more. This is from the customer.", tip = 80}},
        {"Put it back and I saw nothing", 0.7, "He puts it back. This time."},
        {"I was on my round", 0.1, "Fifty dollars, folded very small.", gain = 50, chance = 65, found = {"The crate was not broken, and the camera was not off. Colin says you had fifty of it.", trouble = "looked away for money", back = 50, grade = 1}, fine = {"A crate is missing. Colin says he saw nobody. Neither did you, says the book."}}}},
    }},

  refuse = {id = "refuse", title = "Refuse collector", firm = "City Sanitation", boss = "Bea Lindgren", place = "yard", by = 1.0, car = {"biff", "rubble", "tiptruck"}, need = {licence = "car"}, look = {"s_m_x_aa_sanitationworker_00", "s_f_x_aa_sanitationworker_00"},
    names = {"Helper", "Loader", "Driver", "Crew leader", "District foreman"}, count = 10, from = 250, to = 600,
    about = "Bins, bags and what people throw away. Nobody asks what you did before.",
    hello = "Ten stops, then the scales. Gloves on. What does not belong in a bin does not go on the lorry.", load = {"Get the lorry ready", {{"Check the tail lift", "inspect", 6}, {"Put the gloves on", "wait", 4}}}, back = "Drive onto the scales",
    stops = {
      {"Bins at the kerb", "Empty the bins", {{"Pull the bin out", "box_up", 5}, {"Tip it", "stretch", 5}, {"Put it back", "box_down", 4}}, things = {"prop_am_rub_trash_01a", "prop_am_rub_trash_01b"}},
      {"Bags beside the road", "Pick up the bags", {{"Tie them up", "inspect", 6}, {"Up they go", "box_up", 5}}, things = {"prop_am_rub_trash_02a", "prop_am_rub_trash_02b", "prop_am_rub_trash_02c"}},
      {"Cardboard", "Flatten the cardboard", {{"Flatten it", "squat", 7}, {"Carry it over", "box_up", 5}}, things = {"prop_am_box_cardboard_01a", "prop_am_box_cardboard_02a"}},
      {"What the wind left", "Sweep up", {{"Sweep it together", "sweep", 12}}},
    },
    scenes = {
      {id = "late", who = "Woman in slippers", text = "Wait! Wait! One more! It has been in there since Sunday!", options = {
        {"Take it from her", 1, "\"You are an angel.\" You smell like the opposite.", {"act", "Carry the bag", "box_up", 5}},
        {"The lorry waits for nobody", 0.4, "She throws. She hits, too, one has to say."},
        {"Next week, in the bin", 0.6, "She looks at the bag, and then at a whole week."}}},
      {id = "eyes", who = "Something in the bin", text = "Two eyes. A hiss. Whatever it is, it was here first.", options = {
        {"Tip the bin over and step back", 1, "A raccoon walks out, offended, with half a sandwich.", {"wait", "Give it a moment", 10}},
        {"Close the lid and leave a note", 0.6, "\"Occupied\", says the note.", {"act", "Write a note", "notes", 5}},
        {"Reach in", 0.1, "The glove is new. Was."}}},
      {id = "blocked", who = "Man in a parked car", text = "Two minutes! I am only waiting for my wife! She has been in there for an hour!", options = {
        {"Wave him out of the gap", 1, "He gets out in six moves. You clap at the fourth.", {"act", "Wave him out", "cheer", 8}},
        {"Carry the bins round him", 0.8, "Your back will remember him.", {"walk", 40, "The other end of the lane", "Empty the bins there"}},
        {"Sound the horn until she comes", 0.3, "She comes. So does everybody else."}}},
      {id = "glass", who = "A torn bag", text = "Something glitters in it. Broken glass, a whole window of it.", options = {
        {"Get the shovel and a box", 1, "Slow, and with ten fingers.", {"act", "Shovel it up", "sweep", 10}},
        {"Put it into a second bag", 0.7, "It holds. This time.", {"act", "Second bag", "inspect", 6}},
        {"It has been in there all week, up with it", 0.2, "It holds as far as the kerb."}}},
      {id = "ring", who = "Young man, out of breath", text = "The bag! The blue one! There is a ring in it. She does not know yet!", rank = 2, options = {
        {"Look for it with him", 1, "In a coffee filter. She says yes, he shouts from the window.", {"act", "Go through the bag", "inspect", 14}, tip = 40},
        {"Give him the bag", 0.8, "He sits down on the kerb with it and starts to dig."},
        {"It is on the lorry. It stays on the lorry", 0.2, "He runs beside you for two streets."}}},
      {id = "sorting", who = "Man with a ruler", text = "Glass, paper, tins, all washed, all sorted. And you throw it on one heap!", options = {
        {"Show him the two chambers in the lorry", 1, "He looks in for a long time. \"Good,\" he says, and means it.", {"act", "Open the flap", "inspect", 6}},
        {"You are right, I will pass it on", 0.8, "He gives you a list. It is laminated."},
        {"It all burns the same", 0.2, "You have broken something in him."}}},
    },
    choices = {
      {id = "barrels", who = "Man in a clean shirt", text = "Four barrels. A hundred and fifty, cash, and they were never here. It is only old paint.", options = {
        {"No. And I write down where they stand", 1, "He laughs until he sees you writing.", {"act", "Write down the number plate", "notes", 6}, fine = {"Your barrels were solvent. The city has the man, and it was your note. That is from the office.", tip = 80}},
        {"No", 0.8, "He shrugs. There is a next lorry."},
        {"Up with them", 0.1, "They are heavier than paint.", gain = 150, chance = 65, found = {"The scales stopped your load. Four barrels of solvent. The clean-up costs more than you earn in a month.", trouble = "illegal waste on the lorry", back = 150, grade = 1}, fine = {"The tip smelled strange last night. They are still looking for the load. Was it a quiet day?"}}}},
      {id = "wallet", who = "A wallet", text = "Between two bags: a wallet. Ninety dollars, a driving licence, a photo of two children.", options = {
        {"Bring it to the house on the licence", 1, "The door opens, and somebody stops looking for the first time today.", {"walk", 80, "The house on the licence", "Give the wallet back"}, fine = {"A letter came for you. \"To the person with the orange gloves.\" There was something in it.", tip = 40}},
        {"Hand it in at the depot", 0.9, "Bea puts it into the drawer with the others and writes a name on it."},
        {"Keep the ninety", 0.2, "The children in the photo go into the bin.", gain = 90, chance = 40, found = {"A man had a camera at his bins. He wants his wallet back, and so do I.", trouble = "kept something that was found", back = 90}, fine = {"Somebody asked about a wallet. I said my people are honest."}}}},
    }},

  lorry = {id = "lorry", title = "Lorry driver", firm = "Coastline Freight", boss = "Hank Dorsey", place = "freight", by = 1.1, car = {"mule", "benson", "packer"}, need = {licence = "car"}, course = "lorry", heavy = true, look = {"s_m_x_aa_warehouseworker_00", "s_f_x_aa_warehouseworker_00"},
    names = {"Local driver", "Distribution driver", "Regional driver", "Long-haul driver", "Fleet manager"}, count = 4, from = 700, to = 1300,
    about = "Freight through the whole city. The lorry course comes first. What arrives broken is your problem.",
    hello = "Twenty crates, four customers. Tie them down as if they were eggs. Two of them are.", load = {"Load the lorry", {{"Carry the crates", "box_up", 7}, {"Stack them", "box_down", 6}, {"Pull the straps tight", "inspect", 7}, {"Count them once more", "clipboard", 6}}}, back = "Hand in the papers",
    careful = true,
    stops = {
      {"A supermarket's yard", "Unload five crates", {{"Open the back", "stretch", 4}, {"Carry the crates", "box_up", 8}, {"Put them down", "box_down", 6}, {"Have it signed", "clipboard", 6}}},
      {"A building site", "Unload the pallets", {{"Undo the straps", "inspect", 6}, {"Unload", "box_up", 10}, {"Look for the foreman's signature", "wait", 6}}},
      {"A hotel's back door", "Bring in the linen", {{"Carry the bales", "box_up", 8}, {"Put them down", "box_down", 6}, {"Count with them", "clipboard", 8}}},
      {"A workshop", "Deliver the parts", {{"Find the right crate", "notes", 6}, {"Carry it in", "box_up", 7}, {"Put it down gently", "box_down", 6}}},
    },
    scenes = {
      {id = "check", who = "Inspector at the lay-by", text = "Papers, load, straps. I have the whole afternoon.", options = {
        {"Papers first, then the straps together", 1, "He pulls at every strap, and nods at every one.", {"act", "Check the straps with him", "inspect", 12}},
        {"Here are the papers", 0.8, "He finds one strap that he does not like. You tighten it.", {"act", "Tighten the strap", "inspect", 6}},
        {"I am in a hurry", 0.3, "Now he has the whole evening as well.", {"wait", "Wait for the inspector", 25}}}},
      {id = "closed", who = "Voice from the intercom", text = "Goods in is closed. Everybody is at lunch. Come back in an hour, or in two.", options = {
        {"Ring the customer", 1, "Somebody with a sandwich opens the gate.", {"act", "Ring the customer", "phone", 8}},
        {"Wait at the gate", 0.7, "They come back early. The soup was bad.", {"wait", "Wait at the gate", 20}},
        {"Leave the crates at the gate", 0.1, "They are gone before you are."}}},
      {id = "slipped", who = "A bang in the back", text = "Something moved in there. It was not an egg, you hope.", options = {
        {"Look now and tie it down again", 1, "One crate on its side, nothing broken. You were quick.", {"act", "Tie the load down", "inspect", 12}},
        {"Drive slowly to the customer", 0.6, "You hear it at every bend."},
        {"Turn the radio up", 0.1, "At the customer's something runs out of the back."}}},
      {id = "tyre", who = "Boy on a bicycle", text = "Your back tyre has a nail in it! I have been following you for three blocks!", options = {
        {"Thank him and change it", 1, "Twenty minutes in films, one minute here.", {"act", "Change the wheel", "inspect", 15}},
        {"Look at it, then ring the workshop", 0.8, "They tell you how far you can go with it.", {"act", "Ring the workshop", "phone", 7}},
        {"It will last until tonight", 0.2, "He rides beside you for another block and shakes his head."}}},
      {id = "narrow", who = "Woman at a street stall", text = "You want to get through here? With that? I have been selling mangoes here for nine years.", options = {
        {"Help her move the stall", 1, "Three mangoes for you, one metre for the lorry.", {"act", "Move the stall", "box_up", 10}, tip = 15},
        {"Go round the block", 0.8, "Longer, and nobody shouts.", {"walk", 60, "The other end of the street", "See if it is wide enough"}},
        {"It fits, trust me", 0.2, "It nearly fitted."}}},
      {id = "rider", who = "Hitchhiker with a tuba", text = "Are you going north? It is only me and the tuba.", rank = 2, options = {
        {"Not with this insurance. But there is a bus over there", 1, "He plays two notes for you. They are the right ones."},
        {"Ask Hank by phone", 0.8, "Hank says no. Hank says it very clearly.", {"act", "Ring Hank", "phone", 6}},
        {"Get in the back", 0.2, "A tuba is not freight. Somebody will say so."}}},
    },
    choices = {
      {id = "nineteen", who = "Storeman with a clipboard", text = "Nineteen. One is missing. Sign for twenty, we settle it among ourselves. Your people know about it.", options = {
        {"I sign for nineteen", 1, "He clicks his pen six times. Then he writes nineteen.", {"act", "Count once more", "clipboard", 8}, fine = {"Nineteen, you wrote. The storeman has sold the twentieth every week since March. This is from the customer.", tip = 90}},
        {"Ring Hank first", 0.9, "\"Nineteen are nineteen,\" says Hank and hangs up.", {"act", "Ring Hank", "phone", 6}},
        {"Twenty, then", 0.2, "Seventy dollars lie under the papers.", gain = 70, chance = 60, found = {"You signed for twenty crates. They found nineteen, and the twentieth at the market. With your name on the paper.", trouble = "signed for goods that were not there", back = 70, grade = 1}, fine = {"One crate short again this week. Somebody there is lying, and it has your signature next to it."}}}},
      {id = "brakes", who = "The brake pedal", text = "It goes down further than this morning. The workshop is closed at six, and the last customer waits.", options = {
        {"Ring Hank and stand still until somebody comes", 1, "The mechanic looks under it and whistles. \"Good that you stopped.\"", {"wait", "Wait for the mechanic", 25}, fine = {"The mechanic showed me the brake line. It would have held for one more hill. I like drivers who come home."}},
        {"Slowly, with a long distance", 0.6, "You arrive. You are wet through.", chance = 30, found = {"You drove with those brakes? The mechanic took photos. I have to put that in your file.", trouble = "drove with bad brakes"}, fine = {"You said nothing about the brakes. The mechanic did. We were lucky, both of us."}},
        {"Fill up the fluid and look for the leak", 0.9, "A loose joint. You tighten it, test it, and test it again.", {"act", "Look for the leak", "inspect", 14}}}},
    }},
}
