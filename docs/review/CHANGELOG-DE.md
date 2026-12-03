# Änderungen am Perkys Binder – NLBinder v.0.1.4 by perkys & edited by KOBiRO

Stand: 18. November 2026, **v0.1.4 mit neuem Wantedsystem und flachem Speed-Katalog**. Die Abschnitte 1 bis 36 dokumentieren die früheren Stände; Abschnitt 37 ergänzt v0.1.4.

Die Grundlage ist der vorhandene Perkys/NLBinder. Die Änderungen erweitern dessen bestehende Oberfläche und verwenden weiterhin die vorhandenen ImGui-Komponenten, Karten, Schalter und Darstellungseinstellungen. Der Ordner KOBiRO_ASI diente als funktionale Referenz für die Overlay-Erweiterung; seine Oberfläche wurde nicht als neue Binder-Oberfläche übernommen.

Dieses Dokument beschreibt die im Bearbeitungsverlauf umgesetzten Änderungen einschließlich späterer Korrekturen. Es rekonstruiert keine ursprüngliche Git-Commitfolge. Maßgeblich für die Prüfung sind der veröffentlichte Quellstand, die zugehörigen Tests und die [Prüfhinweise](PRUEFUNG-DE.md). Die Kurzbezeichnungen r2 und r3 bezeichnen ausgelieferte Arbeitsfassungen, keine behaupteten ursprünglichen Git-Tags.

Als Vergleichsgrundlage wurde das vorhandene ursprüngliche Archiv `NLBinder-master.zip` identifiziert. Sein SHA-256 lautet `a328e78eea63420e9bfe9c084883100177fe0fd9c2d62c4fcaef38c0a44801e9`; der ZIP-Kommentar enthält `92ce21971bee2d166d830e23ad20950f1dc98921`. Ein Import dieses Archivstands und ein anschließender Commit des bearbeiteten Stands erlauben einen echten Dateivergleich. Diese nachträglichen Import-Commits ersetzen keine ursprüngliche Entwicklungshistorie.

## 1. Jobs: Holzfäller und Bauarbeiter

Beide Jobs wurden in die vorhandene Jobregistrierung, Übersicht und Detailansicht eingepflegt. Die eingebettete Registrierung enthält 17 Jobs. Gemeinsame Formate für Joblohn und absoluten Job-Skill werden weiterverwendet. Geldbeträge mit deutschen Tausenderpunkten, beispielsweise `2.940$`, werden berücksichtigt.

Für Holzfäller wurden die belegten Aufgabenformate von Vince Redwood, Baumfäll- und Setzlingsaufgaben sowie zusätzlich gefundenes Holz ergänzt. Für Bauarbeiter lagen in den verwendeten Belegen keine eigenen NPC-/Aufgabentexte vor; die gemeinsamen Lohn- und Skillformate sowie der vorgegebene Skilltree sind unterstützt. Diese Grenze ist in den [Jobhinweisen](../jobs-support.md) ausdrücklich dokumentiert.

### Holzfäller-Skilltree

| Punkte | Freischaltung / Belohnung |
| ---: | --- |
| 50 | 5 Bäume fällen |
| 100 | Holzfäller Skin freischalten |
| 250 | Privatfahrzeug: Bobcat |
| 500 | +10% Lohn |
| 1000 | +25% Lohn |
| 1500 | Job-Achievement freigeschaltet |

### Bauarbeiter-Skilltree

| Punkte | Freischaltung / Belohnung |
| ---: | --- |
| 25 | Großbaustellen werden freigeschaltet |
| 100 | Bauarbeiter Skin freischalten |
| 500 | +10% Lohn |
| 750 | Business: Blueberry Construction |
| 1000 | +25% Lohn |
| 1500 | Job-Achievement freigeschaltet |

Skilltree-Fortschritt und Animation berücksichtigen gespeicherte Skillwerte und manuelle Punktekorrekturen. Die Tabellen zeigen die vorgegebenen Belohnungen an; sie vergeben selbst keine serverseitigen Freischaltungen.

Quellen: [jobs_registry.json](../../res/jobs_registry.json), [JobRegistry.cpp](../../src/JobRegistry.cpp), [JobParser.cpp](../../src/JobParser.cpp), [JobsUI.cpp](../../src/JobsUI.cpp). Tests: [JobRegistryTests.cpp](../../tests/JobRegistryTests.cpp), [JobParserTests.cpp](../../tests/JobParserTests.cpp), [JobAdjustmentTests.cpp](../../tests/JobAdjustmentTests.cpp), [JobsUITests.cpp](../../tests/JobsUITests.cpp).

## 2. Online- und Overlay-Funktionen

### Neue dauerhafte Anzeigen

Ort, Fortbewegungsmittel und Pedslots wurden in den vorhandenen Overlay-Stil integriert. Die Anzeigen verwenden die vorhandenen Spiel-/Spielerdaten und sind einzeln schaltbar und verschiebbar. Bestehende Fraktions-, Gang- und Wanted-Anzeigen bleiben Teil der Oberfläche.

Unter Darstellung heißt das bisher missverständliche gemeinsame Ziel jetzt **Allgemeine Overlays**. Die Beschreibung nennt seinen tatsächlichen Geltungsbereich: eigene Fraktion, Gang-Übersicht, Ort, Fortbewegungsmittel, Pedslots sowie Freunde- und Feinde-Radar. Eigene Gang und Wanted-Liste haben weiterhin ihre eigenen Darstellungseinstellungen.

### Zwei eigenständige Radars

- **Freunde anzeigen** steuert ausschließlich **Freunde-Radar**.
- **Feinde anzeigen** steuert ausschließlich **Feinde-Radar**.
- Beide besitzen eigene Fenster, Inhalte, Anker und gespeicherte Positionen. Sie können gleichzeitig eingeblendet und unabhängig voneinander verschoben werden.
- Bei alten Einstellungen übernimmt das Freunde-Radar die bisherige gemeinsame Position. Das Feinde-Radar beginnt zunächst um 120 Pixel von derselben Bildschirmkante versetzt. Bereits gespeicherte neue Einzelpositionen haben Vorrang.
- Die gemeinsame Verwaltung gespeicherter Spieler heißt **Freunde & Feinde**. Sie erzeugt kein gemeinsames Spieler-Radar mehr.
- Längere Namen und Fraktionsangaben werden bei der Breitenberechnung berücksichtigt; die Anzeigen bleiben an die Bildschirmgröße gebunden.

Gespeicherte Spieler lassen sich über Namen oder aktuelle Spieler-ID hinzufügen. Fraktion, Gang oder Zivilist werden automatisch aus dem vorhandenen Online-Datenbestand zugeordnet. Die manuellen Fraktions-/Notizfelder entfallen. Nicht verfügbare Zugehörigkeiten erscheinen als **Unbekannt**. Das Zeilenformat bleibt beispielsweise:

```text
Freund: Name [Red County Brotherhood] | ID 7
```

**Red County Brotherhood** wurde in die Fraktionszuordnung, Gruppen und relevanten Filter aufgenommen.

### Entfernte Online-Funktionen

Entfernt wurden Entfernungsermittlung und Live-Entfernungsangaben, Online-Watcher, Online-Alarme im Chat, Alarmbanner und Feind-Sound. Alte Einstellungen aktivieren diese entfernten Funktionen nicht wieder.

Die zwischenzeitlich in r2 enthaltene, auf tatsächlich empfangenen `/id`-Antworten beruhende AFK-Anzeige mit 30-Sekunden-Ablauf wurde auf Wunsch vollständig entfernt: kein AFK-Parser, kein AFK-Zwischenspeicher und kein AFK-Zusatz im Radar. Der endgültige r3-Stand enthält diese AFK-Funktion nicht.

### Datenherkunft

Die automatische Online-Zuordnung verwendet lesende HTTP-Abfragen der vorhandenen Nova-Online-Spielerliste unter `https://nova-legacy.de/api/players/online`. Der Online-Datenmanager fragt standardmäßig im Abstand von zehn Sekunden ab und kennzeichnet veraltete beziehungsweise nicht verfügbare Daten. Die bestehende manuelle `/info`-Abfrage verwendet ebenfalls diese API. Die Zustimmung zur Einsicht in ein UCP während der Entwicklung bedeutet nicht, dass der Binder UCP-Anmeldedaten verwendet; diese Online-Funktion benötigt keine UCP-Anmeldung im Plugin.

Die Online-API liefert keine Live-Entfernungen für das Radar. Der Binder sendet für die entfernte AFK-Funktion keine eigenen `/id`-Abfragen.

Quellen: [OnlineOverlayController.h](../../include/OnlineOverlayController.h), [OnlineOverlayController.cpp](../../src/OnlineOverlayController.cpp), [OnlineOverlayRenderer.cpp](../../src/OnlineOverlayRenderer.cpp), [OnlineUI.cpp](../../src/OnlineUI.cpp), [OnlineDataManager.cpp](../../src/OnlineDataManager.cpp), [OnlinePlayerInfoService.cpp](../../src/OnlinePlayerInfoService.cpp), [SettingsManager.cpp](../../src/SettingsManager.cpp). Tests: [OnlineOverlayRendererTests.cpp](../../tests/OnlineOverlayRendererTests.cpp), [OnlineSettingsTests.cpp](../../tests/OnlineSettingsTests.cpp), [OnlineDataManagerTests.cpp](../../tests/OnlineDataManagerTests.cpp).

## 3. Kill- und Todeszähler

Unter **Einstellungen → General** wurde eine Karte **Kill- & Todeszähler** im bestehenden Schalterstil ergänzt. Kills und Tode sind unabhängig aktivierbar. Der Killzähler funktioniert auch bei deaktivierter Schadenstatistik.

Die Erkennung gleicht neue Killfeed-Einträge, empfangene Todesmeldungen und tatsächlich empfangene eigene Server-Statistikstände ab. Bereits vorhandene Killfeed-Zeilen werden beim Aktivieren oder Wiedererscheinen der Anzeige zunächst als Ausgangsstand übernommen und nicht rückwirkend als neue Kills gezählt. Pro Leben wird derselbe Tod nicht durch mehrere Erkennungswege doppelt gezählt. Ein früher als der native Wasted-Zustand eingetroffenes Todesereignis und ein anschließender Respawn werden berücksichtigt; es gibt keine pauschale fünfsekündige Sperre für den nächsten echten Tod.

Eigene Statistikblöcke werden nur mit passendem Spielernamen-Kontext übernommen. Fremde Statistikblöcke oder beliebige Chatzeilen mit Zahlen aktualisieren die eigenen Zähler nicht. Der Kontext läuft ab und wird nach Verwendung verbraucht. Ohne empfangenen Servergesamtstand verwendet der Binder seine gespeicherten und neu erkannten Ereignisse.

Der Binder sendet hierfür **keine versteckten `/stats`- oder `/oldstats`-Befehle**. Eine reine Statistik-Erhöhung enthält keinen sicheren Gegnernamen oder Waffentyp. Werden weder ein geeignetes Ereignis noch neue eigene Statistikstände übermittelt, kann daraus kein zusätzlicher sicherer Kill abgeleitet werden.

Bei aktiviertem Todeszähler erscheint ausschließlich lokal:

```text
[NL-BINDER] Du bist gestorben. Deine aktuelle Tode: 206
```

Die Anzeige des Gesamt-Killstands in der Statistikansicht verwendet den Tracker-Gesamtstand statt einer möglicherweise unvollständigen Summe der Waffenstatistiken.

Quellen: [SAMPBridge.cpp](../../src/SAMPBridge.cpp), [KillTracker.cpp](../../src/KillTracker.cpp), [KillfeedAdapter.cpp](../../src/KillfeedAdapter.cpp), [DeathMessageRPCAdapter.cpp](../../src/DeathMessageRPCAdapter.cpp), [KillTrackerUI.cpp](../../src/KillTrackerUI.cpp), [MainWindowUI.cpp](../../src/MainWindowUI.cpp). Tests: [SAMPBridgeTests.cpp](../../tests/SAMPBridgeTests.cpp), [RegressionTests.cpp](../../tests/RegressionTests.cpp).

## 4. Frei wählbarer Killtext und Variablen

Neben den Zählerschaltern gibt es ein Textfeld für die Nachricht nach einem erkannten eigenen Kill sowie einen Variablenknopf im vorhandenen Stil. Der Text darf einen beliebigen normalen Chattext oder einen Befehl enthalten, beispielsweise `/f`, `/d` oder `/r`. Der Kanal ist nicht auf `/f` festgelegt. Ein leeres Feld sendet nichts. Für das automatische Senden müssen Killzähler und **Kill-Nachricht an Server senden** aktiviert sein.

Die Hilfe im Killzähler und in den Nachrichteneinstellungen verwendet nun denselben überschaubaren Variablenkatalog. Die direkt verfügbaren Variablen bleiben erhalten:

| Variablen | Inhalt |
| --- | --- |
| `{victim}`, `{killer}`, `{weapon}` | Namen und Waffe des Ereignisses; im eigenen Killtext ist der Killer der eigene Spieler |
| `{zone}`, `{ZONE}` | Eigene aktuelle Zone, normal oder in Großbuchstaben |
| `{hp}`, `{weste}` | Eigene aktuelle Lebenspunkte und Weste |
| `{total_kills}`, `{total_deaths}` | Gespeicherte Zählerstände des Binders |
| `{session_kills}`, `{session_deaths}` | Seit Spielstart erfasste Kills beziehungsweise Tode |
| `{kd}`, `{KD}` | Verhältnis aus den gespeicherten Zählerständen; beide Schreibweisen sind unterstützt |

Die geschweiften Klammern gehören zur Variable. Fehlende Namen und Waffenangaben werden als **Unbekannt** ausgegeben. Diese Variablen benötigen keine zusätzlichen Spieler- oder Statistikabfragen.

`{hp}` und `{weste}` lesen die aktuellen Werte des Spieler-Peds. Die frühere Priorisierung alter In-Car-Synchronisationsdaten wurde entfernt, damit nach dem Aussteigen keine alten Fahrzeugwerte erscheinen. Die Textersetzung liest Zonen- und Fahrzeugwerte nur, wenn die Vorlage sie tatsächlich verwendet.

