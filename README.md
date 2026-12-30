<p align="center"><img src="docs/banner.png" width="800" alt="Pico and Boyfriend on the character select stage, with the Friday Night Funkin' logo"></p>

# Friday Night Funkin' Remastered for PS1 and 3DS

The current version of Friday Night Funkin' (0.8), rebuilt for the first PlayStation on top of [PSXFunkin](README-PSXFunkin.md). It runs from a PS1 disc image, or as an app on the New 3DS.

**This is a private build for personal use. It isn't published.**

- Weeks 1 to 7 and Weekend 1
- Erect and Nightmare difficulties
- Play as Boyfriend or Pico, each with their own songs
- Character select and Freeplay like the real game, with the DJ and song capsules
- Nene and Otis on the A-Bot, with bars that move to the music
- Pause menu with the game's own pause music, difficulty change and practice mode
- Cutscenes: the game's videos, the scenes on the stage and the week 6 dialogue
- Results screen after a song or week, with the rank animations of Boyfriend and Pico
- Game over screens, with Pico's own animation
- Story Mode for every week

## Screenshots

| Choose Boyfriend | Choose Pico | Freeplay |
|:-:|:-:|:-:|
| <img src="docs/choose-boyfriend.png" width="260" alt="Boyfriend and Girlfriend on the character select screen"> | <img src="docs/choose-pico.png" width="260" alt="Pico and Nene on the character select screen"> | <img src="docs/freeplay.png" width="260" alt="Pico's Freeplay, with Pico as the DJ"> |
| **Week 1** | **Week 3** | **Week 4 Erect** |
| <img src="docs/dad-pico.png" width="260" alt="Pico against Daddy Dearest"> | <img src="docs/philly.png" width="260" alt="Pico against Pico in Philly"> | <img src="docs/limo.png" width="260" alt="Boyfriend against Mom on the limo"> |
| **Week 5** | **Week 6** | **Week 7** |
| <img src="docs/mall.png" width="260" alt="Pico against the parents in the mall"> | <img src="docs/school.png" width="260" alt="Pixel Pico at the school"> | <img src="docs/tank.png" width="260" alt="Pico against Tankman, with Otis on the A-Bot"> |
| **Darnell** | **Blazin'** | **Game over** |
| <img src="docs/darnell.png" width="260" alt="Pico against Darnell on the street"> | <img src="docs/blazin.png" width="260" alt="Pico and Darnell fighting"> | <img src="docs/game-over.png" width="260" alt="Pico's game over screen"> |
| **Pause menu** | **Week 6 dialogue** | **Cutscenes** |
| <img src="docs/pause.png" width="260" alt="The pause menu over Bopeebo"> | <img src="docs/dialogue.png" width="260" alt="Senpai says: Not bad for an ugly worm"> | <img src="docs/cutscene.png" width="260" alt="Darnell with a spray can in the Weekend 1 cutscene"> |

<img src="docs/results.png" width="260" alt="The results screen with a perfect rank">

The pictures come from a PS1 emulator.

## Install it on a 3DS

You need a New 3DS with FBI, and the PC that holds the app on the same Wi-Fi.

<img src="docs/install-qr.png" width="300" alt="QR code that installs v0.4 from the PC">

1. On the PC, open the `FunkinPSX-3DS-v0.4` folder and double-click **Show QR code**. Leave its window open.
2. On the 3DS, open FBI, choose **Remote Install**, then **Scan QR Code**, and scan the code above.

The code points to `http://192.168.1.67:8282/FunkinPSX.cia`, so it only works at home. If the PC's page shows another address, scan the code on that page instead.

The app is 797 MB, too large for the files here, and a 3DS can't sign in to a private repo, so the PC sends it.

## Play the PS1 disc

Extract both `PSXFunkin-Modern-disc` zips into the same folder, double-click **Join disc** once, and open `PSXFunkin.cue` in a PS1 emulator.

## Controls

