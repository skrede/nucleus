#include "diagnostics/message_row.h"
#include "diagnostics/merge_refusal_test_support.h"

#include "argv/plain_ordinal_test_support.h"

#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <utility>

using namespace nucleus;
using namespace nucleus::message_test;

namespace {

// Node space unites the routes of a server by their `id`.
std::string united(values content)
{
    return refusal(node_space(), {}, runtime_layer(std::move(content)));
}

std::string replaced(values content)
{
    return refusal(plain_ordinal_test::ordinal_space(merge_mode::replace_by_key), {}, runtime_layer(std::move(content)));
}

std::string from_flags(values content)
{
    return refusal(node_space(), {}, runtime_layer({}), flag_layer(std::move(content)));
}

}

TEST_CASE("a merge shows the identifier it refuses", "[diagnostics]")
{
    check_rows({{"keyed merge: an identifier twice in one layer that replaces", [](const std::string &text)
                 { return replaced({{"server/route[0]/id", text}, {"server/route[1]/id", text}}); }, 0, reaching::any_text},
                {"keyed merge: an identifier twice in one layer that unites", [](const std::string &text)
                 { return united({{"server/route[0]/id", text}, {"server/route[1]/id", text}}); }, 0, reaching::any_text},
                {"keyed merge: an identifier in two layers", [](const std::string &text)
                 { return refusal(node_space(), {}, runtime_layer({{"server/route[0]/id", text}}), runtime_layer({{"server/route[0]/id", text}})); }, 0, reaching::any_text},
                {"keyed merge: an identifier that an instance gives and inherits", [](const std::string &text)
                 { return united({{"server/route[0]/id", text}, {"server[0]/route[0]/id", text}}); }, 0, reaching::any_text}});
}

TEST_CASE("a merge shows the instance that it refuses", "[diagnostics]")
{
    check_rows({{"keyed merge: an empty identifier", [](const std::string &text)
                 { return united({{"server/" + text + "/route[0]/id", ""}}); }, 0, reaching::any_text},
                {"keyed merge: a field with and without its instance", [](const std::string &text)
                 { return united({{"server/" + text + "/node[0]/port", "1"}, {"server/node[0]/port", "2"}}); }, 0, reaching::any_text}});
}

TEST_CASE("a flat group shows the entry that it refuses", "[diagnostics]")
{
    check_rows({{"flat group: entries in two forms", [](const std::string &text)
                 { return united({{"server/" + text + "/route[0]/id", "a"}, {"server/" + text + "/route/id", "b"}}); }, 0, reaching::any_text},
                {"flat group: a second instance from a source that holds one", [](const std::string &text)
                 { return from_flags({{"server/" + text + "/route/id", "a"}, {"server/" + text + "/route/id", "b"}}); }, 0, reaching::any_text},
                {"flat group: a field before the first identifier", [](const std::string &text)
                 { return replaced({{"server/" + text + "/route/port", "1"}, {"server/" + text + "/route/id", "a"}, {"server/" + text + "/route/id", "b"}}); }, 0, reaching::any_text},
                {"flat group: a field twice in one instance", [](const std::string &text)
                 { return replaced({{"server/" + text + "/route/id", "a"}, {"server/" + text + "/route/port", "1"}, {"server/" + text + "/route/port", "2"}}); }, 0, reaching::any_text}});
}
