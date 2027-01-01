#pragma once
// Fonte pixelada 5x7 compartilhada (build 65): a mesma das telas
// Gamevil (BACKUP DO SAVE, AUTO-POCAO) e do aviso/indicador no
// framebuffer RGB565 do jogo. Maiusculas, numeros e pontuacao;
// cada glifo sao 7 linhas de 5 colunas, '#' e pixel aceso.
#include <array>
#include <cstdint>
#include <cstring>

namespace destinia_pixel {

struct Glyph { char c; std::array<const char *, 7> rows; };

inline const std::array<Glyph, 57> &font() {
    static const std::array<Glyph, 57> glyphs = {{
        {'A', {".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"}},
        {'B', {"####.", "#...#", "#...#", "####.", "#...#", "#...#", "####."}},
        {'C', {".####", "#....", "#....", "#....", "#....", "#....", ".####"}},
        {'D', {"###..", "#..#.", "#...#", "#...#", "#...#", "#..#.", "###.."}},
        {'E', {"#####", "#....", "#....", "####.", "#....", "#....", "#####"}},
        {'F', {"#####", "#....", "#....", "####.", "#....", "#....", "#...."}},
        {'G', {".####", "#....", "#....", "#.###", "#...#", "#...#", ".###."}},
        {'H', {"#...#", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"}},
        {'I', {".###.", "..#..", "..#..", "..#..", "..#..", "..#..", ".###."}},
        {'J', {"..###", "...#.", "...#.", "...#.", "...#.", "#..#.", ".##.."}},
        {'K', {"#...#", "#..#.", "#.#..", "##...", "#.#..", "#..#.", "#...#"}},
        {'L', {"#....", "#....", "#....", "#....", "#....", "#....", "#####"}},
        {'M', {"#...#", "##.##", "#.#.#", "#.#.#", "#...#", "#...#", "#...#"}},
        {'N', {"#...#", "##..#", "#.#.#", "#..##", "#...#", "#...#", "#...#"}},
        {'O', {".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."}},
        {'P', {"####.", "#...#", "#...#", "####.", "#....", "#....", "#...."}},
        {'Q', {".###.", "#...#", "#...#", "#...#", "#.#.#", "#..#.", ".##.#"}},
        {'R', {"####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#"}},
        {'S', {".####", "#....", "#....", ".###.", "....#", "....#", "####."}},
        {'T', {"#####", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.."}},
        {'U', {"#...#", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."}},
        {'V', {"#...#", "#...#", "#...#", "#...#", "#...#", ".#.#.", "..#.."}},
        {'W', {"#...#", "#...#", "#...#", "#.#.#", "#.#.#", "##.##", "#...#"}},
        {'X', {"#...#", ".#.#.", "..#..", "..#..", "..#..", ".#.#.", "#...#"}},
        {'Y', {"#...#", "#...#", ".#.#.", "..#..", "..#..", "..#..", "..#.."}},
        {'Z', {"#####", "....#", "...#.", "..#..", ".#...", "#....", "#####"}},
        {'0', {".###.", "#..##", "#.#.#", "##..#", "#...#", "#...#", ".###."}},
        {'1', {"..#..", ".##..", "#.#..", "..#..", "..#..", "..#..", ".###."}},
        {'2', {".###.", "#...#", "....#", "...#.", "..#..", ".#...", "#####"}},
        {'3', {"#####", "...#.", "..#..", "...#.", "....#", "#...#", ".###."}},
        {'4', {"...#.", "..##.", ".#.#.", "#..#.", "#####", "...#.", "...#."}},
        {'5', {"#####", "#....", "####.", "....#", "....#", "#...#", ".###."}},
        {'6', {".###.", "#....", "#....", "####.", "#...#", "#...#", ".###."}},
        {'7', {"#####", "....#", "...#.", "..#..", "..#..", "..#..", "..#.."}},
        {'8', {".###.", "#...#", "#...#", ".###.", "#...#", "#...#", ".###."}},
        {'9', {".###.", "#...#", "#...#", ".####", "....#", "....#", ".###."}},
        {' ', {".....", ".....", ".....", ".....", ".....", ".....", "....."}},
        {'.', {".....", ".....", ".....", ".....", ".....", ".##..", ".##.."}},
        {',', {".....", ".....", ".....", ".....", ".##..", ".##..", ".#..."}},
        {':', {".....", ".##..", ".##..", ".....", ".##..", ".##..", "....."}},
        {';', {".....", ".##..", ".##..", ".....", ".##..", ".##..", ".#..."}},
        {'!', {"..#..", "..#..", "..#..", "..#..", "..#..", ".....", "..#.."}},
        {'?', {".###.", "#...#", "....#", "...#.", "..#..", ".....", "..#.."}},
        {'-', {".....", ".....", ".....", "#####", ".....", ".....", "....."}},
        {'/', {"....#", "....#", "...#.", "..#..", ".#...", "#....", "#...."}},
        {'(', {"...#.", "..#..", ".#...", ".#...", ".#...", "..#..", "...#."}},
        {')', {".#...", "..#..", "...#.", "...#.", "...#.", "..#..", ".#..."}},
        {'+', {".....", "..#..", "..#..", "#####", "..#..", "..#..", "....."}},
        {'%', {"##..#", "##.#.", "....#", "...#.", "..#..", ".#.##", "#..##"}},
        {'\'', {"..#..", "..#..", ".#...", ".....", ".....", ".....", "....."}},
        {'"', {".#.#.", ".#.#.", ".#.#.", ".....", ".....", ".....", "....."}},
        {'<', {"...#.", "..#..", ".#...", "#....", ".#...", "..#..", "...#."}},
        {'>', {".#...", "..#..", "...#.", "....#", "...#.", "..#..", ".#..."}},
        {'=', {".....", ".....", "#####", ".....", "#####", ".....", "....."}},
        {'*', {".....", "#.#.#", ".###.", "#####", ".###.", "#.#.#", "....."}},
        {'#', {".#.#.", ".#.#.", "#####", ".#.#.", "#####", ".#.#.", ".#.#."}},
        {'_', {".....", ".....", ".....", ".....", ".....", ".....", "#####"}},
    }};
    return glyphs;
}

inline const Glyph *glyphFor(char c) {
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    for (const Glyph &g : font())
        if (g.c == c) return &g;
    for (const Glyph &g : font())
        if (g.c == ' ') return &g;
    return nullptr;
}

// Largura em pixels de jogo (escala 1): 5 de glifo + 1 de respiro.
inline int textWidth(const char *text) {
    const int n = static_cast<int>(std::strlen(text));
    return n > 0 ? n * 6 - 1 : 0;
}

// Pinta texto pixelado num framebuffer RGB565 (little-endian, 2 bytes
// por pixel), com sombra escura de 1 pixel como o texto do jogo.
inline void paintText565(uint8_t *pixels, int width, int height, int x,
                         int y, const char *text, uint16_t color) {
    if (!pixels || !text) return;
    for (int pass = 0; pass < 2; ++pass) {
        const uint16_t fill = pass == 0 ? static_cast<uint16_t>(0x0000)
                                        : color;
        const int off = pass == 0 ? 1 : 0;
        for (int i = 0; text[i]; ++i) {
            const Glyph *g = glyphFor(text[i]);
            if (!g) continue;
            for (int row = 0; row < 7; ++row) {
                for (int col = 0; col < 5; ++col) {
                    if (g->rows[static_cast<size_t>(row)][col] != '#')
                        continue;
                    const int px = x + i * 6 + col + off;
                    const int py = y + row + off;
                    if (px < 0 || py < 0 || px >= width || py >= height)
                        continue;
                    uint8_t *at = pixels + (py * width + px) * 2;
                    at[0] = static_cast<uint8_t>(fill & 0xff);
                    at[1] = static_cast<uint8_t>(fill >> 8);
                }
            }
        }
    }
}

inline void fillRect565(uint8_t *pixels, int width, int height, int x,
                        int y, int w, int h, uint16_t color) {
    if (!pixels) return;
    for (int py = y; py < y + h; ++py) {
        if (py < 0 || py >= height) continue;
        for (int px = x; px < x + w; ++px) {
            if (px < 0 || px >= width) continue;
            uint8_t *at = pixels + (py * width + px) * 2;
            at[0] = static_cast<uint8_t>(color & 0xff);
            at[1] = static_cast<uint8_t>(color >> 8);
        }
    }
}

// Caixa escura com moldura dourada de 1 pixel e cantos marcados, a
// mesma linguagem das janelas de menu do jogo (escala do framebuffer).
inline void paintBox565(uint8_t *pixels, int width, int height, int x,
                        int y, int w, int h, uint16_t border) {
    // Fundo marrom bem escuro (paleta das telas Gamevil).
    fillRect565(pixels, width, height, x, y, w, h, 0x1881);
    fillRect565(pixels, width, height, x, y, w, 1, border);
    fillRect565(pixels, width, height, x, y + h - 1, w, 1, border);
    fillRect565(pixels, width, height, x, y, 1, h, border);
    fillRect565(pixels, width, height, x + w - 1, y, 1, h, border);
    // Cantos: quadradinhos de 2x2 na cor da moldura.
    fillRect565(pixels, width, height, x, y, 2, 2, border);
    fillRect565(pixels, width, height, x + w - 2, y, 2, 2, border);
    fillRect565(pixels, width, height, x, y + h - 2, 2, 2, border);
    fillRect565(pixels, width, height, x + w - 2, y + h - 2, 2, 2,
                border);
}

}  // namespace destinia_pixel
