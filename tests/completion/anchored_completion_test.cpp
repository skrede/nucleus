#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/config_space.h"

#include "nucleus/completion/completion.h"

#include "nucleus/argv/argv_source.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/keyspace/key_path.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <sstream>
#include <utility>
#include <iterator>
#include <algorithm>
#include <string_view>

using namespace nucleus;

namespace {

using flags = std::set<std::string>;

key_path path_of(const std::string &text) { return key_path::parse(text).value(); }

// cluster / {mode, node[] / {port, tag[], box / v, way[] / via}, server (keyed by name) / {host, link[] / to}}
config_space cluster_space()
{
    const anchor cluster = anchor::keyspace("cluster");
    const anchor node    = anchor::keyspace("cluster/node");
    const anchor server  = anchor::keyspace("cluster/server");
    return known_failing::sealed_space({element("cluster", anchor::root()), element("mode", cluster), repeated_element("node", cluster), element("port", node), element("box", node),
                                        element("v", anchor::keyspace("cluster/node/box")), repeated_element("way", node), repeated_element("tag", node), element("via", anchor::keyspace("cluster/node/way")),
                                        element("server", cluster), primary_key_element("name", server), element("host", server), repeated_element("link", server),
                                        element("to", anchor::keyspace("cluster/server/link"))});
}

// The words of the bash script that name a flag.
flags offered(const config_space &space, const std::string &anchored_at)
{
    const auto script = space.generate_completion(shell::bash, "myapp", {}, path_of(anchored_at));
    REQUIRE(script);
    const std::string opening = "local flags='";
    const std::size_t at      = script->find(opening) + opening.size();
    REQUIRE(at >= opening.size());
    std::istringstream words(script->substr(at, script->find('\'', at) - at));
    flags              found;
    for(std::string word; words >> word;)
        found.insert(word);
    return found;
}

flags helped(const config_space &space, const std::string &anchored_at)
{
    std::istringstream lines(space.generate_help("myapp", {}, path_of(anchored_at)));
    flags              found;
    for(std::string line; std::getline(lines, line);)
        if(line.starts_with("  --"))
            found.insert(line.substr(2, line.find(' ', 2) - 2));
    return found;
}

flags without_slots(const flags &from)
{
    flags plain;
    std::ranges::copy_if(from, std::inserter(plain, plain.end()), [](const std::string &flag)
                         { return flag.find('*') == std::string::npos; });
    return plain;
}

// Completion lists the name of a container as a flag too, which no source takes a value for.
bool names_a_container(const std::string &flag)
{
    const std::string last = flag.substr(flag.rfind('-') + 1);
    return std::ranges::any_of(std::vector<std::string>{"node", "box", "way", "server", "link"}, [&last](const std::string &each)
                               { return each == last; });
}

// Whether the flag leaves out no ordinal of a container that it crosses.
bool addresses_an_instance(std::string flag, const std::string &anchored_at)
{
    for(std::size_t slot = flag.find('*'); slot != std::string::npos; slot = flag.find('*'))
        flag[slot] = '0';
    const std::string path = anchored_at + "-" + flag.substr(2);
    for(const std::string_view container : {"node", "way", "link"})
        for(std::size_t at = path.find(container); at != std::string::npos; at = path.find(container, at + 1))
            if(const std::string rest = path.substr(at + container.size()); !rest.empty() && !rest.starts_with("[0]") && !rest.starts_with("-0"))
                return false;
    return true;
}

load_result with_flag(const config_space &space, const std::string &anchored_at, std::string flag)
{
    std::ranges::replace(flag, '*', '0');
    const bool  by_ordinal = anchored_at.find("server[0]") != std::string::npos;
    argv_source source({flag + "=a"});
    source.anchor_at(path_of(anchored_at)).recognize_with(recognizer_of(space));
    const std::string                                      server = by_ordinal ? "cluster/server[0]/" : "cluster/server/a/";
    const std::vector<std::pair<std::string, std::string>> base{{"cluster/node[0]/port", "1"}, {"cluster/node[0]/box/v", "1"}, {"cluster/node[0]/way[0]/via", "1"}, {server + "host", "1"}, {server + "link[0]/to", "1"}};
    return load_config(space, source_stack{runtime_source(base), std::move(source)}, {});
}

}

