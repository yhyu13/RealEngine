// Educational stub: master EASTL header — all eastl::* types route to std::*.
// Individual EASTL/*.h files just include this and re-export.
#pragma once

#include <memory>
#include <vector>
#include <string>
#include <utility>
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <cstddef>
#include <initializer_list>
#include <array>
#include <type_traits>
#include <functional>
#include <unordered_map>
#include <unordered_set>
#include <map>
#include <set>
#include <atomic>
#include <mutex>
#include <optional>
#include <variant>
#include <tuple>
#include <bitset>
#include <numeric>
#include <iterator>
#include <random>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <fstream>

// Minimal std::span replacement (C++17 compat — real std::span is C++20).
namespace std
{
    template <typename T>
    class span
    {
    public:
        span() noexcept : m_data(nullptr), m_size(0) {}
        span(T* data, std::size_t size) noexcept : m_data(data), m_size(size) {}
        template <std::size_t N>
        span(T (&arr)[N]) noexcept : m_data(arr), m_size(N) {}

        T*       begin()       noexcept { return m_data; }
        T*       end()         noexcept { return m_data + m_size; }
        const T* begin() const noexcept { return m_data; }
        const T* end()   const noexcept { return m_data + m_size; }
        T&       operator[](std::size_t i)       noexcept { return m_data[i]; }
        const T& operator[](std::size_t i) const noexcept { return m_data[i]; }
        std::size_t size()  const noexcept { return m_size; }
        bool        empty() const noexcept { return m_size == 0; }
    private:
        T*          m_data;
        std::size_t m_size;
    };
}

// EASTL uses EASTL_NAME(...) macro on most types; we don't need it.
#ifndef EASTL_NAME
    #define EASTL_NAME(x) x
#endif

// EAT_ASSERT is EASTL's assert macro. We route to standard assert.
#ifndef EAT_ASSERT
    #ifdef NDEBUG
        #define EAT_ASSERT(expr) ((void)0)
    #else
        #include <cassert>
        #define EAT_ASSERT(expr) assert(expr)
    #endif
#endif

// EASTL_EASTDC_VSNPRINTF is a build flag in the engine; we just default to 0.
#ifndef EASTL_EASTDC_VSNPRINTF
    #define EASTL_EASTDC_VSNPRINTF 0
#endif

namespace eastl
{
    // Smart pointers
    template <typename T> using unique_ptr = std::unique_ptr<T>;
    template <typename T> using shared_ptr = std::shared_ptr<T>;
    template <typename T, typename... Args> std::unique_ptr<T> make_unique(Args&&... args)
    {
        return std::make_unique<T>(std::forward<Args>(args)...);
    }
    template <typename T, typename... Args> std::shared_ptr<T> make_shared(Args&&... args)
    {
        return std::make_shared<T>(std::forward<Args>(args)...);
    }

    // Containers
    template <typename T> using vector = std::vector<T>;
    using string = std::string;
    template <typename CharT> using basic_string = std::basic_string<CharT>;
    template <typename T, std::size_t N> using array = std::array<T, N>;
    template <typename T> using span = std::span<T>;
    template <typename K, typename V> using unordered_map = std::unordered_map<K, V>;
    template <typename K, typename V, typename Cmp = std::less<>> using map = std::map<K, V, Cmp>;
    template <typename K> using unordered_set = std::unordered_set<K>;
    template <typename K, typename Cmp = std::less<>> using set = std::set<K, Cmp>;

    // Algorithm wrappers
    using std::swap;
    using std::move;
    using std::forward;
    using std::min;
    using std::max;

    // Atomic
    using std::atomic;
    using std::atomic_load;
    using std::atomic_store;
    using std::atomic_compare_exchange_strong;

    // Optional / variant / tuple
    using std::optional;
    using std::variant;
    using std::tuple;
    using std::make_tuple;
    using std::tie;
    using std::get;
    using std::pair;
    using std::make_pair;

    // Numeric
    using std::bitset;

    // chrono
    using std::chrono::seconds;
    using std::chrono::milliseconds;
    using std::chrono::microseconds;
    using std::chrono::nanoseconds;
}
