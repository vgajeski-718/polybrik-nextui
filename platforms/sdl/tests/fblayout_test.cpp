// Framebuffer geometry (io/raw/FbLayout.h) for the Brick and the Smart Pro S.
#undef NDEBUG
#include "io/raw/FbLayout.h"

#include <cassert>
#include <cstdio>

int main()
{
    // Brick, 1024x768: as before the Smart Pro S was added
    FbLayout b = fbLayout(1024, 768, 800, 480, 1024, 154, false);
    assert(b.canvasX == 0 && b.canvasY == 0 && b.canvasW == 1024 && b.canvasH == 614);
    assert(b.drawStrip && b.stripX == 0 && b.stripY == 614);
    b = fbLayout(1024, 768, 800, 480, 1024, 154, true);
    assert(b.canvasX == 112 && b.canvasY == 134 && b.canvasW == 800 && b.canvasH == 480 && b.drawStrip);
    b = fbLayout(1024, 768, 800, 480, 0, 0, false);
    assert(b.canvasW == 1024 && b.canvasH == 614 && !b.drawStrip);
    b = fbLayout(1024, 768, 800, 480, 0, 0, true);
    assert(b.canvasY == 288 && !b.drawStrip);

    // Smart Pro S, 1280x720
    FbLayout s = fbLayout(1280, 720, 800, 480, 1024, 154, false);
    assert(s.canvasW == 943 && s.canvasH == 566 && s.canvasX == 168 && s.canvasY == 0);
    assert(s.drawStrip && s.stripX == 128 && s.stripY == 566);
    s = fbLayout(1280, 720, 800, 480, 1024, 154, true);
    assert(s.canvasX == 240 && s.canvasY == 86 && s.canvasW == 800 && s.canvasH == 480 && s.drawStrip);
    s = fbLayout(1280, 720, 800, 480, 0, 0, false);   // --no-legend: full height
    assert(s.canvasW == 1200 && s.canvasH == 720 && s.canvasX == 40 && !s.drawStrip);

    // everything stays on the screen
    for (int w : { 640, 720, 1024, 1280, 1920 })
        for (int h : { 480, 720, 768, 1080, 1280 })
            for (int strip : { 0, 1 })
                for (int un : { 0, 1 })
                {
                    FbLayout l = fbLayout(w, h, 800, 480, strip ? 1024 : 0, strip ? 154 : 0, un);
                    assert(l.canvasX >= 0 && l.canvasY >= 0 && l.canvasW > 0 && l.canvasH > 0);
                    assert(l.canvasX + l.canvasW <= w && l.canvasY + l.canvasH <= h);
                    if (l.drawStrip) assert(l.stripX >= 0 && l.stripX + 1024 <= w && l.stripY + 154 <= h);
                }

    puts("fblayout_test ok");
    return 0;
}
