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
#include <algorithm>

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

inline schema_attach_result check_required_has_no_child(const schema_element &el, const schema_defined_nodes &defined)
{
    if(!el.required || !defined.has_child(el.declared_path().str()))
        return {};
    return unexpected(nucleus::format(
            "schema element '{}' cannot be required: a path is already declared beneath it, and a container carries no value",
            escaped_text(el.name)));
}

inline schema_attach_result check_path_not_under_required(const key_path                 &path,
                                                          std::span<const schema_element> declared)
{
    const key_path container = path.parent();
    const auto     ancestor  = std::ranges::find_if(declared, [&](const schema_element &e)
                                                    { return e.required && container.starts_with(e.declared_path()); });
    if(ancestor == declared.end())
        return {};
    return unexpected(nucleus::format(
            "schema path '{}' cannot be declared under required element '{}': a container carries no value, so 'required' on it can never be satisfied",
            escaped_text(path.str()), escaped_text(ancestor->declared_path().str())));
}

// Each rule needs two declarations, so it is judged from whichever of them arrives last.
inline schema_attach_result check_registration_order(const schema_element           &el,
                                                     std::span<const schema_element> declared,
                                                     const schema_defined_nodes     &defined)
{
    if(auto r = check_no_repeated_ancestor(el, declared); !r)
        return r;
    if(auto r = check_no_child_under_required(el, declared); !r)
        return r;
    if(auto r = check_no_key_beneath_repeated(el, declared); !r)
        return r;
    return check_required_has_no_child(el, defined);
}

}

#endif
