// Opt-in macOS entry point. Run python3 test/host_regressions/gallery.py [directory].
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>

namespace Gallery {

Canvas screen;

void capture(const char* name, uint32_t dt = FRAME_TIME_MS) {
    auditNow += dt;
    CHECK(scenes().active());
    scenes().processFrame(dt, input(), screen, theme());

    // Replicate each RGB565 pixel into a 4x4 block without filtering.
    constexpr int scale = 4, width = SCREEN_W * scale, height = SCREEN_H * scale;
    std::vector<uint8_t> rgb(width * height * 3);
    auto pixel = rgb.begin();
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const auto color = screen.getPixel(x / scale, y / scale);
            *pixel++ = ((color >> 11) * 255 + 15) / 31;
            *pixel++ = (((color >> 5) & 63) * 255 + 31) / 63;
            *pixel++ = ((color & 31) * 255 + 15) / 31;
        }
    }
    const std::string path = std::string(name) + ".png";
    auto url = CFURLCreateFromFileSystemRepresentation(nullptr,
        reinterpret_cast<const UInt8*>(path.c_str()), path.size(), false);
    auto destination = CGImageDestinationCreateWithURL(url, CFSTR("public.png"), 1, nullptr);
    auto space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    auto provider = CGDataProviderCreateWithData(nullptr, rgb.data(), rgb.size(), nullptr);
    auto image = CGImageCreate(width, height, 8, 24, width * 3, space, kCGImageAlphaNone,
                               provider, nullptr, false, kCGRenderingIntentDefault);
    CHECK(destination && image);
    CGImageDestinationAddImage(destination, image, nullptr);
    CHECK(CGImageDestinationFinalize(destination));
    CGImageRelease(image);
    CGDataProviderRelease(provider);
    CGColorSpaceRelease(space);
    CFRelease(destination);
    CFRelease(url);
}

void line(ChessScene& game, std::initializer_list<const char*> moves) {
    for (const auto* move : moves) {
        const int count = game.m_historyCount;
        play(game, {{uint8_t(move[0] - 'a'), uint8_t(move[1] - '1')},
                    {uint8_t(move[2] - 'a'), uint8_t(move[3] - '1')}});
        tick(game, 300);
        CHECK(game.m_historyCount == count + 1);
    }
}

