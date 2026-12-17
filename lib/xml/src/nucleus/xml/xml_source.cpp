#include "nucleus/xml/xml_source.h"

#include "xml_reader.h"
#include "instance_key.h"
#include "inherit_attr_rule.h"

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"
#include "nucleus/capability.h"

#include "nucleus/config_source/inherit_declaration.h"

#include "nucleus/schema/projection.h"

#include "nucleus/keyspace/entry.h"
#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/canonical_path.h"

#include <pugixml.hpp>

#include <map>
#include <set>
#include <memory>
#include <string>
#include <vector>
#include <cstddef>
#include <optional>
#include <string_view>

namespace nucleus {

using xml::document_arena;

namespace {

// Joins a parent path and a child segment with the keyspace separator. The empty
// parent (document root) yields the bare segment.
std::string join(std::string_view parent, std::string_view segment)
{
    if(parent.empty())
        return std::string(segment);
    std::string out(parent);
    out.push_back('/');
    out.append(segment);
    return out;
}

// True when a node carries element text: plain character data or a CDATA
// section (the standard escape for values containing markup characters).
// pugixml's child_value() reads both.
bool is_value_node(const pugi::xml_node &node)
{
    return node.type() == pugi::node_pcdata || node.type() == pugi::node_cdata;
}

// True when an element carries at least one child element. Such an element is
// structural (a container), never a text leaf.
bool has_element_child(const pugi::xml_node &node)
{
    for(const pugi::xml_node &child : node.children())
        if(child.type() == pugi::node_element)
            return true;
    return false;
}

// True when a text/CDATA child carries content that must not be silently dropped.
// A CDATA section always counts: it is an explicit, retained value carrier -- the
// emitter writes a whitespace-only value as CDATA precisely so it survives the
// round-trip. Plain pcdata counts only when it holds a non-whitespace byte, because
// pugixml's default parse flags discard whitespace-only pcdata before it reaches the
// tree, so any whitespace-only pcdata still present is incidental and carries no value.
bool is_content_node(const pugi::xml_node &node)
{
    if(node.type() == pugi::node_cdata)
        return true;
    return node.type() == pugi::node_pcdata && std::string_view(node.value()).find_first_not_of(" \t\r\n") != std::string_view::npos;
}

// True when a node carries character data of its own (plain text or a CDATA section
// directly beneath it) that would be lost if the node is treated as structural.
bool has_text_content(const pugi::xml_node &node)
{
    for(const pugi::xml_node &content : node.children())
        if(is_content_node(content))
            return true;
    return false;
}

// Reads a leaf element's value as the concatenation of all its text/CDATA
// children, per pugixml text()/DOM semantics: a comment or CDATA boundary splits
// character data into adjacent text nodes and every piece belongs to the value
// (`<port>8<!-- c -->080</port>` is 8080). A single text child (the common case)
// and the empty element are returned as zero-copy views into the arena; only a
// genuinely split value is materialized into an owned string.
value read_leaf_value(const pugi::xml_node &node)
{
    const pugi::xml_node first = node.first_child();
    if(!first || (first == node.last_child() && is_value_node(first)))
        return value::view(std::string_view(node.child_value()));

    std::string joined;
    for(const pugi::xml_node &child : node.children())
        if(is_value_node(child))
            joined.append(child.value());
    return value::owned(std::move(joined));
}

// True when an element is a value leaf: no attributes, no child elements, and not a
// declared repeated container (a repeated container is structural even when
// momentarily empty). Such a node carries its own text; the structural walk reads
// only a node's attributes and its leaf children, never the walked node's own text,
// so a leaf must be read directly by whoever holds it. `node_path` is the raw
// walk-time path, with ordinals and the key segment.
bool is_leaf_element(const pugi::xml_node &node, std::string_view node_path,
                     const schema_projection &proj)
{
    return node.attributes().empty() && !has_element_child(node) && !proj.is_repeated_container(proj.canonical(node_path).declared);
}

// A declared container that holds no text has no value to store. An undeclared element beneath an anonymous instance reads
// as that instance's key, so its declared form is the container; it is emitted all the same, and the core refuses it.
void emit_leaf(config_source_batch &batch, const pugi::xml_node &leaf, const std::string &path,
               const capability_descriptor &caps, const schema_projection &proj)
{
    const canonical_path at = proj.canonical(path);
    if(!at.ends_in_key && proj.is_container(at.declared) && !has_text_content(leaf))
        return;
    batch.entries.push_back(make_entry(path, read_leaf_value(leaf), caps));
}

// The value of an element's primary-key field: the attribute named `key_field`,
// or a text child element of that name (whose value may be split across text and
// CDATA nodes). Returns nullopt when the key field is absent entirely (neither the
// attribute nor a text child of that name exists) so the caller can walk the
// instance anonymously. A present field yields its value, which may be the empty
// string when the field is present but empty (`name=""` or `<name></name>`) -- the
// caller rejects that empty identity rather than degrading it to anonymous.
std::optional<value> keyed_value(const pugi::xml_node &node, const std::string &key_field)
{
    if(pugi::xml_attribute const attr = node.attribute(key_field.c_str()))
        return value::view(std::string_view(attr.value()));

    if(pugi::xml_node const child = node.child(key_field.c_str());
       child && !has_element_child(child))
        return read_leaf_value(child);

    return std::nullopt;
}

// Validates grammar attributes on a transparent named-space root without emitting
// any keyspace entries: an empty inherit= and any extend= are refused, and every
// other attribute passes silently as root-envelope metadata.
expected<void, config_source_error>
validate_root_attrs(const pugi::xml_node &root)
{
    std::set<std::string_view> seen_attrs;
    for(const pugi::xml_attribute &attr : root.attributes())
    {
        auto const name = std::string_view(attr.name());
        if(!seen_attrs.insert(name).second)
            return unexpected(config_source_error{errc::malformed_source,
                                                  nucleus::format(
                                                          "duplicate attribute '{}' on element '{}': "
                                                          "the same attribute appears more than once on this element",
                                                          name, root.name())});
        if(auto r = check_inherit_attr(name, attr.value(), root.name()); !r)
            return unexpected(r.error());
        if(name == "extend")
            return unexpected(config_source_error{errc::malformed_source,
                                                  nucleus::format(
                                                          "extend attribute is not permitted on element '{}'; "
                                                          "it is only valid on a primary-keyed container instance",
                                                          root.name())});
    }
    return {};
}

// Rejects mixed content: non-whitespace character data on a node that also carries
// structure (a child element or an attribute). A modeled value is either a leaf's
// text or a container's attributes/children, never both, so text on a container
// would be silently dropped by the structural walk. Whitespace between elements is
// discarded by pugixml's default parse flags and so never trips this. A pure text
// leaf (no children, no attributes) is not a container and is handled elsewhere.
expected<void, config_source_error>
reject_mixed_content(const pugi::xml_node &node)
{
    bool has_child_element = false;
    bool has_text          = false;
    for(const pugi::xml_node &content : node.children())
    {
        if(content.type() == pugi::node_element)
            has_child_element = true;
        else if(is_content_node(content))
            has_text = true;
    }
    if(has_text && (has_child_element || !node.attributes().empty()))
        return unexpected(config_source_error{errc::malformed_source,
                                              nucleus::format(
                                                      "element '{}' mixes character data with {}; "
                                                      "mixed content is not a supported configuration shape",
                                                      node.name(),
                                                      has_child_element ? "child elements" : "attributes")});
    return {};
}

// Walks one element into keyspace entries under `path`. Attributes and pure-text
// leaf children become value entries; nested elements recurse. Every value is a
// string_view into the document arena -- never copied here -- so the batch must
// pin the arena (the caller does).
//
// `proj` is the schema-derived projection: when a child element's path names a
// keyed container, its instances are placed under a transient path segment equal
// to the key value (so `<server name="primary"/>` and `<server name="secondary"/>` become
// distinct `.../server/primary/...` and `.../server/secondary/...` subtrees instead of one
// overwritten `.../server/...`). The key field itself is consumed -- suppressed via
// `skip` at the instance's own level -- since its value already names the segment.
//
// Grammar attributes handled here:
//   inherit=  -- valid only on the document root element (is_root=true); absent on
//                 root is fine (suppressed, not emitted). On a non-root element it
//                 is a loud parse error naming the element.
//   extend=   -- valid only on keyed container instances; absent is fine. On any
//                 other element it is a loud parse error.
//
// seen_keys accumulates (container_path -> {key_values}) to detect same-document
// duplicate primary-key values and fail loudly. The map is shared across all
// recursive calls.
//
// batch is shared so the keyed-instance branch can push extend dispositions.
// Hostile or runaway nesting must produce a loud error, not a stack overflow:
// the walk recurses once per element level, so an unbounded document controls
// the stack depth. 64 levels is far beyond any sane config document.
constexpr std::size_t max_element_depth = 64;

expected<void, config_source_error>
walk_undropped(const pugi::xml_node &node, const std::string &path,
               const capability_descriptor &caps, const schema_projection &proj,
               config_source_batch                          &batch,
               std::map<std::string, std::set<std::string>> &seen_keys,
               std::map<std::string, std::size_t>           &ordinal_counters,
               bool is_root, std::size_t depth);

expected<void, config_source_error>
walk(const pugi::xml_node &node, std::string_view path,
     const capability_descriptor &caps, const schema_projection &proj,
     config_source_batch &batch, std::string_view skip,
     std::map<std::string, std::set<std::string>> &seen_keys,
     std::map<std::string, std::size_t>           &ordinal_counters,
     bool is_root, std::size_t depth)
{
    if(depth > max_element_depth)
        return unexpected(config_source_error{errc::malformed_source,
                                              nucleus::format(
                                                      "element nesting exceeds the depth cap ({}) at '{}'",
                                                      max_element_depth, path)});

    if(auto r = reject_mixed_content(node); !r)
        return r;

    // A node reaching walk() is structural -- its caller classified it as a non-leaf
    // (a container, a keyed instance, or a declared repeated container). walk() reads
    // only a node's attributes and its leaf children, never the node's own text, so
    // character data directly on a structural node is unrepresentable and would vanish
    // silently. reject_mixed_content above already rejects text that coexists with a
    // child or attribute; what remains here is a container carrying ONLY text (e.g. a
    // declared repeated container written as `<node>oops</node>`). Reject it loudly.
    if(!has_element_child(node) && node.attributes().empty() && has_text_content(node))
        return unexpected(config_source_error{errc::malformed_source, nucleus::format("element '{}' is a declared container but carries only character data", path)});

    std::set<std::string_view> seen_attrs;
    for(const pugi::xml_attribute &attr : node.attributes())
    {
        auto const attr_name = std::string_view(attr.name());

        if(!seen_attrs.insert(attr_name).second)
            return unexpected(config_source_error{errc::malformed_source,
                                                  nucleus::format(
                                                          "duplicate attribute '{}' on element '{}': "
                                                          "the same attribute appears more than once on this element",
                                                          attr_name, node.name())});

        if(attr_name == "inherit")
        {
            if(!is_root)
                return unexpected(config_source_error{errc::malformed_source,
                                                      nucleus::format(
                                                              "inherit attribute is not permitted on element '{}'; "
                                                              "it is only valid on the document root element",
                                                              node.name())});
            if(auto r = check_inherit_attr(attr_name, attr.value(), node.name()); !r)
                return unexpected(r.error());
            continue; // consumed by inheritance(), which reads m_arena
        }

        // "extend" is a grammar attribute valid only on primary-keyed container
        // instances. When skip is non-empty this node is a keyed instance (the
        // caller already extracted and recorded the extend disposition before
        // recursing); suppress the attribute so it is not emitted to keyspace
        // entries. When skip is empty this node is NOT a keyed instance and the
        // attribute is a user error.
        if(attr_name == "extend")
        {
            if(skip.empty())
                return unexpected(config_source_error{errc::malformed_source,
                                                      nucleus::format(
                                                              "extend attribute is not permitted on element '{}'; "
                                                              "it is only valid on a primary-keyed container instance",
                                                              node.name())});
            continue; // keyed instance: suppress from entries (already consumed by caller)
        }

        if(!skip.empty() && skip == attr_name)
            continue;

        // The transparent named-space root is walked under an empty path, so an
        // attribute of its own would become a bare top-level key. The root envelope
        // carries metadata, not keyspace content: discard it, as this path always has.
        if(is_root && path.empty())
            continue;

        batch.entries.push_back(make_entry(join(path, attr.name()),
                                           value::view(std::string_view(attr.value())), caps));
    }

    for(const pugi::xml_node &child : node.children())
    {
        if(child.type() != pugi::node_element)
            continue;

        std::string child_path = join(path, child.name());

        // A leaf carries its own text (or the empty string, `<motd></motd>` -> "").
        if(is_leaf_element(child, child_path, proj))
        {
            if(!skip.empty() && skip == std::string_view(child.name()))
                continue;
            emit_leaf(batch, child, child_path, caps, proj);
            continue;
        }

        if(const std::string *key = proj.key_of(child_path))
        {
            if(std::optional<value> const key_value = keyed_value(child, *key))
            {
                const std::string_view key_val = key_value->text();
                if(auto r = check_instance_key(proj, child_path, key_val); !r)
                    return r;

                // Same-layer duplicate primary-key detection: two instances with
                // the same key value in one document are an error.
                auto &seen = seen_keys[child_path];
                if(seen.contains(std::string(key_val)))
                    return unexpected(config_source_error{errc::malformed_source,
                                                          nucleus::format(
                                                                  "duplicate primary-key value '{}' in container '{}': "
                                                                  "the same key value appears more than once in this document",
                                                                  key_val, child_path)});
                seen.insert(std::string(key_val));

                // extend= on this instance element: parse the disposition.
                if(pugi::xml_attribute const ext_attr = child.attribute("extend"))
                {
                    std::string_view ext_val = ext_attr.value();
                    if(ext_val == "narrow")
                        batch.dispositions.push_back({std::string(child_path),
                                                      std::string(key_val),
                                                      extend_strength::narrow});
                    else if(ext_val == "wide")
                        batch.dispositions.push_back({std::string(child_path),
                                                      std::string(key_val),
                                                      extend_strength::wide});
                    else
                        return unexpected(config_source_error{errc::malformed_source,
                                                              nucleus::format(
                                                                      "unknown extend value '{}' on element '{}'; "
                                                                      "expected \"narrow\" or \"wide\"",
                                                                      ext_val, child.name())});
                }

                // Emit the pkey field as an ordinary leaf so it survives slice.
                // The recursive walk will still suppress it via skip, but
                // this entry is already recorded before suppression fires.
                batch.entries.push_back(make_entry(
                        join(join(child_path, key_val), *key),
                        *key_value, caps));

                if(auto r = walk(child, join(child_path, key_val), caps, proj,
                                 batch, *key, seen_keys, ordinal_counters,
                                 false, depth + 1);
                   !r)
                    return r;
                continue;
            }
        }

        // Repeated container: assign a zero-based ordinal per sibling occurrence
        // in document order.
        // extend= on a repeated container is recorded as a disposition (the fold
        // will reject it as a layering_violation); it must not surface as an
        // attribute entry in the keyspace.
        if(proj.is_repeated_container(proj.canonical(child_path).declared))
        {
            static constexpr const char *kExtend = "extend";
            if(pugi::xml_attribute const ext_attr = child.attribute(kExtend))
            {
                // Record a sentinel disposition using the declared path (key segments
                // stripped) so fold() can match it against repeated_container_prefixes.
                batch.dispositions.push_back(
                        {proj.canonical(child_path).declared, {}, extend_strength::narrow});
                (void)ext_attr; // value ignored; fold rejects all extend= on repeated
            }
            std::size_t      &ordinal = ordinal_counters[child_path];
            std::string const indexed_path =
                    child_path + "[" + std::to_string(ordinal++) + "]";
            // A skip name that no element or attribute can carry admits the extend
            // attribute, recorded above, and skips nothing else.
            if(auto r = walk(child, indexed_path, caps, proj, batch,
                             indexed_path, seen_keys, ordinal_counters,
                             false, depth + 1);
               !r)
                return r;
            continue;
        }

        if(auto r = walk_undropped(child, child_path, caps, proj, batch, seen_keys,
                                   ordinal_counters, false, depth + 1);
           !r)
            return r;
    }

    return {};
}

// An undeclared element that reads as an instance key and holds only empty containers adds no entry, and would vanish
// without an error. It gets one of its own for the core to refuse.
expected<void, config_source_error>
walk_undropped(const pugi::xml_node &node, const std::string &path,
               const capability_descriptor &caps, const schema_projection &proj,
               config_source_batch                          &batch,
               std::map<std::string, std::set<std::string>> &seen_keys,
               std::map<std::string, std::size_t>           &ordinal_counters,
               bool is_root, std::size_t depth)
{
    const std::size_t before = batch.entries.size();
    if(auto r = walk(node, path, caps, proj, batch, {}, seen_keys, ordinal_counters, is_root, depth); !r)
        return r;
    if(batch.entries.size() == before && proj.canonical(path).ends_in_key)
        batch.entries.push_back(make_entry(path, value::view(std::string_view{}), caps));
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

config_source_result xml_source::pull()
{
    // Parse the document at most once: if the arena is already populated from a
    // prior pull() (e.g., a chain-walk discovery pull followed by a fold pull),
    // skip the file-read/parse step and re-walk the cached DOM. The projection can
    // change between pulls (the fold hands the schema projection in via
    // apply_projection() before each pull); only the parse result is cached.
    if(!m_arena)
    {
        m_arena = std::make_shared<document_arena>();
        const pugi::xml_parse_result parsed =
                m_kind == kind::file ? m_arena->load_file(m_input)
                                     : m_arena->load_string(m_input);
        if(parsed.status != pugi::status_ok)
        {
            m_arena.reset();
            if(parsed.status == pugi::status_file_not_found || parsed.status == pugi::status_io_error)
                return unexpected(config_source_error{errc::unreadable_source,
                                                      nucleus::format(
                                                              "xml source: cannot read file '{}': {}", m_input,
                                                              parsed.description())});
            return unexpected(config_source_error{errc::malformed_source,
                                                  nucleus::format(
                                                          "xml source: failed to parse input: {} (at offset {})",
                                                          parsed.description(), parsed.offset)});
        }
    }

    pugi::xml_node const root = m_arena->root();
    if(!root)
        return unexpected(config_source_error{errc::malformed_source,
                                              std::string("xml source: document has no root element")});

    // XML 1.0 permits exactly one root element and no character data on either
    // side of it. pugixml is lenient: it parses sibling elements into the document
    // (a hidden second root) and retains top-level CDATA before or after the root.
    // Scan every top-level node (the root's siblings in both directions) so the
    // named-space and unnamed walks below are covered. (Plain top-level text is
    // discarded by pugixml before it reaches the tree, so it cannot enter the
    // keyspace; only retained CDATA/element nodes are observable here.)
    const pugi::xml_node document_node = root.parent();
    for(pugi::xml_node sib = document_node.first_child(); sib; sib = sib.next_sibling())
    {
        if(sib == root)
            continue;
        if(sib.type() == pugi::node_element)
            return unexpected(config_source_error{errc::malformed_source,
                                                  nucleus::format(
                                                          "xml source: document has more than one root element "
                                                          "(a second root element '{}' follows the root element '{}')",
                                                          sib.name(), root.name())});
        if(is_value_node(sib) && std::string_view(sib.value()).find_first_not_of(" \t\r\n") != std::string_view::npos)
            return unexpected(config_source_error{errc::malformed_source,
                                                  nucleus::format(
                                                          "xml source: character data outside the root element '{}' "
                                                          "is not permitted",
                                                          root.name())});
    }

    config_source_batch                          batch;
    std::map<std::string, std::set<std::string>> seen_keys;
    std::map<std::string, std::size_t>           ordinal_counters;

    if(!m_space_name.empty())
    {
        // Named-space envelope: validate the root name, then walk the root itself
        // under an empty path, so the root element name is stripped from all key
        // paths while its children are classified by the same rules as any other
        // element's children.
        if(std::string_view(root.name()) != m_space_name)
            return unexpected(config_source_error{errc::malformed_source,
                                                  nucleus::format("xml source: expected root element '{}', found '{}'",
                                                                  m_space_name, root.name())});

        // Validate root grammar attributes (inherit= suppressed, anything else
        // that is not a known grammar attr is a walk error) without emitting entries.
        if(auto r = validate_root_attrs(root); !r)
            return unexpected(r.error());

        // A transparent root carrying nothing but character data has no representable
        // key: stripping the root name leaves the text unkeyed. The walk's own
        // container-carrying-only-text rejection names the path, which is empty here,
        // so this shape is claimed before the walk sees it. Text alongside a child or
        // an attribute is mixed content and stays with the walk's entry check.
        if(!has_element_child(root) && root.attributes().empty() && has_text_content(root))
            return unexpected(config_source_error{errc::malformed_source,
                                                  nucleus::format(
                                                          "xml source: named-space root element '{}' carries character "
                                                          "data with no representable key",
                                                          root.name())});

        if(auto r = walk(root, std::string_view{}, capabilities(), m_projection,
                         batch, {}, seen_keys, ordinal_counters, true, 0);
           !r)
            return unexpected(r.error());
    }
    else
    {
        // Unnamed space: the root element name is the first key segment. A bare
        // single-root leaf (`<port>8080</port>`, the normal product of a flat source)
        // carries its own text, which walk() -- reading only a node's attributes and
        // leaf children -- would never read. Read it directly so the value survives
        // the round-trip.
        const std::string root_path(root.name());
        if(is_leaf_element(root, root_path, m_projection))
            emit_leaf(batch, root, root_path, capabilities(), m_projection);
        else if(auto r = walk_undropped(root, root_path, capabilities(), m_projection, batch,
                                        seen_keys, ordinal_counters, true, 0);
                !r)
            return unexpected(r.error());
    }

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
