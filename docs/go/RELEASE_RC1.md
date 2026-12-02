# GO. Game Engine 4.7.2.go.0.1.0-rc1

Erste öffentliche **Vorabversion** für Windows/Linux x86_64, ohne C#/.NET.
GO. Game Engine is an unofficial fork of the Godot Engine.

## Enthalten

- Native GO. Git Suite mit System-Git, hostneutralen Remotes, LFS und Automatic Commit.
- Code Agentics mit anonymem Kilo-Free-Gateway, festem `res://`-Workspace und separaten Schreibfreigaben.
- Zwölf gepinnte Offline-Plugins, drei aktive Kern-Defaults bei Git-Suite-Projektanlage.
- GO.-Branding, Splash und passende Debug-/Release-Export-Templates.

## Geprüfter Stand

Engine-Quellrevision: `c3d1863f44529e88078f71458655ce6a3cad349f`.
Die Pakete werden **unverändert** aus dem erfolgreichen Vollbuild
[46299783736](https://github.com/LeoGoettlinger/GO.-Game-Engine/actions/runs/46299783736)
übernommen; deshalb tragen ihre Dateinamen weiterhin `4.7.2.go.0.1.0`.
`rc1` kennzeichnet die Release-Reife, nicht neu kompilierte Binaries.

Bestanden: beide Plattform-Builds und Templates, native Tests, zwölf Plugins,
frisch entpackte Pakete (`46369936393`), echte Linux-Projektanlage (`46369936348`),
Windows-/Linux-Desktopabnahme (`46369936498`) und erneute strenge Live-Abnahme
[46929794174](https://github.com/LeoGoettlinger/GO.-Game-Engine/actions/runs/46929794174).
Letztere prüft im normalen Editor KI-Commit, lokalen Push, Fehlerbehandlung nach
Push-Rejektion und genehmigte Dateierstellung mit exaktem Inhalt und geordnetem
JSON-Erfolgsnachweis. Quick Checks `46469023747` sowie 16 lokale UI-Tests sind grün.

## Installation

Passendes Editor-ZIP vollständig entpacken; Plugin-/Vorlagenverzeichnisse
beibehalten. Die passenden mitgelieferten `.tpz`-Templates im Editor über
Manage Export Templates installieren. Vor dem Start SHA256-Prüfsummen prüfen.
Git und Git LFS müssen als Systemprogramme verfügbar sein. Authentifizierung
verbleibt bei SSH/Credential Helpern, nicht bei GO.

## Bekannte Grenzen – keine Stable-Freigabe

- Umfassende manuelle Reminder-/Plugin-Verwaltungsprüfungen, Live-Katalogpicker
  und breitere Live-Szene-/UndoRedo-Sequenzen sind noch nicht vollständig belegt.
- Live-Interaktionen wurden auf Linux geprüft; Windows hat native Tests und
  Desktopabnahme. Linux-Offlineprüfung war netzwerkisoliert, Windows profilisoliert.
- Gateway-Verfügbarkeit, Free-Limits und Modellqualität sind externe Abhängigkeiten.
  Ein vorheriger Providerfehler löste korrekt eine lokale Ersatz-Commit-Nachricht
  aus; Ersatznachrichten werden nicht als Live-KI-Erfolg gewertet.
- Keine Geheimnisse in Prompts/Diffs: Anbieter können Anfragen protokollieren.
- Keine C#-Builds, macOS-Signierung oder universelle GPU-/Auflösungszertifizierung.
  CI-Softwaregrafikbibliotheken sind nicht Bestandteil dieser Pakete.

Vollständige Nachweise und Upstream-/Buildhinweise stehen im beigefügten
`ACCEPTANCE.md`. Die beigefügte `release-provenance.json` benennt Quellrevision,
Validierungsläufe und SHA256 jedes veröffentlichten Pakets.
