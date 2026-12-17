# _LINIJA_ — tehnički izvještaj o finalizaciji

Verzija 1.0.0 · JUCE 8.0.4 · C++17 · jedna zajednička baza koda za Windows, macOS i Linux.

## 1. Sažetak
Projekat je pregledan u cjelini (DSP, parametri, preseti, MIDI, GUI, build). Zatim su dodate tražene funkcije:
- MONO/STEREO
- MIDI LEARN dugme
- LO CUT / HI CUT
- prošireni preset sistem
- novi GUI od brušenog aluminijuma, 1100×760

DSP je **mjeren**, a ne pretpostavljen. Audit je otkrio i ispravio 3 stvarna audio problema i 5 grešaka u kodu/GUI-ju (poglavlje 4).
Svi automatski testovi prolaze: DSP audit 56/56 i integracioni testovi 109/109. Valgrind ne prijavljuje nijednu memorijsku grešku ni curenje.
Ono što se ovdje nije moglo testirati (stvarni DAW-ovi, Windows/macOS hardver) jasno je označeno kao **NOT TESTED** (poglavlje 7).

## 2. Izmijenjeni i dodati fajlovi
| Fajl | Status | Sadržaj |
|---|---|---|
| `Source/LinijaDSP.h` | izmijenjen | LO/HI CUT (Butterworth), MONO/STEREO, ispravka Hilbert para, kompenzacija latencije pitch shiftera, meka granica wet signala |
| `Source/PluginProcessor.h/.cpp` | izmijenjen | parametri `locut`, `hicut`, `stereomode`; Save / Save As / Rename / Delete / Import; oznaka izmjene preseta; real-time ispravke; thread safety |
| `Source/PluginEditor.h/.cpp` | prepisan | novi GUI: aluminijum, 3D knobovi, metalni toggle prekidači, selektori, preset display, MIDI LEARN, zoom |
| `CMakeLists.txt` | izmijenjen | univerzalni macOS binary (arm64 + x86_64), metadata, novi fontovi, opcioni testovi (`LINIJA_BUILD_TESTS`) |
| `.github/workflows/build.yml` | izmijenjen | Windows, macOS arm64, macOS Intel, Linux; ctest, auval (Logic), pluginval (VST3) |
| `tests/dsp_audit.cpp` | **novi** | mjerenje DSP-a (bez JUCE-a) |
| `tests/integration.cpp` | **novi** | test pravog processora i editora |
| `Resources/Montserrat-Regular.ttf`, `Montserrat-SemiBold.ttf` | **novi** | podnaslov i tekst na displayu (fontovi svedeni na latinicu sa č ć š ž đ, 44 KB svaki) |
| `Resources/Montserrat-ExtraBold.ttf`, `Logo.png` | izmijenjen | manji fajlovi (375 KB → 44 KB; 263 KB → 112 KB) |
| `docs/TECHNICAL_REPORT.md`, `docs/LINIJA_GUI.png` | **novi** | ovaj izvještaj, snimak GUI-ja |
| `README.md` | izmijenjen | uputstvo |
| `LINIJA_preview.png` | **obrisan** | stari izgled pedale |

## 3. Arhitektura
- **DSP** (`LinijaDSP.h`) je čist C++ bez zavisnosti od platforme. Svu memoriju alocira u `prepare()`, a audio callback ne alocira ništa.
  Lanac po kanalu:
  `ring buffer (Hermite) → pitch shifter → frequency shifter → TONE → LO CUT → HI CUT → [feedback petlja: DC blok + meka saturacija] → wet`.
  Dry signal ne prolazi kroz filtere.
