#include "document_walk.h"
#include "instance_key.h"
#include "element_shape.h"
#include "reader_faults.h"
#include "declared_shape.h"
#include "empty_instance.h"
#include "extend_attr_rule.h"
#include "inherit_attr_rule.h"

#include "nucleus/format.h"

#include "nucleus/keyspace/entry.h"
#include "nucleus/keyspace/canonical_path.h"

#include <optional>

namespace nucleus::xml {

namespace {

// The walk recurses once for each level, so without a cap the document would choose the depth of the stack.
constexpr std::size_t max_element_depth = 64;

}

document_walk::document_walk(const document_arena &arena, const schema_projection &projection, const capability_descriptor &caps, config_source_batch &batch)
        : m_keys()
        , m_shared()
        , m_batch(batch)
        , m_caps(caps)
        , m_arena(arena)
        , m_projection(projection)
        , m_ordinals()
{
}

expected<void, config_source_error> document_walk::run(const pugi::xml_node &root, const std::string &path)
{
    const site at{root, path, {}, 0, true, false, false};
    if(path.empty())
        return walk(at);
    return is_leaf_element(root, path, m_projection) ? visit_leaf(at) : walk_undropped(at);
}

expected<void, config_source_error> document_walk::walk(const site &at)
{
    if(auto r = check_shape(at); !r)
        return r;
    sibling_ledger given;
    if(auto r = visit_attributes(at, given); !r)
        return r;
    for(const pugi::xml_node &child : at.node.children())
        if(child.type() == pugi::node_element)
            if(auto r = visit_child(at, child, given); !r)
                return r;
    return {};
}

expected<void, config_source_error> document_walk::walk_undropped(const site &at)
{
    const std::size_t before = m_batch.entries.size();
    if(auto r = walk(at); !r)
        return r;
    refuse_empty_instance(m_batch.entries, before, at.path, m_caps, m_projection);
    return {};
}

// The walk reads the attributes and the children of an element, never its own text, so text here would be lost.
expected<void, config_source_error> document_walk::check_shape(const site &at) const
{
    const bool too_deep = at.depth > max_element_depth;
    if(!too_deep && !has_text_content(at.node))
        return refuse_bare_instance(at);
    const std::string place = m_arena.place(document_arena::offset_of(at.node));
    if(too_deep)
        return unexpected(nested_too_deep(max_element_depth, at.path, place));
    if(!is_bare(at.node))
        return unexpected(mixed_content(at.node.name(), has_element_child(at.node) ? "child elements" : "attributes", place));
    return unexpected(at.path.empty() ? text_in_named_root(at.node.name(), place) : text_in_container(at.path, place));
}

expected<void, config_source_error> document_walk::refuse_bare_instance(const site &at) const
{
    if(!is_bare(at.node) || !m_projection.is_repeated_container(m_projection.canonical(at.path).declared))
        return {};
    return unexpected(empty_repeated_element(at.path, m_arena.place(document_arena::offset_of(at.node))));
}

expected<void, config_source_error> document_walk::visit_attributes(const site &at, sibling_ledger &given)
{
    for(const pugi::xml_attribute &attribute : at.node.attributes())
        if(auto r = visit_attribute(at, attribute, given); !r)
            return r;
    if(at.is_root)
        given.release("inherit");
    if(at.may_extend)
        given.release("extend");
    return {};
}

expected<void, config_source_error> document_walk::visit_attribute(const site &at, const pugi::xml_attribute &attribute, sibling_ledger &given)
{
    const std::string_view name   = attribute.name();
    const std::string      path   = extended_path(at.path, name);
    const std::size_t      offset = document_arena::offset_of(at.node, attribute);
    if(auto r = refuse_second(path, given.admit_attribute(name, offset), offset); !r)
        return r;
    if(name == "inherit" && !at.is_root)
        return unexpected(misplaced_inherit(at.node.name(), m_arena.place(offset)));
    if(name == "inherit")
        return check_inherit_attr(m_arena, at.node, attribute);
    if(name == "extend" && !at.may_extend)
        return unexpected(misplaced_extend(at.node.name(), m_arena.place(offset)));
    if(name == "extend" || name == at.key_field)
        return {};
    if(auto r = admit_shared(at, path, offset); !r)
        return r;
    m_batch.entries.push_back(make_entry(path, value::view(std::string_view(attribute.value())), m_caps));
    return {};
}

expected<void, config_source_error> document_walk::visit_child(const site &parent, const pugi::xml_node &child, sibling_ledger &given)
{
    site at{child, extended_path(parent.path, child.name()), {}, parent.depth + 1, false, false, parent.shared};
    if(auto r = admit_child(at, given); !r)
        return r;
    if(is_leaf_element(child, at.path, m_projection))
        return parent.key_field == child.name() ? expected<void, config_source_error>{} : visit_leaf(at);
    if(const std::string *const field = m_projection.key_of(at.path))
    {
        if(const std::optional<value> key = keyed_value(child, *field))
            return visit_keyed(at, *field, *key);
        at.shared = true;
    }
    if(m_projection.is_repeated_container(m_projection.canonical(at.path).declared))
        return visit_repeated(at);
    return walk_undropped(at);
}

expected<void, config_source_error> document_walk::admit_child(const site &at, sibling_ledger &given) const
{
    const std::size_t offset = document_arena::offset_of(at.node);
    return refuse_second(at.path, given.admit_child(at.node.name(), offset, [this, &at]
                                                    { return repeats(at.path, m_projection); }),
                         offset);
}

// Repeated elements stay out, since their ordinals continue from one anonymous instance to the next.
expected<void, config_source_error> document_walk::admit_shared(const site &at, const std::string &path, std::size_t offset)
{
    if(!at.shared || repeats(path, m_projection))
        return {};
    return refuse_second(path, m_shared.admit(path, offset), offset);
}

expected<void, config_source_error> document_walk::refuse_second(std::string_view path, std::optional<std::size_t> first, std::size_t second) const
{
    if(!first)
        return {};
    return unexpected(given_twice(path, m_arena.place(*first), m_arena.place(second)));
}

expected<void, config_source_error> document_walk::visit_leaf(const site &at)
{
    const bool empty = holds_nothing(at.node, at.path, m_projection);
    if(!empty)
        if(auto r = admit_shared(at, at.path, document_arena::offset_of(at.node)); !r)
            return r;
    m_batch.entries.push_back(make_entry(at.path, empty ? value::empty_element() : read_leaf_value(at.node), m_caps));
    return {};
}

expected<void, config_source_error> document_walk::visit_keyed(const site &at, const std::string &field, const value &key)
{
    if(auto r = check_instance_key(m_projection, at.path, key.text()); !r)
        return r;
    const site        instance{at.node, extended_path(at.path, key.text()), field, at.depth, false, true, false};
    const std::size_t offset = document_arena::offset_of(at.node);
    if(const std::optional<std::size_t> first = m_keys.admit(instance.path, offset))
        return unexpected(duplicate_key(key.text(), at.path, m_arena.place(*first), m_arena.place(offset)));
    if(auto r = record_extend(m_arena, at.node, at.path, key.text(), m_batch); !r)
        return r;
    m_batch.entries.push_back(make_entry(extended_path(instance.path, field), key, m_caps));
    return walk(instance);
}

expected<void, config_source_error> document_walk::visit_repeated(const site &at)
{
    // The fold refuses this disposition for every repeated container, whatever the attribute says.
    if(at.node.attribute("extend"))
        m_batch.dispositions.push_back({m_projection.canonical(at.path).declared, {}, extend_strength::narrow});
    const std::size_t ordinal = m_ordinals[at.path]++;
    return walk(site{at.node, nucleus::format("{}[{}]", at.path, ordinal), {}, at.depth, false, true, at.shared});
}

}
