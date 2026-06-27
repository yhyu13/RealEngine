// Educational stub: minimal fmt::format with a tiny `{}` substitution.
// C++17 compatible (no <format>).
#pragma once

#include <string>
#include <string_view>
#include <vector>
#include <stdexcept>
#include <utility>
#include "../EASTL/string.h"

namespace fmt
{
    namespace detail
    {
        inline std::string vformat(std::string_view fmt_str,
                                   const std::vector<std::string>& strs)
        {
            std::string result;
            result.reserve(fmt_str.size());
            size_t argIdx = 0;
            for (size_t i = 0; i < fmt_str.size(); )
            {
                if (i + 1 < fmt_str.size() && fmt_str[i] == '{' && fmt_str[i+1] == '}')
                {
                    if (argIdx < strs.size())
                    {
                        result += strs[argIdx++];
                    }
                    i += 2;
                }
                else
                {
                    result += fmt_str[i++];
                }
            }
            return result;
        }

        inline std::string to_str(const char* s)        { return s ? std::string(s) : std::string(); }
        inline std::string to_str(const std::string& s) { return s; }
        inline std::string to_str(std::string_view s)  { return std::string(s); }
        inline std::string to_str(bool b)               { return b ? "true" : "false"; }
        inline std::string to_str(int v)                { return std::to_string(v); }
        inline std::string to_str(unsigned v)           { return std::to_string(v); }
        inline std::string to_str(long v)               { return std::to_string(v); }
        inline std::string to_str(unsigned long v)      { return std::to_string(v); }
        inline std::string to_str(long long v)          { return std::to_string(v); }
        inline std::string to_str(unsigned long long v) { return std::to_string(v); }
        inline std::string to_str(float v)              { return std::to_string(v); }
        inline std::string to_str(double v)             { return std::to_string(v); }
    } // namespace detail

    // Zero-arg overload
    inline std::string format(std::string_view fmt_str)
    {
        return detail::vformat(fmt_str, {});
    }

    // Variadic overload
    template <typename... Args>
    inline std::string format(std::string_view fmt_str, Args&&... args)
    {
        std::vector<std::string> strs = { detail::to_str(std::forward<Args>(args))... };
        return detail::vformat(fmt_str, strs);
    }

    // Compatibility shims (real fmt has these; we don't need them but
    // they keep code that references them compiling).
    using format_string = std::string_view;
    using format_error  = std::runtime_error;
    inline std::string vformat(std::string_view fmt_str,
                               const std::vector<std::string>& args)
    {
        return detail::vformat(fmt_str, args);
    }
    template <typename... Args> inline auto make_format_args(Args&&...) {
        return std::vector<std::string>{};
    }
} // namespace fmt
