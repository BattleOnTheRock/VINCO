-- What the channel says and what comes back. All names, firms and comments are made up.
--   KINDS     what can be shown: v = how much it is worth, crime = the police reads it, too; the three ways to tell it
--   SPONSORS  need: slogan (posts with it), swim (seconds), calm (days without the police), slow (days below the limit); from: followers
--   STORMS    why people are angry; guilty: they are right
return {
  KINDS = {
    escape = {name = "Out of a police chase", v = 3, crime = true, honest = "They were four cars. I was lucky, and I knew the alley.", loud = "Forty cars, two helicopters, one hand on the wheel. They will never get me.", kind = "Nobody was hurt. That is the part I am glad about."},
    jump = {name = "A long jump", v = 2, honest = "Longer in the air than planned. The car says hello from the workshop.", loud = "Longest jump ever done in Leonida. Nobody comes near it.", kind = "Thanks to whoever built that ramp and never wrote a sign."},
    race = {name = "A race won", v = 3, honest = "First. The second one was faster in the bends.", loud = "They might as well have parked.", kind = "Good race. The others made it one."},
    rescue = {name = "Somebody saved", v = 3, honest = "They breathe. The rest was done by people who learned it.", loud = "Without me nobody would be alive here.", kind = "Learn first aid. It takes an afternoon, and one day it is somebody you know."},
    help = {name = "A hand lent", v = 1.5, honest = "Sandbags are heavier than they look.", loud = "I have practically saved the city today.", kind = "The people beside me come every week. Ask them, not me."},
    photo = {name = "A good picture", v = 1, honest = "Stood there for ten minutes. Worth it.", loud = "The best picture ever taken of this place.", kind = "Go there yourselves. It looks better without me in front."},
    case = {name = "A riddle solved", v = 2, honest = "Took me longer than I say. I tell you nothing about where it was.", loud = "Solved it in my sleep.", kind = "Somebody gave me the right hint. Thank you."},
    job = {name = "Something big. You know nothing", v = 6, crime = true, honest = "I was somewhere else. Everybody was somewhere else.", loud = "Somebody ought to thank me for the show.", kind = "I will not talk about it. Drive carefully."},
  },
  COMMENTS = {
    good = {"mango_mike: I have watched this eleven times", "tilda.vc: my grandmother says bravo", "notacop77: respect", "k_reyes: finally somebody who does something", "swampqueen: more of that, less of the talking"},
    loud = {"tilda.vc: forty cars? I counted three", "gatorgreg: LEGEND", "mathteacher_lou: the numbers do not add up", "notacop77: sure. And I am the mayor"},
    kind = {"k_reyes: this is why I am here", "nurse_opal: thank you for saying it", "mango_mike: did not expect to cry today", "swampqueen: a decent person on the internet, write down the date"},
    angry = {"mathteacher_lou: I said it from the start", "ex_fan_no1: unfollowed", "gatorgreg: say something!", "tilda.vc: I am not angry, I am disappointed. No, I am angry"},
  },
  SPONSORS = {
    {id = "soup", name = "Sogg's Canned Soup", from = 150, pay = 450, need = "slogan", n = 2, days = 4, text = "Two posts with our slogan: \"Cold from the can, warm in the heart.\" Word for word. We count.", slogan = "Cold from the can, warm in the heart.", thanks = "Sales went up by nine cans."},
    {id = "fish", name = "Captain Fishbone Fish Sticks", from = 400, pay = 600, need = "swim", n = 60, days = 3, text = "Swim for a minute, in your clothes. Our fish sticks feel at home there, and so should you.", thanks = "The picture hangs in our canteen. You look very wet."},
    {id = "prune", name = "Aunt Mabel's Prune Juice", from = 800, pay = 900, need = "calm", n = 2, days = 2, text = "Two days without the police. Aunt Mabel does not want to see her juice beside a patrol car again.", thanks = "Aunt Mabel cried a little. She sends a crate."},
    {id = "chair", name = "EasyGlide Stairlifts", from = 1500, pay = 1200, need = "slow", n = 1, days = 1, text = "One whole day not faster than {}. \"Arrive later. But arrive.\" Somebody from us will be watching.", thanks = "Our customers write that you give them hope."},
    {id = "funeral", name = "Sunny Side Funerals", from = 3000, pay = 1500, need = "slogan", n = 3, days = 6, text = "Three posts with: \"Sunny Side Funerals. We can wait.\" Best with your jumps.", slogan = "Sunny Side Funerals. We can wait.", thanks = "We hope to see you again. Not too soon."},
    {id = "toupee", name = "Windproof Hairpieces", from = 6000, pay = 1800, need = "slogan", n = 3, days = 6, text = "Three posts with: \"It is not my hair, and it stayed on.\" Whether it is true is nobody's business.", slogan = "It is not my hair, and it stayed on.", thanks = "We had to hire somebody for the telephone."},
  },
  STORMS = {
    lie = {guilty = true, title = "They have found out", text = "Somebody has laid your post beside the news. It was not forty cars. \"What else did you make up?\""},
    deal = {guilty = true, title = "The sponsor talks", text = "Your sponsor has told everybody that you took the money and did not keep your word."},
    crime = {guilty = true, title = "Is that funny?", text = "People who were there write under your post. They did not find it funny."},
    rumour = {guilty = false, title = "A film of you, they say", text = "A shaky film shows somebody who looks like you, kicking a parked wheelchair. You were not even in that part of the town."},
  },
  ANSWERS = {
    {id = "sorry", text = "Apologise, without a \"but\""},
    {id = "explain", text = "Show what really happened"},
    {id = "silent", text = "Say nothing"},
    {id = "fight", text = "Hit back"},
    {id = "give", text = "Give money to those it is about", cost = 200},
  },
  -- Pia follows from the first day. One message at a number of followers.
  PIA = {
    {at = 60, text = "Hi, I am Pia, 27, bus driver. I follow you since post one. May I put your posts together on a page? I do it anyway, but I wanted to ask.", options = {
      {id = "yes", text = "Gladly. Thank you, Pia", reply = "Best day of the week, she writes. It is Monday.", mood = 5, mark = "page"},
      {id = "no", text = "Better not", reply = "She understands. She keeps following.", mood = -2}}},
    {at = 800, text = "Somebody writes awful things under every post of yours. I know who it is. He works at my depot. Shall I tell everybody his name?", options = {
      {id = "stop", text = "No. Delete it, and leave him alone", reply = "Two days later he apologises to her, over a coffee from the machine.", mood = 8, deed = 2, mark = "fair"},
      {id = "name", text = "Yes, let them know", reply = "Three hundred people ring at his door. On Friday he does not come to work. Pia does not write for a week.", mood = -10, deed = -4, mark = "mob"}}},
    {at = 4000, text = "I could do this all day: answer, sort, plan. Should I give up the bus and work for the channel?", options = {
      {id = "half", text = "Half the week. Keep the bus", reply = "She drives in the morning and writes in the afternoon. The passengers ask her for autographs.", mood = 6, deed = 2, mark = "helps"},
      {id = "all", text = "Yes, all in", reply = "She does. In quiet weeks you hear her counting.", mood = 2, mark = "helps"},
      {id = "bus", text = "No. The bus is real, this is not", reply = "\"You are probably right\", she writes. It sounds like a door closing softly.", mood = 0, mark = "gone"}}},
    {at = 12000, text = "I have looked through everything we ever posted. Do you know which one people save the most? Not the loud ones. Shall we stop with the loud ones?", options = {
      {id = "stop", text = "Yes. Only what is true", reply = "The next morning there is one line at the top of the channel: \"Everything here happened.\"", mood = 12, deed = 3, mark = "true"},
      {id = "go", text = "No. Loud pays the bills", reply = "\"It does\", she writes, and sends the bills along.", mood = -4}}},
  },
  FANS = {"You are the one with the channel! My sister does not believe me. Say something she would believe.", "I know you! You look taller on the phone.", "Sorry, are you... yes, you are! I never know what to say to people I know.",
    "I started running because of you. I stopped again. But I started!"},
  HATERS = {"You are the one from the channel. I believed you, do you know that?", "Look who is here. Is this a real walk, or for the camera?", "My son followed you. I had to explain it to him."},
  WISHES = {jump = "Do more jumps! The car deserves it.", race = "When do you race again? I bet my lunch on you.", rescue = "Show more of the good things. There is enough of the other stuff.", photo = "I like the quiet pictures best.", help = "The one with the volunteers, that was the best one."},
}
