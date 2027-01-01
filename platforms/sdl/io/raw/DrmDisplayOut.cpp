#include "io/raw/DrmDisplayOut.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <drm/drm.h>
#include <drm/drm_mode.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <vector>

struct DrmDisplayOut::Impl
{
    struct Page
    {
        uint32_t handle = 0, fb = 0;
        void* mem = nullptr;
        size_t size = 0;
    };
    int fd = -1;
    uint32_t connector = 0, crtc = 0;
    drm_mode_modeinfo mode{};
    Page pages[2];
    int back = 0;           // page drawn next
    bool modeSet = false;
    bool pending = false;   // a flip is queued: the back page is still on screen
};

static int drmCall(int fd, unsigned long request, void* arg)
{
    int r;
    do r = ioctl(fd, request, arg);
    while (r < 0 && (errno == EINTR || errno == EAGAIN));
    return r;
}

static uint64_t ptr(const void* p) { return (uint64_t)(uintptr_t)p; }

DrmDisplayOut::DrmDisplayOut(bool unscaled) : RawDisplayOut(unscaled), d(new Impl) {}

std::unique_ptr<DrmDisplayOut> DrmDisplayOut::open(const char* path, bool unscaled)
{
    std::unique_ptr<DrmDisplayOut> out(new DrmDisplayOut(unscaled));
    if (!out->init(path)) return nullptr;
    return out;
}

bool DrmDisplayOut::init(const char* path)
{
    auto fail = [&](const char* what) {
        fprintf(stderr, "drm: %s: %s: %s\n", path, what, strerror(errno));
        return false;
    };
    d->fd = ::open(path, O_RDWR | O_CLOEXEC);
    if (d->fd < 0) return fail("open");
    drmCall(d->fd, DRM_IOCTL_SET_MASTER, nullptr);   // the first opener already is; setMode() reports a real conflict

    // Two calls each: the first gives the counts.
    drm_mode_card_res res{};
    if (drmCall(d->fd, DRM_IOCTL_MODE_GETRESOURCES, &res)) return fail("resources");
    std::vector<uint32_t> crtcs(res.count_crtcs), connectors(res.count_connectors);
    res.count_fbs = res.count_encoders = 0;
    res.crtc_id_ptr = ptr(crtcs.data());
    res.connector_id_ptr = ptr(connectors.data());
    if (drmCall(d->fd, DRM_IOCTL_MODE_GETRESOURCES, &res)) return fail("resources");
    for (uint32_t id : connectors)
    {
        drm_mode_get_connector c{};
        c.connector_id = id;
        if (drmCall(d->fd, DRM_IOCTL_MODE_GETCONNECTOR, &c)) continue;
        if (c.connection != 1 || c.connector_type != DRM_MODE_CONNECTOR_DSI || !c.count_modes || !c.count_encoders) continue;
        std::vector<drm_mode_modeinfo> modes(c.count_modes);
        std::vector<uint32_t> encoders(c.count_encoders);
        c.count_props = 0;
        c.modes_ptr = ptr(modes.data());
        c.encoders_ptr = ptr(encoders.data());
        if (drmCall(d->fd, DRM_IOCTL_MODE_GETCONNECTOR, &c) || !c.count_modes || c.count_modes > modes.size()) continue;
        drm_mode_get_encoder e{};
        e.encoder_id = c.encoder_id ? c.encoder_id : encoders[0];
        if (drmCall(d->fd, DRM_IOCTL_MODE_GETENCODER, &e)) continue;
        d->crtc = e.crtc_id;
        for (size_t i = 0; !d->crtc && i < crtcs.size() && i < 32; i++)
            if (e.possible_crtcs >> i & 1) d->crtc = crtcs[i];
        if (!d->crtc) continue;
        d->connector = id;
        d->mode = modes[0];
        for (uint32_t i = 0; i < c.count_modes; i++)   // newer firmware may also list the panel's portrait mode
            if (modes[i].hdisplay > modes[i].vdisplay)
            {
                d->mode = modes[i];
                break;
            }
        break;
    }
    if (!d->connector)
    {
        fprintf(stderr, "drm: %s: no connected panel\n", path);
        return false;
    }

    xres = d->mode.hdisplay;
    yres = d->mode.vdisplay;
    for (Impl::Page& p : d->pages)
    {
        drm_mode_create_dumb b{};
        b.width = xres;
        b.height = yres;
        b.bpp = 32;
        if (drmCall(d->fd, DRM_IOCTL_MODE_CREATE_DUMB, &b)) return fail("create buffer");
        p.handle = b.handle;
        stridePx = (int)(b.pitch / 4);   // same size and depth: the same for both pages
        drm_mode_fb_cmd f{};
        f.width = xres;
        f.height = yres;
        f.pitch = b.pitch;
        f.bpp = 32;
        f.depth = 24;   // XRGB8888
        f.handle = b.handle;
        if (drmCall(d->fd, DRM_IOCTL_MODE_ADDFB, &f)) return fail("add framebuffer");
        p.fb = f.fb_id;
        drm_mode_map_dumb m{};
        m.handle = b.handle;
        if (drmCall(d->fd, DRM_IOCTL_MODE_MAP_DUMB, &m)) return fail("map buffer");
        // mmap64: the offset is beyond 4 GB, a 32-bit off_t would cut it
        void* a = mmap64(nullptr, (size_t)b.size, PROT_READ | PROT_WRITE, MAP_SHARED, d->fd, (off64_t)m.offset);
        if (a == MAP_FAILED) return fail("mmap");
        p.mem = a;
        p.size = (size_t)b.size;
        memset(p.mem, 0, p.size);
    }
    if (!setMode(0)) return fail("set mode");
    d->back = 1;
    fprintf(stderr, "drm: %s %dx%d stride %d px, connector %u, crtc %u\n", path, xres, yres, stridePx, d->connector, d->crtc);
    return true;
}

