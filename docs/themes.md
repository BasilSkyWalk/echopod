# Making and sharing themes

A theme file changes EchoPod's colours, the shape of its bars and boxes, and a few spacings. The quickest way to make one is the theme editor, a web page at https://basilskywalk.github.io/echopod/; themes other people made are in its gallery at https://basilskywalk.github.io/echopod/gallery.html. This page covers using a theme, making one and sharing it. How the firmware reads the file is in `docs/architecture.md` under "Theme files".

## Using a theme

1. Make a folder called `Themes` at the top of the player's microSD card.
2. Copy the `.echotheme` file into it.
3. On the player, open Settings → Display → Theme. Theme files are listed after the built-in themes, each under its file name.

- The player lists up to 8 theme files. A file name (without `.echotheme`) may be 1 to 23 bytes long; longer ones are skipped.
- The name in the list is the file's name, so rename the file to rename the theme.
- Accent color lists the accents the theme offers, and is hidden for a theme that offers none. Dark and Light offer eight; a theme file can offer up to eight of its own.
- Highlight (gradient or flat) shows for any theme whose selected row is drawn as a gradient.
- If the file is deleted or damaged, the player goes back to the built-in theme you used last.
- Cover Flow is drawn in the theme's colours, unless the theme asks for the dark look as Light, Paper and Olive do.
- The cover panel on Home and the Now Playing faces (Cassette, VU meters and so on) keep their own colours.

The built-in themes are theme files too, kept inside the firmware: their sources are in `assets/themes`, and the editor's **Start from** list opens any of them.

## What a theme can change

- **16 colours:** the background, three strengths of text, the selected row, the header, dividers, the scrollbar, the battery colours and the row arrows.
- **10 boxes:** the selected row (three variants), the header, the toast, the fast-scroll letter, the scrollbar thumb and the three parts of the Now Playing progress bar. Each has a fill (flat or a top-to-bottom gradient), an optional border on any of its edges, an optional shine line, rounded corners and an inset.
- **5 spacings:** row height, padding, scrollbar width and inset, and the gap between a row's label and its value.

- **17 icons:** the status bar's play, pause, Bluetooth and charging marks, the battery, the arrow at the end of a row and Now Playing's play, pause and skip badges.

- **A wallpaper:** a picture behind the lists, one for each way the screen can be held.

- **Fonts:** its own typeface for titles, list text and small text.

- **The Now Playing layout:** where the cover, text, progress bar and times sit, for each way the player is held.

- **A Now Playing scene:** its own drawing of the whole Now Playing screen, from a short script.

- **A Home scene:** its own Home screen: the menu as a list, tiles with an icon each, or one item at a time, the album art, what's playing, anywhere on the screen. The buttons still move through the menu from top to bottom.

The other screens are the theme's lists, drawn in its colours, boxes, spacing, wallpaper, fonts and icons.

## Making a theme in the editor

The editor is a web page that runs the player's own interface, so the screen in the middle is exactly what the player draws. Nothing to install and no code to write.

