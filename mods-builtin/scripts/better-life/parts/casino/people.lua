-- Who is there at night. Dana deals; three guests each have a story of four evenings, one scene a day. An answer can cost or bring a little,
-- and it leaves a number (v) and marks that later scenes ask for. All of them are made up.
return {
  dealer = {name = "Dana", hello = {"Good evening. The chairs are better than the odds.", "Back again. The cards do not remember you, I do.", "Sit down. Nobody hurries you here but yourself."},
    won = {"That one is yours.", "Well played, or well dealt. Hard to say.", "Yours. Do not tell the others it is easy."},
    lost = {"The house takes it. The house always has time.", "Not this one.", "I only turn them round, I do not choose them."},
    push = {"Nobody wins, nobody loses. My favourite.", "Even. The stake goes back to you."},
    blackjack = {"Blackjack! Three to two.", "Ace and ten. That is what everybody waits for."},
    bust = {"Too many. It happens to the careful ones as well.", "Over. The next card is always the wrong one."},
    late = "You have sat here for a while. There is air outside, and it is free.",
    closed = "You have won enough for one night, says the house. It says that with a smile, but it says it."},
  guests = {
    {id = "otto", name = "Otto", sub = "Retired dentist, with a notebook", scenes = {
      {text = "I have a system. You double after every loss. Sooner or later you win, and then you have everything back. Simple as a filling.", options = {
        {text = "And when the money runs out before that?", reply = "He looks at his notebook for a long time. \"That page is still empty.\"", v = 1, mark = "doubt"},
        {text = "Sounds clever.", reply = "\"It is! My wife says so, too. She says: clever.\"", v = 0}}},
      {text = "Seven times red in a row. So now black has to come. It must! I would bet the car on it.", options = {
        {text = "The ball does not know what came before.", reply = "\"Of course not. It is a ball.\" He puts the car keys away.", v = 2, mark = "keys"},
        {text = "Then bet the car.", reply = "The next day he comes by bus. He says the bus has its advantages.", v = -2, mark = "bus"}}},
      {text = "Lend me $100? Only until the next number. I write it down, look: your name, and 100.", options = {
        {text = "Here.", reply = "It is gone in four minutes. He writes that down as well.", cost = 100, v = 0, mark = "lent"},
        {text = "No. Let me see what the notebook says at the bottom.", reply = "Minus 31,400. He has never added it up aloud before.", v = 2, mark = "sum"}}},
      {text = "I have finished the book. \"How to Lose Slowly\", 212 pages, all of it calculated. Would you like to be in the thanks at the front?", options = {
        {text = "Gladly.", reply = "It sells eleven copies. Nine of them to people who then stay at home.", v = 1, deed = 2, back = true, diary = "Otto's book is out. My name stands on page three"},
        {text = "Better not. Sell it at the door.", reply = "He stands at the entrance the next evening with a box. Two people turn round.", v = 1, deed = 1, back = true}}}}},
    {id = "celeste", name = "Celeste", sub = "One coin, one glass of water", scenes = {
      {text = "I am waiting for my husband. He is only parking the car.", options = {
        {text = "I will keep you company for a moment.", reply = "\"You do not have to. He has been parking since spring.\"", v = 1, mark = "kind"},
        {text = "Which car? I have not seen anybody.", reply = "\"You look closely. Good. Most people here look at the table.\"", v = 1, mark = "sharp"}}},
      {text = "Tell me: that dealer, Dana. Does she deal fairly? You sit closer than I do.", options = {
        {text = "Yes. I have watched her hands.", reply = "She turns the coin. \"I thought so. It is good to hear it from somebody who loses.\"", v = 2, mark = "fair"},
        {text = "She cheats, I am sure of it.", reply = "Two evenings later Dana has shadows under her eyes. Somebody has gone through all her tapes and found nothing.", v = -3, mark = "blamed"}}},
      {text = "A man offered me $300 if I leave a side door open. What would you do?", options = {
        {text = "Tell the security, now.", reply = "\"Right answer.\" She raises one finger, and two men in suits walk to the side door.", v = 3, deed = 2, mark = "door"},
        {text = "Take the money and close the door.", reply = "She laughs for the first time. \"My father would have liked you.\"", v = 1, mark = "laugh"}}},
      {text = "My husband never parked a car. There is no husband. This house belongs to me, and I like to know who sits in it.", options = {
        {text = "And who sits in it?", reply = "\"Somebody I open the door for. Come whenever you like, the hours are for the others.\"", v = 1, mark = "owner"},
        {text = "Then say thank you to Dana.", reply = "Dana gets a rise and a week off. She does not know why, and deals you a very straight hand.", v = 1, deed = 3, mark = "owner"}}}}},
    {id = "lenny", name = "Big Lenny", sub = "Sells boats. Sold boats", scenes = {
      {text = "Can you help me out with $50? I am this close. This close! I pay it back tomorrow, on my mother.", options = {
        {text = "Here is $50.", reply = "He kisses the note and carries it to the roulette table. You could have put it there yourself.", cost = 50, v = -1, mark = "paid"},
        {text = "I buy you a sandwich. Outside.", reply = "He eats two. \"I have not been outside since noon\", he says and looks at the sky.", cost = 12, v = 2, mark = "sandwich"},
        {text = "No.", reply = "He nods as if he had expected it, and asks the next one.", v = 0}}},
      {text = "The wife thinks I am at the boats. There are no more boats. If she calls, you say I just left, all right?", options = {
        {text = "I will not lie for you. Call her now.", reply = "He takes a long time to dial. Then he talks for an hour, on the stairs, and comes back without his jacket.", v = 3, mark = "called"},
        {text = "All right.", reply = "She does call. You say it. It does not feel like a favour.", v = -2, mark = "lied"}}},
      {text = "There is a form at the desk. You sign, and they do not let you in any more. For a year. I have had it in my pocket for three days.", options = {
        {text = "I walk over there with you.", reply = "It takes four minutes. The woman at the desk shakes his hand. At the door he does not turn round.", v = 4, deed = 4, mark = "signed", gone = true},
        {text = "Do it when you have won it back.", reply = "\"Exactly\", he says. \"Exactly.\" The form becomes a coaster.", v = -3, deed = -2, mark = "coaster"}}},
      {text = "Can you spare ten? Not for the table. For the bus.", options = {
        {text = "Here are ten. And sign that form.", reply = "He takes both, the note and the form. You see him sign it at the bus stop, on his knee.", cost = 10, v = 3, deed = 3, mark = "signed", gone = true},
        {text = "I have heard that before.", reply = "The next evening his chair is empty, and the one after that somebody else sits on it.", v = -2, gone = true}}}}}},
}
