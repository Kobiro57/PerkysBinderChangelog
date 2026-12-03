# Prüfumfang v0.1.4 – 18. November 2026

Die Gesamttests und der Release-Build müssen erfolgreich sein. WantedListTrackerTests
und die betroffenen OnlineDataManager-Tests prüfen neue Wantedlisten und deren
Übernahme in den bestehenden Datenfluss. WantedPresentationTests prüfen Format
und Punktfarben einschließlich der Grenzen 19/20/29/30/39/40. Die Anzeige darf
Fahndungslevel und Wantedpunkte nicht verwechseln oder unbekannte Details erfinden.
Die aktuelle Spieler-ID muss weiterhin aus dem SA-MP-Spielerpool stammen.

WantedRefreshTests und die SAMPBridge-Regressionen prüfen die begrenzte
Hintergrundabfrage für fehlende Taten: mindestens 15 Sekunden Abstand,
der automatische Befehl ohne sichtbare Chatzeile, höchstens drei Sekunden
Ausblendung nur der zugeordneten eigenen Listenzeilen,
sichtbare manuelle Listen und kein Unterdrücken fremder Chattexte. Ein offener
Dialog, Chat, anderes Binder-Fenster, Synchronisierung oder Speed-Ablauf muss
einen Start verhindern. Rollen-, Server- und Sitzungswechsel müssen abbrechen.
Frische und begrenzte Cache-Daten dürfen die allgemeine API-Autorisierung
nicht ersetzen. Die Quellen sind API wanted/wantedStars und echte Serverlisten;
es wird weder ein Level aus Punkten noch eine fehlende Tatenzahl erfunden.

NearbyWantedLabelsTests und Overlaytests prüfen die gemeinsame Wanteddarstellung.
Der Produktionspfad muss an die tatsächlich gezeichnete native Namensanzeige
gebunden bleiben, einschließlich Spielern im Fahrzeug. Bestehende serverseitige
Sichtbarkeitsregeln und die eigene SAPD-/LSPD-Mitgliedschaft bleiben maßgeblich.

SpeedTicketFlowTests und StartupStatsSyncTests prüfen den neuen flachen Katalog:
exakter Geschwindigkeitsverstoß ab 20 km/h, im Screenshot Index 5 und 8 Punkte,
anschließend passende Eingabe und einmaliges automatisches Absenden der ID.
Unbekannte Tatbestände, fremde Dialoge, ungültige Ziele, Rollenverlust und
Zeitüberschreitungen dürfen keine falsche Dialogantwort erzeugen.

Die vorherigen Spray-, Katalog-, Zugriffs-, Tour-, GPS- und Browserregressionen
bleiben Teil der Gesamttests. Der PE-Nachweis prüft die x86-ASI, eingebettete
Helfer und die neue Startmeldung; die alte 0.1.3-Anzeige darf nicht mehr vorliegen.
Der Reconnect-Helfer wird mit lokalen Testprozessen geprüft.

FORUM-KEYBOARD-TEST.json bleibt der unveränderte historische Browsernachweis
aus r24 und wird nicht als neuer v0.1.4-Test ausgegeben. Die Runtime cef156-r1
bleibt gepinnt. Ein GTA-Livetest wird nicht aus automatischen Tests abgeleitet.
Tatsächlich ausgeführte Prüfungen stehen in r31-validation.json. Exportierte
Quellen und ASI werden mit dem veröffentlichten Commit abgeglichen. Private
Profile, Logs, Spielstände, GPS-/Spray-Dateien und Zugangsdaten gehören nicht
zum Paket. Historische Veröffentlichungen und ihre Prüfdateien bleiben erhalten.
