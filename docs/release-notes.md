# EchoPod release notes

## 0.16.0

Ogg Vorbis, folders in Playlists, equalizer preset files on the player, shuffle and repeat marks in the status bar, albums that stay gapless when the screen goes off, and fixes. This is the recommended release for both the 8 GB and the 512 MB Echo Mini. Tested on one Echo Mini 8 GB.

### Added

- **Folders in Playlists.** Hold ▶ on a folder under Music → Folders, or on its tile when Folders is a Cover Flow, and it appears at the top of Music → Playlists. There it opens as one list of its songs, like a playlist: an artist folder lists every song of its albums, disc folders included, with Shuffle all at the top. Hold ▶ on it again, in Playlists or under Folders, to take it out; a folder in Playlists has a ★ under Folders. It stays through a rescan as long as it keeps its name and its place on the card.
- **Ogg Vorbis** (`.ogg`) plays (by samanz, pull request 159). Like AAC and Opus it runs the second processor at 200 MHz. Vorbis files were already in the library, so no rescan is needed.
- **Equalizer preset files play on the player** (by samanz, pull request 158). Equalizer APO `.txt` files in a folder called `EQ` at the top of the card (for example an AutoEQ `ParametricEQ.txt`) now appear in the Equalizer list after Custom. They were hidden before because they crackled at high sample rates; above 48 kHz the two processors now share the work, and a 96 kHz FLAC with a ten-filter preset plays cleanly.
- **Shuffle and repeat icons** (Settings → Display, Off by default; by micdudk, pull request 94). A shuffle mark and a repeat mark show in the status bar after the Bluetooth mark while Shuffle or Repeat is on; Repeat one has a 1 inside its loop.

### Changed

- **Shuffle all in a folder plays everything inside it.** It used to leave out songs more than one folder down, so an artist folder whose albums are split into CD1 and CD2 folders had no Shuffle all.

### Fixed

- **Albums stay gapless when the screen goes off or on** (issue 157). With the screen off the player plays FLAC, ALAC, WAV and MP3 at 48 kHz or less with the processor at a lower speed, and it only changes speed when a song starts. When the screen went off or came back on during a song, the next song started after a short gap. Songs in the same folder now keep the speed the album is playing at; the speed changes at the next song from another folder, or at a skip or seek.
- **A FLAC seek can't freeze the player.** Seeking in a FLAC file with a stretch that doesn't read as FLAC could scan to the end of the file. The seek now lands on the last good frame before it.
- **A FLAC after a WAV could crash the player** when the main processor decodes FLAC itself, which it does when the second processor can't start, for example after an update until the restart. It now starts each FLAC clean.
- **A theme's own accent colours each show their own name** in the accent list (by samanz, pull request 161). Every row showed the same name.

### Known limits

- **The new features were tested on an 8 GB player only.**
- **With the screen off, an album that started with the screen on** plays at the higher speed until a song from another folder, a skip or a seek, which may cost a little battery. With the screen on, an album that started with the screen off keeps the lower speed until then, so menus can feel a little slower.
- **Ogg Vorbis** runs the second processor at 200 MHz, like AAC and Opus, which may cost some battery (not measured yet).
- **Folders in Playlists and favorite albums share room for 256.** A folder that's renamed or moved drops out of Playlists; add it again.
- The limits listed under 0.15.0 still apply, including Bluetooth headphones that connect but stay silent (issue 127).

### When you update

- **8 GB model:** copy `HIFIEC90.IMG`. **512 MB model:** copy `MINIV898.IMG`. Each model ignores the other's file.
- Your settings and library stay.
- After an update installs, restart the player before connecting it to a computer again.
- Delete the update file from the player once it has installed, or it installs again.

## 0.15.0

A lyrics page that themes can draw, ReplayGain, Vietnamese, more say over the volume buttons, a screen that can go dark in USB DAC mode, and fixes. This is now the recommended release for both the 8 GB and the 512 MB Echo Mini. Tested on one Echo Mini 8 GB.

### Added

- **A lyrics page** (discussion 111). Press ≡ on Now Playing for Up Next and choose the song at the top, the one playing: when it has lyrics, its row says Lyrics. Now Playing then shows only the lyrics, every line wrapped to the width of the screen instead of scrolling sideways, with the line being sung bright in the middle. Back goes back to the usual Now Playing. The buttons work as on Now Playing.
- **Themes can draw the lyrics page.** A theme file can now carry a design for the lyrics page beside Home and Now Playing, and the theme editor has a Lyrics page tab: press **Make it my own** and start from Plain, Beside the cover or Empty. The new **All the lyrics** part shows every line wrapped to its box, with one colour for the line being sung and another for the rest, and any drawn screen can use it. Drawn screens can also show the lines just before and after the one being sung (**Lyrics, three lines**). A theme without a lyrics page shows the player's own, in the theme's colours.
- **ReplayGain** (Settings → Sound → ReplayGain: Off, Track or Album). It evens out loudness with the `REPLAYGAIN_TRACK_GAIN` and `REPLAYGAIN_ALBUM_GAIN` values that taggers write, from FLAC, Ogg and Opus comments, MP3 (ID3 `TXXX`), M4A and APE tags. It moves the volume in 0.5 dB steps and never goes louder than your volume at the top of its range. echo-sync reads the values too.
- **Tiếng Việt** (Settings → System → Language), translated by BushMoss (discussion 80).
- **Swap volume buttons** now has *Volume only* and *Lists only* beside Off and On (discussions 107 and 123). *Volume only* turns the rocker around for the volume, skipping and seeking but not for lists, so in Portrait the button on top can raise the volume as well as move up.
- **The screen can go dark in USB DAC mode** (discussions 108 and 123). Power turns it off and on, any button lights it again and still does its job, and it also goes off by itself after Settings → Display → Screen timeout.

### Changed

- **Skipping while paused stays paused** (issue 138). Skipping to the next or previous song while paused (the rocker, the screen off, the Menu button or Bluetooth headphones) moves to that song and stays paused; ▶ plays it.

### Fixed

- **FLAC files with an ID3 tag in front** played as "Couldn't read track". Some rippers put an ID3 tag before the FLAC data; the player now skips it.
- **`tools/echo_history.py` says when it guesses dates** (issue 105). Plays recorded while the player's clock wasn't set are dated by counting back from when the tool runs; it now warns about them and says how to export them again with `--now`.