void menusAndGame() {
    ChessScene game;
    LobbyScene lobby;
    game.setup();
    lobby.setup(&game);
    CHECK(scenes().push(&lobby));
    capture("home");
    lobby.showVariantMenu();
    capture("variant");
    lobby.showTimeControlMenu();
    capture("clock");
    lobby.showAIDifficultyMenu();
    capture("difficulty");
    lobby.showAIColorMenu();
    capture("color");
    lobby.showProfilesMenu();
    capture("profiles");
    lobby.showProfileActions(0);
    capture("profile");
    lobby.beginProfileNameEdit(LobbyScene::NameEditMode::NewProfile);
    capture("name");
    lobby.cancelProfileNameEdit();
    lobby.showPuzzleMenu();
    capture("puzzles");
    lobby.showMenu();
    lobby.m_menuModal.hide();
    lobby.startHosting();
    capture("host");
    lobby.cancelPairing();
    lobby.m_menuModal.hide();
    lobby.startJoining();
    capture("join");
    // Fill all discovery slots with simulated advertisements at maximum label width.
    lobby.m_hostCount = LobbyScene::MAX_HOSTS;
    for (int i = 0; i < lobby.m_hostCount; ++i) {
        auto& host = lobby.m_hosts[i];
        host.lastSeen = auditNow;
        host.mac[4] = 0xA1;
        host.mac[5] = 0xB0 + i;
        host.variant = i % 2 ? ChessVariant::Standard : ChessVariant::Chess960;
        host.timeControl = TimeControl::Rapid10;
        std::snprintf(host.displayName, sizeof(host.displayName), "Player%d", i + 1);
    }
    lobby.m_hostListDirty = true;
    capture("hosts");
    lobby.m_connecting = true;
    lobby.showPairCodeModal("382014");
    capture("pairing");
    lobby.cancelPairing();

    lobby.showLocalWhiteMenu();
    capture("white");
    lobby.m_localWhiteProfileIndex = lobby.m_profiles.activeIndex;
    lobby.showLocalBlackMenu();
    capture("black");
    lobby.startLocalGame(LobbyScene::GUEST_PROFILE_INDEX);
    CHECK(scenes().active() == &game);
    capture("game");
    game.m_boardGrid.setCursor(game.toGridCol(4), game.toGridRow(1));
    key(game, Key::ENTER);
    CHECK(game.m_uiState == ChessScene::UIState::ShowMoves);
    capture("selected");
    key(game, Key::ESCAPE);
    line(game, {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6"});
    capture("opening");
    game.m_boardGrid.setCursor(game.toGridCol(1), game.toGridRow(4));
    key(game, Key::ENTER);
    capture("bishop");
    key(game, Key::ESCAPE);
    line(game, {"b5c6", "d7c6"});
    capture("capture");
    line(game, {"e1g1", "c8g4", "h2h3", "g4h5", "d2d3", "g8f6",
                "c1e3", "f8d6", "b1d2", "e8g8", "d2c4", "f8e8"});
    capture("middlegame");
    key(game, 'v');
    key(game, '<');
    CHECK(game.m_uiState == ChessScene::UIState::Reviewing);
    capture("review");
    key(game, Key::ESCAPE);
    key(game, 'b');
    capture("alternate-pieces");
    key(game, 't');
    capture("alternate-board");
    key(game, 'h');
    capture("help");
    key(game, Key::ESCAPE);
    key(game, 'n');
    CHECK(game.m_exitModal.isVisible());
    capture("exit");
    key(game, Key::ESCAPE);
    // Simulate returning after a restart with the real persisted game.
    scenes().pop();
    CHECK(lobby.m_resumeAvailable);
    capture("resume");
    lobby.startLocalGame(LobbyScene::GUEST_PROFILE_INDEX);
    capture("replace");
    drainScenes();
}

void checkmate() {
    NvsBlobStore::db.clear();
    ChessScene game;
    LobbyScene lobby;
    game.setup();
    lobby.setup(&game);
    CHECK(scenes().push(&lobby));
    lobby.m_localWhiteProfileIndex = lobby.m_profiles.activeIndex;
    lobby.startLocalGame(LobbyScene::GUEST_PROFILE_INDEX);
    line(game, {"f2f3", "e7e5", "g2g4", "d8h4"});
    CHECK(game.m_termination == TerminationReason::Checkmate);
    capture("checkmate");
    key(game, Key::ESCAPE);
    CHECK(scenes().active() == &lobby && lobby.m_profiles.historyCount == 1);
    lobby.showHistoryMenu();
    capture("history");
    lobby.showHistoryDetail(0);
    capture("history-detail");
    CHECK(GameRecords::renameProfile(lobby.m_profiles, 0, "Grandmaster1"));
    CHECK(GameRecords::addProfile(lobby.m_profiles, 2, "Morgan"));
    CHECK(GameRecords::addProfile(lobby.m_profiles, 3, "Rook"));
    CHECK(GameRecords::addProfile(lobby.m_profiles, 4, "Casey"));
    CHECK(GameRecords::setActiveProfile(lobby.m_profiles, 0));
    CHECK(ProfileStorage::save(lobby.m_profiles));
    lobby.showProfilesMenu();
    capture("profiles-full");
    lobby.showMenu();
    InputEvent down;
    down.type = EventType::KeyDown;
    down.key = Key::DOWN;
    for (int i = 0; i < 5; ++i) lobby.routeInput(down);
    capture("home-puzzles");
    NvsBlobStore::failRead = true;
    lobby.showMenu();
    capture("storage-error");
    NvsBlobStore::failRead = false;
    drainScenes();
}

void variants() {
    ChessScene timed;
    TurnTests::startTimed(timed, TimeControl::Blitz3, false);
    line(timed, {"d2d4", "g8f6", "c2c4", "g7g6"});
    capture("timed", 18500);
    capture("low-time", 158000);
    drainScenes();

    ChessScene computer;
    TurnTests::startTimed(computer, TimeControl::Bullet1, true);
    play(computer, Move{{4,1}, {4,3}});
    capture("thinking");
    drainScenes();

    ChessScene online;
    online.setup();
    online.setTimeControl(TimeControl::Rapid10);
    uint8_t testKey[32] = {};
    prepareOnline(online, PieceColor::Black, testKey);
    CHECK(scenes().push(&online));
    capture("online");
    key(online, 'h');
    capture("online-help");
    drainScenes();

    ChessScene shuffled;
    shuffled.setup();
    shuffled.setVariant(ChessVariant::Chess960);
    shuffled.setPositionIndex(42);
    shuffled.clearNetworkMode();
    CHECK(scenes().push(&shuffled));
    capture("chess960");
    drainScenes();

    ChessScene puzzle;
    puzzle.setup();
    puzzle.setPuzzleMode(12);
    CHECK(scenes().push(&puzzle));
    capture("puzzle");
    key(puzzle, 'h');
    key(puzzle, 'h');
    capture("hint");
    play(puzzle, puzzle.m_puzzleSolution[0]);
    tick(puzzle, 750);
    capture("puzzle-reply", 300);
    play(puzzle, puzzle.m_puzzleSolution[2]);
    CHECK(puzzle.m_gameOverModal.isVisible());
    capture("solved");
    drainScenes();
}

} // namespace Gallery

int main() {
    CHECK(Gallery::screen.create(SCREEN_W, SCREEN_H, false));
    input().init();
    Gallery::menusAndGame();
    Gallery::checkmate();
    Gallery::variants();
}