- **One workspace.** The player's screen is in the middle. The left side is about the screen you're on: what's on it and what you can add. The right side is the theme's **Look**: Colours, Picture behind the lists, Lettering, Rows, title bar and spacing, and Icons, each opening when you click it. 
- **Three colours** set the whole theme: Background, Text and Accent, at the top of Colours. Changing Background or Text sets the colours made from them (soft text, lines, the title bar); changing Accent sets the highlighted row. **Colour sets** recolour everything in one click, and when something is hard to read one button fixes it. All sixteen colours are still there under "Every colour, one by one".
- **Click a thing to change it.** On a screen you drew, a small bar appears beside the part you pick: its name, the theme's colours as dots and a colour of its own, the three text sizes, lining up, square or round for a cover, a Corners slider for a box or a square cover, More, Duplicate and Remove. **More** opens every setting for the part on the right. On the screens the player draws, clicking a row, the title bar, the text or the background gives a bar with that colour to change on the spot.
- The tabs above the screen switch between Home, the lists, Now Playing, the lyrics page, Settings and a message, and the two buttons beside them turn the player sideways or upright. The buttons under the screen (or the arrow keys, Enter and Backspace once you click the screen) drive it.
- **Under the screen**, on Home and Now Playing, you choose what the player is doing: playing or paused, how far into the song, the volume, shuffle and repeat, and which song: a usual one, one with a long title and no cover, or one with lyrics. On Home you can also have nothing playing. **Show the volume change** shows the screen while the volume changes.
- **Themes**, at the top, begins from any built-in or shared theme, or opens an `.echotheme` file.
- **Rows, title bar and spacing** edits the boxes the player draws with: the selected row, the title bar, messages and the letter bubble, and under "Scrollbar and bars" the rest. Each has its fill (one colour or top to bottom), the colour of the text on it, a border and the edges it runs along, a shine along the top, rounded corners, gaps at the sides and above and below, and how see-through it is.
- **Home, Now Playing and the lyrics page can be drawings.** Open one above the screen and press **Make it my own**, and the screen is made of parts you place yourself: boxes (one colour, top to bottom, the wallpaper or no fill; rounded, bordered, narrowing toward the bottom, or with grid lines over them, which with no fill makes a fine screen over whatever is underneath), circles and rings, lines at any angle, text (the song, artist, album, lyrics as one line or a few, the audio format, the codec in a box, the times, your own words), the album cover (square or round, with a reflection), play and pause marks, seven-segment numbers and, on Home, the menu. Drag a part to move it, drag its corner to resize it, and drag a line's end to turn it; the arrow keys nudge it. **Add to this screen**, on the left, has the parts with a small picture each: Song title, Artist, Album, Album cover, Progress bar and times, Play button, Big time, All the lyrics, My own words, Box, Circle or ring, Line and, on Home, Menu as a list and Menu as tiles; the rest are under More parts. Click one and it lands on the screen looking right. **Lyrics, three lines**, under More parts, shows the lyric line being sung with the lines before and after it: **Lines** sets how many (1 to 5, the line being sung in the middle), the part's height is shared between them, and **Line being sung** and **Other lines** set the two colours. Any text part becomes one by choosing "Lyrics, a few lines" under Shows. The lines appear for lyrics with times, as lyrics do on every drawn screen, and a player with firmware older than this shows only the line being sung. **All the lyrics** shows every line of the song wrapped to the part's width, the line being sung in **Line being sung** with the others above and below it in **Other lines**, as on the player's own lyrics page; it's the main part of the **lyrics page**, which starts from Plain (the lyrics across the screen), Beside the cover (the cover, the artist and the progress on the left, the lyrics on the right) or Empty. The preview there plays the song with lyrics. A lyrics page you draw shows on players from this firmware on; older ones show their own. Menu as tiles and Menu as a list take each other's place. Make the tiles' group bigger or smaller and the tiles stretch to fill it. **Across** and **Rows** on the bar set how many tiles go across and how many rows show at once; Home has three to six items, and the rest scroll into view. A new part goes on the screen itself; tick "Add inside" with a group picked to put it in the group. "Start again from" gives a plain screen, VU meters, Cassette, Record player or LCD deck built from these parts, or an empty screen; on Home it also gives **Tiles**: a tile for each menu item, with its icon and name, four across sideways and two across upright.
- **Rounded corners on a cover.** A square cover can have rounded corners. The player can only draw a cover square or as a circle, so the editor paints the four corners over it in the colour of the box behind it, or the theme's background when there is none; pick the colour yourself under More. Over a wallpaper or a top-to-bottom fill the corners show as that one colour.
- **Lining up.** While you drag, a part snaps to the screen's edges and middle and to the edges and middles of the other parts, with a pink guide; hold Alt to place it freely. "Line up" in a part's settings puts it against an edge or in the middle of the screen (or of its group).
- **Several parts at once.** Shift-click parts, or drag across an empty or locked part, to pick several; then drag them together, line them up, space them evenly, group them, copy, duplicate or remove them. In the list, double-click a name to rename it, and the padlock locks a part so it can't be moved on the screen; a new drawing's background starts locked.
- **Copy and paste** (Ctrl+C, Ctrl+V) work between Home and Now Playing. Ctrl+G groups, Ctrl+Shift+G ungroups, Ctrl+D duplicates, Ctrl+A picks everything at that level and Delete removes.
- **Groups** move their parts together and can cut off whatever spills over. On the screen, a click picks the whole group and a double-click goes inside. In the list, drag a part by its dots: drop it on the middle of a group to put it inside, or on the top or bottom edge of any row to place it there, in or out of groups at any depth; it stays where it was on both screens. Shift-click first to drag several. **Fill its group**, in a part's settings, gives it the group's place and size and keeps them when the group is moved or resized; with no group it fills the screen. A filling part has no corner to drag, and dragging it on the screen moves its group. Its size can still follow the song, so a progress bar can fill its group and grow with the song. Lines, tiles' groups and parts inside copies can't fill. A group can be drawn many times: in a row or a grid, each copy turned a little further round the middle (a ring of lights), turning while a song plays (reel teeth), or once for each menu item (tiles on Home). A part inside copies can have **a colour for each copy**: give it two or more and the copies take them in turn, so every tile can be its own colour.
- **Moving with the music.** A part's place, size or angle can follow the song's position, the volume, or the left or right level, and a line can keep turning while a song plays. Its colour can change while playing or paused, when a level is high, when a menu item is highlighted, when a copy is lit by the song's position or a beat, and on shuffle, repeat and more; a part can also show only at those times. That's how the VU needles, the tape winding from reel to reel, the tonearm and the level bars work.
- **You draw a screen once.** A screen made your own from Plain, Tiles or Empty arranges its upright form from the sideways one: parts that overlap stay together, the stack runs top to bottom in reading order, text and bars take the width, and what sat at the bottom stays at the bottom. Turn the player upright and move anything, and that screen becomes yours; "Arrange it from the sideways screen" goes back. The four faces come with their own upright drawings. A part drawn the same way both ways is stored once.
- **A theme's own screen.** When a theme draws Home or Now Playing from its own script, Look gains "This screen's colours": every colour the script names, and the title bar's colours on that screen, ready to change. Clicking the screen jumps to them too. "Make it my own" on one of the four faces starts from that face drawn in parts, in its current colours, and "This theme's own" under Start again from goes back.
- Designs made with earlier versions of the editor open as drawings.
- **Lettering** has a card for titles, list text and small text. Each can stay the player's own, use a font file (drop a `.ttf`, `.otf`, `.woff` or `.woff2` on the card, pick one of three sizes, and tick **Crisp edges** for a sharp pixel look), come from a picture (**Download the template**, draw a letter in each box in any paint program, and drop the picture back; the pink guides are ignored, and a picture of your own works if its letters are in 16 equal boxes a row, starting with a space and going on in keyboard order), or be drawn: **Draw my own** starts from a set of capitals, digits and marks in a dot-matrix, block or fine style, with sliders for the dot size, the space between dots, the glow, boldness and the space between letters. Click any letter to change it on a grid with its baseline and width marked, start it from another letter, mirror it, turn it upside down or move it; letters the font lacks are shown dashed.
- **Picture behind the lists** takes a wallpaper: drop a picture on it or click to choose one, then fade it until the text reads well. A bar there and under Lettering shows how much of the player's room for pictures and fonts each one uses. When it is too much, the bar offers to remove a font or the wallpaper.
- **Colours** shows beside each text colour whether it is easy to read on what's behind it, with a **Fix** button when it isn't. **Colours from a picture** takes the main colours of any picture and makes a dark or light set from them that reads well. Every colour picker offers the theme's colours, the picture's and the ones you used last, and where the browser allows it the dropper picks a colour from anywhere on the screen.
- The ready-made parts (the progress bar with times, the play button, shuffle and repeat lights, level bars, the VU meter, the record player and the cassette) arrive as groups you can open and change like anything you draw.
- A note appears when something would be hard to read (see Readability below). Undo and redo are at the top.
- **My themes**, under Themes, keeps every theme you make in this browser, with earlier versions of the one that's open: one every ten minutes while you work, one before you open another theme over it, and any you keep yourself. "Go back to this" returns to one, and Undo comes back. Download a theme to keep it for good.
- **Getting around.** Drag the panel's left edge to make it wider, and click a heading to fold that section away. Ctrl and the mouse wheel, or a pinch, zoom the screen; drag the space around it, or scroll, to move about. It works with touch too. The first visit asks what to begin from (the player's dark look, its light look or Paper), then gives a short tour, and "Show me around" under Themes runs it again.
- **Put on my player**, at the top, has the three steps and **Save the theme file**, which saves the `.echotheme` file. **Save an editable copy** saves the same theme as a `.toml` text file, which is what you share in this repository. **Send to the gallery** sends that file in for you: give the theme a name of its own, say who made it and add a line about it, and it joins the gallery once it has been approved. When the theme has its own fonts, it asks where they're from.

