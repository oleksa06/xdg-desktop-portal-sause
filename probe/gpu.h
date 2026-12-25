// Just enough EGL to receive frames that lie in the memory of the graphics card.
#pragma once

#include <cstdint>
#include <vector>

namespace gpu {

struct Plane {
    int fd;
    uint32_t offset, stride;
};

bool start();  // on the thread that uses the rest
std::vector<uint64_t> modifiers(uint32_t fourcc);
// Colour in the middle of a frame as 0xRRGGBB, or -1. Nothing else is read.
int64_t middle(const std::vector<Plane>& planes, int width, int height, uint32_t fourcc, uint64_t modifier);

}  // namespace gpu
