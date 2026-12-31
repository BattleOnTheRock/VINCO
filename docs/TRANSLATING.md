# A new language for the menu

VINCØ speaks English, German and Spanish. Every other language is one text file that anybody can write. The menu finds it while the game runs.

New on 2026-12-25: tested without the game, not yet seen in it.

## Try it in two minutes

1. Open the folder `mods\VINCO\lang` of your game.
2. Make a text file there, named after the short code of your language: `pl.txt` for Polish, `cs.txt`, `tr.txt`, `uk.txt`, `pt-br.txt`.
3. Write this into it and save it **as UTF-8**:

   ```
   # language: Polski
   Back => Wstecz
   Settings => Ustawienia
   ```

4. Within two seconds the language is in SETTINGS > Menu > Language, under its own name. Choose it.

Every time you save the file, the menu reads it again. Texts that are not in it stay English, so a file can grow slowly.

## All texts

With Python 3 and the source of VINCØ:

```
python -I tools/lang_new.py pl "Polski"
```

This writes `pl.txt` with every English text and nothing behind the `=>`. The most important ones come first: rows and buttons, then messages, then descriptions, then the built-in mods. The first two groups are about 3,500 short texts; with them the menu already feels translated. `--beside de` writes the German line as a note over each text, `--beside es` the Spanish one.

After an update of the menu run the same line again: your translations stay, new texts come in empty, texts the menu no longer has go to the end of the file.

Without Python: SETTINGS > Menu > **Write the list of untranslated texts** writes the texts you have seen in this session that your file does not have.

## Rules for a line

One text is one line: `English => translation`. Never change the English side.

| In the text | What it is | What to do |
|---|---|---|
| `#` | any number: `# days` stands for 5 days and for 22 days | keep each one, in the same order |
| `{}` | a word that changes, such as a name | keep each one |
| `{1}` `{2}` | the first and the second changing word, where a translation needs another order | `{} owes {} => {2} … {1}` works |
| `\n` | a new line | keep it |
| `*word*`, `$` | bold, money | keep them |
| `\#` at the start | a text that begins with a number | keep the backslash on the left |
| `# ` at the start | a note | the menu does not read it |
| ` => ` with nothing behind it | not translated yet | stays English |

- A line with a `#` or `{}` too many or missing is left out; the rest of the file is used.
- A text in capitals (`SETTINGS`) finds the usual one (`Settings`). You need no line of its own.
- **Exact numbers win.** For languages with several plurals write the special cases as lines of their own, and the rest with `#`:

  ```
  1 day => 1 dzień
  2 days => 2 dni
  \# days => # dni
  ```

  Where that is too much, choose words that fit every number (`Dni: #`).
- A comma or a full stop inside a large number is set by the menu: every language but English gets the full stop, 27.114.
- Buttons and rows have little room. Try not to be longer than the German text; what does not fit is cut with `…`.

## Look at it before you share it

```
python -I tools/lang_check.py D:/pl.txt
```

It names the lines the menu leaves out, texts the menu does not have, lines that are there twice, lines that are much longer than in the other languages, and how much is translated. It changes nothing.

## When the menu does not take the file

It says so once in the game, and in the log on a line that begins with `languages:`.

| Message | What to do |
|---|---|
| it is not saved as UTF-8 | save it again as UTF-8 (in Notepad: Save as > Encoding) |
| the line with its name is missing | add `# language: Polski` near the top |
| its name has to be a short code | `pl.txt`, not `polish.txt` |
| it has no line with a translation | there is nothing behind any `=>` yet |
| it is larger than 8 MB | something else got into it |

If the file of the chosen language goes, the texts are English until it is back. An update of VINCØ does not touch your file. A menu older than this one ignores it.

## Which writings work

The menu draws with Segoe UI, a font of Windows. We looked at pictures of all of these:

- **Good:** every language in Latin letters (Polish, Czech, Turkish, Romanian, Vietnamese and others), Cyrillic, Greek. Georgian and Armenian letters are in the font as well.
- **Readable, with limits:** Chinese, Japanese, Korean, Thai and Hindi. Windows takes the letters from other fonts. Chinese, Japanese and Thai have no blanks between words, so long texts break at any letter, and some are cut earlier than they would have to be.
- **Not good enough:** Arabic, Hebrew and other writings from right to left. The letters are right and joined, but the menu puts every line at the left and builds sentences from left to right.

The game's own texts, the names on its map (`mapnames`, see [map-names.md](map-names.md)) and mods of others are not in this file.

## Giving it to others

The file is all they need. If it should become part of VINCØ, open an issue on the project page and attach it. Only send texts you wrote yourself.
