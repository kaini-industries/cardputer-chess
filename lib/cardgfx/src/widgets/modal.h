#ifndef CARDGFX_WIDGET_MODAL_H
#define CARDGFX_WIDGET_MODAL_H

#include "../cardgfx_widget.h"
#include "modal_art.h"
#include <cstring>
#include <functional>

namespace CardGFX {

/**
 * Modal: a full-screen dialog with title, message, and up to 8 buttons.
 *
 * Designed to be pushed as a scene overlay. The Modal handles its own
 * focus between buttons and calls the appropriate callback on selection.
 *
 * Usage:
 *   Modal dialog;
 *   dialog.setTitle("Draw Offer");
 *   dialog.setMessage("Opponent offers a draw.");
 *   dialog.addButton("Accept", [](){ ... });
 *   dialog.addButton("Decline", [](){ ... });
 */
class Modal : public Widget {
public:
    static constexpr uint8_t MAX_BUTTONS    = 8;
    static constexpr uint8_t MAX_TITLE_LEN  = 24;
    static constexpr uint8_t MAX_MSG_LEN    = 80;
    static constexpr uint8_t MAX_BTN_LEN    = 24;

    using ButtonCallback = std::function<void()>;
    using InputCallback = std::function<bool(const InputEvent&)>;
    using Style = ModalArt::Style;

    Modal() {
        m_focusable = true;
        m_visible = false;  // Hidden by default
    }

    // ── Content ──────────────────────────────────────────────────

    const char* title() const { return m_title; }
    const char* message() const { return m_message; }
    uint8_t buttonCount() const { return m_buttonCount; }
    uint8_t selectedButton() const { return m_selectedButton; }
    const char* buttonLabel(uint8_t i) const {
        return i < m_buttonCount ? m_buttons[i].label : "";
    }

    // Styles belong to one menu. Configure them after clearButtons().
    void setStyle(Style style) { m_style = style; m_animationMs = 0; markDirty(); }
    Style style() const { return m_style; }
    void setProgress(uint16_t done, uint16_t total) {
        m_done = done;
        m_total = total;
        markDirty();
    }

    void setTitle(const char* title) {
        strncpy(m_title, title, MAX_TITLE_LEN - 1);
        m_title[MAX_TITLE_LEN - 1] = '\0';
        markDirty();
    }

    void setMessage(const char* msg) {
        strncpy(m_message, msg, MAX_MSG_LEN - 1);
        m_message[MAX_MSG_LEN - 1] = '\0';
        markDirty();
    }

    void setEscapeCallback(ButtonCallback cb) {
        m_escapeCallback = cb;
        m_hasEscapeCallback = (cb != nullptr);
    }

    // Optional modal-specific shortcuts (for example, a documented scene
    // hotkey). Return true to consume the event before normal button handling.
    void setInputCallback(InputCallback cb) { m_inputCallback = cb; }

    /**
     * Configure whether Space activates the selected button.
     * Enabled by default for backwards compatibility.
     */
    void setSpaceActivates(bool enabled) { m_spaceActivates = enabled; }

    bool addButton(const char* label, ButtonCallback cb) {
        if (m_buttonCount >= MAX_BUTTONS) return false;
        strncpy(m_buttons[m_buttonCount].label, label, MAX_BTN_LEN - 1);
        m_buttons[m_buttonCount].label[MAX_BTN_LEN - 1] = '\0';
        m_buttons[m_buttonCount].callback = cb;
        m_buttonCount++;
        markDirty();
        return true;
    }

    void clearButtons() {
        ++m_inputRevision;
        m_style = Style::Normal;
        m_animationMs = 0;
        m_done = m_total = 0;
        m_buttonCount = 0;
        m_selectedButton = 0;
        m_escapeCallback = nullptr;
        m_hasEscapeCallback = false;
        m_inputCallback = nullptr;
        markDirty();
    }

    /** Show the modal and reset selection. */
    void show() {
        ++m_inputRevision;
        m_visible = true;
        m_selectedButton = 0;
        markDirty();
    }

