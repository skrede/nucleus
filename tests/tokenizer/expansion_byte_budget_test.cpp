#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/tokenizer/tokenizer.h"
#include "nucleus/tokenizer/tree_tokenizer.h"
#include "nucleus/tokenizer/tokenizer_builder.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <string_view>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using entries = std::vector<std::pair<std::string, std::string>>;
using layers  = std::vector<entries>;

const std::string thousand(1000, 'x');

// A number gives a text of that size, the name `further` a text that holds another token.
token_result text_of(std::string_view name, const std::string &further)
{
    if(name == "further")
        return "pre" + further;
    return std::string(std::stoul(std::string(name)), 'x');
}

tokenizer first_pass()
{
    tokenizer_builder builder("text");
    builder.set_wildcard([](std::string_view name)
                         { return text_of(name, "${text.400}"); });
    return std::move(builder).build();
}

config_space space_with_hosts()
{
    config_space_builder builder;
    REQUIRE(builder.install_tokenizer(first_pass()));
    REQUIRE(builder.install_tree_tokenizer(tree_tokenizer("tree", [](const tree_access &access)
                                                          { return text_of(access.field_name, "${tree.400}"); })));
    return builder_result_test::built(builder);
}

config_space servers()
{
    const anchor below_server = anchor::keyspace("cluster/server");
    return sealed_space({element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", below_server),
                         element("port", below_server), unique_element("user", below_server)});
}

load_result load_layers(const config_space &space, const layers &content, const load_options &options)
{
    source_stack stack;
    for(const entries &each : content)
        stack.push_back(source_handle(runtime_source(each)));
    return load_config(space, stack, options);
}

void check_refused(const load_result &result, const std::string &reason)
{
    INFO(outcome(result).substr(0, 200));
    CHECK_FALSE(result);
    if(result)
        return;
    CHECK(result.error().code == errc::unresolved_token);
    CHECK(result.error().message.find(reason) != std::string::npos);
}

// Loads at the limit and is refused one byte below it.
void check_limit(const config_space &space, const layers &content, std::size_t limit, load_options options = {})
{
    CAPTURE(content.back().back().second.substr(0, 60), limit);
    options.expansion_byte_budget = limit;
    CHECK(outcome_with_reason(load_layers(space, content, options)).starts_with("loaded"));
    options.expansion_byte_budget = limit - 1;
    check_refused(load_layers(space, content, options), "expansion byte budget (" + std::to_string(limit - 1) + ") exceeded");
}

}

TEST_CASE("a substitution counts its output each time it is spliced", "[tokenizer][byte-budget]")
{
    const config_space space = space_with_hosts();
    check_limit(space, {{{"a/seed", thousand}, {"a/b", "${abs:a/seed}"}, {"a/c", "${abs:a/b}"}, {"a/d", "${abs:a/c}"}}}, 3000);
    check_limit(space, {{{"a/seed", thousand}, {"a/v", "${abs:a/seed}-${rel:seed}"}}}, 2000);
    check_limit(space, {{{"a/v", "${text.1000}"}}}, 1000);
    check_limit(space, {{{"a/v", "${tree.1000}"}}}, 1000);
    check_limit(space, {{{"a/v", "${string.replace(value=" + std::string(250, 'a') + ",from=a,to=bbbb)}"}}}, 1000);
}

TEST_CASE("both token passes draw on one byte count", "[tokenizer][byte-budget]")
{
    check_limit(space_with_hosts(), {{{"a/seed", std::string(500, 'y')}, {"a/v", "${text.1000}"}, {"a/w", "${abs:a/seed}"}}}, 1500);
}

TEST_CASE("a host text that holds a further token counts itself and what that token gives", "[tokenizer][byte-budget]")
{
    const config_space space = space_with_hosts();
    check_limit(space, {{{"a/v", "${text.further}"}}}, std::string_view("pre${text.400}").size() + 400);
    check_limit(space, {{{"a/v", "${tree.further}"}}}, std::string_view("pre${tree.400}").size() + 400);
}

