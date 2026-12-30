// Two independent game scenes, a controllable radio queue and one store per
// device. Only switch the mock hardware, leaving the protocol code unchanged.
namespace wireless {
using Packets = std::vector<std::vector<uint8_t>>;

Packets takePackets() {
    Packets packets;
    packets.swap(auditSent);
    return packets;
}

unsigned count(const Packets& packets, NetMsgType type) {
    unsigned matches = 0;
    for (const auto& packet : packets) {
        if (packet.at(0) == static_cast<uint8_t>(type)) ++matches;
    }
    return matches;
}

void playE4(ChessScene& scene) {
    Move e4;
    e4.from = {4, 1};
    e4.to = {4, 3};
    play(scene, e4);
    CHECK(scene.m_historyCount == 1);
}

struct Device {
    ChessScene scene;
    decltype(NvsBlobStore::db) storage;

    Device(PieceColor local, TimeControl time = TimeControl::None) {
        NvsBlobStore::db.swap(storage);
        ProfileData profiles;
        CHECK(ProfileStorage::loadOrCreate(profiles) == ProfileStorage::LoadStatus::Created);
        CHECK(GameRecords::renameProfile(profiles, 0, "Ada"));
        CHECK(ProfileStorage::save(profiles));
        uint8_t key[32];
        testMacKey(key);
        scene.setup();
        scene.setTimeControl(time);
        prepareOnline(scene, local, key);
        scene.onEnter();
        auditSent.clear();
        NvsBlobStore::db.swap(storage);
    }

    Packets receive(const Packets& packets = {}, uint32_t dt = 210) {
        NvsBlobStore::db.swap(storage);
        auditIncoming = packets;
        scene.onTick(dt);
        NvsBlobStore::db.swap(storage);
        return takePackets();
    }

