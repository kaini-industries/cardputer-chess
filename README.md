# Cardputer ADV Chess

A chess game for the M5Stack Cardputer Advance featuring local pass-and-play, AI opponent, wireless multiplayer via ESP-NOW, Chess960, timed games, and puzzles. Built with the [CardGFX](lib/cardgfx/README.md) UI framework.

[**Install with M5Launcher**](#m5launcher) · [Open in M5Burner](https://burner.m5stack.com/?firmware=1897200000000000935&source=explore) · [GitHub releases](https://github.com/kaini-industries/cardputer-chess/releases) · [Installation and saved games](#installation)

[![Cardputer Chess on M5Burner. A ruby-crowned pixel Queen stands between two knights on a castle chessboard.](img/m5burner-queen.png)](https://burner.m5stack.com/?firmware=1897200000000000935&source=explore)

## What's new in v0.23.0

Install Chess from microSD alongside other apps using the [M5Launcher image](#m5launcher). The game, save format and wireless protocol are unchanged from v0.22.0. See the [v0.23.0 release notes](docs/releases/v0.23.0.md).

## The arcade lobby

A pixel-art Queen welcomes you to the arcade lobby. The teal and ivory board has distinct capture markers, separate clocks, a two-column scorebook and keyboard hints that change as you play. The [v0.22.0 release notes](docs/releases/v0.22.0.md) cover the redesign, wireless result fixes and save recovery.

<p>
  <img src="img/arcade-home.png" width="48%" alt="Home screen with a silver-haired Queen in a ruby crown and a highlighted Pass &amp; play option">
  <img src="img/arcade-game.png" width="48%" alt="Timed game with separate clocks and side-by-side White and Black moves">
</p>

These previews show the game at four times the display resolution. The [original device photo](img/chess.jpeg) shows an earlier interface.

Both devices use a six-digit pair code and authenticated ESP-NOW packets. Upgrade both Cardputers together for protocol v7. Timed local and AI games save the running clock about every five seconds. A king with two knights against a lone king counts as a draw. Puzzle categories open the first unsolved puzzle of that type. Full premoves and complete-game replay archives remain deferred.

## Features

- Full chess rules: castling, en passant, pawn promotion, check/checkmate/stalemate detection
- 50-move rule and insufficient material draw detection
- **Chess960** (Fischer Random) variant with all 960 starting positions
- **Time controls**: Bullet (1+0), Blitz (3+2, 5+3), Rapid (10+0), or untimed
- Five game modes: local pass-and-play, vs AI, wireless multiplayer (host/join), and puzzles
- AI opponent with three difficulty levels and an opening book
- Wireless multiplayer over ESP-NOW with named opponents and acknowledged, session-scoped moves
- Draw offers and an optional **+15 seconds** gift in timed online games
- Up to four persistent player profiles with statistics and 16 recent completed-game summaries
- **Puzzle mode** with mate-in-1, mate-in-2, and tactical puzzles with progress tracking
- **Pixel art sprites** with toggle to classic letter rendering (press **B**)
- **Black & white board** toggle for high-contrast play (press **T**)
- Animated piece movement between turns
- **Move review mode** — step through the game's move history
- Move history panel with standard algebraic notation (SAN)
- Persistent game saving — games auto-save after each move and survive power cycles
- Undo support in untimed local and AI games
- Resign and draw-offer support (online mode)
- Status bar showing current turn, move number, check/game-over indicators, and clock

## Game Modes

Use **;** and **.** to move up and down, then **Enter** to choose the highlighted option. If a saved game exists, **Resume** appears first.

| Mode | Description |
|------|-------------|
| **Resume** | Continue a previously saved game (only shown when a save exists). |
| **Pass & play** | Share one device. The board rotates after each move so the current player's pieces are at the bottom. |
| **Play vs AI** | Play against the computer. Choose variant, time control, difficulty (Easy/Medium/Hard), and your color (White/Black). |
| **Host game** | Broadcast a game over ESP-NOW and wait for an opponent to join. Choose variant and time control before hosting. Host plays White. |
| **Join game** | Scan for nearby hosts. The list shows each host's profile name, MAC suffix, variant, and time control. Select a host to connect. Joiner plays Black. |
| **Profiles** | Create, rename, activate, or delete up to four profiles; inspect statistics and recent completed-game summaries. |
| **Puzzles** | Solve chess puzzles organized by category (mate-in-1, mate-in-2, tactics). Progress is saved across sessions. |

Starting a new Local or AI game asks before replacing an existing resumable game. Online games and puzzles leave that save intact; online sessions themselves are not resumable because the connection cannot survive a power cycle.

### Lobby Flow

To start a local game, play the computer or host a wireless game, make these choices in the lobby.

1. **Variant** — Standard or Chess960
2. **Time Control** — Untimed, 1+0, 3+2, 5+3, or 10+0
3. **Mode-specific** — Local games choose White and Black participants; AI games continue to difficulty and color selection

Each step has a **Back** button to return to the previous choice.

When joining, the joiner skips setup entirely — the host's variant and time control are shown in the host list and applied automatically on connect.

## Chess960

Chess960 (Fischer Random Chess) randomizes the back-rank piece placement while preserving castling compatibility. All 960 legal starting positions are supported. When selected, a random position is generated for each game.

Castling in Chess960 follows the standard "king ends on c1/g1" convention regardless of the rook's starting position.

## Time Controls

| Preset | Initial Time | Increment |
|--------|-------------|-----------|
| **1+0** (Bullet) | 1 minute | None |
| **3+2** (Blitz) | 3 minutes | +2 seconds per move |
| **5+3** (Blitz) | 5 minutes | +3 seconds per move |
| **10+0** (Rapid) | 10 minutes | None |

White's clock starts when the board is ready. Completing a move stops the mover's clock, adds the increment and starts the opponent's clock. A player who runs out of time loses unless the opponent lacks mating material. Saved games include the clock state.

In timed pass-and-play, the board flips as soon as you move. Your opponent can move the cursor or select a piece immediately, even during the slide. With 250 ms or less left, the slide is skipped. The computer starts its timed turn without waiting for an animation and reserves time to play its move.

In online games, each device is authoritative for its local player's clock. Moves carry the mover's post-increment time, while heartbeats correct the active remote clock.

## Profiles and Recent Games

The **Profiles** lobby menu supports up to four named players. The active profile supplies the name advertised over ESP-NOW and is used automatically for AI and online statistics. Local pass-and-play lets you select a profile or Guest independently for White and Black.

The history view stores the 16 most recent completed-game summaries: participants, result, finish reason, mode, variant, time control, ply count, and final clock values. It is intentionally a lightweight results history, not a full saved-game replay archive.

## AI Opponent

| Difficulty | Search Depth | Time Limit | Notes |
|------------|-------------|------------|-------|
| **Easy** | 2 | 200ms | 30% chance to pick a random legal move |
| **Medium** | 4 | 1s | Standard play |
| **Hard** | 6+ | 3s | Iterative deepening for maximum depth within time |

The AI uses alpha-beta pruning with move ordering (captures scored by MVV-LVA, promotions prioritized) and quiescence search to avoid the horizon effect. Positional evaluation uses piece-square tables. An opening book provides variety in standard games.

## Puzzle Mode

Puzzles are organized into three categories:

- **Mate in 1** — Find the checkmate in one move
- **Mate in 2** — Find the forcing sequence (you make 2 moves, opponent responds between)
- **Tactics** — Find the best move or combination

The puzzle menu shows overall progress (solved/total) and per-category counts. A **Next** button jumps to the first unsolved puzzle.

In multi-move puzzles (mate-in-2, tactics), the opponent's response is auto-played after a short delay. If you play the wrong move, the board resets to try again.

### Puzzle Controls

| Key | Action |
|-----|--------|
| **H** | Hint — first press highlights the source square, second press adds the destination |
| **S** | Skip to next puzzle |
| **Esc** | Deselect piece (if selected) or exit to lobby |

## Wireless Multiplayer

ESP-NOW is a connectionless WiFi peer-to-peer protocol — no router or network setup needed. Both devices just need to be within WiFi range (~30m indoors). Pairing times out after 60 seconds.

The host broadcasts every 500 ms. The joiner sees the host's profile name, MAC suffix, variant and time control. Compare the six digits on both screens before choosing **Match**. The host starts White's clock after both players confirm. The joiner waits for the host's first game heartbeat before entering play. Canceling or timing out before the game starts leaves player statistics unchanged.

During play, each protocol-v7 packet carries a game and session ID and a truncated HMAC. Both devices check the selected peer, move order and board state. After a dropped link, choose **Wait** to reconnect. Pending moves are retried automatically, and a resignation waits behind earlier actions such as a time gift.

**Quit** requests a resignation. The device records the loss after confirmation. If both players resign at once, the player whose turn it was resigns first. Leaving before confirmation can leave the result unscored on your device.

Both devices must run a protocol-v7 build with matching draw rules. Versions v0.22.0 and v0.23.0 use the same rules for simultaneous resignations, draw responses and timeouts. Earlier protocols, including v6, are rejected.

## Controls

### In Game

| Key | Action |
|-----|--------|
| **;** or **FN + ;** | Move cursor up |
| **.** or **FN + .** | Move cursor down |
| **,** or **FN + ,** | Move cursor left |
| **/** or **FN + /** | Move cursor right |
| **Enter** | Select piece / confirm move |
| **Space** | Cycle through all legal destination squares for the selected piece |
| **Esc**, **Delete**, or **Backspace** | Cancel the selected move; idle **Esc** opens the Leave Game dialog in Local/AI games |
| **U** | Undo last move (untimed local/AI games only) |
| **N** | Open the Leave Game dialog immediately (local/AI only) |
| **R** | Resign with confirmation on your turn (online only) |
| **D** | Offer a draw (online only) |
| **G** | Give the opponent 15 seconds, with confirmation (timed online games only) |
| **V** | Enter move review mode during an untimed Local/AI game |
| **B** | Toggle between pixel art sprites and letter pieces |
| **T** | Toggle black & white board colors |
| **F** | Flip board orientation |
| **H** or **I** | Open contextual controls help (**H** remains Hint in puzzles) |

> The Cardputer has no hardware arrow keys. The `;` `,` `.` `/` keys are mapped to arrows at the framework level, so they work as directional controls in all scenes.

After selecting a piece, directional controls jump between its legal destination squares instead of stepping through every board cell. **Space** cycles the same unique destinations in display order. Press **Esc**, **Delete**, or **Backspace** to return the cursor to the selected piece and cancel the selection.

The Leave Game dialog keeps the clock running. In a timed AI game the computer can still move, which starts your clock. **Stay** returns to play. **Menu** discards the saved game. If the discard fails, you can retry or return to play.

### In Review Mode

Step through the game's move history to analyze past positions.

| Key | Action |
|-----|--------|
| **,** | Step backward one move |
| **.** | Step forward one move |
| **Esc** | Exit review mode |
| **N** | Open the Leave Game dialog during a live Local/AI game |

The top-left review value is labeled **Ply current/total**. The top-right value is a White-relative evaluation in pawns (`Eval +0.35` favors White, `Eval -0.35` favors Black), or a clear `Mate W`, `Mate B`, or `Draw` result. Review mode is accessible during untimed Local/AI play (press **V**) or from the game-over dialog via the **Review** button. Live timed and online review is deferred until game over so it cannot pause a competitive clock or replace the synchronized network position with a historical board.

### In Lobby

| Key | Action |
|-----|--------|
| **;** **.** or **,** **/** | Navigate menu buttons |
| **Enter** | Select |
| **Esc** | Go back / cancel hosting/joining |

### Promotion

When a pawn reaches the back rank, a dialog appears with four choices: Queen, Knight, Rook, Bishop. Use **,** **/** to navigate, **Enter** to confirm, or **Esc** to return to move selection.

### Game Over

When checkmate, stalemate, 50-move rule, insufficient material, threefold repetition, or time-out is detected, a dialog offers:

- **Menu** / **Lobby** — return to the lobby
- **Review** — enter review mode to step through the game

The side-button **Esc** shortcut returns directly to the lobby from a game-over dialog.

## Installation

These instructions are for the **M5Stack Cardputer Advance with 8 MB flash**.

**A full installation can erase saved games, profiles, results, puzzle progress and settings.** If your device runs M5Launcher, use its SD menu. For an existing standalone Chess installation with a compatible partition layout, use the [app-only update](#standalone-flashing) without erasing flash.

### M5Launcher

If your Cardputer Advance already runs [M5Launcher](https://github.com/bmorcelli/Launcher/wiki/Obtaining-binaries-to-launch), follow these steps.

1. Copy `cardputer-chess-0.23.0-m5launcher.bin` from the [release files](#release-artifacts) to a microSD card and insert the card.
2. Press **Enter** at the Launcher start screen. Open **SD**, select the file and choose **Install**. Launcher chooses the flash slot. **Writing directly to `0x10000` would overwrite Launcher.**
3. Start Chess and check that the lobby shows **v0.23.0**.

Chess saves local and AI games after each move. To switch apps, wait for the move to finish and restart from the board. Choosing **Menu** in **Leave game?** discards the save. When you return to Chess, select **Resume**.

Saves use shared flash storage (NVS). Installing Launcher for the first time, erasing flash or running another app that clears NVS can remove them. The [hardware test](docs/M5LAUNCHER_HARDWARE_TEST.md) covers switching apps and resuming a saved game. Physical verification is pending.

### M5Burner

For a standalone install, open [Chess for the Cardputer ADV on M5Burner](https://burner.m5stack.com/?firmware=1897200000000000935&source=explore) by **beatsforthemind**. The verified catalog version is **v0.22.0**. Choose it in Version history and select **Burn to device** for a full installation. This replaces M5Launcher.

We verified the public listing and compared its download with the [GitHub factory image](https://github.com/kaini-industries/cardputer-chess/releases/download/v0.22.0/cardputer-chess-0.22.0-m5-burner.bin). All 1,122,848 bytes matched. Installation on physical hardware remains untested.

Factory image SHA-256 `ecac88c7b9a675f49d35a5da0db140495d970f0207606e6d63741759d719fd5a`

### Release Artifacts

Use files from a single [GitHub release](https://github.com/kaini-industries/cardputer-chess/releases) or [build from source](#build-from-source). The v0.23.0 build stages these files in `release/cardputer-chess-0.23.0/`.

| File | Use |
|------|-----|
| `cardputer-chess-0.23.0-m5launcher.bin` | Install from M5Launcher's **SD** menu. Byte-identical to the application-only image. |
| `cardputer-chess-0.23.0-m5-burner.bin` | Complete standalone factory image. Contains the bootloader, partition table, OTA selector and application. |
| `cardputer-chess-0.23.0-app.bin` | Application-only update for a compatible standalone installation. |
| `firmware.bin` | Compatibility alias of the application-only image. |
| `cardputer-chess-0.23.0-cardputer-advance-flash-bundle.zip` | Advanced/manual recovery bundle containing the individual flash components, a flashing guide, and the versioned application image. |
| `release-manifest.json` | Machine-readable version, source commit, target, protocol, flash layout, component sizes, build-tool versions, and SHA-256 hashes. |
| `SHA256SUMS` | Checksums for verifying every downloadable release artifact. |
| `cardputer-chess-0.23.0-debug.zip` | ELF and map files for crash diagnosis only. |

With all release files in one directory, verify the checksums before flashing.

```bash
shasum -a 256 -c SHA256SUMS
```

### Standalone flashing

**Skip these commands if you use M5Launcher.** The standalone factory image and manual flash bundle use the following offsets.

| Offset | Component |
|--------|-----------|
| `0x0000` | `bootloader.bin` |
| `0x8000` | `partitions.bin` |
| `0xE000` | `boot_app0.bin` (initial OTA selector data) |
| `0x10000` | `cardputer-chess-0.23.0-app.bin` |

For a clean manual factory installation, erase the device and write the
complete image at `0x0000`:

```bash
esptool.py --chip esp32s3 erase_flash
esptool.py --chip esp32s3 write_flash --flash_mode dio --flash_size 8MB \
  0x0000 cardputer-chess-0.23.0-m5-burner.bin
```

To update only the application while retaining compatible saved data, skip the
erase and write the app image at `0x10000`:

```bash
esptool.py --chip esp32s3 write_flash --flash_mode dio --flash_size 8MB \
  0x10000 cardputer-chess-0.23.0-app.bin
```

For this standalone layout, always use `0x0000` for the factory image and
`0x10000` for the app-only image.

### Build from Source

CI uses Python 3.11 and [PlatformIO](https://platformio.org/) Core 6.1.18. Python 3.14 can fail during dependency resolution. Use an isolated environment outside the checkout. A Cardputer Advance is needed only for upload and device testing.

```bash
python3.11 -m venv "$HOME/.venvs/cardputer-chess"
source "$HOME/.venvs/cardputer-chess/bin/activate"
python -m pip install platformio==6.1.18

# Run offline release tests, native tests and host sanitizer regressions
python3 test/release_regressions/run.py
pio test -e native
python3 test/host_regressions/run.py

# Build
pio run -e cardputer-adv
```

For M5Launcher, copy the [Launcher image](#m5launcher) to microSD after the build.

**Optional standalone USB upload** replaces M5Launcher. Use these commands only for a standalone device.

```bash
pio run -e cardputer-adv --target upload

# Open serial monitor (115200 baud)
pio device monitor
```

The build generates the [release artifacts](#release-artifacts) above. The generated
`bin/cardputer-adv/firmware.bin` is a local compatibility copy. Use the
versioned release directory and its checksums for distribution. See
[`docs/RELEASE_CHECKLIST.md`](docs/RELEASE_CHECKLIST.md) for the release and
hardware-validation gates.

## Project Structure

```
.
├── src/
│   ├── main.cpp                # Entry point
│   ├── lobby_scene.h/.cpp      # Pre-game lobby (mode/variant/time select, ESP-NOW pairing)
│   ├── chess_scene.h/.cpp      # Game UI (board, widgets, input, animation, puzzles)
│   ├── chess_types.h           # Piece, Square, Move data types
│   ├── chess_board.h/.cpp      # Board state, make/unmake move
│   ├── chess_rules.h/.cpp      # Move generation, check detection
│   ├── chess_ai.h/.cpp         # AI opponent (alpha-beta with iterative deepening)
│   ├── chess_opening_book.h/.cpp # Opening book for AI variety
│   ├── chess960.h              # Chess960 position generation
│   ├── chess_storage.h/.cpp    # Persistent active-game save/load (ESP32 NVS)
│   ├── chess_clock.h/.cpp      # Deterministic conventional chess clock
│   ├── game_records.h/.cpp     # Profiles, statistics, and result summaries
│   ├── profile_storage.h/.cpp  # CRC-checked profile/history persistence
│   ├── chess_net_protocol.h    # Network message types and protocol
│   ├── esp_now_transport.h/.cpp  # ESP-NOW send/receive layer
│   ├── puzzle_data.h/.cpp      # Embedded puzzle database
│   ├── puzzle_storage.h/.cpp   # Puzzle progress persistence
│   └── chess_sprites.h         # Auto-generated RGB565 piece sprites (from convert_sprites.py)
├── lib/
│   └── cardgfx/                # CardGFX UI framework (see its README)
├── firmware/                   # Legacy/versioned firmware build artifacts
├── release/                    # Clean, version-specific release staging
├── docs/
│   ├── M5LAUNCHER_HARDWARE_TEST.md # Saved game checks across app switches
│   └── RELEASE_CHECKLIST.md    # Release and hardware validation gates
├── pixel_chess_16x16_icons/     # Source PNG sprite sheets
├── convert_sprites.py          # Pre-build script: PNG → RGB565 C header
├── post_build.py               # M5Burner and M5Launcher images, release staging
├── inject_version.py           # Build script to inject firmware version
├── partitions_8MB.csv          # 8MB flash partition table
├── platformio.ini              # Build configuration
└── README.md
```

## Dependencies

| Library | Version | Purpose |
|---------|---------|---------|
| [M5Unified](https://github.com/m5stack/M5Unified) | 0.2.10 | Unified hardware abstraction |
| [M5Cardputer](https://github.com/m5stack/M5Cardputer) | 1.1.1 | Cardputer keyboard and hardware |
| [M5GFX](https://github.com/m5stack/M5GFX) | 0.2.25 (pinned source commit) | Graphics library |
| [IRremote](https://github.com/Arduino-IRremote/Arduino-IRremote) | 4.7.1 | Cardputer infrared dependency |

## License

[MIT](LICENSE)
