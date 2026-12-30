# M5Launcher save and resume test

**v0.23.0 hardware status — Not run.** Use a physical 8 MB Cardputer Advance
to verify that Chess can read and update a saved game after another firmware
has run. Record each run with the [release evidence](RELEASE_CHECKLIST.md).

## Setup

- Use a charged test device with M5Launcher 3.1.0 and a second working app
  already installed. Choose an app that leaves shared flash storage (NVS)
  intact. Start with an empty Chess save slot.
- Verify the candidate against `SHA256SUMS`. Copy
  `cardputer-chess-0.23.0-m5launcher.bin` to microSD. On the
  [Launcher start screen](https://github.com/bmorcelli/Launcher/wiki),
  press **Enter**, open **SD**, select that file and install it.
  Let Launcher choose the slot. Never flash directly to `0x10000` on
  this device because it would overwrite Launcher.
- Leave both apps installed throughout the test. Disconnect USB for cold
  boots. Do not erase flash, restore a backup or reformat storage.

## Test

1. Start Chess and confirm **v0.23.0** in the lobby. Select **Pass & play**
   → **Standard** → **Untimed**. Choose the active profile for White and
   **Guest** for Black. If you see **Replace Saved Game?**, choose
   **Keep Save** and stop to avoid overwriting an existing game.
2. Play **1. e4 c5 2. Nf3** (`e2–e4`, `c7–c5`, `g1–f3`). Wait for the
   board to rotate. Verify Black is to move and the move list contains
   three half-moves. Photograph the board and move list.
3. Power the device off and back on directly from the board. Choosing
   **Menu** in **Leave game?** deletes the save. At the Launcher boot
   screen, select the second installed app. Verify it
   reaches its own interface and responds to input.
4. Power off and on again. Choose the installed Chess app from Launcher.
   **Resume** must appear first in the lobby. Select it and compare with
   the photo. Check the pawns on e4 and c5, the white knight on f3, all
   three half-moves and Black to move with Black at the bottom.
5. Play **2... d6** (`d7–d6`). Wait for the board to rotate, cold boot
   again and resume Chess. Verify four half-moves, a black pawn on d6
   and White to move with White at the bottom.

## Result

Pass only if both apps boot, both positions match and no save or storage
error appears. On failure, preserve the device state and capture the failing
step, screen and any error text. Record the date, tester, device revision,
Launcher and second app versions, Chess commit and binary SHA-256, and
the outcome of each resume check. A skipped app switch leaves the test
incomplete.
