// Screen geometry for the raw presenters, kept free of system calls so tests/fblayout_test.cpp covers it.
#pragma once

#include <algorithm>

struct FbLayout
{
    int canvasX = 0, canvasY = 0, canvasW = 0, canvasH = 0;   // where the 800x480 canvas goes
    int stripX = 0, stripY = 0;
    bool drawStrip = false;
};

// stripW 0: no legend. Stretched, the canvas keeps its 5:3 shape and takes the screen width when the strip
// still fits below it (Brick, 1024x768: 1024x614 + 154); on a wider screen it is as tall as the strip leaves
// room for, centred (Smart Pro S, 1280x720: 943x566 + 154).
inline FbLayout fbLayout(int xres, int yres, int cw, int ch, int stripW, int stripH, bool unscaled)
{
    FbLayout l;
    const bool strip = stripW > 0 && stripW <= xres && stripH < yres;
    const int room = strip ? yres - stripH : yres;
    if (unscaled)
    {
        l.canvasW = std::min(cw, xres);
        l.canvasH = std::min(ch, yres);
        l.canvasY = std::max(0, room - l.canvasH);   // directly above the strip
    }
    else
    {
        l.canvasW = xres;
        l.canvasH = xres * ch / cw;
        if (l.canvasH > room)
        {
            l.canvasH = room;
            l.canvasW = room * cw / ch;
        }
    }
    l.canvasX = (xres - l.canvasW) / 2;
    l.stripX = (xres - stripW) / 2;
    l.stripY = yres - stripH;
    l.drawStrip = strip && l.stripY >= l.canvasY + l.canvasH;
    return l;
}
