#include "diagnostics/message_row.h"
#include "diagnostics/merge_refusal_test_support.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <utility>

using namespace nucleus;
using namespace nucleus::message_test;

namespace {

std::string refused(values content)
{
    return refusal(node_space(), {}, runtime_layer(std::move(content)));
}

std::string from_flags(values content)
{
    return refusal(node_space(), {}, runtime_layer({}), flag_layer(std::move(content)));
}

}

TEST_CASE("an ordinal in a wrong place is shown with its path", "[diagnostics]")
{
    check_rows({{"ordinal: an index on a plain element", [](const std::string &text)
                 { return refused({{"server/" + text + "/host[0]", "a"}}); }, 1, reaching::any_text},
                {"ordinal: an instance named by its key and by ordinal", [](const std::string &text)
                 { return refused({{"server[0]/" + text + "/host", "a"}}); }, 1, reaching::any_text},
                {"ordinal: an instance named another way than the first", [](const std::string &text)
                 { return refused({{"server/" + text + "/host", "a"}, {"server[0]/host", "b"}}); }, 1, reaching::any_text}});
}

TEST_CASE("an ordinal out of its range is shown with its path", "[diagnostics]")
{
    check_rows({{"ordinal: above the maximum", [](const std::string &text)
                 { return refused({{"server/" + text + "/node/99999999999999999999/port", "1"}}); }, 0, reaching::any_text},
                {"ordinal: a leading zero", [](const std::string &text)
                 { return refused({{"server/" + text + "/node/00/port", "1"}}); }, 0, reaching::any_text},
                {"ordinal: an override of an instance that no layer holds", [](const std::string &text)
                 { return refusal(node_space(), {}, runtime_layer({{"server/" + text + "/host", "a"}}), flag_layer({{"server/" + text + "/node/7/port", "1"}})); }, 0, reaching::any_text}});
}

TEST_CASE("a list or container without its ordinal is shown", "[diagnostics]")
{
    check_rows({{"list: entries in two forms", [](const std::string &text)
                 { return refused({{"server/" + text + "/tag[0]", "a"}, {"server/" + text + "/tag", "b"}}); }, 0, reaching::any_text},
                {"list: two values from a source that holds one", [](const std::string &text)
                 { return from_flags({{"server/" + text + "/tag", "a"}, {"server/" + text + "/tag", "b"}}); }, 0, reaching::any_text},
                {"list: a repeated container without an instance", [](const std::string &text)
                 { return refused({{"server/" + text + "/node/port", "1"}}); }, 0, reaching::any_text}});
}
