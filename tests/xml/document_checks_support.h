#ifndef HPP_GUARD_NUCLEUS_TESTS_XML_DOCUMENT_CHECKS_SUPPORT_H
#define HPP_GUARD_NUCLEUS_TESTS_XML_DOCUMENT_CHECKS_SUPPORT_H

#include "known_failing/load_test_support.h"
#include "known_failing/document_test_support.h"

#include "known_failing/xml/entry_points.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/utility/escaped_text.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace nucleus::document_checks_test {

inline const std::string server_text = "<server><host>a</host></server>";

// The bytes of the given units, UTF-16 or UTF-32 by their type.
template<typename Unit>
std::string encoded(const std::basic_string<Unit> &units, bool big_endian)
{
    std::string bytes;
    for(const Unit unit : units)
        for(std::size_t i = 0; i < sizeof(Unit); ++i)
        {
            const std::size_t shift = 8 * (big_endian ? sizeof(Unit) - 1 - i : i);
            bytes.push_back(static_cast<char>((static_cast<std::uint32_t>(unit) >> shift) & 0xFFU));
        }
    return bytes;
}

inline std::string byte(std::uint8_t value)
{
    return std::string(1, static_cast<char>(value));
}

inline std::string declared(std::string_view encoding, const std::string &text)
{
    return "<?xml version=\"1.0\" encoding=\"" + std::string(encoding) + "\"?>\n" + text;
}

inline std::string server_with(const std::string &host)
{
    return "<server><host>" + host + "</host></server>";
}

inline config_space server_space()
{
    return known_failing::sealed_space({element("server", anchor::root()), element("host", anchor::keyspace("server"))});
}

inline void check_refusal(const load_result &result, const std::string &message_end)
{
    CAPTURE(message_end, escaped_text(known_failing::outcome_with_reason(result)));
    CHECK_FALSE(result);
    if(result)
        return;
    CHECK(result.error().code == errc::malformed_source);
    CHECK(result.error().message.ends_with(message_end));
}

inline void check_refused(const std::string &text, const std::string &message_end)
{
    CAPTURE(escaped_text(text));
    check_refusal(known_failing::load_document(server_space(), text), message_end);
    check_refusal(known_failing::load_file(server_space(), text), message_end);
}

inline void check_loaded(const std::string &text, const std::string &host = "a")
{
    CAPTURE(escaped_text(text));
    CHECK(known_failing::outcomes(server_space(), text) == std::vector<std::string>(2, "loaded server/host=" + escaped_text(host)));
}

}

#endif
