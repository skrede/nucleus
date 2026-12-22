#ifndef HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_LEDGER_H
#define HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_LEDGER_H

#include "nucleus/resolve/resolve_types.h"

#include <map>
#include <set>
#include <string>
#include <cstddef>

namespace nucleus {

// A later layer that replaces an entry does not change when it was introduced, so nothing noted here is ever erased.
// The fold visits the layers in ascending rank, which makes the first note of a key or of a path its lowest.
class strain_ledger
{
public:
    struct introduction
    {
        std::size_t           first_rank;
        std::set<std::size_t> chain_layers;
    };

    strain_ledger() = default;

    // A layer with an origin file is a document whatever the type of its source; a source on the stack has none.
    void open_layer(const layered_handle &layer)
    {
        if(layer.origin_file.has_value() || layer.handle->models_document())
            m_documents.insert(layer.rank);
    }

    // `introduced` is empty for an entry that brings no path of its own.
    void note(const std::string &key, const std::string &introduced, const layered_handle &layer)
    {
        introduction &known = m_strains.try_emplace(key, introduction{layer.rank, {}}).first->second;
        if(layer.inheritance_layer.has_value())
            known.chain_layers.insert(layer.inheritance_layer.value());
        if(!introduced.empty() && m_introduced.insert(introduced).second)
            m_path_introductions[layer.rank].insert(key);
    }

    bool document(std::size_t rank) const { return m_documents.contains(rank); }

    const std::map<std::string, introduction> &strains() const { return m_strains; }

    // The keys that wrote, at each rank, a path which no lower rank had written.
    const std::map<std::size_t, std::set<std::string>> &path_introductions() const { return m_path_introductions; }

private:
    std::set<std::size_t>                        m_documents;
    std::set<std::string>                        m_introduced;
    std::map<std::string, introduction>          m_strains;
    std::map<std::size_t, std::set<std::string>> m_path_introductions;
};

}

#endif
