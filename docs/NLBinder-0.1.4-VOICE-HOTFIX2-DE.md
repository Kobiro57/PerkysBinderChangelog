# NLBinder v0.1.4 Voice – Hotfix 2

## Hotfix 2

- Wenn Windows bei einer Erkennung unsicher ist, bezeichnet das Overlay den
  angezeigten Text als „Vorschlag“ und zeigt die gemeldete Sicherheitsstufe.
  Ein Textvorschlag bedeutet nicht, dass die Erkennung ausreichend sicher ist.
- Beim Gedrückthalten der Sprechtaste zeigt das Overlay an, wann das Mikrofon
  bereit ist. Erst danach sprechen, damit der Anfang nicht verloren geht.
- Wenn Windows bei der Spracherkennung Störungen meldet, können passende
  Hinweise angezeigt werden. Diese Meldungen sind optional; der Binder führt
  dadurch keinen eigenen Störungstest durch.
- Unterhalb der eingestellten Mindest-Erkennungssicherheit wird weiterhin kein
  Bind ausgeführt und keine Wanted-Vergabe vorbereitet.

Ob diese Hinweise die gemeldeten Probleme im konkreten Spiel- und Mikrofonbetrieb
beheben, ist nicht nachgewiesen. Die Bewertung der Erkennung durch Windows wird
dadurch nicht verändert.

## Änderungen

- Offline-Sprachsteuerung für einzeln freigegebene Binds mit gespeicherten
  Sprachaliasen und sprachgesteuerten Binds ohne Tastenzuweisung.
- Push-to-Talk, Gerätesuche, Mikrofonpegel und Mikrofontest, Erkennungssicherheit,
  Testmodus, optionaler lokaler Textverlauf und ein verschiebbares Voice-Overlay.
- Windows-Sprachausgabe mit optionalem Funkfilter und selbst erzeugten
  Signaltönen auf Hintergrundthreads. Audiodateien werden nicht als
  Sprachverlauf gespeichert.
- SAPD Voice Dispatch für bestätigte Polizeimitglieder mit konfigurierbarer
  Bestätigungstaste und Frist. Die Bestätigung ist verpflichtend; Fraktion,
  Spieler, Sitzung und tatsächliche Serverdialoge werden vor Antworten geprüft.
- Wantedliste gegen unvollständige Antworten abgesichert. Hafenarbeiter und
  Happy-Hour-Lohnmeldungen sind im Job-Feed berücksichtigt.

## Quellcode und Änderungen seit v0.1.3

- Neue Sprachdateien: `src/VoiceDispatchBridge.cpp`, `src/VoiceDispatchFlow.cpp`,
  `src/VoiceEngine.cpp`, `src/VoiceRadioFilter.cpp`, die zugehörigen Header
  `include/Voice*.h` und die Tests `tests/Voice*Tests.cpp`.
- Neue Wanted-Auswertung: `src/WantedListTracker.cpp`, `src/WantedRefresh.cpp`,
  `include/WantedListTracker.h`, `include/WantedPresentation.h`,
  `include/WantedRefresh.h` sowie zugehörige `tests/Wanted*Tests.cpp`.
- Bestehende Anbindungen wurden unter anderem in `src/Main.cpp`,
  `InputManager`, `KeybindManager`, `KeybindEditorUI`, `MainWindowUI`,
  `SettingsManager`, `SAMPBridge`, den Online-Overlay-Dateien, `JobParser`
  und `JobChatAdapter` samt Headern und Tests angepasst. Projekt- und
  Builddateien wurden um die neuen Quellen und Windows-Bibliotheken ergänzt.
- Die vollständige Liste aller neuen und geänderten Dateien und deren Inhalte
  ist in der Git-Historie und den dortigen Quellcode-Vergleichen nachvollziehbar.
  Der Prüfnachweis enthält die Hashwerte des Quellstands und der ASI.

## Verwendung

1. GTA vollständig beenden und die vorhandene `NLBinder.asi` durch die ASI aus
   diesem Paket ersetzen. Das Paket enthält zusätzlich den vollständigen
   Quellcode, Lizenzhinweise, Prüfnachweis und früheren Gesamt-Changelog.
2. Im Binder die Sprachsteuerung aktivieren, Geräte aktualisieren und das
   Mikrofon testen. Die Sprachfreigabe für einen Bind in der Tastenbelegung
   einzeln aktivieren; optionale Aliase können dort ergänzt werden.
3. Standardmäßig `ALT` und `T` halten und auf „Mikrofon bereit – jetzt sprechen“
   warten. Dann einen freigegebenen Namen sprechen und die Kombination bis zur
   Aufforderung zum Loslassen halten. Im Testmodus wird keine Bind-Aktion ausgeführt.
4. Polizeimitglieder können zusätzlich SAPD Voice Dispatch aktivieren. Der
   vorgesehene Satz lautet `Wanted <Spielername oder ID> <Tatbestand>`. Danach
   erscheinen Spieler und Tatbestand im Overlay. Erst die konfigurierte
   Bestätigungstaste – standardmäßig `X` – startet die Dialogbearbeitung;
   `ESC` bricht ab. Die Standardfrist beträgt zehn Sekunden.