DrmDisplayOut::~DrmDisplayOut()
{
    if (d->fd < 0) return;
    waitFlip();
    if (d->modeSet)
        for (Impl::Page& p : d->pages) memset(p.mem, 0, p.size);
    for (Impl::Page& p : d->pages)
    {
        if (p.mem) munmap(p.mem, p.size);
        if (p.fb) drmCall(d->fd, DRM_IOCTL_MODE_RMFB, &p.fb);
        drm_mode_destroy_dumb b{};
        b.handle = p.handle;
        if (p.handle) drmCall(d->fd, DRM_IOCTL_MODE_DESTROY_DUMB, &b);
    }
    close(d->fd);   // gives up DRM master: NextUI sets its own mode when it comes back
}

bool DrmDisplayOut::setMode(int page)
{
    drm_mode_crtc c{};
    c.crtc_id = d->crtc;
    c.fb_id = d->pages[page].fb;
    c.set_connectors_ptr = ptr(&d->connector);
    c.count_connectors = 1;
    c.mode = d->mode;
    c.mode_valid = 1;
    if (drmCall(d->fd, DRM_IOCTL_MODE_SETCRTC, &c)) return false;
    d->modeSet = true;
    return true;
}

void DrmDisplayOut::waitFlip()
{
    while (d->pending)
    {
        pollfd p{ d->fd, POLLIN, 0 };
        const int r = poll(&p, 1, 100);   // six frames: a lost event must not hang the app
        if (r < 0 && errno == EINTR) continue;
        d->pending = false;
        char events[256];
        if (r > 0 && read(d->fd, events, sizeof events) < 0) perror("drm: read");
    }
}

uint32_t* DrmDisplayOut::backPage()
{
    waitFlip();
    return (uint32_t*)d->pages[d->back].mem;
}

void DrmDisplayOut::flip()
{
    drm_mode_crtc_page_flip f{};
    f.crtc_id = d->crtc;
    f.fb_id = d->pages[d->back].fb;
    f.flags = DRM_MODE_PAGE_FLIP_EVENT;
    if (!drmCall(d->fd, DRM_IOCTL_MODE_PAGE_FLIP, &f)) d->pending = true;
    else if (!setMode(d->back))   // after a sleep the panel may need its mode again
    {
        perror("drm: flip");
        return;
    }
    d->back ^= 1;
}