`{carhp}` und `{carname}` wurden aus der Killtext-Hilfe entfernt, bleiben in der Textbelegung verfügbar und funktionieren aus Kompatibilitätsgründen weiterhin in bereits gespeicherten Vorlagen. Servernachrichten entfernen lokale Farbcodes; die bestehende Begrenzung auf 144 Zeichen nach der Ersetzung bleibt erhalten.

Quellen: [MessageVariables.h](../../include/MessageVariables.h), [MessageVariablesUI.h](../../include/MessageVariablesUI.h), [SAMPBridge.cpp](../../src/SAMPBridge.cpp), [MainWindowUI.cpp](../../src/MainWindowUI.cpp), [KillTrackerUI.cpp](../../src/KillTrackerUI.cpp), [ActionExecutor.cpp](../../src/ActionExecutor.cpp). Tests: [SAMPBridgeTests.cpp](../../tests/SAMPBridgeTests.cpp), [SourceContractTests.cpp](../../tests/SourceContractTests.cpp), [RegressionTests.cpp](../../tests/RegressionTests.cpp).

## 5. Tacho und automatischer Motorstart

Der eigene Tacho wurde wieder aktivierbar gemacht. Er verwendet den tatsächlichen lokalen Spieler und Fahrerzustand. Fahrzeugwechsel und Verbindungswechsel setzen die Messung zurück. Geschätzte RPM werden nicht als echte Motordrehzahlmessung ausgegeben; fehlende Kraftstoffwerte werden nicht als vorhandene Messwerte erfunden.

Die vorhandenen Server-Textdraws für **TachoV2** werden während der eigenen Anzeige reversibel beim Zeichnen unterdrückt. Sie werden nicht gelöscht, und ihre eingehenden Aktualisierungen bleiben erhalten. Beim Deaktivieren kann die Serveranzeige wieder gezeichnet werden. Die Tacho-Einstellungen weisen weiterhin darauf hin, auf dem Server TachoV2 auszuwählen.

Der automatische Motorstart erkennt den Wechsel auf den Fahrersitz auch ohne die bisher vorausgesetzte Einstiegsmeldung. Er hält Z kurz und versucht den Start nur begrenzt erneut, solange der Motor aus ist. Ein geöffneter Chat, Dialoge, das Binder-Menü, interaktive Zusatzansichten beziehungsweise ein nicht aktives Spielfenster verhindern die Eingabe. Als Beifahrer wird keine Motortaste ausgelöst.

Quellen: [SpeedometerManager.cpp](../../src/SpeedometerManager.cpp), [SpeedometerUI.cpp](../../src/SpeedometerUI.cpp), [TextDrawAdapter.cpp](../../src/TextDrawAdapter.cpp), [SAMPBridge.cpp](../../src/SAMPBridge.cpp), [Main.cpp](../../src/Main.cpp). Tests: [SpeedometerFocusedTests.cpp](../../tests/SpeedometerFocusedTests.cpp), [SAMPBridgeTests.cpp](../../tests/SAMPBridgeTests.cpp).

## 6. Reconnect

`/reconnect` wurde als lokaler Binder-Befehl ergänzt. Unter General gibt es den Schalter **Benutzt du den Nova Launcher?** sowie optionale Launcher-Pfade. Mit Haken wird Nova gewählt, ohne Haken OpenMP.

Der Binder prüft die Verbindung und den Launcher, schreibt den in der ASI enthaltenen Helfer in seinen Datenordner und startet ihn mit einer Bereitschaftsbestätigung. Erst nach erfolgreicher Vorbereitung und Speicherung der Binder-Daten wird die lokale SA-MP-Beenden-Funktion aufgerufen. Der Helfer wartet auf das tatsächliche Ende des bisherigen Spielprozesses und startet erst danach den Launcher.

Die erste Umsetzung versandte `/q` über den allgemeinen Serverbefehlsweg; dadurch konnte der Helfer auf ein ausbleibendes Spielende warten. In r3 wird stattdessen der lokale Client-Quit-Handler aufgerufen. Dieser kann zunächst zurückkehren und das Beenden asynchron anfordern. Der Binder lässt diesen Ablauf zu. Läuft das Spiel nach acht Sekunden weiterhin, beendet er seinen wartenden Helfer, meldet den Fehlschlag lokal und erlaubt einen neuen Versuch.

OpenMP erhält Serveradresse, Port, Spielernamen und Spielordner als einzeln maskierte Argumente. Es wird keine Shell zur Ausführung dieser Argumente benutzt. Nova wird über den normalen Launcher gestartet. Der Helfer versucht dort per Windows UI Automation ausschließlich den eindeutig gefundenen, aktivierten Knopf **Spiel starten** zu betätigen. Er automatisiert keine Anmeldung, Updates oder Rückfragen. Falls der Knopf nicht verfügbar ist, bleibt ein eigener Spielstart im Launcher erforderlich.

Der Helfer beendet selbst nicht das Spiel. Ein Abbruch des vorbereiteten Ablaufs beendet nur den durch den Binder gestarteten Helfer. Ein ausbleibendes Elternprozessende führt nach begrenzter Wartezeit nicht später unkontrolliert zum Start einer zweiten Spielsitzung.

Quellen: [ReconnectManager.h](../../include/ReconnectManager.h), [ReconnectManager.cpp](../../src/ReconnectManager.cpp), [ReconnectHelper.cpp](../../tools/ReconnectHelper.cpp), [Main.cpp](../../src/Main.cpp), [Keybinder.rc](../../Keybinder.rc). Tests: [ReconnectManagerTests.cpp](../../tests/ReconnectManagerTests.cpp), [ReconnectWorkerFixture.cpp](../../tests/ReconnectWorkerFixture.cpp), [test_reconnect_worker.py](../../tools/test_reconnect_worker.py).

## 7. Hitsound beim Einloggen

Der Lebenswertvergleich berücksichtigt nur den verbundenen, aktiven und gespawnten lokalen SA-MP-Spieler. Ein Login- oder Vorschau-Ped allein reicht nicht mehr aus, um einen Treffer auszulösen. Verbindungsaufbau, Spectating, Klassenauswahl und das Warten auf die Spawn-Antwort setzen die Ausgangswerte zurück. Ein Pedwechsel, ungültige Werte, Respawn und Reconnect setzen sie ebenfalls zurück.

Der erste gültige Wert nach einem solchen Wechsel etabliert den Ausgangsstand. Danach funktionieren echte Treffer ohne zusätzliche mehrsekündige Stummschaltung. Auch ausgehende Hitsounds verwenden die Spielphasenprüfung.

Quellen: [SAMPBridge.cpp](../../src/SAMPBridge.cpp), [IncomingDamageDetector.h](../../include/IncomingDamageDetector.h). Tests: [SAMPBridgeTests.cpp](../../tests/SAMPBridgeTests.cpp), [HitsoundTests.cpp](../../tests/HitsoundTests.cpp).

## 8. Damagelog

Unter **Einstellungen → General → Gameplay** wurde direkt unter **Automatischer Motorstart** der Schalter **Damagelog** ergänzt. Er ist standardmäßig aus, lässt sich unabhängig aktivieren und wird gespeichert. Meldungen erscheinen ausschließlich im eigenen Chat:

```text
[NL-BINDER] Du hast -25 HP Schaden erhalten.
[NL-BINDER] Du hast -12,5 HP Schaden erhalten.
```

Erfasst wird der tatsächlich gemessene Verlust an HP und Weste. Eingehende Trefferereignisse werden auf dem Spielthread mit den Messwerten abgeglichen. Passende einzelne RPC-Ereignisse können auch eine gemeinsame Messwertabnahme in mehrere Schusszeilen aufteilen. RPC und Messung erzeugen nicht zwei Meldungen für denselben Treffer. Ein Trefferereignis ohne gemessenen Verlust erfindet keinen Schaden.

Ohne passende Einzelereignisse wird eine geeignete gemessene Abnahme einmal als Gesamtverlust angezeigt. Weicht der rohe Waffenschaden vom tatsächlich abgezogenen Wert ab, etwa durch Serverregeln oder Overkill, wird kein proportionaler Einzelschaden geschätzt. Der letzte gemessene Treffer vor dem Tod wird einmal berücksichtigt; negative verbleibende HP werden nicht als zusätzlicher Overkill gezählt.

Login, Spawn, Heilung und reine unbestätigte Script-Resets erzeugen keine Trefferzeile. Ein veralteter Umweltschaden-Code kann bei serverseitig angewandtem Schaden nur zusammen mit einem passenden tatsächlichen Combat-Ereignis als Treffer bestätigt werden. Ohne solches Ereignis bleibt Umweltschaden still.

Der Log funktioniert auch bei ausgeschalteten Kill-/Todeszählern, Schadenstatistiken und Hitsounds. Die Schadensbeobachtung wurde dafür von der Statistikaktivierung getrennt. Beim Abschalten werden ausstehende Logeinträge verworfen; erneutes Einschalten erzeugt keine nachträglichen Meldungen für Schaden aus der ausgeschalteten Phase. Der RPC-Callback reiht nur Daten ein und schreibt nicht unmittelbar in den Chat.

Grenze: Liefert ein Server ausschließlich eine Änderung der Lebenspunkte ohne brauchbares Combat-Ereignis, ist diese nicht sicher von einem Script-Reset unterscheidbar. Bei mehreren Treffern zwischen zwei Messungen ohne passende Einzelereignisse kann nur die gemessene Summe ausgegeben werden.

Quellen: [IncomingDamageDetector.h](../../include/IncomingDamageDetector.h), [SAMPBridge.h](../../include/SAMPBridge.h), [SAMPBridge.cpp](../../src/SAMPBridge.cpp), [DamageRPCAdapter.cpp](../../src/DamageRPCAdapter.cpp), [MainWindowUI.cpp](../../src/MainWindowUI.cpp), [SettingsManager.cpp](../../src/SettingsManager.cpp). Tests: [SAMPBridgeTests.cpp](../../tests/SAMPBridgeTests.cpp), [RegressionTests.cpp](../../tests/RegressionTests.cpp), [SourceContractTests.cpp](../../tests/SourceContractTests.cpp).

## 9. Kennzeichnung, Einstellungen und Build

- Die Menükennzeichnung wurde auf **NLBinder v.0.1.1 by KOBiRO** geändert. Die ursprüngliche Perkys-Grundlage wird in der Dokumentation beibehalten.
- Neue Schalter, Launcher-Auswahl und getrennte Radarpositionen werden mit den vorhandenen Einstellungen gespeichert. Alte Radarpositionen werden migriert; alte entfernte Radar-/Alarmoptionen werden nicht reaktiviert.
- Die Win32-Buildskripte finden Visual Studio Build Tools über `vswhere`, auch bei einer abweichenden Installation. Fehlende Plugin-SDK-Bibliotheken können aus den beigefügten Quellen gebaut werden.
- Die verwendeten Plugin-SDK- und RakHook-Quellen wurden mit den [dokumentierten Revisionen](../build-dependencies.md) wiederhergestellt. Das bestehende RakHook-API wird beibehalten.
- Der Reconnect-Helfer wird aus Quellcode gebaut und als Ressource in die ASI eingebettet. Er muss nicht separat verteilt werden.
- Tests verwenden einen eigenen temporären Datenbereich und bearbeiten keine echte Binder-Konfiguration.

Quellen: [Keybinder.vcxproj](../../Keybinder.vcxproj), [setup_msvc.bat](../../tools/setup_msvc.bat), [build_plugin_sdk.bat](../../tools/build_plugin_sdk.bat), [build_release.bat](../../tools/build_release.bat), [build_reconnect_helper.bat](../../tools/build_reconnect_helper.bat), [run_tests.bat](../../tools/run_tests.bat), [PersistentPaths.cpp](../../src/PersistentPaths.cpp).

Die automatisierten Tests und der Release-Build der ausgelieferten Fassung waren erfolgreich. Der Reconnect-Helfer wurde zusätzlich mit eigenen harmlosen Testprozessen geprüft. **Es wurde kein echter Ingame-Test mit der konkreten Server- und Launcher-Version durchgeführt.** Details und die eindeutige ASI-Prüfsumme stehen in [PRUEFUNG-DE.md](PRUEFUNG-DE.md).

## 10. Nachtrag r4 – 25. Oktober 2026

Die Abschnitte 1 bis 9 halten den veröffentlichten r3-Stand fest. Dieser
Nachtrag beschreibt die darauf folgenden Korrekturen und ersetzt für die
betroffenen Funktionen die damaligen r3-Aussagen. Die ausführliche
[r4-Bedienungsbeschreibung](../NLBinder-0.1.1-r4-DE.md) gehört zum neuen Stand;
eine neue endgültige ASI-Prüfsumme und neue Testergebnisse werden mit dessen
Buildnachweisen dokumentiert.

### Damagelog nach dem AHK-Prinzip

Der Damagelog benötigt keine eingehende Schadens-RPC mehr. HP und Weste werden
getrennt mit der vorigen gültigen Probe verglichen. Sinkt mindestens einer der
Werte um mindestens 1 HP, erscheint der gemessene Verlust unmittelbar nach der
Probe mit einer Nachkommastelle im eigenen Chat. Die Typen heißen **HP Schaden**,
**Weste getroffen** und **Weste + HP Schaden**.

Serverseitige SetHealth-/SetArmour-Abnahmen und Umweltschaden einschließlich Fallschaden werden während
des Spiels mit erfasst. Die Script-/Umweltschaden-Unterdrückung des Hitsounds
blockiert den Log nicht mehr. Gleichzeitige Heilung eines Werts vermindert den
gemessenen Schaden am anderen Wert nicht. Login-/Spawn-/Pedwechsel und erneutes
Einschalten setzen die Ausgangswerte zurück. Bei mehreren Treffern zwischen
zwei Proben wird nur die gemessene Summe ausgegeben; es gibt keine Behauptung
einer garantierten einzelnen Zeile pro Schuss. Die Ausgabe bleibt lokal.

