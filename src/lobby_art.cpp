#include "lobby_art.h"
#include "pocket_queen.h"
#include <cstring>
#include <utility>

using namespace CardGFX;

namespace {
using HAL::rgb565;
constexpr int Horizon = 94;
constexpr int Split = 112;

struct Choice {
    const char* name;
    uint16_t icon[11];
};

// Each bit is one native pixel. The labels and icons share the mode order.
constexpr Choice choices[] = {
    {"Resume",      {0x000,0x210,0x318,0x39c,0x3de,0x3ff,0x3de,0x39c,0x318,0x210,0x000}},
    {"Pass & play", {0x000,0x18c,0x39c,0x39c,0x18c,0x000,0x39c,0x7be,0x7be,0x000,0x000}},
    {"Play vs AI",  {0x020,0x020,0x1fc,0x202,0x6da,0x6da,0x602,0x272,0x1fc,0x000,0x000}},
    {"Host game",   {0x070,0x18c,0x202,0x471,0x58d,0x125,0x070,0x020,0x020,0x0f8,0x000}},
    {"Join game",   {0x000,0x0fc,0x004,0x044,0x024,0x7f4,0x024,0x044,0x004,0x0fc,0x000}},
    {"Profiles",    {0x070,0x0f8,0x0f8,0x0f8,0x070,0x000,0x0f8,0x1fc,0x3fe,0x3fe,0x000}},
    {"Puzzles",     {0x060,0x0f0,0x060,0x3fc,0x3fc,0x1fe,0x0ff,0x1fe,0x3fc,0x3fc,0x000}},
};

void icon(Canvas& c, int x, int y, const uint16_t* bits, uint16_t ink) {
    for (int row = 0; row < 11; ++row)
        for (int col = 0; col < 11; ++col)
            if (bits[row] & (0x400 >> col)) c.setPixel(x + col, y + row, ink);
}

void shine(Canvas& c, int x, int y, uint16_t ink, int r) {
    c.drawHLine(x - r, y, r * 2 + 1, ink);
    c.drawVLine(x, y - r, r * 2 + 1, ink);
    if (r >= 3) c.fillRect(x - 1, y - 1, 3, 3, ink);
}

void wordmark(Canvas& c, const Theme& t) {
    // Hand-lettered double-pixel capitals with a stepped amber edge.
    static constexpr uint8_t logo[][10] = {
        {0x7e,0xff,0xe7,0xe7,0xe0,0xe0,0xe0,0xe7,0xff,0x7e},
        {0xe7,0xe7,0xe7,0xe7,0xff,0xff,0xe7,0xe7,0xe7,0xe7},
        {0xff,0xff,0xe0,0xe0,0xfe,0xfe,0xe0,0xe0,0xff,0xff},
        {0x7f,0xff,0xe0,0xe0,0xfe,0x7f,0x07,0x07,0xff,0xfe},
    };
    for (int pass = 0; pass < 3; ++pass) {
        for (int i = 0; i < 5; ++i) {
            for (int row = 0; row < 10; ++row) {
                for (int col = 0; col < 8; ++col) {
                    if (!(logo[i == 4 ? 3 : i][row] & (0x80 >> col))) continue;
                    const int x = 8 + 20 * i + 2 * col;
                    const int y = 18 + 2 * row;
                    if (pass == 0) c.fillRect(x - 2, y - 2, 6, 9, t.bgPrimary);
                    if (pass == 1) c.fillRect(x, y + 3, 2, 2, rgb565(213, 87, 41));
                    if (pass == 2) {
                        c.fillRect(x, y, 2, 2, row < 5 ? rgb565(255,224,93) : t.accent);
                        if (!row) c.drawHLine(x, y, 2, t.fgPrimary);
                    }
                }
            }
        }
    }
    for (int i = 0; i < 9; ++i) {
        const char letter[] = {"CARDPUTER"[i], 0};
        c.drawText(21 + i * 8, 6, letter, t.bgPrimary, 1);
    }
    c.drawHLine(6, 9, 11, t.bgPrimary);
    c.drawHLine(95, 9, 11, t.bgPrimary);
}

void turret(Canvas& c, int x, int y, uint16_t stone, uint16_t deep) {
    c.fillRect(x + 2, y + 6, 12, Horizon - y - 6, stone);
    c.fillRect(x + 10, y + 6, 4, Horizon - y - 6, deep);
    c.fillRect(x, y + 3, 16, 4, stone);
    for (int i = 0; i < 3; ++i) c.fillRect(x + i * 6, y, 4, 3, stone);
    c.fillRect(x + 5, y + 10, 2, 5, deep);
    c.drawVLine(x + 7, y - 11, 11, deep);
    c.fillRect(x + 8, y - 11, 8, 3, rgb565(237,75,57));
    c.fillRect(x + 8, y - 8, 5, 1, rgb565(237,75,57));
}

// A checkerboard recedes into the skyline. Tile boundaries widen as each
// scanline approaches the foreground. Used again while waiting for a peer.
void tiles(Canvas& c, int width, int top, int depth) {
    const uint16_t dark = rgb565(38, 108, 119);
    const uint16_t light = rgb565(124, 204, 168);
    for (int y = 0; y < depth; ++y) {
        const int pitch = 40 + y * 2;
        const int row = (y >= 4) + (y >= 10) + (y >= 18) + (y >= 29);
        const int center = width / 2;
        int start = 0;
        for (int tile = 0; start < center; ++tile) {
            int end = pitch * (2 * tile + 1) / 8;
            if (end > center) end = center;
            const auto color = (tile + row) % 2 ? dark : light;
            c.drawHLine(center + start, top + y, end - start, color);
            c.drawHLine(center - end, top + y, end - start, color);
            start = end;
        }
    }
}

void landscape(Canvas& c, const Theme& t, uint32_t elapsed) {
    const uint16_t sky = rgb565(88, 204, 199);
    const uint16_t sun = rgb565(255, 219, 109);
    const uint16_t stone = rgb565(57, 145, 153);
    const uint16_t deep = rgb565(34, 105, 123);
    c.fillRect(0, 0, Split, Horizon, sky);
    c.fillRect(0, 51, Split, Horizon - 51, rgb565(130, 223, 194));
    c.fillRect(0, 66, Split, Horizon - 66, rgb565(193, 237, 191));
    c.fillCircle(55, 82, 32, sun);
    for (int i : {0, 1}) {
        const int x = i ? 85 : 0;
        const int y = i ? 68 : 58;
        c.fillRect(x, y, 27, 3, t.fgPrimary);
        c.fillRect(x + 5, y - 3, 15, 3, t.fgPrimary);
        c.fillRect(x + 9, y - 6, 7, 3, t.fgPrimary);
    }
    c.fillRect(0, 84, Split, 10, stone);
    for (int x = 1; x < Split; x += 8) c.fillRect(x, 81, 5, 3, stone);
    turret(c, 3, 72, stone, deep);
    turret(c, 93, 76, stone, deep);
    tiles(c, Split, Horizon, SCREEN_H - Horizon);
    c.drawHLine(0, Horizon, Split, deep);
    c.fillRect(26, 118, 60, 3, deep);
    c.fillRect(31, 121, 50, 2, deep);
    PocketQueen::draw(c, Split / 2, 47, 2, PocketQueen::blinking(elapsed));
    wordmark(c, t);
    const bool twinkle = (elapsed / 600) & 1;
    shine(c, 31, 49, t.fgPrimary, twinkle ? 1 : 3);
    shine(c, 80, 49, t.fgPrimary, twinkle ? 3 : 1);
    shine(c, 90, 74, t.fgPrimary, 2);
    shine(c, 22, 73, t.fgPrimary, 1);
}

void keycap(Canvas& c, int x, int y, const char* key, const Theme& t) {
    const int w = c.textWidth(key, 1) + 6;
    c.fillRect(x + 1, y, w - 2, 11, t.fgSecondary);
    c.fillRect(x, y + 1, w, 9, t.fgSecondary);
    c.drawHLine(x + 1, y + 10, w - 2, t.border);
    c.drawText(x + 3, y + 1, key, t.bgPrimary, 1);
}
} // namespace

