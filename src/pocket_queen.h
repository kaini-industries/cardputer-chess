#pragma once

#include <cardgfx.h>

// The Queen appears in the lobby, the wireless waiting room and the empty scorebook.
// One palette index per pixel, stored in flash. No extra sprite buffer in RAM.
namespace PocketQueen {
constexpr int Width = 36;
constexpr int Height = 36;
constexpr bool blinking(uint32_t elapsed) { return elapsed >= 3360 && elapsed < 3500; }

inline void draw(CardGFX::Canvas& canvas, int centerX, int y, int scale = 1, bool blink = false) {
    static constexpr char sprite[Height][Width + 1] = {
        ".................##.................",
        ".........##.....#yy#.....##.........",
        ".........#w#...#wwyy#...#y#.........",
        ".##.....#wy#..#wyyyyg#..#yy#.....##.",
        "#w##....#yy#..#yygggg#..#yg#....##y#",
        ".#wy##..#yy###yyg##ggg###yg#..##yg#.",
        "..#wy####gyyyygg####ggyyyyg####yg#..",
        "...#wyy##ggyyyyg#of#gyyyygg##yyg#...",
        "....#yyyyyywwyy#wofr#yywwyyyyyg#....",
        "....#ggyywwyyyy#ffrR#yyyyyyyygg#....",
        ".....#Gggggggyyy#rR#yyyggggggG#.....",
        "......#wwww##ggyy##yygg##bwwb#......",
        "......#www#ss##ggyygg##ss#wwb#......",
        ".....#www#ssaaaa####aaaass#wwb#.....",
        "....#www#s###aaaaaaaaaa###s#wwb#....",
        "....#wwb#s#####aaaaaa#####s#bwb#....",
        "#..#wwwb#s#EEI###aa###IEE#s#bwwb#..#",
        "#o##wwbb#as#eIIE#ss#EIIe#as#bbwb##o#",
        "#fr##wwb#aaa####aaaa####sas#bwb##rf#",
        "#rfr#wwb#laaaaaaaaaaaaaarsb#bwb#rfr#",
        ".#rr#ww#gsaaaaaaalaaaaaras#g#wb#rr#.",
        ".#rr#wb#y#saaaaa####aaaaas#y#wb#rr#.",
        "..#rR#wb#g##saaaaRRaaaas##g#bw#Rr#..",
        "..#rR#wb#b###saaaaaaass###b#wb#Rr#..",
        "...#rR#wb#bdd##ssaass##ddb#wb#Rr#...",
        "...###y#bgddg##########gddgb#y###...",
        "..#wyyyyyyg#ddgy#of#ygdd#gyyyyyyg#..",
        ".#wyygggggGg#dgy#rR#ygd#gGgggggyyg#.",
        "..#ggGddbbbdd##yg##gy##ddbbbddGgg#..",
        "...#####ddddddd######ddddddd#####...",
        "........##dddddddddddddddd##........",
        ".......##gggyyyyyyyyyyyyggg##.......",
        ".....##wwwwyyyyyyyyyyyyyyyygg##.....",
        ".....#gggggggggggggggggggggggg#.....",
        ".....#dbbbdddddddddddddddddddd#.....",
        ".....##########################.....",
    };
    using CardGFX::HAL::rgb565;
    const int x = centerX - Width * scale / 2;
    for (int row = 0; row < Height; ++row) {
        for (int col = 0; col < Width; ++col) {
            char dot = sprite[row][col];
            // Only the eyes use these three highlights.
            if (blink && (dot == 'E' || dot == 'I' || dot == 'e')) dot = 's';
            uint16_t color;
            switch (dot) {
            case '#': color = rgb565(19, 20, 44); break;
            case 'w': color = rgb565(255, 253, 232); break;
            case 'b': color = rgb565(153, 205, 216); break;
            case 'd': color = rgb565(58, 75, 112); break;
            case 'y': color = rgb565(255, 215, 61); break;
            case 'g': color = rgb565(242, 141, 39); break;
            case 'G': color = rgb565(174, 72, 40); break;
            case 'o': color = rgb565(255, 154, 109); break;
            case 'f': color = rgb565(255, 59, 73); break;
            case 'r': color = rgb565(220, 32, 60); break;
            case 'R': color = rgb565(129, 25, 61); break;
            case 'a': color = rgb565(220, 129, 85); break;
            case 's': color = rgb565(149, 66, 58); break;
            case 'l': color = rgb565(255, 194, 113); break;
            case 'E': color = rgb565(255, 255, 231); break;
            case 'I': color = rgb565(83, 253, 219); break;
            case 'e': color = rgb565(24, 189, 189); break;
            default: continue;
            }
            canvas.fillRect(x + col * scale, y + row * scale, scale, scale, color);
        }
    }
}
} // namespace PocketQueen