Quellen: [SAMPBridge.cpp](../../src/SAMPBridge.cpp),
[IncomingDamageDetector.h](../../include/IncomingDamageDetector.h).
Tests: [SAMPBridgeTests.cpp](../../tests/SAMPBridgeTests.cpp).

### Getrennte Ortswerte und bereinigte Variablen

Die angebotenen Ortsvariablen heißen **`{city}`** für Stadt/übergeordnetes
Gebiet und **`{bezirk}`** für den aktuellen Bezirk, beispielsweise Los Santos
und Market. Die Daten werden lokal aus den GTA-Zonen gelesen. Großgeschriebene
Doppelungen sowie die unzuverlässigen Ereignisfelder `victim`, `killer` und
`weapon` werden nicht mehr angeboten. Standardtexte verwenden die bereinigten
Orts-/Zählerwerte; vorhandene alte Vorlagen bleiben lesbar.

Quellen: [MessageVariables.h](../../include/MessageVariables.h),
[MessageVariablesUI.h](../../include/MessageVariablesUI.h),
[ActionExecutor.cpp](../../src/ActionExecutor.cpp),
[SAMPBridge.cpp](../../src/SAMPBridge.cpp),
[KillTrackerUI.cpp](../../src/KillTrackerUI.cpp).

### Killtext ohne echten Kill testen

Unter General / Kill- & Todeszähler wurde **Kill simulieren** ergänzt. Der
aktuelle Text wird mit den aktuellen Variablenwerten expandiert und tatsächlich
gesendet. Normaler Chat erhält `[Testkill]` am Anfang; bei Slash-Befehlen steht
der Befehl weiterhin zuerst: `/f [Testkill] …`, `/r [Testkill] …`,
`/d [Testkill] …`. Ein erster beliebiger Befehlstoken wird auf dieselbe Weise
beibehalten. Der Test erhöht keine Kill-/Todes-/Sitzungszähler und benötigt
keine aktivierte automatische Killnachricht. Leere oder mehrzeilige Texte
werden abgelehnt; die Chatlänge wird begrenzt.

Quellen: [MainWindowUI.cpp](../../src/MainWindowUI.cpp),
[KillMessageTest.h](../../include/KillMessageTest.h),
[SAMPBridge.cpp](../../src/SAMPBridge.cpp).
Tests: [KillMessageTestTests.cpp](../../tests/KillMessageTestTests.cpp).

### Einmalige eigene `/stats`-Synchronisation

Auf ausdrücklichen neuen Benutzerwunsch fragt der Binder nach dem sicheren
Loginzustand einmal `/stats` ab. Das ist eine Änderung gegenüber der zuvor
rein passiven Statistikübernahme. Der Versuch startet im ersten geeigneten
Spielframe ohne zusätzliche feste Wartepause; die Serverantwort bleibt
zeitbestimmend. Offener Chat, Dialog, Cursor oder ein noch nicht spielbereiter
Client blockieren den Start.

Die eigene automatisch angeforderte Nova-Chatstatistik wird beim Anzeigen
unterdrückt, während der Parser die normalisierten Zeilen weiterhin erhält.
Leere Zeilen durchlaufen ebenfalls den Sichtbarkeitsfilter. Eine identifizierte
eigene Statistik-Messagebox kann nach dem Lesen geschlossen werden. Andere
Dialoge, fremde Statistikblöcke und normale Chatzeilen werden nicht pauschal
versteckt oder geschlossen.

Der lokale Cache umfasst empfangene Kills/Tode, Bargeld/Kontostand und einen
gegebenenfalls gelieferten Gesamtvermögenswert sowie Level/XP/Levelziel, Gold,
Eventcoins, Wantedpunkte und die Zeit bis zum Zahltag. Ohne eigenen
Gesamtvermögenswert kann Bargeld plus Kontostand als verfügbare Summe dienen.
Nicht gelieferte Zusatzwerte werden nicht erfunden. Die ersten Gesamtzähler
sind ein Ausgangsstand und kein neuer Kill oder Tod.

Nach erfolgreicher Übernahme und lokaler Speicherung meldet der Binder
`[NL-BINDER] Synchronisation abgeschlossen.`. Nachfolgende Zeilen desselben
Blocks können den Cache bis zum Footer beziehungsweise innerhalb von drei
Sekunden ergänzen. Nach acht Sekunden ohne vollständige Antwort erscheint
stattdessen ein lokaler Fehlerhinweis; es gibt weder eine Erfolgsmeldung ohne
Daten noch wiederholten automatischen Abfragespam. Persönliche Cachewerte
bleiben in der lokalen Konfiguration und gehören nicht in GitHub.

Quellen: [StartupStatsSync.cpp](../../src/StartupStatsSync.cpp),
[SAMPBridge.h](../../include/SAMPBridge.h),
[ServerStatsSnapshot.h](../../include/ServerStatsSnapshot.h),
[JobChatAdapter.cpp](../../src/JobChatAdapter.cpp),
[SettingsManager.cpp](../../src/SettingsManager.cpp), [Main.cpp](../../src/Main.cpp).
Tests: [ServerStatsParserTests.cpp](../../tests/ServerStatsParserTests.cpp),
[SAMPBridgeTests.cpp](../../tests/SAMPBridgeTests.cpp),
[JobChatAdapterTests.cpp](../../tests/JobChatAdapterTests.cpp).

Die r4-Änderungen wurden nicht in einer echten Spielsitzung geprüft. Die
abschließenden automatisierten Tests, der neue Release-Build und die
Veröffentlichung erfolgen mit den zugehörigen r4-Prüfnachweisen; die frühere
r3-Prüfsumme beschreibt weiterhin ausschließlich die frühere Binärdatei.

### Automatischer Motorstart erneut korrigiert

Nach der erneuten Fehlermeldung des Benutzers wurde der automatische Motorstart
überarbeitet. GTA kann beim Einsteigen kurz einen laufenden Motor melden,
bevor der Server ihn ausschaltet. Die Entscheidung erfolgt deshalb erst bei
vollständig erkanntem Fahrersitz und nach der bestehenden Wartezeit von
1,5 Sekunden. Ein vorübergehendes EngineOn verwirft den geplanten Start nicht
mehr. Ein alter „Motor Startet“-Chattext zählt nicht als neue Bestätigung;
die begrenzte Wiederholungsphase beginnt erst beim tatsächlichen Tastendruck.
Länger geöffneter Chat oder Binder lassen die Planung nicht vorzeitig ablaufen.
Der Schutz vor Eingaben in Chat, Dialog oder Binder bleibt erhalten.
Die konkrete Änderung und die ergänzten Regressionstests stehen in
[SAMPBridge.cpp](../../src/SAMPBridge.cpp) und
[SAMPBridgeTests.cpp](../../tests/SAMPBridgeTests.cpp).

## 11. Nachtrag r5 – 25. Oktober 2026

### Motor-Taste nur einmal pro Einstieg

Die bisherigen Wiederholungsversuche konnten die Motor-Taste erneut auslösen,
bevor der Server einen laufenden Motor meldete. Da die Taste auf dem Server
ein Umschalter ist, führte das zu Starten, Ausschalten und erneutem Starten.
Der Binder verbraucht den Fahrer-Einstieg jetzt vor dem einen Tastendruck.
Eine ausbleibende oder verzögerte Bestätigung erzeugt keine weiteren Versuche.
Der zusätzliche Planungsweg über RPC 26 sowie die alte Textbestätigung wurden
entfernt.

Die bestehende Einstiegswartezeit von 1,5 Sekunden und die Sperren bei Chat,
Dialog, Binder und fehlendem Fokus bleiben erhalten. Ein bereits laufender
Motor bekommt keinen Druck. Ein späterer manueller Stopp und erneutes
Aktivieren der Option lösen im selben Einstieg keinen automatischen Neustart
aus. Ein echter Ausstieg oder ein anderes Fahrerfahrzeug erlaubt den nächsten
einmaligen Start.

Quellen: [SAMPBridge.cpp](../../src/SAMPBridge.cpp),
[SAMPBridge.h](../../include/SAMPBridge.h).
Tests: [SAMPBridgeTests.cpp](../../tests/SAMPBridgeTests.cpp), einschließlich
dauerhaftem EngineOff ohne Retry, Ausstieg/Wiedereinstieg im selben Fahrzeug,
Optionswechsel ohne Doppelstart und manuellem Motorstopp.

### Vollständige Statistikantwort direkt lesen

Die r4-Synchronisation erkannte die tatsächlich geöffnete Statistik nicht
zuverlässig. Sie beschränkte den Dialogpfad auf Messageboxen, verlangte neben
Kills und Toden auch Bargeld/Kontostand und konnte längere oder anders
formatierte Statistiktexte unvollständig auswerten.

Die Korrektur liest den vollständigen RPC-61-Dialogtext direkt aus der
Serverantwort. Messageboxen, Listen und Tabellen sind unterstützt. Der Parser
berücksichtigt bis zu 128 Zeilen, Farbcodes und Tabulatoren sowie Zähler mit
eckigen Klammern, runden Klammern oder ohne Klammern. Die eigenen Kills und
Tode genügen für die Übernahme. Weitere tatsächlich gelieferte Statistikwerte
werden ergänzt; fehlende Geldwerte verhindern die Zählerübernahme nicht mehr.

Nach dem automatischen eigenen `/stats`-Abruf erfolgen Import und Schließen
der identifizierten Startstatistik im selben Update. Es gibt keine zusätzliche
feste Verzögerung; die echte Serverantwort bleibt notwendig. Die gelesenen
Zähler werden als Ausgangsstand gespeichert und stehen anschließend auch
`{total_kills}`, `{total_deaths}` und **Kill simulieren** zur Verfügung, ohne
einen künstlichen Kill oder Tod zu erzeugen. Erst dann erscheint die lokale
Erfolgsmeldung `[NL-BINDER] Synchronisation abgeschlossen.`.

Nach einem Timeout kann ein eigener manueller `/stats`-Aufruf noch
nachsynchronisieren. Es gibt keine automatische Abfrageschleife. Nach bereits
abgeschlossener Start-Synchronisation bleiben spätere manuell geöffnete eigene
Statistiken sichtbar und aktualisieren empfangene Werte. Fremde Statistiken
und andere Dialoge werden nicht pauschal geschlossen oder übernommen.

Quellen: [StartupStatsSync.cpp](../../src/StartupStatsSync.cpp),
[ServerStatsSnapshot.h](../../include/ServerStatsSnapshot.h),
[StatsDialogRPCAdapter.cpp](../../src/StatsDialogRPCAdapter.cpp),
[SettingsManager.cpp](../../src/SettingsManager.cpp).
Tests: [StartupStatsSyncTests.cpp](../../tests/StartupStatsSyncTests.cpp),
[ServerStatsParserTests.cpp](../../tests/ServerStatsParserTests.cpp),
[StatsDialogRPCAdapterTests.cpp](../../tests/StatsDialogRPCAdapterTests.cpp).

Die endgültige r5-ASI, Prüfsumme und die zugehörigen Prüfnachweise stehen im
[r5-Paket](../../dist/NLBinder-0.1.1-r5/BUILD-INFO.txt). Die früheren r4-Werte
gelten weiterhin ausschließlich für die frühere Binärdatei. Ein echter
Ingame-Test auf dem konkreten Server steht aus.

## 12. Nachtrag r6 – 25. Oktober 2026

### Eigenen Statistik-Titel mit `»` korrekt zuordnen

Das tatsächliche Statistikfenster verwendet einen Titel im Format
`Statistiken » Spielername`. Die bisherige Titelbereinigung entfernte das
Unicode-Trennzeichen `»` vor dem Namen nicht. Der anschließende Namensvergleich
konnte deshalb die eigene Statistik als fremd abweisen, obwohl im Inhalt der
richtige Name sowie Kills und Tode standen. Der Import blieb aus, das Fenster
blieb geöffnet und der automatische Versuch endete im Timeout.

Die Titelbereinigung trennt den Namen jetzt korrekt vom Statistikpräfix.
Die Prüfung auf eine fremde Spieleridentität bleibt erhalten. Nach Erkennung
der eigenen Antwort werden die Gesamtzähler übernommen und die eigene
Startstatistik im selben Update geschlossen. Der importierte Stand steht
anschließend auch den Textvariablen und **Kill simulieren** zur Verfügung.
Eine zusätzliche feste Verzögerung wird nicht eingefügt; die Serverantwort
bleibt erforderlich.

### Vollständigen komprimierten Dialogpfad prüfen

Ein Regressionstest bildet das beobachtete Format mit erfundenem Namen und
erfundenen Statistikwerten nach. Er führt die komprimierte RPC-61-Nachricht
durch Dekodierung, Identitätsprüfung, Parser, Zählerübernahme und eigenen
Dialogabschluss bis zum Testkill mit dem importierten Gesamtstand. Weitere
Prüfungen grenzen fremde Spielernamen ab. Persönliche Screenshots und die
ursprünglichen Statistikwerte gehören nicht zur Veröffentlichung.

Quellen: [ServerStatsSnapshot.h](../../include/ServerStatsSnapshot.h),
[StartupStatsSync.cpp](../../src/StartupStatsSync.cpp),
[StatsDialogRPCAdapter.cpp](../../src/StatsDialogRPCAdapter.cpp).
Tests: [ServerStatsParserTests.cpp](../../tests/ServerStatsParserTests.cpp),
[StartupStatsSyncTests.cpp](../../tests/StartupStatsSyncTests.cpp),
[StatsDialogRPCAdapterTests.cpp](../../tests/StatsDialogRPCAdapterTests.cpp).

Der einmalige Motorstart aus r5 bleibt unverändert. Frühere Job-, Overlay-,
Zähler-, Damagelog-, Tacho- und Reconnect-Anpassungen sind weiterhin enthalten.
Die endgültige r6-ASI und deren eigene Prüfnachweise werden im
[r6-Paket](../../dist/NLBinder-0.1.1-r6/BUILD-INFO.txt) bereitgestellt. Frühere
r5-Prüfwerte gelten ausschließlich für die damalige ASI. Ein echter
Ingame-Test mit dem konkreten Server und Launcher steht aus.


