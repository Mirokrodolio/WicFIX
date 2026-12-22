# WicFix

**Behebt alte Fehler von World in Conflict, und ihr könnt die ganze Kampagne zu zweit spielen.**

[English version](README.md)

![WicFix: Koop-Kampagne, Überleben, Missionseditor, Cheats und Komfort, Fehlerbehebungen, Installation, Fragen und Antworten](bild/wicfix_info_de.jpg)

WicFix ist ein kostenloses Fanprojekt für **World in Conflict: Complete Edition (GOG)**. Du brauchst das Spiel selbst, WicFix enthält keine Spieldateien. Das Menü gibt es auf Deutsch und Englisch, es richtet sich nach der Sprache deines Spiels.

## Installieren

1. Lade das ZIP von der [Release-Seite](https://github.com/Mirokrodolio/WicFIX/releases).
2. Rechtsklick auf das ZIP, Eigenschaften, falls vorhanden „Zulassen“ anhaken, OK. Dann entpacken.
3. Schließe das Spiel, starte `WicFix-Setup.exe` und klick auf **Installieren**.
4. Starte das Spiel wie immer. WicFix hat einen eigenen Eintrag im Hauptmenü. In einer Mission öffnet die Taste **Ende** das kleine Menü.

![Das Setup-Fenster](bild/setup_de.png)

Das Setup gibt es auf Deutsch und Englisch. Es findet die GOG-Version selbst und zeigt, was es ändern wird. Es prüft zuerst die `wic.exe` und bricht bei einer nicht unterstützten Version ab. Es legt eine Sicherung der `wic.exe` im Ordner `WicFix-Backup` an, setzt den 4-GB-Patch und kopiert die `version.dll` (das ist WicFix) in den Spielordner.

Nach „Überprüfen / Reparieren“ in GOG Galaxy fehlt der 4-GB-Patch wieder. WicFix sagt dir das im Spiel. Starte das Setup dann noch einmal.

## Entfernen

Schließe das Spiel, starte `WicFix-Setup.exe` und klick auf **Deinstallieren**. Das Setup macht seine Änderungen rückgängig und stellt die ursprüngliche `wic.exe` wieder her. Wurde die `wic.exe` inzwischen geändert, zum Beispiel durch ein GOG-Update, bleibt die neuere Datei.

**Nur prüfen** schaut sich die Installation an und ändert nichts.

## Was drin ist

### Fehlerbehebungen

- **Speicher:** Das Spiel darf 4 GB statt 2 GB nutzen. Abstürze wegen „zu wenig Speicher“ werden seltener.
- **Neue Prozessoren:** Auf PCs mit mehr als 16 Threads stürzte das Spiel ab. Das ist behoben.
- **Briefing:** In manchen Missionen beginnt das Original, bevor der Erzähler fertig ist. Jetzt wartet die Mission auf deinen Klick.
- **DirectX 10:** Mehrere bekannte Abstürze sind behoben, und die Einstellung bleibt nach einem Neustart an.
- **Spielstände:** Liegt dein Dokumente-Ordner auf einem Netzlaufwerk, kannst du einen anderen Ordner wählen (`DocumentsFolder` in der `wicfix.ini`).
- **Technik:** Bildrate begrenzen, Logo-Videos überspringen, Alt+Enter sperren, Mausgeschwindigkeit von Windows behalten, größere Sichtweite.

### Kampagne zu zweit

- Spielt die 20 Missionen der Kampagne zusammen, mit Einsatzbesprechung, Filmen und Orden.
- Im Heimnetz erscheint deine Lobby von selbst auf dem anderen PC.
- Übers Internet schickt der Host einen Einladungscode, zum Beispiel im Chat. Hamachi oder ein anderes VPN braucht ihr dafür nicht. Das ist neu und zwischen zwei Haushalten noch nicht ausprobiert, Rückmeldungen sind willkommen.
- Bricht die Verbindung ab, kann dein Mitspieler wieder in die laufende Mission.
- Der Host wählt Mission, Schwierigkeit und Regeln und entscheidet, ob der Mitspieler Cheats benutzen darf.
- Ihr braucht beide das Spiel und dieselbe WicFix-Version. Speichern mitten in einer Koop-Mission geht nicht.

### Überleben

Wähle eine von 29 Karten und halte durch, während die Wellen stärker werden, allein oder zu zweit.

### Missionseditor

Baue deine eigene Mission auf der echten Karte: Truppen, Wege, Ziele und ein Zeitplan, der zeigt, wer wann kommt. Teile sie als Code oder als Datei.

### Cheats und Komfort

- Schnellspeichern, Schnellladen und automatisches Speichern.
- Spieltempo und eine taktische Pause, in der du weiter Befehle geben kannst.
- Mehr Einheiten, alle Hilfswaffen, kostenlose Verstärkung, freie Kamera und mehr.
- Alle Cheats sind aus, bis du sie einschaltest.

## Fragen und Antworten

**Kann ich das rückgängig machen?**
Ja. Starte das Setup noch einmal und klick auf Deinstallieren, siehe oben.

**Welches Spiel brauche ich?**
World in Conflict: Complete Edition. Getestet ist die GOG-Version 1.0.1.1, Steam und die Ladenversion nicht.

**Wie spielen wir ohne Hamachi zusammen?**
Einer öffnet eine Lobby, der andere tritt bei. Im Heimnetz findet ihr euch von selbst. Übers Internet klickt der Host auf „Mit Code einladen“ und schickt den Code. Bei manchen Routern bekommt der andere eine kurze Antwort, die der Host eingibt. Sind beide Router sehr streng, klappt der direkte Weg vielleicht nicht. Erlaubt dann in einem der Router UPnP oder nutzt ein VPN.

**Geht WicFix ins Internet?**
Nur wenn du mit einem Einladungscode spielst. WicFix hat keinen eigenen Server. Um deine öffentliche Adresse zu erfahren, fragt es öffentliche STUN-Server (Google, Cloudflare, Nextcloud, sipgate). Danach reden die beiden PCs direkt miteinander. Windows fragt vielleicht, ob die Firewall das Spiel durchlassen soll.

**Kann ich gegen andere Leute cheaten?**
Nein. Cheats gehen allein, in deinem eigenen Koop-Spiel und in LAN-Spielen gegen Bots. Kommt ein anderer Mensch in so ein LAN-Spiel, gehen sie aus. In Internet-Partien gehen sie nie.

**Warum warnt mich Windows?**
Die Dateien sind nicht signiert, Windows kennt sie also nicht. In dem Fenster zeigt „Weitere Informationen“ den Knopf, mit dem du das Setup trotzdem startest. Manche Virenscanner sind bei einer `version.dll` neben einem Spiel vorsichtig. Der Quellcode liegt hier. Du kannst ihn lesen und WicFix selbst bauen.

**Was ist mit meinen alten Spielständen?**
Sie bleiben, wo sie sind, WicFix ändert sie nicht. Schnellspeicherungen stehen als normale Spielstände in der Liste des Spiels.

**Hat das eine KI gemacht?**
Siehe nächster Abschnitt.

## So ist WicFix entstanden

KI hat mir bei WicFix geholfen, aber sie hat es nicht allein gebaut. Ich weiß, wie man Prompts schreibt, und habe die Ergebnisse mit meinem eigenen Programmierwissen gegengeprüft. Alles habe ich selbst im Spiel getestet, so viel und so lange wie möglich.

Fehler gefunden? Öffne ein „Issue“ und hänge die `wicfix.log` aus dem Spielordner an.

## Selbst bauen

Du brauchst die kostenlosen Visual Studio 2022 Build Tools mit C++. Starte `src/build.cmd`, dann `src/setup/build_setup.cmd`. Heraus kommen `src/out/version.dll` und `src/out/WicFix-Setup.exe`.

## Danke

- **Nukem9 und Tenerefis** haben für [WIC-Client](https://github.com/Nukem9/WIC-Client) (LGPL-3.0) mehrere der alten Abstürze aufgespürt. WicFix nutzt diese Fixes.
- **Cryswar** hat für [coop-anything](https://github.com/cranebeaker/coop-anything) (MIT) herausgefunden, wie zwei Spieler überhaupt eine Kampagnenmission starten können. Darauf baut der Koop auf.

Einzelheiten: [THIRD_PARTY.md](THIRD_PARTY.md).

## Lizenz

[LGPL-3.0](LICENSE). Du darfst WicFix nutzen, ändern und weitergeben. Veröffentlichst du eine geänderte Fassung, muss auch deren Quellcode öffentlich sein.

---

Inoffizielles Fanprojekt, keine Verbindung zu Massive Entertainment, Ubisoft oder GOG. World in Conflict ist eine Marke ihres Inhabers.
