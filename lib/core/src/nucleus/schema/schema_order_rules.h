#ifndef HPP_GUARD_NUCLEUS_SCHEMA_SCHEMA_ORDER_RULES_H
#define HPP_GUARD_NUCLEUS_SCHEMA_SCHEMA_ORDER_RULES_H

#include "nucleus/schema/schema.h"
#include "nucleus/schema/schema_attach_rules.h"
#include "nucleus/schema/schema_defined_nodes.h"

#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/keyspace/key_path.h"

#include "nucleus/utility/escaped_text.h"

#include <span>
#include <utility>
#include <algorithm>
#include <string_view>

namespace nucleus {

inline schema_attach_result check_no_key_beneath_repeated(const schema_element           &el,
                                                          std::span<const schema_element> declared)
{
    if(!el.repeated)
        return {};
    const key_path at  = el.declared_path();
    const auto     key = std::ranges::find_if(declared, [&](const schema_element &e)
                                              { return e.identity && e.container().starts_with(at); });
    if(key == declared.end())
        return {};
    return unexpected(nucleus::format("schema element '{}' cannot be repeated: the primary key '{}' is declared beneath it",
                                      escaped_text(el.name), escaped_text(key->declared_path().str())));
}

inline bool carries_value(const schema_element &el) { return el.required || el.identity || el.unique; }

inline std::string_view valued_flag(const schema_element &el)
{
    if(el.identity)
        return "a primary key";
    return el.required ? "required" : "unique";
}

// A container carries no value, so an element that has to carry one can never become a container.
inline schema_attach_result check_valued_has_no_child(const schema_element &el, const schema_defined_nodes &defined)
{
    if(!carries_value(el) || !defined.has_child(el.declared_path().str()))
        return {};
    return unexpected(nucleus::format(
            "schema element '{}' cannot be {}: a path is already declared beneath it, and a container carries no value",
            escaped_text(el.name), valued_flag(el)));
}

inline std::pair<std::string_view, std::string_view> valued_ancestor(const schema_element &el)
{
    if(el.identity)
        return {"primary key", "no instance could state its key"};
    if(el.required)
        return {"required element", "'required' on it can never be satisfied"};
    return {"unique element", "'unique' on it can never compare a value"};
}

// `subject` names the new declaration as the message does, such as "element 'port'".
inline schema_attach_result check_not_under_valued(const key_path &path, std::string_view subject,
                                                   std::span<const schema_element> declared)
{
    const key_path container = path.parent();
    const auto     ancestor  = std::ranges::find_if(declared, [&](const schema_element &e)
                                                    { return carries_value(e) && container.starts_with(e.declared_path()); });
    if(ancestor == declared.end())
        return {};
    const auto [kind, consequence] = valued_ancestor(*ancestor);
    return unexpected(nucleus::format("schema {} cannot be declared under {} '{}': a container carries no value, so {}",
                                      subject, kind, escaped_text(ancestor->declared_path().str()), consequence));
}

// Each rule needs two declarations, so it is judged from whichever of them arrives last.
inline schema_attach_result check_registration_order(const schema_element           &el,
                                                     std::span<const schema_element> declared,
                                                     const schema_defined_nodes     &defined)
{
    if(auto r = check_no_repeated_ancestor(el, declared); !r)
        return r;
    if(auto r = check_not_under_valued(el.declared_path(), nucleus::format("element '{}'", escaped_text(el.name)), declared); !r)
        return r;
    if(auto r = check_no_key_beneath_repeated(el, declared); !r)
        return r;
    return check_valued_has_no_child(el, defined);
}

}

#endif
