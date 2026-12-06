# EchoPod roadmap

Status: `device` (works on the player) · `sim` (works in the simulator only) · `in progress` · `todo`

## Where it stands

Version 0.16.0 adds Ogg Vorbis, equalizer preset files on the player and shuffle and repeat marks in the status bar, keeps albums gapless when the screen goes off or on, and fixes a FLAC seek that could freeze the player; 0.15.0 adds a lyrics page that themes can draw, ReplayGain, Vietnamese, volume buttons that can turn the volume or the lists alone, a screen that can go dark in USB DAC mode, skipping that stays paused, and plays FLAC files with an ID3 tag in front; 0.14.0 supports the 512 MB Echo Mini (its internal storage, updates from `MINIVnnn.IMG` and the power button after switching off); 0.13.2 takes themes and the editor out of experimental, plays HE-AAC `.m4b` audiobooks that name their high band outright, keeps Cover Flow titles readable on themes with dark text and fixes five faults found by reading the code (the library after a computer connection that copied nothing, a repeat or shuffle change in a track's last moment, the position in very long files, a damaged long file name, a skip at the wrong instant); 0.13.1 stops Bluetooth headphones crackling between tracks of different sample rates and does less work while the screen is off; 0.13.0 adds theme files, a theme editor in the browser with a gallery of themes, Home and Now Playing screens a theme draws itself and Shuffle all in folders, and fixes going back to FiiO's firmware on players with a small firmware area; 0.12.0 adds seven colour themes, four retro Now Playing faces, `.m4b` audiobooks with chapters, QOA playback, folder order by file name and a complete Polish translation, all from community pull requests; 0.11.1 plays 192 kHz FLAC cleanly again, keeps the landscape clock in place and makes menus, Cover Flow and FAT32 reads smoother; 0.11.0 adds listen history for Last.fm, a clock, music on internal storage, grouped settings, lyrics and a light theme, with battery, Bluetooth, USB and SD card fixes; 0.10.0 adds Play all / Shuffle all, button and colour settings, Russian and Ukrainian, and fixes for the way back to FiiO; 0.9.1 adds Filter and Balance settings, quieter low volume steps and a Bluetooth volume curve; 0.9.0 adds 14 languages (Settings → Language) and draws Cyrillic, Greek and extended Latin letters in track names; 0.8.1 fixes 176.4 kHz playing 0.28 % slow and makes menus quicker; 0.8.0 added portrait mode (Settings → Orientation); 0.7.1 fixed a first start that stayed black with FAT32 cards; 0.7.0 added an equalizer (FiiO's presets and a 7-band Custom EQ) and ALAC, AAC and Opus playback; 0.6.0 made Bluetooth connect within seconds and added Random album and album grouping across featured artists; 0.5.0 added Bluetooth headphones, a charge screen and a steadier battery percent; 0.4.0 showed Chinese, Japanese and Korean names; 0.3.0 made USB DAC mode play on more computers and phones, accepted FiiO's 4.0.0 firmware for the way back, added gapless MP3 and kept covers across rescans; 0.2.0 added audiobooks and podcasts, USB DAC mode and echo-sync (`docs/release-notes.md`). Everything marked `device` below works on the one Echo Mini 8 GB it has been tested on. `docs/known-issues.md` lists what's missing or unproven.

## Features

| Feature | Status | Notes |
|---|---|---|
| FLAC, MP3 and WAV playback | device | Our own FLAC decoder on the second core with the hardware LPC accelerator; libmad for MP3; 24-bit output at 44.1–192 kHz; 8–32 kHz files are raised 2–6× to one of those |
| Gapless playback and fades | device | DAC fades around play, pause, seek, skip and rate changes; MP3s trimmed by their LAME tag's encoder delay and padding (tested on a computer, not yet heard on the player) |
| Resume after power-off | device | The exact queue and position come back |
| Library built on the player | device | At first start, after music changes over USB, and from Settings → Rescan library; tested up to 6,558 tracks on the player and 20,000 on a computer; 1,563 tracks and 144 albums in about 1 min 45 s |
| Album covers built on the player | device | Embedded art or `cover`/`folder`/`front`/`albumart` JPEG or PNG; room for 2,673 albums; a rescan decodes only new or changed art (simulator and tests; not yet timed on the player) |
| Browse: Artists, Album Artists, Albums, Genres, Folders, All Songs, Playlists, Favorites | device | Fast scroll with letter jumps in A–Z lists |
| Cover Flow | device | Every music album, by album artist; a Random album tile first |
| Now Playing | device | Cover, progress, seek, modes, volume |
| Queue, shuffle, repeat, Up Next | device | Shuffle Songs or Albums over lists of any size; Play Next and Add to Up Next |
| M3U and M3U8 playlists | device | Including MusicBee's Windows paths |
| Album favorites | device | Hold Play on an album |
| Audiobooks and podcasts | device | `Audiobooks` and `Podcasts` folders on Home, kept out of Music; a bookmark per book and episode, in-order play, hold vol± jumps 30 s / 15 s (shelves checked on the player, bookmarks and jumps in the simulator) |
| Library and covers built on a computer | device | echo-sync, one file for Windows, macOS and Linux, writes `library.db`, `covers.bin` and the scan fingerprint so the player doesn't rescan; 1,563 tracks in 2 min on Windows (macOS and Linux untested on a card) |
| Screen-off controls | device | Pause, volume and track skip with the screen off |
| Portrait mode | device | Settings → Orientation: Portrait or Portrait, flipped, with portrait layouts for Home, Now Playing, Cover Flow, the Custom EQ and lists; the volume rocker turns with the screen |
| Languages | installed once; not checked screen by screen | Settings → Language, 16 languages in packs loaded at start; no native speaker has reviewed the translations yet (the Chinese starts from a contributor's text); Cyrillic, Greek and extended Latin letters in track names draw |
| Settings | device | Shuffle, repeat, equalizer, sleep timer, screen timeout, auto off, brightness, orientation, gain, output, start screen, USB mode |
| Battery and power | device | Battery level, charging, charge screen, low-battery shutdown, auto off |
| Bluetooth headphones | device | Pair, remember up to six, auto-reconnect, switch and disconnect; headphone controls; tested with OnePlus Buds 3 |
| USB mass storage | device | Internal storage and the SD card, read/write, at high speed; SD card reads at about 3.9 MB/s |
| USB DAC mode | device | Settings → USB mode → DAC: a USB Audio Class 1.0 sound card, 16 or 24-bit at 44.1 or 48 kHz, with its own remembered volume; played on the player from Windows 11 (all four formats) and an Android phone |
| Updates and the way back to FiiO | device | EchoPod installs its own updates and FiiO's 8 GB firmware from a file copy |
| Themes | device | Settings → Display → Theme: Dark, Light, Fjord, Dusk, Neon, Phosphor, Paper, Olive and High contrast, and four that redraw Now Playing in landscape and portrait: Cassette, VU meters, Turntable (a picture disc of the cover) and LCD deck |
| Theme files | device | Up to 8 `.echotheme` files in `/Themes` on the card: colours, shapes, spacing, accents, icons, wallpapers and fonts, and Home and Now Playing drawn by the theme. Made in the theme editor at https://basilskywalk.github.io/echopod/. Experimental: tried on one player |
| `.m4b` audiobooks with chapters | device | "Chapter N of M" on Now Playing, a chapter list on ≡, the chapter kept in a one-file book's bookmark; no chapter titles yet |
| QOA playback | device | Mono and stereo, exact seeking, gapless; names from the path, since QOA has no tags |
| Configurable start screen | sim | Works in the simulator; not yet checked on the player |

## Next

| Item | Status |
|---|---|
| An assigned USB product ID from pid.codes, replacing the shared test ID | todo |
| Refuse to start on an almost empty battery | todo |
| Check the 4.4 mm balanced output on hardware | done (tester report) |
| Check the post-0.1.0 fixes and audiobook bookmarks on hardware | in progress |
| Faster cover decoding on the player (about 0.5 s per album) | todo |
| Browse while covers are built | todo |
| echo-sync on a Mac and on Linux with a real card | todo |
| Firmware images in GitHub releases | todo |
| Playback speed for audiobooks and podcasts | todo |
| Installing from a Mac through FiiO's updater | todo |
| Testing on more players | todo |

## Later

| Item | Status |
|---|---|
| Equalizer: stock presets and 7-band Custom | done |
| Parametric EQ: AutoEQ / Equalizer APO files in `/EQ` | done (ten filters at 96 kHz play cleanly with the channels split between the cores) |
| ReplayGain | todo |
| Lyrics (`.lrc`) | done |
| ALAC playback | done |
| AAC playback | done |
| HE-AAC playback | in progress (plays the AAC-LC core without the SBR high band; HE-AAC v2 plays in mono) |
| Opus playback | done |
| Ogg Vorbis playback | done |
| APE playback | todo |