## 13. Nachtrag r7 – 25. Oktober 2026

### Eigene Waffenicons im bisherigen Mods-Stil

Neben Hud wurde unter Mods **Waffenicons** ergänzt. Der Binder legt unter
`Dokumente/GTA San Andreas User Files/NLBinder/Waffenicons/` 43 Waffenunterordner
an. **Waffenicons-Ordner öffnen** verwendet den tatsächlichen Windows-
Dokumente-Pfad einschließlich einer möglichen OneDrive-Umleitung. Pro Waffe können mehrere
PNGs abgelegt und als Vorschau ausgewählt werden. Die globale Aktivierung,
einzelne Waffen und die jeweilige Bildauswahl werden gespeichert. Ohne eigene
Auswahl dient die erste PNG nach Dateinamen als automatische Auswahl; die
Originaldarstellung kann je Waffe wiederhergestellt werden. Fist bleibt im
vorhandenen Hud-Bereich.

Die lokale HUD-Ersetzung verwendet die bestehende Zeichengeometrie und
überschreibt keine Spielarchive. Fehlende oder ungültige PNGs behalten die
Originaldarstellung. Pfade werden auf die jeweilige Waffen-Unterbibliothek
begrenzt; ungültige explizite Konfigurationen schalten die jeweilige Ersetzung
ab. Das Paket enthält nur die Ordnerstruktur und Hinweise, keine persönlichen
oder fremden Iconbilder.

Quellen: [WeaponIconCatalog.h](../../include/WeaponIconCatalog.h),
[WeaponIconManager.cpp](../../src/WeaponIconManager.cpp),
[WeaponIconsUI.cpp](../../src/WeaponIconsUI.cpp),
[SettingsManager.cpp](../../src/SettingsManager.cpp),
[MainWindowUI.cpp](../../src/MainWindowUI.cpp).
Tests: [WeaponIconManagerTests.cpp](../../tests/WeaponIconManagerTests.cpp),
[WeaponIconSettingsTests.cpp](../../tests/WeaponIconSettingsTests.cpp).

### Wanted-Dialogfolge über `/speed ID`

Der Befehl startet `/su` und wählt anhand der gezeigten Titel und Zeilentexte
**Ordnungswidrigkeit**, dann **Geschwindigkeitsüberschreitung ab 20km/h**.
Im passenden Eingabefenster wird dieselbe Spieler-ID verwendet. Nach der
zusätzlichen ausdrücklichen Benutzeranweisung wird **Vergeben** einmal
bestätigt; die gezeigte Straftat umfasst 15 Wantedpunkte. Der Ablauf misst
keine Geschwindigkeit und stellt keine automatische Verstoßfeststellung dar.

Die Zustandsfolge begrenzt den Vorgang auf die passenden Dialoge und genau
eine finale Absendung. Ungültige IDs, ein laufender Vorgang, fremde Dialoge,
Abbruch, Timeout und Verbindungswechsel werden berücksichtigt.
Quellen: [SpeedTicketFlow.h](../../include/SpeedTicketFlow.h),
[SpeedTicketFlow.cpp](../../src/SpeedTicketFlow.cpp),
[SAMPBridge.cpp](../../src/SAMPBridge.cpp), [Main.cpp](../../src/Main.cpp).
Tests: [SpeedTicketFlowTests.cpp](../../tests/SpeedTicketFlowTests.cpp).

### Vorhandene Job-Skillpunkte nach der Statistik übernehmen

Die Start-Synchronisation wird nach `/stats` um `/jobskills` ergänzt.
Vorhandene Punktestände bekannter Jobs werden als absolute Ausgangswerte
übernommen und im Job-Feed sichtbar. Sie werden nicht als neue Einkünfte oder
neu verdiente Punkte aufgezeichnet. Gleiche wiederholt gelieferte Stände
verursachen keinen zusätzlichen Verdienst. Unbekannte oder mehrdeutige
Jobnamen werden nicht stillschweigend einem anderen Job zugeordnet.
Quellen: [JobSkillsSnapshot.h](../../include/JobSkillsSnapshot.h),
[JobTracker.cpp](../../src/JobTracker.cpp),
[StartupStatsSync.cpp](../../src/StartupStatsSync.cpp).
Tests: [JobSkillsSnapshotTests.cpp](../../tests/JobSkillsSnapshotTests.cpp).

### Bestätigten Addon-Motorstart berücksichtigen

Zusätzlich zur Begrenzung auf einen Motor-Tastendruck pro Einstieg wird eine
bestätigte serverseitige Addon-Motorstartmeldung berücksichtigt. Hat das
Addon den Start bereits bestätigt, darf der Binder keinen weiteren Toggle
nachschieben. Chat-, Dialog- und Binder-Eingaben bleiben geschützt.
Quelle und Tests: [SAMPBridge.cpp](../../src/SAMPBridge.cpp),
[SAMPBridgeTests.cpp](../../tests/SAMPBridgeTests.cpp).

Die endgültigen automatisierten Ergebnisse, ASI-Prüfsumme und Paketgleichheit
gehören zu den r7-Paketnachweisen. Frühere Hashwerte bleiben ausschließlich den
älteren ASIs zugeordnet; ein echter Ingame-Test auf dem Server steht aus.


## 14. Nachtrag r8 – 27. Oktober 2026

### Eigene Interface-Kategorie und getrennte HUD-Einstellungen

Unter Mods wurde **Interface** direkt neben Waffenicons ergänzt. Die
vorhandene Preset-Verwaltung ist dort eingeordnet. Leben, Rüstung, Atemluft,
Geld, Uhrzeit, Waffenicon, Munition, Wanted-Sterne, Fahrzeugname, Gebietsname
und Minimap erhalten jeweils eigene Positions- und Farboptionen. Ohne
aktivierte eigene Farbe bleibt die jeweilige native Farbe erhalten. Die
Position wird als auflösungsunabhängiger Versatz vom nativen GTA-Standort
gespeichert. Position und Farbe lassen sich getrennt zurücksetzen.

Der Binder verwendet weiterhin seine bisherigen Karten, Schalter und
Farbauswahl. Die mitgelieferte historische InterfaceEditor-INI ist nur eine
Funktionsvorlage; deren feste Koordinaten und Speicheränderungen werden
nicht pauschal installiert.

### Mit der Maus verschieben und mit Esc speichern

Die Verschieben-Funktion wird für ein bestimmtes Element gestartet. Das
Menü wird ausgeblendet und ein Griffrahmen mit Hinweis eingeblendet. Die
Maus verschiebt das ausgewählte Element; Esc beendet den Modus und speichert
den aktiven Preset-Stand. Andere Elemente behalten ihre eigenen Positionen
und Farben. Die Eingaben im Verschiebemodus werden vom Spiel abgeschirmt,
wie beim bestehenden Overlay-Verschieben.

### Native Zeichnung und bestehende Mods

Die Änderungen betreffen das lokale native GTA-HUD. Der Original-Zeichenpfad
bleibt Grundlage; die vorhandene Waffenicon-Auswahl arbeitet weiterhin mit
dem Interface-Editor zusammen. Farben werden für den jeweiligen Zeichen-
bereich angewendet, ohne die gemeinsame HUD-Farbpalette dauerhaft für
andere Elemente zu verändern. Eigene Server-Textdraws, Datum und sonstige
Serveranzeigen gehören nicht zu diesem nativen GTA-Editor.

Quellen: [InterfaceLayout.h](../../include/InterfaceLayout.h),
[NativeHudEditor.cpp](../../src/NativeHudEditor.cpp),
[InterfaceEditor.cpp](../../src/InterfaceEditor.cpp),
[InterfaceEditorUI.cpp](../../src/InterfaceEditorUI.cpp),
[SettingsManager.cpp](../../src/SettingsManager.cpp),
[MainWindowUI.cpp](../../src/MainWindowUI.cpp).
Tests: [NativeHudEditorTests.cpp](../../tests/NativeHudEditorTests.cpp),
[InterfaceEditorTests.cpp](../../tests/InterfaceEditorTests.cpp),
[InterfaceLayoutSettingsTests.cpp](../../tests/InterfaceLayoutSettingsTests.cpp).

Die endgültigen automatisierten Ergebnisse und die ASI-Prüfsumme gehören zu
[r8](../../dist/NLBinder-0.1.1-r8/BUILD-INFO.txt). Die ursprünglichen
Urheberhinweise und frühere Prüfstände bleiben erhalten. Ein echter
Ingame-Test mit dem konkreten Server steht aus.


## 15. Nachtrag r9 – 27. Oktober 2026

### Interface auf vier Bereiche reduziert

Im Interface-Editor bleiben Geldanzeige, Waffenicon, Munition und Minimap.
Gebietsname, Fahrzeugname, Wanted-Sterne, Uhrzeit, Atemluft, Rüstung und Leben
wurden aus der Bearbeitung entfernt. Auch früher gespeicherte Interface-
Versätze und Farben dieser sieben Bereiche werden nicht mehr angewendet.
Die normalen Spielanzeigen bleiben vorhanden. Die vier übrigen Bereiche
behalten separate Positions- und Farboptionen sowie die Preset-Verwaltung.

### Mauszeiger im Verschiebemodus freigegeben

Der Interface-Modus blendete das Menü aus, während einzelne Maus-Hooks nur
das sichtbare Menü als Eingabezuständigkeit erkannten. GTA konnte deshalb
weiterhin den Mauszeiger zur Bildschirmmitte zurücksetzen. Interface und
dauerhafte Online-Overlays verwenden jetzt dieselbe gemeinsame Prüfung für
die Mauszuständigkeit. Sie berücksichtigt den aktiven Verschiebemodus auch
bei ausgeblendetem Menü und schützt sowohl die Zeigerposition als auch die
nativen Mauszustände und Mausereignisse. Esc speichert und beendet den Modus.

Quellen: [InterfaceLayout.h](../../include/InterfaceLayout.h),
[NativeHudEditor.cpp](../../src/NativeHudEditor.cpp),
[InterfaceEditor.cpp](../../src/InterfaceEditor.cpp),
[InterfaceEditorUI.cpp](../../src/InterfaceEditorUI.cpp),
[ImGuiOverlay.cpp](../../src/ImGuiOverlay.cpp),
[Main.cpp](../../src/Main.cpp),
[SettingsManager.cpp](../../src/SettingsManager.cpp).
Tests: [NativeHudEditorTests.cpp](../../tests/NativeHudEditorTests.cpp),
[InterfaceEditorTests.cpp](../../tests/InterfaceEditorTests.cpp),
[ImGuiOverlayTests.cpp](../../tests/ImGuiOverlayTests.cpp),
[InterfaceLayoutSettingsTests.cpp](../../tests/InterfaceLayoutSettingsTests.cpp).

Die endgültigen Nachweise gehören zum
[r9-Paket](../../dist/NLBinder-0.1.1-r9/BUILD-INFO.txt). Frühere Prüfstände und
ursprüngliche Urheberhinweise bleiben erhalten. Ein echter Ingame-Test auf
dem konkreten Server steht aus.


## 16. Nachtrag r10 – 29. Oktober 2026

### Nova-Reconnect mit geprüftem Spielstart

Der Reconnect-Helfer führt nach dem beendeten Spiel den normalen Startweg
im ausgewählten Nova Launcher aus. Die Startanforderung wird mit dem
beobachteten Spielstart abgeglichen; ein einzelner erfolgreicher Aufruf des
Launcher-Buttons gilt nicht allein als bestätigter Spielstart. Die
Verarbeitung bleibt an den ausgewählten Launcher und den dazugehörigen
Spielpfad gebunden. Der OpenMP-Weg bleibt enthalten.

### Schneller Motorstart mit erhaltenem Addon-Schutz

Der Binder reagiert beim Erreichen des Fahrersitzes schneller. Es bleibt
bei einem Startversuch pro Einstieg. Ein bereits laufender Motor oder die
bestätigte Meldung des serverseitigen Motorstart-Addons darf keinen zweiten
Tastendruck auslösen. Manuelles Ausschalten nach dem Einstieg löst keinen
weiteren Binder-Start aus.

### Eigene Kills und Tode aus Servermeldungen

Die bestätigten persönlichen Servermeldungen und die öffentlichen
GANGWAR-, REVIERKAMPF-, STREETWAR- und DEATHZONE-Formate ergänzen die
bestehende Ereigniserkennung. Öffentliche Meldungen werden an den Rollen
im Text erkannt: Der eigene Name als Täter bestätigt einen eigenen Kill;
der eigene Name als Opfer in der gesuchten-Verbrecher-Meldung bestätigt
einen eigenen Tod. Ein bloßes Vorkommen des Namens irgendwo im Text reicht
nicht aus. Normale Spielernachrichten sind keine Serverbestätigung.

Mehrere Hinweise auf dasselbe Ereignis werden mit den vorhandenen
Killfeed-, Todes-RPC- und Statistikdaten abgeglichen. Die bestehenden
Einstellungen für Kill-/Todeszählung und Killtext-Ausgabe bleiben wirksam.
Die Friedhofsmeldung dient ebenfalls als eigene Todesbestätigung.
Die Gefängnis-gesprengt-Zeile nennt keinen Täter und bestätigt deshalb nur
einen bereits zugeordneten eigenen Kill; sie vergibt alleine keinen Kill.

Quellen: [ReconnectManager.cpp](../../src/ReconnectManager.cpp),
[ReconnectHelper.cpp](../../tools/ReconnectHelper.cpp),
[SAMPBridge.cpp](../../src/SAMPBridge.cpp),
[CombatChatParser.cpp](../../src/CombatChatParser.cpp).
Tests: [ReconnectManagerTests.cpp](../../tests/ReconnectManagerTests.cpp),
[test_reconnect_worker.py](../../tools/test_reconnect_worker.py),
[SAMPBridgeTests.cpp](../../tests/SAMPBridgeTests.cpp),
[CombatChatParserTests.cpp](../../tests/CombatChatParserTests.cpp),
[CombatChatBridgeTests.cpp](../../tests/CombatChatBridgeTests.cpp).

