# Referenz & Hintergrund — GEMDOS-Executable-Analyse

Begleitdokument zu `HANDOFF.md`. Enthält Informationen, die für die
Implementierung nicht unmittelbar benötigt werden, aber zum Nachschlagen,
Verifizieren und Erweitern dienen.

---

## 1. Das Dateiformat: Einordnung

Das Format heißt korrekt **GEMDOS executable format**, umgangssprachlich
„PRG-Format". Die Dateiendungen `.PRG`, `.TOS`, `.TTP`, `.APP`, `.GTP`
bezeichnen **denselben** Dateiaufbau. Die Endung steuert ausschließlich das
Verhalten des Desktops beim Start:

| Endung | Bedeutung |
|--------|-----------|
| `.PRG` | GEM-Anwendung, AES wird initialisiert |
| `.APP` | wie `.PRG` (alternative Schreibweise) |
| `.TOS` | reine TOS-Anwendung, kein GEM/AES |
| `.TTP` | TOS-Anwendung, Desktop fragt vorher Kommandozeilenparameter ab |
| `.GTP` | GEM-Anwendung mit Parameterabfrage |

**Konsequenz für das Tool:** Die Endung darf nicht zur Formaterkennung
herangezogen werden. Maßgeblich ist allein die Magic `0x601A`. Die Endung ist
aber eine sinnvolle *Zusatzinformation* in der Ausgabe („Endung deutet auf
GEM-Anwendung hin").

Randnotiz: `0x601A` ist kein willkürlicher Wert, sondern die 68k-Instruktion
`BRA.S +26` — ein Sprung über den 28-Byte-Header hinweg. Historisches Erbe
des DRI-Formats (CP/M-68K), von dem GEMDOS abstammt.

---

## 2. Informationsquellen

### Primär / empfohlen

- **tos.hyp — „The documentation for TOS" / „Die Anleitung zum TOS"**
  Die maßgebliche Online-Referenz zu GEMDOS, BIOS, XBIOS, AES, VDI.
  **Wichtigste Einzelseite für dieses Projekt:**
  - Programmformat (Header + Relokation), englisch:
    <https://freemint.github.io/tos.hyp/en/gemdos_programs.html>
  - Einstieg englisch: <https://freemint.github.io/tos.hyp/en/index.html>
  - Typdefinitionen (u.a. `OHEADER`-Struktur), deutsch:
    <http://toshyp.atari.org/de/010009.html>
  - Mirror des GEMDOS-Kapitels:
    <https://www.exxosforum.co.uk/atari/mirror/toshyp/005.html>
  - HypView-Webdienst von Thorsten Otto (beliebige .HYP-Dateien im Browser):
    <http://tho-otto.de/hypview/>

  Diese Seite bestätigt den Reloc-Algorithmus wörtlich: <cite index="13-2">Die Relokationstabelle beginnt mit einem 32-Bit-Wert, der den Offset des ersten zu relozierenden Wertes relativ zum Start des TEXT-Segments angibt; alle folgenden Offsets werden als einzelne Bytes kodiert, und ein Byte-Wert von 1 bedeutet, dass 254 zum Offset addiert wird</cite> — der Wert 1 kann nie ein echter Offset sein, weil 68k-Adressen gerade sind. Ebenfalls dort dokumentiert: <cite index="13-2">vor GEMDOS 0.15 bzw. TOS 1.04 war die Relokationsinformation auf maximal 32 KB begrenzt</cite>.

- **The Atari Compendium** (Scott Sanders, 1992)
  Die sauberste und vollständigste englischsprachige Beschreibung von Header,
  `PRGFLAGS` und Relokationsmechanismus. Als PDF weit verbreitet; eine
  offizielle, dauerhafte Bezugsquelle ließ sich nicht verifizieren —
  über Atari-Archive und die Community auffindbar.

- **Atari ST Profibuch** (Hans-Dieter Jankowski, Julian Reschke, Dietmar
  Rabich — Sybex)
  Deutschsprachiges Standardwerk, sehr ausführlich zu Dateiformaten und
  Systeminterna. Nur als Buch/Scan verfügbar.

- **EmuTOS-Quellcode**
  <https://github.com/emutos/emutos> · Projektseite:
  <https://emutos.sourceforge.io/> · Handbuch: <https://emutos.github.io/manual/>

  Zeigt das *tatsächliche* Lade- und Relokationsverhalten einer
  TOS-kompatiblen Implementierung. Besonders relevant: der Programmlader
  unter `bdos/` und die Header-Strukturdefinitionen. Nützlich, um
  Grenzfälle und Toleranzen echter Loader zu verifizieren — dort wird
  sichtbar, welche „kaputten" Dateien in der Praxis noch geladen werden.
  Enthält außerdem `doc/incompatible.txt` mit Programmen, die wegen eigener
  Bugs auffällig sind — brauchbares Testmaterial.

- **Original-Atari-Dokumentation „GEMDOS Program Load and Reloc"**
  Knappes Originaldokument, das Header und Reloc-Tabelle spezifiziert.
  Kursiert in Atari-Dokumentationsarchiven; keine stabile URL verifiziert.

### Sekundär / Community

- **atari-forum.com** — <https://www.atari-forum.com/>
  Aktive Community, gute Anlaufstelle für Format-Grenzfälle,
  Compiler-Eigenheiten und historische Details.
- **Planet m68k** — <https://m68k.info/>
  Sammel- und Newsseite zur m68k-Szene, mit Verweisen auf aktuelle Toolchains.
- **DRI/CP/M-68K-Dokumentation** — für das Symboltabellenformat, das GEMDOS
  unverändert von Digital Research übernommen hat.

---

## 3. Musashi und andere 68k-Emulatorkerne

Recherche-Ergebnis zur Frage, welche Projekte Musashi verwenden — relevant
für die optionale Disassembler-Anbindung.

### Musashi

- Autor: Karl Stenerud. Repository: <https://github.com/kstenerud/Musashi>
  (Fork/Spiegel u.a. <https://codeberg.org/KiwiCDi/Musashi>).
- Emuliert 68000, 68010, 68EC020, 68020, 68EC030, 68030, 68EC040, 68040.
- Geschrieben nach **ANSI-C89**, ausdrücklich mit den Zielen Portabilität und
  Geschwindigkeit. Nutzt `inline`-Funktionen (C9X).
- **MIT-Lizenz** — unkritisch für Einbindung.
- Enthält mit `m68kdasm.c` einen **eigenständigen Disassembler**, der sich
  ohne den Emulationskern verwenden lässt. Das ist der für dieses Projekt
  interessante Teil.

### Bekannte Nutzer

- **MAME/MESS** — Musashi läuft dort seit Jahren produktiv und gilt dadurch
  als ausgereift. Auch die Atari-ST-/Falcon-Treiber in MAME bauen darauf auf.
  Inzwischen existieren in MAME zusätzlich neuere, mikrocode-genaue Kerne;
  Diskussion dazu:
  <https://www.atari-forum.com/viewtopic.php?t=42568>
- **Sega-Mega-Drive/Genesis-Emulatoren** (u.a. Genesis Plus und Ableger).
- **r68k** — Rust-Portierung von Musashi. Sämtliche ~54.000 gültigen Opcodes
  wurden per QuickCheck A/B-getestet gegen Musashi.
  Original: <https://github.com/marhel/r68k> ·
  Fortführung: <https://github.com/slippyex/r68k>
- **Moira** (Dirk W. Hoffmann, Kern von vAmiga) — kein Nutzer, aber
  ideeller Nachfahre: Moira ahmte anfangs Musashis Disassembler-Ausgabe
  zeichengenau nach. Der Autor wechselte von Musashi weg, weil dieses
  keine präzise *inter-instruction*-Zyklusinformation liefert.
  <https://dirkwhoffmann.github.io/Moira/>

### Wichtige Abgrenzung

**Hatari verwendet NICHT Musashi**, sondern den CPU-Kern von **WinUAE** —
Begründung der Entwickler: der WinUAE-Kern deckt die gesamte
680x0-Familie ab, nicht nur den 68000. Wer also nach „dem" ST-Emulator-Kern
sucht, landet nicht bei Musashi.
Hatari: <https://www.hatari-emu.org/> · Spiegel:
<https://github.com/hatari/hatari>

Für tiefergehende 68000-Recherche außerdem interessant: die vektorisierten
Die-Shots/Schaltpläne des 68000 unter <https://og.kervella.org/m68k/schem/>.

### Bewertung für dieses Projekt

Für ein reines Analyse-Tool ist ausschließlich `m68kdasm.c` relevant. Ein
eigener 68k-Disassembler wäre unverhältnismäßig aufwendig gegenüber dem
Einbinden dieser einen Datei. Zyklusgenauigkeit, Bus-Timing und die
Emulationsqualität der Kerne spielen hier keine Rolle — das sind die
Kriterien, an denen sich die Emulator-Projekte untereinander unterscheiden.

---

## 4. Compiler-/Linker-Landschaft (für die Heuristik)

Hintergrund zur geplanten Compiler-Erkennung. Verbreitete Toolchains, deren
Ausgaben man in freier Wildbahn antrifft:

- **DRI C / Alcyon C** — die ursprüngliche Atari-Toolchain.
- **Pure C / Turbo C** (Borland/Application Systems) — sehr verbreitet.
- **Lattice C** (HiSoft).
- **GCC (m68k-atari-mint)** — moderne Cross-Toolchain, u.a. von
  Vincent Rivière gepflegt; erzeugt typischerweise erweiterte Symbolformate.
  Dessen Werkzeugsammlung (u.a. der 68k-Emulator 68Kemu):
  <http://vincent.riviere.free.fr/soft/68kemu/>
- **vbcc / vasm / vlink** (Volker Barthelmann, Frank Wille) — aktuelle,
  aktiv gepflegte Cross-Toolchain. vasm und vlink können direkt das
  Atari-TOS/MiNT-Executable-Format ausgeben, was sie zur bequemsten Quelle
  für Referenz-Testdateien macht.
  <http://www.compilers.de/vasm.html> ·
  <http://compilers.de/vbcc.html> ·
  <http://sun.hasenbraten.de/vlink/>
- **AHCC** (Henk Robbers) — moderner freier Compiler.
- **Devpac / HiSoft Assembler**, **GFA-Assembler** — Assembler-Erzeugnisse.

Erkennungsmerkmale sind in der Praxis: Symbolnamen-Konventionen,
Startup-Code-Signaturen am TEXT-Anfang, Symboltabellenformat (DRI vs. GST
vs. a.out-artig) und Padding-Muster. Die Heuristik ist naturgemäß
unzuverlässig — Ausgabe daher stets als Vermutung mit Konfidenzangabe.

---

## 5. Testmaterial

Für die Entwicklung sinnvoll:

- Programme aus **EmuTOS** selbst (frei, bekannter Compiler, reproduzierbar).
- Public-Domain-/Freeware-Sammlungen der ST-Ära — decken die alte
  Compiler-Landschaft ab.
- Selbst erzeugte Binaries mit **m68k-atari-mint-gcc** und **vasm/vlink** —
  liefern Referenzdateien mit bekanntem Aufbau, auch gezielt mit/ohne
  Symbole, mit/ohne Relokation (`absflag`). vlink kann auch ELF-Objekte zu
  Atari-PRG linken, was den Aufbau der Testfälle vereinfacht.
- Bewusst beschädigte Dateien (abgeschnitten, Bytes verfälscht, falsche
  Größenangaben) für die Robustheitstests.

---

## 6. Offene Recherchepunkte

- Genaue Verbreitung und Struktur GCC-erzeugter Symboltabellen im
  MiNT-Umfeld (a.out-artige Erweiterungen) — für die Formaterkennung noch
  zu verifizieren.
- Belegung der oberen `PRGFLAGS`-Bits jenseits der MiNT-Memory-Protection —
  in der Literatur uneinheitlich dokumentiert.
- Verhalten realer Loader bei inkonsistenten Größenangaben (EmuTOS-Quelltext
  als Referenz auswerten).

---

## 7. Linksammlung

### Format & Betriebssystem
| Ressource | URL |
|---|---|
| tos.hyp — Programmformat (EN) | https://freemint.github.io/tos.hyp/en/gemdos_programs.html |
| tos.hyp — Einstieg (EN) | https://freemint.github.io/tos.hyp/en/index.html |
| tos.hyp — Typdefinitionen (DE) | http://toshyp.atari.org/de/010009.html |
| toshyp GEMDOS-Kapitel (Mirror) | https://www.exxosforum.co.uk/atari/mirror/toshyp/005.html |
| HypView (HYP-Dateien im Browser) | http://tho-otto.de/hypview/ |
| EmuTOS — Quellcode | https://github.com/emutos/emutos |
| EmuTOS — Projektseite | https://emutos.sourceforge.io/ |
| EmuTOS — Handbuch | https://emutos.github.io/manual/ |

### 68k-Emulatorkerne
| Ressource | URL |
|---|---|
| Musashi (Original) | https://github.com/kstenerud/Musashi |
| Musashi (Spiegel) | https://codeberg.org/KiwiCDi/Musashi |
| r68k (Original) | https://github.com/marhel/r68k |
| r68k (Fortführung) | https://github.com/slippyex/r68k |
| Moira | https://dirkwhoffmann.github.io/Moira/ |
| Hatari | https://www.hatari-emu.org/ |
| Hatari (Spiegel) | https://github.com/hatari/hatari |
| 68000-Schaltplan / Die-Shots | https://og.kervella.org/m68k/schem/ |

### Toolchains
| Ressource | URL |
|---|---|
| vasm | http://www.compilers.de/vasm.html |
| vbcc | http://compilers.de/vbcc.html |
| vlink | http://sun.hasenbraten.de/vlink/ |
| Vincent Rivière — 68Kemu / Tools | http://vincent.riviere.free.fr/soft/68kemu/ |

### Community
| Ressource | URL |
|---|---|
| Atari-Forum | https://www.atari-forum.com/ |
| Atari-Forum — Thread zu 68k-Kernen in MAME | https://www.atari-forum.com/viewtopic.php?t=42568 |
| Planet m68k | https://m68k.info/ |

*Nicht verlinkbar:* „The Atari Compendium", „Atari ST Profibuch" und die
Originaldokumentation „GEMDOS Program Load and Reloc" — nur als Buch bzw.
über Archive/Community verfügbar, keine stabile offizielle URL verifiziert.
