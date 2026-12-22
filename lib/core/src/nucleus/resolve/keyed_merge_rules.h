#ifndef HPP_GUARD_NUCLEUS_RESOLVE_KEYED_MERGE_RULES_H
#define HPP_GUARD_NUCLEUS_RESOLVE_KEYED_MERGE_RULES_H

#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/keyed_merge_state.h"

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/keyspace/provenance.h"

#include <map>
#include <tuple>
#include <string>
#include <vector>
#include <cstddef>
#include <functional>

namespace nucleus {

class keyed_merge_rules
{
public:
    struct weighed_entry
    {
        std::size_t                                                           precedence;
        bool                                                                  own;
        std::reference_wrapper<const keyed_merge_state::keyed_instance_entry> parked;
    };

    struct merged_instance
    {
        merged_instance(std::size_t weight, bool of_the_instance)
                : precedence(weight)
                , own(of_the_instance)
                , has_key(false)
        {
        }

        std::size_t                                                  precedence;
        bool                                                         own;
        std::string                                                  key;
        bool                                                         has_key;
        origin                                                       prov;
        std::vector<const keyed_merge_state::keyed_instance_entry *> leaves;
    };

    // The precedence, the ordinal, and whether the entry names no instance: what one flat layer gives with and without the name of
    // the instance is two elements, its own before the other.
    using instance_key = std::tuple<std::size_t, std::size_t, bool>;

    static std::map<instance_key, merged_instance>
    group_by_instance(const std::vector<weighed_entry> &entries, const std::string &field)
    {
        std::map<instance_key, merged_instance> grouped;
        for(const weighed_entry &each : entries)
        {
            const keyed_merge_state::keyed_instance_entry &e  = each.parked;
            merged_instance                               &mi = grouped.try_emplace({each.precedence, e.source_ordinal, !each.own}, each.precedence, each.own).first->second;
            mi.leaves.push_back(&e);
            if(e.suffix == field)
            {
                mi.key     = e.value;
                mi.has_key = true;
                mi.prov    = e.prov;
            }
        }
        return grouped;
    }

    static std::vector<merged_instance *>
    ordered_instances(std::map<instance_key, merged_instance> &grouped)
    {
        std::vector<merged_instance *> instances;
        instances.reserve(grouped.size());
        for(auto &[key, mi] : grouped)
            instances.push_back(&mi);
        return instances;
    }

    static expected<void, resolve_fold_error>
    require_merge_key(const std::vector<merged_instance *> &instances,
                      const std::string &canonical, const std::string &field)
    {
        for(const merged_instance *mi : instances)
            if(!mi->has_key)
                return unexpected(error{errc::schema_violation, nucleus::format("keyed collection '{}' has an instance with no '{}' identifier; "
                                                                                "the keyed merge modes require the merge key on every element",
                                                                                canonical, field)});
        return {};
    }

    static expected<std::vector<merged_instance *>, resolve_fold_error>
    united_survivors(const std::vector<merged_instance *> &instances,
                     const std::string &canonical, const std::string &field)
    {
        std::vector<merged_instance *>           survivors;
        std::map<std::string, merged_instance *> by_key;
        for(merged_instance *mi : instances)
        {
            const auto             it   = by_key.find(mi->key);
            const merged_instance *seen = it == by_key.end() ? nullptr : it->second;
            if(auto additive = reject_reintroduction(seen, mi, canonical, field); !additive)
                return unexpected(additive.error());
            by_key.emplace(mi->key, mi);
            survivors.push_back(mi);
        }
        return survivors;
    }

    // The instance of the highest precedence per key wins.
    static expected<std::vector<merged_instance *>, resolve_fold_error>
    replaced_survivors(const std::vector<merged_instance *> &instances,
                       const std::string &canonical, const std::string &field)
    {
        std::vector<merged_instance *>     survivors;
        std::map<std::string, std::size_t> winner;
        for(merged_instance *mi : instances)
        {
            const auto it = winner.find(mi->key);
            if(it == winner.end())
            {
                winner[mi->key] = survivors.size();
                survivors.push_back(mi);
            }
            else if(survivors[it->second]->precedence == mi->precedence)
                return unexpected(error{errc::layering_violation, nucleus::format("keyed collection '{}': identifier '{}'='{}' is duplicated "
                                                                                  "within layer '{}'; replace_by_key composes across layers but "
                                                                                  "does not admit duplicate identifiers within one layer",
                                                                                  canonical, field, mi->key, mi->prov.layer)});
            else
                survivors[it->second] = mi;
        }
        return survivors;
    }

private:
    static expected<void, resolve_fold_error>
    reject_reintroduction(const merged_instance *seen, const merged_instance *mi,
                          const std::string &canonical, const std::string &field)
    {
        if(seen == nullptr)
            return {};
        if(seen->precedence == mi->precedence)
            return unexpected(error{errc::layering_violation, nucleus::format("keyed collection '{}': identifier '{}'='{}' is duplicated "
                                                                              "within layer '{}'; unite is strict-additive (no duplicate "
                                                                              "identifiers within one layer)",
                                                                              canonical, field, mi->key, mi->prov.layer)});
        return unexpected(error{errc::layering_violation, nucleus::format("keyed collection '{}': identifier '{}'='{}' is introduced at "
                                                                          "two layers ('{}' and '{}'); unite is strict-additive "
                                                                          "(no override across layers)",
                                                                          canonical, field, mi->key, seen->prov.layer, mi->prov.layer)});
    }
};

}

#endif
