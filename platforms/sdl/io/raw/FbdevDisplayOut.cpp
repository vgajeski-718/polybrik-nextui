#include "io/raw/FbdevDisplayOut.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <linux/fb.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

FbdevDisplayOut::FbdevDisplayOut(const char* path, bool unscaled) : RawDisplayOut(unscaled)
{
    fb_var_screeninfo v{};
    fb_fix_screeninfo f{};
    fd = open(path, O_RDWR);
    if (fd < 0 || ioctl(fd, FBIOGET_VSCREENINFO, &v) || ioctl(fd, FBIOGET_FSCREENINFO, &f))
    {
        perror(path);
        exit(1);
    }
    if (v.bits_per_pixel != 32 || v.red.length != 8 || v.green.length != 8 || v.blue.length != 8)
    {
        fprintf(stderr, "FbdevDisplayOut: %s is %u bpp (r%u g%u b%u), only 32 bpp 8:8:8 is supported\n", path,
                v.bits_per_pixel, v.red.length, v.green.length, v.blue.length);
        exit(1);
    }
    xres = (int)v.xres;
    yres = (int)v.yres;
    stridePx = (int)(f.line_length / 4);
    roff = (int)v.red.offset;
    goff = (int)v.green.offset;
    boff = (int)v.blue.offset;
    toff = v.transp.length == 8 ? (int)v.transp.offset : -1;
    canPan = v.yres_virtual >= 2 * v.yres;
    memLen = (size_t)f.line_length * (canPan ? 2 * v.yres : v.yres);   // only the pages we use
    mem = (uint8_t*)mmap(nullptr, memLen, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (mem == MAP_FAILED)
    {
        perror("FbdevDisplayOut: mmap");
        exit(1);
    }
    memset(mem, 0, memLen);
    back = canPan ? 1 : 0;
    fprintf(stderr, "fbdev: %s %dx%d stride %d px, rgba offsets %d/%d/%d/%d, %s\n", path, xres, yres, stridePx,
            roff, goff, boff, toff, canPan ? "page flip" : "single buffer");
    if (canPan)
    {
        v.xoffset = v.yoffset = 0;
        ioctl(fd, FBIOPAN_DISPLAY, &v);
    }
}

FbdevDisplayOut::~FbdevDisplayOut()
{
    if (mem && mem != MAP_FAILED)
    {
        memset(mem, 0, memLen);
        if (canPan)
        {
            fb_var_screeninfo v{};
            if (!ioctl(fd, FBIOGET_VSCREENINFO, &v))
            {
                v.xoffset = v.yoffset = 0;
                ioctl(fd, FBIOPAN_DISPLAY, &v);
            }
        }
        munmap(mem, memLen);
    }
    if (fd >= 0) close(fd);
}

uint32_t* FbdevDisplayOut::page(int n) const
{
    return (uint32_t*)(mem + (size_t)n * yres * stridePx * 4);
}

void FbdevDisplayOut::flip()
{
    if (!canPan) return;
    fb_var_screeninfo v{};
    if (ioctl(fd, FBIOGET_VSCREENINFO, &v)) return;
    v.xoffset = 0;
    v.yoffset = (uint32_t)(back * yres);
    if (ioctl(fd, FBIOPAN_DISPLAY, &v)) perror("FBIOPAN_DISPLAY");
    back ^= 1;
}
