#pragma once
#include <cstdint>

// The ARM veneer compares LR with the return from the checked Thumb call.
// Keep the original target in the second word for a tail call.
struct FrontlightCall {
    uintptr_t caller;
    void *original;
};
extern "C" {
extern FrontlightCall nfx_light_call;
int nfx_light_ioctl(int fd, unsigned long request, ...);
}