void LobbyMenu::addMode(Mode mode, ButtonCallback callback) {
    const auto index = buttonCount();
    if (addButton(choices[static_cast<unsigned>(mode)].name, std::move(callback)))
        m_modes[index] = mode;
}

void LobbyMenu::onTick(uint32_t ms) {
    if (style() != Style::Home) return Modal::onTick(ms);
    const uint32_t last = m_elapsed;
    m_elapsed = (m_elapsed + ms) % 4200;
    if (last / 600 != m_elapsed / 600 ||
        PocketQueen::blinking(last) != PocketQueen::blinking(m_elapsed)) markDirty();
}

void LobbyMenu::onDraw(Canvas& c, const Theme& t) {
    if (style() != Style::Home || c.width() != SCREEN_W || c.height() != SCREEN_H) {
        Modal::onDraw(c, t);
        return;
    }
    c.fill(t.bgPrimary);
    landscape(c, t, m_elapsed);
    c.fillRect(Split, 0, SCREEN_W - Split, 16, t.bgSecondary);
    static constexpr uint16_t crown[] = {0,0x020,0x421,0x673,0x777,0x3fe,0x3fe,0,0x3fe,0,0};
    constexpr char version[] = "v" FIRMWARE_VERSION;
    const int versionX = SCREEN_W - c.textWidth(version, 1) - 5;
    const bool showCrown = Split + 24 + c.textWidth(title(), 1) <= versionX;
    if (showCrown) icon(c, Split + 5, 3, crown, t.accent);
    const int nameX = Split + (showCrown ? 20 : 5);
    c.drawText(nameX, 4, title(), t.fgPrimary, 1);
    if (nameX + c.textWidth(title(), 1) + 4 <= versionX)
        c.drawText(versionX, 4, version, t.fgSecondary, 1);

    const bool resume = buttonCount() == 7;
    const int pitch = resume ? 14 : 16;
    for (uint8_t i = 0; i < buttonCount(); ++i) {
        const int y = (resume ? 19 : 20) + i * pitch;
        const bool active = selectedButton() == i;
        const uint16_t ink = active ? t.bgPrimary : t.fgPrimary;
        if (active) {
            c.fillRect(Split + 4, y, 120, pitch - 2, t.accent);
            c.fillRect(Split + 3, y + 1, 122, pitch - 4, t.accent);
            c.drawHLine(Split + 4, y + pitch - 2, 120, t.accentActive);
            for (int dx = 0; dx < 4; ++dx)
                c.drawVLine(Split + 7 + dx, y + pitch / 2 - 4 + dx, 7 - dx * 2, ink);
        }
        const unsigned mode = static_cast<unsigned>(m_modes[i]);
        const uint16_t colors[] = {t.accent, t.success, t.accentActive, t.success,
                                   t.success, t.fgSecondary, t.accent};
        icon(c, Split + 16, y + pitch / 2 - 6, choices[mode].icon, active ? ink : colors[mode]);
        c.drawText(Split + 33, y + pitch / 2 - 4, buttonLabel(i), ink, 1);
        if (active) {
            const int cy = y + pitch / 2;
            c.drawVLine(229, cy - 4, 5, ink);
            c.drawHLine(221, cy, 9, ink);
            c.drawLine(221, cy, 224, cy - 3, ink);
            c.drawLine(221, cy, 224, cy + 3, ink);
        }
    }
    c.fillRect(Split, 118, SCREEN_W - Split, 17, t.bgSecondary);
    keycap(c, 116, 121, ";", t);
    keycap(c, 129, 121, ".", t);
    c.drawText(144, 123, "Move", t.fgSecondary, 1);
    keycap(c, 171, 121, "Enter", t);
    c.drawText(210, 123, "Pick", t.fgSecondary, 1);
    // Radio failures or pairing timeouts can be reported just after a
    // return to the main menu. Keep them visible without hiding any option.
    if (message()[0]) {
        c.fillRect(0, 0, SCREEN_W, 18, t.error);
        char first[39]{};
        std::strncpy(first, message(), 38);
        c.drawText(5, 1, first, t.bgPrimary, 1);
        if (std::strlen(message()) > 38) c.drawText(5, 9, message() + 38, t.bgPrimary, 1);
    }
}