    /** Hide the modal. */
    void hide() {
        m_visible = false;
        markDirty();
    }

    // ── Lifecycle ────────────────────────────────────────────────

    void onTick(uint32_t dt_ms) override {
        const uint16_t previous = m_animationMs;
        // The cup settles once. Wireless waiting repeats until a host appears.
        // Neither animation changes input timing or moves the selected row.
        if (m_style == Style::Result && m_animationMs < 560) {
            m_animationMs = dt_ms >= 560u - m_animationMs ? 560 : m_animationMs + dt_ms;
            if (previous / 70 != m_animationMs / 70) markDirty();
        } else if (m_style == Style::Network && m_buttonCount <= 1) {
            m_animationMs = (m_animationMs + dt_ms) % 1200;
            if (previous / 300 != m_animationMs / 300) markDirty();
        }
    }

    void onDraw(Canvas& canvas, const Theme& theme) override {
        canvas.fill(theme.bgPrimary);
        const int w = m_bounds.w, h = m_bounds.h;
        if (w < 40 || h < 18) return;

        MessageLine lines[MAX_MSG_LEN] = {};
        const int columns = (w - 16 + FONT_SPACING) / (FONT_CHAR_W + FONT_SPACING);
        const int count = buildMessageLines(lines, MAX_MSG_LEN,
            columns < MAX_MSG_LEN ? columns : MAX_MSG_LEN - 1);

        // Reserve a visible action for every button before expanding the art.
        const int bodyEnd = h - 4 - 10 * m_buttonCount;
        const bool result = m_style == Style::Result && w >= 180 &&
                            bodyEnd >= 62 + count * 11;
        int y = drawHeading(canvas, theme, result, bodyEnd - count * 9);
        if (m_style == Style::PairCode && count == 1 && w >= 180 && bodyEnd >= y + 48 &&
            drawCode(canvas, theme, y)) {
            y += 48;
        } else if (count) {
            const bool controls = m_style == Style::Controls &&
                                  bodyEnd >= y + count * 15;
            const int scale = result && count == 1 &&
                canvas.textWidth(m_message, 2) <= w - 16 ? 2 : 1;
            int advance = controls ? 15 : m_buttonCount <= 2 ? 13 : 11;
            if (y + count * advance > bodyEnd) advance = 9;
            const int messageH = (count - 1) * advance + FONT_CHAR_H * scale;
            const int slack = h - y - messageH - 10 - m_buttonCount * 28;
            const bool waiting = m_style == Style::Network && m_buttonCount <= 1 &&
                                 w >= 140 && slack >= 34;
            if (waiting) {
                y += (slack - 34) / 2;
                ModalArt::wireless(canvas, theme, y, m_animationMs / 300);
                y += 34;
            } else if (slack > 0 && !result) {
                y += slack / 2;
            }
            char text[MAX_MSG_LEN];
            for (int i = 0; i < count && y + FONT_CHAR_H * scale <= bodyEnd; ++i) {
                memcpy(text, m_message + lines[i].start, lines[i].length);
                text[lines[i].length] = '\0';
                if (controls) {
                    drawShortcut(canvas, theme, y, text);
                } else {
                    const int x = result || waiting ?
                        (w - canvas.textWidth(text, scale)) / 2 : 9;
                    canvas.drawText(x, y, text, result || m_buttonCount <= 2
                        ? theme.fgPrimary : theme.fgSecondary, scale);
                    if (count == 1 && m_total) drawMeter(canvas, theme, y, text);
                }
                y += i + 1 < count ? advance : FONT_CHAR_H * scale;
            }
            y += controls ? 8 : m_buttonCount >= 5 ? 4 : 6;
        }
        if (m_buttonCount) drawButtons(canvas, theme, y < bodyEnd ? y : bodyEnd);
    }