TEST_CASE("text that no substitution gives is not counted", "[tokenizer][byte-budget]")
{
    const load_options smallest{.expansion_byte_budget = 1};
    const auto         loaded = [&](const std::string &value)
    { return outcome(load_layers(space_with_hosts(), {{{"a/v", value}}}, smallest)); };
    CHECK(loaded(thousand) == "loaded a/v=" + thousand);
    CHECK(loaded(thousand + "${text.1}") == "loaded a/v=" + thousand + "x");
    CHECK(loaded("${abs:a/none ?? \"" + thousand + "\"}") == "loaded a/v=" + thousand);
}

TEST_CASE("a fallback does not hide the byte budget", "[tokenizer][byte-budget][fallback]")
{
    check_limit(space_with_hosts(), {{{"a/seed", thousand}, {"a/v", R"(${abs:a/seed ?? "f"})"}}}, 1000);
    check_limit(space_with_hosts(), {{{"a/v", R"(${tree.1000 ?? "f"})"}}}, 1000);
}

TEST_CASE("each of the two budgets reports itself", "[tokenizer][byte-budget]")
{
    const layers content{{{"a/seed", thousand}, {"a/v", "${abs:a/seed}${abs:a/seed}"}}};
    check_refused(load_layers(space_with_hosts(), content, {.expansion_budget = 1, .expansion_byte_budget = 2000}), "substitution budget (1) exceeded");
    check_limit(space_with_hosts(), content, 2000, {.expansion_budget = 2});
}

TEST_CASE("without a configured ceiling a load may produce 64 MiB", "[tokenizer][byte-budget]")
{
    std::string references;
    for(std::size_t left = 65; left != 0; --left)
        references += "${abs:a/seed}";
    const layers content{{{"a/seed", std::string(std::size_t{1} << 20, 'x')}, {"a/v", references}}};
    check_refused(load_layers(space_with_hosts(), content, {}), "expansion byte budget (67108864) exceeded");
}

TEST_CASE("a name given by a token counts for its comparison and again for its value", "[tokenizer][byte-budget][key]")
{
    const load_options selected{.selection = thousand};
    const entries      lower{{"cluster/server/" + thousand + "/port", thousand}};
    check_limit(servers(), {lower, {{"cluster/server/name", "${rel:port}"}}}, 2000, selected);

    load_options smallest          = selected;
    smallest.expansion_byte_budget = 1;
    CHECK(outcome(load_layers(servers(), {lower, {{"cluster/server/name", thousand}}}, smallest)).starts_with("loaded"));
}

TEST_CASE("a name that a path gives by a token cannot pass either budget", "[tokenizer][byte-budget][key]")
{
    const layers content{{{"cluster/server/${rel:port}/port", thousand}}};
    check_limit(servers(), content, 1000);

    const layers two{{{"cluster/server/${rel:port}/port", "p"}, {"cluster/server/${rel:port}/user", "${rel:port}"}}};
    CHECK(outcome(load_layers(servers(), two, {.expansion_budget = 2})).starts_with("loaded"));
    check_refused(load_layers(servers(), two, {.expansion_budget = 1}), "substitution budget (1) exceeded");
}

TEST_CASE("the references of an instance that is not selected do not count toward the byte budget of the load", "[tokenizer][byte-budget][unique]")
{
    const layers content{{{"cluster/server/a/port", "1"}, {"cluster/server/a/user", "${rel:port}"}, {"cluster/server/b/port", thousand}, {"cluster/server/b/user", "${rel:port}"}}};
    CHECK(outcome(load_layers(servers(), content, {.selection = "a", .expansion_byte_budget = 1})) == "loaded cluster/server/port=1 cluster/server/user=1");
}

TEST_CASE("the comparison of unique values stops at the configured byte ceiling", "[tokenizer][byte-budget][unique]")
{
    const layers content{{{"cluster/server/a/user", thousand}, {"cluster/server/b/port", thousand}, {"cluster/server/b/user", "${rel:port}"}}};
    CHECK(outcome(load_layers(servers(), content, {.selection = "a", .expansion_byte_budget = 1000})) == "layering_violation");
    CHECK(outcome(load_layers(servers(), content, {.selection = "a", .expansion_byte_budget = 999})) == "loaded cluster/server/user=" + thousand);
}
