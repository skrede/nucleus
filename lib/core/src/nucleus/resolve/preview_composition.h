#ifndef HPP_GUARD_NUCLEUS_RESOLVE_PREVIEW_COMPOSITION_H
#define HPP_GUARD_NUCLEUS_RESOLVE_PREVIEW_COMPOSITION_H

#include "nucleus/resolve/ordinal_patch.h"
#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/strain_ledger.h"
#include "nucleus/resolve/container_marks.h"
#include "nucleus/resolve/leaf_list_forms.h"
#include "nucleus/resolve/override_index.h"
#include "nucleus/resolve/preview_content.h"
#include "nucleus/resolve/composed_content.h"
#include "nucleus/resolve/displaced_values.h"
#include "nucleus/resolve/content_admission.h"
#include "nucleus/resolve/keyed_merge_state.h"
#include "nucleus/resolve/ordinal_compaction.h"
#include "nucleus/resolve/content_composition.h"

#include "nucleus/expected.h"

#include "nucleus/schema/schema_registry.h"

#include <map>
#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>

namespace nucleus {

// Takes a part of the folded content through what the load does to all of it before references resolve.
class preview_composition
{
public:
    preview_composition(const schema_registry &schema, const container_marks &marks, const keyed_merge_state &keyed, const strain_ledger &ledger,
                        const override_index &overrides, const leaf_list_forms &lists)
            : m_schema(schema)
            , m_marks(marks)
            , m_keyed(keyed)
            , m_ledger(ledger)
            , m_overrides(overrides)
            , m_lists(lists)
            , m_repeated()
    {
    }

    void open() { m_repeated = m_schema.repeated_container_paths(); }

    content_composition over(const preview_part &part) const { return {part.building, part.origins, m_schema, m_keyed, part.displaced, m_ledger}; }

    expected<preview_part, resolve_fold_error> settled(const preview_part &part, const preview_selection &chosen, const composed_instance &instance) const
    {
        auto content = over(part).compose(instance, {m_repeated, chosen.merged, m_lists.indexed_leaves()});
        if(!content)
            return unexpected(content.error());
        std::set<std::string> closing = std::move(content.value().collections);
        closing.merge(m_keyed.collections());
        preview_part laid;
        laid.replaced                             = std::move(content.value().replaced);
        std::vector<list_in_both_forms> twice     = std::move(content.value().twice);
        std::set<std::string>           inherited = inherited_from(content.value(), m_overrides.document_ranks());
        lay_content(std::move(content).value(), laid.building, laid.origins);
        // An override of an ordinal that this content lacks is refused only in a load that selects such an instance.
        static_cast<void>(m_overrides.apply(chosen.ranges, instance, {laid.building, laid.origins, laid.replaced, closing, inherited, twice, true}));
        if(!twice.empty())
            return unexpected(std::move(twice.front().refusal));
        // An element laid without the rest of its list would move to the front, and such a list has no gap to close.
        if(!chosen.ranges.empty())
            ordinal_compaction(closing).close(laid.building, laid.origins);
        m_marks.withdrawn_from(laid.building, laid.origins);
        return laid;
    }

    // The layers that supplied, replaced or override something in the part, by rank, and whether each belongs to a chain of documents.
    std::map<std::size_t, bool> chain_layers(const preview_part &part, const preview_selection &chosen) const
    {
        std::map<std::size_t, bool> layers;
        for(const auto &[_, prov] : part.origins.all())
            layers.try_emplace(prov.rank, prov.inheritance_layer.has_value());
        for(const displaced_value &each : part.displaced.all())
            layers.try_emplace(each.prov.rank, each.prov.inheritance_layer.has_value());
        for(const swept_unit &each : part.displaced.sweeps())
            layers.try_emplace(each.swept_by, each.swept_by_chain);
        for(const std::string &container : chosen.merged)
            for(const keyed_merge_state::keyed_instance_entry &entry : m_keyed.parked_in(container))
                layers.try_emplace(entry.source_rank, entry.prov.inheritance_layer.has_value());
        for(const ordinal_patch &patch : m_overrides.below(chosen.ranges))
            layers.try_emplace(patch.prov.rank, patch.prov.inheritance_layer.has_value());
        return layers;
    }

private:
    const schema_registry   &m_schema;
    const container_marks   &m_marks;
    const keyed_merge_state &m_keyed;
    const strain_ledger     &m_ledger;
    const override_index    &m_overrides;
    const leaf_list_forms   &m_lists;
    std::set<std::string>    m_repeated;
};

}

#endif
