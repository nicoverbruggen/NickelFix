#include "price_compat.h"
#include "../../common/compat/code_signature.h"
#include "price_sync.h"
#include <dlfcn.h>
#include <cstring>
namespace nfx {
namespace {
// Signatures describe local instructions and symbol references, not releases.
// The same signatures match the differently linked implementations inspected
// during development. Any changed instruction or dependency rejects this fix.
static const CodeReference cleanupCalls[] = {
{20, "_ZN15WishlistManager8getBooksERK6Device"},
{104, "_ZNK7Content20isFullBookAccessibleEv"},
{112, "_ZNK7Content16getAccessibilityEv"},
{122, "_ZNK7Content16getAccessibilityEv"},
{154, "_ZNK7Content12getUserIDRawEv"},
{182, "memcmp"},
{198, "_ZNK6Volume15crossRevisionIdEv"},
{208, "_ZN15WishlistManager10deleteItemERK7QStringRK6Device"},
{224, "_ZN10QArrayData10deallocateEPS_jj"},
{306, "_ZN10QArrayData10deallocateEPS_jj"},
{314, "_ZN15WishlistManager15wishlistChangedEv"},
{362, "_ZN10QArrayData10deallocateEPS_jj"},
{396, "_ZN10QArrayData8allocateEjjj6QFlagsINS_16AllocationOptionEE"},
{492, "_ZN10QArrayData8allocateEjjj6QFlagsINS_16AllocationOptionEE"},
{616, "_ZN7QVectorI6VolumeED1Ev"},
{620, "__cxa_end_cleanup"},
{628, "_ZN7QVectorI6VolumeED1Ev"},
{636, "_ZN7QStringD1Ev"},
};
static const CodeReference cleanupData[] = {
    {648, "_ZN6Volume19REMOVED_VOLUME_USERE"},
    {652, "_ZTV6Volume"},
};
static const CodeSignature cleanupCode = {656, 644, 32, "b9555f065df287b5446111747cfd65ada787cbdbd0c0cec69d710ddacc9f14cf", cleanupCalls, sizeof(cleanupCalls)/sizeof(CodeReference), cleanupData, sizeof(cleanupData)/sizeof(CodeReference)};
static const CodeReference booksCalls[] = {
{38, "_ZN15WishlistManager18getItemsNotDeletedERK6Device"},
{108, "_ZN10QArrayData8allocateEjjj6QFlagsINS_16AllocationOptionEE"},
{176, "_ZNK12WishlistItem15crossRevisionIdEv"},
{210, "_ZN9QHashData13detach_helperEPFvPNS_4NodeEPvEPFvS1_Eii"},
{228, "_ZN9QHashData11free_helperEPFvPNS_4NodeEE"},
{240, "_Z5qHashRK7QStringj"},
{260, "__aeabi_uidivmod"},
{314, "_ZN9QHashData12allocateNodeEi"},
{382, "_ZN10QArrayData10deallocateEPS_jj"},
{450, "_ZN10QArrayData10deallocateEPS_jj"},
{462, "_ZN13VolumeManager21getByCrossRevisionIdsERK4QSetI7QStringERK6Device"},
{500, "_ZN10QArrayData8allocateEjjj6QFlagsINS_16AllocationOptionEE"},
{536, "_ZN10QArrayData8allocateEjjj6QFlagsINS_16AllocationOptionEE"},
{576, "_ZNK6Volume7pricingEv"},
{580, "_ZNK11BookPricing7isValidEv"},
{654, "_ZN10QArrayData10deallocateEPS_jj"},
{714, "_ZeqRK7QStringS1_"},
{750, "_ZN9QHashData6rehashEi"},
{764, "_Z5qHashRK7QStringj"},
{782, "__aeabi_uidivmod"},
{912, "_ZeqRK7QStringS1_"},
{934, "_ZN9QHashData11free_helperEPFvPNS_4NodeEE"},
{990, "_ZN10QArrayData8allocateEjjj6QFlagsINS_16AllocationOptionEE"},
{1102, "_ZN7QVectorI6VolumeE11reallocDataEii6QFlagsIN10QArrayData16AllocationOptionEE"},
{1152, "_ZN7QVectorI6VolumeE11reallocDataEii6QFlagsIN10QArrayData16AllocationOptionEE"},
{1198, "__cxa_end_cleanup"},
{1208, "_ZN9QHashData11free_helperEPFvPNS_4NodeEE"},
{1216, "_ZN7QVectorI6VolumeED1Ev"},
{1222, "_ZN7QVectorI12WishlistItemED1Ev"},
{1236, "_ZN7QStringD1Ev"},
{1244, "_ZN7QVectorI12WishlistItemED1Ev"},
};
static const CodeReference booksData[] = {
    {1268, "_ZN9QHashData11shared_nullE"},
    {1272, "_ZN5QHashI7QString15QHashDummyValueE11deleteNode2EPN9QHashData4NodeE"},
    {1276, "_ZN5QHashI7QString15QHashDummyValueE13duplicateNodeEPN9QHashData4NodeEPv"},
    {1280, "_ZTV12WishlistItem"},
};
static const CodeSignature booksCode = {1284, 1264, 32, "c989df817663617cfdb6a9a9a628696200989815d083d934fe630be766dd52fe", booksCalls, sizeof(booksCalls)/sizeof(CodeReference), booksData, sizeof(booksData)/sizeof(CodeReference)};
static const CodeReference priceCalls[] = {
{16, "_ZN13PriceProvider14sharedInstanceEv"},
{28, "_ZN13PriceProvider12requestPriceERK6Volume"},
{34, "_ZNK11BookPricing7isValidEv"},
{68, "__dynamic_cast"},
{74, "_ZN13PriceProvider14sharedInstanceEv"},
{130, "_Znwj"},
{210, "_ZN7QObject11connectImplEPKS_PPvS1_S3_PN9QtPrivate15QSlotObjectBaseEN2Qt14ConnectionTypeEPKiPK11QMetaObject"},
{216, "_ZN11QMetaObject10ConnectionD1Ev"},
{224, "_ZN6VolumeD1Ev"},
{266, "_ZN10QArrayData10deallocateEPS_jj"},
{274, "_ZN5PriceD1Ev"},
{282, "_ZN5PriceD1Ev"},
{290, "_ZN5PriceD1Ev"},
{296, "_ZdlPv"},
{314, "_ZN6Volume10setPricingERK11BookPricing"},
{354, "_ZN6VolumeD1Ev"},
{360, "_ZN18QSharedDataPointerI18BookPricingPrivateED1Ev"},
{364, "__cxa_end_cleanup"},
};
static const CodeReference priceData[] = {
    {376, "_ZTI7QObject"},
    {380, "_ZTI13PriceReceiver"},
    {384, "_ZTV6Volume"},
    {388, "_ZN13PriceProvider10priceReadyERK6Volume"},
    {396, "_ZN13PriceProvider16staticMetaObjectE"},
};
static const CodeSignature priceCode = {400, 372, 30, "3caf915aa63dbe5d254b30b7e76287b3fabe5c0613e2ed96f9648c1e26c3aa6f", priceCalls, sizeof(priceCalls)/sizeof(CodeReference), priceData, sizeof(priceData)/sizeof(CodeReference)};
}
bool priceCleanupCompatible()
{
    if (!nfx_native_cleanup || !nfx_native_get_price || !nfx_native_wishlist_changed) return false;
    const auto cleanup = reinterpret_cast<uintptr_t>(nfx_native_cleanup) & ~uintptr_t(1);
    const auto price = reinterpret_cast<uintptr_t>(nfx_native_get_price) & ~uintptr_t(1);
    const auto changed = reinterpret_cast<uintptr_t>(nfx_native_wishlist_changed) & ~uintptr_t(1);
    const auto books = reinterpret_cast<uintptr_t>(dlsym(RTLD_DEFAULT, "_ZN15WishlistManager8getBooksERK6Device")) & ~uintptr_t(1);
    const auto memory = ModuleMemory::containing(reinterpret_cast<const void *>(cleanup));
    if (!memory.contains(changed, 2, Read | Execute)) return false;
    const auto resolve = [](const char *name) -> uintptr_t {
        // NickelHook has already redirected this import when init runs.
        if (std::strcmp(name, "_ZN15WishlistManager15wishlistChangedEv") == 0)
            return reinterpret_cast<uintptr_t>(&nfx_wishlist_changed);
        return reinterpret_cast<uintptr_t>(dlsym(RTLD_DEFAULT, name));
    };
    return matchesCode(memory, cleanup, cleanupCode, resolve)
        && matchesCode(memory, books, booksCode, resolve)
        && matchesCode(memory, price, priceCode, resolve);
}
}
