#ifndef CARDGFX_WIDGET_MODAL_ART_H
#define CARDGFX_WIDGET_MODAL_ART_H

#include "../cardgfx_canvas.h"
#include "../cardgfx_theme.h"
#include <initializer_list>

namespace CardGFX {
namespace ModalArt {

enum class Style : uint8_t {
    Normal, Puzzle, Profile, Clock, Computer, Network, History,
    Warning, Result, PairCode, Controls, Home
};

// Original 10px sprites. The palette comes from the active theme, so a
// single copy in flash covers both the small headings and large result art.
inline void icon(Canvas& canvas, const Theme& theme, Style style,
                 int x, int y, int scale) {
    static constexpr char sprites[][101] = {
        { // Crown
            "....CC...."
            "....GG...."
            "C..CGGG..C"
            "GG.GGGG.GG"
            "GCGGGGGGGO"
            ".GCGGRGGG."
            ".GGGGGGGO."
            ".OOOOOOOO."
            ".CCGGGGGG."
            ".OOOOOOOO."
        },
        { // Puzzle
            "....MM...."
            "....CM...."
            ".CCMMMMM.."
            ".CMMMMMM.."
            "...MMMMMMM"
            "...MMMMMMM"
            ".MMMMMMM.."
            ".MM..MMM.."
            ".MM..MMM.."
            ".........."
        },
        { // Player
            "...CCCC..."
            "..CCCCCC.."
            "..CCCCCC.."
            "..CCCCCW.."
            "...CCWW..."
            "..GGGGGG.."
            "...CCCC..."
            "..CCCCCW.."
            ".CCCCCCCW."
            ".WWWWWWWW."
        },
        { // Clock
            "...GGGG..."
            ".GGCCCCGG."
            ".GCCPCCCG."
            "GCCCPCCCCG"
            "GCCCPPPCCG"
            "GCCCCCCCCG"
            "GCCCCCCCCG"
            ".GCWWWWCG."
            ".OGGGGGGO."
            "...OOOO..."
        },
        { // Computer
            "....RR...."
            "....CC...."
            "..CCCCCC.."
            ".CWWWWWWC."
            "GC.P..P.CO"
            "GC.M..M.CO"
            ".C......C."
            ".WWWWWWWW."
            "...WWWW..."
            "..MMMMMM.."
        },
        { // Wireless
            "..MMMMMM.."
            "MM......MM"
            "M........M"
            "...CCCC..."
            ".CC....CC."
            ".C......C."
            "....GG...."
            "...GGGG..."
            "....GG...."
            ".........."
        },
        { // History
            "..CCCCCCC."
            ".CGC....C."
            ".CGCGGG.C."
            ".CGC....C."
            ".CGCMMM.C."
            ".CGC....C."
            ".CGCMMM.C."
            ".CGC....C."
            ".CGCCCCCC."
            "..GGGGGGG."
        },
        { // Caution
            "....RR...."
            "....RR...."
            "...RPPR..."
            "...RPPR..."
            "..RRPPRR.."
            "..RRPPRR.."
            ".RRRRRRRR."
            ".RRRPPRRR."
            "RRRRRRRRRR"
            "OOOOOOOOOO"
        },
        { // Cup
            "..CCGGGG.."
            "GGGCGGGOGG"
            "G.GCGGGO.G"
            "GGGCGGGOGG"
            "..GGGGGO.."
            "...GGGO..."
            "....GO...."
            "...GGGG..."
            "..CCCCCC.."
            "..OOOOOO.."
        },
        { // Confirmation
            "....MM...."
            "..MMMMMM.."
            ".MM....MM."
            ".M....C.M."
            ".M.C.CC.M."
            ".M.CCC..M."
            ".MM.C..MM."
            "..MM..MM.."
            "...MMMM..."
            "....MM...."
        },
        { // Keyboard
            ".........."
            ".CCCCCCCC."
            "C........C"
            "C.M.M.M..C"
            "C........C"
            "C..M.M.M.C"
            "C........C"
            "C..GGGG..C"
            ".WWWWWWWW."
            ".........."
        }
    };
    static_assert(sizeof(sprites) / sizeof(sprites[0]) ==
                  static_cast<unsigned>(Style::Controls) + 1, "Missing modal icon");
    const char* pixel = sprites[style == Style::Home ? 0 : static_cast<unsigned>(style)];
    for (int row = 0; row < 10; ++row) {
        for (int col = 0; col < 10; ++col, ++pixel) {
            uint16_t color;
            switch (*pixel) {
            case 'C': color = theme.fgPrimary; break;
            case 'W': color = theme.fgSecondary; break;
            case 'G': color = theme.accent; break;
            case 'O': color = theme.accentActive; break;
            case 'M': color = theme.success; break;
            case 'R': color = theme.error; break;
            case 'P': color = theme.bgPrimary; break;
            default: continue;
            }
            canvas.fillRect(x + col * scale, y + row * scale, scale, scale, color);
        }
    }
}

inline void sparkle(Canvas& canvas, int x, int y, uint16_t color) {
    canvas.drawHLine(x - 3, y, 7, color);
    canvas.drawVLine(x, y - 3, 7, color);
    canvas.fillRect(x - 1, y - 1, 3, 3, color);
}

// The buttons and input well share clipped corners and a one-pixel lip.
inline void bar(Canvas& canvas, int x, int y, int w, int h,
                uint16_t color, uint16_t edge) {
    canvas.drawVLine(x, y + 2, h - 4, color);
    canvas.drawVLine(x + w - 1, y + 2, h - 4, color);
    canvas.fillRect(x + 1, y + 1, w - 2, h - 2, color);
    canvas.drawHLine(x + 2, y, w - 4, color);
    canvas.drawHLine(x + 2, y + h - 1, w - 4, edge);
}

// Two miniature Cardputers. Only the signal between them changes.
inline void wireless(Canvas& canvas, const Theme& theme, int y, int phase) {
    const int cx = canvas.width() / 2;
    for (int x : {cx - 62, cx + 24}) {
        bar(canvas, x, y, 38, 24, theme.fgPrimary, theme.fgSecondary);
        canvas.fillRect(x + 2, y + 2, 19, 11, theme.bgPrimary);
        canvas.fillRect(x + 3, y + 3, 17, 9, theme.success);
        canvas.fillRect(x + 5, y + 4, 5, 2, theme.fgPrimary);
        canvas.fillRect(x + 23, y + 2, 13, 11, theme.accent);
        for (int i = 0; i < 3; ++i)
            canvas.drawVLine(x + 27 + i * 2, y + 5, 5, theme.bgPrimary);
        for (int row = 0; row < 3; ++row)
            for (int col = 0; col < 11; ++col)
                canvas.fillRect(x + 3 + col * 3, y + 14 + row * 3, 2, 2,
                                col == 10 ? theme.error : theme.bgPrimary);
    }
    for (int i = 0; i < 3; ++i) {
        const int x = cx - 11 + i * 11;
        if (i == phase) sparkle(canvas, x, y + 11, theme.accent);
        else canvas.fillRect(x - 1, y + 10, 3, 3, theme.fgSecondary);
    }
}

} // namespace ModalArt
} // namespace CardGFX

#endif // CARDGFX_WIDGET_MODAL_ART_H
