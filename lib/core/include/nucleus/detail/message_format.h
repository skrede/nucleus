#ifndef HPP_GUARD_NUCLEUS_DETAIL_MESSAGE_FORMAT_H
#define HPP_GUARD_NUCLEUS_DETAIL_MESSAGE_FORMAT_H

#include "nucleus/format.h"

#include "nucleus/utility/display_controls.h"

#include <string>
#include <concepts>
#include <string_view>
#include <type_traits>

namespace nucleus::detail {

template<typename T>
concept text_like = std::convertible_to<const T &, std::string_view>;

template<typename T>
using shown_type = std::conditional_t<text_like<T>, std::string, T>;

template<typename T>
shown_type<T> shown_argument(const T &argument)
{
    if constexpr(text_like<T>)
        return displayed_text(argument);
    else
        return argument;
}

#if NUCLEUS_USE_STD_FORMAT
template<typename... Args>
using message_spec = std::format_string<shown_type<Args>...>;
#else
template<typename... Args>
using message_spec = fmt::format_string<shown_type<Args>...>;
#endif

// Text that is already a finished message goes through nucleus::format, since a second pass would escape its line breaks.
template<typename... Args>
std::string message(message_spec<Args...> spec, const Args &...args)
{
    return nucleus::format(spec, shown_argument(args)...);
}

}

#endif