### Manuelle Textvariable für Binds

`{input}` öffnet beim Auslösen eines Tasten- oder Befehlsbinds den normalen
Ingame-Chat mit einer lokalen Eingabeaufforderung. Enter übernimmt den Text
für alle `{input}`-Stellen dieses Aufrufs; Esc bricht ab. Die Ausführung
wartet vor der ersten Aktion. Die Antwort wird lokal abgefangen, bevor
SA-MP sie als Nachricht oder Befehl weitergeben kann. Beim nächsten Aufruf
wird erneut gefragt. Nachrichten mit führendem `/` werden als Befehl
gesendet, damit beispielsweise `/News In {input} befindet sich ein Blitzer.`
nach Eingabe von `BSN` direkt den gewünschten News-Befehl ausführt.

Die Variable steht nur in der Hilfe für Textbindungen direkt unter `{kd}`.
Quellen: [ActionExecutor.cpp](../../src/ActionExecutor.cpp),
[MessageVariables.h](../../include/MessageVariables.h),
[SAMPBridge.cpp](../../src/SAMPBridge.cpp).
Tests: [ActionExecutorTests.cpp](../../tests/ActionExecutorTests.cpp),
[SAMPBridgeTests.cpp](../../tests/SAMPBridgeTests.cpp).

Die endgültigen Nachweise gehören zum
[r10-Paket](../../dist/NLBinder-0.1.1-r10/BUILD-INFO.txt). Frühere Prüfstände
und ursprüngliche Urheberhinweise bleiben erhalten. Ein echter Ingame-Test
mit dem konkreten Server und dem installierten Nova Launcher steht aus.

## 17. Nachtrag r11 – 29. Oktober 2026

### Aktuellen Spielstand manuell synchronisieren

Unter **Einstellungen**, direkt unter der **Tacho**-Tabelle, ergänzt der
Button **Aktuellen Spielstand synchronisieren** den vorhandenen Abruf beim
Einloggen. Er liest erneut die eigenen `/stats` und anschließend
`/jobskills` ein. Die empfangenen Gesamtwerte und Job-Skillpunkte werden
in die vorhandenen Anzeigen und Textvariablen übernommen und gespeichert.
Die Sitzungserfassung wird dadurch nicht als neuer Kill oder Tod ausgelöst.

Nach erfolgreichem Lesen und Speichern beider Antworten erscheint lokal:

`[NL-BINDER] Du hast deinen Spielestand manuell synchronisiert. Deine Werte sind jetzt im aktuellsten Stand.`

Ein bereits laufender Abruf wird nicht doppelt gestartet. Fremde oder
unpassende Antworten ersetzen keine eigenen Daten. Fehlende Antworten
führen zu einer Fehlermeldung und nicht zu einer Erfolgsmeldung. Die
automatische Synchronisation beim Einloggen bleibt enthalten.

Quellen: [StartupStatsSync.cpp](../../src/StartupStatsSync.cpp),
[JobSkillsSync.cpp](../../src/JobSkillsSync.cpp),
[MainWindowUI.cpp](../../src/MainWindowUI.cpp),
[SAMPBridge.h](../../include/SAMPBridge.h).
Tests: [StartupStatsSyncTests.cpp](../../tests/StartupStatsSyncTests.cpp).

### Einheitliche lokale Killmeldung

Die eigene lokale Killmeldung verwendet den Text
`[NL-BINDER] Du hast einen Kill gemacht! Aktuell hast du: {kills} Kills.`.
`{kills}` wird durch den aktuellen Gesamt-Killstand ersetzt. Der lokale
Hinweis wiederholt damit nicht den frei gewählten Server-Killbind; der
Servertext und sein Chatkanal bleiben unverändert. Eine einmalige Migration
aktualisiert die gespeicherten lokalen Altvorlagen. Die gemeinsame
Ereigniszuordnung gegen doppelt gezählte Kills bleibt wirksam.

`{kills}` ist in dieser Vorlage ein Alias für den Gesamt-Killzähler. Die
Variablenhilfe erhält keinen zweiten Eintrag für denselben Wert.

### Todeszählung und Damagelog korrigiert

Ein eigener Tod darf nicht zweimal gezählt werden, wenn zuerst die native
Lebenspunkte-Erkennung und danach die Friedhofsmeldung dasselbe Ereignis
bestätigen. Der Abgleich berücksichtigt den laufenden Todes-/Respawn-Ablauf,
damit die zusätzliche Chatbestätigung keinen zweiten Tod hinzufügt.

Explosionen und ungültige Lebenswertübergänge führen nicht mehr zu
unrealistischen Millionen-Schadensmeldungen im Damagelog. Gültige
tatsächliche Schadensänderungen bleiben erfasst. Die Farbe des Damagelog-Präfixes
verwendet jetzt `{33CCFF}` statt `{1E90FF}`.

Beim geprüften Explosionsübergang von 50 HP auf einen internen negativen
Überkillwert werden 50 HP Verlust gemeldet. Auch eine zehn Sekunden später
eintreffende Friedhofsbestätigung zählt denselben Tod nicht erneut.
Nach einem wieder steuerbaren Respawn kann der nächste Tod normal zählen.

Quelle: [SAMPBridge.cpp](../../src/SAMPBridge.cpp),
[IncomingDamageDetector.h](../../include/IncomingDamageDetector.h).
Tests: [SAMPBridgeTests.cpp](../../tests/SAMPBridgeTests.cpp).

### NLBinder.asi und vollständige Quellcode-Kopie

Der Release-Build erzeugt jetzt **NLBinder.asi**. Projekt- und Lösungsdatei
behalten ihre vorhandenen Namen. Beim Austausch ist die frühere
`Keybinder.asi` zu ersetzen; beide Fassungen dürfen nicht gleichzeitig
geladen werden.

Der angeforderte Desktop-Ordner **NLBinder-masterNEW** enthält den
vollständigen Quellcode einschließlich benötigter Abhängigkeiten, die
kompilierte **NLBinder.asi** und **CHANGELOG-GESAMT.txt**. Die Textdatei
führt den gesamten dokumentierten Änderungsverlauf dieses Binders auf.
Persönliche Laufzeitdaten, Zugangsdaten und Compiler-Zwischendateien
gehören nicht in die Quellcode-Weitergabe. Auch das r11-Paket enthält den
gesamten Changelog als TXT.

Quellen: [Keybinder.vcxproj](../../Keybinder.vcxproj),
[package_revision11.ps1](../../tools/package_revision11.ps1),
[Gesamter Changelog als Text](../CHANGELOG-GESAMT.txt).

Die finalen Nachweise gehören zum
[r11-Paket](../../dist/NLBinder-0.1.1-r11/BUILD-INFO.txt). Frühere Stände,
Vergleiche und ursprüngliche Urheberhinweise bleiben erhalten. Ein echter
Ingame-Test auf dem konkreten Server steht aus.


## 18. Nachtrag r12 – 30. Oktober 2026

### Friedhofsmeldung als Todesauslöser entfernt

Die Meldung `Willkommen auf dem Friedhof. Hier verweilst du, bis du entweder
reanimiert wirst oder deine Zeit abläuft.` wird nicht mehr als eigener Tod
ausgewertet. Die zugehörige Erkennung ist aus dem Chatparser entfernt.
Auch wenn die Zeile erst nach einer zwischenzeitlichen nativen Freigabe
des Spielers eintrifft, erhöht sie keinen Todeszähler und erzeugt keine
zusätzliche lokale Todesmeldung. Sie bleibt normal im Serverchat sichtbar.

Die native Erkennung bei 0 HP bleibt enthalten. Ein neuer tatsächlicher
Tod nach Respawn bzw. Wiederbelebung kann weiterhin einmal zählen.
Die bisherigen Killformate und die eigene Opferzuordnung der separaten
gesuchten-Verbrecher-Meldung bleiben erhalten. Der in r11 beschriebene
Ansatz, die Friedhofszeile mit dem Lebenszyklus abzugleichen, wird durch
diese vollständige Entfernung des Chat-Auslösers ersetzt.

### Fallschaden im Damagelog erhalten

Der Damagelog erfasst messbare Lebens-/Westenverluste durch Fallschaden
unabhängig davon, ob der Hitsound Umweltschaden unterdrückt. Auch ein
messbarer Explosionsübergang darf eine normale Schadensmeldung erzeugen;
ein tödlicher Überkill darf dabei nicht als Millionenverlust erscheinen.
Die zuvor verfügbaren gültigen HP-/Westenwerte begrenzen den tatsächlichen
Verlust. Login, Respawn und ein anderer Spieler-Ped bilden weiterhin keine
Schadensereignisse. Das Präfix bleibt `{33CCFF}[NL-BINDER]`.

Kurze unplausible Zwischenwerte desselben Spieler-Peds überschreiben den
letzten gültigen HP-/Westenstand nicht mehr. Der nächste gültige Verlust
kann dadurch weiterhin mit dem vorherigen echten Stand verglichen werden.
Serverseitige HP-/Westenänderungen werden zusätzlich beim Empfang ihrer
Werte verarbeitet, auch zwischen zwei nativen Messungen. Der nachfolgende
native Stand wird damit abgeglichen, damit derselbe Verlust keine zweite
Schadensmeldung erzeugt. Die Tests bilden diese Übergänge nach; ein bestimmtes
Verhalten des laufenden Servers wird damit nicht garantiert.

Quellen: [CombatChatParser.cpp](../../src/CombatChatParser.cpp),
[SAMPBridge.cpp](../../src/SAMPBridge.cpp),
[IncomingDamageDetector.h](../../include/IncomingDamageDetector.h).
Tests: [CombatChatParserTests.cpp](../../tests/CombatChatParserTests.cpp),
[CombatChatBridgeTests.cpp](../../tests/CombatChatBridgeTests.cpp),
[SAMPBridgeTests.cpp](../../tests/SAMPBridgeTests.cpp),
[DamageLogRegressionTests.cpp](../../tests/DamageLogRegressionTests.cpp).

Die Ausgabe heißt weiterhin **NLBinder.asi**. Der aktuelle vollständige
Quellcode und TXT-Changelog werden im Desktop-Ordner **NLBinder-masterNEW**
bereitgestellt. Vorhandene ältere Quellkopien werden vor einer Erneuerung
gesichert. Alle bisherigen Änderungen bleiben im GitHub-Verlauf erreichbar.
Die Paketnachweise gehören zum [r12-Paket](../../dist/NLBinder-0.1.1-r12/BUILD-INFO.txt).
Ein echter Ingame-Test auf dem konkreten Server steht aus.

## 19. Nachtrag r13 – 30. Oktober 2026

### Friedhofsmeldung als maßgebliche Todesquelle

Die eigene Friedhofsmeldung löst wieder die Todeszählung aus. Ein nativer
0-HP-Zustand erhöht den Todeszähler nicht mehr.
Die lokale Todesbenachrichtigung und die Übernahme echter Gesamtstände aus
der eigenen Serverstatistik bleiben erhalten. Diese Umstellung ersetzt die
in r12 dokumentierte Entscheidung, die Friedhofsmeldung zu ignorieren.

Wiederholte Friedhofsbestätigungen innerhalb von fünf Sekunden werden
zusammengefasst. Ein bereits aus der eigenen Statistik übernommener neuer
Gesamtstand wird bestätigt und nicht erneut erhöht. Beispielsweise bleibt
213 → Statistik 214 → Friedhof bei 214. Dies gilt auch für die erste
automatische Synchronisation nach dem Login.

Quellen: [CombatChatParser.cpp](../../src/CombatChatParser.cpp),
[SAMPBridge.cpp](../../src/SAMPBridge.cpp).
Tests: [CombatChatParserTests.cpp](../../tests/CombatChatParserTests.cpp),
[CombatChatBridgeTests.cpp](../../tests/CombatChatBridgeTests.cpp),
[SAMPBridgeTests.cpp](../../tests/SAMPBridgeTests.cpp).

### Echte Fall- und Explosionsereignisse im Damagelog

Der zusätzliche Schadenspfad liest echte eingehende TakeDamage-Ereignisse aus
RPC 115. Das führende Bool `true` bedeutet eingehenden Schaden. Umweltschaden
mit Angreifer 65535 bleibt gültig. Der im Payload enthaltene Betrag wird nicht
nochmals skaliert. Der zusätzliche Pfad gilt für Umwelt-/Explosionsquellen;
ausgehender Schaden wird dadurch nicht als eigener erlittener Treffer geloggt.

Wenn native HP-/Westenwerte unmessbar sind, werden ersatzweise die wirklich
vom Client gesendeten Werte aus Onfoot-, Fahrer- oder Passagier-Sync gelesen
(Pakete 207, 200, 211). Nur die unmessbaren Werte werden ergänzt. Ein Paket
muss zum selben Ped, Modus und gegebenenfalls Fahrzeug gehören und darf
höchstens 500 ms alt sein. Ein geratener Schutzwert-Decoder wird nicht benutzt.

Der Fallback-Betrag ist durch die bekannten verbleibenden HP-/Westenwerte
begrenzt. Fehlen diese, wartet das Ereignis höchstens 1500 ms auf echte
Sync-/Serverdaten; ohne verlässlichen Reststand entsteht keine unbestätigte
Überkillzahl. Tatsächliche Serverwerte aus RPC 14/66 erneuern das Budget auch
dann, wenn der sichtbare Stand gleich bleibt.
Gemessene HP- und Westenanteile werden getrennt zugeordnet. Eine echte
HP-Heilung entfernt alte HP-Zuordnungen in beiden Abgleichsrichtungen, damit
ein neuer Fall nicht stumm bleibt. Eine reine Westenheilung erhält dagegen
die noch ausstehende HP-Zuordnung eines Falls. Das gilt für native und
serverseitig empfangene Heilwerte.