### 512 MB Echo Mini

Two owners have run 0.14.0 on the 512 MB model, and one of them went back to FiiO's firmware with `MINIV400.IMG` through EchoPod's updater and installed EchoPod again from it (thanks kc0ver and aj1no). The build now writes `MINIV898.IMG` itself (by kc0ver, pull request 146).

### Known limits

- **The new features were tested on an 8 GB player only.**
- **ReplayGain needs a rescan.** After updating, run Settings → Library → Rescan library once (or sync with echo-sync) so the values are read. Opus files with only `R128_TRACK_GAIN` and WMA files aren't read. In Track mode, between two songs that play gaplessly, the new level can start a moment before the new song.
- **A theme's lyrics page** needs this firmware; older players show their own page and skip it.
- **About 50 Vietnamese texts**, mostly ones added since the translation was written (the clock, equalizer presets and USB), show in English. The translations still haven't been checked by native speakers.
- **Going back to an older EchoPod** after choosing Tiếng Việt, *Volume only* or *Lists only* resets all settings. Choose another language or Off/On first.
- The limits listed under 0.13.2 still apply, including Bluetooth headphones that connect but stay silent (issue 127).

### When you update

- **8 GB model:** copy `HIFIEC90.IMG`. **512 MB model:** copy `MINIV898.IMG`. Each model ignores the other's file.
- Your settings and library stay. Rescan once for ReplayGain.
- After an update installs, restart the player before connecting it to a computer again.
- Delete the update file from the player once it has installed, or it installs again.

## 0.14.0

The 512 MB Echo Mini is supported. Nothing else changes from 0.13.2. Tested on one Echo Mini 8 GB; the 512 MB changes ran on two 512 MB players, by their owners, before they were merged.

**This is a pre-release.** Support for the 512 MB model is new, and the person who makes EchoPod has no such player, so 0.13.2 stays the recommended release until more owners have run this one. On an 8 GB player there's nothing to gain from it yet. If you have the 512 MB model, please say how it went in issue 19: https://github.com/BasilSkyWalk/echopod/issues/19.

### Added

- **The 512 MB Echo Mini** (by aaronbali, pull request 106, issue 19; tested on a second player by kc0ver, whose pull request 93 solved the same problem another way, with earlier testing of that one by diekampfwagen).
  - **Internal storage.** On that model internal storage is a different kind of chip (SD NAND where the 8 GB model has eMMC), and EchoPod couldn't read it, so its menus came up with no text. The player now tries the 8 GB model's start-up first, exactly as before, and the other kind only when the chip doesn't answer.
  - **Installing and updating.** The 512 MB model's firmware only installs a file called `MINIVnnn.IMG`, so the release has the same firmware under a second name, `MINIV898.IMG`. Copy that one to a 512 MB player, both to install EchoPod and to update it later. EchoPod on that model looks for `MINIVnnn.IMG` files, and takes FiiO's 512 MB firmware for the way back while refusing the 8 GB model's.
  - **The power button after switching off.** After EchoPod switched a 512 MB player off, the power button couldn't switch it on again; only the RST hole or a USB cable did. EchoPod now switches that model off the way FiiO's firmware for it does.

### Known limits

- **Going back to FiiO's firmware from a file hasn't been tried on a 512 MB player.** It should work as on the 8 GB model, with FiiO's `MINIVnnn.IMG` (for example `MINIV400.IMG`) in place of `HIFIECnn.IMG`, but nobody has done it yet. The way back that has been used on that model is maskrom (`docs/device-recovery.md`).
- **This image has run on an 8 GB player only.** Of the two 512 MB players, one ran the 512 MB changes on top of 0.13.0 and the other on top of 0.12.0, before 0.13.1 and 0.13.2 were added.
- The limits listed under 0.13.2 still apply.

### When you update

- **8 GB model:** copy `HIFIEC90.IMG`, as always. **512 MB model:** copy `MINIV898.IMG`. Each model ignores the other's file.
- Your settings and library stay.
- After an update installs, restart the player before connecting it to a computer again.
- Delete the update file from the player once it has installed, or it installs again.

## 0.13.2

Themes and the editor are no longer experimental, HE-AAC `.m4b` audiobooks play, Cover Flow titles stay readable on themes with dark text, and five faults found by reading the code are fixed. Tested on one Echo Mini 8 GB.

**0.13 is now the recommended release.** Themes and the editor have been used on other people's players since 0.13.0, and fourteen themes have come into the gallery from them, so this release replaces 0.12.0 as the one to install. Theme files made for 0.13.0 and 0.13.1 work as they are.

### Fixed

- **HE-AAC audiobooks that name their high band outright** (by micdudk, pull request 98, issue 76). Some `.m4b` and `.m4a` files say in their header that they are HE-AAC instead of leaving the player to find out, and EchoPod refused them. They now play like other HE-AAC: without the high band, so a little duller than AAC-LC, and HE-AAC v2 in mono.
- **Cover Flow titles on themes with dark text.** Cover Flow always draws its album wall on black, but a theme file's titles were drawn in the theme's own text colour, so Millennium, Glacier and Receipt put dark titles on black. When a theme's text can't be read on black, Cover Flow now uses the player's own light text. Themes already on your card are fixed without saving them again.

Found by reading the code:

- **The library after connecting to a computer.** With an update file that was already installed still on internal storage, connecting to a computer and ejecting without copying anything could leave the library unreadable, with empty lists and tracks that wouldn't start, until the player was restarted.
- **A change in a track's last moment.** Changing repeat or shuffle, or adding a song to Up Next, in the last third of a second of a track could leave Now Playing on the track that had just ended while the next one played, and then play a track twice. The player now moves on to the track you hear, and the change applies from there.
- **The position in very long files.** A single file played for about 12 hours without seeking (13.5 hours at 44.1 kHz, less at higher sample rates) showed its position back at the start, and an audiobook's saved place went with it.
- **A damaged long file name on a FAT32 or FAT16 card** could make the player follow the wrong part of the card for the files read next. Such an entry is now ignored.
- **A skip or seek at the wrong instant** could, very rarely, begin the new track with a piece of the old one or end it at once.

### Changed

- **In the editor, parts can be dragged into groups,** at any depth, and a part can be set to fill its group and follow it when the group moves or changes size (asked for in discussion 110).
- **The Experimental tag is gone** from the editor and the gallery.

