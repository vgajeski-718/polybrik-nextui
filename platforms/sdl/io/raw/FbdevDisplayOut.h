// Linux framebuffer presenter for the T32 build, writing into /dev/fb0. Page flipping with FBIOPAN_DISPLAY when
// the virtual height holds two screens. The framebuffer is blanked and panned back to 0 on destruction.
#pragma once
#include "io/raw/RawDisplayOut.h"

#include <cstddef>

class FbdevDisplayOut : public RawDisplayOut
{
public:
    // unscaled: the canvas 1:1, centred, instead of stretched. Exits on failure.
    explicit FbdevDisplayOut(const char* path = "/dev/fb0", bool unscaled = false);
    ~FbdevDisplayOut() override;

protected:
    uint32_t* backPage() override { return page(back); }
    void flip() override;

private:
    uint32_t* page(int n) const;

    int fd = -1;
    uint8_t* mem = nullptr;
    size_t memLen = 0;
    bool canPan = false;
    int back = 0;           // page drawn next
};
