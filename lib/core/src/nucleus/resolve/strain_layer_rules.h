#ifndef HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_LAYER_RULES_H
#define HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_LAYER_RULES_H

#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/strain_bucketing.h"
#include "nucleus/resolve/strain_scope_bounds.h"

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"
#include "nucleus/strain_scope.h"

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
#include <initializer_list>

namespace nucleus {

struct sliced_container
{
    const key_path                              &container;
    std::string_view                             identity_path;
    const strain_buckets                        &strains;
    strain_scope_policy                          policy;
    std::map<std::size_t, std::set<std::string>> introduced;
};

class strain_layer_rules
{
    using disposition_index = std::set<std::pair<std::string, std::string>>;

public:
    strain_layer_rules(const provenance &prov, const std::vector<ranked_disposition> &dispositions)
            : m_provenance(prov)
            , m_dispositions(dispositions)
    {
    }

    sliced_container sliced(const key_path &container, std::string_view identity_path, const strain_buckets &strains,
                            strain_scope_policy policy) const
    {
        sliced_container sliced{container, identity_path, strains, policy, {}};
        for(const auto &[key_value, paths] : strains)
            for(const key_path &keyed : paths)
                if(const std::size_t *first = m_provenance.first_rank_of(keyed.str()))
                    sliced.introduced[*first].insert(key_value);
        return sliced;
    }

    strain_scope_bounds scope_of(const sliced_container &sliced, const std::string &chosen, std::size_t defining_layer) const
    {
        return {sliced.identity_path, sliced.policy, defining_layer, competitor_layer(sliced, chosen, defining_layer),
                wide_ranks(sliced.container, chosen)};
    }

    // Every policy admits a rank at or below the instance's defining layer, so only an own value written above it can be kept out.
    bool above_defining_layer(const sliced_container &sliced, const std::string &key, const std::string &own) const
    {
        const origin *written = m_provenance.of(own);
        if(written == nullptr)
            return false;
        for(const auto &[rank, keys] : sliced.introduced)
            if(keys.contains(key))
                return written->rank > rank;
        return false;
    }

    // A flat source carries no inheritance layer and forms one flat layer by design, so it is never
    // a re-open error.
    expected<void, resolve_fold_error>
    check_reopen(const key_path &container, const strain_buckets &strains) const
    {
        const disposition_index disposed = index_dispositions();
        for(const auto &[key_value, paths] : strains)
        {
            const std::set<std::size_t> layers = inheritance_layers(paths);
            if(layers.empty())
                continue;
            auto checked = check_strain(container, key_value, layers.size() > 1, disposed);
            if(!checked)
                return unexpected(checked.error());
        }
        return {};
    }

private:
    const provenance                      &m_provenance;
    const std::vector<ranked_disposition> &m_dispositions;

    static std::size_t competitor_layer(const sliced_container &sliced, const std::string &chosen, std::size_t defining_layer)
    {
        for(auto rank = sliced.introduced.upper_bound(defining_layer); rank != sliced.introduced.end(); ++rank)
            if(rank->second.size() > 1 || !rank->second.contains(chosen))
                return rank->first;
        return std::numeric_limits<std::size_t>::max();
    }

    disposition_index index_dispositions() const
    {
        disposition_index index;
        for(const ranked_disposition &ranked : m_dispositions)
            index.insert({ranked.disposition.container_path, ranked.disposition.key_value});
        return index;
    }

    std::set<std::size_t> wide_ranks(const key_path &container, const std::string &chosen) const
    {
        std::set<std::size_t> ranks;
        for(const auto &[d, rank] : m_dispositions)
            if(d.strength == extend_strength::wide && d.key_value == chosen && d.container_path == container.str())
                ranks.insert(rank);
        return ranks;
    }

    // A path counts at its first and its last chain writer, neither of which a
    // flat source's overwrite replaces, so that overwrite neither hides a derived
    // layer nor leaves a re-open without its base.
    std::set<std::size_t> inheritance_layers(const std::vector<key_path> &paths) const
    {
        std::set<std::size_t> layers;
        for(const key_path &kp : paths)
            for(const std::size_t *writer : {m_provenance.first_inheritance_layer_of(kp.str()),
                                             m_provenance.last_inheritance_layer_of(kp.str())})
                if(writer != nullptr)
                    layers.insert(*writer);
        return layers;
    }

    static expected<void, resolve_fold_error>
    check_strain(const key_path &container, const std::string &key_value,
                 bool cross_layer, const disposition_index &disposed)
    {
        const bool has_disposition = disposed.contains({container.str(), key_value});
        if(cross_layer && !has_disposition)
            return unexpected(error{errc::layering_violation, nucleus::format("primary-key value '{}' in container '{}' is introduced "
                                                                              "at multiple layers without an extend disposition: "
                                                                              "re-opening a named instance in a derived file requires "
                                                                              "an explicit extend attribute",
                                                                              key_value, container.str())});
        if(has_disposition && !cross_layer)
            return unexpected(error{errc::layering_violation, nucleus::format("extend disposition for '{}' in container '{}' has no "
                                                                              "base: no layer below the extending layer provides "
                                                                              "entries for this instance",
                                                                              key_value, container.str())});
        return {};
    }
};

}

#endif