Quellenbezogene Guthaben gleichen die verschiedenen Beobachtungen desselben
Treffers ab. Vorheriger Gewehrschaden kann dadurch keinen gleich hohen Fall
verschlucken. Der Abgleich verfällt erst nach mehr als 750 ms und mehr als
drei tatsächlichen Zwischenpolls; ein einzelner 800-ms-Frame-Stillstand hebt
die Zuordnung nicht sofort auf. Login, Pedwechsel, fehlender Ped und der
Damagelog-Schalter verwerfen alte Zustände. Der Hitsound bleibt getrennt.

Die End-to-End-Suite enthält zwölf bisherige und vierzehn zusätzliche Fälle für
echte RPC-/Syncdaten, beide Beobachtungsreihenfolgen, neue Treffer nach Ablauf
des Abgleichsfensters, Heilungen und die Schutzbedingungen. Die früheren r12-Prüfungen
bleiben historische automatisierte Nachweise; sie belegen keinen erfolgreichen
Live-Test auf dem Server. Das Präfix bleibt `{33CCFF}[NL-BINDER]`.

Quellen: [SAMPBridge.cpp](../../src/SAMPBridge.cpp),
[DamageRPCAdapter.cpp](../../src/DamageRPCAdapter.cpp),
[IncomingDamageDetector.h](../../include/IncomingDamageDetector.h).
Tests: [DamageLogRegressionTests.cpp](../../tests/DamageLogRegressionTests.cpp).

Die Ausgabe heißt weiterhin **NLBinder.asi**. Der vollständige TXT-Changelog
enthält die Abschnitte 1–19. Die spätere Erneuerung des Desktop-Quellordners
**NLBinder-masterNEW** bewahrt die vorhandene r12-Kopie als Sicherung.
Persönliche Laufzeitdaten, Chatlogs, Konfigurationen und Zugangsdaten werden
nicht veröffentlicht. Ältere GitHub-Stände und ursprüngliche Urheberhinweise
bleiben erhalten. Die finalen Nachweise gehören zum
[r13-Paket](../../dist/NLBinder-0.1.1-r13/BUILD-INFO.txt).
Ein echter Ingame-Test auf dem konkreten Server steht aus.

## 20. Nachtrag r14 – 30. Oktober 2026

### Todeszählung am echten Lebenszyklus ausrichten

Der Binder bestätigt zunächst eine eigene lebendige Spielphase: derselbe
Spieler muss gespawnt, steuerbar und mit positiven gültigen Lebenswerten
mindestens 750 ms über drei Messungen beobachtet werden. Erst danach kann
ein Übergang zu 0 bzw. negativen nativen HP, GTA-DIE/DEAD oder SA-MP-Wasted
einen Tod zählen. Ein positiver Schutzwert oder ein hoher Schadensbetrag
allein gilt nicht als Tod.

Zusätzlich wird die echte eigene Client-Todesmeldung ausgewertet.
Für den unterstützten DL-R1-Client wurde der Weg von
CLocalPlayer::WastedNotification (RVA 0x5660) zu RPC 53 mit
reason:uint8 und killer:uint16 lokal geprüft. Der Hook liest und
restauriert den Datenstrom und lässt die Meldung unverändert passieren.
Er erfasst nur eine zuvor bestätigte eigene Spielphase; die Zählung und
lokale Ausgabe erfolgen im Spielthread. Dadurch bleibt eine Todesmeldung
erhalten, wenn der nächste Messdurchlauf bereits einen neuen Friedhofs-Ped
oder wieder positive HP vorfindet. Ein Verbindungs- oder Accountwechsel
verwirft alte ausstehende Meldungen.

Login, Relog und ein bereits toter Spieler beginnen als Ausgangslage ohne
zusätzlichen Tod und ohne neue lokale Todesmeldung. Friedhofs-Chat ist
vollständig als Zählquelle entfernt. Kurze gesund aussehende Zwischenphasen
geben die Zählung nicht wieder frei; dafür ist erneut die bestätigte,
steuerbare lebendige Spielphase erforderlich. Wiederholte native Signale
des gleichen Todes erzeugen nur einen Eintrag.

Die eigene Statistik bleibt die Quelle der absoluten Gesamtstände.
Ein Login-Import erzeugt kein künstliches Todesereignis. Ein zeitnah vor
der nativen Todesbestätigung eingetroffener neuer Serverstand wird mit
dieser Bestätigung abgeglichen, damit der Gesamtstand nicht doppelt steigt.
Die manuelle Statistik-Synchronisation setzt die Lebenssperre nicht zurück.
Einstellungen und lokale Todesmeldung bleiben erhalten.

Quellen: [SAMPBridge.cpp](../../src/SAMPBridge.cpp),
[LocalDeathLifecycle.h](../../include/LocalDeathLifecycle.h),
[CombatChatParser.cpp](../../src/CombatChatParser.cpp).
Tests: [SAMPBridgeTests.cpp](../../tests/SAMPBridgeTests.cpp),
[CombatChatBridgeTests.cpp](../../tests/CombatChatBridgeTests.cpp),
[CombatChatParserTests.cpp](../../tests/CombatChatParserTests.cpp).

### Damagelog und bisherige Funktionen erhalten

Der Damagelog aus r13 bleibt unverändert, einschließlich echter eingehender
TakeDamage-Ereignisse, tatsächlicher Client-Syncwerte nur als Ersatz für
unmessbare native Werte, Restwertbegrenzung, Quellen-/Poolabgleich und
getrennter Hitsound-Verarbeitung. Der r13-Nachtrag bleibt als Beschreibung
dieses unveränderten Verhaltens erhalten. Seine automatisierten Nachweise
behaupten keinen erfolgreichen Live-Test auf dem konkreten Server.

Die Ausgabe heißt weiterhin **NLBinder.asi**. Der vollständige TXT-Changelog
enthält die Abschnitte 1–20. Die spätere Erneuerung des Desktop-Quellordners
**NLBinder-masterNEW** bewahrt die vorhandene r13-Kopie als Sicherung.
Persönliche Laufzeitdaten, Konfigurationen, Chatlogs und Zugangsdaten werden
nicht veröffentlicht. Frühere GitHub-Stände und ursprüngliche Urheberhinweise
bleiben erhalten. Die finalen Nachweise gehören zum
[r14-Paket](../../dist/NLBinder-0.1.1-r14/BUILD-INFO.txt).
Ein echter Ingame-Test auf dem konkreten Server steht aus.

## 21. Nachtrag r15 – 30. Oktober 2026

Die fehlenden Todesmeldungen und falschen Schadensbeträge wurden diesmal
anhand einer lesenden Aufzeichnung im laufenden Spiel untersucht.

- Tatsächliche Ursache: native HP enthalten einen Schutzaufschlag von
  8.000.000. Beim beobachteten Explosionstod blieben die gewöhnlichen
  GTA-/SA-MP-Todesflags unverändert. Die bisherige Auswertung war dafür ungeeignet.
- Neue gemeinsame Dekodierung der nativen HP und entsprechenden serverseitigen
  HP-RPC-Werte. Negative logische HP werden auf null begrenzt; normale und
  erhöhte ungeschützte HP behalten ihren tatsächlichen Wert.
- Geschützte eigene Alive-zu-Dead-Übergänge werden mit einem neuen eigenen
  serverseitigen Todesstand bestätigt. Der absolute Stand wird übernommen;
  Sessioneintrag und lokale Meldung erfolgen einmalig ohne erneutes Addieren.
- Ein sofortiger eigener Statistikabruf und höchstens ein weiterer nach vier
  Sekunden berücksichtigen verzögerte serverseitige Todesverarbeitung.
  Keine zusätzliche Jobskills-Abfrage und keine doppelte Synchronisationsmeldung.
- Friedhofs-Chat bleibt vollständig ohne Todeszählung. Erneutes Einloggen oder
  ein unveränderter Statistikstand erzeugen keinen neuen Todesfall. Die
  Erkennung eines späteren echten Todes benötigt keine dreiminütige Wartezeit.
- Der erste Serverstand bleibt auch bei verzögerter Antwort ein Ausgangswert;
  eine Korrektur alter gespeicherter Werte gilt nicht als neues Todesereignis.
- Damagelog auf tatsächlich beobachtete logische HP-/Westenverluste umgestellt.
  Zusätzliche Rohbeträge aus Schadensmeldungen werden nicht mehr addiert.
  Überkill wird auf vorhandene Restwerte begrenzt; wiederholte negative
  Restwerte erzeugen keine weiteren Schadenszeilen.
- 8-Bit-HP als Ersatz entfernt: Unterlauf konnte minus acht als 248 darstellen
  und anschließend einen erfundenen 248-HP-Verlust erzeugen.
- Fallschaden und Explosionen bleiben über die bereinigten Werte erkennbar.
  Farbe des Damagelog-Präfixes bleibt `{33CCFF}`.
- Tests mit dem anonymisierten echten Explosionsablauf sowie Beschuss,
  Fallschaden, Überkill, verzögerten/einmaligen Statistikantworten, bereits
  importierten Zählern, kaltem Login und erneutem Friedhofseintritt ergänzt.
- Ausgabe weiterhin als `NLBinder.asi`, vollständiger TXT-Changelog und
  Quellordner `NLBinder-masterNEW`; GitHub-Historie wird um r15 ergänzt.

Die lesende Ursachendiagnose lief mit der installierten r14-ASI. Die
automatisierten Wiederholungen dieses Ablaufs prüfen r15. Zusätzlich wurde
die neue r15-ASI im Spiel getestet: Der Nutzer bestätigte genau eine korrekte
Todesmeldung nach einer Explosion und keinen weiteren Tod nach dem Relog im
Friedhof. Der eigene Serverstand erhöhte sich beim Tod um eins und blieb beim
Relog gleich. Beschuss und Fallschaden wurden automatisiert geprüft; separate
Live-Tests dieser beiden Todesursachen werden nicht behauptet.

## 22. Nachtrag r16 – 3. November 2026

- Aktuellsten vom Nutzer bereitgestellten Stand `NLBinder-masterNEW` als
  Grundlage übernommen; frühere Funktionen und Urheberhinweise erhalten.
- Neue vertikale Ausdaueranzeige unter Online → Overlay-Einstellungen →
  Dauerhaft → Spielinformationen direkt unter Pedslots. Liest tatsächliche
  native Reserve, spielseitige Maximalkapazität und gemessene Erholung.
  Bestehenden Move-Modus einschließlich ESC-Speicherung übernommen.
- Akkord-Anteil aus Firmenarbeit für alle bekannten Jobs in die vorhandene
  Verdienst-/Tagesauswertung aufgenommen. Deutsche Tausenderpunkte und
  geprüfte Zahlenbereiche; kein doppelter Parser-Eintrag pro Meldung.
- Lokale GPS-Liste mit maximal 20 benannten Positionen: `/setgps`, `/gpslist`,
  `/delgpsall` und `/gps`. XML-Speicherung, Auswahl, Löschen, roter eigener
  Weltmarker/Kartenpunkt, Interiorprüfung und einmalige lokale Ankunftsmeldung.
  Serverseitige Checkpoints bleiben unabhängig.
- `/forum` öffnet das echte Nova-Forum über Chromium/CEF im Binder.
  Originale Webseite mit HTML/CSS/JavaScript und ursprünglichem Login.
  Getrenntes Cookieprofil, Navigation, Reload, Startseite, Kopieren/Einfügen,
  gespeicherte Fenstergeometrie und optionales Vollbild.
- Chromium als separaten x64-Prozess mit unverändertem offiziellen Sandbox-
  Bootstrap umgesetzt. x86-ASI zeigt das echte Offscreen-Bild per DirectX 9.
  Tastatur-/Mausübernahme und Rückgabe in die vorhandene Eingabeverwaltung
  integriert; Browser-Job verhindert übrig gebliebene Kindprozesse.
- Keine Passwort-/Cookieauswertung durch den Binder, keine Eingabeprotokolle,
  keine Login-/Captcha-Umgehung; externe Hauptnavigation und Downloads begrenzt.
- Offizielles CEF-SDK fixiert, Prüfsummen/Buildskripte und erforderliche
  Browser-Runtime dokumentiert. Vollständiges Paket enthält die zusätzlichen
  Runtime-Dateien; die große Runtime wird über das GitHub-Release ausgeliefert.
- Automatisierte Regressionen und echte anonyme CEF-Offscreen-/Native-IPC-Tests
  ergänzt. Kein automatischer Login, Beitrag oder Versand privater Nachrichten.
  Ein Live-Test der neuen Funktionen in einer GTA-Sitzung wird nicht behauptet.

- `/speed` akzeptiert zusätzlich vollständige Spielernamen und eindeutige Namensteile ab drei Zeichen. Exakte Namen haben Vorrang; mehrdeutige Eingaben vergeben keine Wanteds.

## 23. Nachtrag r17 – 3. November 2026

- Browserordner automatisch unter Dokumente/GTA San Andreas User Files/NLBinder
  angelegt. Nur NLBinder.asi muss weitergegeben werden.
- Eingebetteter Installer richtet beim ersten `/forum` die echte Chromium-
  Runtime im Hintergrund ein. Passende r16-Dateien werden ohne Download
  übernommen; sonst einmaliger HTTPS-Download aus dem eigenen GitHub-Release.
- Downloadquelle, Archivgröße und SHA-256 festgelegt. Jede entpackte Datei
  zusätzlich gegen das eingebettete Manifest geprüft. ZIP-Pfade, doppelte
  Einträge, Verknüpfungen und fremde Dateien werden abgelehnt.
- Fortschrittsfenster, Abbruch, erneuter Versuch und Reparatur ergänzt.
  Installation zunächst separat vorbereitet und erst vollständig aktiviert.
  Vorherige beschädigte Runtime bleibt bei Reparatur als Sicherung erhalten.
- Keine Python-/PowerShell-/Entpackerinstallation beim Nutzer nötig. Separater
  nativer Helfer mit asInvoker-Manifest; keine UAC-Abfrage. Chromium weiterhin
  als eigener x64-Prozess mit aktivierter Sandbox und eigenem Cookieprofil.
- Wiederöffnen des Forums abgesichert: vollständiges Ende der eigenen
  Prozessgruppe abwarten, erneuten Aufruf vormerken und Wartezustand anzeigen.
  Auch schnelles Wiederöffnen und Schließen während des Starts geprüft.
