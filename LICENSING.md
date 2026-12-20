# Licensing

SOMNOLENT and its Dinghy foundation are free software under the GNU General Public License, version 3 only (`GPL-3.0-only`, full text in
`LICENSE`). You may use, study, change and share it. If you give someone a firmware built from it, give them its
complete source under the same licence too.

## SOMNOLENT

- The app (`firmware/src/dinghy.c`): the pattern generators, FILL, MUTATE, the dub desk, the pages and the pictures on
  them; the sound (`firmware/src/somnolent.h`): the three voices (band-limited saw and pulse, the SUB, the ladder
  filter, the envelope, the LFO, glide and accent), the seven drums, the sequencer, the tape echo, the siren, the dive;
  `tools/gen_boot_logo.py`, `tools/make_card.py`, `tests/sound_check.py`, the docs and the screens: jaak-stjaaques,
  written with Claude (Anthropic).
- From the same author's **PALME** and **SCANLINE** (and before them **ORRERY**, **ROSIN**, **SKIRL**, **LARSEN**,
  **SINEFX**, **SWELL**, **LOOPHEADS**, **BUOY**): the classic look (`firmware/src/look.h`, `tools/gen_look_font.py`),
  the 48 scales (`scale.h`), the tables (`tools/gen_tables.py`), the limiter; from **REMANENCE** (as in TELLURION and
  VERBATIM) the reverb; and the main loop's
  way of drawing only what changed.
- The instruments it follows belong to history: the Roland MC-202 MicroComposer (1983) and TR-606 Drumatix (1981).
  SOMNOLENT is not made or endorsed by Roland, and uses none of their circuits, code, recordings or samples: the voices
  and the drums are modelled here from simple oscillators, noise and filters. Its patterns come from its own
  generators; the idea of a pattern generator for acid lines that you shape rather than program owes something to
  Skinnerbox's *Sting* (a Max for Live device), none of whose code is used.
- The boot screen is [a crescent moon of echoes](assets/somnolent-boot.png) (`assets/logo.png`), drawn by
  `tools/gen_boot_logo.py`; it replaces Dinghy's logo.

## Who made what (Dinghy)

| | |
| --- | --- |
| The platform: `firmware/hal/`, `firmware/loader/`, `crt0.S`, `app.ld`, `firmware/src/` (`usb.c`, `ota.c`, `recovery.c`, `lcd.c`, `gfx.c`, `libc.c`, `bootguard.h`, `uac_fir.h`), `tools/` | Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments ([Felucca](https://github.com/hugelton/Felucca)), with the changes of [SLOOP](https://github.com/isod89/sloop-fm1) (isod89) |
| The SMK-37 board layer: `firmware/hal/smk_input.h`, `fm1_flash_map.h`, the SMK-37 parts of `fm1_cc.h`, `fm1_flash.h`, `fm1_lcd_hw.h`, `lcd.c`, `ota.c`, `bootguard.h`, `firmware/loader/`, `tools/fm1pkg_make.py`, `tools/fm1_install.py`, `tools/build.py`; `firmware/src/smk_wheel.h`; `tests/ota_test.c`, `ldr_test.c`, `install_test.py`, `smk_wheel_test.c`, `smk_pkg_test.py` | Copyright (C) 2026 M. Geisler (genkigenki/makkuro), from [genkigenki/sloop-fm1](https://github.com/genkigenki/sloop-fm1) branch `smk37` (the reference port of the [fm1-to-smk37](https://github.com/genkigenki/fm1-to-smk37) kit) |
| The TRS MIDI IN `firmware/src/midi_uart.c` | Felucca's, as sloopDX carries it, with the ring read by content from Felucca [Salt] 0.9-salt14 by ChanceTheMaker (found by keremimo) |
| The update loader's screen: `firmware/loader/ldr_screen.c`, `tests/ldr_screen_test.c` | Copyright (C) 2026 zvenson (from OberVave, the Firmware Hub's look); the idea, a loader that draws, its 5 x 7 letters and the order of things from [Skiff](https://github.com/illuminus5/skiff) by illuminus5, GPL-3.0 |
| From OberVave: the storage (blobs, slots), `LCD_IDLE`, the SMK-37 wiring of `platform.c`, `store.h`, the pad event queue in `smk_input.h`, `tests/smk_flash_test.c`, `tests/run_tests.sh`, the CI workflow | Copyright (C) 2026 zvenson |
| From OberVave (0.6): `firmware/src/kit_clock.h` (the MIDI clock lock), `kit_midi.h`, `kit_backup.h`, `kit_link.h`, `kit_mirror.h` and the mirror hooks in `lcd.c`, `MIDI_RT_HOOK` in `usb.c` and `midi_uart.c`; `tests/clock_sync_test.py`, `tests/backup_test.c` | Copyright (C) 2026 zvenson; the backup asked for by dmochen (zvenson/obervave#15) |
| The wiring `platform.c`, the host mode `tests/`, Dinghy's own docs (`docs/API.md`, `RULES.md`, `SMK37.md`, `MAKE-IT-YOURS.md`); Dinghy's sine app, which SWELL's, SINEFX's, LARSEN's, SKIRL's, ROSIN's, ORRERY's, SCANLINE's, PALME's and then SOMNOLENT's `dinghy.c` replaced | zvenson |

## Third-party material

| What | Licence | Where |
| --- | --- | --- |
| The screen mirror: `firmware/src/screen_mirror/` (`screen_mirror.c`, `.h`), Copyright (c) 2026 Patrick F. Kellogg, for his [FM-1 Mirror](https://github.com/pfkellogg/fm1-mirror) app | MIT | `firmware/src/screen_mirror/LICENSE` |
| Inter (SemiBold, Medium, Display Light) by Rasmus Andersson, rendered into `firmware/gen/look_font.h` and the boot logo | SIL OFL 1.1 | `assets/fonts/Inter-OFL.txt` |
| Terminus font 8x16 (ter-u16n), rendered into `firmware/gen/felucca_font.h` | SIL OFL 1.1 | `assets/fonts/Terminus-LICENSE.txt` |
| JieLi AC79 SDK: `uboot.boot`, `cfg_tool.bin`, `eq_cfg_hw.bin` are read from your SDK checkout at build time and placed in the package; no SDK files are in this tree | Apache-2.0 | <https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK> |

## Trademarks

"Felucca" and "Hügelton Instruments" are names of Hügelton Instruments; "M-VAVE", "FM-1", "SMK-37" and "MKE-P37"
belong to their owners; "Roland", "MC-202" and "TR-606" belong to Roland Corporation. SOMNOLENT and Dinghy are not made
or endorsed by them.
