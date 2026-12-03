# NLBinder v.0.1.4 by perkys & edited by KOBiRO

## Wantedanzeige und /speed

Die Wantedanzeige unterstützt das neue Wantedformat. Die Liste zeigt den
Namen, die aktuelle SA-MP-Spieler-ID, das Fahndungslevel, die Wantedpunkte und
die Anzahl der Taten. Eine Beispielzeile lautet:

```text
SchweineBacke (1) - WP-Level: 4 - WPS: 40 - Taten: 3
```

Die Spieler-ID stammt weiterhin aus dem aktuellen Spiel und wird nicht mit
einer API-Account-ID verwechselt. Die neuen Zeilen der serverseitigen
`/wanteds`-Liste werden ausgewertet. Die API liefert Wantedpunkte (`wanted`) und
Fahndungslevel (`wantedStars`); die Taten stammen aus der Serverliste. Fehlende
Detailwerte werden nicht aus der Punktzahl geraten, sondern bis zum Empfang
als `-` dargestellt. Vorhandene Online-Daten bleiben als Datenquelle erhalten.

Bei aktiviertem Wantedoverlay und bestätigter Polizeimitgliedschaft kann der
Binder fehlende Details über `/wanteds` im Hintergrund ergänzen. Zwischen solchen
Abfragen liegen mindestens 15 Sekunden. Der automatische Befehl wird direkt als
SA-MP-Befehl an den Server gesendet und erscheint nicht als eigene Chatzeile;
manuell eingegebene Befehle bleiben wie zuvor sichtbar. Nur die exakt zugeordnete
eigene Listenantwort wird für höchstens drei Sekunden ausgeblendet; manuell
geöffnete Wantedlisten bleiben sichtbar. Chat, Dialoge, andere geöffnete Binder-Fenster,
Synchronisierung und ein laufender Speed-Ablauf werden berücksichtigt, damit
keine konkurrierende Abfrage gestartet wird. Rollen-, Server- und Sitzungswechsel
verwerfen offene Abfragen. Wanteddaten gelten 20 Sekunden als frisch und werden
höchstens 60 Sekunden als begrenzter Cache verwendet; die allgemeine
Online-Daten- und Berechtigungsprüfung wird dadurch nicht verändert.

Die Farbe richtet sich je Spieler nach seinen Wantedpunkten: 0 bis 29 Punkte
werden grün, 30 bis 39 orange und ab 40 rot dargestellt. Die bisher nicht
gesondert benannte Spanne 20 bis 29 bleibt damit grün. Das Kopflabel verwendet
dieselbe Farbe und die kurze Form `[GESUCHT - 40]`.
Die vorhandenen Grenzen für die Sichtbarkeit bleiben erhalten: Das zusätzliche
Label folgt dem tatsächlich gezeichneten nativen Spielernamen, auch in Fahrzeugen.
Es hebt keine serverseitige Ausblendung auf. Die Polizeiberechtigung bleibt bestehen.

`/speed` verwendet den neuen flachen `/su`-Katalog. Der Geschwindigkeitsverstoß
ab 20 km/h steht im gezeigten Katalog an sechster Stelle, also Auswahlindex 5,
und hat jetzt 8 Wantedpunkte. Der Binder wählt den geprüften Eintrag direkt aus,
überspringt den entfallenen Kategorie-Dialog und sendet im passenden Folgedialog
die angegebene Spieler-ID automatisch ab. Der genaue Tatbestand und die
Zieleingabe werden weiterhin geprüft; ein fremder Dialog wird nicht bestätigt.

Startmeldung und Menüanzeige verwenden Version 0.1.4 mit unveränderten Credits.
Der Job Hafenarbeiter ist jetzt im Job-Feed enthalten. Nachrichten, die mit
`Hafenarbeiter:` beginnen und den üblichen Zahltag-Lohn nennen, werden dem
Hafenarbeiter-Einkommen zugeordnet. Der vorhandene Jobskill aus `/jobskills`
wird ebenfalls unter diesem Job geführt, auch beim Start-Sync. Der Skill-Tree
enthält die Stufen 25, 100, 300, 500, 750, 1000, 1500 und 2000 Punkte.
Die übrigen Funktionen aus v0.1.3, einschließlich bearbeitbarer Spraypunkte,
Spray-/Flaggentouren, GPS und Quick Forum, bleiben erhalten. Die entfernte
automatische Polizeifunk-Ortung bleibt entfernt.

## Paket übernehmen

Der neue Desktop-Ordner `NLBinder-v0.1.4` enthält `NLBinder.asi`, den vollständigen
aktuellen Quellcode und die Changelogs. GTA vollständig beenden, die bisherige
ASI ersetzen und neu starten. Persönliche GPS- und Spray-Dateien gehören nicht
zum veröffentlichten Quellcodepaket und werden von diesem Export nicht ersetzt.
Die gepinnte Browser-Runtime bleibt cef156-r1.

[Prüfumfang](https://github.com/Kobiro57/PerkysBinderChangelog/blob/v0.1.4/docs/review/r31-PRUEFUNG-DE.md) ·
[Prüfnachweis](https://github.com/Kobiro57/PerkysBinderChangelog/blob/v0.1.4/docs/review/r31-validation.json)