- **Parametri:** 27 parametara u `AudioProcessorValueTreeState` (svi se mogu automatizovati). BYPASS, MIDI THRU i CC OUT su globalna podešavanja i preseti ih ne mijenjaju.
- **Audio thread** čita parametre samo preko atomic vrijednosti i keširanih pointera. MIDI CC vrijednosti idu na message thread preko lock-free polja i tajmera od 50 Hz, pa ih host vidi kao promjene parametara.
- **Preseti:** XML `.linija` fajlovi u `Documents/fiftyONE3/LINIJA Presets`. Sesija pamti preset po imenu, ne po indeksu, pa preživi dodavanje i brisanje preseta.
- **GUI:** sav raspored je u logičkim koordinatama 1100×760, a zoom je `AffineTransform`. Sve osim teksture aluminijuma je vektorsko, pa je oštro na svakom zoomu.
  Tekstura se generiše za stvarnu rezoluciju ekrana (najviše 2×) i ima oko 2.5 MB pri 100%.

## 4. Pronađene i ispravljene greške (sa dokazom)
| # | Problem | Uzrok | Prije → poslije |
|---|---|---|---|
| 1 | Frequency shifter: neželjena "lik" frekvencija | kašnjenje od 1 uzorka bilo je na pogrešnoj grani Hilbert para (90° samo ispod ~1 kHz) | potiskivanje 17.9 dB → **49.0 dB**; faza 90° ±0.7° od 100 Hz do 15 kHz |
| 2 | Kod feedbacka 115 % wet signal je prelazio 0 dBFS | grain i Hilbert vrhovi poslije zasićenja u petlji | vrh 1.75 (+4.9 dBFS) → **1.19** (meka granica 1.2) |
| 3 | PITCH u CONT modu: ponavljanja kasne | pitch shifter dodaje ~W/2 latencije u petlju | razmak (cilj 400 ms): +7 st 424.9 → **400.0 ms**; −12 st 416.6 → **406.1 ms** |
| 4 | Alokacija memorije u audio threadu | `MidiBuffer` pravljen u svakom bloku; pretraga parametara po `String` imenu | **0 alokacija** u 2000 blokova (mjereno brojanjem `operator new`) |
| 5 | Editor se otvarao na 50 % | `setResizeLimits()` poziva `resized()`, a on je upisivao minimalni zoom prije čitanja sačuvanog | test "default editor size 1100×760" PASS |
| 6 | Logo se crtao sa 13–25 % jačine | `drawImage` koristi alfa vrijednost zadnje postavljene boje | `g.setOpacity(1)` prije crtanja |
| 7 | CC OUT je kontroleru vraćao staru vrijednost (skakanje motor fadera) | povratno slanje prije nego što je parametar primio novu vrijednost | nema echo-a; promjena iz GUI-ja i dalje šalje CC |
| 8 | MONO: L i R se razlikuju za 7e-6 | prelaz nije bio dovršen do kraja | \|L−R\| = **7e-9** |
| 9 | SYNC, MIDI PITCH, MIDI THRU i CC OUT se nisu tačno vraćali iz stanja (otkrio pluginval na CI) | `AudioParameterBool` prijavljuje hostu "sirovu" vrijednost (npr. 0.42), a snima samo 0/1 | prekidači uvijek prijavljuju 0 ili 1; dodat test koji radi isto što i pluginval |

### Tekst koji se pojavljuje iznad knobova
Problem nije reprodukovan u testovima ni u ovoj verziji ni u prethodnoj. Ipak, uklonjeni su svi mogući izvori:
- Knob nema text box, popup "bubble" ni tooltip (eksplicitno isključeni). U pluginu nema `TooltipWindow`.
- Ime i vrijednost se crtaju **unutar** komponente knoba, a cijela komponenta se ponovo iscrtava pri svakoj promjeni.
- Glavni pogled je neproziran (`setOpaque`), pa djelimično iscrtavanje ne ostavlja "duhove" starog teksta.
  Stara verzija je počinjala na zoomu 85 %, a necijeli faktori zooma su tipičan izvor takvih ostataka.
- Nema nijednog sloja preko kontrola osim MIDI-learn okvira, koji je vidljiv samo u learn modu.