## Windows-Voraussetzungen und Datenschutz

Die Funktion nutzt die auf Windows bereitgestellte SAPI-5-Schnittstelle für
Spracherkennung und Sprachausgabe; es wird kein kostenpflichtiger Dienst, kein
API-Schlüssel und keine zusätzliche Python-Installation beim Nutzer benötigt.
Die deutsche Microsoft-Desktop-SAPI-Spracherkennung und eine deutsche
Microsoft-Desktop-Stimme müssen für 32-Bit-Anwendungen verfügbar sein. Der Binder meldet
fehlende Komponenten oder Mikrofone. Für die neu verwendete Windows-API wird
keine zusätzliche Fremdbibliothek mitgeliefert; Windows selbst unterliegt den
Lizenzbedingungen der jeweiligen Windows-Installation. Bereits enthaltene
Drittanbieter-Lizenzen stehen im Quellcode unter `third_party` und `include`.

Der Binder verwendet für Sprache keinen eigenen Cloud-Dienst; er lässt nur
ausgewählte Microsoft-Desktop-SAPI-Komponenten zu. Der Windows-interne Betrieb
dieser Komponenten wurde nicht mit einer Netzwerküberwachung nachgewiesen. Es werden keine
Audiodateien vom Sprachmodul gespeichert; der optionale Befehlsverlauf enthält
nur Text und bleibt im Arbeitsspeicher. Bei `/forum` gelten weiterhin die
gesondert dokumentierten Installations- und Netzwerkbedingungen; siehe
`FORUM-INSTALLATION-DE.md` und `FORUM-DATEILISTE.txt`.

## Bekannte Einschränkungen und Prüfumfang

- Die beigefügten automatisierten Tests und der Release-Build wurden anhand des
  dokumentierten Quellstands ausgeführt. Der Prüfnachweis enthält die Hashwerte.
- Ein neuer echter Sprachtest dieses Hotfixes mit Mikrofon, ein GTA-Livetest des Overlays und
  eine reale Wanted-Vergabe wurden nicht durchgeführt. Erkennungsqualität,
  Gerätewechsel, Verzögerung und Leistung im Spiel sind daher nicht belegt.
- Wenn Push-to-Talk unmittelbar nach dem Sprechen losgelassen wird, bevor ein
  endgültiges Ergebnis angezeigt wird, kann SAPI den Befehl verwerfen. Dieses
  Verhalten wurde noch nicht im laufenden Spiel geprüft.
- Unsichere und erkannte mehrdeutige Zuordnungen werden abgelehnt. Die
  installierte SAPI-Engine kann jedoch keine alternativen Ergebnisse melden;
  das beweist nicht, dass keine Alternativen existieren. Mehrdeutigkeit kann
  daher nicht in jedem Fall ausgeschlossen werden.
- Das Schließen des Mikrofons nach Loslassen von Push-to-Talk erfolgt durch
  einen Hintergrundthread und ist nicht echtzeitgarantiert.
- Der Funkfilter ist implementiert, seine Audioausgabe und Unterbrechung wurden
  noch nicht mit echten Audiogeräten und im Spiel getestet.
- Die Erkennung ist derzeit auf Deutsch beschränkt; eine Auswahl weiterer
  Erkennungssprachen wird nicht angeboten.
- Der Dienststatus gilt bei gewählter Onduty-Beschränkung erst als bestätigt,
  wenn die entsprechende eigene Servermeldung empfangen wurde.
- Der AFK-Schutz berücksichtigt die eigenen Abwesend-/Anwesendmeldungen, die
  der Binder seit der Anmeldung empfangen hat. Ein bereits vor dem Start
  bestehender AFK-Status lässt sich daraus nicht zuverlässig bestimmen.
- Die Screenshots liefern das Sprachvokabular des Wantedkatalogs. Maßgeblich
  für die tatsächliche Dialogbearbeitung bleibt die Antwort des Servers.
- Die Dispatch-Grammatik erwartet „Wanted“, den aktuellen Spielernamen oder
  eine Spieler-ID und anschließend den vollständigen Tatbestand. Wie die
  installierte Engine gesprochene Zahlen und Sonderzeichen ausgibt, wurde im
  Spiel noch nicht getestet; nicht eindeutig passende Angaben werden verworfen.
- Freigegebene Sprach-Binds werden zusätzlich auf ihren Inhalt geprüft, damit
  sie die verpflichtende Wanted-Bestätigung nicht umgehen können. Unbekannte
  Befehle, simulierte Tastendrücke und dynamische Platzhalter sind deshalb für
  die Sprachausführung gesperrt. Manuell ausgelöste Binds bleiben verfügbar.
  Unterstützte Befehle sind `/stats`, `/oldstats`, `/jobskills`, `/gps`,
  `/gpslist` und die Chatkanäle `/f`, `/r`, `/d`, `/me`, `/do`, `/b`, `/s`.
