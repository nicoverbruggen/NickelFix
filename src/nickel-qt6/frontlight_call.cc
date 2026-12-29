#include "frontlight_call.h"

static_assert(sizeof(FrontlightCall) == 8);
FrontlightCall nfx_light_call{};

// ioctl is variadic. Do not fetch a third argument from unrelated calls or
// turn a pointer into an int. Forward the incoming registers, stack and LR
// unchanged except for r2 at the one white-channel command. Nickel keeps
// the logical percentage in r4 and uses it after a successful command.
asm(R"(
    .syntax unified
    .pushsection .text
    .arm
    .balign 4
    .hidden nfx_light_call
    .hidden nfx_light_ioctl
    .global nfx_light_ioctl
    .type nfx_light_ioctl, %function
nfx_light_ioctl:
    ldr ip, 2f
1:  add ip, pc, ip
    push {r3}
    ldr r3, [ip]
    cmp lr, r3
    pop {r3}
    cmpeq r1, #0xf1
    cmpeq r2, #100
    moveq r2, #99
    ldr pc, [ip, #4]
2:  .word nfx_light_call - (1b + 8)
    .size nfx_light_ioctl, .-nfx_light_ioctl
    .popsection
)");