Dokaz (integracioni test 9):
- Pri stvarnom povlačenju mišem nastaje **0** novih komponenti i prozora.
- Upoređivanje piksela tokom povlačenja: 348 piksela promijenjeno **unutar** knoba, **0** van njega.

## 5. Nove funkcije
- **MONO / STEREO:**
  - MONO sabira ulaz u (L+R)/2.
  - Stereo-specifične kontrole (WIDTH, PITCH L/R, PHASE, PING) se poravnaju, pa je izlaz L = R bez faznog češljanja.
  - Prelaz traje 20 ms bez klika.
  - Snima se u preset.
  - Podržani rasporedi kanala: mono→mono, mono→stereo, stereo→stereo.
- **MIDI LEARN:**
  1. Dugme uključuje learn mod: LED trepće, a kontrole koje se mogu dodijeliti dobiju bakarni okvir.
  2. Klik izabere kontrolu bez pomjeranja.
  3. Sljedeći CC se dodijeli toj kontroli i display potvrdi (npr. "LO CUT = CC 74").
  
  Dodjela se može zamijeniti ili ukloniti, postoji i "obriši sve". Mapiranje se snima u sesiju DAW-a. Dodjeljivi su svi parametri, plus TAP i PRESET.
- **SYNC:** 14 podjela, uključujući sve tražene (1/1, 1/2, 1/4, 1/8, 1/8D, 1/8T, 1/16, 1/16D, 1/16T).
  Promjena tempa klizi 0.12 s, kao kod trake (bez klikova). Kad transport stoji, delay i dalje radi sa zadnjim tempom.
- **LO CUT / HI CUT:** Butterworth drugog reda, Q = 0.707 (bez rezonance).
  Koeficijenti se osvježavaju svakih 16 uzoraka iz logaritamski izglađene vrijednosti, pa nema zipper šuma.
  Filteri djeluju samo na delay signal.
- **Preseti:**
  - 20 fabričkih preseta, zaštićenih od prepisivanja.
  - Funkcije: Save, Save As (sa potvrdom pri prepisivanju), Rename (ne prepisuje postojeći), Delete (sa potvrdom), Load preset file, Open preset folder.
  - Na displayu: oznaka FACTORY/USER, znak `*` za izmijenjen preset, listanje točkićem i strelicama.

## 6. Testovi i rezultati (Linux x86-64, GCC 13, ovo okruženje)
**DSP audit (`tests/dsp_audit.cpp`) — 56/56 PASS**
| Oblast | Rezultat |
|---|---|
| Tačnost delay vremena, 10 ms – 3.2 s, na 44.1/48/88.2/96/192 kHz | greška 0 uzoraka |
| MIX 0 % (filteri na ekstremu) / MIX 100 % | dry bit-identičan; curenje dry signala 0 |
| Feedback 115 % + pitch + shift, 30 s | ograničen (1.19), bez NaN |
| Pitch −12…+12 st | najveća greška 0.17 centi |
| Frequency shift ±5…±1000 Hz | tačno na 0.1 Hz, potiskivanje lika 43–49 dB |
| LO CUT 200 Hz / HI CUT 4 kHz | −3.01 dB na granici, −24 / −32 dB oktavu i dvije dalje |
| Skok granice filtera svakih 64 uzorka | bez klikova |
| MONO / STEREO / prebacivanje | L = R (7e-9) / nezavisni / bez skokova |
| CPU, sve faze aktivne, buffer 16–4096 | 0.7 % (44.1 kHz) … 3.3 % (192 kHz) jednog jezgra |
| 10 min rada (signal + duga tišina) | stabilno, CPU ne raste (nema denormala) |