- GPS-Ziel am eigenen Standort bleibt sichtbar, bis der Zielbereich verlassen
  und erneut betreten wird. Bisherige sofortige Entfernung dadurch behoben.
- Rote Minimap-Markierung größer und dauerhaft sichtbar konfiguriert.
  Entfernte eigene Blips wiederhergestellt; recycelte Server-Radarslots anhand
  ihrer Generation und Position geschützt. QuickMap-Anzeigeflags korrigiert.
- Neue GPS-/Radar-Regressionsprüfungen, native Installer-Tests mit echtem
  HTTPS-Download und vier echte Forum-Öffnungen desselben anonymen Profils.
  Keine Anmeldung/Beiträge automatisch ausgeführt, kein GTA-Live-Test behauptet.

## 24. Nachtrag r18 – 3. November 2026

- Abhängigkeit der Browser-/GPS-Koordination vom Game-Process-Hook entfernt:
  Installer und Browser laufen über Render/HUD weiter, GPS wird direkt beim
  Navigieren erzeugt und über gerenderte Bilder aktualisiert.
- Installer-Ready als fertigen Dateistand auswerten, ohne auf Prozessende und
  temporäre Dateibereinigung zu warten. Anzeige bis dahin höchstens 99 Prozent.
- Abbrechen beendet den eigenen Installer und räumt den Zustand unmittelbar
  auf. Verlassenen versteckten Zustand beim erneuten `/forum` ebenfalls lösen.
- Fertiges geprüftes Downloadarchiv bei abgebrochenem Entpacken aufheben und
  beim nächsten Versuch ohne erneuten Netzdownload verwenden.
- SHA-256 während des Entpackens statt zusätzlicher kompletter Dateileseläufe.
  Unveränderte geprüfte Dateien anhand Größe/Änderungszeit schnell wiederverwenden.
- Normale native rote GTA-Checkpoint-Erzeugung und Bodenplatzierung verwendet.
  Zielwechsel sofort übernehmen, vorhandene Minimap-/Fremdmarkerprüfung erhalten.
- Bisherige Komponententests erfassten die ausschließliche Game-Process-
  Abhängigkeit nicht. Neue Tests treiben Browser/GPS ausdrücklich über Render.
- Tatsächlichen Installer mit 15 Sekunden verzögertem Ende nach Ready getestet:
  Forum öffnet vor diesem Prozessende. Abbruch und unmittelbarer Retry geprüft.
- Produktiven GPS-Adapter mit GTA-Strukturen und ersetzten Engine-Aufrufen
  isoliert geprüft. Ein Sichttest im laufenden Spiel wird getrennt behandelt.
- ZIP-Bibliotheks-Lizenz zusätzlich in der einzelnen ASI als Ressource sowie
  im Paket mitgeliefert; weiterhin ist kein Browserordner manuell erforderlich.

- Eigenen Checkpoint ausdrücklich für den aktuellen Renderdurchlauf freigeben. GTA setzt beim normalen Anlegen zunächst nur den Belegt-Status; ohne den separaten aktiven Renderstatus bleibt er sonst unsichtbar. Test bildet das echte Verhalten jetzt nach.

- Auf zusätzlichen Nutzerwunsch `/afk` beim Öffnen des Forumfensters und `/back` beim Schließen ergänzt. Übergänge werden einmal ausgewertet, einschließlich ESC, Button, Einrichtungsabbruch und Fehler.

Der Nutzer bestätigte nach Einspielen des vorläufigen r18-Stands, dass der angefragte Forum-/GPS-Test funktioniert. Das ist vom anschließenden Zusatz der expliziten Renderfreigabe und der neuen AFK-/Back-Umschaltung zu unterscheiden. Die Bestätigung wird mit der tatsächlich getesteten ASI-Prüfsumme separat dokumentiert; keine Rohlogs oder privaten Profile werden veröffentlicht.

## 25. Nachtrag r19 – 9. November 2026

- Unter Online → Overlay-Einstellungen → Dauerhaft → Spielinformationen direkt
  unter „Ausdauer anzeigen“ den Schalter „Use Cooldown & Nachwirkung anzeigen“ ergänzt.
- Nur die vollständige eigene Konsum-Aktionszeile anhand des aktuellen lokalen
  Spielernamens auswerten. Fremde Namen, normaler Spielerchat und zitierte Texte
  starten keine Timer. Ecstasy und Ectasy bezeichnen denselben Eintrag.
- Cooldown/Abklingzeit in Sekunden: Kokain 120/120, Heroin 120/60,
  Speed 180/180, Ecstasy 180/60, Cannabis ohne Cooldown/40,
  Adrenalin 45/ohne Abklingzeit und Morphium 45/45.
- Beide Zeiten beginnen parallel bei der Einnahme; unabhängige Drogen können
  gleichzeitig laufen. Monotone Zeit und aufgerundete Restsekunden verhindern
  eine Verlängerung durch schwankende Bildraten.
- Cooldown und Abklingzeit pro Droge untereinander im selben Overlay anzeigen.
  Nicht vorhandene Timer weglassen. Nach Ablauf eines vorhandenen Cooldowns
  einmalig lokal melden, welche Droge wieder konsumiert werden kann.
- Gleichen Stil, Farben, Skalierung und bestehenden Move-Modus mit ESC-Speichern
  nutzen; Position unabhängig von Ausdauer und anderen Overlays sichern.
- Ohne aktive Einnahme im normalen Spiel unsichtbar. Im Move-Modus nur eine
  Vorschau mit „Cooldown: 0 s“ und „Abklingzeit: 0 s“ anzeigen; ESC speichert
  und versteckt sie wieder bis zum nächsten aktiven Konsum.
- Deaktivieren, Verbindungsende und Spielerwechsel entfernen laufende Timer
  und ausstehende Bereit-Meldungen. Keine nachträglichen Ereignisse erfinden.
- Gezielte Timer-, Settings- und Overlay-/Move-Prüfungen ergänzt. Tatsächliche
  Prüfergebnisse stehen im separaten r19-Nachweis; früheren Browser-/GPS-Testumfang
  nicht als neu ausgeführten r19-Live-Test darstellen.

## 26. Nachtrag v0.1.2 / r20 – 9. November 2026

- Lokale Startmeldung auf „NLBinder v.0.1.2 by perkys & edited by KOBiRO wurde
  erfolgreich gestartet!“ geändert; bestehende Farben beibehalten.
- Version und Credits zentral definiert und konsistent auch im Hauptmenü und
  Startprotokoll verwendet. Bisherigen Funktionsstand einschließlich r19 erhalten.
- Neuen vollständigen Desktop-Export NLBinder-v0.1.2 mit kompletter Binder-Quelle,
  fertiger NLBinder.asi und Gesamt-Changelog vorgesehen; ältere Ordner erhalten.
- Postbaren Forum-Changelog, ausführliche Beschreibung der /forum-Einrichtung,
  Speicherorte und vollständige Runtime-Dateiliste mit Größen und SHA-256 ergänzt.
- Fokussierten Prüfordner mit den eigenen Browser-/Installer-Originalquellen,
  Protokollen, Buildhilfen, Downloadmanifest und ZIP-Bibliothek zusammengestellt.
- Eigenen Binder-Code klar von vorcompilierter Chromium-/CEF-Runtime abgegrenzt;
  Herkunft, offizielle Quellcode-Verweise und Lizenzangaben dokumentiert.
- Der Browserstand cef156-r1 bleibt unverändert. Persönliche Browserprofile,
  Einstellungen, Zugangsdaten und Chatlogs werden nicht mitverteilt.
- Tatsächlich ausgeführte automatisierte Prüfungen und ASI-Prüfsummen getrennt
  dokumentiert; keinen noch nicht erfolgten GTA-Live-Test behauptet.

## 27. Nachtrag v0.1.2 / r21 – 9. November 2026

- Tatsächliches Serverformat `*** Name nimmt Droge zu sich.` berücksichtigt:
  das führende Aktionspräfix `*** ` vor der Namensprüfung genau einmal entfernen.
- Dynamische eigene Namensprüfung und vollständige Aktionszeile beibehalten;
  fremde Spieler, Namensvorsilben und zitierte Chatzeilen bleiben ausgeschlossen.
- Konkreten Fehler mit `*** KOBiRO nimmt Heroin zu sich.` abgesichert; Heroin
  startet mit 120 Sekunden Cooldown und parallelen 60 Sekunden Abklingzeit.
- Bisherige Schreibweise ohne Sterne, alle sieben Drogen und Ecstasy/Ectasy,
  Farb-/Zeitstempelbereinigung und einmalige Bereit-Ereignisse nachgeprüft.
- Version 0.1.2, Credits, übrige Overlay-Funktionen, Forum-Installationsunterlagen
  und die Browser-Runtime bleiben erhalten. Source/ASI/Texte als r21 aktualisiert.
- Automatisierte Prüfergebnisse getrennt von einer noch ausstehenden erneuten
  Nutzerbeobachtung im laufenden Spiel dokumentiert.

## 28. Nachtrag v0.1.2 / r22 – 9. November 2026

- `/claims` zum Ein-/Ausblenden von 28 vorgegebenen RCB-Flaggenorten auf der
  vorhandenen Quick Map ergänzt. Alle X/Y/Z-Koordinaten in ClaimSpots.h erhalten;
  X/Y werden projiziert, AddPlayerClass-Modell/Blickrichtung/Waffen nicht benutzt.
- Vorhandenes rotes `radar_enemyAttack`-Flaggensymbol in beiden Radar-Designs
  verwendet. Zoom, Kartenausschnitt und bestehende Marker bleiben erhalten.
- Aktivierung an die eigene bestätigte Red County Brotherhood-Mitgliedschaft
  gebunden; andernfalls lokal „Du bist kein Mitglied der Red County Brotherhood.“.
- Claims standardmäßig unsichtbar und nur nach explizitem Umschalten angezeigt.
  Rollen-/Verbindungsverlust entzieht die Anzeige. Keine GTA-/Serverblips erzeugt.
- `/speed` auf bestätigte SAPD-/LSPD-Mitglieder begrenzt; unberechtigt nur lokal
  „Du bist kein Polizist.“, ohne /su oder Wanted-Dialogantwort. Laufenden Ablauf
  bei Berechtigungsverlust stoppen.
- Eigene synchronisierte Fraktionsinformation ergänzt und für die lokale
  Berechtigungsprüfung verwendet; fremde Stats und Skin-Raten ausgeschlossen.
- Zusätzliche Koordinaten-, Quick-Map-, Fraktions-/Stats- und Speed-Prüfungen
  aufgenommen. Tatsächliche Zahlen stehen im r22-Nachweis; kein Live-Test erfunden.
- Gesamten Quellcode, ASI und Texte als neuen Desktop-Ordner NLBinder-v0.1.2-r22
  vorgesehen. Version/Credits und Browser-Runtime bleiben unverändert.

## 29. Nachtrag v0.1.2 / r23 – 16. November 2026

- Für bestätigte SAPD-/LSPD-Mitglieder bei aktivierter Wanted-Liste ein rotes
  `[GESUCHT | Zahl Wanteds]`-Label über unmittelbar benachbarten Gesuchten ergänzt.
- Feste Grenze von fünf Metern in drei Dimensionen, freie Sicht, gestreamter
  sichtbarer lebender Spieler und vorhandene Nametag-Freigabe erforderlich.
  Keine Anzeige durch Wände, hinter der Kamera oder außerhalb direkter Nähe.
- Wantedzahlen aus frischen bestehenden Online-Daten mit dem tatsächlichen
  gestreamten Spielernamen abgeglichen. Alte Daten und der eigene Spieler
  erzeugen kein zusätzliches Label. Keine Entfernung oder Richtungsanzeige.
- Bestehende Wanted-Tabelle um die aktuelle SA-MP-Spieler-ID hinter dem Namen
  ergänzt, zum Beispiel `Lesch (24)`; Wantedzahl erhalten. Keine API-Account-ID
  als Spieler-ID verwendet, unbekannte Zuordnungen ohne erfundene ID belassen.
- Dynamischen Zielnamen aus dem serverseitigen Detektiv-Ortungsstart gelesen.
  Nach Erfolgsmeldung und neuem Server-Checkpoint einmalig den Bezirk dieses
  Markers per `/r [ORTUNG] Gesuchter Name wurde zuletzt in [Bezirk] geortet.` melden.
- Alte Marker, unvollständige/ungültige Checkpointdaten, doppelte Meldungen und
  abgelaufene Abläufe verwerfen; eigene GPS-Navigation nicht als Ortung behandeln.
- Beide neuen Funktionen an die eigene bestätigte Polizeifraktion der aktuellen
  Verbindung gebunden und laufende Ortungen bei Rollen-/Sitzungsverlust beendet.
- Regressionen für Nähe/Sichtbarkeit/Wantedzuordnung, Ortungsreihenfolge und
  Checkpointadapter ergänzt. Tatsächliche Ergebnisse stehen im r23-Prüfnachweis;
  ein neuer Ingame-Sichttest wird nicht aus automatischen Tests abgeleitet.
- Neue fertige NLBinder.asi mit vollständigem Quellcode und Changelogs als
  NLBinder-v0.1.2-r23 vorgesehen. Vorherige Exporte und Browser-Runtime erhalten.

## 30. Nachtrag v0.1.2 / r24 – 16. November 2026

- Tastatureingabe des über `/forum` geöffneten Quick Forums für Sonderzeichen
  überarbeitet, insbesondere die deutsche AltGr-Eingabe von `[ ] { } @ € \ | ~`.
- Texteingabe von Tastaturkürzeln unterschieden; normales Schreiben sowie
  Kopieren und Einfügen bleiben im vorhandenen Browserfenster vorgesehen.
- Eingabe weiterhin auf das geöffnete, fokussierte Forum beschränkt; die
  vorhandene ESC-Schließen-Funktion und AFK-/Back-Anbindung beibehalten.
