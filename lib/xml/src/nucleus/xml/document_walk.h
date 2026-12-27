#ifndef HPP_GUARD_NUCLEUS_XML_DOCUMENT_WALK_H
#define HPP_GUARD_NUCLEUS_XML_DOCUMENT_WALK_H

#include "xml_reader.h"
#include "given_places.h"
#include "sibling_ledger.h"

#include "nucleus/expected.h"
#include "nucleus/capability.h"

#include "nucleus/config_source/config_source.h"

#include "nucleus/schema/projection.h"

#include "nucleus/keyspace/value.h"

#include <pugixml.hpp>

#include <map>
#include <string>
#include <cstddef>
#include <optional>
#include <string_view>

namespace nucleus::xml {

// Turns the elements of one document into entries, under the projection of one pull. The entries hold views into the document,
// so the batch must pin it.
class document_walk
{
    struct site
    {
        pugi::xml_node node;
        std::string    path;
        // The field that names this instance. Its value is an entry before the walk enters the instance.
        std::string_view key_field;
        std::size_t      depth;
        bool             is_root;
        bool             may_extend;
        // Beneath an instance without a key, so another one may give the same path.
        bool shared;
    };

public:
    document_walk(const document_arena &arena, const schema_projection &projection, const capability_descriptor &caps, config_source_batch &batch);

    // An empty path keeps the name of the root out of every key.
    expected<void, config_source_error> run(const pugi::xml_node &root, const std::string &path);

private:
    given_places                       m_keys;
    given_places                       m_shared;
    config_source_batch               &m_batch;
    capability_descriptor              m_caps;
    const document_arena              &m_arena;
    const schema_projection           &m_projection;
    std::map<std::string, std::size_t> m_ordinals;

    expected<void, config_source_error> walk(const site &at);

    expected<void, config_source_error> walk_undropped(const site &at);

    expected<void, config_source_error> check_shape(const site &at) const;

    expected<void, config_source_error> refuse_bare_instance(const site &at) const;

    expected<void, config_source_error> visit_attributes(const site &at, sibling_ledger &given);

    expected<void, config_source_error> visit_attribute(const site &at, const pugi::xml_attribute &attribute, sibling_ledger &given);

    expected<void, config_source_error> visit_child(const site &parent, const pugi::xml_node &child, sibling_ledger &given);

    expected<void, config_source_error> admit_child(const site &at, sibling_ledger &given) const;

    expected<void, config_source_error> admit_shared(const site &at, const std::string &path, std::size_t offset);

    expected<void, config_source_error> refuse_second(std::string_view path, std::optional<std::size_t> first, std::size_t second) const;

    expected<void, config_source_error> visit_leaf(const site &at);

    expected<void, config_source_error> visit_keyed(const site &at, const std::string &field, const value &key);

    expected<void, config_source_error> visit_repeated(const site &at);
};

}

#endif
