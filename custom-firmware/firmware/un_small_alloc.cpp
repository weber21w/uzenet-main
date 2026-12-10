/* NVS uses only nothrow new. The pinned libstdc++ groups std::nothrow with
 * exception-throwing new-handler locks, pulling in 25 KiB of unwinding code
 * even with C++ exceptions disabled. This profile has no new-handler users;
 * package_firmware.py rejects one if a future dependency adds it.
 * Keep scalar zero-size allocations non-null on success and preserve null on
 * exhaustion so NVS can return ESP_ERR_NO_MEM. Deletes stay upstream.
 */
#include <new>
#include <cstdlib>

namespace std { const nothrow_t nothrow{}; }
void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
    return std::malloc(size ? size : 1);
}
void* operator new[](std::size_t size, const std::nothrow_t& tag) noexcept {
    return ::operator new(size,tag);
}
/* Force this archive member in before libstdc++ resolves the NVS references. */
extern "C" void un_small_alloc(void) {}
