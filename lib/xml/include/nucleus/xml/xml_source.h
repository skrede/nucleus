#ifndef HPP_GUARD_NUCLEUS_XML_XML_SOURCE_H
#define HPP_GUARD_NUCLEUS_XML_XML_SOURCE_H

#include "nucleus/config_source/config_source.h"
#include "nucleus/config_source/inherit_declaration.h"

#include "nucleus/schema/projection.h"

#include "nucleus/expected.h"
#include "nucleus/capability.h"

#include <memory>
#include <string>
#include <utility>
#include <string_view>

// Forward declaration: the pugixml document arena, an xml-module internal.
// Defined in xml_reader.h (which pulls in pugixml). The shared_ptr member only
// needs an incomplete type here; the destructor and constructor are out-of-line
// in xml_source.cpp where xml_reader.h is included.
namespace nucleus::xml {
class document_arena;
}

namespace nucleus {

// Value-semantics options describing where an xml_source reads its document from:
// an in-memory XML string, or a file path read at pull time. This struct lives in
// the xml module and is reached by core ONLY through a host-supplied
// document_factory -- it is never referenced by any header under include/.
struct xml_source_options
{
    enum class input_kind
    {
        string,
        file,
    };

    input_kind  kind = input_kind::string;
    std::string data; // XML text when kind==string; file path when kind==file

    static xml_source_options of_string(std::string text)
    {
        return xml_source_options{input_kind::string, std::move(text)};
    }

    static xml_source_options of_file(std::string path)
    {
        return xml_source_options{input_kind::file, std::move(path)};
    }
};

// A document source backed by pugixml. It walks the parsed tree into keyspace
// entries: nested elements become `/`-separated key paths, and an element's
// attributes and pure-text leaf children become values, except for the attributes
// `inherit` of the root and `extend` of a keyed instance, which are inheritance
// grammar. Every value is a VIEW into the document arena (the pugixml pool), and
// the batch returned by pull() MUST carry, in its retained_buffer, ownership of
// the arena its view-values point into. Resolution copies values out and only then
// drops the batch; until then the arena is pinned. A document source that returned
// views without pinning the arena would dangle the instant the batch outlived the
// parser.
//
// This is the ONLY place pugixml is reachable; nothing of pugixml appears in the
// interface, so the core never sees it. Plain struct satisfying the source concept
// by duck typing (config_source + projects_source + inheriting_source).
class xml_source final
{
public:
    // Builds an xml_source from a value-semantics options struct: parse from an
    // in-memory string or from a file path read at pull time.
    static xml_source from(xml_source_options options)
    {
        const kind k = options.kind == xml_source_options::input_kind::file
                ? kind::file
                : kind::string;
        return {k, std::move(options.data)};
    }

    static capability_descriptor capabilities();

    config_source_result pull();

    // Sets the expected root element name for named-space envelope validation.
    // When non-empty, pull() validates the root element name and strips it from
    // all key paths, so its children and its attributes become top-level keys.
    // Empty = the root element name is the first segment of every key path.
    xml_source &with_space_name(std::string_view name)
    {
        m_space_name = std::string(name);
        return *this;
    }

    // Retains the schema-derived projection the resolve fold hands over before
    // pull(). It says which elements repeat and which container has a primary key;
    // without it the walk refuses every second sibling of one name.
    void apply_projection(const schema_projection &projection)
    {
        m_projection = projection;
    }

    // Returns the inheritance declaration read from the document root's inherit=
    // attribute. Callable after pull(); returns inherit_default when pull() has
    // not been called yet or the document root has no inherit= attribute.
    inherit_declaration inheritance() const;

private:
    enum class kind
    {
        string,
        file,
    };

    xml_source(kind source_kind, std::string input)
            : m_kind(source_kind)
            , m_input(std::move(input))
    {
    }

    kind              m_kind;
    std::string       m_input;
    std::string       m_space_name;
    schema_projection m_projection;
    // Set during pull(); shared_ptr so inheritance() can read the root after
    // pull() returns without copying the arena.
    std::shared_ptr<xml::document_arena> m_arena;

    expected<void, config_source_error> read_once();
};

}

#endif
