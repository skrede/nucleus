#include "nucleus/resolve/stated_keys.h"
#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/strain_ledger.h"
#include "nucleus/resolve/displaced_values.h"
#include "nucleus/resolve/strain_layer_rules.h"

#include "nucleus/strain_scope.h"

#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/provenance.h"

#include "nucleus/config_source/inherit_declaration.h"

#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>
#include <vector>
#include <cstddef>

using namespace nucleus;

namespace {

using ranks = std::set<std::size_t>;

ranks wide_ranks(const strain_layer_rules &rules, const std::string &container, const std::string &key)
{
    const key_path         at       = key_path::parse(container).value();
    const key_path         identity = at.child("name");
    const std::string      path     = identity.str();
    const strain_ledger    ledger;
    const stated_keys      stated(keyspace{}, provenance{}, displaced_values{}, identity);
    const sliced_container sliced{at, path, ledger, stated, strain_scope_policy::space_open_container_closed};
    return rules.scope_of(sliced, key, 0).wide_ranks;
}

}

// The scope is asked for once per instance, and a scan of all re-openings there allocates nothing, so no count of allocations shows
// it. With the dispositions gone after the one pass, a scan finds nothing.
TEST_CASE("an instance finds its wide re-openings without a scan of all", "[schema][strain][reopen][cost]")
{
    const provenance                origins;
    std::vector<ranked_disposition> dispositions{{{"cluster/server", "a", extend_strength::wide}, 1},
                                                 {{"cluster/server", "a", extend_strength::narrow}, 2},
                                                 {{"cluster/server", "a", extend_strength::wide}, 3},
                                                 {{"cluster/server", "b", extend_strength::wide}, 2},
                                                 {{"cluster/server", "c", extend_strength::narrow}, 1},
                                                 {{"cluster/node", "a", extend_strength::wide}, 4}};
    strain_layer_rules              rules(origins, dispositions);
    rules.open();
    dispositions.clear();
    CHECK(wide_ranks(rules, "cluster/server", "a") == ranks{1, 3});
    CHECK(wide_ranks(rules, "cluster/server", "b") == ranks{2});
    CHECK(wide_ranks(rules, "cluster/server", "c") == ranks{});
    CHECK(wide_ranks(rules, "cluster/server", "d") == ranks{});
}
