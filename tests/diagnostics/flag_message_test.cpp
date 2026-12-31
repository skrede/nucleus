#include "diagnostics/message_row.h"
#include "diagnostics/captured_log.h"

#include "known_failing/load_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/argv/argv_source.h"
#include "nucleus/argv/multispace_argv_source.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/cli_flag.h"

#include "nucleus/keyspace/key_path.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::message_test;

namespace {

bool declares_nothing(const key_path &) { return false; }

template<typename Source>
std::string refusal(Source source)
{
    const load_result result = load_config(known_failing::sealed_space({element("server", anchor::root())}), source_stack{std::move(source)});
    return result ? "" : result.error().message;
}

template<typename Source>
std::string warning(Source source)
{
    captured_log log;
    source.recognize_with(declares_nothing).policy(unknown_key_policy::lenient).log_to(log);
    return source.pull() ? log.only_line() : "";
}

argv_source flag(const std::string &token)
{
    return argv_source(std::vector<std::string>{token});
}

// With a plus sign as the delimiter, a text with dashes stays one segment. The view is that of the space `text`.
multispace_argv_source::space_view addressed(const std::string &token, const std::string &text)
{
    multispace_argv_source source(std::vector<std::string>{token});
    source.register_space(text);
    auto view = source.for_space(text);
    REQUIRE(view);
    view->delimit_with(cli_delimiter::parse("+").value()).recognize_with(declares_nothing);
    return *view;
}

std::string unregistered_space(const std::string &text)
{
    const auto view = multispace_argv_source(std::vector<std::string>{}).for_space(text);
    return view ? "" : view.error().message;
}

}

TEST_CASE("a flag that names no declared key is shown", "[diagnostics][argv]")
{
    check_rows({{"argv: an undeclared flag", [](const std::string &text)
                 { return refusal(flag("--server-" + text + "=a").recognize_with(declares_nothing)); }, 0, reaching::any_text},
                {"argv: an undeclared flag in lenient mode", [](const std::string &text)
                 { return warning(flag("--server-" + text + "=a")); }, 0, reaching::any_text}});
}

TEST_CASE("an argument that is no flag is shown", "[diagnostics][argv]")
{
    check_rows({{"argv: an argument without dashes", [](const std::string &text)
                 { return refusal(flag(text)); }, 0, reaching::any_text},
                {"argv: an argument with an empty flag name", [](const std::string &text)
                 { return refusal(flag("--=" + text)); }, 0, reaching::any_text},
                {"argv: a flag with the separator of a key path", [](const std::string &text)
                 { return refusal(flag("--" + text + "/a")); }, 0, reaching::any_text}});
}

TEST_CASE("a flag for several spaces that names no declared key is shown", "[diagnostics][argv]")
{
    check_rows({{"multispace: an undeclared flag", [](const std::string &text)
                 { return refusal(addressed("--a+" + text + "=b", "a")); }, 0, reaching::any_text},
                {"multispace: an undeclared flag in lenient mode", [](const std::string &text)
                 { return warning(addressed("--a+" + text + "=b", "a")); }, 0, reaching::any_text}});
}

TEST_CASE("a name that addresses no space is shown", "[diagnostics][argv]")
{
    check_rows({{"multispace: a flag for a space that is not registered", [](const std::string &text)
                 { return refusal(addressed("--" + text + "+b=c", "a")); }, 0, reaching::any_text},
                {"multispace: a registered space that a refusal lists", [](const std::string &text)
                 { return refusal(addressed("--a+b=c", text)); }, 0, reaching::any_text},
                {"multispace: a value on the bare name of a space", [](const std::string &text)
                 { return refusal(addressed("--" + text + "=c", text)); }, 0, reaching::any_text},
                {"multispace: a view of a space that is not registered", unregistered_space, 0, reaching::any_text}});
}
