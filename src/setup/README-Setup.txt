WicFix 2.3.4 - World in Conflict: Complete Edition (GOG)
======================================================

DEUTSCH
-------
Vorher: Rechtsklick auf das heruntergeladene ZIP > Eigenschaften > "Zulassen" anhaken > OK.
Dann das ZIP entpacken und WicFix-Setup.exe starten. Das Spiel muss dabei geschlossen sein.
Die Sprache stellst du oben rechts im Fenster um.

Meldet sich Windows trotzdem ("Der Computer wurde durch Windows geschützt"): Die Dateien sind
nicht signiert. "Weitere Informationen" zeigt den Knopf "Trotzdem ausführen".

Was das Setup macht:
- Findet das Spiel über GOG. Mit "Ändern" wählst du einen anderen Ordner.
- Prüft wic.exe. Unterstützt ist die GOG-Version 1.0.1.1 (b35). Bei einer anderen
  Version bricht es ab und ändert nichts.
- Setzt den 4-GB-Patch (LAA) auf wic.exe, wenn der Schalter an ist: weniger Abstürze auf großen Karten.
  Vorher legt es eine Sicherung an: WicFix-Backup\wic.exe.orig.
- Kopiert version.dll (WicFix) in den Spielordner. Liegt dort die version.dll eines
  anderen Programms, kommt sie nach WicFix-Backup. Ein neueres WicFix ersetzt es nur,
  wenn du den Schalter dafür anmachst, und sichert es vorher nach WicFix-Backup.
- Bei mehreren Grafikchips (Laptop): stellt in Windows "Hochleistung" für wic.exe ein (Schalter).
- Zeigt Probleme an: Kompatibilitätsmodi wie "Windows XP" (bietet das Entfernen an),
  fehlende DirectX-Dateien, alter Nukem9-Fix, schreibgeschützte "Game Options.txt".
  Andere Einstellungen (als Administrator ausführen, DPI, Vollbildoptimierung) bleiben.
- wicfix.ini legt WicFix beim ersten Spielstart selbst an. Eine vorhandene bleibt unverändert.
Jede Änderung steht in WicFix-Backup\setup-state.ini.

Spielordner schreibgeschützt (z. B. unter C:\Program Files): Das Setup fragt nach
Administratorrechten. Das Spiel selbst läuft aber mit deinen Rechten, also kann WicFix dort
keine wicfix.ini anlegen (Standardeinstellungen) und schreibt sein Log nach
Dokumente\World in Conflict\wicfix.log.

Rückgängig machen: WicFix-Setup.exe starten und auf "Deinstallieren" klicken. Das Setup macht genau das
rückgängig, was es geändert hat. Die Sicherung der wic.exe spielt es nur zurück, wenn
wic.exe seitdem nicht geändert wurde (z. B. durch ein GOG-Update).
Hast du in wicfix.ini "DocumentsFolder" benutzt, bleiben Profil und Spielstände in diesem
Ordner; das Setup sagt dir, wo. Ohne WicFix nutzt das Spiel wieder "Dokumente\World in
Conflict": Kopiere sie selbst dorthin, wenn du sie weiter nutzen willst.

Nach "Überprüfen / Reparieren" in GOG Galaxy fehlt der 4-GB-Patch wieder. WicFix zeigt
das im Spiel an. Dann das Setup einfach noch einmal ausführen.

Ohne Setup (von Hand):
1. version.dll aus dem ZIP in den Spielordner kopieren (dorthin, wo wic.exe liegt). Das ist WicFix.
2. Optional den 4-GB-Patch mit einem anderen LAA-Werkzeug setzen. Ohne ihn läuft WicFix
   auch, zeigt aber im Spiel einen Hinweis.
Entfernen von Hand: version.dll, wicfix.ini, wicfix.log, wicdebug.log und den Ordner
WicFix-Logs aus dem Spielordner löschen (und, falls vorhanden, dieselben Protokolle
aus Dokumente\World in Conflict). Deine eigenen Missionen liegen in
Dokumente\World in Conflict\WicFix\Missions. Das Setup löscht sie nie.


ENGLISH
-------
First: right-click the downloaded ZIP > Properties > tick "Unblock" > OK.
Then extract the ZIP and start WicFix-Setup.exe. The game must be closed.
You can switch the language at the top right of the window.

If Windows still shows a warning ("Windows protected your PC"): the files are not signed.
"More info" shows the button "Run anyway".

What the setup does:
- Finds the game via GOG. With "Change" you choose another folder.
- Checks wic.exe. Supported is the GOG version 1.0.1.1 (b35). For any other version it
  stops and changes nothing.
- Sets the 4 GB patch (LAA) on wic.exe if the switch is on: fewer crashes on big maps.
  It makes a backup first: WicFix-Backup\wic.exe.orig.
- Copies version.dll (WicFix) into the game folder. A version.dll of another program
  there is moved to WicFix-Backup. A newer WicFix is only replaced if you turn on
  the switch for it, and it is saved to WicFix-Backup first.
- With several graphics chips (laptop): sets "High performance" for wic.exe in Windows (switch).
- Shows problems: compatibility modes such as "Windows XP" (offers to remove them),
  missing DirectX files, the old Nukem9 fix, a read-only "Game Options.txt".
  Other settings (run as administrator, DPI, fullscreen optimizations) stay.
- WicFix creates wicfix.ini itself on the first game start. An existing one stays as it is.
Every change is recorded in WicFix-Backup\setup-state.ini.

Game folder not writable (e.g. under C:\Program Files): the setup asks for administrator
rights. The game itself runs with your rights, though, so WicFix cannot create wicfix.ini
there (default settings) and writes its log to Documents\World in Conflict\wicfix.log.

To undo: start WicFix-Setup.exe and click "Uninstall". The setup undoes exactly what it changed.
It only copies the wic.exe backup back if wic.exe was not changed since (e.g. by a GOG update).
If you used "DocumentsFolder" in wicfix.ini, your profile and saves stay in that folder;
the setup tells you where. Without WicFix the game uses "Documents\World in Conflict"
again: copy them there yourself if you want to keep using them.

After "Verify / Repair" in GOG Galaxy the 4 GB patch is gone again. WicFix shows this in
the game. Just run the setup once more.

Without the setup (by hand):
1. Copy version.dll from the ZIP into the game folder (where wic.exe is). That is WicFix.
2. Optionally set the 4 GB patch with another LAA tool. WicFix also runs without it, but
   shows a hint in the game.
To remove by hand: delete version.dll, wicfix.ini, wicfix.log, wicdebug.log and the folder
WicFix-Logs from the game folder (and, if they exist, the same logs from
Documents\World in Conflict). Your own missions are in
Documents\World in Conflict\WicFix\Missions. The setup never deletes them.

Command line:
  WicFix-Setup.exe -Mode Install|Uninstall|Check   -GamePath "<folder>"
  -Yes (take all default answers)   -NoRegistry (no registry changes)
