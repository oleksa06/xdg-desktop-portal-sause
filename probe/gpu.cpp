#include "gpu.h"

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>

namespace gpu {

static EGLDisplay display = EGL_NO_DISPLAY;

template <class F>
static F load(const char* name) { return reinterpret_cast<F>(eglGetProcAddress(name)); }

bool start() {
    const auto devices = load<PFNEGLQUERYDEVICESEXTPROC>("eglQueryDevicesEXT");
    const auto open = load<PFNEGLGETPLATFORMDISPLAYEXTPROC>("eglGetPlatformDisplayEXT");
    if (!devices || !open) return false;
    EGLDeviceEXT list[8];
    EGLint count = 0;
    if (!devices(8, list, &count)) return false;
    for (EGLint i = 0; i < count; ++i) {
        display = open(EGL_PLATFORM_DEVICE_EXT, list[i], nullptr);
        if (display == EGL_NO_DISPLAY || !eglInitialize(display, nullptr, nullptr)) continue;
        eglBindAPI(EGL_OPENGL_ES_API);
        const EGLint attributes[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
        const EGLContext context = eglCreateContext(display, EGL_NO_CONFIG_KHR, EGL_NO_CONTEXT, attributes);
        if (context != EGL_NO_CONTEXT && eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, context)) return true;
    }
    return false;
}

std::vector<uint64_t> modifiers(uint32_t fourcc) {
    const auto query = load<PFNEGLQUERYDMABUFMODIFIERSEXTPROC>("eglQueryDmaBufModifiersEXT");
    EGLint count = 0;
    if (!query || !query(display, EGLint(fourcc), 0, nullptr, nullptr, &count) || count <= 0) return {};
    std::vector<EGLuint64KHR> all(count);
    std::vector<EGLBoolean> external(count);
    query(display, EGLint(fourcc), count, all.data(), external.data(), &count);
    std::vector<uint64_t> out;
    for (EGLint i = 0; i < count; ++i)
        if (!external[i]) out.push_back(all[i]);
    return out;
}

int64_t middle(const std::vector<Plane>& planes, int width, int height, uint32_t fourcc, uint64_t modifier) {
    static const auto create = load<PFNEGLCREATEIMAGEKHRPROC>("eglCreateImageKHR");
    static const auto destroy = load<PFNEGLDESTROYIMAGEKHRPROC>("eglDestroyImageKHR");
    static const auto target = load<PFNGLEGLIMAGETARGETTEXTURE2DOESPROC>("glEGLImageTargetTexture2DOES");
    constexpr EGLint kFd[] = {EGL_DMA_BUF_PLANE0_FD_EXT, EGL_DMA_BUF_PLANE1_FD_EXT, EGL_DMA_BUF_PLANE2_FD_EXT, EGL_DMA_BUF_PLANE3_FD_EXT};
    constexpr EGLint kLow[] = {EGL_DMA_BUF_PLANE0_MODIFIER_LO_EXT, EGL_DMA_BUF_PLANE1_MODIFIER_LO_EXT, EGL_DMA_BUF_PLANE2_MODIFIER_LO_EXT, EGL_DMA_BUF_PLANE3_MODIFIER_LO_EXT};
    if (planes.empty() || planes.size() > 4) return -1;
    std::vector<EGLint> a{EGL_WIDTH, width, EGL_HEIGHT, height, EGL_LINUX_DRM_FOURCC_EXT, EGLint(fourcc)};
    for (size_t i = 0; i < planes.size(); ++i)  // offset and pitch follow the fd, the high half follows the low one
        a.insert(a.end(), {kFd[i], planes[i].fd, kFd[i] + 1, EGLint(planes[i].offset), kFd[i] + 2, EGLint(planes[i].stride),
                           kLow[i], EGLint(modifier & 0xffffffff), kLow[i] + 1, EGLint(modifier >> 32)});
    a.push_back(EGL_NONE);
    const EGLImageKHR image = create(display, EGL_NO_CONTEXT, EGL_LINUX_DMA_BUF_EXT, nullptr, a.data());
    if (image == EGL_NO_IMAGE_KHR) return -1;
    GLuint texture = 0, frame = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    target(GL_TEXTURE_2D, image);
    glGenFramebuffers(1, &frame);
    glBindFramebuffer(GL_FRAMEBUFFER, frame);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    int64_t out = -1;
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE) {
        uint8_t p[4] = {};
        glReadPixels(width / 2, height / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, p);
        if (glGetError() == GL_NO_ERROR) out = p[0] << 16 | p[1] << 8 | p[2];
    }
    glDeleteFramebuffers(1, &frame);
    glDeleteTextures(1, &texture);
    destroy(display, image);
    return out;
}

}  // namespace gpu
