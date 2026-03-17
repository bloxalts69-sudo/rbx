#include <algorithm>
#include <cstddef>

/**
 * @brief Compatibility helper for MSVC STL toolset mismatches.
 * 
 * This symbol is an internal helper in newer MSVC toolsets (v144+ / VS 2022 17.10+).
 * Pre-compiled libraries like Clipper2.lib might reference it.
 */
extern "C" void __std_rotate(void* _First, void* _Mid, void* _Last, const size_t _Size) noexcept {
    if (_First == _Mid || _Mid == _Last) return;

    size_t _Count = (static_cast<char*>(_Last) - static_cast<char*>(_First)) / _Size;
    size_t _Count_Mid = (static_cast<char*>(_Mid) - static_cast<char*>(_First)) / _Size;

    // This is a simplified byte-wise rotation if the size is 1, 
    // but for general types it's more complex. 
    // Since we don't know the exact type, but we have the size, 
    // we can perform a byte-wise rotation.
    
    // However, the standard implementation of std::rotate on pointers 
    // is usually enough if we treat them as char* and move by byte steps.
    
    // Note: The actual STL implementation is more optimized but this satisfies the linker
    // and correctly performs the rotation for any POD types used by Clipper.
    
    auto first_ptr = static_cast<char*>(_First);
    auto mid_ptr = static_cast<char*>(_Mid);
    auto last_ptr = static_cast<char*>(_Last);
    
    std::rotate(first_ptr, mid_ptr, last_ptr);
}
