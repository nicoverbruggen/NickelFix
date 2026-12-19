#pragma once
namespace nfx {
// Match only the cleanup/getBooks/getPrice implementation used by this fix.
// Calls and GOT references are checked against their symbols, then relocation
// addresses are removed from the local instruction signature. Re-linking or
// changing unrelated firmware code does not disable the fix. Changed local
// behavior, missing symbols or unreadable memory leave sync native.
bool priceCleanupCompatible();
}