TEST_CASE("an anchor that leaves an ordinal out above its last segment has no flags", "[completion][anchor]")
{
    const config_space space = cluster_space();
    for(const std::string anchored_at : {"cluster/node/way", "cluster/node/way[1]", "cluster/node/box"})
    {
        CAPTURE(anchored_at);
        CHECK(offered(space, anchored_at).empty());
        CHECK(helped(space, anchored_at).empty());
        const auto zsh = space.generate_completion(shell::zsh, "myapp", {}, path_of(anchored_at));
        REQUIRE(zsh);
        CHECK(zsh->find("--v") == std::string::npos);
    }
}

TEST_CASE("an anchor that holds every ordinal above its last segment has its flags", "[completion][anchor]")
{
    const config_space space = cluster_space();
    CHECK(offered(space, "cluster/node[0]/way") == flags{"--via", "--*-via"});
    CHECK(offered(space, "cluster/node[0]/way[1]") == flags{"--via"});
    CHECK(offered(space, "cluster/node[0]/box") == flags{"--v"});
    CHECK(helped(space, "cluster/node[0]/box") == flags{"--v"});
}

TEST_CASE("the container with the primary key takes an ordinal in an anchor", "[completion][anchor]")
{
    const config_space space = cluster_space();
    for(const std::string below : {"", "/link"})
    {
        CAPTURE(below);
        CHECK_FALSE(offered(space, "cluster/server[0]" + below).empty());
        CHECK(offered(space, "cluster/server[0]" + below) == offered(space, "cluster/server" + below));
        CHECK(helped(space, "cluster/server[0]" + below) == helped(space, "cluster/server" + below));
        const auto by_ordinal = space.generate_completion(shell::zsh, "myapp", {}, path_of("cluster/server[0]" + below));
        const auto selected   = space.generate_completion(shell::zsh, "myapp", {}, path_of("cluster/server" + below));
        REQUIRE(by_ordinal);
        REQUIRE(selected);
        CHECK(*by_ordinal == *selected);
    }
}

TEST_CASE("an ordinal on any other element of an anchor is refused for both shells", "[completion][anchor]")
{
    const config_space space = cluster_space();
    for(const shell which : {shell::bash, shell::zsh})
        for(const auto &[anchored_at, named] : {std::pair<std::string, std::string>{"cluster[0]", "cluster"}, {"cluster/node[0]/box[0]", "cluster/node/box"}, {"cluster/node[0]/tag[0]", "cluster/node/tag"}})
        {
            const auto refused = space.generate_completion(which, "myapp", {}, path_of(anchored_at));
            REQUIRE_FALSE(refused);
            CHECK(refused.error().code == errc::malformed_source);
            CHECK(refused.error().message == nucleus::format("completion anchor '{}' carries an ordinal on '{}', which is neither a repeated container nor the one with the primary key", anchored_at, named));
        }
}

TEST_CASE("an argv source takes each flag that is offered beneath its anchor", "[completion][anchor]")
{
    const config_space space = cluster_space();
    for(const std::string anchored_at : {"cluster", "cluster/node", "cluster/node[0]", "cluster/node[0]/box", "cluster/node[0]/way", "cluster/node[0]/way[0]", "cluster/server", "cluster/server/link",
                                         "cluster/server/link[0]", "cluster/server[0]", "cluster/server[0]/link", "cluster/server[0]/link[0]"})
    {
        const flags found = offered(space, anchored_at);
        CHECK(helped(space, anchored_at) == without_slots(found));
        std::size_t taken = 0;
        for(const std::string &flag : found)
            if(!names_a_container(flag) && addresses_an_instance(flag, anchored_at))
            {
                CAPTURE(anchored_at, flag);
                CHECK(known_failing::outcome_with_reason(with_flag(space, anchored_at, flag)).starts_with("loaded "));
                ++taken;
            }
        CHECK(taken > 0);
    }
}
