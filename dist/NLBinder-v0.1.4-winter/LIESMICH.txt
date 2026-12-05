# NLBinder v0.1.4 – Winterausgabe

Diese Ausgabe basiert auf dem übergebenen vollständigen Quellcode von v0.1.4 und
entfernt die Sprachsteuerung. Wantedliste und Kopflabel werden für bestätigte
Polizeimitglieder aktualisiert; bei leeren und veralteten Listen wird unter den
bestehenden Begrenzungen erneut abgefragt. Durch Abfrageintervalle und Server-
antwortzeiten können Anzeigen weiterhin verzögert sein.

Die Job-Erfassung berücksichtigt den Bonus „Gefragter Beruf“ und Skillmeldungen.
Der Binder sendet zur Synchronisation kein `/jobskills` mehr. Gespeicherte
Skillwerte bleiben erhalten und werden durch neue Jobmeldungen aktualisiert;
ohne vom Server übermittelte Daten ist ein vollständiger initialer Abgleich
nicht möglich.

In Einstellungen lässt sich das automatische Anfordern des Daily-Cases
aktivieren. Der Binder meldet die Anforderung lokal, sobald der Befehl gesendet
wurde; eine tatsächliche serverseitige Abholung wird dadurch nicht bestätigt.
Das Menü startet im Weihnachtsthema, unter Einstellungen lässt sich der Stil
wechseln; spätere eigene Auswahlen bleiben gespeichert.

Installation: GTA vollständig schließen und die bisherige `NLBinder.asi` durch
die Datei aus diesem Paket ersetzen. Der Paketordner enthält auch den Quellcode.
Automatisierte Tests und den Release-Build beschreibt `PRUEFBERICHT.json`.
Ein neuer Test im laufenden Spiel ist darin nicht enthalten und wird nicht
behauptet.