| | PS1 | 3DS |
|---|---|---|
| Notes | D-pad, or Square, Cross, Triangle, Circle | + Control Pad, or Y, B, X, A |
| Choose | Cross or Start | B or START |
| Back | Circle | A |
| Change character in Freeplay | Triangle or Select | X or SELECT |
| Pause a song, skip a cutscene | Start | START |
| Next line in a dialogue | Cross or Circle | B or A |

## Songs

| | Song | Boyfriend | Boyfriend Erect | Pico | Pico Erect |
|---|---|:-:|:-:|:-:|:-:|
|  | Tutorial | Yes |  |  |  |
| Week 1 | Bopeebo | Yes | Yes | Yes |  |
|  | Fresh | Yes | Yes | Yes |  |
|  | Dadbattle | Yes | Yes | Yes |  |
| Week 2 | Spookeez | Yes | Yes | Yes |  |
|  | South | Yes | Yes | Yes |  |
|  | Monster | Yes |  |  |  |
| Week 3 | Pico | Yes | Yes | Yes |  |
|  | Philly Nice | Yes | Yes | Yes |  |
|  | Blammed | Yes | Yes | Yes |  |
| Week 4 | Satin Panties | Yes | Yes |  |  |
|  | High | Yes | Yes |  |  |
|  | M.I.L.F | Yes |  |  |  |
| Week 5 | Cocoa | Yes | Yes | Yes |  |
|  | Eggnog | Yes | Yes | Yes |  |
|  | Winter Horrorland | Yes |  |  |  |
| Week 6 | Senpai | Yes | Yes | Yes |  |
|  | Roses | Yes | Yes | Yes |  |
|  | Thorns | Yes | Yes |  |  |
| Week 7 | Ugh | Yes | Yes | Yes |  |
|  | Guns | Yes |  | Yes |  |
|  | Stress | Yes |  | Yes |  |
| Weekend 1 | Darnell | Yes |  | Yes | Yes |
|  | Lit Up | Yes |  | Yes |  |
|  | 2hot |  |  | Yes |  |
|  | Blazin' |  |  | Yes |  |

Erect columns have both Erect and Nightmare.

## What's tested

- All 44 new song versions played to the end with this version in a PS1 emulator (PCSX ReARMed), with every note hit.
- Every cutscene and dialogue ran before or after its song in the same emulator, and Story Mode went through week 6 and the end of Weekend 1.
- The 3DS app went from the title screen through the Ugh cutscene into the song in a 3DS emulator (Azahar).
- The cutscene player was checked with the PS1 CPU slowed down to 45%, and the whole Darnell video in Azahar.
- Not tried yet: a real PS1 or 3DS, and 2-player mode.
- Not in yet: rain, cars, mist, lightning, saved scores, subtitles in the videos, and the rare version of the Pico scene where the cigarette explodes.

## Build it yourself

- The disc: [BUILDING-MODERN.md](BUILDING-MODERN.md)
- The 3DS app: [3ds/README.md](3ds/README.md)

## Source

- `src/modern/`: plays the new weeks.
- `src/freeplay/`: Freeplay and character select.
- `src/talk/`: the week 6 dialogue.
- `src/boot/`: the engine, from PSXFunkin, with the new characters and game over.
- `tools/fnfimport/`: turns the game's songs, characters and stages into PS1 files.
- `3ds/`: the 3DS app and the QR code kit for the PC.

## Credits

Friday Night Funkin' is by The Funkin' Crew: ninjamuffin99, PhantomArcade, Kawai Sprite and evilsk8r. PSXFunkin is by CuckyDev, under the [Mozilla Public License 2.0](LICENSE). The 3DS app runs on [PCSX ReARMed](https://github.com/libretro/pcsx_rearmed) and is under the [GPL version 3](3ds/COPYING-GPLv3).

This is an unofficial fan project. The Funkin' Crew, Sony and Nintendo have nothing to do with it.
