#ifndef HPP_GUARD_NUCLEUS_RESOLVE_THROWN_REFUSAL_H
#define HPP_GUARD_NUCLEUS_RESOLVE_THROWN_REFUSAL_H

#include "nucleus/format.h"

#include "nucleus/utility/display_controls.h"

#include <string>
#include <optional>
#include <exception>

namespace nucleus {

// What `judge` refuses, or the exception that a callable of the host threw in it. Where exceptions are switched off there is none
// to catch.
template<typename Judge>
std::optional<std::string> refusal_or_exception(const Judge &judge)
{
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    try
    {
        return judge();
    }
    catch(const std::exception &thrown)
    {
        return nucleus::format("the check of the content with this key threw an exception: {}", detail::displayed_text(thrown.what()));
    }
    catch(...)
    {
        return "the check of the content with this key threw an exception";
    }
#else
    return judge();
#endif
}

}

#endif