### Known limits

- **Some Bluetooth headphones connect but stay silent** (issue 127): reported with AirPods Pro 2 and a Sony WH-1000XM5. It hasn't been reproduced on the player and earbuds used for testing, and the cause isn't known yet.
- **The five faults found by reading the code were not seen on a player first.** Their fixes are checked by tests on a computer, and the release was then run on one player.
- The limits listed under 0.13.0 for themes and the editor still apply.

### When you update

- Your settings and library stay. Coming from 0.12.0, a player that showed Cassette, VU meters, Turntable or LCD deck now has it as its theme; 0.13.0 below says what else changed.
- If you pick one of those four and later go back to 0.12.0 or earlier, that firmware resets all settings to their defaults. Choose Dark or Light before you go back.
- After an update installs, restart the player before connecting it to a computer again.
- Delete the update file from the player once it has installed, or it installs again.

## 0.13.1

Bluetooth headphones no longer crackle between tracks of different sample rates, and the player does less work while the screen is off and when it draws. Tested on one Echo Mini 8 GB.

**Themes and the editor are still experimental**, as in 0.13.0, so 0.12.0 stays the recommended release until more people have used them.

### Fixed

- **Crackle between tracks over Bluetooth** (issue 21). When the next track had a different sample rate, 44.1 and 48 kHz for example, the player switched its DAC off and on again for the new rate. On wired headphones that was muted; over Bluetooth nothing muted it, and the headphones played it as a crackle. The DAC now stays on and only changes its rate, so the change is silent over Bluetooth and a little quicker on wired headphones.

### Changed

- **Less work with the screen off.** While the screen is off the player now looks after its keys and the audio every 4 ms instead of every millisecond and sleeps in between, and it no longer prepares a screen nobody is looking at: a track change in the dark reads no cover and no lyrics until the screen comes on. Key presses are as quick as before.
- **Drawing takes fewer steps for the same picture.** Backgrounds and boxes are filled two pixels at a time, text is drawn with less work per pixel, and a long title that scrolls no longer makes the player draw every frame twice.
- **Diagnostics → Power** ends with `d` and a number, for example `d93`: the share of time the processor slept, as last read while the screen was off.

### Known limits

- **What the screen-off changes save in battery hasn't been measured.**

### When you update

- Your settings and library stay.
- After an update installs, restart the player before connecting it to a computer again.
- Delete the update file from the player once it has installed, or it installs again.

## 0.13.0

Themes you can make yourself. A theme file changes the whole look of the player, from its colours to a Home screen of your own, and a web editor makes one without writing anything. Also Shuffle all in folders, and a fix for going back to FiiO's firmware. Tested on one Echo Mini 8 GB.

**This release is experimental.** Themes and the editor are new and have been tried by one person on one player, so 0.12.0 stays the recommended release until more people have used them. A theme file made now may need opening in the editor and saving again after a later release, so keep an editable copy of what you make. To go back to 0.12.0, choose Dark or Light as the theme first (see When you update). Tell us what breaks or confuses you: https://github.com/BasilSkyWalk/echopod/issues.

### New

- **Theme files.** Copy a file ending in `.echotheme` into a folder called `Themes` at the top of the microSD card and pick it under Settings → Display → Theme, after the built-in themes. The player lists up to 8. A theme file sets the 16 colours, the shape of the selected row, title bar, messages and bars (fill, border, shine, rounded corners, how see-through), the row height and spacing, the accents offered under Accent color, and can bring its own icons, a wallpaper behind the lists for each way the player is held, and its own fonts for titles, list text and small text. If the file is deleted or damaged, the player goes back to the built-in theme you used last.
- **A theme can draw Home and Now Playing itself.** These screens can be made of parts placed anywhere: boxes, circles, lines, text, the album cover, play marks, big numbers and the menu. Parts can move, grow or change colour with the song's position, the volume and whether a song is playing. Home can show its menu as a list or as tiles with an icon for each item. The buttons still move through the menu in order.
- **A theme editor in your browser:** https://basilskywalk.github.io/echopod/. The screen in the middle is the player's own code running, so it shows exactly what the player will draw. Three colours set the whole theme, and it says when text would be hard to read and fixes it. Click anything on the screen to change it; add a song title, a cover, a progress bar or menu tiles from a shelf of parts; draw the sideways screen and the upright one arranges itself. Take colours from a picture, drop in a wallpaper, use a font file or draw your own letters and icons. Try the theme playing, paused, part way through a song, with lyrics or a long title. Nothing to install: your themes are kept in the browser, and **Put on my player** saves the file.
- **A gallery of themes** next to the editor, each to download or open in the editor and change: Aurora, Deck, Glacier, Glass, Millennium, Mosaic, Orbit, Poster, Receipt and Rosewood. `docs/themes.md` covers making and sharing one.
- **Shuffle all in folders.** Every folder that holds songs, either its own or in its immediate subfolders, starts with **Shuffle all**. It plays those songs shuffled and leaves songs in deeper folders out. The top-level Folders list has no Shuffle all, and audiobooks and podcasts don't get one. The list still opens on the first song.
- **Diagnostics → Frame time** splits the time each frame takes into covers, reflections, text, the wallpaper or background, boxes, a theme's own shapes, the change check and audio.

### Changed

- **Cassette, VU meters, Turntable and LCD deck are themes now.** They are under Settings → Display → Theme with the others, and the separate Now Playing setting is gone. A player that showed one of them keeps showing it. Each brings its own colours for the lists as well, so a face can no longer be paired with another built-in theme on the player; to mix them, open the face in the editor and change its colours.
- **Accent color lists the accents the theme offers**, and is hidden for a theme that offers none. Dark and Light still offer their eight.

### Fixed

- **"isn't a valid image for this player (E6/30)" when going back to FiiO's firmware** (issue 1). On some 8 GB players the firmware area holds two copies of EchoPod but not two copies of FiiO's 32 MiB image, and EchoPod refused FiiO's file because it didn't fit a slot. On those players EchoPod now writes FiiO's image over the first copy only, checking every block as it goes: the same write the maskrom recovery in `docs/device-recovery.md` makes. Players with room for two copies install FiiO's firmware as before, second copy first.
- **The code after "isn't a valid image"** has a third number, the size of the firmware area in MiB, after the slot size: `(E6/30/60)`.

### Known limits

