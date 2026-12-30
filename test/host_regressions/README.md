# Host regressions for Cardputer ADV

Run `python3 test/host_regressions/run.py` from the repository. Requires Python 3
and Clang with AddressSanitizer and UndefinedBehaviorSanitizer. Set `CXX` to use
another compatible compiler. The runner uses a temporary build directory and
removes it afterward.

## Visual review

On macOS, run `python3 test/host_regressions/gallery.py` to capture the production
CardGFX screens in `audits/design/gallery/`. Pass an output directory to keep
separate sets for comparison. The gallery uses the same hardware mocks and
the system ImageIO framework. Each PNG shows the 240×135 RGB565 framebuffer
at 4× scale with no smoothing. Review the longest profile name, a full host
list, both board styles, low time, pair code and game results alongside the
common paths.

## Test coverage

The tests compile the real engine, CardGFX input/routing/rendering, chess and lobby
scenes, clocks, storage codecs, puzzle persistence, and profile logic. Hardware
mocks provide M5 keyboard state, time/randomness, display output, NVS I/O and
ESP-NOW transport. This does not verify physical
keyboard scanning, flash durability, radio delivery, or display output on a device.

Coverage:

- Sort all 218 legal moves in a promoted-piece position without corrupting memory,
  losing a move, or duplicating one.
- Score checkmate, stalemate, the 50-move rule, and insufficient material at the
  search horizon; bound checking extensions and handle clock rollover.
- Standard starting-position perft depth 4: 197,281 nodes.
- Repetition with uncapturable, capturable, and pinned en passant targets.
- Per-side mating material, including cooperative enemy blocking pieces and
  multiple bishops of one square color.
- Held-key repeat, equal-count key swaps, Fn modifiers, and side-button state.
- Completely offscreen and partially clipped lines, including extreme arguments.
- Puzzle animation/input ordering, opponent autoplay ownership, retry feedback,
  actual-position move notation, requiring the player's final move and reloading
  progress after solving each puzzle.
- Both meanings of an ambiguous Chess960 king destination, cancellation,
  stale board focus behind the choice dialog and capture classification
  across all 960 starts.
- Overlapping widgets, pair-code pixels after retries, send failure and focus
  changes, mutual confirmation in both orders, cancellation, timeout and loss
  of the first host heartbeat.
- Two simulated peers with independent storage, lost moves and acknowledgements,
  interrupted time gifts, simultaneous quits, crossed draw replies and flag falls.
- Input already queued when a pair code or draw offer opens, including Help
  changing into a draw offer on the same widget.
- Home menu focus through an idle blink, dense menus, capture cursor markers,
  puzzle hints, review with no moves and fixed clocks during wireless notices.
- Immediate local and online input during timed slides and AI time management
  under an open Leave Game dialog and near the flag.
- A real v1 save upgraded by Resume, with complete moved-piece records and undo.
- The [M5Launcher hardware test](../../docs/M5LAUNCHER_HARDWARE_TEST.md) move
  sequence across fresh scenes, with a second app's save in mock NVS. Use the
  hardware procedure to check actual app switching and flash retention.
- A failed v1 AI migration followed by puzzle, Local, AI and online play, and the rendered
  move panel after returning to a saved game from a puzzle.
- Failed NVS reads, writes and erases, puzzle retries and incompatible records,
  storage recovery during discard, queued input at game exit and conflicting journals.
- Local timeout results and peer acceptance/rejection of timeout results.
- A generated 260-ply game that stays live without captures where possible,
  retains the latest 250 plies, and adjudicates subsequent repetition.

Also run `pio test -e native`. Its storage suite checks save truncation, CRC and
field validation, v1-v6 compatibility, v7 recent-history round trips, and migration
of a legacy overflow prefix. Firmware compilation is `pio run -e cardputer-adv`.