    void checkResult(GameOutcome outcome, TerminationReason reason) {
        CHECK(!scene.m_resignationPending && !scene.m_controlAwaitingAck);
        CHECK(scene.m_resultRecorded && scene.m_resultOutcome == outcome);
        CHECK(scene.m_termination == reason);
        NvsBlobStore::db.swap(storage);
        ProfileData profiles;
        CHECK(ProfileStorage::load(profiles) == ProfileStorage::LoadStatus::Loaded);
        CHECK(profiles.historyCount == 1 && profiles.history[0].outcome == outcome);
        CHECK(profiles.history[0].termination == reason);
        const bool draw = outcome == GameOutcome::Draw;
        const bool won = !draw && (outcome == GameOutcome::WhiteWin) ==
                         (scene.m_localColor == PieceColor::White);
        CHECK(profiles.profiles[0].games == 1);
        CHECK(profiles.profiles[0].wins == unsigned(won));
        CHECK(profiles.profiles[0].losses == unsigned(!draw && !won));
        CHECK(profiles.profiles[0].draws == unsigned(draw));
        NvsBlobStore::db.swap(storage);
    }
};

void unconfirmedPairing(bool expire) {
    ChessScene chess;
    LobbyScene lobby;
    armJoiner(lobby, chess);
    lobby.m_selectedTimeControl = TimeControl::Bullet1;
    uint8_t key[32];
    testMacKey(key);
    auto start = taggedGameStart(key, false);
    start.timeControl = static_cast<uint8_t>(TimeControl::Bullet1);
    stampSessionPacket(&start, sizeof(start), key);
    injectPacket(&start, sizeof(start));
    lobby.onTick(0);
    const auto before = NvsBlobStore::db;
    pressModalButton(lobby.m_menuModal, "Match");
    auditNow += 4100;
    lobby.onTick(4100);
    CHECK(lobby.m_state == LobbyScene::LobbyState::Joining);
    CHECK(!chess.m_clock.hasStarted() && !chess.m_disconnectShown);
    if (expire) {
        HeartbeatMsg late;
        late.header.gameId = start.header.gameId;
        late.header.sessionId = start.header.sessionId;
        stampSessionPacket(&late, sizeof(late), key);
        injectPacket(&late, sizeof(late));
        auditSent.clear();
        auditNow += 56000;
        lobby.onTick(56000);
        CHECK(auditSent.empty() && !chess.m_clock.hasStarted());
        auditIncoming.clear();
    } else {
        CHECK(lobby.onInput({EventType::KeyDown, Key::ESCAPE}));
    }
    CHECK(lobby.m_state == LobbyScene::LobbyState::Menu);
    CHECK(!chess.m_resultRecorded && before == NvsBlobStore::db);
    CHECK(CardGFX::scenes().active() != &chess);
}

void hostStartAndFirstMove(bool hostFirst) {
    ChessScene host, guest;
    LobbyScene hosting, joining;
    host.setup();
    hosting.setup(&host);
    hosting.startHosting();
    armJoiner(joining, guest);
    joining.m_gameId = hosting.m_gameId;
    std::memcpy(joining.m_peerPublicKey, hosting.m_localKeyPair.publicKey,
                sizeof(joining.m_peerPublicKey));
    AcceptGameMsg accept;
    accept.header.gameId = hosting.m_gameId;
    std::memcpy(accept.publicKey, kBobPublic, sizeof(kBobPublic));
    injectPacket(&accept, sizeof(accept));
    hosting.onTick(0);
    CHECK(hosting.m_pairCodeVisible);
    auditIncoming = takePackets();
    joining.onTick(0);
    CHECK(joining.m_pairCodeVisible);
    CHECK(std::strcmp(joining.m_menuModal.m_message, hosting.m_menuModal.m_message) == 0);
    if (hostFirst) pressModalButton(hosting.m_menuModal, "Match");
    pressModalButton(joining.m_menuModal, "Match");
    if (!hostFirst) {
        auditIncoming = takePackets();
        hosting.onTick(0);
        CHECK(hosting.m_pairCodeVisible);
        pressModalButton(hosting.m_menuModal, "Match");
    }
    // Discard any early ACK. The waiting joiner sends another on its own.
    auditSent.clear();
    auditNow += 210;
    joining.onTick(210);
    auditIncoming = takePackets();
    hosting.onTick(210);
    CHECK(hosting.m_state == LobbyScene::LobbyState::Paired);
    CHECK(count(takePackets(), NetMsgType::Heartbeat) == 1); // Drop first ready.
    playE4(host);
    auditIncoming = takePackets();
    joining.onTick(0);
    CHECK(joining.m_state == LobbyScene::LobbyState::Joining);
    auditNow += 550;
    host.onTick(550);
    auditIncoming = takePackets();
    joining.onTick(550);
    CHECK(joining.m_state == LobbyScene::LobbyState::Paired);
    auditNow += 210;
    host.onTick(210);
    auditIncoming = takePackets();
    guest.onTick(210);
    CHECK(guest.m_historyCount == 1);
    CHECK(ChessZobrist::hash(guest.m_board) == ChessZobrist::hash(host.m_board));
    drainScenes();
    auditSent.clear();
}

void timedReplyDuringSlide() {
    Device white(PieceColor::White, TimeControl::Bullet1);
    Device black(PieceColor::Black, TimeControl::Bullet1);
    playE4(white.scene);
    white.receive(black.receive(takePackets(), 0), 0);
    CHECK(black.scene.m_moveAnim.active && black.scene.m_boardFlipped);
    auditNow += 33;
    play(black.scene, Move{{4,6}, {4,4}});
    black.receive(white.receive(takePackets(), 33), 33);
    for (const auto* device : {&white, &black}) {
        CHECK(device->scene.m_historyCount == 2);
        CHECK(device->scene.m_clock.activeSide() == PieceColor::White);
        CHECK(device->scene.m_clock.remainingMs(PieceColor::Black) == 60000 - 33);
        CHECK(!device->scene.m_awaitingAck);
    }
}

void moveRecovery(bool deliveredFirstCopy) {
    Device white(PieceColor::White), black(PieceColor::Black);
    playE4(white.scene);
    const auto original = takePackets();
    CHECK(count(original, NetMsgType::MoveMsg) == 1);
    if (deliveredFirstCopy) black.receive(original); // Lose every ACK.
    for (unsigned frame = 0; frame < 30; ++frame) {
        auditNow += 210;
        white.receive();
        black.receive();
    }
    CHECK(white.scene.m_disconnectShown && white.scene.m_awaitingAck);
    Packets toWhite;
    for (unsigned frame = 0; frame < 20; ++frame) {
        auditNow += 210;
        toWhite = black.receive(white.receive(toWhite));
    }
    CHECK(!white.scene.m_awaitingAck && !white.scene.m_disconnectShown);
    CHECK(!black.scene.m_disconnectShown && !black.scene.m_missingRemoteMove);
    CHECK(white.scene.m_historyCount == 1 && black.scene.m_historyCount == 1);
    CHECK(ChessZobrist::hash(white.scene.m_board) == ChessZobrist::hash(black.scene.m_board));
    CHECK(black.scene.m_board.sideToMove() == PieceColor::Black);
}

void giftThenQuit(bool deliveredFirstCopy, unsigned frames) {
    Device white(PieceColor::White, TimeControl::Bullet1);
    Device black(PieceColor::Black, TimeControl::Bullet1);
    key(white.scene, 'g');
    key(white.scene, Key::ENTER);
    const auto gift = takePackets();
    if (deliveredFirstCopy) {
        CHECK(count(black.receive(gift), NetMsgType::ControlAck) == 1);
    }
    for (unsigned i = 0; i < frames; ++i) {
        auditNow += 210;
        white.receive();
        black.receive();
    }
    CHECK(white.scene.m_disconnectShown);
    pressModalButton(white.scene.m_actionModal, "Quit");
    CHECK(white.scene.m_pendingControl.eventId == 1);
    CHECK(white.scene.m_pendingControl.control == NetControlType::TimeGift);
    CHECK(white.scene.m_hasQueuedControl && !white.scene.m_resultRecorded);
    Packets forWhite;
    for (unsigned i = 0; i < 10; ++i) {
        auditNow += 210;
        forWhite = black.receive(white.receive(forWhite));
    }
    CHECK(black.scene.m_lastRemoteControlEventId == 2);
    CHECK(black.scene.m_clock.remainingMs(PieceColor::Black) == 75000);
    CHECK(white.scene.m_clock.remainingMs(PieceColor::Black) == 75000);
    white.checkResult(GameOutcome::BlackWin, TerminationReason::Resignation);
    black.checkResult(GameOutcome::BlackWin, TerminationReason::Resignation);
}

void simultaneousQuit(bool blackTurn) {
    Device white(PieceColor::White), black(PieceColor::Black);
    if (blackTurn) {
        playE4(white.scene);
        white.receive(black.receive(takePackets()));
    }
    auditNow += 4200;
    white.receive();
    black.receive();
    pressModalButton(white.scene.m_actionModal, "Quit");
    const auto toBlack = takePackets();
    pressModalButton(black.scene.m_actionModal, "Quit");
    const auto toWhite = takePackets();
    CHECK(!white.scene.m_resultRecorded && !black.scene.m_resultRecorded);
    CHECK(!white.scene.m_terminalJournaled && !black.scene.m_terminalJournaled);
    auditNow += 210;
    white.receive(toWhite); // Drop both receipts and replay both packets.
    black.receive(toBlack);
    auto repliesWhite = white.receive(toWhite);
    auto repliesBlack = black.receive(toBlack);
    white.receive(repliesBlack);
    black.receive(repliesWhite);
    const auto result = blackTurn ? GameOutcome::WhiteWin : GameOutcome::BlackWin;
    white.checkResult(result, TerminationReason::Resignation);
    black.checkResult(result, TerminationReason::Resignation);
}

void quitOnStaleBoard() {
    Device white(PieceColor::White, TimeControl::Bullet1);
    Device black(PieceColor::Black, TimeControl::Bullet1);
    playE4(white.scene);
    takePackets(); // Drop White's move before a disconnect.
    auditNow += 4200;
    black.receive();
    pressModalButton(black.scene.m_actionModal, "Quit");
    auto forWhite = takePackets();
    for (unsigned i = 0; i < 10; ++i) {
        auditNow += 210;
        forWhite = black.receive(white.receive(forWhite));
    }
    CHECK(black.scene.m_historyCount == 1 && !white.scene.m_awaitingAck);
    white.checkResult(GameOutcome::WhiteWin, TerminationReason::Resignation);
    black.checkResult(GameOutcome::WhiteWin, TerminationReason::Resignation);
}

void resignationAndTimeout() {
    Device white(PieceColor::White, TimeControl::Bullet1);
    Device black(PieceColor::Black, TimeControl::Bullet1);
    white.scene.m_clock.setRemainingMs(PieceColor::White, 100, auditNow);
    black.scene.quitUnfinishedOnlineGame();
    const auto resign = takePackets();
    auditNow += 210;
    const auto timeout = white.receive();
    CHECK(white.scene.m_termination == TerminationReason::Timeout);
    white.receive(resign);
    white.receive(black.receive(timeout));
    white.checkResult(GameOutcome::BlackWin, TerminationReason::Timeout);
    black.checkResult(GameOutcome::BlackWin, TerminationReason::Timeout);
}

// Cross both initial packets before delivering any response. Then restore
// both directions and check each device's independent, persisted result.
void settleRace(Device& white, Device& black, Packets toWhite, Packets toBlack,
                GameOutcome outcome, TerminationReason reason) {
    for (unsigned frame = 0; frame < 12; ++frame) {
        auditNow += 210;
        const auto nextBlack = white.receive(toWhite);
        toWhite = black.receive(toBlack);
        toBlack = nextBlack;
    }
    white.checkResult(outcome, reason);
    black.checkResult(outcome, reason);
}

void drawAcceptAndQuit(bool bothQuit) {
    Device white(PieceColor::White), black(PieceColor::Black);
    playE4(white.scene);
    white.receive(black.receive(takePackets()));
    auditNow += 300;
    white.receive();
    black.receive();
    key(white.scene, 'd');
    pressModalButton(white.scene.m_actionModal, "Offer");
    white.receive(black.receive(takePackets()));
    for (unsigned i = 0; i < 9; ++i) {
        auditNow += 510;
        black.receive(white.receive()); // Only Black's heartbeats are lost.
    }
    CHECK(white.scene.m_disconnectShown && !black.scene.m_disconnectShown);
    pressModalButton(white.scene.m_actionModal, "Quit");
    auto toBlack = takePackets();
    pressModalButton(black.scene.m_actionModal, "Accept");
    auto toWhite = takePackets();
    if (bothQuit) {
        // Both lose contact while the acceptance is in flight. Black queues
        // a quit, which must reuse the rejected acceptance's event ID.
        auditNow += 4200;
        toWhite = black.receive();
        toBlack = white.receive();
        pressModalButton(black.scene.m_actionModal, "Quit");
    }
    settleRace(white, black, toWhite, toBlack,
               bothQuit ? GameOutcome::WhiteWin : GameOutcome::BlackWin,
               TerminationReason::Resignation);
}

void flagAtResign() {
    Device white(PieceColor::White, TimeControl::Bullet1);
    Device black(PieceColor::Black, TimeControl::Bullet1);
    key(white.scene, 'r');
    white.scene.m_clock.setRemainingMs(PieceColor::White, 1, auditNow);
    white.receive({}, 0);
    ++auditNow; // Between the clock tick and the confirmation callback.
    NvsBlobStore::db.swap(white.storage);
    key(white.scene, Key::ENTER);
    NvsBlobStore::db.swap(white.storage);
    settleRace(white, black, {}, takePackets(), GameOutcome::BlackWin,
               TerminationReason::Timeout);
}

void quitAfterGiftRejection() {
    Device white(PieceColor::White, TimeControl::Bullet1);
    Device black(PieceColor::Black, TimeControl::Bullet1);
    key(white.scene, 'g');
    key(white.scene, Key::ENTER);
    takePackets();
    auditNow += 4200;
    black.receive();
    pressModalButton(black.scene.m_actionModal, "Quit");
    takePackets(); // Lose the resignation but deliver the gift rejection.
    white.receive(black.receive(white.receive()));
    CHECK(!white.scene.m_timeGiftPending && white.scene.m_disconnectShown);
    pressModalButton(white.scene.m_actionModal, "Quit");
    settleRace(white, black, {}, takePackets(), GameOutcome::BlackWin,
               TerminationReason::Resignation);
}

void giftFlagAndQuit(bool giftDelivered, bool whiteQuits) {
    Device white(PieceColor::White, TimeControl::Bullet1);
    Device black(PieceColor::Black, TimeControl::Bullet1);
    // K+P vs K distinguishes a timeout draw from a resignation loss.
    for (auto device : {&white, &black}) {
        auto& board = device->scene.m_board;
        const auto wk = board.at(4, 0), bk = board.at(4, 7), wp = board.at(4, 1);
        clearBoard(board);
        board.set(4, 0, wk);
        board.set(4, 7, bk);
        board.set(4, 1, wp);
    }
    white.scene.m_clock.setRemainingMs(PieceColor::White, 1000, auditNow);
    key(white.scene, 'g');
    key(white.scene, Key::ENTER);
    const auto gift = takePackets();
    if (giftDelivered) black.receive(gift); // Drop the receipt.
    for (unsigned i = 0; i < 21; ++i) {
        auditNow += 210;
        white.receive();
        black.receive();
    }
    CHECK(white.scene.m_deferredLocalTimeout);
    CHECK(white.scene.m_disconnectShown && black.scene.m_disconnectShown);
    if (whiteQuits) pressModalButton(white.scene.m_actionModal, "Quit");
    const auto toBlack = takePackets();
    pressModalButton(black.scene.m_actionModal, "Quit");
    settleRace(white, black, takePackets(), toBlack, GameOutcome::Draw,
               TerminationReason::Timeout);
    for (const auto* device : {&white, &black}) {
        CHECK(device->scene.m_terminalSummary.blackRemainingMs ==
              (giftDelivered ? 75000u : 60000u));
    }
}

void unconfirmedQuit() {
    Device white(PieceColor::White);
    CHECK(CardGFX::scenes().push(&white.scene));
    key(white.scene, 'r');
    pressModalButton(white.scene.m_actionModal, "Resign");
    for (unsigned i = 0; i < 30; ++i) {
        auditNow += 210;
        white.receive();
    }
    CHECK(white.scene.m_resignationPending);
    CHECK(!white.scene.m_terminalJournaled && !white.scene.m_resultRecorded);
    pressModalButton(white.scene.m_actionModal, "Quit Anyway");
    CHECK(CardGFX::scenes().empty());
    CHECK(!white.scene.m_resultRecorded);
}

void regressions() {
    drainScenes();
    NvsBlobStore::db.clear();
    ProfileData profiles;
    CHECK(ProfileStorage::loadOrCreate(profiles) == ProfileStorage::LoadStatus::Created);
    unconfirmedPairing(false);
    unconfirmedPairing(true);
    hostStartAndFirstMove(true);
    hostStartAndFirstMove(false);
    timedReplyDuringSlide();
    moveRecovery(false);
    moveRecovery(true);
    giftThenQuit(true, 20);
    giftThenQuit(false, 30);
    simultaneousQuit(false);
    simultaneousQuit(true);
    quitOnStaleBoard();
    resignationAndTimeout();
    drawAcceptAndQuit(false);
    drawAcceptAndQuit(true);
    flagAtResign();
    quitAfterGiftRejection();
    giftFlagAndQuit(false, true);
    giftFlagAndQuit(true, true);
    giftFlagAndQuit(false, false);
    unconfirmedQuit();
    auditSent.clear();
    auditIncoming.clear();
    NvsBlobStore::db.clear();
    std::puts("Wireless regressions passed (mutual start, retries, cancellation, gift, resignation races, timeout).");
}
} // namespace wireless