- **A Home or Now Playing that a theme draws is redrawn about ten times a second while a song plays.** What that costs in battery hasn't been measured. Themes that only change colours, shapes, fonts or the wallpaper redraw as the built-in ones do.
- **A theme's pictures and fonts share about 27 KB on the player.** A wallpaper the size of the screen takes nearly all of it, so use a small repeating picture to have your own fonts as well. The editor shows how much is used.
- **A theme's colours, shapes and icons share 3,072 bytes.** Six Home tile icons at their largest take more than half of that; the editor says when it's too much.
- **Rounded corners on a cover are painted over it in one colour**, so they look right on a plain background and show as that colour over a wallpaper or a top-to-bottom fill.
- **The editor is tested with a mouse.** Dragging parts with a finger on a phone or tablet hasn't been tried.
- **Themes you make are kept in that browser only.** Save the file, or an editable copy, to keep one for good.
- **Home tiles and the parts shelf are new,** and have been tried on one player with two themes.
- **A power cut near the end of that one-copy install** leaves the player unable to start until FiiO's firmware is written through maskrom. EchoPod's own copy stays usable until the write reaches it, which on a player with 30 MiB slots is the last 2 MiB. Install with the battery charged, and don't unplug or press RST while it runs.
- **The cause is read from the code and the E6/30 report, not from an affected player.** The one-copy install is tested on a computer; nobody has run it yet on a player that showed E6/30.

### When you update

- Your settings and library stay. A player that showed Cassette, VU meters, Turntable or LCD deck now has it as its theme.
- If you pick one of those four and later go back to 0.12.0 or earlier, that firmware resets all settings to their defaults. Choose Dark or Light before you go back.
- After an update installs, restart the player before connecting it to a computer again.
- Delete the update file from the player once it has installed, or it installs again.

## 0.12.0

New looks and new formats, from five community pull requests: seven colour themes, four retro Now Playing faces, `.m4b` audiobooks with chapters, QOA playback, folder order by file name and a complete Polish translation. Tested on one Echo Mini 8 GB.

### New

- **Seven more colour themes** (by hva314, pull request 73). Settings → Display → Theme adds Fjord, Dusk, Neon, Phosphor, Paper, Olive and High contrast next to Dark and Light. Accent color shows only on Dark and Light, and Highlight only on the themes with a gradient bar (Dark, Light, Fjord, Dusk and Paper). Switching themes keeps your accent and highlight for when you come back. Cover Flow and the Home cover panel stay dark on every theme.
- **Now Playing faces** (by hva314, pull request 73). Settings → Display → Now Playing adds Cassette, VU meters, Turntable and LCD deck next to Standard, which stays the default. Every face has a portrait layout, its own colours, and shows the seek target, volume, skip and play badges and the current lyric line. Faces move only while a track plays, about ten frames a second. The Turntable prints the album cover across the record like a picture disc, and shows black vinyl with a red label when there's no cover. The VU needles and the LCD spectrum are for show: the player has no audio-level data.
- **`.m4b` audiobooks with chapters** (by micdudk, pull request 74). `.m4b` files are found and play like `.m4a`. A book with embedded chapters (the Nero chapter list that m4b-tool, mp4v2 and ffmpeg write) shows "Chapter N of M" on Now Playing, ≡ opens the chapter list with each chapter's start time, picking one jumps to it, and a one-file book's bookmark and shelf row keep the chapter. Vol+ and Vol- still jump 30 s and 15 s. Chapter titles aren't shown yet, and a book with more than 160 chapters plays without them.
- **QOA plays** (by boromil, pull request 49). `.qoa` files show up in the library (with their length) and play, mono or stereo, with seeking that lands on the exact sample. They use the same queue and gapless hand-over as the other formats. The decoder is the reference implementation by Dominic Szablewski (`third_party/qoa`, MIT), which also runs in the simulator. QOA files carry no tags, so their names come from the folders and file name.
- **Polish is complete** (by boromil, pull request 48): the language names, settings and diagnostics are translated, and the playback, seeking and rescan wording fits each screen.

### Changed

- **Folder View lists a folder's tracks by file name** (by mahyarrezghi, pull request 31), comparing numbers in names as numbers, so `1`, `2`, `10` stay in order and a folder of songs from different albums no longer follows their unrelated track numbers. A folder that holds a single album still plays by disc and track number. Audiobook and podcast folders follow the same order.

### When you update

- Your settings stay. If you pick one of the new themes and later go back to 0.11.1 or earlier, that firmware resets all settings to their defaults.
- Rescan the library (Settings → Library → Rescan library), or run the new echo-sync, to see `.m4b` and `.qoa` files you already have, count book chapters and apply the new folder order. An older echo-sync leaves `.m4b` and `.qoa` files out.
- After an update installs, restart the player before connecting it to a computer again.
- Delete the update file from the player once it has installed, or it installs again.

## 0.11.1

Smoother and steadier: 192 kHz FLAC plays cleanly again, and menus, Cover Flow and card reads do less work. Tested on one Echo Mini 8 GB.

### Fixed

- **192 kHz FLAC plays cleanly again.** Since 0.11.0, FLAC at 176.4 and 192 kHz could crackle and play at the wrong speed: the second core waited for the main core before decoding the next block, so at those rates the audio ran out. It now decodes the next block straight away, and runs at full speed for FLAC and ALAC above 96 kHz.
- **The clock and battery percentage in landscape** no longer come and go as the minutes change (issue 57). The header title is a few pixels narrower to make room for the clock.
- **Long tracks on FAT32 storage** (internal storage, and microSD cards of 32 GB or less) no longer take more work to read the further they play. Covers and the library also load with fewer reads on FAT32.
- **If the audio buffer ever runs dry,** you hear a moment of silence instead of the last fraction of a second again.
- **Moving between FLAC or ALAC and MP3, AAC or Opus, or turning the equalizer on or off,** now gives a short clean gap at the next track instead of a possible crackle on hi-res tracks.
- **A key no longer sticks** when many presses arrive during a long rescan (a volume key could keep stepping), and taps made during a rescan aren't replayed afterwards.

### Smoother

- Slides start once the new screen has loaded, so the first frame doesn't jump.
- Cover Flow moves the same way at any frame rate, and a slow frame no longer snaps straight to the album.
- Going back to a list doesn't reload it. Opening a long playlist in Cover Flow, starting playback from a long list, the fast-scroll letter and the Home cover read far less from the card.
- The resume save every 15 s waits until a slide or fade has finished.