void LobbyBackdrop::onTick(uint32_t ms) {
    if (m_editing) return;
    const uint32_t last = m_elapsed;
    m_elapsed = (m_elapsed + ms) % 1600;
    if (m_elapsed / 400 != last / 400) markDirty();
}

void LobbyBackdrop::onDraw(Canvas& c, const Theme& t) {
    c.fill(t.bgPrimary);
    tiles(c, SCREEN_W, 116, 19);
    if (m_editing) {
        icon(c, 115, 19, choices[static_cast<unsigned>(LobbyMenu::Mode::Profiles)].icon, t.accent);
        keycap(c, 87, 101, "Enter", t);
        c.drawText(129, 103, "Save", t.fgPrimary, 1);
    } else {
        c.fillCircle(120, 55, 36, t.bgSecondary);
        PocketQueen::draw(c, 120, 19, 2);
        for (int i = 0; i < 3; ++i) {
            const uint16_t ink = i < int(m_elapsed / 400) ? t.success : t.divider;
            for (int dir : {-1, 1}) {
                int x = 120 + (43 + 8 * i) * dir;
                int y = 48 - 4 * i;
                c.fillRect(x, y, 3, 9 + 8 * i, ink);
                c.fillRect(x - 2 * dir, y - 3, 3, 4, ink);
                c.fillRect(x - 2 * dir, y + 8 + 8 * i, 3, 4, ink);
            }
        }
    }
}
