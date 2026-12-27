#include "nucleus/xml/xml_source.h"

#include "xml_reader.h"
#include "document_file.h"
#include "document_walk.h"
#include "element_shape.h"
#include "reader_faults.h"
#include "sibling_ledger.h"
#include "inherit_attr_rule.h"

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"
#include "nucleus/capability.h"

#include "nucleus/config_source/inherit_declaration.h"

#include <pugixml.hpp>

#include <memory>
#include <string>
#include <cstddef>
#include <utility>
#include <optional>
#include <string_view>

namespace nucleus {

using xml::document_arena;

namespace {

// Any other attribute passes here, and the walk drops it.
expected<void, config_source_error> validate_root_attrs(const document_arena &arena)
{
    const pugi::xml_node root = arena.root();
    xml::sibling_ledger  given;
    for(const pugi::xml_attribute &attribute : root.attributes())
    {
        const std::string_view name   = attribute.name();
        const std::size_t      offset = document_arena::offset_of(root, attribute);
        if(const std::optional<std::size_t> first = given.admit_attribute(name, offset))
            return unexpected(xml::given_twice(name, arena.place(*first), arena.place(offset)));
        if(auto r = check_inherit_attr(name, attribute.value(), root.name()); !r)
            return r;
        if(name == "extend")
            return unexpected(xml::misplaced_extend(root.name()));
    }
    return {};
}

expected<void, config_source_error> check_named_root(const document_arena &arena, std::string_view expected_name)
{
    const pugi::xml_node root = arena.root();
    if(root.name() != expected_name)
        return unexpected(config_source_error{errc::malformed_source,
                                              nucleus::format("xml source: expected root element '{}', found '{}'", expected_name, root.name())});
    if(auto r = validate_root_attrs(arena); !r)
        return r;
    // The walk would name the path in its refusal, and the path of a named root is empty.
    if(xml::is_bare(root) && xml::has_text_content(root))
        return unexpected(config_source_error{errc::malformed_source,
                                              nucleus::format("xml source: named-space root element '{}' carries character "
                                                              "data with no representable key",
                                                              root.name())});
    return {};
}

}

capability_descriptor xml_source::capabilities()
{
    // XML is tree-structured, preserves document order, allows repeated sibling
    // elements, and carries comments. It does not, on its own, type its scalars
    // (everything is text until a schema interprets it).
    return capability_descriptor{capability::nesting, capability::duplicate_keys,
                                 capability::comments, capability::ordering};
}

// The projection can change between pulls, the document cannot: it is read once, and again only after a refusal.
expected<void, config_source_error> xml_source::read_once()
{
    if(m_arena)
        return {};
    expected<std::string, config_source_error> bytes = m_kind == kind::file ? xml::read_document_file(m_input) : expected<std::string, config_source_error>(m_input);
    if(!bytes)
        return unexpected(bytes.error());
    auto arena = std::make_shared<document_arena>();
    if(auto r = arena->load(std::move(bytes).value()); !r)
        return r;
    m_arena = std::move(arena);
    return {};
}

config_source_result xml_source::pull()
{
    if(auto r = read_once(); !r)
        return unexpected(r.error());
    const pugi::xml_node root  = m_arena->root();
    const bool           named = !m_space_name.empty();
    if(named)
        if(auto r = check_named_root(*m_arena, m_space_name); !r)
            return unexpected(r.error());

    config_source_batch batch;
    xml::document_walk  walk(*m_arena, m_projection, capabilities(), batch);
    if(auto r = walk.run(root, named ? "" : root.name()); !r)
        return unexpected(r.error());

    // Pin the arena: the entries' views point into it and must stay valid until
    // resolution copies them out. m_arena is also kept alive as a member so
    // inheritance() can read the root after pull() returns.
    batch.buffer = retained_buffer(m_arena);
    return batch;
}

inherit_declaration xml_source::inheritance() const
{
    if(!m_arena)
        return {}; // pull() not yet called; safe default (inherit_default)
    pugi::xml_node const root = m_arena->root();
    if(!root)
        return {};
    pugi::xml_attribute const attr = root.attribute("inherit");
    if(!attr)
        return {}; // absence = inherit_default
    std::string_view const val = attr.value();
    if(val == "none")
    {
        inherit_declaration d;
        d.which = inherit_declaration::kind::opt_out;
        return d;
    }
    inherit_declaration d;
    d.which = inherit_declaration::kind::parent_path;
    d.path  = std::string(val);
    return d;
}

}
