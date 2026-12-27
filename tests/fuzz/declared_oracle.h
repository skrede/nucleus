#ifndef HPP_GUARD_NUCLEUS_TESTS_FUZZ_DECLARED_ORACLE_H
#define HPP_GUARD_NUCLEUS_TESTS_FUZZ_DECLARED_ORACLE_H

#include "fuzz/xml_case.h"
#include "fuzz/scanned_document.h"

#include "nucleus/capability.h"
#include "nucleus/config_space.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/keyspace/entry.h"

#include "nucleus/schema/projection.h"

#include "nucleus/utility/escaped_text.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/config_source.h"

#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <optional>
#include <algorithm>
#include <functional>
#include <string_view>

namespace nucleus::fuzz {

struct read_value
{
    scanned_value value;
    // An element that holds nothing. For a container it is no value, and several instances may report it.
    bool mark;
};

// Keeps a copy of what the reader hands to the load, since the load shows only the value that won.
struct watched_source
{
    xml_source                                      source;
    std::reference_wrapper<std::vector<read_value>> seen;

    static capability_descriptor capabilities() { return xml_source::capabilities(); }

    void apply_projection(const schema_projection &projection) { source.apply_projection(projection); }

    config_source_result pull()
    {
        config_source_result pulled = source.pull();
        if(pulled)
            for(const keyspace_entry &entry : pulled->entries)
                seen.get().push_back({{entry.path, std::string(entry.value.text())}, entry.value.is_empty_element()});
        return pulled;
    }
};

inline std::string without_ordinals(std::string_view path)
{
    std::string plain;
    for(std::size_t start = path.find('['); start != std::string_view::npos; start = path.find('['))
    {
        plain += path.substr(0, start);
        path.remove_prefix(std::min(path.find(']', start), path.size() - 1) + 1);
    }
    return plain.append(path);
}

// `tag` is the one repeated leaf of the declared spaces. Its values share a path, since the fold assigns their ordinals.
inline std::optional<std::string> declared_violation(const xml_scan &seen, const std::vector<read_value> &read)
{
    std::set<std::string>      paths;
    std::vector<scanned_value> plain;
    for(const read_value &one : read)
    {
        if(!one.mark && !one.value.path.ends_with("/tag") && !paths.insert(one.value.path).second)
            return "'" + escaped_text(one.value.path) + "' was read twice under the schema";
        plain.push_back({without_ordinals(one.value.path), one.value.text});
    }
    return difference(seen.values, plain);
}

inline std::string_view keyed_container(const xml_case &at)
{
    return at.keyed_root ? "server" : "cluster/server";
}

inline std::optional<std::string> schema_violation(std::string_view document, const xml_scan &seen, const xml_case &at)
{
    std::vector<read_value> read;
    if(const load_result again = load_config(space_of(at), source_stack{watched_source{source_of(document, at), read}}, options_of(at)); !again)
        return "a second load was refused: " + outcome(again);
    return declared_violation(seen, read);
}

}

#endif
