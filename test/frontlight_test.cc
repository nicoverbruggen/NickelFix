#include "../src/nickel-qt6/frontlight.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstdarg>

#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "frontlight check failed at %d\n", __LINE__); std::abort(); } } while (0)

static void devices()
{
    const QByteArray id = "test,0,6.1.286258,0,0,00000000-0000-0000-0000-000000000395";
    CHECK(nfx6::isP365("spaKoboBW", id + "\r\n"));
    CHECK(!nfx6::isP365("spaTolinoBW", id));
    CHECK(!nfx6::isP365("", id));
    CHECK(!nfx6::isP365("spaKoboBW", id.chopped(1) + '1'));
    CHECK(!nfx6::isP365("spaKoboColour", id.chopped(1) + '3'));
    CHECK(!nfx6::isP365("spaKoboBW", id + "0"));
    CHECK(!nfx6::isP365("spaKoboBW", id.mid(id.lastIndexOf(',') + 1)));
    CHECK(!nfx6::isP365("spaKoboBW", {}));
    for (const QByteArray version : {
        "#1 SMP PREEMPT 1a9262a-20260430T082446-B0612074623",
        "#1 SMP PREEMPT f2bdeab-20260707T105829-B0924165712",
        "#1 SMP PREEMPT f2bdeab-20260707T105829-B1015214820",
        "#1 SMP PREEMPT f2bdeab-20260707T105829-B1031115124"
    }) {
        CHECK(nfx6::affectedKernel(version));
        CHECK(!nfx6::affectedKernel(version + "-rebuilt"));
        CHECK(!nfx6::affectedKernel(version.chopped(1)));
    }
    CHECK(!nfx6::affectedKernel("4.9.77"));
    CHECK(!nfx6::affectedKernel({}));
}

static void calibration()
{
    std::array<unsigned char, 844> row{};
    for (unsigned i : {232, 234, 236, 432, 434, 436}) {
        row[i] = i & 255;
        row[i + 1] = i >> 8;
    }
    auto read = [&](unsigned offset) { return row.at(offset) | (row.at(offset + 1) << 8); };
    for (unsigned base : {36, 236}) {
        auto stock4 = [&](int percent) { return read(base + 2 * (percent - 1)); };
        auto affected = [&](int percent) { return read(base + 2 * percent); };
        CHECK(affected(98) == stock4(99));
        CHECK(affected(99) == stock4(100));
        CHECK(affected(100) == int(base + 200));
        CHECK(affected(100) != stock4(100));
    }
}

#ifdef __arm__
#include "../src/nickel-qt6/frontlight_call.h"
#include <cerrno>

static int seen;
static uintptr_t returnAddress;
extern "C" int fakeDriver(int fd, unsigned long request, ...)
{
    va_list args;
    va_start(args, request);
    const int value = va_arg(args, int);
    const auto fourth = va_arg(args, unsigned);
    const auto fifth = va_arg(args, unsigned);
    va_end(args);
    CHECK(fd == 17 && fourth == 0xabcdef01 && fifth == 0x12345678);
    returnAddress = reinterpret_cast<uintptr_t>(__builtin_return_address(0));
    seen = value;
    errno = EIO;
    return request == 0xf1 ? -1 : 7;
}

// Exercise the shipping ARM forwarding path. The first call observes the
// caller's return address without enabling the correction.
static void commands()
{
    nfx_light_call = {0, reinterpret_cast<void *>(&fakeDriver)};
    struct Sample { bool caller; unsigned request; int input, output; };
    const Sample samples[] = {
        {false, 0xf1, 100, 100}, {true, 0xf1, 100, 99}, {true, 0xf1, 99, 99},
        {true, 0xf1, 98, 98}, {true, 0xf1, 1, 1}, {true, 0xf1, 0, 0},
        {true, 0xf1, -1, -1}, {true, 0xf1, 101, 101}, {true, 0xf2, 100, 100},
        {false, 0xf1, 100, 100}
    };
    for (const auto &s : samples) {
        nfx_light_call.caller = s.caller ? returnAddress : 0;
        errno = 0;
        int result = nfx_light_ioctl(17, s.request, s.input, 0xabcdef01u, 0x12345678u);
        CHECK(seen == s.output && errno == EIO && result == (s.request == 0xf1 ? -1 : 7));
    }
}
#endif

int main()
{
    devices();
    calibration();
#ifdef __arm__
    commands();
#endif
}