## 0.11.0

This release answers most of the requests from GitHub and Reddit: listen history, a clock, music on internal storage, grouped settings, and fixes for battery life, Bluetooth, USB and the SD card. Tested on one Echo Mini 8 GB.

### New

- **Listen history for Last.fm and ListenBrainz** (issue 38). Each time you connect to a computer, the player adds what you played to `/.scrobbler.log` on the card, the file Rockbox-style uploaders read (for example rb-scrobbler). `tools/echo_history.py` can also write it. A play counts when the track is over 30 s and you heard half of it or 4 minutes. Audiobooks and podcasts aren't logged. Settings → Listen history turns it off.
- **A clock** (issue 23). EchoPod reads the player's clock chip at start, sets it from your computer at the end of every echo-sync, and Settings → Date & time sets it by hand. Settings → Clock shows the time in the status bar. Listen history uses it for real play times; without a set clock, times are estimated by counting back from when you connect. A clock dated before this firmware was built counts as not set, and the first start after installing asks once to set it. Diagnostics → Clock shows what the chip holds.
- **USB DAC mode:** play/pause, next and previous reach the computer; volume keys no longer crackle; the DAC screen shows the battery; Swap volume buttons and portrait apply.
- **Ask when connected:** plugging into a computer asks Storage, DAC or Charge only (issue 5). Settings → Ask when connected turns it off.
- **Music on internal storage** (issue 36). Music on the player's own storage is in the library too, as an "Internal storage" folder; Settings → Music folders leaves its folders out. echo-sync finds the player's internal storage drive by itself. The library files stay on the microSD card.
- **Settings are grouped** into Sound, Display, Library, Buttons and System.
- **Settings → Music folders:** untick top-level folders to leave them out of the library.
- **Cover Flow for folders and playlists** (issue 17): Settings → Folders & playlists → Cover Flow. **Settings → Cover Flow** shows 5 or 3 covers, and the outer covers are smaller.
- **Lyrics:** a `.lrc` file next to a track shows on Now Playing. Settings → Lyrics turns them off.
- **Settings → Theme → Light.**
- **Album versions:** albums tagged with `ALBUMVERSION` show separately, for example "Abbey Road (2019 Remix)".
- **Settings → Animations:** Normal, Slower or Faster (issue 15).
- **Settings → Bluetooth level → Louder** for headphones that are too quiet (issue 28).
- **Settings → Portrait status bar → Large** and **Settings → Power on → Hold**.
- **Polish** (by micdudk, pull request 39) and **Bahasa Indonesia** (issue 30). The Indonesian text hasn't been checked by a native speaker yet.
- **Traditional Chinese** (Big5 level 1) and more punctuation in names (issue 30).
- **FLAC files with blocks up to 16,384 samples** play.
- **More than 2,673 album covers** on the player: covers.bin grows during a rescan.
- **Diagnostics:** Power, Savings, USB errors, Last update, Last stack and Stack.

### Fixed

- **No microSD card:** Home and Music now say so, and saving a setting without a card asks for one (issue 42).
- **SD card waits have a time limit**, so a card that stops answering gives an error instead of freezing the player (issue 43).
- **The first start after an update** shows the start-up screen and a lit "Checking for changes" instead of a black screen.
- **Battery:** the second core sleeps when it has nothing to decode; FLAC, WAV, ALAC and MP3 at 48 kHz or less play at 96 MHz with the screen off; after 30 s paused the audio hardware powers down; the screen sleeps when it's off; the percent moves 1 point at a time and holds still for 30 s after plugging in or out.
- **Bluetooth:** the stream starts once the headphones report they're ready instead of straight away; the opening of a track isn't lost; garbled replies from the Bluetooth chip no longer drop the link; Play wakes a module that switched itself off.
- **Clicks** at track changes between sample rates and at pause (issue 21), and the first part of a track no longer cut off.
- **Embedded art in Opus and Ogg files** (issue 29), and albums sharing a folder get their own covers.
- **USB storage:** short dips in USB power no longer end the session, card reads are retried, and a reseated card is found again.
- **Scrolling titles** move smoothly (issue 21).
- **The rescan code is checked against the running firmware** before it runs.

### When you update

- Your library and settings stay as they are. Going back to 0.10 or earlier resets settings to defaults.
- After an update installs, restart the player before connecting it to a computer again.
- Delete the update file from the player once it has installed, or it installs again.
- Set the clock after installing (Settings → Date & time) or sync with echo-sync. A clock dated before the firmware was built counts as not set, and the player asks once after the update.

## 0.10.1

### Fixed

- **Audiobooks and podcasts at 22 kHz play** (issue 37). Files at 8, 11.025, 12, 16, 22.05, 24 and 32 kHz used to be refused with "22.1 kHz isn't supported". The player now plays them at a rate it supports (2 to 6 times theirs), filling in the new samples smoothly between the real ones. Now Playing still shows the file's own rate.
- **Sample rates show exactly**, for example 22.05 kHz instead of 22.1 kHz.

### When you update

- Your library, settings and everything else stay as they are.
- Delete the update file from the player once it has installed, or it installs again.

## 0.10.0

This release answers most of the open GitHub issues.

### New

- **Play all and Shuffle all** at the top of every artist's, album artist's and genre's album list, and Shuffle all on All Songs and playlists (issues 9 and 22). The list still opens on the first album, so scroll up to reach them.
- **Settings → Volume buttons:** *Tap: volume, hold: skip* (as before), *Tap: skip, hold: volume*, or *Tap: volume, hold: seek* (issues 21 and 25). In every mode, holding the rocker right after tapping the volume keeps changing the volume (issue 5).
- **Settings → Swap volume buttons** turns + and − around (issue 25).
- **Settings → Menu button → Next track:** on Now Playing and with the screen off, ≡ skips to the next track; hold ≡ for Up Next (issue 26).
- **Hold ≡ anywhere outside Now Playing to open Settings** (issue 21).
- **Settings → Accent color** (Blue, Red, Orange, Green, Teal, Purple, Pink, Graphite) and **Highlight** (Gradient or Flat) (issue 20).
- **Settings → Battery percent** hides the number beside the battery icon (issue 24).
- **Settings → Cover Flow order → Album title** sorts Cover Flow by album name instead of album artist (issue 18).
- **Settings → Artist albums → Cover Flow** opens an artist, album artist or genre as a Cover Flow of only their albums (issue 27).
- **Start screen** can also be Album Artists, Genres, Folders or All Songs (issue 22).
- **Russian and Ukrainian** interface languages (issue 21). Not yet checked by a native speaker; corrections are welcome.
- **`tools/echo_bookmarks.py`** lists the audiobook and podcast bookmarks on a card, or with `--finished` prints the finished episodes one per line for sync scripts (issue 16).
- **Diagnostics → Panel** shows the screen's ID, which says which of the two screen start-up sequences the player uses (issue 15).

