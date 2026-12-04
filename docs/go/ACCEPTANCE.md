# GO. Game Engine – geprüfter Release-Kandidat

## Ergebnis und genaue Grenze

**Die zuletzt offenen technischen Kernprüfungen sind bestanden.** Der geprüfte
Engine-Stand ist **`c3d1863f44529e88078f71458655ce6a3cad349f`**, gebaut als
`4.7.2.go.0.1.0` für Windows/Linux x86_64 ohne C#.
Spätere Branch-Commits betreffen Testtreiber, Nachweise und Dokumentation, nicht
andere Engine-Binaries. Dies ist ein nutzbarer, getesteter **Release-Kandidat**,
keine Behauptung, sämtliche manuellen Punkte aus `PROMPT.md` §14 auf jeder
Plattform vollständig abgenommen zu haben. Es wurde kein Release-Tag publiziert.

## Download und Start

GitHub-Anmeldung kann für Actions-Artefakte erforderlich sein; die Artefakte haben
begrenzte Aufbewahrungszeit. Die folgenden Links zeigen die tatsächlich geprüften
Pakete, keine selbst erfundenen Release-URLs:

- [Windows-Paket](https://github.com/LeoGoettlinger/GO.-Game-Engine/actions/runs/46299783736/artifacts/15332431618)
- [Linux-Paket](https://github.com/LeoGoettlinger/GO.-Game-Engine/actions/runs/46299783736/artifacts/15331281906)
- [Vollbuild mit allen Artefakten](https://github.com/LeoGoettlinger/GO.-Game-Engine/actions/runs/46299783736)

Alternativ mit GitHub CLI:

```sh
gh run download 46299783736 --repo LeoGoettlinger/GO.-Game-Engine -n GO-linux-x86_64 -D download/linux
gh run download 46299783736 --repo LeoGoettlinger/GO.-Game-Engine -n GO-windows-x86_64 -D download/windows
```

1. Actions-Artefakt und darin enthaltenes GO.-Release-ZIP entpacken.
2. Mitgelieferte SHA256-Prüfsummen überprüfen. Paketstruktur einschließlich
   `go_bundled_plugins/` und Projektvorlage beibehalten; nicht nur die EXE kopieren.
3. Enthaltenen GO.-Editor starten. Linux ggf. mit `chmod +x` ausführbar machen.
4. Die mitgelieferten GO.-Export-Templates verwenden, nicht ungeprüft die
   offiziellen Godot-Templates. Sie wurden gemeinsam mit diesem Fork gebaut.
5. Für Git/LFS das System-Git bzw. Git LFS bereitstellen. GO. installiert keine
   Systempakete heimlich und übernimmt keine Zugangsdatenverwaltung.

Bauen und Upstream synchronisieren: [BUILDING.md](BUILDING.md), gewählte Basis:
[BASE_VERSION.md](BASE_VERSION.md), Konfliktregister:
[UPSTREAM_PATCHES.md](UPSTREAM_PATCHES.md). Nach einem Upstream-Update müssen
Editoren, Templates, Guardrails und Paket-/UI-Abnahmen erneut laufen.

## Nachweise für denselben Engine-Stand

| Prüfung | Ergebnis | Beleg |
| --- | --- | --- |
| Windows/Linux-Editoren, Debug-/Release-Templates, native GO.-Tests, Player/Export | Bestanden | [46299783736](https://github.com/LeoGoettlinger/GO.-Game-Engine/actions/runs/46299783736) |
| Zwölf gepinnte Plugins, beide Plattformen | Bestanden | [46299783769](https://github.com/LeoGoettlinger/GO.-Game-Engine/actions/runs/46299783769) |
| Entpackte Pakete auf frischen Runnern; Kern-Plugins gemeinsam beim Kaltstart | Bestanden | [46369936393](https://github.com/LeoGoettlinger/GO.-Game-Engine/actions/runs/46369936393) |
| Projektanlage durch echte Eingaben, Git Suite an/aus, `main`, Einstellungen, Plugins, Splash, erneutes Öffnen | Bestanden auf Linux | [46369936348](https://github.com/LeoGoettlinger/GO.-Game-Engine/actions/runs/46369936348), [Dateien und Aufnahmen](evidence/c3d1863f-project-dialog/) |
| Echte Windows-/Linux-Desktopaufnahmen und Geometrie-/Laufzeitfehlerprüfung | Bestanden | [46369936498](https://github.com/LeoGoettlinger/GO.-Game-Engine/actions/runs/46369936498) |
| Live-Automatic-Commit, UI-Sperre, Push-Rejektion und Wiederherstellung | Bestanden auf Linux | [46371051024](https://github.com/LeoGoettlinger/GO.-Game-Engine/actions/runs/46371051024) |
| Live-Agent: keine Datei vor Freigabe, tatsächlicher Apply-Klick, exakter Dateiinhalt, erfolgreicher Tool-Result und Assistant-Abschluss | Bestanden auf Linux, JSON-Tool-Fallback | Derselbe Live-Lauf; [gesicherter Verlauf](evidence/c3d1863f-live-commit-46371051024/synthetic-chat-history.json) |
| Quell-/Paket-/Git-LFS-Quick-Checks | Bestanden | [46369936421](https://github.com/LeoGoettlinger/GO.-Game-Engine/actions/runs/46369936421) |

Der Live-Lauf startet nach seiner Layout-Vorprüfung den Editor **ohne**
`--go-ui-acceptance`. Dieser reine Screenshot-Testmodus übernimmt den
Prozess-Callback des Docks und ist deshalb kein geeigneter Modus für Live-Tools.
Die tatsächlichen Aktionen erfolgen per Maus/Tastatur, nicht durch vorgetäuschte
HTTP-Antworten oder direkte Aufrufe der Freigabefunktion.

### Geprüfte Live-Ergebnisse

- Kilo-Nachricht: `chore: add git_suite config and reorder rendering section`.
- Erfolgreich gepushter Testcommit: `9f151f86515e69aa5090328a2b28944f1e6063b8`.
- Zweiter Commit nach absichtlicher Empfänger-Ablehnung erhalten und anschließend
  über den normalen Push-Button übertragen:
  `7051e0d7a19c6aacabb8f83e1c3429c65655d7a8`.
- Ausschließlich wegwerfbares **lokales Bare-Remote**. Diese Testcommits sind
  nicht Engine-Commits und wurden nicht in ein externes Projekt gepusht.
- Während des Pushs bleibt nach `Strg+N` die ursprüngliche Szene ohne neuen Tab
  bestehen; das geprüfte Screenshot zeigt das aktive Sperroverlay.
- Die separate Datei-Freigabe ist vollständig sichtbar bei nativen Grenzen
  `(560, 300, 800, 600)`. Der Klick auf Apply erzeugt genau:

```gdscript
extends Node
# GO_LIVE_APPROVAL_OK
```

[Freigabedialog](evidence/c3d1863f-live-commit-46371051024/agent-approval.png) ·
[gesperrte UI nach Tastatureingabe](evidence/c3d1863f-live-commit-46371051024/commit-lock-input.png) ·
[Ergebnisprotokoll](evidence/c3d1863f-live-commit-46371051024/commit-result.json)

## Nachprüfung nach dem Kandidaten

Die Abnahmeprüfung wurde in `b309245d` verschärft: Nur ein gültiges JSON-Ergebnis
mit `ok: true` als echtem Boolean auf oberster Ebene zählt. Alte Anfragen und
vorzeitige oder nur zitierte Abschlussantworten können keinen Erfolg vortäuschen.
16 lokale Regressionstests bestehen; der gespeicherte Erfolgsnachweis von
`46371051024` besteht ebenfalls diese strengere Auswertung.

Der erneute Live-Lauf `46469023752` scheiterte vor dieser Werkzeugprüfung an
`Kilo Gateway error: Provider returned error`. GO. führte den Commit/Push mit
der vorgesehenen Ersatznachricht aus; die Abnahme lehnte dies korrekt als
Live-Modellerfolg ab. Der ursprüngliche Erfolgsnachweis wird nicht gelöscht,
der neuere Fehllauf aber auch nicht als bestanden umgedeutet. Engine-Binaries
und deren Quellrevision sind unverändert; kein erster Release wurde publiziert.

## Erfolgreiche Wiederholung und erster Release-Versuch

Der strenge Live-Test **46929794174** ist vollständig erfolgreich. Die aktuellen
Nachweise liegen unter `evidence/c3d1863f-live-commit-46929794174/`. Die vorstehend
beschriebene Providerstörung bleibt als historischer Fehllauf dokumentiert.

Die erste Vorabversion `go-v4.7.2.go.0.1.0-rc1` ist vorbereitet, aber **nicht
veröffentlicht**. Workflow **46930748679** hat die unveränderten Windows-/Linux-
Pakete und SHA256-Prüfsummen erfolgreich verifiziert. GitHub verweigerte danach
das Erstellen des Releases mit `HTTP 403: Resource not accessible by integration`.
Die GitHub-Verbindung in Arena muss überprüft/erneut verbunden werden. Bis dahin
gelten ausschließlich die oben verlinkten Actions-Artefakte als Downloads.
Release Notes: [RELEASE_RC1.md](RELEASE_RC1.md).

## Noch nicht als vollständige §14-Abnahme behauptet

- Die komplette Reminder-Matrix und der Plugin-Verwaltungsdialog sind nativ
  getestet/implementiert, aber nicht durch eine vollständige manuelle
  Screenshot-Serie aller Bedienpfade belegt.
- Live-Modellkatalog einschließlich aller aktuell angebotenen Free-Modelle:
  Filter-/Mock-Tests sind vorhanden; der Live-Nachweis hier nutzt `kilo-auto/free`
  im Offline-Katalogfallback und beweist nicht den gesamten Live-Katalogpicker.
- Der Player wird im nativen Tool-/Export-Test aufgebaut. Der Live-Agententest
  beweist eine genehmigte Dateierstellung, nicht eine ganze frei formulierte
  Player-Erstellung samt sämtlichen Szene-/UndoRedo-Aktionen.
- Die Sperrprüfung beweist den getesteten Eingabepfad, nicht jede denkbare
  OS-Eingabe oder externe Dateiveränderung. Windows hat Desktop-/native Tests;
  die oben beschriebenen Live-Interaktionen liefen unter Linux.
- Linux-Pakete wurden ohne externe Netzwerkschnittstelle geprüft. Windows war
  profilisoliert, nicht per Betriebssystem vollständig vom Netzwerk getrennt.
- CI verwendet auf Windows einen gepinnten Software-Vulkan-Treiber. Diese
  Hilfsbibliotheken werden **nicht** ins Release-Paket aufgenommen. Andere GPUs,
  Bildschirmgrößen und Skalierungen sind nicht pauschal zertifiziert.
- C# und macOS-Signierung gehören nicht zum vereinbarten Umfang. Gateway-Limits,
  Verfügbarkeit, Modellqualität und mögliche Prompt-Protokollierung bleiben
  externe Grenzen. Keine Geheimnisse in Prompts oder freigegebene Diffs geben.

### Erneuter Veröffentlichungsversuch nach Merge von PR #1

Der Workflow wurde für den aktuellen Arbeitsbranch
`arena/ce0f9b1e-go-game-engine` aktiviert; die Herkunftsprüfung der ursprünglichen
Builds bleibt unverändert. Lauf
[47280651925](https://github.com/LeoGoettlinger/GO.-Game-Engine/actions/runs/47280651925)
bestand Quellstand-/Abnahmeprüfungen, beide Artefakt-Downloads und die
Paketprüfsummenprüfung. Die Release-Erstellung scheiterte erneut mit
`HTTP 403: Resource not accessible by integration` am Releases-Endpunkt.
Dieser Lauf hat keinen Release veröffentlicht; die Veröffentlichung bleibt blockiert.
