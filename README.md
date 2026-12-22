# WicFix

**Fixes old problems of World in Conflict and lets two of you play the whole campaign together.**

[Deutsche Fassung](README.de.md)

![WicFix: co-op campaign, survival, mission editor, cheats and comfort, fixes, installation, questions and answers](bild/wicfix_info_en.jpg)

WicFix is a free fan project for **World in Conflict: Complete Edition (GOG)**. You need your own copy of the game. WicFix contains no game files. The menu is in English and German and follows the language of your game.

## Install

1. Download the ZIP from the [releases page](https://github.com/Mirokrodolio/WicFIX/releases).
2. Right-click the ZIP, choose Properties, tick "Unblock" if it is there, and press OK. Then extract the ZIP.
3. Close the game, start `WicFix-Setup.exe` and click **Install**.
4. Start the game as always. WicFix has its own entry in the main menu. In a mission, the **End** key opens the small menu.

![The setup window](bild/setup_en.png)

The setup is in English and German. It finds the GOG version automatically and shows what it will change. It checks `wic.exe` first and stops if the version is not supported. It makes a backup of `wic.exe` in the folder `WicFix-Backup`, sets the 4 GB patch and copies `version.dll` (that is WicFix) into the game folder.

If you use "Verify / Repair" in GOG Galaxy, the 4 GB patch is gone again. WicFix tells you in the game. Run the setup once more.

## Uninstall

Close the game, start `WicFix-Setup.exe` again and click **Uninstall**. The setup undoes the changes it made and restores the original `wic.exe`. If `wic.exe` was changed in the meantime, for example by a GOG update, the setup leaves the newer file alone.

**Check only** looks at your installation and changes nothing.

## Features

### Fixes

- **Memory:** the game may use 4 GB instead of 2 GB, so "not enough memory" crashes become less frequent.
- **New processors:** the game crashed on PCs with more than 16 threads. WicFix fixes that.
- **Briefing:** in some missions the original game starts before the narrator has finished. Now the mission waits for your click.
- **DirectX 10:** several known crashes are fixed, and the DX10 setting is still on after a restart.
- **Saves:** if your Documents folder is on a network drive or managed by a company, you can choose another folder for profile and saves (`DocumentsFolder` in `wicfix.ini`).
- **Engine options:** frame rate limit, skip the logo videos, block Alt+Enter, keep your Windows mouse speed, larger view distance.

### Co-op campaign for two

- Play the 20 campaign missions together, with briefing, films and medals.
- In a home network your lobby appears on the other PC automatically.
- Over the internet the host sends an invitation code, for example in a chat. You do not need Hamachi or another VPN for this. This part is new and not tried between two homes yet, so please report how it works for you.
- If your partner loses the connection, they can join the running mission again.
- The host chooses mission, difficulty and rules, and decides whether the partner may use cheats.
- Both of you need the game and the same WicFix version. Saving in the middle of a co-op mission is not possible.

### Survival

Pick one of 29 maps and hold out while the waves get stronger, alone or with a friend.

### Mission editor

Build your own mission on the real map: troops, routes, goals and a timeline that shows who arrives when. Share it as a code or as a file.

### Cheats and comfort

- Quicksave, quickload and autosave.
- Game speed and a tactical pause in which you can still give orders.
- More unit types, all tactical aids, free reinforcements, free camera and more.
- All cheats are off until you switch them on.

## Questions and answers

**Can I undo it?**
Yes. Start the setup again and choose Uninstall, see above.

**Which game do I need?**
Your own copy of World in Conflict: Complete Edition. The GOG version 1.0.1.1 is tested. Steam and retail are untested.

**How do we play together without Hamachi?**
One of you opens a lobby, the other joins. In a home network you find each other automatically. Over the internet the host presses "Invite with a code" and sends the code to the other player. With some routers the other player gets a short answer code, which the host enters. If both routers are very strict, the direct way can fail. Then allow UPnP in one of the routers or use a VPN.

**Does WicFix connect to the internet?**
Only when you play with an invitation code. WicFix has no server of its own. To find your public address it asks public STUN servers (Google, Cloudflare, Nextcloud, sipgate). After that the two PCs talk to each other directly. Windows may ask whether the firewall should let the game through.

**Can I use cheats against other people?**
No. Cheats work in single player, in your own co-op game and in LAN games you host against bots. When another human joins such a LAN game, the cheats switch off. They never work in internet matches.

**Why does Windows warn me?**
The files are not signed, so Windows does not know them. In that window, "More info" shows the button to start the setup anyway. Some virus scanners are also careful with a `version.dll` next to a game. The source code is here. You can read it and build WicFix yourself.

**What about my old saves?**
They stay where they are, and WicFix does not change them. Quicksaves are normal saves in the game's own list.

**Was this made by an AI?**
See the next section.

## How this was made

AI helped me build WicFix, but it did not do the job alone. I know how to write prompts, and I checked the results with my own programming knowledge. I tested everything in the game myself, as much and as long as I could.

If you find a bug, please open an issue and attach `wicfix.log` from the game folder.

## Build it yourself

You need Windows and the free Visual Studio 2022 Build Tools with C++. Run `src/build.cmd`, then `src/setup/build_setup.cmd`. The results are `src/out/version.dll` and `src/out/WicFix-Setup.exe`. The tests are in `src/tests`. Many of them need the game to be installed.

## Thank you

- **Nukem9 and Tenerefis** tracked down several of the old crashes for [WIC-Client](https://github.com/Nukem9/WIC-Client) (LGPL-3.0). WicFix uses these fixes.
- **Cryswar** found out for [coop-anything](https://github.com/cranebeaker/coop-anything) (MIT) how two players can start a campaign mission at all. The co-op mode builds on that.

Details are in [THIRD_PARTY.md](THIRD_PARTY.md).

## License

[LGPL-3.0](LICENSE). You may use, change and share WicFix. If you publish a changed version, its source code has to be public, too.

---

Unofficial fan project, not affiliated with Massive Entertainment, Ubisoft or GOG. World in Conflict is a trademark of its owner.