- Korrektur in der ASI mit nachvollziehbarem eigenen Tastaturquellcode;
  vorhandene Browser-Runtime cef156-r1 und ihr Download werden beibehalten.
- Tastaturregressionen ergänzt und die bisherigen Prüfungen für Wanted-IDs,
  nahe sichtbare Wanted-Labels und die checkpointgebundene Polizeifunk-Ortung
  weiterhin verlangt. Tatsächliche Ergebnisse stehen im r24-Prüfnachweis.
- Neue NLBinder.asi, vollständige Binder-Quellen, gesamter Changelog und
  postbarer Forumtext als NLBinder-v0.1.2-r24 zusammengestellt. Frühere
  Desktop-Exporte und die veröffentlichte Git-Historie werden erhalten.

## 31. Nachtrag v0.1.2 / r25 – 16. November 2026

- TakeOver-Servermeldung `[TakeOver]: NAME hat GEGNER getötet.` in die vorhandene Killerkennung aufgenommen.
- Aktuellen vollständigen eigenen Namen als Täter geprüft und das Opfer dynamisch übernommen; kein fest eingetragener Spielername.
- Eigenen Killzähler und konfigurierten Killtext einschließlich gewähltem Chatkanal wie bei bisherigen Killmeldungen verwendet.
- Farben, Zeitstempel und vorhandene Zeichenkodierungsbehandlung berücksichtigt. Fremde Täter, eigene Opferrolle und zitierter Spielerchat erzeugen keinen eigenen Kill.
- Regressionen für Parser, vollständige Chat-Anbindung, lokale Meldung, normale/radio/dienst/fraktionsbezogene Chattexte und Zusammenführung mit nativen sowie anderen Serverbestätigungen ergänzt.
- Vorhandene Forum-Sonderzeichenkorrektur und Drogenzeiten erhalten. Historischen r24-Browsernachweis getrennt übernommen; kein erneuter r25-Browser- oder GTA-Livetest behauptet.
- Neue NLBinder.asi, vollständigen Quellcode, gesamten Changelog und Forumtext als NLBinder-v0.1.2-r25 bereitgestellt; bisherige Exporte erhalten.

## 32. Nachtrag v0.1.2 / r26 – 16. November 2026

- Automatische Polizeifunk-Ortung an die persönliche Detektiv-Erfolgsmeldung gebunden und den Zielnamen aus der Startmeldung beibehalten.
- Tatsächlich gesetzten normalen oder Renn-Checkpoint ausgelesen; kurze begrenzte Wartezeit für später verfügbare Marker vorgesehen.
- Frühere zusätzliche Mindestlaufzeit und zwingende Beobachtung von RPC 107 entfernt. Zielbezirk anhand der Markerposition bestimmt, nicht anhand der Position des Polizisten.
- Einmalige Ausgabe, Sitzungs-/Fraktionsprüfung und Verwerfen unvollständiger beziehungsweise abgelaufener Vorgänge beibehalten.
- Gesucht-Label an den tatsächlich gezeichneten nativen Spielernamen gekoppelt, einschließlich Fahrern und Mitfahrern.
- Zusätzliche Fünf-Meter-Grenze und eigene Fahrzeug-Sichtblockade entfernt. Reichweite und Sichtbarkeit folgen der nativen Namensanzeige; keine serverseitige Ausblendung aufgehoben.
- Regressionen für Erfolgsmeldung, aktuelle Checkpoints, versetzte Verfügbarkeit, doppelte Meldungen und native Label-Sichtbarkeit ergänzt. Tatsächliche Ergebnisse stehen im r26-Prüfnachweis.
- Vorhandene TakeOver-Killerkennung, Forum-Sonderzeichenkorrektur und Drogenzeiten erhalten. Browsernachweis aus r24 ausdrücklich als historisch übernommen.
- Neue NLBinder.asi, vollständige Quellen und Changelogs als NLBinder-v0.1.2-r26 vorbereitet. Frühere Exporte und Git-Historie erhalten.

## 33. Nachtrag v0.1.2 / r27 – 17. November 2026

- Auswahl des Ortungsmarkers auf den laufenden Detektivvorgang bezogen; bereits vorher aktive normale beziehungsweise Renn-Checkpoints nicht mehr als beliebigen Ziel-Ersatz verwendet.
- Neu gesetzte und geänderte Marker bei der Zuordnung berücksichtigt, auch wenn beide Checkpoint-Arten gleichzeitig aktiv sind.
- Polizeifunk-Ortsangabe um Stadt und Bezirk ergänzt, zum Beispiel Los Santos Market. Maßgeblich sind die Koordinaten des Ziel-Checkpoints.
- Native Zonentabellen mit ihrem tatsächlichen 32-Byte-Aufbau ausgewertet und die abweichende alte SDK-Struktur bei dieser Abfrage umgangen. Stadt und Bezirk anhand der Ziel-X/Y-Koordinaten bestimmt.
- Eigene Spielerposition nicht als Ersatz verwendet; bei fehlender verlässlicher Zuordnung keine Ortsangabe eines beliebigen alten Markers gesendet.
- Erfolgsmeldung, einmalige Ausgabe sowie bestätigte SAPD-/LSPD-Mitgliedschaft und Sitzungsprüfung beibehalten.
- Regressionen für alte und neue normale beziehungsweise Renn-Checkpoints sowie Stadt-/Bezirksauflösung ergänzt. Tatsächliche Ergebnisse stehen im r27-Prüfnachweis.
- Native Wanted-Labels aus r26, TakeOver-Killerkennung, Forum-Sonderzeichenkorrektur und bestehende Drogenzeiten erhalten. Browsernachweis aus r24 ausdrücklich als historisch übernommen.
- Neue NLBinder.asi, vollständige Quellen und gesamte Changelogs als NLBinder-v0.1.2-r27 vorbereitet. Frühere Exporte und Git-Historie erhalten; Spielinstallation unverändert.

## 34. Nachtrag v0.1.2 / r28 – 17. November 2026

- Gesamte vom Binder ergänzte automatische Polizeifunk-Ortung auf Wunsch entfernt.
- Mitlesen der Detektiv-Start- und Erfolgsmeldungen für den Ortungsablauf entfernt; keine automatische Ortungsmeldung im Radio mehr.
- Ausschließlich dafür verwendete Checkpoint-RPC-Beobachtung, Zielmarkerauswahl, Stadt-/Bezirksauflösung, Zustände, Quellen und Tests entfernt.
- Normale manuelle serverseitige Ortung, Wanted-Overlay, native Wanted-Labels und Spieler-IDs sowie /speed beibehalten.
- GPS-Navigation, Quick Map, allgemeine Stadt-/Bezirksvariablen und alle übrigen Binder-Funktionen erhalten.
- Gesamttests und Release-Build sowie das Fehlen der Ortungsvorlage in der fertigen ASI werden geprüft. Tatsächliche Ergebnisse stehen im r28-Prüfnachweis.
- Frühere Beschreibungen und Veröffentlichungen einschließlich r27 als Entwicklungshistorie erhalten; aktuelle Dokumentation weist die Entfernung aus.
- Neue NLBinder.asi, vollständige aktuelle Quellen und gesamte Changelogs als NLBinder-v0.1.2-r28 vorbereitet. Frühere Desktop-Exporte und Spielinstallation unverändert.

## 35. Nachtrag v0.1.2 / r29 – 17. November 2026

- /sprays für bestätigte SAPD-/LSPD-Mitglieder ergänzt; andere Fraktionen erhalten keinen Zugriff auf die Spraytag-Navigation.
- 100 feste Spraytag-Koordinaten im nachvollziehbaren Quellcode hinterlegt.
- Stellen nach dreidimensionaler Entfernung zur aktuellen Spielerposition sortiert und die nächstgelegene Stelle grün hervorgehoben.
- Liste auf drei Seiten mit 34, 34 und 32 Einträgen verteilt; Auswahl startet die vorhandene rote GPS-Checkpoint-Navigation.
- Vorhandene Ziel-erreicht-Erkennung für Spray-Ziele weiterverwendet.
- Vorübergehende GPS-Ziele ergänzt, ohne einen der 20 gespeicherten GPS-Plätze zu belegen oder gespeicherte Ziele zu verändern.
- Regressionen für Spraytag-Auswahl, Sortierung, Fraktionsprüfung und vorübergehende GPS-Ziele ergänzt. Tatsächliche Ergebnisse stehen im r29-Prüfnachweis.
- Automatische Polizeifunk-Ortung aus r28 weiterhin vollständig entfernt; Wanted-Labels, /speed, Quick Map, Browser und übrige Funktionen erhalten.
- Neue NLBinder.asi, vollständige aktuelle Quellen und gesamte Changelogs als NLBinder-v0.1.2-r29 vorbereitet. Frühere Veröffentlichungen und Desktop-Exporte erhalten; Spielinstallation unverändert.

## 36. Veröffentlichung v0.1.3 – 17. November 2026

- Angezeigte Version und Startmeldung von 0.1.2 auf 0.1.3 aktualisiert; Credits perkys & edited by KOBiRO beibehalten.
- Spray-Liste um das Entfernen einzelner vorhandener Punkte und das Hinzufügen eigener benannter Punkte an der aktuellen Position erweitert.
- Spray-Navigation für bestätigte Fraktions- und Gangmitglieder freigegeben; Zivilisten bleiben ausgeschlossen. Die eigenen SAPD-/LSPD- beziehungsweise RCB-Berechtigungen anderer Funktionen bleiben erhalten.
- Persönliche Spray-Liste lokal unter Dokumente\GTA San Andreas User Files\NLBinder\sprays.xml gespeichert und beim nächsten Start wieder geladen; persönliche Datei nicht veröffentlicht.
- Seitenzahl bedarfsgerecht erweitert: 34 Punkte je Seite, höchstens zehn Seiten beziehungsweise 340 Punkte.
- Spray-Fenster vergrößert und innerhalb der Bildschirmgröße veränderbar gemacht; Bedienelemente bleiben außerhalb der separat scrollenden Liste sichtbar.
- Entfernungssortierung, grüne Hervorhebung des nächsten Punkts, rote GPS-Navigation und Ziel-erreicht-Meldung beibehalten.
- /spraytour und /sprayend ergänzt: persönliche Spray-Liste abfahren und nach Checkpointankunft automatisch zum nächstgelegenen noch nicht besuchten Ziel navigieren.
- /claimstour und /claimsend für RCB-Mitglieder ergänzt: entsprechende Navigation durch die 28 hinterlegten Flaggenpunkte.
- Touren steuern ausschließlich die Navigation; Spray-Entfernen und Flaggenaktionen werden weiterhin im Spiel ausgeführt.
- Spray-Ziele verbrauchen weiterhin keinen der 20 gespeicherten GPS-Plätze. Automatische Polizeifunk-Ortung bleibt entfernt.
- Neue Gesamttests, Release-Build, eingebettete Helfer und aktuelle Versionsmeldung werden geprüft; tatsächliche Ergebnisse stehen im v0.1.3-Prüfnachweis.
- Neue NLBinder.asi, vollständige aktuelle Quellen und Changelogs als NLBinder-v0.1.3 vorbereitet; frühere Veröffentlichungen und Desktop-Exporte erhalten.

## 37. Veröffentlichung v0.1.4 – 18. November 2026

- Neues Wantedlistenformat mit Fahndungslevel, Wantedpunkten und Taten unterstützt; bestehende Online-Daten und aktuelle SA-MP-Spieler-IDs weiterverwendet.
- API-Punkte aus wanted und Level aus wantedStars übernommen; fehlende Taten über die serverseitige Wantedliste ergänzt, ohne Detailwerte zu erfinden.
- Begrenzte automatische Wantedlisten-Abfrage bei aktiviertem Overlay und bestätigter Polizeimitgliedschaft ergänzt: mindestens 20 Sekunden Abstand, höchstens drei Sekunden gezielte Antwortausblendung, manuelle Listen bleiben sichtbar.
- Offene Abfragen bei Rollen-, Server- und Sitzungswechsel verworfen; belegte Eingabe, Dialoge, andere Binder-Fenster, Synchronisierung und Speed-Ablauf beachtet. Wanteddaten 20 Sekunden frisch und höchstens 60 Sekunden als Cache behandelt, ohne allgemeine Online-Berechtigungen zu ändern.
- Wantedoverlay auf NAME (ID) - WP-Level: Wert - WPS: Wert - Taten: Wert erweitert. Fehlende Details nicht aus der Punktzahl geraten.
- Spielerabhängige Farben ergänzt: 0–29 Wantedpunkte grün, 30–39 orange, ab 40 rot. Die in der Anfrage offene Spanne 20–29 bleibt grün.
- Kopflabel auf die kurze Anzeige [GESUCHT - Wantedpunkte] mit denselben Punktfarben angepasst; native Namenssichtbarkeit, Fahrzeugunterstützung und Polizeiberechtigung beibehalten.
- /speed auf den neuen flachen /su-Katalog umgestellt: direkten Geschwindigkeitsverstoß ab 20 km/h mit jetzt 8 Wantedpunkten auswählen und die geprüfte Spieler-ID automatisch absenden.
- Entfallenen Kategorie-Dialog nicht mehr vorausgesetzt; Schutz vor fremden Dialogen, doppelten Antworten, Zeitüberschreitung und unberechtigter Nutzung beibehalten.
- Hafenarbeiter als achtzehnte Jobdefinition ergänzt. Die normale Lohnmeldung mit dem Prefix `Hafenarbeiter:` wird als Einkommen erfasst; `/jobskills` kann die Punkte dieses Jobs ebenfalls übernehmen.
- Startmeldung und Menüversion auf 0.1.4 angehoben; Credits perkys & edited by KOBiRO erhalten.
- Neue Parser-, Darstellungs- und Speed-Regressionen sowie Gesamttests und Release-Build vorgesehen; tatsächlich ausgeführte Prüfungen stehen im v0.1.4-Prüfnachweis.
- Bestehende Spray-/Flaggentouren, bearbeitbare Spray-Liste, GPS und Browser erhalten; frühere Veröffentlichungen und Desktop-Exporte nicht überschrieben.
