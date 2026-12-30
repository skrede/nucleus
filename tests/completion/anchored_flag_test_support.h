#ifndef HPP_GUARD_NUCLEUS_TESTS_COMPLETION_ANCHORED_FLAG_TEST_SUPPORT_H
#define HPP_GUARD_NUCLEUS_TESTS_COMPLETION_ANCHORED_FLAG_TEST_SUPPORT_H

#include "nucleus/config_space.h"

#include "nucleus/completion/completion.h"

#include "nucleus/argv/argv_emitter.h"

#include "nucleus/keyspace/key_path.h"

#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>
#include <cstddef>
#include <sstream>
#include <iterator>
#include <algorithm>

namespace nucleus::anchored_flags {

using flags = std::set<std::string>;

inline key_path path_of(const std::string &text) { return key_path::parse(text).value(); }

// The words of the bash script that name a flag.
inline flags offered(const config_space &space, const std::string &anchored_at)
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

inline flags helped(const config_space &space, const std::string &anchored_at)
{
    std::istringstream lines(space.generate_help("myapp", {}, path_of(anchored_at)));
    flags              found;
    for(std::string line; std::getline(lines, line);)
        if(line.starts_with("  --"))
            found.insert(line.substr(2, line.find(' ', 2) - 2));
    return found;
}

inline flags listed(const config_space &space, const std::string &anchored_at)
{
    const auto text = argv::render_template(space, {}, path_of(anchored_at));
    REQUIRE(text);
    std::istringstream lines(*text);
    flags              found;
    for(std::string line; std::getline(lines, line);)
        found.insert(line.substr(0, line.find('=')));
    return found;
}

inline flags without_slots(const flags &from)
{
    flags plain;
    std::ranges::copy_if(from, std::inserter(plain, plain.end()), [](const std::string &flag)
                         { return flag.find('*') == std::string::npos; });
    return plain;
}

}

#endif
