# Handoff: CLI-Tool zur Analyse von Atari-ST-Programmdateien

Übergabedokument für den weiterführenden Coding Agent. Enthält
Projektziel, festgelegte Entscheidungen, technische Spezifikation und
offene Punkte.

Hintergrundinformationen, Quellenangaben und Recherche-Ergebnisse:
siehe **[REFERENZ.md](REFERENZ.md)** — dort insbesondere die Linksammlung in
§7. Primärquelle zur Formatspezifikation:
<https://freemint.github.io/tos.hyp/en/gemdos_programs.html>.

---

## 1. Projektziel

Ein CLI-Programm in **maximal portablem C**, das Informationen über
Atari-ST-Programmdateien (GEMDOS executable format: `.PRG`, `.TOS`, `.TTP`,
`.APP`, `.GTP`) ausgibt.

- Ohne Kommandozeilenoptionen: **alle** verfügbaren Informationen ausgeben.
- Mit Optionen: Ausgabe auf die gewählten Aspekte beschränken.
- Die Dateiendung ist **kein** Erkennungsmerkmal — alle genannten Endungen
  haben denselben Dateiaufbau. Formaterkennung ausschließlich über die
  Magic `0x601A`. Die Endung darf als Zusatzhinweis ausgegeben werden
  (siehe REFERENZ.md, Abschnitt 1).

---

## 2. Festgelegte Entscheidungen

| Thema | Entscheidung |
|---|---|
| Sprache | **C89** als Ziel; C99 nur, wo klarer Vorteil besteht |
| Abhängigkeiten | keine externen Libraries, kein POSIX über `stdio`/`stdlib`/`string` hinaus |
| Symboltabelle | vollständig **auflisten** *und* **Format erkennen** |
| Disassembly | **noch offen** — Anbindung vorbereiten, siehe §8 |
| Endianness | Datei ist big-endian; byteweises Einlesen, **keine** `struct`-Casts |

### Zum C-Standard

Der einzige echte Vorteil von C99 wäre `<stdint.h>` für exakte Breiten. Das
rechtfertigt den Portabilitätsverlust nicht. Stattdessen ein Typ-Shim:

```c
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 199901L
  #include <stdint.h>
  typedef uint32_t u32; typedef uint16_t u16; typedef unsigned char u8;
#else
  typedef unsigned long u32; typedef unsigned short u16; typedef unsigned char u8;
#endif
```

**Fallstrick:** In C89 kann `unsigned long` breiter als 32 Bit sein. Da alle
Werte ohnehin byteweise zusammengesetzt werden, wird maskiert:

```c
#define BE32(p) ((((u32)(p)[0]<<24) | ((u32)(p)[1]<<16) \
                 | ((u32)(p)[2]<<8)  |  (u32)(p)[3]) & 0xFFFFFFFFUL)
#define BE16(p) ((u16)(((p)[0]<<8) | (p)[1]))
```

Damit bleibt der Kern strikt C89 und auf jeder Plattform korrekt.

---

## 3. Dateiaufbau

### Header (28 Bytes, big-endian)

| Offset | Größe | Feld | Bedeutung |
|--------|-------|------|-----------|
| `0x00` | Word | `magic` | muss `0x601A` sein |
| `0x02` | Long | `tsize` | Größe TEXT-Segment |
| `0x06` | Long | `dsize` | Größe DATA-Segment |
| `0x0A` | Long | `bsize` | Größe BSS (nicht in Datei enthalten) |
| `0x0E` | Long | `ssize` | Größe Symboltabelle |
| `0x12` | Long | `reserved` | üblicherweise 0 |
| `0x16` | Long | `prgflags` | siehe §4 |
| `0x1A` | Word | `absflag` | 0 ⇒ Relokationstabelle vorhanden |

### Segmentreihenfolge in der Datei

```
Header (28) → TEXT (tsize) → DATA (dsize) → Symbole (ssize) → Reloc-Tabelle
```

### Konsistenzprüfungen

- `28 + tsize + dsize + ssize` muss ≤ Dateigröße sein.
- Alles darüber hinaus ist Reloc-Tabelle oder **angehängte Overlay-Daten** —
  Letzteres ist in der Praxis häufig (Daten an das Programm angehängt) und
  soll als eigenständige Information ausgegeben werden, nicht als Fehler.
- `reserved != 0` → als Auffälligkeit melden, nicht als Fehler.

---

## 4. PRGFLAGS-Dekodierung

| Bit | Bedeutung |
|-----|-----------|
| 0 | Fastload (BSS nicht löschen) |
| 1 | Programm darf in TT-RAM geladen werden |
| 2 | `Malloc` darf TT-RAM bevorzugen |
| 4–7 | MiNT Memory-Protection-Modus (private / global / supervisor / readable) |

Restliche Bits als „reserviert/unbekannt" mit ihrem Rohwert ausgeben statt
sie zu verschweigen. Belegung der oberen Bits ist in der Literatur
uneinheitlich — siehe REFERENZ.md §6.

---

## 5. Symboltabelle

### DRI-Standardformat — 14 Byte pro Eintrag

| Offset | Größe | Feld |
|--------|-------|------|
| 0 | 8 Byte | Name, mit Space oder NUL gepaddet — **nicht garantiert terminiert** |
| 8 | Word | Type (Bitfeld) |
| 10 | Long | Value |

### Type-Bits

| Wert | Bedeutung |
|--------|-----------|
| `0x8000` | defined |
| `0x4000` | equated |
| `0x2000` | global |
| `0x1000` | equated register |
| `0x0800` | external reference |
| `0x0400` | data-relativ |
| `0x0200` | text-relativ |
| `0x0100` | bss-relativ |

### Formaterkennung