**Integracioni test (`tests/integration.cpp`), pravi processor i editor: 109/109 PASS**
- Real-time: 0 alokacija u `processBlock` (2000 blokova, MIDI in/out, sync, promjena tempa).
- Svaki od 24 audio parametra mjerljivo mijenja izlaz; nema nepovezanih kontrola. MIDI PITCH note-on postavlja PITCH.
- Rasporedi kanala 1→1, 1→2, 2→2 rade; 2→1 je odbijen. Sample rate 44.1–192 kHz × buffer 1/32/64/333/512/1024/4096.
- SYNC: 9 podjela × 2 tempa, tačno na ±0.06 ms. Promjena tempa 120→140 i stop/start bez klika. SYNC OFF koristi ručni TIME.
- MIDI: learn, zamjena, uklanjanje, CC za prekidač, TAP; CC OUT feedback, Program Change in/out, THRU on/off; mapiranje preživi sesiju.
- Stanje: nasumične vrijednosti svih parametara se tačno vraćaju (isti test kao pluginval "Plugin state restoration").
- Preseti:
  - 20 fabričkih se učitava potpuno, sa filterima, MONO, SYNC i SHIFT MODE.
  - Fabrički su zaštićeni.
  - Save As, Save, Rename, Delete, Import i odbijanje neispravnog fajla rade.
  - Nakon "restarta" (nova instanca + vraćena sesija) preseti i vrijednosti su tačni.
- GUI:
  - Veličina 1100×760; zoom 50/75/125/150 % i ograničenja rade.
  - Povlačenje mišem pomjera svih 14 knobova; klik prebacuje 7/7 prekidača i 5/5 selektora; BYPASS radi.
  - Automatizacija iz drugog threada osvježava GUI. Učitan preset se vidi na svim kontrolama.
  - MIDI LEARN preko GUI-ja radi.

**Valgrind memcheck** (sekcije 1, 3, 4, 6, 7, 8, 9): 0 grešaka, 0 curenja memorije.

**CI (GitHub Actions, pri svakom pushu):** build, oba testa, `auval -strict` (macOS / Logic), `pluginval` strogost 8 (VST3) na Windows, macOS arm64, macOS Intel i Linux.
Rezultati su u kartici *Actions*. Status u trenutku pisanja: vidi poglavlje 7.

## 7. NOT TESTED / otvorena pitanja
| Stavka | Status |
|---|---|
| Logic Pro (AU), Reaper, Ableton Live, drugi hostovi | **NOT TESTED** — nema DAW-a u ovom okruženju. Najbliža zamjena su `auval` i `pluginval` u CI |
| Build i rad na Windows / macOS hardveru | build i validacija preko CI; ručno slušanje **NOT TESTED** |
| Iscrtavanje GUI-ja na Windows/macOS, HiDPI/Retina | **NOT TESTED** (renderovano samo JUCE softverskim rendererom na Linuxu) |
| Stvarni MIDI kontroler / motor faderi | **NOT TESTED** (MIDI testiran porukama u kodu) |
| Problem "tekst iznad knobova" | nije reprodukovan; uzroci uklonjeni (poglavlje 4). Potvrda u tvom DAW-u: **NOT TESTED** |
| Potpis i notarizacija za macOS | samo ad-hoc potpis; za distribuciju treba Apple Developer ID |
| macOS arm64 runner na GitHubu | ranije otkazivan zbog nedostatka kapaciteta; dodat i Intel runner sa istim univerzalnim binary-jem |

**Poznata ograničenja (namjerna):**
- Pitch shifter je granularni: −12 st ima razmak 406 ms umjesto 400, zbog "razmazivanja" oktave dolje.
- MIDI CC → parametar ima kašnjenje do ~20 ms (tajmer na message threadu), što je cijena real-time sigurnosti.
- Promjena tempa ili TIME klizi 0.12 s, kao traka.

**Napomene o dizajnu:**
- Referentni plugin CHESTITKA! nije bio dostupan u ovom okruženju, pa je stil urađen samo prema opisu iz uputstva.
- Naslov je ostao "LINIJA-", kao ranije. U uputstvu piše "- LINIJA", što je možda samo oznaka liste.
- Natpis fiftyONE³ je na bakarnoj pločici: bijela slova i crna trojka kao kub, jer bijeli tekst direktno na aluminijumu ne bi bio čitljiv.
