#ifndef CARDGFX_WIDGET_TEXT_INPUT_H
#define CARDGFX_WIDGET_TEXT_INPUT_H

#include "../cardgfx_widget.h"
#include "modal_art.h"
#include <cstdio>
#include <cstring>
#include <functional>

namespace CardGFX {

/**
 * TextInput: single-line text entry with cursor.
 *
 * Handles printable character input, backspace, cursor movement,
 * and emits an onSubmit callback when Enter is pressed.
 */
class TextInput : public Widget {
public:
    using SubmitCallback = std::function<void(const char* text)>;

    TextInput() {
        m_focusable = true;
        m_acceptsText = true;
        m_buffer[0] = '\0';
    }

    // ── Content ──────────────────────────────────────────────────

    void setText(const char* text) {
        if (!text) { m_buffer[0] = '\0'; m_cursor = 0; }
        else {
            strncpy(m_buffer, text, MAX_LEN - 1);
            m_buffer[MAX_LEN - 1] = '\0';
            m_cursor = strlen(m_buffer);
        }
        markDirty();
    }

    const char* text() const { return m_buffer; }
    uint8_t length() const { return (uint8_t)strlen(m_buffer); }

    void clear() { m_buffer[0] = '\0'; m_cursor = 0; markDirty(); }

    // ── Configuration ────────────────────────────────────────────

    void setMaxLength(uint8_t max) { m_maxLen = (max < MAX_LEN) ? max : MAX_LEN - 1; }
    void setPlaceholder(const char* ph) {
        strncpy(m_placeholder, ph, MAX_LEN - 1);
        m_placeholder[MAX_LEN - 1] = '\0';
    }
    void setOnSubmit(SubmitCallback cb) { m_onSubmit = cb; }
    void setUppercase(bool uc) { m_uppercase = uc; }

    // ── Lifecycle ────────────────────────────────────────────────

    void onDraw(Canvas& canvas, const Theme& theme) override {
        canvas.fill(theme.bgPrimary);
        const int w = m_bounds.w, h = m_bounds.h;
        if (w < 16 || h < 9) return;

        const uint16_t ink = m_focused ? theme.bgPrimary : theme.fgPrimary;
        const uint16_t paper = m_focused ? theme.fgPrimary : theme.bgSecondary;
        ModalArt::bar(canvas, 0, 0, w, h, paper, m_focused ? theme.accent : theme.border);

        // Use a fixed scale as the field fills. Short fields such as a 12-byte
        // player name can show every character at twice the normal size.
        const int scale = h >= 20 && w >= 12 * m_maxLen + 14 ? 2 : 1;
        const int advance = (FONT_CHAR_W + FONT_SPACING) * scale;
        const int x = 7, y = (h - FONT_CHAR_H * scale) / 2;
        const bool placeholder = !m_buffer[0] && !m_focused && m_placeholder[0];
        const bool counter = m_focused && h >= 14 &&
                             w >= advance * m_maxLen + 48;
        const int capacity = (w - 12 - (counter ? 36 : 0)) / advance;
        const int start = m_cursor > capacity ? m_cursor - capacity : 0;
        const char* text = placeholder ? m_placeholder : m_buffer + start;
        char visible[MAX_LEN];
        const int limit = capacity >= MAX_LEN ? MAX_LEN - 1 : capacity;
        strncpy(visible, text, limit);
        visible[limit] = '\0';
        canvas.drawText(x, y, visible, placeholder ? theme.fgSecondary : ink, scale);

        if (counter) {
            char count[8];
            snprintf(count, sizeof(count), "%u/%u", unsigned(length()), unsigned(m_maxLen));
            canvas.drawText(w - 6 - canvas.textWidth(count), (h - FONT_CHAR_H) / 2,
                            count, theme.bgTertiary);
        }
        if (m_focused && m_cursorVisible) {
            const int cursorX = x + (m_cursor - start) * advance;
            const bool tail = m_cursor == length();
            canvas.fillRect(tail ? cursorX : cursorX - 1, y - 1, tail ? scale : 1,
                            FONT_CHAR_H * scale + 2, theme.bgTertiary);
        }
    }

    bool onInput(const InputEvent& event) override {
        if (!event.isDown() && !event.isRepeat()) return false;

        uint8_t len = length();

        // Printable character
        if (event.isPrintable() && len < m_maxLen) {
            char c = event.character;
            if (m_uppercase && c >= 'a' && c <= 'z') c -= 32;

            // Insert at cursor
            memmove(&m_buffer[m_cursor + 1], &m_buffer[m_cursor],
                    len - m_cursor + 1);
            m_buffer[m_cursor] = c;
            m_cursor++;
            showCursor();
            return true;
        }

        switch (event.key) {
        case Key::BACKSPACE:
            if (m_cursor > 0) {
                memmove(&m_buffer[m_cursor - 1], &m_buffer[m_cursor],
                        len - m_cursor + 1);
                m_cursor--;
                showCursor();
            }
            return true;

        case Key::DEL:
            if (m_cursor < len) {
                memmove(&m_buffer[m_cursor], &m_buffer[m_cursor + 1],
                        len - m_cursor);
                showCursor();
            }
            return true;

        case Key::LEFT:
            if (m_cursor > 0) { m_cursor--; showCursor(); }
            return true;

        case Key::RIGHT:
            if (m_cursor < len) { m_cursor++; showCursor(); }
            return true;

        case Key::HOME:
            m_cursor = 0; showCursor();
            return true;

        case Key::ENTER:
            if (m_onSubmit) m_onSubmit(m_buffer);
            return true;

        default:
            return false;
        }
    }

    void onTick(uint32_t dt_ms) override {
        if (!m_focused) return;
        m_blinkTimer += dt_ms;
        if (m_blinkTimer >= 500) {
            m_blinkTimer = 0;
            m_cursorVisible = !m_cursorVisible;
            markDirty();
        }
    }

    void onFocus(bool gained) override {
        if (gained) showCursor();
        else markDirty();
    }

private:
    void showCursor() {
        m_cursorVisible = true;
        m_blinkTimer = 0;
        markDirty();
    }

    static constexpr uint8_t MAX_LEN = 48;

    char     m_buffer[MAX_LEN] = {};
    char     m_placeholder[MAX_LEN] = {};
    uint8_t  m_cursor = 0;
    uint8_t  m_maxLen = MAX_LEN - 1;
    bool     m_uppercase = false;

    // Cursor blink
    bool     m_cursorVisible = true;
    uint32_t m_blinkTimer = 0;

    SubmitCallback m_onSubmit = nullptr;
};

} // namespace CardGFX

#endif // CARDGFX_WIDGET_TEXT_INPUT_H
