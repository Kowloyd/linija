# _LINIJA_ — Digital delay | Pitch and frequency shifter

**fiftyONE³** · VST3 / AU / Standalone · Windows, macOS (Apple Silicon + Intel), Linux

![LINIJA](docs/LINIJA_GUI.png)

Stereo delay sa **pitch shifterom** i **frequency shifterom u feedback petlji** (inspirisan pedalom Red Panda Raster),
sa LO/HI CUT filterima, MONO/STEREO radom, sinhronizacijom sa tempom DAW-a, MIDI learn-om i preset sistemom.

## Kontrole

**DELAY**
| Kontrola | Funkcija |
|---|---|
| TIME | 10 ms – 3.2 s (REV do 1.6 s); promjena klizi kao traka |
| FEEDBACK | 0–115 %; ~100 % = beskonačna ponavljanja, iznad = samooscilacija (meka granica, bez klipovanja) |
| MIX | 50 % = pun dry + pun wet |
| TONE | tamna analogna ponavljanja → digitalna jasnoća |
| LO CUT | 20 Hz (OFF) – 1 kHz, 12 dB/okt, samo na delay signalu |
| HI CUT | 1 kHz – 20 kHz (OFF), 12 dB/okt, bez rezonance, samo na delay signalu |
| DIRECTION | FWD / REV |
| SYNC | ON = TIME prati tempo DAW-a |
| DIVISION | 1/32 … 1/1, triole (T) i punktirane (D) |
| ROUTING | STEREO / PING (ping-pong) / SERIES |

**PITCH / FREQUENCY SHIFT**
| Kontrola | Funkcija |
|---|---|
| PITCH | ±12 polutonova |
| DETUNE | ±50 centi |
| SHIFT | frequency shifter, centar = OFF; lijevo dolje / desno gore, 0.1–1000 Hz |
| WIDTH | pomak desnog kanala ±50 ms |
| SHIFT MODE | ONCE (svako ponavljanje pomjereno jednom) / CONT (kumulativne spirale) |
| PITCH L/R | SAME / OPPOSITE / HALF (važi i za SHIFT) |
| MIDI PITCH | ON = MIDI note sviraju PITCH (nota 60 = 0) |

**MODULATION** — RATE, DEPTH, PHASE (L/R), MOD WAVE (SINE, TRI, SAW UP/DN, SQUARE, RANDOM, SMOOTH, ENV, INV ENV),
MOD TARGET (TIME / PITCH / LEVEL)

**OUTPUT** — LEVEL (−24…+6 dB), MONO/STEREO · **TAP** (LED trepće u ritmu delaya) · **BYPASS** (sa "trails")

## Preseti
- 20 fabričkih (zaštićeni od prepisivanja) + neograničeno korisničkih.
- Display: klik = lista (FACTORY / USER), točkić miša ili ◀ ▶ = listanje, `*` = izmijenjen preset.
- **SAVE** snima korisnički preset (kod fabričkog otvara *Save As*). **MENU**: Save, Save As, Rename, Delete, Load preset file, Open preset folder.
- Fajlovi: `Documents/fiftyONE3/LINIJA Presets/*.linija` (XML, mogu se dijeliti).

## MIDI
- **MIDI LEARN**: uključi dugme → klikni kontrolu → pomjeri MIDI kontroler. Dodjela se ispisuje (npr. `CC 20`).
  Desni klik na kontrolu: learn / zamijeni / ukloni dodjelu. Desni klik na MIDI LEARN: obriši sve.
- Svi parametri, TAP i PRESET (CC bira fabrički preset) mogu dobiti CC. Mapiranje se snima sa projektom.
- **MIDI IN**: CC, Program Change (bira preset), Note On (uz MIDI PITCH).
- **MIDI OUT**: MIDI THRU (prosljeđivanje ulaza) i CC OUT (pomjeren parametar → CC nazad na kontroler, promjena preseta → Program Change).
- Ableton: MIDI track → *MIDI To* → _LINIJA_. Reaper: MIDI send na track sa pluginom. Logic: AU MIDI-controlled effect.

## Zoom
ZOOM 50 / 75 / 100 / 125 / 150 % ili povlačenje donjeg desnog ugla (proporcije zaključane). Zoom se pamti sa projektom.

## Preuzimanje gotovog plugina
GitHub → **Actions** → zadnji *Build _LINIJA_* → **Artifacts**: `LINIJA-Windows`, `LINIJA-macOS-AppleSilicon` / `LINIJA-macOS-Intel`
(isti univerzalni binary), `LINIJA-Linux`.

| | Instalacija |
|---|---|
| Windows | `_LINIJA_.vst3` → `C:\Program Files\Common Files\VST3` |
| macOS | `_LINIJA_.vst3` → `~/Library/Audio/Plug-Ins/VST3`, `_LINIJA_.component` → `~/Library/Audio/Plug-Ins/Components`, zatim jednom: `xattr -cr ~/Library/Audio/Plug-Ins/VST3/_LINIJA_.vst3 ~/Library/Audio/Plug-Ins/Components/_LINIJA_.component` |
| Linux | `_LINIJA_.vst3` → `~/.vst3` |

## Build
CMake ≥ 3.22 i Visual Studio 2022 / Xcode / GCC-Clang. JUCE 8.0.4 se preuzima automatski.
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release            # dodaj -DLINIJA_BUILD_TESTS=ON za testove
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure  # ako su testovi uključeni
```
Linux paketi: `sudo apt install libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxext-dev libxcomposite-dev libfreetype6-dev libfontconfig1-dev`

Tehnički detalji, rezultati testova i otvorena pitanja: [docs/TECHNICAL_REPORT.md](docs/TECHNICAL_REPORT.md).

Font: Montserrat (SIL Open Font License, `Resources/OFL.txt`). _LINIJA_ je nezavisna emulacija i nije povezana sa Red Panda LLC.
