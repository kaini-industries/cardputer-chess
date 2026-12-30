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
    CHECK(reference.create(96, 7, false));
    reference.fill(Themes::Dark.bgSecondary);
    reference.drawText(0, 0, lobby.m_menuModal.m_message, Themes::Dark.fgPrimary, 1);
    auto checkPixels = [&]() {
        lobby.drawWidgets(screen, Themes::Dark);
        for (int y = 0; y < reference.height(); ++y)
            for (int x = 0; x < reference.width(); ++x)
                CHECK(screen.getPixel(12 + x, 56 + y) == reference.getPixel(x, y));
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
    checkPixels();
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
    CHECK(cell.getPixel(0, 0) != Themes::Dark.error);
    scene.m_boardGrid.setCursor(6, 7);
    key(scene, Key::ENTER);
    CHECK(scene.m_historyCount == 1 && scene.m_history[0].move.isCastle);
    CHECK(scene.m_moveAnim.active && !scene.m_moveAnim.isCapture);
}

void run() {
    drainScenes();
    NvsBlobStore::db.clear();
    overlappingWidgets();
    hostCodePixels();
    dialogDuringAITurn();
    aiClockReserve();
    timedInput();
    castlingDisplay();
    NvsBlobStore::db.clear();
    std::puts("Pairing pixels, timed dialogs, AI budget, input and castling display passed.");
}
} // namespace TurnTests
