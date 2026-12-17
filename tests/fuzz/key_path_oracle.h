#ifndef HPP_GUARD_NUCLEUS_TESTS_FUZZ_KEY_PATH_ORACLE_H
#define HPP_GUARD_NUCLEUS_TESTS_FUZZ_KEY_PATH_ORACLE_H

#include "nucleus/expected.h"

#include "nucleus/keyspace/key_path.h"

#include <string>
#include <vector>
#include <cstddef>
#include <optional>
#include <algorithm>
#include <string_view>

namespace nucleus::fuzz {

inline std::vector<std::string_view> slash_separated(std::string_view text)
{
    std::vector<std::string_view> segments;
    for(std::size_t end = text.find('/'); end != std::string_view::npos; end = text.find('/'))
    {
        segments.push_back(text.substr(0, end));
        text.remove_prefix(end + 1);
    }
    segments.push_back(text);
    return segments;
}

inline bool grammar_admits_ordinal(std::string_view digits)
{
    constexpr std::string_view largest = "4294967295";
    if(digits.empty() || digits.find_first_not_of("0123456789") != std::string_view::npos)
        return false;
    if(digits.size() > 1 && digits.front() == '0')
        return false;
    return digits.size() < largest.size() || (digits.size() == largest.size() && digits <= largest);
}

inline bool grammar_admits_segment(std::string_view segment)
{
    const std::size_t open = segment.find('[');
    if(open == std::string_view::npos)
        return !segment.empty();
    return open > 0 && segment.back() == ']' && grammar_admits_ordinal(segment.substr(open + 1, segment.size() - open - 2));
}

// Written from the documented grammar and without the parser's own helpers, so the two can disagree.
inline bool grammar_admits(std::string_view text)
{
    const std::vector<std::string_view> segments = slash_separated(text);
    return std::all_of(segments.begin(), segments.end(), grammar_admits_segment);
}

inline std::string rebuilt_segment(const std::string &segment)
{
    if(segment.find('[') == std::string::npos)
        return std::string(key_path::base_name(segment));
    return std::string(key_path::base_name(segment)) + "[" + std::to_string(key_path::ordinal_of(segment)) + "]";
}

inline std::optional<std::string> round_trip_violation(const key_path &path, std::string_view text)
{
    if(path.str() != text)
        return "printing does not restore the text";
    if(path.size() != slash_separated(text).size())
        return "the path has another number of segments than the text";
    const expected<key_path, std::string> again = key_path::parse(path.str());
    if(!again || !(again.value() == path))
        return "reparsing the printed path gives another path";
    if(!(path.parent().child(path.leaf()) == path))
        return "parent and leaf do not rebuild the path";
    for(const std::string &segment : path.segments())
        if(rebuilt_segment(segment) != segment)
            return "base name and ordinal do not rebuild the segment '" + segment + "'";
    return std::nullopt;
}

inline std::optional<std::string> key_path_violation(std::string_view text)
{
    const expected<key_path, std::string> parsed = key_path::parse(text);
    if(static_cast<bool>(parsed) != grammar_admits(text))
        return parsed ? "the parser admits a text the grammar refuses" : "the parser refuses a text the grammar admits";
    if(parsed)
        return round_trip_violation(parsed.value(), text);
    if(parsed.error().empty())
        return "the refusal carries no message";
    return std::nullopt;
}

}

#endif