The gallery page next to it lists the built-in samples and every theme in this repository's `themes` folder, with a picture of each, a download and an "Open in the editor" link. The heart on a theme likes it, once from each browser, and **Most liked first** puts the best-liked themes at the top.

### Building the editor yourself

It needs clang with the `wasm32` target and LLVM's `wasm-ld`, `llvm-ar` and `llvm-ranlib` (on Debian and Ubuntu, the `clang`, `lld` and `llvm` packages), Python with `tools/requirements.txt`, and Node 22 for the pictures.

```sh
cmake --preset web
cmake --build --preset web
python tools/web_editor.py --pages web/editor --module build/web/platform/web/echo_preview.wasm --themes assets/themes --community themes --definitions src/ui/include/ui --glyphs assets/fonts/glyph_pack.json --packs src/fonts/packs --output build/web-editor
node web/editor/render_theme.mjs build/web-editor
python -m http.server 8770 --bind 127.0.0.1 --directory build/web-editor
```

Then open `http://127.0.0.1:8770`. To try sending a theme and the likes as well, add `--service http://127.0.0.1:8787 --turnstile 1x00000000000000000000AA` to the `web_editor.py` line and run `node web/gallery-service/dev_server.mjs http://127.0.0.1:8770 8787` beside it: a stand-in for the gallery service that keeps what it's sent in memory and opens no pull request. The `render_theme.mjs` step draws `previews/<file>.png` for the gallery; given a theme and an output as well (`node web/editor/render_theme.mjs build/web-editor my.echotheme my.png`) it draws just that one.

## Writing a theme by hand

A source is a TOML file. Anything it leaves out comes from `assets/themes/dark.toml`, so a theme can be as small as a name and a few colours:

```toml
name = "Rosewood"
author = "Your name"
description = "Deep burgundy with a rounded selection"
selection = "selection"

[spacing]
row_height = 26

[colors]
background = "#1c0f14"
selection_top = "#a83250"
selection_background = "#7a2338"

[boxes.selection]
fill = ["selection_top", "selection_background"]
ink = "selection_text"
inset = [4, 2]
radius = 11
```

Pack it into a file for the player:

```sh
python tools/theme_pack.py --themes my-themes --base assets/themes/dark.toml --definitions src/ui/include/ui --output my-themes/packed
```

