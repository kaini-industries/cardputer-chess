namespace TurnTests {

void overlappingWidgets() {
    Scene scene;
    Label lower, upper;
    lower.setBounds({0, 0, 12, 12});
    upper.setBounds({6, 6, 12, 12});
    lower.setDrawBg(true);
    upper.setDrawBg(true);
    lower.setBgColor(0x1111);
    upper.setBgColor(0x2222);
    CHECK(scene.addWidget(&lower) && scene.addWidget(&upper));
    Canvas screen;
    CHECK(screen.create(20, 20, false));
    scene.drawWidgets(screen, Themes::Dark);
    CHECK(screen.getPixel(8, 8) == 0x2222);
    lower.setBgColor(0x3333);
    scene.drawWidgets(screen, Themes::Dark);
    CHECK(screen.getPixel(4, 4) == 0x3333);
    CHECK(screen.getPixel(8, 8) == 0x2222);
    upper.setVisible(false);
    scene.drawWidgets(screen, Themes::Dark);
    CHECK(screen.getPixel(8, 8) == 0x3333);
}

void denseMenuPixels() {
    const auto& t = Themes::Dark;
    Canvas screen, line;
    CHECK(screen.create(SCREEN_W, SCREEN_H, false));
    CHECK(line.create(SCREEN_W, FONT_CHAR_H, false));
    auto checkLine = [&](int x, int y, const char* text, uint16_t ink, uint16_t paper) {
        line.fill(paper);
        line.drawText(0, 0, text, ink);
        const int width = line.textWidth(text);
        CHECK(x + width <= SCREEN_W && y + FONT_CHAR_H <= SCREEN_H);
        for (int dy = 0; dy < FONT_CHAR_H; ++dy)
            for (int dx = 0; dx < width; ++dx)
                CHECK(screen.getPixel(x + dx, y + dy) == line.getPixel(dx, dy));
    };
    Modal menu;
    menu.setBounds({0, 0, SCREEN_W, SCREEN_H});
    const char label[] = "01234567890123456789012";
    const char message[] = "0123456789012345678901234567890123456"
                           "7890123456789012345678901234567890123"
                           "45678";
    menu.setTitle(label);
    menu.setMessage(message);
    for (int i = 0; i < Modal::MAX_BUTTONS; ++i) CHECK(menu.addButton(label, nullptr));
    menu.show();
    InputEvent down;
    down.type = EventType::KeyDown;
    down.key = Key::DOWN;
    for (int focus = 0; focus < Modal::MAX_BUTTONS; ++focus) {
        menu.onDraw(screen, t);
        checkLine(24, 4, label, t.fgPrimary, t.bgPrimary);
        for (int i = 0; i < 3; ++i) {
            char wrapped[38]{};
            std::strncpy(wrapped, message + i * 37, 37);
            checkLine(9, 17 + i * 11, wrapped, t.fgSecondary, t.bgPrimary);
        }
        for (int row = 0; row < Modal::MAX_BUTTONS; ++row)
            checkLine(31, 52 + row * 10, label, row == focus ? t.bgPrimary : t.fgPrimary,
                      row == focus ? t.accent : t.bgSecondary);
        menu.onInput(down);
    }
}

void hostCodePixels() {
    ChessScene chess;
    LobbyScene lobby;
    chess.setup();
    lobby.setup(&chess);
    auditIncoming.clear();
    auditSent.clear();
    lobby.startHosting();
    const uint8_t peer[] = {0x02, 0x11, 0x22, 0x33, 0x44, 0x55};
    CHECK(EspNowTransport::instance().addPeer(peer));
    AcceptGameMsg accept;
    accept.header.gameId = lobby.m_gameId;
    std::memcpy(accept.publicKey, kBobPublic, sizeof(kBobPublic));
    injectPacket(&accept, sizeof(accept));
    lobby.onTick(0);
    CHECK(lobby.m_pairCodeVisible);
    CHECK(std::strncmp(lobby.m_menuModal.m_message, "Pair code ", 10) == 0);
    CHECK(std::strlen(lobby.m_menuModal.m_message) == 16);
    Canvas screen, reference;
    CHECK(screen.create(SCREEN_W, SCREEN_H, false));
    // Check both the label and all six characters against the code initially
    // shown. A retry, a reported send failure or a focus change must not
    // replace it, cover a digit or lose the selected action.
    CHECK(reference.create(140, 40, false));
    reference.fill(Themes::Dark.bgPrimary);
    reference.drawText(43, 0, "Pair code", Themes::Dark.fgSecondary);
    reference.drawText(0, 12, lobby.m_menuModal.m_message + 10, Themes::Dark.success, 4);
    auto checkPixels = [&](uint8_t selected = 0) {
        lobby.drawWidgets(screen, Themes::Dark);
        for (int y = 0; y < reference.height(); ++y)
            for (int x = 0; x < reference.width(); ++x)
                CHECK(screen.getPixel(50 + x, 31 + y) == reference.getPixel(x, y));
        CHECK(lobby.m_menuModal.isFocused());
        CHECK(lobby.m_menuModal.selectedButton() == selected);
        for (int row = 0; row < 2; ++row)
            CHECK(screen.getPixel(26, 90 + row * 26) ==
                  (row == selected ? Themes::Dark.accent : Themes::Dark.bgSecondary));
    };
    checkPixels();
    const auto before = auditSent.size();
    for (int retry = 0; retry < 3; ++retry) {
        failNextSend = retry == 1;
        auditNow += 210;
        lobby.onTick(210);
        CHECK(!failNextSend);
        checkPixels();
    }
    CHECK(auditSent.size() == before + 2);
    lobby.m_statusLabel.setText("Game start failed");
    checkPixels();
    InputEvent down;
    down.type = EventType::KeyDown;
    down.key = Key::DOWN;
    lobby.routeInput(down);
    checkPixels(1);
    pressModalButton(lobby.m_menuModal, "Cancel");
    CHECK(!lobby.m_pairCodeVisible);
    auditSent.clear();
}

void startTimed(ChessScene& scene, TimeControl control, bool ai) {
    NvsBlobStore::db.clear();
    scene.setup();
    scene.setTimeControl(control);
    ActiveGameParticipants players;
    players.valid = true;
    players.gameId = 901;
    players.mode = ai ? GameMode::AI : GameMode::Local;
    std::strcpy(players.whiteName, "Alice");
    std::strcpy(players.blackName, ai ? "Computer" : "Bob");
    scene.setParticipants(players);
    if (ai) scene.setAIMode(AIDifficulty::Hard, PieceColor::Black);
    CHECK(CardGFX::scenes().push(&scene));
}

void dialogDuringAITurn() {
    for (bool openWhileThinking : {false, true}) {
        ChessScene scene;
        startTimed(scene, TimeControl::Bullet1, true);
        play(scene, Move{{4,1}, {4,3}});
        if (openWhileThinking) {
            tick(scene, 33);
            CHECK(scene.m_aiThinking);
        }
        key(scene, 'n');
        CHECK(scene.m_exitModal.isVisible());
        tick(scene, 33);
        tick(scene, 33);
        CHECK(scene.m_historyCount == 2 && !scene.m_aiThinking);
        CHECK(scene.m_clock.activeSide() == PieceColor::White);
        CHECK(scene.m_resultOutcome == GameOutcome::None);
        CHECK(scene.m_exitModal.isVisible());
        CHECK(scene.focusChain().focused() == &scene.m_exitModal);
        if (openWhileThinking) {
            key(scene, Key::ENTER); // Stay
            CHECK(scene.m_uiState == ChessScene::UIState::SelectPiece);
            CHECK(scene.focusChain().focused() == &scene.m_boardGrid);
        } else {
            tick(scene, 60000);
            CHECK(scene.m_resultOutcome == GameOutcome::BlackWin);
            CHECK(scene.m_termination == TerminationReason::Timeout);
            CHECK(scene.m_gameOverModal.isVisible() && !scene.m_exitModal.isVisible());
        }
        drainScenes();
    }
}

uint32_t clockCalls;
uint32_t searchClock() {
    if (++clockCalls % 4 == 0) ++auditNow;
    return auditNow;
}

void aiClockReserve() {
    for (uint32_t initial : {1000u, 75u}) {
        ChessScene scene;
        startTimed(scene, TimeControl::Blitz3, true);
        CHECK(scene.m_clock.setRemainingMs(PieceColor::Black, initial, auditNow));
        play(scene, Move{{0,1}, {0,2}}); // 1.a3 is outside the book.
        CHECK(!scene.m_moveAnim.active);
        if (initial == 1000) {
            tick(scene, 250);
            CHECK(scene.m_aiThinking);
        }
        const uint32_t before = auditNow;
        clockCalls = 0;
        auditMillisHook = searchClock;
        tick(scene, 0);
        auditMillisHook = nullptr;
        CHECK(scene.m_historyCount == 2 && !scene.m_aiThinking);
        CHECK(scene.m_clock.remainingMs(PieceColor::Black) > 2000);
        CHECK(scene.m_resultOutcome == GameOutcome::None);
        if (initial == 1000) CHECK(auditNow - before >= 500); // Search actually ran.
        else CHECK(auditNow - before < 20); // No extra frame or full search.
        drainScenes();
    }
}

void timedInput() {
    for (uint32_t remaining : {200u, 60000u}) {
        ChessScene scene;
        startTimed(scene, TimeControl::Bullet1, false);
        CHECK(scene.m_clock.setRemainingMs(PieceColor::Black, remaining, auditNow));
        play(scene, Move{{4,1}, {4,3}});
        CHECK(scene.m_boardFlipped && !scene.m_moveAnim.pendingFlip);
        CHECK(scene.m_moveAnim.active == (remaining > 250));
        tick(scene, 33);
        play(scene, Move{{4,6}, {4,4}});
        CHECK(scene.m_historyCount == 2 && !scene.m_boardFlipped);
        CHECK(scene.m_clock.remainingMs(PieceColor::Black) == remaining - 33);
        CHECK(scene.m_moveAnim.active);
        const auto col = scene.m_boardGrid.cursorCol();
        key(scene, Key::LEFT);
        CHECK(!scene.m_moveAnim.active && scene.m_boardGrid.cursorCol() == col - 1);
        play(scene, Move{{6,0}, {5,2}});
        CHECK(scene.m_historyCount == 3 && scene.m_boardFlipped);
        CHECK(scene.m_resultOutcome == GameOutcome::None);
        drainScenes();
    }
}

void captureCursor() {
    ChessScene game;
    startTimed(game, TimeControl::None, false);
    for (const char* m : {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6"}) {
        play(game, {{uint8_t(m[0] - 'a'), uint8_t(m[1] - '1')},
                    {uint8_t(m[2] - 'a'), uint8_t(m[3] - '1')}});
        tick(game, 300);
    }
    game.m_boardGrid.setCursor(1, 3); // Bb5 can take a6 or c6.
    key(game, Key::ENTER);
    Canvas screen;
    CHECK(screen.create(SCREEN_W, SCREEN_H, false));
    const auto& t = Themes::Dark;
    for (bool sprites : {true, false}) {
        if (!sprites) key(game, 'b');
        for (int file : {0, 2}) {
            key(game, file ? Key::RIGHT : Key::LEFT);
            game.drawWidgets(screen, t);
            const int x = file * 15, other = (2 - file) * 15, y = 45;
            CHECK(screen.getPixel(x, y) == t.error && screen.getPixel(other, y) == t.error);
            for (int i = 5; i <= 9; ++i) {
                CHECK(screen.getPixel(x, y + i) == t.bgPrimary);
                CHECK(screen.getPixel(x + 14, y + i) == t.bgPrimary);
                CHECK(screen.getPixel(other, y + i) == t.success);
            }
        }
    }
    drainScenes();
}

void puzzleHintDisplay() {
    ChessScene puzzle;
    puzzle.setup();
    puzzle.setPuzzleMode(12);
    CHECK(scenes().push(&puzzle));
    key(puzzle, Key::ENTER); // Select the king instead of the rook.
    CHECK(puzzle.m_uiState == ChessScene::UIState::ShowMoves);
    key(puzzle, 'h');
    CHECK(!puzzle.m_selectedSquare.valid() && !puzzle.m_legalMoves.count);
    key(puzzle, 'h');
    Canvas screen;
    CHECK(screen.create(SCREEN_W, SCREEN_H, false));
    const auto& t = Themes::Dark;
    auto checkHint = [&]() {
        puzzle.drawWidgets(screen, t);
        CHECK(puzzle.m_puzzleHintLevel == 2);
        CHECK(screen.getPixel(45, 120) == t.success); // d1
        CHECK(screen.getPixel(45, 15) == t.error);    // d8
    };
    checkHint();
    puzzle.m_boardGrid.setCursor(3, 7);
    key(puzzle, Key::ENTER);
    key(puzzle, Key::ESCAPE);
    key(puzzle, Key::RIGHT);
    checkHint();
    play(puzzle, puzzle.m_puzzleSolution[0]);
    tick(puzzle, 251);
    CHECK(puzzle.m_puzzleAutoPlayPending);
    key(puzzle, 'h');
    CHECK(!puzzle.m_puzzleHintLevel);
    drainScenes();
}

void emptyReview() {
    ChessScene game;
    startTimed(game, TimeControl::Bullet1, false);
    tick(game, 60100);
    CHECK(game.m_termination == TerminationReason::Timeout);
    pressModalButton(game.m_gameOverModal, "Review");
    CHECK(game.m_uiState == ChessScene::UIState::Reviewing && !game.m_historyCount);
    Canvas screen, expected;
    CHECK(screen.create(SCREEN_W, SCREEN_H, false));
    CHECK(expected.create(120, 40, false));
    const auto& t = Themes::Dark;
    game.drawWidgets(screen, t);
    expected.fill(t.bgPrimary);
    expected.drawText(60 - expected.textWidth("No moves played") / 2, 0,
                      "No moves played", t.fgPrimary);
    for (int y = 0; y < 40; ++y)
        for (int x = 0; x < 120; ++x)
            CHECK(screen.getPixel(120 + x, 79 + y) == expected.getPixel(x, y));
    key(game, Key::ESCAPE);
    CHECK(game.m_gameOverModal.isVisible());
    drainScenes();
}

void castlingDisplay() {
    ChessScene scene;
    scene.setup();
    scene.setVariant(ChessVariant::Chess960);
    scene.setPositionIndex(3); // f1 and g1 exchange places.
    scene.newGame();
    scene.onEnter();
    scene.m_boardGrid.setCursor(scene.toGridCol(5), scene.toGridRow(0));
    key(scene, Key::ENTER);
    const auto state = scene.m_boardGrid.getCellState(6, 7);
    CHECK(state.highlight);
    Canvas cell;
    CHECK(cell.create(15, 15, false));
    ChessScene::renderCell(cell, 6, 7, 0, 0, 15, 15, state, Themes::Dark, &scene);
    for (int y : {0, 14}) for (int x : {0, 14}) {
        CHECK(cell.getPixel(x, y) == Themes::Dark.success); // Castling onto a rook.
        CHECK(cell.getPixel(x, y) != Themes::Dark.error);
    }
    scene.m_boardGrid.setCursor(6, 7);
    key(scene, Key::ENTER);
    CHECK(scene.m_historyCount == 1 && scene.m_history[0].move.isCastle);
    CHECK(scene.m_moveAnim.active && !scene.m_moveAnim.isCapture);
}

void run() {
    drainScenes();
    NvsBlobStore::db.clear();
    overlappingWidgets();
    denseMenuPixels();
    hostCodePixels();
    dialogDuringAITurn();
    aiClockReserve();
    timedInput();
    captureCursor();
    puzzleHintDisplay();
    emptyReview();
    castlingDisplay();
    NvsBlobStore::db.clear();
    std::puts("Pairing pixels, timed dialogs, AI budget, input and castling display passed.");
}
} // namespace TurnTests
