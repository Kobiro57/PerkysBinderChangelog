"""Document v0.1.4 Wanted data, severity presentation and the flat speed catalogue."""
from pathlib import Path
import re

R=Path(__file__).resolve().parents[1]
TITLE='NLBinder v.0.1.4 by perkys & edited by KOBiRO'
DETAIL='''Die Wantedanzeige unterstützt das neue Wantedformat. Die Liste zeigt den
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
'''
POST='''NLBinder v.0.1.4 by perkys & edited by KOBiRO – Kurz-Changelog
- Wantedoverlay an das neue System angepasst: Name, aktuelle Spieler-ID, WP-Level, Wantedpunkte und Taten.
- Fehlende Taten werden bei aktivem Overlay im Hintergrund ergänzt; der automatische Befehl erscheint nicht im Chat, manuelle /wanteds-Listen bleiben sichtbar.
- Spielerabhängige Farben: bis 29 Wantedpunkte grün, 30–39 orange, ab 40 rot.
- Kopflabel auf [GESUCHT - Wantedpunkte] mit denselben Farben angepasst; native Sichtbarkeit bleibt maßgeblich.
- /speed an den flachen /su-Katalog angepasst: Geschwindigkeitsüberschreitung ab 20 km/h mit 8 Wantedpunkten direkt auswählen und Spieler-ID automatisch absenden.
- Hafenarbeiter im Job-Feed ergänzt; Lohnmeldungen mit `Hafenarbeiter:` werden als Einkommen übernommen. Skill-Tree mit Mule-LKW, Hafenkran/Yankee-LKW/Skin, Hochregal/Gefahrgut, Lohnboni, Business, Achievement und Gabelstapler.
- Startmeldung und Menüversion auf 0.1.4 aktualisiert; bestehende Funktionen und Credits beibehalten.
'''
HISTORY='''
## 37. Veröffentlichung v0.1.4 – 18. November 2026

- Neues Wantedlistenformat mit Fahndungslevel, Wantedpunkten und Taten unterstützt; bestehende Online-Daten und aktuelle SA-MP-Spieler-IDs weiterverwendet.
- API-Punkte aus wanted und Level aus wantedStars übernommen; fehlende Taten über die serverseitige Wantedliste ergänzt, ohne Detailwerte zu erfinden.
- Begrenzte automatische Wantedlisten-Abfrage bei aktiviertem Overlay und bestätigter Polizeimitgliedschaft ergänzt: mindestens 15 Sekunden Abstand, Befehl ohne sichtbare Chat-Ausgabe, höchstens drei Sekunden gezielte Antwortausblendung, manuelle Listen bleiben sichtbar.
- Offene Abfragen bei Rollen-, Server- und Sitzungswechsel verworfen; belegte Eingabe, Dialoge, andere Binder-Fenster, Synchronisierung und Speed-Ablauf beachtet. Wanteddaten 20 Sekunden frisch und höchstens 60 Sekunden als Cache behandelt, ohne allgemeine Online-Berechtigungen zu ändern.
- Wantedoverlay auf NAME (ID) - WP-Level: Wert - WPS: Wert - Taten: Wert erweitert. Fehlende Details nicht aus der Punktzahl geraten.
- Spielerabhängige Farben ergänzt: 0–29 Wantedpunkte grün, 30–39 orange, ab 40 rot. Die in der Anfrage offene Spanne 20–29 bleibt grün.
- Kopflabel auf die kurze Anzeige [GESUCHT - Wantedpunkte] mit denselben Punktfarben angepasst; native Namenssichtbarkeit, Fahrzeugunterstützung und Polizeiberechtigung beibehalten.
- /speed auf den neuen flachen /su-Katalog umgestellt: direkten Geschwindigkeitsverstoß ab 20 km/h mit jetzt 8 Wantedpunkten auswählen und die geprüfte Spieler-ID automatisch absenden.
- Entfallenen Kategorie-Dialog nicht mehr vorausgesetzt; Schutz vor fremden Dialogen, doppelten Antworten, Zeitüberschreitung und unberechtigter Nutzung beibehalten.
- Hafenarbeiter als achtzehnte Jobdefinition ergänzt. Die normale Lohnmeldung mit dem Prefix `Hafenarbeiter:` wird als Einkommen erfasst; `/jobskills` kann die Punkte dieses Jobs ebenfalls übernehmen, auch beim Start-Sync. Der Skill-Tree umfasst Mule-LKW (25), Hafenkran/Yankee-LKW/Skin (100), Hochregal/Gefahrgut (300), Lohn +10% (500), Business San Fierro Port Authority (750), Lohn +25% (1000), Job-Achievement (1500) und Gabelstapler kaufbar (2000).
- Startmeldung und Menüversion auf 0.1.4 angehoben; Credits perkys & edited by KOBiRO erhalten.
- Neue Parser-, Darstellungs- und Speed-Regressionen sowie Gesamttests und Release-Build vorgesehen; tatsächlich ausgeführte Prüfungen stehen im v0.1.4-Prüfnachweis.
- Bestehende Spray-/Flaggentouren, bearbeitbare Spray-Liste, GPS und Browser erhalten; frühere Veröffentlichungen und Desktop-Exporte nicht überschrieben.
'''

def update_history_header(text):
    text,n=re.subn(r'(?m)^# [^\n]*',lambda _:'# Änderungen am Perkys Binder – '+TITLE,text,count=1)
    status=('Stand: 18. November 2026, **v0.1.4 mit neuem Wantedsystem und flachem Speed-Katalog**. '
            'Die Abschnitte 1 bis 36 dokumentieren die früheren Stände; Abschnitt 37 ergänzt v0.1.4.')
    text,m=re.subn(r'(?m)^Stand: [^\n]*',lambda _:status,text,count=1)
    if n!=1 or m!=1:raise ValueError('Expected changelog title and current status')
    return text