    bool onInput(const InputEvent& event) override {
        if (!event.isDown() && !event.isRepeat()) return false;

        // Modal shortcuts are actions, so they are edge-triggered just like
        // button activation. Directional keys retain their repeat behavior.
        if (event.isDown() && m_inputCallback && m_inputCallback(event)) {
            return true;
        }

        switch (event.key) {
        case Key::LEFT:
        case Key::UP:
            if (m_selectedButton > 0) { m_selectedButton--; markDirty(); }
            return true;
        case Key::RIGHT:
        case Key::DOWN:
            if (m_buttonCount > 0 &&
                m_selectedButton + 1 < m_buttonCount) {
                m_selectedButton++; markDirty();
            }
            return true;
        case Key::ENTER:
            if (event.isDown() && m_selectedButton < m_buttonCount &&
                m_buttons[m_selectedButton].callback) {
                m_buttons[m_selectedButton].callback();
            }
            return true;
        case Key::SPACE:
            if (event.isDown() && m_spaceActivates &&
                m_selectedButton < m_buttonCount &&
                m_buttons[m_selectedButton].callback) {
                m_buttons[m_selectedButton].callback();
            }
            return true;
        case Key::ESCAPE:
            if (event.isDown()) {
                if (m_hasEscapeCallback) {
                    m_escapeCallback();
                } else if (m_buttonCount > 0 &&
                           m_buttons[m_buttonCount - 1].callback) {
                    m_buttons[m_buttonCount - 1].callback();
                }
            }
            return true;
        default:
            return true;  // Modal consumes all input
        }
    }

private:
    struct MessageLine {
        uint8_t start = 0;
        uint8_t length = 0;
    };

    struct Button {
        char label[MAX_BTN_LEN] = {};
        ButtonCallback callback = nullptr;
    };

    int drawHeading(Canvas& canvas, const Theme& theme, bool result, int room) const {
        const int w = m_bounds.w;
        if (!*m_title) return 6;
        if (result) {
            const int cx = w / 2;
            static constexpr int lift[] = {0, 2, 3, 3, 2, 0, -1, 0, 0};
            const int dy = lift[m_animationMs / 70];
            ModalArt::icon(canvas, theme, m_style, cx - 15, 4 - dy, 3);
            for (int side : {-1, 1}) {
                ModalArt::sparkle(canvas, cx + side * (31 + dy), 12 - dy, theme.accent);
                ModalArt::sparkle(canvas, cx + side * (54 - dy), 23 + dy, theme.success);
                canvas.fillRect(cx + side * 44, 7, 3, 3, theme.error);
                canvas.fillRect(cx + side * 72, 14, 2, 4, theme.accent);
                canvas.fillRect(cx + side * 88, 29, 3, 2, theme.success);
            }
            const int scale = canvas.textWidth(m_title, 2) <= w - 16 ? 2 : 1;
            canvas.drawText((w - canvas.textWidth(m_title, scale)) / 2, 40,
                            m_title, theme.accent, scale);
            return 60;
        }

        // Keep the pattern above the message even with a compact heading.
        const int scale = room >= 30 && w >= 80 ? 2 : 1;
        for (int row = 0; row < 2 * scale; ++row)
            for (int col = row; col < 12; col += 2)
                canvas.fillRect(w - 6 * (col + 1), row * 6, 6, 6, theme.bgSecondary);

        const int x = 12 + 12 * scale;
        const int width = w - x - 6;
        const uint16_t ink = m_style == Style::Warning ? theme.error : theme.fgPrimary;
        const char* split = nullptr;
        if (scale == 2 && room >= 46 && canvas.textWidth(m_title, 2) > width) {
            // Balance long titles across two lines at full scale.
            const int length = strlen(m_title);
            int best = length;
            for (const char* p = m_title; *p; ++p) {
                if (*p != ' ') continue;
                const int first = p - m_title;
                const int second = length - first - 1;
                const int longest = first > second ? first : second;
                if (longest < best && longest * 12 - 2 <= width) {
                    split = p;
                    best = longest;
                }
            }
        }
        const int height = split ? 32 : scale * 10;
        const int top = scale == 2 ? 6 : 3;
        ModalArt::icon(canvas, theme, m_style, 8, top + (height - 10 * scale) / 2, scale);
        if (split) {
            char first[MAX_TITLE_LEN] = {};
            memcpy(first, m_title, split - m_title);
            canvas.drawText(x, top, first, ink, 2);
            canvas.drawText(x, top + 18, split + 1, ink, 2);
        } else {
            const int size = canvas.textWidth(m_title, scale) <= width ? scale : 1;
            canvas.drawText(x, top + (height - FONT_CHAR_H * size) / 2, m_title, ink, size);
            if (scale == 2 && x + canvas.textWidth(m_title, size) < w - 34) {
                ModalArt::sparkle(canvas, w - 15, 11, theme.accent);
                canvas.fillRect(w - 26, 18, 2, 2, theme.success);
            }
        }
        return top + height + 4;
    }

