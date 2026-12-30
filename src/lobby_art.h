#pragma once
#include <cardgfx.h>

// Retain the modal's input handling, including key repeat and focus order,
// while giving the top-level mode picker its own illustrated layout.
class LobbyMenu : public CardGFX::Modal {
public:
    enum class Mode : uint8_t { Resume, Local, Computer, Host, Join, Profiles, Puzzles };
    void addMode(Mode mode, ButtonCallback callback);
    void onDraw(CardGFX::Canvas& canvas, const CardGFX::Theme& theme) override;
    void onTick(uint32_t ms) override;
private:
    Mode m_modes[MAX_BUTTONS]{};
    uint32_t m_elapsed = 0;
};

// Visible behind the profile editor and while negotiating a wireless game.
class LobbyBackdrop : public CardGFX::Widget {
public:
    void setEditing(bool editing) { m_editing = editing; markDirty(); }
    void onDraw(CardGFX::Canvas& canvas, const CardGFX::Theme& theme) override;
    void onTick(uint32_t ms) override;
private:
    bool m_editing = false;
    uint32_t m_elapsed = 0;
};
