# The recorder

> [!WARNING]
> **Pre-alpha.** A first version to try out. It was used for two short shoots on one PC (Windows 11, NVIDIA, HDR screen). Other cards, two screens
> and long films are not tested, and options may still change.

> [!CAUTION]
> **A virus scanner flags this program.** On 31 December 2026 it was [1 of 70 on VirusTotal](https://www.virustotal.com/gui/file/833fc1f46d70b63023da374e3e1b145d91e7cdaa4ceb9aef11502a5dec661537): Microsoft (`Wacatac.B!ml`). It films the
> screen, is new and is not signed, which may be the reason. I think it is a false alarm. Exactly this program is submitted to Microsoft; there is no answer yet. Windows may
> block or delete it. The state is in [#17](https://github.com/BattleOnTheRock/VINCO/issues/17). Please do not switch your scanner off for it. If you are not sure, wait. The source is open, so you can also build it yourself.

Films the game **with everything VINCO draws over it**: widgets, notes, the phone, the windows of the mods. Programs that take only the
game's own window do not have them, because our displays are a window of their own that lies over it.

It is a small program of its own. It is not in the menu and not in the package of the menu, and nothing starts it but you. A small mod for the panel comes with it.

* It films the part of the screen that the game covers, and only while the game is in front. When another window comes to the front or lies
  over the game, it pauses, and that time is not in the film. Displays of other programs that let every click through (a volume sign, a
  chat overlay) do not count as such a window: they are in the film.
* A sign at the top right says `REC` and the time. The sign itself is not in the film.
* The sound is that of the game alone, no chat and no music of yours.
* It touches no other program, puts nothing into the game, and has no code for a network.
* A screen in HDR is turned into an ordinary film. `--white` says how bright white is (140 nits), smaller is a brighter film.

## The panel in the game

1. Copy the folder `recorder` of the download into `mods\scripts` of your game. The program lies in it and stays there. It needs VINCØ 1.1.
2. Start `vinco-recorder.exe` in that folder with a double click and leave its window open.
3. In the game: `F9` starts and stops. For the panel choose *Recorder* in the menu, switch on *Recorder panel* and close the menu, or give *Open the panel* a key.

It is a card of glass over the running game, with four tabs:

| Tab | |
|---|---|
| **Record** | the large button starts and stops; shape, size, pictures a second, folder, sound, pointer, and your last clip |
| **Cut** | *Clips*: the newest 24 films of the folder. Drag the two marks to set where one begins and ends (arrow keys: a tenth of a second), write a caption, take it into the film. *Film*: the clips in their order, a title, how soft the change is, a steady picture, and *Make the film*. The clips stay as they are |
| **Cameras & rides** | cameras you set up in the world: see below. Rides: the car drives by itself while you film, about the city for some minutes or from stop to stop |
| **Settings** | bit rate, H.264 or HEVC, how bright white is on an HDR screen, and *The panel as a plain list*, as it was before |

The small pictures need the menu of VINCØ 1.1; they lie in `pictures` in the folder of the mod. The film gets the size of its first clip, and clips of another
shape are left out.

**Cameras in the world.** *Set up a camera* lets you fly it to its place: Enter leaves it there, Page up and Page down change the lens. When you come near, it
wakes, films you and hands over to the next; you keep the controls. For each one: how near, whether it follows you, the lens from 14 to 135 mm, or a zoom that keeps
you as large. They pause in missions, in menus and when you die. The idea is xbornxdeadx's, from Reddit.

Cameras and rides need the permission *All functions of the game*: MODS › Library › Recorder.

**Rides.** Sit at the wheel and start one. Stops are the mark on the game's map or the place where you are. W, A, S or D gives you the wheel back at once. *Changing
views round the car* shows it from six sides in turn; a camera in the world goes before them. The ride can start and end the recording.

*Shape* cuts a part out of the picture: *Wide* for YouTube, *Upright 9:16* for Shorts, TikTok and Reels, *Portrait 4:5* and *Square 1:1* for Instagram and
Facebook. What stands at the sides of the screen, the game's displays among them, is not in such a film. In an upright film 1080p means 1080 wide.

**The picture follows you.** Such a part need not be the middle. With this switch it goes after you or your car, a little ahead of the way it drives, and stays with the
crosshair while you aim. Small steps do not move it; a camera in the world that takes over is a cut. When you are not to be seen, or look through your own eyes, it
goes back to the middle. It needs the permission *All functions of the game*, because the mod asks the game where you are.

**While it films.** *Pause* leaves out what comes until *Go on*. *Mark this moment* remembers the place: under Cut the clip has a yellow point there, and *To the next
moment* sets its two marks around it, six seconds before and three after. Both can have a key on the page Recorder of the menu; only the sign on the screen says that
a moment was marked, for a note of the menu would be in the film.

**When something goes wrong.** While it is filmed a film is called `.mp4.part` and is made of pieces of about a second. If the program or the PC dies, start the program
again: it makes an ordinary film of what is there (`vinco-recorder mend FILE.mp4.part` does the same for a film that was made without the panel). That goes for H.264, which is the usual setting; a film in HEVC is lost then, for Windows does not write it in pieces.
A full disk (under 2 GB), another shape of the game's window or a broken graphics driver end the film and keep it, and the panel says why. Another size of the same
shape, another screen of the same card, HDR switched on or off and new headphones do not end it. When the graphics card has no encoder for what you chose, it takes
the other kind, and at last the processor, and says so.

**Frame generation** (DLSS and the like): the film has the generated pictures, too, up to the 60 a second it is made for. While any program films the screen, Windows
puts the picture together itself instead of handing the game's straight to the screen. So the game can look less smooth to you while it films; the film does not.

The mod tells the program what to do by a small file, `take.txt`, and the program answers with `recorder.txt` beside it; `clips.txt` is its list of films, `cut.txt` the film you want, `aim.txt` where you stand in the picture and `moments.txt` what you marked. The mod starts no program. New, not tried
in the game yet.

## Build and use

    cmake -S tools/recorder -B <folder>
    cmake --build <folder> --config Release

    vinco-recorder look                                   is the game there, would something hold it up?
    vinco-recorder record --out E:\Films                  until Ctrl+C, or "vinco-recorder stop" in another window
    vinco-recorder wait --signal <mods>\film\take.txt     films each take of the mod Film by itself

For the last one switch on *Tell a recorder* on the panel of Film, and choose *What the film shows*. The recorder makes itself ready at the
countdown, begins with the short black and ends with the take.

The word is a small file, `take.txt`, which the mod writes into its own folder: `VINCO take 1`, `state ready`, `on` or `off`, `number 3`,
`whole 1`, and `name coast-road` if the film shall be called so. What stands in it when the recorder starts counts for nothing.

## Cutting

A list, one line for each piece, in the order of the film:

    size 1920 1080
    title 3 | VINCØ | A mod menu and mods for your game
    clip coast.mp4 for 6 | Everything on one map
    card 2.5 | Your day, your rules.
    clip night.mp4 from 1.5 for 5 fade 0.4 sound 0.6 | Caption | A smaller second line

`from` leaves out the beginning; without it the black at the beginning of a take is skipped. `for` is the length, without it to the end.

    vinco-recorder cut list.txt               checks the list and adds up the length
    vinco-recorder cut list.txt film.mp4      makes the film

Cards and captions look like the setup of VINCO and are drawn by the program itself.

## Check

`recorder-tests` tries what needs no window: the way the picture follows, the reading of the small files. `recorder-tests films <folder>` also makes real films with
this PC's encoder, breaks one off in the middle, mends it and counts the pictures.

`check.py` films a test window of its own, never the game, and counts what was lost. It does not run while the game runs.

The test window comes to the front for about 40 seconds. If somebody works on the PC meanwhile, the recorder pauses as it should, and the
count of lost pictures says FAIL: run it again. Seen on 2026-12-28 with a screen of 60 Hz in HDR: 3 repeated and 2 lost of 601 pictures, the tone at
most 27 ms from the flash (once 56 ms, at the first flash of a film), both layers in the film. Not measured yet: beside the game itself, and at 3840 x 2160.
