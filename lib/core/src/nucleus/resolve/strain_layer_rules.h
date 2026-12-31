#ifndef HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_LAYER_RULES_H
#define HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_LAYER_RULES_H

#include "nucleus/resolve/stated_keys.h"
#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/strain_ledger.h"
#include "nucleus/resolve/strain_scope_bounds.h"

#include "nucleus/error.h"
#include "nucleus/expected.h"
#include "nucleus/strain_scope.h"

#include "nucleus/detail/message_format.h"

#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/provenance.h"

#include "nucleus/config_source/inherit_declaration.h"

#include <map>
#include <set>
#include <limits>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <string_view>

namespace nucleus {

struct sliced_container
{
    const key_path      &container;
    std::string_view     identity_path;
    const strain_ledger &ledger;
    const stated_keys   &stated;
    strain_scope_policy  policy;
};

class strain_layer_rules
{
    // The ranks of the wide re-openings, by container and key. A narrow one leaves its entry empty.
    using disposition_index = std::map<std::pair<std::string, std::string>, std::set<std::size_t>>;

public:
    strain_layer_rules(const provenance &prov, const std::vector<ranked_disposition> &dispositions)
            : m_provenance(prov)
            , m_dispositions(dispositions)
            , m_disposed()
    {
    }

    // Once per load, since every instance asks for its re-openings.
    void open()
    {
        m_disposed.clear();
        for(const auto &[d, rank] : m_dispositions)
        {
            std::set<std::size_t> &wide = m_disposed[{d.container_path, d.key_value}];
            if(d.strength == extend_strength::wide)
                wide.insert(rank);
        }
    }

    strain_scope_bounds scope_of(const sliced_container &sliced, const std::string &chosen, std::size_t defining_layer) const
    {
        return {sliced.identity_path, sliced.policy, defining_layer, competitor_layer(sliced, chosen, defining_layer),
                wide_ranks(sliced.container, chosen), sliced.stated.foreign_ranks(chosen)};
    }

    // Every policy admits a rank at or below the instance's defining layer, so only an own value written above it can be kept out.
    bool above_defining_layer(const sliced_container &sliced, const std::string &key, const std::string &own) const
    {
        const origin *written = m_provenance.of(own);
        return written != nullptr && written->rank > sliced.ledger.strains().at(key).first_rank;
    }

    // A flat source carries no inheritance layer and forms one flat layer by design, so it is never
    // a re-open error.
    expected<void, resolve_fold_error>
    check_reopen(const key_path &container, const strain_ledger &ledger) const
    {
        for(const auto &[key_value, introduced] : ledger.strains())
        {
            if(introduced.chain_layers.empty())
                continue;
            auto checked = check_strain(container, key_value, introduced.chain_layers.size() > 1);
            if(!checked)
                return unexpected(checked.error());
        }
        return {};
    }

private:
    const provenance                      &m_provenance;
    const std::vector<ranked_disposition> &m_dispositions;
    disposition_index                      m_disposed;

    static std::size_t competitor_layer(const sliced_container &sliced, const std::string &chosen, std::size_t defining_layer)
    {
        const auto &introduced = sliced.ledger.path_introductions();
        for(auto rank = introduced.upper_bound(defining_layer); rank != introduced.end(); ++rank)
            if(rank->second.size() > 1 || !rank->second.contains(chosen))
                return rank->first;
        return std::numeric_limits<std::size_t>::max();
    }

    std::set<std::size_t> wide_ranks(const key_path &container, const std::string &chosen) const
    {
        if(m_disposed.empty())
            return {};
        const auto at = m_disposed.find({container.str(), chosen});
        return at == m_disposed.end() ? std::set<std::size_t>{} : at->second;
    }

    expected<void, resolve_fold_error>
    check_strain(const key_path &container, const std::string &key_value, bool cross_layer) const
    {
        const bool has_disposition = m_disposed.contains({container.str(), key_value});
        if(cross_layer && !has_disposition)
            return unexpected(error{errc::layering_violation, detail::message("primary-key value '{}' in container '{}' is introduced "
                                                                              "at multiple layers without an extend disposition: "
                                                                              "re-opening a named instance in a derived file requires "
                                                                              "an explicit extend attribute",
                                                                              key_value, container.str())});
        if(has_disposition && !cross_layer)
            return unexpected(error{errc::layering_violation, detail::message("extend disposition for '{}' in container '{}' has no "
                                                                              "base: no layer below the extending layer provides "
                                                                              "entries for this instance",
                                                                              key_value, container.str())});
        return {};
    }
};

}

#endif
