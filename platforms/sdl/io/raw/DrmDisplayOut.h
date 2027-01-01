// DRM/KMS presenter for the T32 build on the Smart Pro S (sunxi-drm). Its /dev/fb0 takes writes and pans but is
// never shown, so this drives the panel directly: two dumb buffers and page flips, plain ioctls, no libdrm
// (the binary is static). Checked on the device: 1280x720, pitch 5120, about 63 flips a second.
#pragma once
#include "io/raw/RawDisplayOut.h"

#include <cstddef>
#include <memory>

class DrmDisplayOut : public RawDisplayOut
{
public:
    // nullptr, with the reason on stderr, when the card has no usable panel.
    static std::unique_ptr<DrmDisplayOut> open(const char* path = "/dev/dri/card0", bool unscaled = false);
    ~DrmDisplayOut() override;

protected:
    uint32_t* backPage() override;
    void flip() override;

private:
    struct Impl;
    explicit DrmDisplayOut(bool unscaled);
    bool init(const char* path);
    bool setMode(int page);
    void waitFlip();

    std::unique_ptr<Impl> d;
};
