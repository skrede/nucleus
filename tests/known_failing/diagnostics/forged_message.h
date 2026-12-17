#ifndef HPP_GUARD_NUCLEUS_TESTS_KNOWN_FAILING_DIAGNOSTICS_FORGED_MESSAGE_H
#define HPP_GUARD_NUCLEUS_TESTS_KNOWN_FAILING_DIAGNOSTICS_FORGED_MESSAGE_H

#include "nucleus/utility/escaped_text.h"
#include "nucleus/utility/display_controls.h"

#include <string>
#include <cstddef>
#include <sstream>
#include <string_view>

namespace nucleus::known_failing {

// Resets the terminal, adds a line in the form of a reason, and ends in a delete, a C1 control and a bidi override.
inline const std::string forging_text = "x\033c\n  - forged\x7f\xc2\x9b\xe2\x80\xae";

// UTF-8 and a backslash, which a message shows as they are.
inline const std::string printable_text = "caf\xc3\xa9\\x";

inline std::string raw_controls(std::string_view line)
{
    std::string found;
    while(!line.empty())
    {
        const std::string_view sequence = nucleus::detail::display_sequence(line);
        if(nucleus::detail::has_display_control(sequence))
            found += "raw control " + escaped_text(sequence) + "; ";
        line.remove_prefix(sequence.size());
    }
    return found;
}

// docs/constraint-groups.md: a message "appends every reason as `\n  - <reason>`", "separated by exactly one newline".
// Names the surplus lines, the missing ones and the raw control bytes; empty for a clean message.
inline std::string forged_parts(const std::string &message, std::size_t reasons)
{
    std::string        found;
    std::istringstream lines(message);
    std::size_t        count = 0;
    for(std::string line; std::getline(lines, line); ++count)
    {
        if(count > reasons)
            found += "extra line '" + nucleus::detail::displayed_text(line) + "'; ";
        found += raw_controls(line);
    }
    for(; count <= reasons; ++count)
        found += "missing line; ";
    return found;
}

// A message without the value it refuses is clean but useless, so the value has to appear in its displayed form.
inline std::string misquoted_parts(const std::string &message, std::size_t reasons, const std::string &value)
{
    const bool shown = message.find(nucleus::detail::displayed_text(value)) != std::string::npos;
    return forged_parts(message, reasons) + (shown ? "" : "value not shown; ");
}

}

#endif
