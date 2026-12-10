# _LINIJA_  by fiftyONE3

Delay plugin (VST3 / AU / Standalone) inspirisan pedalom Red Panda Raster:
stereo delay sa **pitch shifterom** i **frequency/phase shifterom u feedback petlji**.

## Kontrole

| Knob | Funkcija |
|---|---|
| TIME | 10 ms – 3.2 s (reverse do 1.6 s). Promjena vremena klizi kao traka |
| FEEDBACK | 0–115 %. Oko 100 % (≈ 3 sata) ponavljanja su beskonačna, iznad toga ide u haos i samooscilaciju (meka saturacija drži nivo pod kontrolom) |
| TONE | od tamnih „analognih“ ponavljanja do digitalne jasnoće, na vrhu malo naglašen attack |
| MIX | 50 % = puni dry + puni wet |
| PITCH | ±12 polutonova, u koracima |
| DETUNE | ±50 centi – mikro pomaci, chorus ponavljanja |
| SHIFT | frequency shifter, centar = OFF. Malo = barber-pole flanger, puno = ring mod / razbijena ponavljanja (0.1–1000 Hz, lijevo = dolje, desno = gore) |
| WIDTH | pomak desnog kanala ±50 ms (Haas efekat) |
| RATE / DEPTH / PHASE | modulacija: brzina, dubina, fazni pomak L/R (0–180°) |
| LEVEL | izlazni nivo −24 … +6 dB |

| Prekidač | Opcije |
|---|---|
| DIRECTION | FWD / REV (reverse delay) |
| SHIFT MODE | ONCE (svako ponavljanje pomjereno jednom) / CONT (kontinuirano, spirale) |
| ROUTING | STEREO / PING (ping-pong) / SERIES (lijevi delay ulazi u desni) |
| PITCH L/R | SAME / OPPOSITE (desni suprotno) / HALF (desni pola) – važi i za SHIFT |
| MIDI PITCH | ON = MIDI note sviraju PITCH (nota 60 = 0, ±12 polutonova) – arpeggio sa klavijature |
| MOD WAVE | SINE, TRI, SAW UP, SAW DN, SQUARE, RANDOM, SMOOTH (random), ENV, INV ENV |
| MOD TARGET | TIME (wow/flutter, chorus) / PITCH (RANDOM = skokovi po polutonovima) / LEVEL (tremolo) |
| SYNC | ON = TIME prati tempo DAW-a po DIVISION, LFO se zaključava na takt |
| DIVISION | 1/32 … 1/1, triole (T) i punktirane (D) |

**TAP** – tap tempo (isključuje SYNC). **BYPASS** – bypass sa „trails“ (ponavljanja izumiru prirodno). LED svijetli kad je efekat uključen.

## MIDI
- **MIDI Learn:** desni klik na bilo koji knob, prekidač, TAP ili BYPASS → *MIDI Learn* → pomjeri kontroler. Dodijeljeni CC se ispisuje pored kontrole. *Clear* briše dodjelu. Mapiranje se snima sa projektom.
- **Program Change 0–9** bira fabričke presete (10 komada, vidljivi i u DAW listi preseta).
- **Note On** (uz MIDI PITCH = ON) postavlja pitch.
- CC dodijeljen TAP-u radi tap tempo (vrijednost ≥ 64).
- U DAW-u pošalji MIDI na plugin (u Abletonu: MIDI track → *MIDI To* → _LINIJA_; u Reaperu: MIDI send na track sa pluginom).

## Preuzimanje gotovog plugina

Na svaki push GitHub sam napravi plugin za sve tri platforme:
**Actions → zadnji "Build _LINIJA_" → Artifacts** (dole na stranici):

| Fajl | Sadrži |
|---|---|
| `LINIJA-Windows` | VST3 + Standalone (.exe) |
| `LINIJA-macOS-AppleSilicon` | VST3 + AU + Standalone (.app), za M1/M2/M3/M4 |
| `LINIJA-Linux` | VST3 + Standalone |

## Instalacija

**Windows:** kopiraj `_LINIJA_.vst3` u `C:\Program Files\Common Files\VST3`

**macOS:** kopiraj `_LINIJA_.vst3` u `~/Library/Audio/Plug-Ins/VST3`, a `_LINIJA_.component` u
`~/Library/Audio/Plug-Ins/Components`. Plugin nije potpisan Apple sertifikatom, pa jednom u Terminalu pokreni:
```bash
xattr -cr ~/Library/Audio/Plug-Ins/VST3/_LINIJA_.vst3 ~/Library/Audio/Plug-Ins/Components/_LINIJA_.component
```
(Logic Pro: ako se ne pojavi, restartuj Logic ili pokreni `killall -9 AudioComponentRegistrar`.)

**Linux:** kopiraj `_LINIJA_.vst3` u `~/.vst3` (radi u Reaperu, Bitwigu, Ardouru, Carli).

## Build na svom računaru

Treba: CMake 3.22+ i Visual Studio 2022 (Windows), Xcode (macOS) ili GCC/Clang (Linux). JUCE se preuzima automatski.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
Rezultat je u `build/LINIJA_artefacts/Release/`.
Na Linuxu prvo instaliraj: `sudo apt install libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxext-dev libfreetype6-dev libfontconfig1-dev`

## Tehnički
- Hermite interpolacija čitanja, glatki parametri (bez klikova/zipper šuma), DC blok i meka saturacija u petlji.
- Pitch shifter i shifter se ne računaju kad su isključeni → ispod 0.5 % jednog CPU jezgra, ~2–8 MB RAM-a (zavisno od sample rate-a).
- GUI se može skalirati (vuci donji desni ugao).
- Font: Montserrat ExtraBold (SIL Open Font License, `Resources/OFL.txt`).

*_LINIJA_ je nezavisna emulacija; nije povezana sa Red Panda LLC.*
