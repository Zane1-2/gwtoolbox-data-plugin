# GWDataDump

Ein rein lesendes Plugin für [GWToolbox++](https://www.gwtoolbox.com/), das Spieldaten aus Guild Wars als JSON-Dateien speichert. Diese Dumps sind die Wissensbasis für weitere Plugins.

Das Plugin schreibt nie in den Spielspeicher, sendet keine Pakete und automatisiert nichts. Trotzdem gilt: Plugins sind laut ArenaNet nicht erlaubt, die Nutzung erfolgt auf eigenes Risiko.

## Benutzung

1. DLL aus dem letzten erfolgreichen Lauf unter **Actions → Build plugin** herunterladen (Artefakt `GWDataDump-tb8.34`).
2. `GWDataDump.dll` in den Ordner `plugins` von GWToolbox kopieren (z. B. `Documents\GWToolboxpp\<Rechnername>\plugins`).
3. Im Spiel unter Toolbox → Plugins laden.
4. Im Chat `/gwdump <kategorie>` oder `/gwdump all` eingeben, oder im Fenster „GW Data Dump“ einen Button drücken.

Die Dateien landen in `plugins\GWDataDump\dumps\`: je Kategorie eine mit Zeitstempel und `latest_<kategorie>.json` als neuester Stand.

## Dateiformat

Jede Datei ist ein JSON-Objekt mit Kopfdaten (`schema_version`, `category`, `created_local`, `map_id`, `instance_type`), den Daten der Kategorie und am Ende einer Tabelle `strings`. Spieltexte (Namen von NPCs, Gegenständen, Skills, Quests, Karten) sind im Spiel verschlüsselt gespeichert. In den Daten steht deshalb ein Schlüssel wie `"name_enc": "8102A31F..."`, der Klartext dazu steht unter `strings["8102A31F..."]`. Texte, die nicht rechtzeitig dekodiert wurden, sind `null`, ihre Anzahl steht in `strings_pending`.

Der Wert `4294967295` (0xFFFFFFFF) bedeutet im Spiel „kein Wert“ und wird als `null` ausgegeben.

## Kategorien

| Kategorie | Status |
| --- | --- |
| `character` | Name, Position, HP/Energie, Zustände, Level, EP, Fraktion, Attribute, Skillbar, eigene Effekte, Titel, gelernte und freigeschaltete Skills, Vanquish-Gebiete |
| `agents` | Alle Agenten der Instanz: Lebewesen, Gegenstände am Boden, Objekte, mit Position, Distanz, Werten, Zuständen, Effekten und Namen |
| `party` | Spieler, Helden, Gefolgsleute, Skillbars aller Gruppenmitglieder, Hard Mode, alle Helden des Accounts |
| `map` | Aktuelle Karte mit Region, Distrikt, Gegnerzähler und Karten-Stammdaten |
| `inventory` | Gold, alle Taschen, Lager und Ausrüstung mit Gegenständen, Mods, Farben und Namen, Waffensets |
| `quests` | Questlog mit Name, Ort, NPC, Beschreibung, Zielen, Markierung |
| `guild` | Eigene Gilde, Ankündigung, bekannte Gilden, Mitgliederliste |
| `friends` | Freundes-, Ignorier- und Partnerliste mit Status |
| `trade` | Offenes Handelsfenster |
| `merchant` | Waren des offenen Händlers, Sammlers, Handwerkers oder Skilltrainers |
| `camera` | Kameraposition, Blickrichtung, Zoom |
| `skills` | Stammdaten aller Skills mit Namen und Beschreibung (groß, ca. 3 MB) |
| `maps` | Stammdaten aller Karten mit Namen und Freischaltstatus |

## Version

Gebaut gegen GWToolbox++ **8.34** (Commit in `.github/pins.env`). Toolbox prüft die Plugin-Version nicht, deshalb muss die DLL zur gespielten Toolbox-Version passen. Bei einem Toolbox-Update den Pin anheben und neu bauen.

## Aufbau

- `plugin/GWDataDump/` Quellcode des Plugins, wird im Build in einen GWToolboxpp-Checkout kopiert
- `plugin/GWDataDump/JsonWriter.h` abhängigkeitsfreier JSON-Writer
- `tests/` Unit-Tests für den JSON-Writer (laufen unter Linux)
- `.github/workflows/build.yml` Windows-Build und Tests
