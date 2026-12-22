# Parts and ideas from other projects

WicFix itself is under the GNU Lesser General Public License, version 3 (`LICENSE`, it adds to the GPL in `LICENSE.GPL-3.0`).

## WIC-Client by Nukem9 and Tenerefis, LGPL-3.0

https://github.com/Nukem9/WIC-Client

Several crash fixes in `src/wicfix.c` are ported from it. They are marked with "Nukem9" in the code.

## coop-anything by cranebeaker and contributors, MIT

https://github.com/cranebeaker/coop-anything, folder `games/world-in-conflict`

The four changes that let a LAN host start a campaign mission (hooks SPFLAG, SCRIPT, PLAYER and ROLE in `src/coop.c`) were found there by Cryswar.

```
MIT License

Copyright (c) 2026 cranebeaker and contributors

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## World in Conflict

WicFix contains no files of the game. It loads pictures and sounds from the player's own installation while the game runs.
