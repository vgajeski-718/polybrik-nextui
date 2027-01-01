// What the T32 build's presenters share: the same job as SdlDisplayOut at scale 0 (canvas scaled to fit above
// the legend strip, which sits at the bottom), composed by the CPU in cached RAM and copied to the back page in
// one pass. FbdevDisplayOut (Brick) and DrmDisplayOut (Smart Pro S) own the pages and show them.
#pragma once
#include "io/IDisplayOut.h"
#include "io/raw/FbLayout.h"

#include <cstdint>
#include <vector>

class RawDisplayOut : public IDisplayOut
{
public:
    void present(const Canvas& canvas) override;
    void setBrightness(int v) override;
    void setBlank(bool blank) override;
    void presentStrip(const uint32_t* pixels, int w, int h) override;
    void setUnscaled(bool unscaled) override;

    // One canvas pixel (0xAARRGGBB) through the brightness LUT into the framebuffer layout.
    static uint32_t pack(uint32_t argb, const uint8_t lut[256], int roff, int goff, int boff, int toff);

protected:
    explicit RawDisplayOut(bool unscaled);
    virtual uint32_t* backPage() = 0;   // the page to draw into, safe to write (not on screen)
    virtual void flip() = 0;            // show it

    int xres = 0, yres = 0, stridePx = 0;
    int roff = 16, goff = 8, boff = 0, toff = 24;   // toff -1: no alpha channel

private:
    FbLayout layout;        // where the canvas and the strip go (FbLayout.h)
    bool bars = false;      // the canvas is narrower than the screen: black columns left and right
    bool unscaled = false;
    std::vector<int> xlut;  // destination x -> canvas x
    std::vector<uint32_t> strip;
    std::vector<uint32_t> frame;   // the next screen, built in cached RAM and copied to the page in one pass
    bool stripDirty = true;
    int stripW = 0, stripH = 0;
    uint8_t lut[256];       // brightness, per channel
    bool identity = true;
    bool blank = false;
};