def main():
    notes='# '+TITLE+'\n\n## Wantedanzeige und /speed\n\n'+DETAIL+'''
## Paket übernehmen

Der neue Desktop-Ordner `NLBinder-v0.1.4` enthält `NLBinder.asi`, den vollständigen
aktuellen Quellcode und die Changelogs. GTA vollständig beenden, die bisherige
ASI ersetzen und neu starten. Persönliche GPS- und Spray-Dateien gehören nicht
zum veröffentlichten Quellcodepaket und werden von diesem Export nicht ersetzt.
Die gepinnte Browser-Runtime bleibt cef156-r1.

[Prüfumfang](https://github.com/Kobiro57/PerkysBinderChangelog/blob/v0.1.4/docs/review/r31-PRUEFUNG-DE.md) ·
[Prüfnachweis](https://github.com/Kobiro57/PerkysBinderChangelog/blob/v0.1.4/docs/review/r31-validation.json)
'''
    review='''# Prüfumfang v0.1.4 – 18. November 2026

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
'''
    readme='# NLBinder – PerkysBinderChangelog\n\nAktueller Stand: **'+TITLE+'**.\n\n'+DETAIL+'''
- [Fertige ASI und Dokumentation](https://github.com/Kobiro57/PerkysBinderChangelog/releases/tag/v0.1.4)
- [NLBinder.asi](dist/NLBinder-0.1.4/NLBinder.asi)
- [Bedienung](docs/NLBinder-0.1.4-DE.md)
- [Wanted-Daten](include/WantedListTracker.h)
- [Wanteddarstellung](include/WantedPresentation.h)
- [Speed-Ablauf](src/SpeedTicketFlow.cpp)
- [Gesamt-Changelog](docs/review/CHANGELOG-DE.md), [TXT](docs/CHANGELOG-GESAMT.txt)
- [Forumtext](docs/FORUM-CHANGELOG-v0.1.4.txt)
- [Forum-Installation und Speicherorte](docs/FORUM-INSTALLATION-DE.md)
- [Dateiliste](docs/FORUM-DATEILISTE.txt)
- [Eigener Forum-/Installationsquellcode](dist/NLBinder-0.1.4/FORUM-INSTALLATION-QUELLCODE/README.md)
- [Prüfumfang](docs/review/r31-PRUEFUNG-DE.md), [Ergebnisse](docs/review/r31-validation.json)
- [Änderungen seit v0.1.3](https://github.com/Kobiro57/PerkysBinderChangelog/compare/v0.1.3...v0.1.4)
- [Originalvergleich](docs/review/DATEIVERGLEICH.md)

Der vollständige aktuelle Quellstand und die Changelogs liegen auch im
Desktop-Ordner NLBinder-v0.1.4. Frühere Exporte und Veröffentlichungen bleiben erhalten.
'''
    for name,data in [('docs/NLBinder-0.1.4-DE.md',notes),('docs/review/r31-PRUEFUNG-DE.md',review),
                      ('build/README-GITHUB-r31.md',readme),('docs/FORUM-CHANGELOG-v0.1.4.txt',POST)]:
        (R/name).write_text(data,encoding='utf-8',newline='\n')
    (R/'docs/review/README-GITHUB.md').write_text(re.sub(r'\]\((docs/|dist/|res/|include/|src/)',r'](../../\1',readme),encoding='utf-8',newline='\n')
    p=R/'docs/review/CHANGELOG-DE.md';s=update_history_header(p.read_text(encoding='utf-8-sig'))
    if '## 37. Veröffentlichung v0.1.4' not in s:s=s.rstrip()+'\n'+HISTORY
    p.write_text(s,encoding='utf-8',newline='\n')
    p=R/'docs/review/PRUEFUNG-DE.md';s=p.read_text(encoding='utf-8-sig')
    if '## Aktueller Stand v0.1.4' not in s:
        s=s.replace('## Aktueller Stand v0.1.3','## Vorheriger Stand v0.1.3',1)
        first,_,rest=s.partition('\n')
        p.write_text(first+'\n\n## Aktueller Stand v0.1.4 – 18. November 2026\n\nNeues Wantedsystem und Speed-Katalog: [Prüfumfang](r31-PRUEFUNG-DE.md), [Ergebnisse](r31-validation.json).\n'+rest,encoding='utf-8',newline='\n')
    p=R/'docs/BUILD-README.md';s=p.read_text(encoding='utf-8-sig')
    wanted='- **Police Wanted Labels** — Wanted rows show current SA-MP ID, wanted level, wanted points and crime count. Point colors are green below 30, orange at 30–39 and red from 40. Nearby labels use the same colors and follow actual native name visibility, including vehicle occupants; SAPD/LSPD access remains required.'
    s=re.sub(r'(?m)^- \*\*Police Wanted Labels\*\*[^\n]*',lambda _:wanted,s)
    speed='- **Speed Tickets** — `/speed` selects the exact speeding offence from the flat `/su` catalogue (20 km/h threshold, 8 wanted points), then automatically submits the verified player ID. Unexpected dialogs and role loss remain guarded.'
    if '- **Speed Tickets**' in s:s=re.sub(r'(?m)^- \*\*Speed Tickets\*\*[^\n]*',lambda _:speed,s)
    else:s=s.replace(wanted,wanted+'\n\n'+speed,1)
    p.write_text(s,encoding='utf-8',newline='\n')
    print('Documented v0.1.4 Wanted data, point colors and flat speed catalogue; full history section 37')

if __name__=='__main__':main()
