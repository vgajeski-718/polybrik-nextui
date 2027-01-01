#include "io/raw/RawDisplayOut.h"
#include "eve/Canvas.h"

#include <algorithm>
#include <cstring>

RawDisplayOut::RawDisplayOut(bool unscaled_) : unscaled(unscaled_)
{
    for (int i = 0; i < 256; i++) lut[i] = (uint8_t)i;
}

uint32_t RawDisplayOut::pack(uint32_t argb, const uint8_t l[256], int ro, int go, int bo, int to)
{
    uint32_t v = (uint32_t)l[(argb >> 16) & 0xFF] << ro | (uint32_t)l[(argb >> 8) & 0xFF] << go |
                 (uint32_t)l[argb & 0xFF] << bo;
    return to >= 0 ? v | 0xFFu << to : v;   // opaque: the display layer may blend by pixel alpha
}

void RawDisplayOut::present(const Canvas& canvas)
{
    uint32_t* dst = backPage();
    if (blank)
    {
        memset(dst, 0, (size_t)yres * stridePx * 4);
        flip();
        return;
    }
    const int cw = canvas.width(), ch = canvas.height();
    const FbLayout l = fbLayout(xres, yres, cw, ch, strip.empty() ? 0 : stripW, stripH, unscaled);
    if (l.canvasX != layout.canvasX || l.canvasY != layout.canvasY || l.canvasW != layout.canvasW ||
        l.canvasH != layout.canvasH || (int)xlut.size() != xres)
    {
        layout = l;
        xlut.assign(xres, -1);   // -1 marks a black column
        for (int x = 0; x < l.canvasW; x++) xlut[l.canvasX + x] = x * cw / l.canvasW;
        bars = l.canvasW < xres;
        stripDirty = true;
    }
    layout = l;
    const int canvasY = l.canvasY, canvasH = l.canvasH;
    if (frame.size() != (size_t)xres * yres)
    {
        frame.assign((size_t)xres * yres, 0);
        stripDirty = true;
    }
    // Canvas pixels are 0xFFRRGGBB: at full brightness in the canvas's own layout pack() is the identity.
    const bool direct = identity && roff == 16 && goff == 8 && boff == 0 && toff == 24;
    const uint32_t* src = canvas.pixels();
    int lastSy = -1;
    for (int y = 0; y < canvasH; y++)
    {
        uint32_t* row = &frame[(size_t)(canvasY + y) * xres];
        const int sy = y * ch / canvasH;
        if (sy == lastSy)
        {
            memcpy(row, row - xres, (size_t)xres * 4);   // nearest neighbour: repeat the row (cached RAM)
            continue;
        }
        lastSy = sy;
        const uint32_t* s = src + (size_t)sy * cw;
        if (bars)
            for (int x = 0; x < xres; x++) row[x] = xlut[x] < 0 ? 0 : direct ? s[xlut[x]] : pack(s[xlut[x]], lut, roff, goff, boff, toff);
        else if (direct)
            for (int x = 0; x < xres; x++) row[x] = s[xlut[x]];
        else
            for (int x = 0; x < xres; x++) row[x] = pack(s[xlut[x]], lut, roff, goff, boff, toff);
    }
    // Outside the canvas: black, with the strip at the bottom when it fits. Only rebuilt when it changed.
    if (stripDirty)
    {
        stripDirty = false;
        const int stripY = l.stripY;
        for (int y = 0; y < yres; y++)
        {
            if (y >= canvasY && y < canvasY + canvasH) continue;   // canvas rows are written every frame
            uint32_t* row = &frame[(size_t)y * xres];
            if (l.drawStrip && y >= stripY)
            {
                const uint32_t* s = strip.data() + (size_t)(y - stripY) * stripW;
                memset(row, 0, (size_t)xres * 4);
                for (int x = 0; x < stripW; x++) row[l.stripX + x] = pack(s[x], lut, roff, goff, boff, toff);
            }
            else
                memset(row, 0, (size_t)xres * 4);
        }
    }
    // One sequential write into the page, never a read of framebuffer memory.
    if (stridePx == xres)
        memcpy(dst, frame.data(), frame.size() * 4);
    else
        for (int y = 0; y < yres; y++) memcpy(dst + (size_t)y * stridePx, &frame[(size_t)y * xres], (size_t)xres * 4);
    flip();
}

void RawDisplayOut::setUnscaled(bool u)
{
    unscaled = u;
    xlut.clear();        // rebuilt for the new mode on the next present
    stripDirty = true;   // the rows around the canvas change
}

void RawDisplayOut::presentStrip(const uint32_t* pixels, int w, int h)
{
    if (w != stripW || h != stripH || !std::equal(pixels, pixels + (size_t)w * h, strip.begin()))
    {
        strip.assign(pixels, pixels + (size_t)w * h);
        stripW = w;
        stripH = h;
        stripDirty = true;
    }
}

void RawDisplayOut::setBrightness(int v)
{
    if (v < 0) v = 0;
    if (v > 128) v = 128;   // same scale as SdlDisplayOut: the firmware's backlight value
    for (int i = 0; i < 256; i++) lut[i] = (uint8_t)(i * v / 128);
    identity = v == 128;
    stripDirty = true;   // the strip goes through the LUT too
}

void RawDisplayOut::setBlank(bool b)
{
    blank = b;
    if (blank)
    {
        memset(backPage(), 0, (size_t)yres * stridePx * 4);
        flip();
    }
}
