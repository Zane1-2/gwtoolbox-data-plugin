# GWDataDump

Ein rein lesendes Plugin für [GWToolbox++](https://www.gwtoolbox.com/), das Spieldaten aus Guild Wars als JSON-Dateien speichert. Diese Dumps sind die Wissensbasis für weitere Plugins.

Das Plugin schreibt nie in den Spielspeicher, sendet keine Pakete und automatisiert nichts. Trotzdem gilt: Plugins sind laut ArenaNet nicht erlaubt, die Nutzung erfolgt auf eigenes Risiko.

## Benutzung

1. DLL aus dem letzten erfolgreichen Lauf unter **Actions → Build plugin** herunterladen (Artefakt `GWDataDump-tb8.34`).
2. `GWDataDump.dll` in den Ordner `plugins` von GWToolbox kopieren (z. B. `Documents\GWToolboxpp\<Rechnername>\plugins`).
3. Im Spiel unter Toolbox → Plugins laden.
4. Im Chat `/gwdump character` eingeben oder im Fenster „GW Data Dump“ den Button drücken.

Die Dateien landen in `plugins\GWDataDump\dumps\`: eine mit Zeitstempel und `latest_character.json` als jeweils neuester Stand.

## Kategorien

| Kategorie | Status |
| --- | --- |
| `character` | Phase 1: Name, Karte, Position, HP/Energie, Level, EP, Fraktion, Attribute, Skillbar, Titel |
| weitere | folgen in Phase 2 |

## Version

Gebaut gegen GWToolbox++ **8.34** (Commit in `.github/pins.env`). Toolbox prüft die Plugin-Version nicht, deshalb muss die DLL zur gespielten Toolbox-Version passen. Bei einem Toolbox-Update den Pin anheben und neu bauen.

## Aufbau

- `plugin/GWDataDump/` Quellcode des Plugins, wird im Build in einen GWToolboxpp-Checkout kopiert
- `plugin/GWDataDump/JsonWriter.h` abhängigkeitsfreier JSON-Writer
- `tests/` Unit-Tests für den JSON-Writer (laufen unter Linux)
- `.github/workflows/build.yml` Windows-Build und Tests
