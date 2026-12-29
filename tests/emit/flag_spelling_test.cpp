#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/env/env_emitter.h"

#include "nucleus/argv/cli_surface.h"
#include "nucleus/argv/argv_emitter.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/cli_flag.h"

#include "nucleus/keyspace/key_path.h"

#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>
#include <vector>
#include <cstddef>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using rendering = expected<std::string, error>;

config holding(const std::string &key) { return config::from_values({{key, "1"}}).value(); }

rendering flag_for(const std::string &key, const std::string &delimiter = "-", const std::string &space_name = {})
{
    return argv::render_document(holding(key), cli_delimiter::parse(delimiter).value(), {}, space_name);
}

std::string refusal_of(const rendering &rendered)
{
    REQUIRE_FALSE(rendered);
    CHECK(rendered.error().code == errc::malformed_source);
    return rendered.error().message;
}

std::string numeric_refusal(const std::string &key, const std::string &segment)
{
    return "argv render: key '" + key + "' has the segment '" + segment + "' of digits only, which a flag reads as an ordinal";
}

std::string misread_refusal(const std::string &key, const std::string &setting)
{
    return "argv render: the flag of key '" + key + "' does not read back as that key with " + setting;
}

struct small_key
{
    std::string text;
    config      held;
};

std::vector<std::string> small_segments()
{
    const std::string        alphabet = "a-_.2";
    std::vector<std::string> segments;
    for(const char first : alphabet)
    {
        segments.emplace_back(1, first);
        for(const char second : alphabet)
            segments.push_back({first, second});
    }
    return segments;
}

// All keys of one and two small segments, each segment with the ordinal 2 and without, and each pair of segments
// around a segment `2`, which spells the ordinal of the first one.
std::vector<small_key> small_keys()
{
    const std::vector<std::string> segments = small_segments();
    std::vector<small_key>         keys;
    for(const std::string &first : segments)
    {
        for(const std::string &second : segments)
        {
            const std::string between = nucleus::format("{}/2/{}", first, second);
            keys.push_back({between, holding(between)});
        }
        for(const std::string &head : {first, first + "[2]"})
        {
            keys.push_back({head, holding(head)});
            for(const std::string &second : segments)
                for(const std::string &key : {nucleus::format("{}/{}", head, second), nucleus::format("{}/{}[2]", head, second)})
                    keys.push_back({key, holding(key)});
        }
    }
    return keys;
}

// The ordinal of a container is a piece of its own in the flag, that of a list element stays in its bracket.
std::string read_form(std::string key)
{
    const std::size_t bracket = key.find("[2]/");
    return bracket == std::string::npos ? key : key.replace(bracket, 3, "/2");
}

struct tally
{
    std::size_t rendered;
    std::size_t repeated;
    std::size_t misread;
};

void count_flags(const std::vector<small_key> &keys, const cli_delimiter &delimiter, const std::string &space_name, tally &counts)
{
    std::set<std::string> flags;
    for(const small_key &key : keys)
    {
        const rendering line = argv::render_document(key.held, delimiter, {}, space_name);
        if(!line)
            continue;
        const std::string flag = line->substr(0, line->size() - 1);
        const auto        read = normalize_arg(flag, delimiter);
        ++counts.rendered;
        counts.repeated += flags.insert(flag).second ? 0U : 1U;
        counts.misread += read && read->key.str() == (space_name.empty() ? "" : space_name + "/") + read_form(key.text) ? 0U : 1U;
    }
}

}

TEST_CASE("a key with a segment of digits only has no flag", "[emit][argv]")
{
    CHECK(refusal_of(flag_for("server/2/port")) == numeric_refusal("server/2/port", "2"));
    CHECK(refusal_of(flag_for("cluster/node/1/port")) == numeric_refusal("cluster/node/1/port", "1"));
    CHECK(refusal_of(flag_for("server/2[0]/port")) == numeric_refusal("server/2[0]/port", "2"));
    CHECK(refusal_of(flag_for("server/02")) == numeric_refusal("server/02", "02"));
    CHECK(flag_for("server[2]/port") == "--server-2-port=1\n");
    CHECK(flag_for("s2/port") == "--s2-port=1\n");
    CHECK(flag_for("2a/port") == "--2a-port=1\n");
    CHECK(env::render_document(holding("server/2/port")) == "server/2/port=1\n");
}

TEST_CASE("a key whose flag splits at another place has none", "[emit][argv]")
{
    CHECK(refusal_of(flag_for("a-/b", "--")) == misread_refusal("a-/b", "the delimiter '--'"));
    CHECK(refusal_of(flag_for("a./b", "..")) == misread_refusal("a./b", "the delimiter '..'"));
    CHECK(refusal_of(flag_for("a-b/c")) == "argv render: key 'a-b/c' contains delimiter '-' inside segment 'a-b'");
    CHECK(flag_for("a/-b", "--") == "--a---b=1\n");
    CHECK(normalize_arg("--a---b=1", cli_delimiter::parse("--").value()).value().key.str() == "a/-b");
    CHECK(flag_for("a-b/c", "--") == "--a-b--c=1\n");
    CHECK(flag_for("a/b-c", "--") == "--a--b-c=1\n");
    CHECK(flag_for("a-/b", "_") == "--a-_b=1\n");
}

TEST_CASE("a space name that does not read back leaves no key a flag", "[emit][argv]")
{
    for(const std::string key : {"a", "a/b", "node[0]/port"})
    {
        CHECK(refusal_of(flag_for(key, ".", "x.")) == misread_refusal(key, "the delimiter '.' and the space name 'x.'"));
        CHECK(refusal_of(flag_for(key, "-", "a-b")) == misread_refusal(key, "the delimiter '-' and the space name 'a-b'"));
        CHECK(refusal_of(flag_for(key, "-", "a/b")) == misread_refusal(key, "the delimiter '-' and the space name 'a/b'"));
        CHECK(flag_for(key, "-", "x."));
    }
}

TEST_CASE("the template refuses the flags that the document refuses", "[emit][argv]")
{
    const config_space space = sealed_space({element("a-", anchor::root()), element("b", anchor::keyspace("a-"))});
    CHECK(refusal_of(argv::render_template(space, cli_delimiter::parse("--").value())) == misread_refusal("a-/b", "the delimiter '--'"));
    CHECK(argv::render_template(space, cli_delimiter::parse("_").value()) == "--a-_b=\n");
}

TEST_CASE("each flag names one key and reads back as it", "[emit][argv][matrix]")
{
    const std::vector<small_key> keys = small_keys();
    for(const std::string delimiter : {"-", "--", "_", "..", "/"})
    {
        CAPTURE(delimiter);
        tally counts{0, 0, 0};
        for(const std::string space_name : {"", "a", "-", "x."})
            count_flags(keys, cli_delimiter::parse(delimiter).value(), space_name, counts);
        CHECK(counts.rendered > 0);
        CHECK(counts.repeated == 0);
        CHECK(counts.misread == 0);
    }
}
