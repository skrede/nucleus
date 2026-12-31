#ifndef HPP_GUARD_NUCLEUS_XML_DOCUMENT_BUILDER_H
#define HPP_GUARD_NUCLEUS_XML_DOCUMENT_BUILDER_H

#include "xml_rendering.h"
#include "document_limits.h"

#include "nucleus/error.h"
#include "nucleus/expected.h"

#include "nucleus/detail/message_format.h"

#include "nucleus/keyspace/key_path.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace nucleus::xml {

// Paths have to come in the order of their ordinal_sort_key. It compares segment by segment, so everything beneath one element comes
// together, and a new path is compared with the open elements only, never with the siblings before it.
class document_builder
{
    struct open_element
    {
        std::string    segment;
        std::string    last_child;
        pugi::xml_node node;
        bool           has_value;
    };

public:
    explicit document_builder(const std::string &space_name)
            : m_open()
            , m_named(!space_name.empty())
            , m_roots(0)
            , m_document()
    {
        m_open.push_back({"", "", m_named ? m_document.append_child(space_name.c_str()) : m_document.root(), false});
    }

    // Opens the first `elements` segments. `read_path` is the path under which the reader will judge the length.
    expected<void, error> open(const std::string &key, const std::vector<std::string> &segments, std::size_t elements, std::string_view read_path)
    {
        if(auto valid = check_limits(key, segments.size() - 1, read_path); !valid)
            return valid;
        return descend(key, segments, elements);
    }

    // Opens every segment, the last one as a container that stays empty.
    expected<void, error> open_empty(const std::string &key, const std::vector<std::string> &segments, std::string_view read_path)
    {
        if(auto valid = check_limits(key, segments.size(), read_path); !valid)
            return valid;
        return descend(key, segments, segments.size());
    }

    // The reader drops white space that stands alone, unless it stands in CDATA. A carriage return goes out as a reference, which is
    // no white space to the reader and which CDATA cannot hold.
    void put_value(const std::string &value)
    {
        const bool whitespace = !value.empty() && value.find_first_not_of(" \t\n") == std::string::npos;
        m_open.back().node.append_child(whitespace ? pugi::node_cdata : pugi::node_pcdata).set_value(value.c_str());
        m_open.back().has_value = true;
    }

    void put_attribute(const std::string &name, const std::string &value)
    {
        m_open.back().node.append_attribute(name.c_str()).set_value(value.c_str());
    }

    expected<std::string, error> text(unsigned int flags) const
    {
        if(!m_named && m_roots != 1)
            return unexpected(error{errc::malformed_source, detail::message("xml emit: an XML document has one root element, and this one would have {}; give a space name, which then names the root", m_roots == 0 ? "none" : std::to_string(m_roots))});
        return serialize_xml(m_document, flags);
    }

private:
    std::vector<open_element> m_open;
    bool                      m_named;
    std::size_t               m_roots;
    pugi::xml_document        m_document;

    // The root has depth 0, and the reader does not judge the depth of a leaf.
    expected<void, error> check_limits(const std::string &key, std::size_t containers, std::string_view read_path) const
    {
        if(containers + (m_named ? 1 : 0) > max_element_depth + 1)
            return unexpected(xml_incompatible(key, detail::message("its elements nest deeper than the {} levels that the reader takes", max_element_depth)));
        if(exceeds_path_length(read_path))
            return unexpected(xml_incompatible(key, detail::message("its path is longer than the {} characters that the reader takes", max_path_length)));
        return {};
    }

    expected<void, error> descend(const std::string &key, const std::vector<std::string> &segments, std::size_t elements)
    {
        std::size_t at = 0;
        while(at < elements && at + 1 < m_open.size() && m_open[at + 1].segment == segments[at])
            ++at;
        m_open.erase(m_open.begin() + static_cast<std::ptrdiff_t>(at) + 1, m_open.end());
        for(; at < elements; ++at)
            if(auto appended = append(key, segments, at); !appended)
                return appended;
        return {};
    }

    expected<void, error> append(const std::string &key, const std::vector<std::string> &segments, std::size_t at)
    {
        open_element &parent = m_open.back();
        if(parent.has_value)
            return unexpected(xml_incompatible(key, detail::message("it stands beneath '{}', which has a value, and an element holds text or elements, not both", document_path_prefix(segments, at, false))));
        if(auto valid = check_sibling(key, segments, at); !valid)
            return valid;
        parent.last_child = segments[at];
        if(m_open.size() == 1)
            ++m_roots;
        const std::string name(key_path::base_name(segments[at]));
        m_open.push_back({segments[at], "", parent.node.append_child(name.c_str()), false});
        return {};
    }

    expected<void, error> check_sibling(const std::string &key, const std::vector<std::string> &segments, std::size_t at) const
    {
        const std::string &segment = segments[at];
        const std::string &before  = m_open.back().last_child;
        const bool         again   = key_path::base_name(before) == key_path::base_name(segment);
        const bool         indexed = key_path::is_indexed_segment(segment);
        if(again && !(indexed && key_path::is_indexed_segment(before)))
            return unexpected(xml_incompatible(key, detail::message("'{}' stands beside itself with and without an ordinal", document_path_prefix(segments, at + 1, true))));
        const std::uint64_t next = again ? key_path::ordinal_of(before) + 1 : 0;
        if(indexed && key_path::ordinal_of(segment) != next)
            return unexpected(xml_incompatible(document_path_prefix(segments, at + 1, false), detail::message("repeated container has an ordinal gap before instance {}", key_path::ordinal_of(segment))));
        return {};
    }
};

}

#endif