### Fixed

- **Turning off with the screen off now shows "Goodbye"** (issue 5). Before, the player switched off silently, so it looked like nothing happened. The sleep timer and auto off still turn off without lighting the screen.
- **Fast scroll no longer races through the alphabet** (issue 5): after 3 s of holding it moves one letter every 0.45 s instead of one every 0.12 s.
- **Holding the rocker in Cover Flow speeds up**, up to 4 albums a step (issue 5).
- **A "?" at the end of some titles** (issue 21): invisible characters such as a stray byte-order mark, zero-width spaces and control codes are dropped, and bytes 0x80–0x9F in Latin-1 tags are read as Windows-1252 (curly quotes, dashes, "…"). Rescan the library to apply it. echo-sync does the same.
- **The Bluetooth icon is a crisp 5 × 9 drawing** instead of thin diagonals that blurred at status-bar size (issue 21).
- **Going back to FiiO's firmware** (issue 1):
  - The search for the second firmware slot prefers the copy that matches the first slot, so an old leftover firmware header can no longer make the slot look too small.
  - "isn't a valid image" now ends with a code such as `(E6/32)`: the reason (1 size, 2 header, 3 header copy, 4 checksum, 5 wrong model, 6 doesn't fit, 7 can't boot) and the slot size in MB.
- **Portrait album lists drop the year** so album names have more room (issue 5).

### Not in this build

