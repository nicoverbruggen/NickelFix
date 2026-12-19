#pragma once
// Wishlist cleanup reads ownership, not prices. Skip its synchronous getPrice
// calls on that thread before they start workers or connect completion slots.
// Suspend suppression while cleanup emits wishlistChanged: direct receivers
// can refresh visible prices reentrantly on this same thread.
// Ordinary callers keep the real boolean result and Volume updates. Never hook
// PriceProvider::requestPrices as void: it returns a QVector through a hidden
// ARM result pointer. Neither that function nor its return storage is changed.
//
// Require the local cleanup/getBooks/getPrice signatures and their resolved
// dependencies, plus the exact getPrice prologue, before installing a detour. getBooks
// calls getPrice virtually, so a PLT hook would miss it. Unknown code stays
// native. Nested cleanup scopes unwind on exceptions. Firmware 6 has no fix.
extern bool nfx_skip_cleanup_prices;
extern void (*nfx_native_cleanup)(void *, const void *);
extern void (*nfx_native_wishlist_changed)(void *);
extern bool (*nfx_native_get_price)(void *, void *);
extern "C" __attribute__((visibility("default"))) void nfx_cleanup_wishlist(void *, const void *);
extern "C" __attribute__((visibility("default"))) bool nfx_get_price(void *, void *);
extern "C" __attribute__((visibility("default"))) void nfx_wishlist_changed(void *);
