// FT81x font metric blocks: the 148-byte header the firmware uploads
// with writeFontRAMG and registers with CMD_SETFONT2.
#pragma once

#include <cstdint>

struct FontDesc {
    uint8_t widths[128] = {};   // @0: advance per character code
    uint8_t format = 0;         // @128
    uint16_t stride = 0;        // @132
    uint16_t width = 0;         // @136
    uint16_t height = 0;        // @140
    uint32_t pointer = 0;       // @144: address of the first glyph (cell 0 of the uploaded set)
    bool valid = false;
};

// Parses the 148-byte block at `block` (little-endian 32-bit fields).
FontDesc parseMetricBlock(const uint8_t* block);

// The chip's ROM fonts 16..31 have no glyph data in the emulator.
// shortcut: they reuse the uploaded font nearest in height; replace with build-time glyph sets if the no-SD or
// battery screens look wrong. Returns that font's handle, or -1 when no font has been uploaded yet.
int romFontSubstitute(const FontDesc fonts[32], int romFont);