    // Pairing messages end in a six-digit code. Keep any other status
    // (such as a timeout) on the normal text path.
    bool drawCode(Canvas& canvas, const Theme& theme, int y) const {
        const char* separator = strrchr(m_message, ' ');
        if (!separator || strlen(separator + 1) != 6 ||
            strspn(separator + 1, "0123456789") != 6) return false;
        char label[MAX_MSG_LEN] = {};
        memcpy(label, m_message, separator - m_message);
        const int w = m_bounds.w;
        canvas.drawText((w - canvas.textWidth(label)) / 2, y + 1, label, theme.fgSecondary);
        const char* code = separator + 1;
        const int x = (w - canvas.textWidth(code, 4)) / 2;
        canvas.drawText(x, y + 13, code, theme.success, 4);
        ModalArt::sparkle(canvas, x - 16, y + 26, theme.accent);
        ModalArt::sparkle(canvas, w - x + 15, y + 26, theme.accent);
        return true;
    }

    void drawMeter(Canvas& canvas, const Theme& theme, int y, const char* label) const {
        const int x = 20 + canvas.textWidth(label);
        const int width = m_bounds.w - x - 9;
        if (width < 20) return;
        canvas.fillRect(x, y + 1, width, 5, theme.bgTertiary);
        const int fill = m_done >= m_total ? width : width * m_done / m_total;
        if (fill) canvas.fillRect(x, y + 1, fill, 5, theme.success);
        if (width >= 4 * m_total) {
            for (int i = 1; i < m_total; ++i)
                canvas.drawVLine(x + width * i / m_total, y + 1, 5, theme.bgPrimary);
        }
    }

    // The controls screen groups one or two "key action" pairs per line,
    // separated by two spaces. Give the key names their own keycaps.
    void drawShortcut(Canvas& canvas, const Theme& theme, int y, char* text) const {
        char* second = strstr(text, "  ");
        if (second) *second = '\0';
        auto shortcut = [&](int x, int actionX, char* pair) {
            char* space = strchr(pair, ' ');
            if (!space) {
                canvas.drawText(x, y, pair, theme.fgPrimary);
                return;
            }
            *space = '\0';
            const int width = canvas.textWidth(pair);
            const int keyW = width < 9 ? 17 : width + 8;
            ModalArt::bar(canvas, x, y - 2, keyW, 12, theme.bgTertiary, theme.fgSecondary);
            canvas.drawText(x + (keyW - width) / 2, y, pair, theme.success);
            canvas.drawText(actionX, y, space + 1, theme.fgPrimary);
        };
        shortcut(8, 64, text);
        if (second) shortcut(m_bounds.w / 2 + 6, m_bounds.w / 2 + 29, second + 2);
    }

