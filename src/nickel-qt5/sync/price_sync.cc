#include "price_sync.h"
#include "price_scope.h"
void (*nfx_native_cleanup)(void *, const void *);
bool (*nfx_native_get_price)(void *, void *);
void (*nfx_native_wishlist_changed)(void *);
bool nfx_skip_cleanup_prices;
static thread_local unsigned cleanupDepth;
extern "C" void nfx_cleanup_wishlist(void *manager, const void *device)
{
    if (!nfx_skip_cleanup_prices) return nfx_native_cleanup(manager, device);
    nfx::PriceScope scope(cleanupDepth);
    return nfx_native_cleanup(manager, device);
}

extern "C" bool nfx_get_price(void *receiver, void *volume)
{
    if (nfx_skip_cleanup_prices && cleanupDepth) return false;
    return nfx_native_get_price(receiver, volume);
}

extern "C" void nfx_wishlist_changed(void *manager)
{
    nfx::PricePause pause(cleanupDepth);
    nfx_native_wishlist_changed(manager);
}
