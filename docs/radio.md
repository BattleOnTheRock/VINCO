# Your own radio

*VEHICLE › This vehicle › Your own radio* is a station of your own beside the stations of the game. It is off at first and in testing: it was
built and tested outside the game, nobody has heard it in the game yet. *SET UP* opens the page with everything about it.

It plays one of two things, *Radio: what it plays*:

| | My own songs | What plays on this PC |
|---|---|---|
| What | music files of yours | Spotify, YouTube in your browser, any other player **that you have started yourself** |
| Who plays | the menu, with what Windows brings | that program; the menu only presses its media keys and moves its slider in the volume mixer |
| Title and artist | from the file, else from its name | from the program, if it tells Windows |
| Muffled outside the vehicle | yes | no, only quieter |
| Crossfade, order, announcements | yes | the program decides |

No login, no account, no key, no internet access. Nothing is downloaded, recorded, saved or sent, and nothing is embedded in the game.

## My own songs

- Put your files into `mods\VINCO\radio` (*Open the songs folder* makes the folder), or choose the music folder of Windows, or a folder of
  yours: copy its path in Explorer (*Copy as path*) and press *Take the folder from the clipboard*.
- **Each folder in it is a station.** Songs that lie beside the folders are the first station, *My songs*. Folders inside a station belong to it.
- MP3, M4A, AAC, WAV, FLAC and WMA. Windows itself reads them; the N editions of Windows need the *Media Feature Pack* for that.
- The files are only read. Left out: songs that exist only in a cloud, links, hidden files, drives in a network, files whose content is not
  what their name says. At most 6,000 songs and 60 stations.
- *Shuffled, none twice*: every song comes once before one comes again. *By name* sorts as Explorer does (2 before 10).
- **Announcements**: a folder `announcements` (or `ansagen`, `anuncios`) holds spoken pieces, a file `announcements.txt` written ones, a line
  each, `#` in front is a remark. In a station's folder they are for that station, beside the stations for all of them. The menu brings none.
- A song that cannot be played is skipped, and the log says why (`radio: left out`). If the game ends twice while the same song is being
  opened, that song is left out from then on; *Read the songs folder again* gives it another chance.

## What plays on this PC

- Start your player and play something; then it appears in *Radio: program on this PC*. A program that does not tell Windows what it plays
  cannot be shown or controlled. *The current one* is the one your media keys would reach.
- Its volume follows the game: full in the vehicle, quieter in the pause menu, in scenes and when somebody talks, silent on foot far from the
  vehicle. Only this one program's slider is moved, never the volume of Windows and never another program's.
- What the slider stood at is written down before it moves (`VINCO_RadioVolume.txt`) and given back exactly: when you switch the radio off,
  choose another program, or the menu ends. After a crash the next start of the menu does it. If you move the slider yourself meanwhile, yours stays.
- Behind another window the program always has its own volume: then you are not playing.
- *It pauses and goes on* presses pause and play instead. *It is left alone* only shows the title and lets you press the keys.

## While you play

- *In vehicles*, or also on foot as if you wore headphones. Out of the vehicle your songs play on inside, muffled, up to 18 m away.
- It waits in the pause menu, in scenes, while the game loads and behind another window. It fades when you die or are arrested. When
  somebody talks it is turned down, paused or left alone, as you choose.
- Keys while the menu is closed: `.` next, `,` back, `-` play or pause, `#` station on a German keyboard. The game gets these keys as well. Change them
  on the page; the media keys of your keyboard are in the list too.
- The widget (*ME › View › Radio widget*) shows station, title and artist for seven seconds when the song changes, always, or never. It
  comes in the six looks and is moved with *Arrange widgets*.

## The game's own radio

Your radio is an addition: the game's stations stay as they are, and both can play at once. No way is known to change how loud the game's
radio is from here. Switch it off in the vehicle, or turn its music down in the game's settings. *The game's own radio › Off while mine plays*
[Lab] asks the game to do it. The natives for off and on are known, but in the runs of 2026-12-22 the game said "off" before and after both, so it
is not proven that they work. The row therefore acts only when the game says that its radio is on, looks again after 1.5 s, tells you if nothing
happened, and gives back only what it switched off itself.

## Files

| File in `mods\VINCO` | What |
|---|---|
| `radio\` | your songs, if you use this folder |
| `VINCO_Radio.ini` | your folder, the station, the program, the song to go on with |
| `VINCO_RadioFile.txt` | the songs that are just being opened; gone when nothing is suspicious |
| `VINCO_RadioVolume.txt` | the volume of a program that is turned down just now; gone when it was given back |

All the menu reads and writes about it stays on your computer. The names of your songs and programs do not go into the log, except the name of a
song's file that could not be played.

## For testers

The word `radio` in `VINCO_ReleaseTest.txt`, or *Your own radio* on the release test page: two tones that are too soft to be heard, their place is
read back, next, pause, the end; all rows; the widget in six looks; one look whether Windows says what plays, without pressing or changing
anything. Outside the game: `radiotest` and `radioplaytest`.
