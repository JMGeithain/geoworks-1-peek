# Peek für GeoWorks 1.*

Prozess- und Speicherbetrachter für GeoWorks 1 (Ensemble 1.2 / 1.28), nach dem Vorbild von [Peek](https://github.com/dnesbitt142/Peek) für PC/GEOS Ensemble von Daniel Nesbitt. Neu geschrieben in 8086-Assembler mit dem [pcgeos-1-sdk-v2](https://github.com/dnesbitt142/pcgeos-1-sdk-v2), denn GeoWorks 1 kennt weder die ExtUI-Bibliothek noch `SysGetInfo`.

![Prozesse](docs/prozesse.png)
![Heap](docs/heap.png)
![Blöcke](docs/bloecke.png)

## Funktionen

- **Anwendungen** und **Prozesse** (auch Bibliotheken, Treiber, Kernel) mit Status, RAM, festem RAM und Handles; Klick auf den Spaltentitel sortiert
- **Heap**: der ganze Hauptspeicher als Bild, ein Klick nennt Handle, Größe und Besitzer eines Blocks
- **Weitere Informationen**: Übersicht, Speicher (mit Höchst- und Tiefstwert), Threads, Abhängigkeiten in beide Richtungen, alle Speicherblöcke mit Ort (RAM, XMS, DISK, verworfen) und ein Diagramm
- **Beenden** eines Programms nach Rückfrage, über denselben Weg wie dessen Menüpunkt *Verlassen*
- aktualisiert sich alle zwei Sekunden und zeichnet nur, was sich geändert hat

Deutsch: `PEEK.GEO`, englisch: `PEEKEN.GEO`.

## Unterschiede zum Original

- Weitere Informationen erscheinen im selben Fenster statt in einem Dialog
- kein Zwangsbeenden, kein eigener Block-Inspektor, Diagramme nur waagerecht
- zusätzlich: Diagramm des gesamten Heaps und „wird benutzt von“ bei den Abhängigkeiten

## Wie Peek an die Zahlen kommt

Peek liest die Handle-Tabelle des Kernels und schreibt nie hinein. Anfang und Ende der Tabelle stehen in keiner Schnittstelle; Peek liest sie aus der Handle-Prüfung am Anfang von `MemFree` ab und prüft das gefundene Kernel-Datensegment am eigenen DGROUP-Handle. Passt etwas nicht, steht im Fenster „Dieser GEOS-Kern wird nicht unterstützt“. Der ermittelte Aufbau von Handles und Kernblöcken in GeoWorks 1 ist am Anfang von `app/system.inc` beschrieben.

Weitere Funde: Die Meldung `4207h` rollt eine GenView um CX, DX Punkte. `TimerStart` ist Kernel 182, `TimerStop` 183. `ObjMessage` mit Antwort verändert DS.

## Bauen

Linux oder WSL mit Perl, Python 3 und NASM:

```sh
SDK=/pfad/zu/pcgeos-1-sdk-v2 sh build.sh
```

Ergebnis: `out/PEEK.GEO` und `out/en/PEEKEN.GEO`. Die Texte stehen in `app/texts_de.txt` und `app/texts_en.txt`, die Hilfe in `tools/help_de.txt` und `tools/help_en.txt`.

## Geprüft

In GeoWorks 1.28 (deutsch) unter DOSBox-X, VGA 640 × 480, XMS: beide Sprachfassungen, alle Seiten, Sortieren, Rollen, Beenden der Applikation Rechner, Info, Hilfe, Vollbild, Symbolgröße, Verlassen. Läuft außerdem in Basebox mit dem 64K-Farbtreiber `BB72_64.GEO`. Nicht geprüft: echte Hardware, andere Kernel-Ausgaben.

## Lizenz

Copyright 2026 Johannes Möller. Apache License 2.0, siehe [LICENSE](LICENSE). Idee, Begriffe und das Programmsymbol (`icon/`) stammen aus Peek von Daniel Nesbitt, ebenfalls Apache License 2.0.