This packs every `.toml` in `my-themes` to `my-themes/packed/<file>.echotheme` and prints a warning for anything hard to read. A packed theme is 205 bytes without icons, about 2,000 with every title bar and list icon, and about 1,800 more with six Home tile icons at their largest (the player takes up to 3,072, so a theme can't have every icon at its largest), plus about 27,000 for each full-screen wallpaper and about 5,000 for each font.

### Top level

| Entry | Meaning |
| --- | --- |
| `name` | The theme's name, 1 to 23 bytes. Required. |
| `author` | Who made it, one line of at most 40 characters. Shown in the gallery. |
| `description` | One line of at most 120 characters. Shown in the gallery. |
| `selection` | Which box draws the selected row: `selection`, `selection_flat`, `selection_outline` or any other box name. |
| `cover_flow` | Cover Flow's album wall is always black. `"theme"` (the default) writes its titles in the theme's `text` and `text_secondary`; `"dark"` uses the player's own light text instead. A theme whose `text` is below 7:1 or whose `text_secondary` is below 4.5:1 against black always gets the player's text there, whatever this says, so a light theme stays readable. |
| `home_art` | `true` (the default) shows album art beside the Home menu, or below it when the player is upright; `false` gives the menu the whole screen. |

### `[colors]`

Colours are written `"#rrggbb"`. The screen shows 65,536 colours, so the last bits of each channel are dropped.

| Name | Used for |
| --- | --- |
| `background` | Behind lists and every plain screen. |
| `text` | Row labels and titles. |
| `text_secondary` | Row values, artists, and other second-rank text. |
| `text_tertiary` | The faintest text and marks, such as Now Playing's small print and the equalizer's scale. |
| `selection_background`, `selection_top`, `selection_shine`, `selection_text` | The selected row: by default its gradient runs from `selection_top` down to `selection_background` with a `selection_shine` line on top and `selection_text` on it. |
| `header_background`, `header_top`, `header_text` | The header bar: its gradient and its title. |
| `divider` | Thin lines, and the track of the progress bar. |
| `scrollbar_thumb` | The scrollbar. |
| `danger` | A low battery. |
| `success` | Charging. |
| `chevron` | The arrow at the end of a row that opens something. |

The names are only defaults for the boxes: a box can use any colour for any of its parts.

### `[[accents]]`

A theme can offer up to eight accents. Each replaces the selected row's three colours, and the player lists them under Settings → Display → Accent color:

```toml
[[accents]]
name = "Red"
selection_background = "#c0262e"
selection_top = "#e65458"
selection_shine = "#f48080"

[[accents]]
name = "Ruby"
selection_background = "#900020"
selection_top = "#b00030"
selection_shine = "#e06080"
```

- `name` is 1 to 12 bytes. Blue, Red, Orange, Green, Teal, Purple, Pink and Graphite are shown in the player's language; any other name is shown as written.
- `selection_background` fills the row (and the whole row with the flat Highlight), `selection_top` is the top of the gradient and `selection_shine` the shine line.
- The first accent is the one a player uses until someone picks another. A theme without accents keeps its own selection colours.
- Accents are never taken from `dark.toml`: a theme offers only the ones it lists.

### `[boxes.<name>]`

| Box | Draws |
| --- | --- |
| `selection` | The selected row. In the base theme, a gradient bar. |
| `selection_flat` | A second selected row to choose from. In the base theme, a flat bar. |
| `selection_outline` | A third. In the base theme, an outline. |
| `header` | The header bar. |
| `toast` | The short message that pops up at the bottom ("Added to Favorites"). |
| `section` | The big letter shown while fast-scrolling. |
| `scrollbar_thumb` | The moving part of the scrollbar. |
| `progress_track` | The empty part of Now Playing's progress bar. |
| `progress_fill` | The played part. |
| `progress_active` | The played part while you seek or change the volume. |

Only the box the top-level `selection` names draws the selected row; the other two selection boxes aren't drawn. A box you list replaces the base theme's box whole. What you leave out of it is off (no border, no shine, square corners), and a colour you leave out is `background`, so give at least `fill`, and `ink` for a box with text on it.

| Entry | Meaning |
| --- | --- |
| `fill` | A colour name, or `[top, bottom]` for a gradient. |
| `ink` | The colour of the text or arrow drawn on the box. |
| `border`, `border_width` | The border's colour name and its width in pixels. |
| `border_edges` | `"all"`, or a list of `"top"`, `"bottom"`, `"left"`, `"right"`. All four when a width is given and this is left out. |
| `shine`, `shine_height` | A highlight line along the top: its colour name and height in pixels. |
| `inset` | `[across, down]`: how far the box sits inside the area it's given, in pixels. |
| `radius` | Corner radius in pixels, up to 32. It is cut to half the box's shorter side, so a large value makes a pill. |
| `opacity` | How solid the box is, from 0 to 100 percent. 100, the default, is fully solid; lower values let the wallpaper or whatever is underneath show through. The player has 16 steps, so the value is rounded to the nearest one. |

Colours in a box are names from `[colors]`, never `#rrggbb`.

### `[spacing]`

| Name | Range | Meaning |
| --- | --- | --- |
| `row_height` | 18 to 40 | The height of a list row. |
| `padding` | 4 to 20 | The space at the left and right edges of lists, the header and most screens. |
| `scrollbar_width` | 1 to 8 | The scrollbar's width. |
| `scrollbar_inset` | 0 to 6 | The scrollbar's distance from the edge. |
| `detail_gap` | 2 to 16 | The space between a row's label and its value. |

Leave one out to keep the player's own value.

### `[now_playing]` and `[now_playing_portrait]`

A theme can move, resize, align or hide what the standard Now Playing screen shows, with one layout for the screen held sideways (`[now_playing]`) and one for upright (`[now_playing_portrait]`). Each place is a table of its own:

```toml
[now_playing.cover]
x = 124
y = 30
size = 72

[now_playing.title]
x = 10
y = 104
width = 300
align = "center"

[now_playing.album]
hide = true
```

| Place | What it is | Height if left out |
| --- | --- | --- |
| `cover` | The album cover; give `size` (1 to 170) in place of `width` and `height` | |
| `title`, `artist`, `album` | The three text lines | 22 |
| `format` | The codec box and the bit depth and sample rate | 16 |
| `detail` | The bit rate and the track's place, such as "3 of 12" | 16 |
| `modes` | Shuffle and repeat, and the hint while seeking | 16 |
| `progress` | The progress bar, which also shows the volume while it changes | 3 |
| `times` | The time played at the left end and the time left at the right end | 16 |
| `lyrics` | Where lyrics show; as many lines as its height holds, at most five | 95 |

- `x` and `y` are pixels from the top-left corner of the screen (the header is at the top, 24 pixels high sideways and 40 upright). The screen is 320 x 170 sideways and 170 x 320 upright.
- `align` is `"left"`, `"center"` or `"right"`, and moves text that is shorter than its box. Text longer than its box scrolls.
- A place the theme leaves out stays where the player puts it, so a theme can move only the progress bar. The player's places depend on the screen: without a cover the text moves left (sideways) or up (upright).
- While lyrics show they hide the cover and any text line they overlap, except the title. Put `lyrics` where the cover is to show lyrics in its place, or where the text is to show them in place of the text.
- The faces (Cassette, VU meters, Turntable, LCD deck) have their own layouts.

In the editor, show Now Playing, open **Now Playing layout → Places**, and drag a box on the screen, or tick a place and type its numbers. **Start from the player's layout** fills every place with where the player puts it now.

### `[now_playing_scene]`

A scene draws the whole Now Playing screen, below the header, from a short script: shapes, text, the cover and the progress, moving with the music. The built-in Cassette, VU meters, Turntable and LCD deck themes are made this way; their scripts are in `assets/themes`.

```toml
[now_playing_scene]
file = "orbit.scene"

[now_playing_scene.chrome]
header_top = "#1b2140"
header_background = "#10142a"
header_text = "#eef1fa"
```

- `file` names a script beside the source (or `script` holds it in the source, as a multi-line string).
- `chrome` is optional: the colours the header and status bar take while the scene shows. Any colour it leaves out is the theme's own.
- On the player, wearing the theme shows its scene on Now Playing; a theme without one shows the standard Now Playing in its colours.
- A scene takes at most 6,144 bytes once packed, and a theme with a Home scene too shares those 6,144 bytes between them. The packer and the editor say when it's too big, and where a script has a mistake.

### `[home_scene]`

The same for the Home screen, with the same keys: `file` or `script`, and an optional `chrome`.

```toml
[home_scene]
file = "my-home.scene"
```

A Home scene draws everything below the title bar, so it decides where the menu goes and what sits beside it. The player still owns the menu itself: the buttons move the highlight from one item to the next in order, and Play opens it. A theme without a Home scene shows the standard Home: the list, with the album art beside it unless `home_art = false`.

### `[lyrics_scene]`

The same for the lyrics page, the screen people open by choosing the playing song in Up Next, with the same keys: `file` or `script`, and an optional `chrome`.

```toml
[lyrics_scene]
script = """
backdrop(x, y, width, height)
lyrics(body, x + 8, y, width - 16, height, center, #f2f2f5, #6c6c78)
"""
```

A lyrics page scene draws everything below the title bar, which shows the song's title. It shows only while the song has lyrics: a song without them, or seeking with ▶ held, shows Now Playing instead. A theme without a lyrics page scene shows the player's own page in the theme's colours. Players older than this one ignore the scene and show their own page. The three scenes share the same 6,144 bytes.

## Writing a scene

`themes/orbit.scene` is a complete example in 40 lines; `assets/themes/cassette.scene` is a longer one. A script runs from top to bottom every time the screen is drawn, about ten times a second while a track plays.

### The language

```
const DEEP = #181418
let wide = width > height
let cx = wide ? 84 : width / 2
rect(x, y, width, height, DEEP)
if playing {
    spoke(cx, y + 80, (tick * 3) & 255, 24, 60, 66, #c8eeff)
} else if paused {
    icon(pause, cx - 9, y + 71, 18, 18, #c8eeff)
}
repeat mark from 0 to 48 {
    spoke(cx, y + 80, mark * 16 / 3, 40, 60, 68, mark < progress(48) ? #7fd3ff : #232a42)
}
```

- **Numbers** are whole, from about −2 billion to 2 billion, and work as in C: `/` drops the remainder and `%` keeps the sign of the left side. `0x` starts a hex number, and `#rrggbb` is a colour.
- **Names:** `const NAME = ...` must be known before playing; `let name = ...` is worked out as the scene runs, and `name = ...` changes it later. A name made inside `{ }` ends with the block, so both sides of an `if` can make their own.
- **Operators,** from loosest to tightest: `? :`, `||`, `&&`, `|`, `^`, `&`, `== !=`, `< <= > >=`, `<< >> >>>` (`>>>` shifts in zeros), `+ -`, `* / %`, and `-` and `!` in front. A comparison gives 1 or 0.
- **`if`** with `else if` and `else`, and **`repeat name from a to b { }`**, which runs with `name` from `a` up to `b − 1`.
- Words in `"quotes"` are text to show. Statements need no separators.

### What a scene knows

| Name | Meaning |
| --- | --- |
| `x`, `y`, `width`, `height` | The area below the header: 320 × 146 from y 24 held sideways, 170 wide upright |
| `playing`, `paused`, `scrubbing`, `volume_shown` | 1 when true |
| `tick` | Tenths of a second into the track; it moves only while playing |
| `now` | Milliseconds since the player started |
| `shown`, `duration` | Where the track is (the seek target while seeking) and how long it is, in milliseconds |
| `volume` | 0 to 32 |
| `badge` | The skip, play or pause mark to show: `none`, `play`, `pause`, `next` or `previous` |
| `shuffle_mode`, `repeat_mode` | 0 when off, then the player's shuffle and repeat modes in Settings order |
| `track` | The track's place in the queue |
| `has_cover` | 1 when the track has a cover; on Home, when there is album art to show |

### Functions

| Function | Gives |
| --- | --- |
| `min(a, b)`, `max(a, b)`, `abs(a)` | The smaller, the larger, the size |
| `sin(angle)`, `cos(angle)` | −255 to 255, for an angle of 0 to 255 per turn |
| `isqrt(a)` | The whole square root |
| `progress(w)` | How much of `w` the track has played, 0 to `w` |
| `volume_width(w)` | How much of `w` the volume fills |
| `present(text)` | 1 when that text is there, such as `present(lyric)` |
| `width(text, font)` | How wide that text is, in pixels |
| `segments(digit)` | The seven-segment pattern of a digit, for `digit()` |
| `items()` | On Home, how many menu items there are; 0 on Now Playing |
| `selected()` | On Home, which item is highlighted, from 0 |
| `item(n)` | Menu item `n`, to show with `text()` or `line()`: `line(item(selected()), title, ...)` |
| `item_icon(n, x, y, w, h, colour)` | On Home, the theme's icon for menu item `n`, centred in the area. It draws the icon that belongs to the item (`home_music`, `home_settings` and so on), whichever items are showing; nothing when the theme has no icon for it |

### Drawing

Places and sizes are pixels on the screen. `ring` takes sixteenths of a pixel for its smooth edges (`x * 16 + 8` is the middle of pixel `x`), and so does the width of a `spoke`.

| Command | Draws |
| --- | --- |
| `rect(x, y, w, h, colour)` | A filled box |
| `rounded(x, y, w, h, radius, colour)` | A box with rounded corners |
| `ring(x16, y16, outer16, inner16, colour)` | A disc, or a ring when `inner16` is above 0 |
| `spoke(x, y, angle, width16, from, to, colour)` | A bar turned to `angle` around (`x`, `y`), from `from` to `to` pixels out |
| `trapezoid(x, y, w, h, inset, colour)` | A box narrowing by `inset` on each side toward the bottom |
| `gradient(x, y, w, h, top, bottom)` | A box shading from `top` to `bottom` |
| `lattice(x, y, w, h, pitch, colour)` | Grid lines every `pitch` pixels |
| `segment_style(w, h, thickness, lean, lit, unlit)`, `digit(x, y, segments)`, `colon(x, y, lit)` | Seven-segment digits, as on an LCD |
| `clip(x, y, w, h)`, `unclip()` | Draw only inside a box until `unclip()`, up to 4 deep |
| `cover(x, y, size)` | The cover, square |
| `round_cover(x, y, radius)` | The cover cut to a circle around (`x`, `y`) |
| `icon(kind, x, y, w, h, colour)` | `play`, `pause`, `next` or `previous` |
| `bar(x, y, w, h, track, fill, hot)` | The progress bar; it shows the volume while that changes, in `hot` |
| `outline(x, y, w, h, colour)` | A one-pixel frame |
| `backdrop(x, y, w, h)` | The theme's wallpaper, or its background colour when it has none |
| `reflect(x, y, size, rows)` | A fading reflection of the cover drawn at (`x`, `y`), `rows` tall, below it |
| `menu(x, y, w, h)` | On Home, the menu as a list, in the theme's rows, selected row and arrows |
| `lyrics(font, x, y, w, h, align, sung, others)` | All the lyrics in the box, each line wrapped to its width, the line being sung in `sung` with its first row in the middle of the box and the others in `others` above and below it; `align` is `left`, `center` or `right`. Nothing while the song has no lyrics. Players older than this one stop a scene at it |

On Home, the cover is the album art Home shows: the album playing, or a different album every few seconds. Song, artist and album are the track playing, and empty when nothing is.

Text takes what to show: `song`, `artist`, `album`, `lyric` (the lyric line being sung), `lyric_before` and `lyric_after` (the lines just before and after it), `lyric_before2` and `lyric_after2` (the lines two away), `codec`, `stream` (such as "24-bit · 96 kHz"), `detail` (the bit rate and the track's place), `modes`, `feedback` (the seek hint or "Volume 20"), `elapsed`, `remaining`, or your own words in quotes. It also takes a font (`title`, `body` or `small`) and, where it says `align`, one of `left`, `center` or `right`:

| Command | Draws |
| --- | --- |
| `text(what, font, x, y, w, h, align, colour)` | The text, cut to fit the box |
| `line(what, font, x, y, w, h, align, colour)` | The text, scrolling while playing when it is wider than the box |
| `plain(what, font, x, y, w, h, colour)` | The text from the box's left edge |
| `times(font, x, y, w, h, left, right)` | The time played at the left of the box and the time left at the right |
| `format(font, x, y, w, h, align, colour)` | The codec in a box, then the stream |
| `codec(font, x, y, w, h, colour)` | The codec in a box |

A scene can't run away: it stops after 20,000 steps, a mistake in a file stops only that scene, and a scene the player can't read leaves Now Playing as Standard.

### `[fonts.title]`, `[fonts.body]` and `[fonts.small]`

A theme can bring its own fonts for three kinds of text:

| Font | Used for | Tallest line |
| --- | --- | --- |
| `title` | Header titles | 20 px |
| `body` | Lists, menus and most text, and the large status bar | 20 px |
| `small` | Second lines, small print and the status bar | 15 px |

The easy way is to name a TTF or OTF file that sits beside the theme's source:

```toml
[fonts.body]
file = "MyFont-Medium.ttf"

[fonts.small]
file = "MyFont-Regular.ttf"
size = 11
```

- Without `size`, the packer picks the largest pixel size whose line fits. A size whose line is too tall is refused.
- The font is drawn for the basic Latin letters, digits and punctuation, plus a few marks (curly quotes, dashes, the ellipsis, the euro sign, ★ and ✓) when the font has them. Any character a theme font lacks, such as accented letters, Cyrillic, Chinese, Japanese and Korean, is drawn in the player's own font on the same line.
- The editor's **Save an editable copy** writes a font out as its glyphs (each `{char, left, top, advance, rows}`, the rows like an icon's), so a source from the editor needs no font file.
- Only share a font whose licence allows it to be passed on, such as the SIL Open Font License. Put the licence in the pull request.

Fonts and the wallpaper share 28,224 bytes of the player's memory. A 16 px font takes about 5 KB and a whole-screen wallpaper 28 KB, so a theme with fonts needs a repeating or smaller wallpaper. The packer says how much a theme needs when it is too much, and the editor's memory bar shows what each font and the wallpaper use.

### `[wallpaper]` and `[wallpaper_portrait]`

A wallpaper is a picture painted behind the lists, in place of the background colour. `[wallpaper]` is for the landscape screen, 320 x 170, and `[wallpaper_portrait]` for the upright one, 170 x 320. The player shows 16 colours of it, mixed in a fine dot pattern to suggest more.

The easy way is to name a picture that sits beside the theme's source:

```toml
[wallpaper]
image = "rosewood.png"
dim = 40

[wallpaper_portrait]
image = "rosewood-tall.png"
dim = 40
```

- A picture bigger than the screen is scaled to cover it and cut at the middle. A smaller one keeps its size and repeats across and down, so a small pattern makes a small file.
- `dim` fades the picture toward the theme's `background` colour: 0 leaves it alone, 90 leaves a hint. Text sits straight on the wallpaper, so most pictures need 30 to 60.
- With only `[wallpaper]`, the upright screen stays plain, unless the wallpaper is at most 170 x 170: then it is used on both screens.
- Fonts and wallpaper share 28,224 bytes of the player's memory; see Fonts above.
- A full-screen wallpaper adds about 27 KB to the theme file for each screen.

A wallpaper can also be written out, which is what the editor's **Download source** does: `palette` lists up to 16 colours and each row is one character per pixel, the colour's place in the palette as `0`-`9` then `a`-`f`. Rows need the same, even length.

```toml
[wallpaper]
palette = ["#eef4f8", "#dfe9f1"]
rows = [
    "00000000",
    "00000000",
    "00000000",
    "00010000",
    "00000000",
    "00000000",
    "00000000",
    "00000000",
]
```

Where it shows: lists, menus, Settings, messages and the standard Now Playing screen. Cover Flow, the Now Playing faces, the cover panel on Home and the charging screen keep their own backgrounds. After the player has been connected to a computer or has rescanned the library, the wallpaper is read from the card again, so the theme file must stay in `Themes`.

In the editor, the Wallpaper section takes an image file for each screen, with a **Fade** slider and a **Repeat a small picture** box, and shows the 16-colour result.

### `[icons]`

An icon is a small shape, not a picture: you say how solid each pixel is and the player colours it, so the icon follows the theme (and turns red on a low battery, dim when Bluetooth has nothing connected, and so on). Leave an icon out to keep the player's own.

Each icon is a list of rows of text, one character per pixel: `.` is clear, `f` is solid, and `1`-`9`, `a`-`e` are the steps between, for soft edges.

```toml
[icons]
chevron = [
    ".4....",
    ".d5...",
    "..a8..",
    "...7b.",
    "....d5",
    "...6c.",
    "..98..",
    ".d5...",
    ".4....",
]
```

| Name | Largest size | Where | Coloured with |
| --- | --- | --- | --- |
| `status_play`, `status_pause` | 10 x 10 | Left of the status bar | The header's text |
| `status_bluetooth` | 7 x 10 | After the play mark | The header's text; `text_tertiary` when nothing is connected |
| `status_bolt` | 6 x 10 | Left of the battery while charging | `success` |
| `battery` | 22 x 10 | Right of the status bar: the frame | The header's text |
| `battery_level` | 22 x 10 | Drawn over the frame: the charge | The header's text; `danger` when low; `success` while charging |
| `chevron` | 12 x 18 | End of a row that opens something | `chevron`; the selected row's ink |
| `badge_play`, `badge_pause`, `badge_next`, `badge_previous` | 18 x 18 | Over the cover on Now Playing when you press a key | `text` on a `background` square |
| `status_play_large`, `status_pause_large` | 14 x 14 | The same, on the upright screen | |
| `status_bluetooth_large` | 9 x 14 | | |
| `status_bolt_large` | 8 x 14 | | |
| `battery_large`, `battery_level_large` | 30 x 14 | | |
| `home_music`, `home_audiobooks`, `home_podcasts`, `home_settings`, `home_diagnostics`, `home_now_playing` | 24 x 24 | On a Home the theme draws itself, wherever it puts `item_icon` (the tiles) | The colour the drawing gives |

- An icon may be smaller than its largest size. It is drawn centred in its place; the chevron's row makes room for its width.
- Every row of an icon needs the same length.
- `battery` and `battery_level` come together and at the same size. Draw the level as the battery looks when full: the player shows it from the left as far as the charge goes, so a level made of separate blocks works too.
- The upright screen has taller status icons. With no large icon the small one is used there, centred.
- The Now Playing faces (Cassette, VU meters and so on) keep their own icons.
- The Home tile icons have no built-in shape: the standard Home is a list without icons, so they show only on a Home the theme draws. Audiobooks, Podcasts and Now Playing are on Home only when there is something in them, and each item keeps its own icon either way.
- The colours, shapes and icons of a theme share 3,072 bytes. An icon takes half a byte for each pixel, so six 24 x 24 tile icons take 1,728; with every other icon redrawn too, make the tile icons 16 x 16 or smaller.

In the editor, the Icons section has a grid for each one: drag to paint, Shift-drag or right-drag to erase, set how solid the brush is, or fill the grid from an image file (its transparency becomes the shape; a picture without transparency is read as dark ink on light paper). The six Home tile icons each have a ready-made one to start from, at whatever size you set; starting Home from Tiles, or adding the ready-made tiles, puts them in for you.

## Readability

The packer and the editor measure the contrast of the pairs below and warn when one is under its floor. Contrast runs from 1 (the same colour) to 21 (black on white).

| What | Floor |
| --- | --- |
| `text` on `background` | 4.5 |
| `text_secondary` on `background` | 3.0 |
| `text_tertiary` on `background` | 2.5 |
| `chevron` on `background` | 2.0 |
| `danger` on `background`, `success` on `background` | 3.0 |
| The selected row's `ink` on its fill | 3.0 |
| The header's `ink` on its fill | 4.5 |
| The toast's `ink` on its fill | 4.5 |
| The fast-scroll letter's `ink` on its fill | 4.5 |
| The progress bar's fill on its track | 2.0 |
| `text` over the wallpaper, leaving out the worst tenth of its pixels | 3.0 |

For a gradient, the ink is measured against the end it reads worse on. A warning doesn't stop a theme from packing or from working on the player; `--strict` turns warnings into a failure, and themes in this repository's `themes` folder must pass it.

## Sharing a theme

**As a file.** The `.echotheme` file is the whole theme. Send it or post it anywhere; whoever gets it copies it into `Themes` on their card. Share the `.toml` as well if you'd like others to build on it: the editor's **Save an editable copy** writes it.

**In the gallery, from the editor.** Open **Put on my player**, fill in **Made by** and **Description**, and press **Send to the gallery**. The theme needs a name no other gallery theme has, and nothing the editor marks as hard to read. A theme with its own fonts also needs to say where they're from. Sending opens a pull request in this repository for you, with no account needed; the link under the button shows how it's going. At most three themes can be sent from one place in a day.

**In the gallery, by hand.** Open a pull request that adds one file, `themes/<file>.toml`:

- Name the file with 1 to 23 of `a-z`, `0-9`, `-` and `_`, and not the name of a file in `assets/themes`.
- Give it a `name`, an `author` and a `description`.
- A picture the theme names for its wallpaper goes in `themes` beside it, as a PNG, a font file as a TTF or OTF with its licence, and a scene script as `<file>.scene`.
- It must pack and pass the readability checks:

  ```sh
  python tools/theme_pack.py --themes themes --base assets/themes/dark.toml --definitions src/ui/include/ui --output build/themes --strict
  ```

The `themes` workflow runs the same check on the pull request, builds the editor and attaches a picture of every theme to the run (the `theme-previews` artifact). For a pull request from a branch of this repository, which is what the editor's button opens, it also shows the picture of each theme the pull request adds or changes in a comment, or says there that the check didn't pass. A pull request from a fork gets no comment; its picture is in the artifact. When the pull request is merged the gallery is rebuilt with the new theme in it.

Sending from the editor and the likes go through a small service, kept in `web/gallery-service` with its set-up steps in the `README.md` there. For a like it keeps a random number made in your browser, and for its daily limits a scrambled form of the address the request came from; it keeps no names and no accounts.