    void drawButtons(Canvas& canvas, const Theme& theme, int top) const {
        const int width = m_bounds.w - 16;
        const int space = m_bounds.h - 4 - top;
        const int pitch = space / m_buttonCount < 28 ? space / m_buttonCount : 28;
        const int height = pitch - (pitch >= 20 ? 3 : 1);
        if (height < FONT_CHAR_H) return;
        // Match the scale across all rows, including when focus changes.
        int scale = height >= 17 ? 2 : 1;
        for (uint8_t i = 0; i < m_buttonCount; ++i)
            if (canvas.textWidth(buttonLabel(i), scale) > width - 46) scale = 1;
        int y = top + space - m_buttonCount * pitch;
        for (uint8_t i = 0; i < m_buttonCount; ++i, y += pitch) {
            const bool selected = i == m_selectedButton;
            const uint16_t ink = selected ? theme.bgPrimary : theme.fgPrimary;
            ModalArt::bar(canvas, 8, y, width, height,
                selected ? theme.accent : theme.bgSecondary,
                selected ? theme.accentActive : theme.bgSecondary);
            const int mid = y + (height - 1) / 2;
            if (selected) {
                static constexpr uint8_t pointer[] = {0x80,0xe0,0xf8,0xfe,0xf8,0xe0,0x80};
                static constexpr uint8_t enter[] = {0x11,0x21,0x41,0xff,0x40,0x20,0x10};
                canvas.drawBitmap1Bit(16, mid - 3, pointer, 7, 7, ink);
                canvas.drawBitmap1Bit(width - 9, mid - 3, enter, 8, 7, ink);
            } else {
                canvas.fillRect(17, mid - 1, 3, 3, theme.bgTertiary);
            }
            canvas.drawText(31, y + (height - scale * FONT_CHAR_H) / 2,
                            buttonLabel(i), ink, scale);
        }
    }

    uint8_t buildMessageLines(MessageLine* lines, uint8_t capacity,
                              uint8_t maxChars) const {
        if (!lines || capacity == 0 || maxChars == 0 || !m_message[0]) {
            return 0;
        }

        const uint8_t messageLen =
            static_cast<uint8_t>(strlen(m_message));
        uint8_t count = 0;
        uint8_t pos = 0;

        while (pos < messageLen && count < capacity) {
            // Spaces introduced at a wrap boundary are separators rather than
            // indentation; skipping them avoids an empty line after a word
            // whose length exactly fills the preceding physical line.
            while (pos < messageLen && m_message[pos] == ' ') ++pos;
            if (pos >= messageLen) break;

            if (m_message[pos] == '\n') {
                lines[count].start = pos;
                lines[count].length = 0;
                ++count;
                ++pos;
                continue;
            }

            const uint8_t start = pos;
            uint8_t length = 0;
            while (pos < messageLen && m_message[pos] != '\n' &&
                   length < maxChars) {
                ++pos;
                ++length;
            }

            // Prefer a word boundary when a physical line is too long. The
            // source is untouched; the next slice simply begins after spaces.
            if (pos < messageLen && m_message[pos] != '\n' &&
                length == maxChars && m_message[pos] != ' ') {
                uint8_t split = length;
                while (split > 0 && m_message[start + split - 1] != ' ') {
                    --split;
                }
                if (split > 0) {
                    length = static_cast<uint8_t>(split - 1);
                    pos = static_cast<uint8_t>(start + split);
                    while (pos < messageLen && m_message[pos] == ' ') ++pos;
                }
            } else if (pos < messageLen && m_message[pos] == '\n') {
                ++pos;
            }

            lines[count].start = start;
            lines[count].length = length;
            ++count;
        }

        // A terminal newline denotes a final empty line.
        if (count < capacity && messageLen > 0 &&
            m_message[messageLen - 1] == '\n') {
            lines[count].start = messageLen;
            lines[count].length = 0;
            ++count;
        }
        return count;
    }

    char    m_title[MAX_TITLE_LEN] = {};
    char    m_message[MAX_MSG_LEN] = {};
    Button  m_buttons[MAX_BUTTONS] = {};
    uint8_t m_buttonCount = 0;
    uint8_t m_selectedButton = 0;
    Style m_style = Style::Normal;
    uint16_t m_animationMs = 0;
    uint16_t m_done = 0, m_total = 0;
    bool m_spaceActivates = true;
    ButtonCallback m_escapeCallback = nullptr;
    bool m_hasEscapeCallback = false;
    InputCallback m_inputCallback = nullptr;
};

} // namespace CardGFX

#endif // CARDGFX_WIDGET_MODAL_H