- FLAC files with blocks over 4,608 samples (ffmpeg's default at 96 kHz) still don't play (issue 5). Re-encode with `flac -b 4096` until the decoder's buffers can be reorganised.
- Lyrics (issues 3 and 14), Cover Flow for folders and playlists (issue 17), the 512 MB model (issue 19, waiting on the contributor's pull request), a clock (issue 23) and the USB mode prompt and long-press power-on (issue 5).

### When you update

- Your library, settings, equalizer, orientation, language and Bluetooth headphones stay as they are. The new settings start at their old behaviour.
- The settings file gains 8 bytes. Going back to 0.9.1 or earlier makes that firmware ignore the file and start from default settings.
- Rescan the library once (Settings → Rescan library) to clean up titles that showed "?".
- Delete the update file from the player once it has installed, or it installs again.

## 0.9.1

Most of this comes from a comparison with FiiO's 4.0.0 firmware that velppa's Claude Code made (issue 12). Tested on the one Echo Mini 8 GB.

### New

- **Settings → Filter and Balance.** Filter has five options, 1 to 5, that write FiiO's five DAC filter values; the names aren't known, so they're numbered. Balance runs from L12 to R12 and turns the louder side down by one dB a step (the step size is a guess, not FiiO's). Both are saved and apply at once.

### Fixed

- **The quietest volume steps are quieter.** Step 1 starts at FiiO's quietest level and the first three steps rise smoothly from it. Before, step 1 was about −60 dB, which was loud with sensitive in-ear monitors.
- **Bluetooth has its own volume curve**, 6.5 dB quieter than wired, as in FiiO's firmware.
- **The screen type is read from the panel** (READ ID) instead of assumed, so a unit with the other panel gets its own start-up sequence. Tested only on a panel that uses the one EchoPod already used.
- **The headphone-jack detect pins get their pull settings at start-up**, as in FiiO's firmware, not only when audio goes to Bluetooth.
- **Turning off while music plays powers the DAC down first**, which should avoid a pop.
- **The updater also installs `ECHOMINI.IMG`**, checked before `HIFIEC00.IMG` to `HIFIEC97.IMG`.
- **The second firmware slot is found by its header** when it isn't where EchoPod assumed it, so internal-storage writes are fenced to the real slots. On the tested unit nothing changes.

### When you update

- Your library, settings, equalizer, orientation, language and Bluetooth headphones stay as they are.
- The settings file gains a filter and balance byte. Going back to 0.9.0 or earlier makes that older firmware ignore the file and start from default settings.
- Delete the update file from the player once it has installed, or it installs again.

## 0.9.0

### New

- **Languages.** Settings → Language: English, Simplified Chinese, Japanese, Korean, German, French, Spanish, Italian, Portuguese, Dutch, Swedish, Danish, Norwegian and Finnish. The choice is saved and applies after you restart the player (the toast says so). Menus, settings, the equalizer, Bluetooth, USB, the updater and the diagnostics all follow it. The English text is no longer part of the firmware's code: every language, English included, is a small pack stored in the image and read when the player starts, which also leaves more free room for code than before.
- The translations were written by Claude and no native speaker has reviewed them; the Chinese starts from chuqiao's translation (pull request 11). Some long texts may wrap or be cut on the small screen. Corrections are welcome as changes to `assets/lang/<code>.txt`.

### Fixed

- **Cyrillic, Greek, Polish, Czech, Turkish, Romanian and Vietnamese letters in track, artist and album names show instead of `?`** (reported by Katsuki, issue 7). Latin Extended-A letters, Greek, Cyrillic and the Vietnamese letters are now in the fonts the player reads on demand.
- A long text that doesn't fit its box is no longer cut in the middle of a character.

### When you update

- Your library, settings, equalizer, orientation and Bluetooth headphones stay as they are. The language starts on English.
- The settings file gains a language byte. Going back to 0.8.1 or earlier makes that older firmware ignore the file and start from default settings.
- The Battery low notice shown before the player's storage starts, and the panic screen, stay in English.

## 0.8.1

### Fixed

- **176.4 kHz plays at the right speed.** It ran 0.28 % slow (about 5 cents flat) because of a clock setting inherited from FiiO's firmware; it now uses the same clock as 44.1 and 88.2 kHz. Found and measured by guiral lacotte, who is building another firmware for the Echo Mini.

### Changed

- **A steadier 200 MHz clock.** The main PLL ran its oscillator at the very bottom of its range; it now runs mid-range and gives the same 200 MHz.
- **Quicker menus.** Home, Settings and choice lists act when you press Play, not when you let go. Holding Play on a song or an album still opens its menu.
- **Less work when nothing moves.** A screen that is not changing is no longer redrawn, and the player sleeps between key presses, which should help the battery a little (not measured yet).
- **Pause and skip respond sooner**, because the resume file is written after the screen is drawn.
- **Albums, Favorites and Cover Flow open and scroll with fewer reads from the card.**
- The splash is shorter, 0.5 s instead of 1.1 s.

### When you update

- Your library, settings, equalizer, orientation and Bluetooth headphones stay as they are.

## 0.8.0

### New

- **Portrait mode.** Settings → Orientation → Portrait or Portrait, flipped turns the screen upright straight away, and the player starts that way next time. Home shows the album art under the menu, Now Playing puts the cover above the track, Cover Flow scrolls albums from top to bottom, the Custom EQ shows its seven bands as rows, and lists show 11 rows. The volume rocker turns with the screen, so the button on top moves up through lists; in Portrait (not flipped) it also turns the volume down.

### When you update

- Your library, settings, equalizer and Bluetooth headphones stay as they are. Orientation starts on Landscape.

## 0.7.1

### Fixed

- **The first start with a FAT32 card no longer looks frozen.** With a FAT32 microSD card full of music, the first start after installing could stay on a black screen for minutes while the player set up its files on the card, so it looked like it wouldn't boot. It now finds the free space on the card in one pass instead of one pass per file, and shows "Setting up the card..." while it works. exFAT cards weren't affected.

## 0.7.0

### New

- **Equalizer.** Settings → Equalizer, or hold ≡ on Now Playing. It has the presets from FiiO's firmware (Retro, Bass, Heavy, Pop, Jazz, Unique) and a 7-band Custom EQ (63 Hz to 16 kHz, ±12 dB): Vol± pick a band, ▶ grabs it and Vol± set its level. You hear each preset as you scroll to it, and the player remembers the last one you used. Boosts lower the overall level a little so loud music doesn't distort. The equalizer works for tracks up to 96 kHz, and through Bluetooth; it is off for 176.4 and 192 kHz tracks and in USB DAC mode. For FLAC and ALAC it runs on the second core, which then runs at full speed, so the screen stays smooth on hi-res tracks; that uses a little more battery while the equalizer is on.
- **ALAC (Apple Lossless) plays.** `.m4a` files in Apple Lossless now play, at 16, 20 or 24 bits, mono or stereo, at the same rates as FLAC (44.1 to 192 kHz), with seeking and gapless playback. Now Playing shows ALAC with the bit depth and rate.
- **AAC plays.** `.m4a` files in AAC (the kind iTunes and most phones make) now play, mono or stereo, with seeking and gapless playback (the encoder's lead-in is trimmed). Now Playing shows AAC with the bitrate. HE-AAC files (often used for podcasts and radio) still say they aren't supported. AAC and Opus run the second core at full speed, so they may use a little more battery than FLAC or MP3.
- **Opus plays.** `.opus` files now show up in the library (with their tags and length) and play, mono or stereo, with seeking that lands on the exact spot and gapless playback. Now Playing shows Opus with the bitrate. Rescan the library (Settings → Rescan library) or run echo-sync again to see Opus files you already have.

### Faster

- **Hi-res playback takes half as much of the main processor.** Audio now reaches the output in batches, with a shortcut for the normal volume path: a 96 kHz 24-bit FLAC went from 61 % to 29 % of the main processor, which leaves more time for the screen and the buttons.

## 0.6.0

### New

- **Albums stay together when some tracks feature another artist.** When files have no album-artist tag, a track by "The Weeknd & Justice" used to split off from the rest of "Hurry Up Tomorrow" by The Weeknd. Tracks without that tag that share a folder and album name are now one album, under the artist most of them share. Rescan the library (Settings → Rescan library) or run echo-sync again to see it.
- **Random album.** Cover Flow starts with a Random album tile (a shuffle mark as its cover), just before the first album. Press Play on it to hear a random album from its first track, in order.

### Fixed

- **Bluetooth connects within seconds.** "Connecting…" could last 20–30 seconds after the headphones had already announced the connection. The player now asks the Bluetooth module for its status every second while connecting, as stock does, so "Connected" shows within about a second of the link coming up, whether the player or the headphones started it.
- **Headphones put in pairing mode are found.** Headphones the player already knew didn't show up when put in pairing mode while it was searching, until Bluetooth was turned off and on. Like stock, a search that follows a connection attempt now restarts the module first (half a second, still shown as Searching…). Remembered headphones a search finds connect straight away; after Pair new device or a disconnect, their row shows "Nearby" instead. Devices found stay listed between searches.
- **Play no longer pauses again on Bluetooth.** A late "paused" report from the headphones could pause playback right after Play was pressed. Reports are now ignored for 3 seconds after Play or Pause on the player, and a pause the headphones cause shows "Paused by <name>".
- **Diagnostics → Bluetooth** keeps the last 12 module messages over two lines, with the commands the player sent and the seconds between them, and keeps them when Bluetooth is turned off and on.

## 0.5.0

### New

- **Bluetooth headphones.** Settings → Bluetooth turns Bluetooth on, pairs headphones (Pair new device) and lists up to six you've used, most recent first. With Bluetooth on, the player connects to your last headphones by itself at start-up and when they come back, and resets and retries a connection that stalls. Press Play on the connected headphones to disconnect them, on others to switch. Music goes to the headphones whenever nothing is in either jack; their pause, play, next, previous and in-ear detection work, and a dropped connection pauses playback. A Bluetooth mark next to the play icon shows Bluetooth on (dim) or connected (bright). With nothing connected for 5 minutes, Bluetooth switches itself off until you open its screen or restart. Tested on the player with OnePlus Buds 3.
- **Charge screen.** Switching off with a cable plugged in, or plugging a charger into a switched-off player, now shows the battery level and "Charging" or "Charged" (the screen goes dark after 5 seconds; any button lights it). Hold Power to turn the player on, or unplug to switch it off.

### Fixed

- **Switching off on a cable.** Holding Power with a charger or computer plugged in left the screen black and the player unresponsive until the reset button: the cable kept it powered. It now shows the charge screen.
- **Battery percent** ([#4](https://github.com/BasilSkyWalk/echopod/issues/4)). The level dropped a few points whenever playback or the screen briefly loaded the battery, and could show 98 % on the charger when the battery held less, which then looked like drain while off. It now averages about a minute of readings, never shows more than 99 % while charging, and settles to the true level within a minute of unplugging.
- **Start-up.** The screen stays dark until EchoPod's first frame, so the panel's noise no longer flashes in the corner.
- **Dark screen during USB.** A message shown with the screen off (such as "Computer found") could stay almost black for the whole USB session; it now lights fully.

### Known limits

- To switch from Bluetooth to wired headphones, pause, plug them in and press Play: while music goes to Bluetooth the player can't read the jack.

## 0.4.0

### New

- **Chinese, Japanese and Korean names.** Song, artist and album names in Korean, Simplified Chinese and Japanese no longer show as `?`: the player now has the 2,350 common Hangul syllables, the 6,763 hanzi of GB 2312, the kanji of JIS X 0208, kana and CJK punctuation, at both text sizes (Noto Sans CJK SC). The characters are stored in the firmware image and read as a screen needs them. Traditional-only Chinese characters, emoji and other scripts still show as `?`.

### Changed

- **Accented letters** (é, ü, ñ…) are now read the same way instead of being built into the firmware's code. They look exactly as before, and the space they free leaves room for future features.

## 0.3.0

### Fixed

- **Going back to FiiO's firmware 4.0.0.** EchoPod refused FiiO's newest 8 GB firmware (`HIFIEC40.IMG`) as "isn't a valid image for this player": it told the 8 GB and 512 MB models apart by a size field that FiiO changed in 4.0.0. It now looks for the update file name each FiiO image is built to look for (`HIFIECnn.IMG` on the 8 GB model, `MINIVnnn.IMG` on the 512 MB one), checked against FiiO's 3.7.0 to 4.0.0 images, and still refuses the 512 MB model's firmware. Tested on the player: 0.3.0 installed FiiO 4.0.0, and FiiO 4.0.0 installed 0.3.0 again. On 0.2.0, install FiiO 3.9.0 first and update to 4.0.0 from there.
- **USB DAC plays on more computers and phones.** Android always picked 96 kHz, and some computers pick 88.2 or 96 kHz too, but this chip can't take packets that large, so those hosts showed the format and played nothing. DAC mode now offers 44.1 and 48 kHz (16 or 24-bit), and no longer depends on the order in which the computer sets the format and the rate. All four formats played on the player from Windows 11, and it played from an Android phone; Linux hasn't been tried yet. If you set your computer to 88.2 or 96 kHz before, pick 48 kHz.
- **Gapless MP3.** MP3s made with LAME or ffmpeg now play without a gap between tracks: the player reads the encoder delay and padding from the file's LAME tag and drops the silence the encoder added at each end.

### Faster

- **Rescans keep the covers.** A rescan no longer decodes every album's picture again: covers whose art is unchanged are kept, and only new albums and changed art are decoded (about half a second each). The first rescan after updating still decodes them all, once. The covers file now has room for 2,673 albums instead of 2,674.
- **echo-sync's covers are kept too.** echo-sync now writes `covers.bin` in the player's layout with the same art stamps, so when the player does rescan (say after you add an album), it keeps the covers the computer made and decodes only what's new. Download echo-sync again to get this.
- JPEG covers decode slightly faster (about 5–8 % on a PC).

## 0.2.0

### New

- **Audiobooks and podcasts.** Put books in an `Audiobooks` folder and shows in a `Podcasts` folder at the top of the card. Home gets an Audiobooks and a Podcasts shelf. Each book and episode remembers where it stopped, books always play in order (even with shuffle on), and holding vol± jumps 30 s forward or 15 s back instead of skipping. Books and episodes stay out of Music: they never show up in Cover Flow, Albums, Artists, Genres, Songs or shuffle.
- **USB DAC mode.** Settings → USB mode → DAC turns the player into a USB sound card (USB Audio Class 1.0, 16 or 24-bit up to 96 kHz). It has its own volume, remembered between sessions (vol± changes it, hold to repeat), and the screen shows the format and volume.
- **echo-sync: build the library on a computer.** One file for Windows, macOS (Apple silicon) or Linux, nothing to install. It reads the music on the player's card (in Storage mode or a card reader) and writes the library, covers and scan fingerprint, so the player starts without scanning. 1,563 tracks take about 2 minutes. See "Build the library on a computer" in `docs/user-guide.md`.

### Faster

- **USB storage reads:** about 3.9 MB/s instead of 1.3 MB/s on Windows (one multi-block card read per request).
- **Library rebuild on the player:** writes of whole sectors go to the card in one command without reading them first, folder listings are read 4 KB at a time, and opening the tracks of one album no longer walks the card from the top for each one. A 1,563-track, 144-album card now rebuilds in about 1 minute 45 seconds, covers included; the faster file lookups alone took its track scan from 61 s to 19 s.
- **echo-sync** skips embedded pictures and padding when it reads tags: 2 minutes instead of 22 for the same card.

### Fixed

- Settings → Brightness: every level now changes the backlight, from dimmest at 1 to full at 10.
- Settings → Output explains what it does: both jacks are driven by the same DACs, so it picks the volume table, and Auto shows the plugged jack.
- Favorites no longer makes the music repeat a beat while the list opens.
- Sound comes back after using USB, without a restart.
- The battery level no longer drops by about 10 % when the charger is plugged in, and doesn't jump when it's unplugged.
- After echo-sync, the player no longer rescans exFAT cards: both sides now compare file times in UTC.

### Good to know when updating

- **The library format changed (version 3).** After updating, the player rebuilds its library once, even if the music didn't change. echo-sync files from before 0.2.0 write the old format: download echo-sync again.
- **Rescan timings.** Each rebuild saves where its time went to `/.echo/rescan_times.bin` on the card. If a rebuild seems slow, send that file with your report.
- Everything else that's missing or unproven is in `docs/known-issues.md`.

## 0.1.0

The first public build: FLAC, MP3 and WAV playback, library and covers built on the player, Cover Flow, browsing, playlists, favorites, resume, USB storage, and updates (and the way back to FiiO's firmware) from a file copy.
