#include "price_sync.h"
#include <atomic>
#include <cstdlib>
#include <stdexcept>
#include <thread>
static std::atomic<int> sent{0};
static bool fail, nested, nativeResult = true, signalFail;
static int receiver, volume, device;
static void require(bool ok) { if (!ok) std::abort(); }
static bool getPrice(void *self, void *book) {
    require(self == &receiver && book == &volume);
    ++sent;
    return nativeResult;
}
static void changed(void *manager) {
    require(manager == &receiver);
    require(nfx_get_price(manager, &volume));
    if (signalFail) throw std::runtime_error("signal failed");
}
static void cleanup(void *manager, const void *book) {
    require(manager == &receiver && book == &device);
    require(nfx_get_price(manager, &volume) == !nfx_skip_cleanup_prices);
    if (fail) throw std::runtime_error("cleanup failed");
    if (!nested) {
        nested = true;
        nfx_cleanup_wishlist(manager, book);
        nested = false;
        std::thread other([] { require(nfx_get_price(&receiver, &volume)); });
        other.join();
    }
    nfx_wishlist_changed(manager);
    require(nfx_get_price(manager, &volume) == !nfx_skip_cleanup_prices);
}
int main() {
    nfx_native_cleanup = cleanup;
    nfx_native_wishlist_changed = changed;
    nfx_native_get_price = getPrice;
    nfx_skip_cleanup_prices = true;
    nfx_cleanup_wishlist(&receiver, &device);
    require(sent == 3);
    require(nfx_get_price(&receiver, &volume));
    require(sent == 4);
    nativeResult = false;
    require(!nfx_get_price(&receiver, &volume));
    nativeResult = true;
    require(sent == 5);
    fail = true;
    try { nfx_cleanup_wishlist(&receiver, &device); require(false); }
    catch (const std::runtime_error &) {}
    fail = false;
    require(nfx_get_price(&receiver, &volume));
    require(sent == 6);
    signalFail = true;
    try { nfx_cleanup_wishlist(&receiver, &device); require(false); }
    catch (const std::runtime_error &) {}
    signalFail = false;
    nested = false;
    require(nfx_get_price(&receiver, &volume));
    const int beforeDisabled = sent;
    nfx_skip_cleanup_prices = false;
    nfx_cleanup_wishlist(&receiver, &device);
    require(sent == beforeDisabled + 7);
}
