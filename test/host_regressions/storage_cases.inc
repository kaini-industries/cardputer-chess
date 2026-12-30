// Exercise production storage adapters. Only the final NVS reads, writes and
// erases are replaced by an in-memory device with controllable I/O failures.
namespace StorageTests {
using namespace NvsBlobStore;

void solveAndReloadPuzzles() {
    db.clear();
    for (unsigned index = 0; index < puzzleCount(); ++index) {
        ChessScene scene;
        scene.setup();
        scene.setPuzzleMode(index);
        scene.onEnter();
        CHECK(scene.m_puzzleMode);
        const bool blackFirst = scene.m_board.sideToMove() == PieceColor::Black;
        for (int ply = 0; ply < scene.m_puzzleSolutionLen; ply += 2) {
            CHECK(scene.m_puzzleSolutionStep == ply);
            const Move hint = scene.m_puzzleSolution[ply];
            play(scene, hint);
            if (hint.promotion == PieceType::Queen) key(scene, Key::ENTER);
            for (int frame = 0; frame < 36; ++frame) tick(scene, 33);
        }
        CHECK(scene.m_gameOverModal.isVisible());
        const int rows = (scene.m_puzzleSolutionLen + 1 + int(blackFirst)) / 2;
        CHECK(scene.m_moveList.itemCount() == rows);
        const std::string firstLine = scene.m_moveList.getItem(0);
        CHECK((firstLine.find("... ") != std::string::npos) == blackFirst);
        scene.rebuildMoveList();
        CHECK(scene.m_moveList.itemCount() == rows);
        CHECK(firstLine == scene.m_moveList.getItem(0));
        PuzzleProgress restored{};
        CHECK(PuzzleStorage::loadProgress(restored) == PuzzleStorage::LoadStatus::Loaded);
        CHECK(PuzzleStorage::isPuzzleCompleted(restored, index));
        CHECK(PuzzleStorage::completedCount(restored, puzzleCount()) == index + 1);
    }
}

void puzzleProgress() {
    db.clear();
    PuzzleProgress original{};
    CHECK(PuzzleStorage::loadProgress(original) == PuzzleStorage::LoadStatus::Missing);
    for (int i = 0; i < 12; ++i) PuzzleStorage::markPuzzleCompleted(original, i);
    CHECK(PuzzleStorage::saveProgress(original));
    const auto bytes = db.at("chess/puzzles");
    PuzzleProgress pending{};
    failRead = true;
    CHECK(PuzzleStorage::loadProgress(pending) == PuzzleStorage::LoadStatus::IoError);
    PuzzleStorage::markPuzzleCompleted(pending, 12);
    CHECK(!PuzzleStorage::saveProgress(pending) && db.at("chess/puzzles") == bytes);
    failRead = false;
    CHECK(PuzzleStorage::saveProgress(pending));
    CHECK(PuzzleStorage::completedCount(pending, 18) == 13);

    for (size_t length : {sizeof(PuzzleProgress) - 1, sizeof(PuzzleProgress) + 1}) {
        const std::vector<uint8_t> incompatible(length, 0x55);
        db["chess/puzzles"] = incompatible;
        CHECK(PuzzleStorage::loadProgress(pending) == PuzzleStorage::LoadStatus::Incompatible);
        CHECK(!PuzzleStorage::saveProgress(pending));
        CHECK(db.at("chess/puzzles") == incompatible);
        CHECK(PuzzleStorage::completedCount(pending, 18) == 13);
    }

    db.clear();
    ChessScene scene;
    LobbyScene lobby;
    scene.setup();
    lobby.setup(&scene);
    CHECK(CardGFX::scenes().push(&lobby));
    lobby.startPuzzle(0);
    failWrite = true;
    play(scene, scene.m_puzzleSolution[0]);
    CHECK(scene.m_puzzleProgressPending);
    CHECK(std::strstr(scene.m_gameOverModal.m_message, "not saved"));
    CHECK(db.count("chess/puzzles") == 0);
    pressModalButton(scene.m_gameOverModal, "Menu");
    lobby.showPuzzleMenu();
    CHECK(std::strstr(lobby.m_menuModal.m_message, "not saved"));
    failWrite = false;
    pressModalButton(lobby.m_menuModal, "Retry");
    CHECK(!scene.m_puzzleProgressPending);
    CHECK(std::strstr(lobby.m_menuModal.m_message, "Solved: 1/"));
    pressModalButton(lobby.m_menuModal, "Next");
    CHECK(scene.m_puzzleIndex == 1);
    failRead = true;
    play(scene, scene.m_puzzleSolution[0]);
    CHECK(scene.m_puzzleProgressPending);
    failRead = false;
    pressModalButton(scene.m_gameOverModal, "Retry");
    CHECK(!scene.m_puzzleProgressPending);
    CHECK(PuzzleStorage::loadProgress(pending) == PuzzleStorage::LoadStatus::Loaded);
    CHECK(PuzzleStorage::completedCount(pending, 18) == 2);
    drainScenes();
}

void queuedInputAndConflict() {
    db.clear();
    ChessScene scene;
    LobbyScene lobby;
    scene.setup();
    lobby.setup(&scene);
    auto& stack = CardGFX::scenes();
    CHECK(stack.push(&lobby));
    lobby.m_localWhiteProfileIndex = 0;
    lobby.startLocalGame(255);
    CHECK(stack.active() == &scene);
    for (const auto& move : {Move{{5,1},{5,2}}, Move{{4,6},{4,4}},
                             Move{{6,1},{6,3}}, Move{{3,7},{7,3}}}) {
        play(scene, move);
        tick(scene, 300);
    }
    CHECK(scene.m_resultRecorded && scene.m_historyCount == 4);
    CHECK(!ChessStorage::hasSave());
    scene.undoLastMove();
    CHECK(scene.m_historyCount == 4 && !scene.saveGameState());

    // One Shift transition on held n and u can emit two uppercase key downs.
    InputManager input;
    input.init();
    InputEvent event;
    event.type = EventType::KeyDown;
    event.key = 'N';
    input.pushEvent(event);
    event.key = 'U';
    input.pushEvent(event);
    Canvas screen;
    CHECK(screen.create(SCREEN_W, SCREEN_H, false));
    stack.processFrame(33, input, screen, Themes::Dark);
    CHECK(stack.active() == &lobby && !input.hasEvents());
    CHECK(!scene.saveGameState());
    CHECK(!ChessStorage::hasSave() && scene.m_historyCount == 4);
    CHECK(!lobby.m_resumeAvailable);

    // A changed summary for this ID must fail before poisoning the journal.
    GameSummary conflict = scene.m_terminalSummary;
    conflict.plyCount += 2;
    scene.m_resultRecorded = false;
    scene.m_terminalJournaled = false;
    scene.m_terminalSummary = conflict;
    CHECK(!scene.recordCompletedGame());
    CHECK(!scene.m_terminalJournaled && db.count("chess/result_journal") == 0);

    // A prior firmware version could already have written that conflict.
    const auto history = db.at("chess/profiles");
    CHECK(ProfileStorage::savePendingResult(conflict) == ProfileStorage::PendingSaveStatus::Saved);
    lobby.showMenu();
    CHECK(!lobby.m_storageReady);
    pressModalButton(lobby.m_menuModal, "Keep history");
    pressModalButton(lobby.m_menuModal, "Cancel");
    CHECK(db.count("chess/result_journal") == 1);
    pressModalButton(lobby.m_menuModal, "Keep history");
    pressModalButton(lobby.m_menuModal, "Discard");
    CHECK(lobby.m_storageReady && !lobby.m_resumeAvailable);
    CHECK(db.count("chess/result_journal") == 0 && db.at("chess/profiles") == history);
    drainScenes();
}

void discardAndRetry() {
    db.clear();
    ChessScene scene;
    LobbyScene lobby;
    scene.setup();
    lobby.setup(&scene);
    CHECK(CardGFX::scenes().push(&lobby));
    lobby.m_selectedTimeControl = TimeControl::Bullet1;
    lobby.m_localWhiteProfileIndex = 0;
    failWrite = true;
    lobby.startLocalGame(255);
    CHECK(scene.m_gameSaveDirty && !std::strcmp(scene.m_statusBar.m_right, "Save failed"));
    tick(scene, 1050);
    CHECK(scene.m_gameSaveDirty && !std::strcmp(scene.m_statusBar.m_right, "Save failed"));
    failWrite = false;
    tick(scene, 1050);
    CHECK(!scene.m_gameSaveDirty && std::strcmp(scene.m_statusBar.m_right, "Save failed"));
    CHECK(ChessStorage::hasSave());
    CHECK(ChessStorage::clearGame(scene.m_participants.gameId ^ 1u) ==
          ChessStorage::ClearStatus::DifferentGame);
    CHECK(ChessStorage::hasSave());
    failErase = true;
    for (const char* button : {"Stay", "Retry"}) {
        key(scene, 'n');
        pressModalButton(scene.m_exitModal, "Menu");
        CHECK(CardGFX::scenes().active() == &scene && scene.m_exitModal.isVisible());
        CHECK(std::strstr(scene.m_exitModal.m_message, "Could not discard"));
        CHECK(ChessStorage::hasSave());
        if (!std::strcmp(button, "Retry")) failErase = false;
        pressModalButton(scene.m_exitModal, button);
    }
    CHECK(CardGFX::scenes().active() == &lobby && !lobby.m_resumeAvailable);
    CHECK(ChessStorage::clearGame(scene.m_participants.gameId) ==
          ChessStorage::ClearStatus::Missing);

    // If the slot changed owners, even a scheduled autosave behind the
    // informational modal must leave the other game's bytes untouched.
    lobby.startLocalGame(255);
    const auto unrelated = db.at("chess/game");
    scene.m_participants.gameId ^= 1u;
    key(scene, 'n');
    pressModalButton(scene.m_exitModal, "Menu");
    CHECK(std::strstr(scene.m_exitModal.m_message, "different game"));
    tick(scene, 6000);
    pressModalButton(scene.m_exitModal, "Menu");
    CHECK(lobby.m_resumeAvailable && db.at("chess/game") == unrelated);
    drainScenes();
}

void unsavedResultDecision() {
    db.clear();
    ChessScene scene;
    LobbyScene lobby;
    scene.setup();
    lobby.setup(&scene);
    auto& stack = CardGFX::scenes();
    CHECK(stack.push(&lobby));
    lobby.m_localWhiteProfileIndex = 0;
    for (bool retryDiscard : {true, false}) {
        lobby.startLocalGame(255);
        for (const auto& move : {Move{{5,1},{5,2}}, Move{{4,6},{4,4}},
                                 Move{{6,1},{6,3}}}) {
            play(scene, move);
            tick(scene, 300);
        }
        CHECK(ChessStorage::hasSave());
        const auto beforeMate = db;
        failWrite = true;
        play(scene, Move{{3,7},{7,3}});
        CHECK(scene.m_gameOverModal.isVisible() && !scene.m_terminalJournaled);
        key(scene, Key::ENTER); // Menu
        CHECK(!std::strcmp(scene.m_actionModal.m_title, "Result Not Saved"));

        // Recovery must wait for a decision, even across multiple retry ticks.
        failWrite = false;
        tick(scene, 1100);
        CHECK(db == beforeMate);
        failErase = true;
        key(scene, Key::DOWN);
        key(scene, Key::ENTER); // Discard
        CHECK(!std::strcmp(scene.m_actionModal.m_title, "Save retained"));
        failErase = false;
        tick(scene, 1100);
        CHECK(db == beforeMate && !scene.m_resultRecorded);
        if (retryDiscard) {
            key(scene, Key::DOWN);
            key(scene, Key::ENTER); // Retry
            CHECK(db.at("chess/profiles") == beforeMate.at("chess/profiles"));
        } else {
            key(scene, Key::ENTER); // Stay at the failed erase
            CHECK(!std::strcmp(scene.m_actionModal.m_title, "Result Not Saved"));
            key(scene, Key::ESCAPE); // Cancel discard and allow automatic retries
            tick(scene, 1100);
            CHECK(scene.m_resultRecorded);
            key(scene, Key::ENTER);
        }
        CHECK(stack.active() == &lobby && !lobby.m_resumeAvailable);
        CHECK(db.count("chess/result_journal") == 0);
        CHECK(lobby.m_profiles.historyCount == (retryDiscard ? 0 : 1));
        CHECK(lobby.m_profiles.profiles[0].games == (retryDiscard ? 0 : 1));
    }
    drainScenes();
}

// Mirror the moves in docs/M5LAUNCHER_HARDWARE_TEST.md. Each boot creates
// fresh scenes. Only the mock NVS contents survive, including another app's key.
void resumeAcrossAppSwitch() {
    db.clear();
    uint32_t gameId;
    {
        ChessScene scene;
        LobbyScene lobby;
        scene.setup();
        lobby.setup(&scene);
        CHECK(CardGFX::scenes().push(&lobby));
        lobby.m_localWhiteProfileIndex = 0;
        lobby.startLocalGame(255);
        gameId = scene.m_participants.gameId;
        for (const Move& move : {Move{{4,1},{4,3}}, Move{{2,6},{2,4}}, Move{{6,0},{5,2}}}) {
            play(scene, move); // 1. e4 c5 2. Nf3
            tick(scene, 300);
        }
        CHECK(scene.m_historyCount == 3 && !scene.m_gameSaveDirty);
        drainScenes();
    }

    const std::vector<uint8_t> otherSave{1, 2, 3};
    db["other/game"] = otherSave;
    for (int plies : {3, 4}) {
        ChessScene scene;
        LobbyScene lobby;
        scene.setup();
        lobby.setup(&scene);
        CHECK(CardGFX::scenes().push(&lobby));
        CHECK(lobby.m_resumeAvailable && lobby.m_menuModal.selectedButton() == 0);
        CHECK(lobby.routeInput({EventType::KeyDown, Key::ENTER}));
        CHECK(CardGFX::scenes().active() == &scene && scene.m_participants.gameId == gameId);
        CHECK(scene.m_historyCount == plies && scene.m_moveList.itemCount() == 2);
        CHECK(!std::strcmp(scene.m_moveList.getItem(0), "1. e4 c5"));
        CHECK(!std::strcmp(scene.m_moveList.getItem(1), plies == 3 ? "2. Nf3" : "2. Nf3 d6"));
        CHECK(scene.m_board.at(4,3) == Piece(PieceType::Pawn, PieceColor::White));
        CHECK(scene.m_board.at(2,4) == Piece(PieceType::Pawn, PieceColor::Black));
        CHECK(scene.m_board.at(5,2) == Piece(PieceType::Knight, PieceColor::White));
        if (plies == 3) {
            CHECK(scene.m_board.sideToMove() == PieceColor::Black && scene.m_boardFlipped);
            play(scene, Move{{3,6},{3,5}}); // 2... d6
            tick(scene, 300);
            CHECK(scene.m_historyCount == 4 && !scene.m_gameSaveDirty);
        } else {
            CHECK(scene.m_board.at(3,5) == Piece(PieceType::Pawn, PieceColor::Black));
            CHECK(scene.m_board.sideToMove() == PieceColor::White && !scene.m_boardFlipped);
        }
        drainScenes();
        CHECK(db.at("other/game") == otherSave);
    }
}

void migrationAndHeading() {
    db.clear();
    ChessScene old;
    old.setup();
    ActiveGameParticipants players;
    players.valid = true;
    players.gameId = 112;
    players.mode = GameMode::AI;
    std::strcpy(players.whiteName, "Computer");
    std::strcpy(players.blackName, "Player");
    old.setParticipants(players);
    old.setAIMode(AIDifficulty::Easy, PieceColor::White);
    old.onEnter();
    old.executeMove(Move{{4,1},{4,3}});
    auto bytes = db.at("chess/game");
    CHECK(bytes.size() == 151);
    std::vector<uint8_t> legacy(bytes.begin(), bytes.begin() + 78);
    legacy[0] = 1;
    legacy.insert(legacy.end(), bytes.begin() + 131, bytes.begin() + 145);
    db["chess/game"] = legacy;
    ChessScene scene;
    LobbyScene lobby;
    scene.setup();
    lobby.setup(&scene);
    auto& stack = CardGFX::scenes();
    CHECK(stack.push(&lobby));
    failWrite = true;
    pressModalButton(lobby.m_menuModal, "Resume");
    CHECK(stack.active() == &lobby && !lobby.m_storageReady);
    CHECK(scene.m_aiDifficulty == AIDifficulty::None && !scene.m_gameSaveDirty);
    CHECK(scene.m_historyCount == 0 && scene.m_board.sideToMove() == PieceColor::White);
    CHECK(db.at("chess/game") == legacy);
    failWrite = false;
    pressModalButton(lobby.m_menuModal, "Retry");
    lobby.startPuzzle(0);
    tick(scene, 50);
    CHECK(!scene.m_aiThinking && scene.m_aiDifficulty == AIDifficulty::None);
    key(scene, Key::ESCAPE);
    lobby.m_localWhiteProfileIndex = 0;
    lobby.startLocalGame(255);
    pressModalButton(lobby.m_menuModal, "Replace");
    tick(scene, 50);
    tick(scene, 50);
    CHECK(scene.m_historyCount == 0 && scene.m_aiDifficulty == AIDifficulty::None);
    play(scene, Move{{4,1},{4,3}});
    CHECK(!scene.m_gameSaveDirty && ChessStorage::hasSave());
    stack.pop(); // Retain the Local game as on a reboot.
    lobby.startPuzzle(0);
    Canvas screen, reference;
    CHECK(screen.create(SCREEN_W, SCREEN_H, false));
    const auto& heading = scene.m_movesLabel.bounds();
    CHECK(reference.create(heading.w, heading.h, false));
    InputManager input;
    input.init();
    stack.processFrame(33, input, screen, Themes::Dark);
    CHECK(!std::strcmp(scene.m_movesLabel.text(), "Puzzle"));
    key(scene, Key::ESCAPE);
    pressModalButton(lobby.m_menuModal, "Resume");
    CHECK(stack.active() == &scene && !scene.m_puzzleMode);
    CHECK(!std::strcmp(scene.m_movesLabel.text(), "Moves"));
    stack.processFrame(33, input, screen, Themes::Dark);
    scene.m_movesLabel.onDraw(reference, Themes::Dark);
    for (int y = 0; y < reference.height(); ++y)
        for (int x = 0; x < reference.width(); ++x)
            CHECK(screen.getPixel(heading.x + x, heading.y + y) == reference.getPixel(x, y));
    stack.pop();
    lobby.m_selectedDifficulty = AIDifficulty::Hard;
    lobby.startAIGame(PieceColor::Black);
    pressModalButton(lobby.m_menuModal, "Replace");
    tick(scene, 50);
    CHECK(scene.m_aiColor == PieceColor::Black && scene.m_aiDifficulty == AIDifficulty::Hard);
    CHECK(!scene.m_aiThinking && scene.m_historyCount == 0);
    stack.pop();
    uint8_t macKey[32];
    testMacKey(macKey);
    prepareOnline(scene, PieceColor::Black, macKey);
    CHECK(stack.push(&scene));
    tick(scene, 50);
    CHECK(!scene.m_aiThinking && scene.m_aiDifficulty == AIDifficulty::None);
    CHECK(scene.m_netMode == ChessScene::NetworkMode::Online && !scene.m_puzzleMode);
    CHECK(scene.m_historyCount == 0 && !scene.m_gameSaveDirty);
    drainScenes();
}

void run() {
    drainScenes();
    solveAndReloadPuzzles();
    puzzleProgress();
    queuedInputAndConflict();
    discardAndRetry();
    unsavedResultDecision();
    resumeAcrossAppSwitch();
    migrationAndHeading();
    db.clear();
    std::puts("Storage regressions passed (puzzle retry, queued input, result recovery, failed saves and erases, shared NVS resume, migration, resume heading).");
}
} // namespace StorageTests