1. `ssize % 14 != 0` ⇒ kein DRI-artiges Format (evtl. GCC/a.out-artig) oder
   korrupt → als „unbekanntes Format" melden, Rohgröße ausgeben.
2. Tabelle einmal scannen: Existiert ein Eintrag mit Type **`0x0048`**, liegt
   das **GST-Extended-Format** vor. Solche Einträge sind keine eigenständigen
   Symbole, sondern **Namensfortsetzungen** des vorangehenden Symbols
   (14 weitere Namensbytes) — für Namen über 8 Zeichen.
3. Kein `0x0048` gefunden ⇒ **DRI-Standard**.

Beim Auflisten müssen GST-Fortsetzungseinträge korrekt zum Vorgängersymbol
zusammengesetzt und **nicht** als eigene Symbole gezählt werden.

Namen defensiv behandeln: nicht-druckbare Zeichen escapen, Länge begrenzen,
niemals von NUL-Terminierung ausgehen.

---

## 6. Relokationstabelle

Nur auswerten, wenn `absflag == 0`. Beginn direkt nach der Symboltabelle.

Algorithmus:

1. Erstes **LONG** = Offset des ersten Fixups. Ist es `0`, existieren keine
   Relokationen (Tabelle endet hier).
2. Danach folgt ein **Byte-Strom**:
   - `0x00` → Ende der Tabelle
   - `0x01` → Offset += 254, **kein** Fixup an dieser Stelle
     (Mechanismus für Sprünge > 254 Bytes)
   - sonst `n` → Offset += `n`, an der erreichten Stelle liegt ein Fixup
     (dort steht ein 32-Bit-Wert, der beim Laden um die Ladeadresse
     verschoben wird)

Auszugeben: Anzahl Fixups, niedrigster und höchster Offset, sowie
Plausibilitätsbefund. **Prüfung:** Alle Fixup-Offsets müssen gerade sein und
innerhalb von TEXT+DATA liegen; Verstöße deuten auf eine korrupte Datei hin.

---

## 7. CLI-Design

Vorschlag für die Optionen (ohne Option ⇒ alles ausgeben):

| Option | Wirkung |
|--------|---------|
| `-H` | Header-Rohwerte |
| `-f` | PRGFLAGS dekodiert |
| `-S` | Segmentgrößen + berechneter Speicherbedarf |
| `-s` | Symboltabelle (Liste + erkanntes Format) |
| `-r` | Relokations-Statistik |
| `-c` | Compiler-/Linker-Heuristik |
| `-d` | Disassembly (nur im erweiterten Build, siehe §8) |
| `-j` | JSON-Ausgabe für Weiterverarbeitung |
| `-h` | Hilfe |

Optionen sind kumulativ (mehrere kombinierbar). Optionsparser **selbst
schreiben** — `getopt()` ist nicht C89-Standard und nicht überall verfügbar.

Weitere Anforderungen:

- Mehrere Dateien als Argumente sollen möglich sein.
- Aussagekräftige **Exit-Codes** für Skripting (z.B. 0 = ok, 1 = Datei nicht
  lesbar, 2 = kein gültiges GEMDOS-Executable, 3 = strukturell korrupt).
- **Robustheit hat Priorität:** Bei abgeschnittenen oder manipulierten
  Dateien darf das Programm niemals abstürzen. Jeder Puffer-Zugriff mit
  expliziter Bereichsprüfung. Es ist damit zu rechnen, dass das Tool auf
  beschädigte 30 Jahre alte Dateien angesetzt wird.

---

## 8. Modulschnitt

```
main.c      Optionsparser, Steuerung, Exit-Codes
stfile.c/h  Datei laden, BE-Reader-Makros, Bounds-Checks
header.c    Header-Parsing, Konsistenzprüfung
symbols.c   Symboltabelle: Formaterkennung + Auflistung
reloc.c     Reloc-Tabelle dekodieren
compiler.c  Compiler-/Linker-Heuristik
report.c    Ausgabe: Text und JSON
disasm.c    optional, nur unter #ifdef WITH_DISASM
```

Grundregeln: **kein globaler Zustand**. Jede Parse-Funktion erhält Puffer +
Länge und liefert einen Fehlercode. Parsing und Ausgabe strikt getrennt —
die Parser füllen Strukturen, `report.c` formatiert sie.

### Zur offenen Disassembler-Frage

Empfehlung: Kern **ohne** Disassembler bauen, Anbindung aber sauber
vorbereiten.

Musashis `m68kdasm.c` ist im Wesentlichen eine einzelne Datei, C89-konform
und MIT-lizenziert; sie lässt sich ohne den restlichen Emulationskern
einbinden. Ein eigener 68k-Disassembler wäre demgegenüber unverhältnismäßig
aufwendig.

Umsetzung als Compile-Flag:

```c
#ifdef WITH_DISASM   /* bindet Musashi m68kdasm ein */
```

Das Standardbinary bleibt damit strikt portabel und abhängigkeitsfrei;
`-d` existiert nur im erweiterten Build. Details zu Musashi und Alternativen:
REFERENZ.md §3.

---

## 9. Nächster Schritt

Vorgeschlagene Reihenfolge:

1. Grundgerüst: `stfile.c` (Laden, BE-Reader, Bounds-Checks), `header.c`,
   PRGFLAGS-Dekodierung, Optionsparser — lauffähiges Minimalprogramm.
2. `reloc.c` und `symbols.c`.
3. `report.c` mit JSON-Ausgabe.
4. `compiler.c` (Heuristik, zuletzt — unzuverlässigster Teil).
5. Entscheidung und ggf. Umsetzung Disassembler.

Testmaterial und Compiler-Landschaft für die Heuristik: REFERENZ.md §4–5.
