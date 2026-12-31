#include "nucleus/tokenizer/tokenizer.h"

#include "nucleus/detail/message_format.h"

#include "nucleus/diagnostics/key_suggester.h"

#include <span>
#include <string>
#include <vector>
#include <utility>
#include <optional>
#include <algorithm>
#include <string_view>

namespace nucleus {

namespace {

expected<void, resolve_error> refuse_unknown_argument(std::string_view category, const token_function &fn, std::span<const token_argument> provided)
{
    std::vector<std::string> declared;
    declared.reserve(fn.params.size());
    for(const auto &spec : fn.params)
        declared.push_back(spec.name);

    for(const auto &arg : provided)
    {
        if(std::ranges::find(declared, arg.name) != declared.end())
            continue;
        const auto        near = suggest_keys(arg.name, declared, 1);
        const std::string hint = near.empty() ? std::string() : detail::message(" -- did you mean '{}'?", near.front());
        return unexpected(resolve_error(resolve_errc::unknown_argument, detail::message("unknown argument '{}' for '{}.{}'{}", arg.name, category, fn.name, hint)));
    }
    return {};
}

// Binds a call's named arguments against a function's declared arg_specs:
// rejects an unknown argument name (suggesting the nearest declared name), fills
// required/defaulted arguments, enforces the scalar-vs-list shape, and coerces
// every value to its declared type. The resulting named_args is what the resolver
// closure reads -- all per-argument validation happens here, once, at the boundary.
expected<named_args, resolve_error> bind_named_args(std::string_view                category,
                                                    const token_function           &fn,
                                                    std::span<const token_argument> provided)
{
    if(auto known = refuse_unknown_argument(category, fn, provided); !known)
        return unexpected(std::move(known).error());

    named_args out;
    for(const auto &spec : fn.params)
    {
        const token_argument *match = nullptr;
        for(const auto &arg : provided)
            if(arg.name == spec.name)
            {
                match = &arg;
                break;
            }

        if(match == nullptr)
        {
            if(spec.required)
                return unexpected(resolve_error(resolve_errc::missing_argument,
                                                detail::message("missing required argument '{}' for '{}.{}'",
                                                                spec.name, category, fn.name)));
            if(!spec.has_default)
                continue; // optional and absent: named_args::has() reports false
            auto coerced = coerce_scalar(spec.type, spec.name, spec.default_text);
            if(!coerced)
                return unexpected(std::move(coerced).error());
            out.add({spec.name, spec.is_list, {std::move(coerced).value()}});
            continue;
        }

        if(spec.is_list != match->is_list)
            return unexpected(resolve_error(resolve_errc::type_mismatch,
                                            detail::message("argument '{}' for '{}.{}' expects {}", spec.name, category, fn.name,
                                                            spec.is_list ? "a list value [ ... ]" : "a single value")));

        named_args::bound_arg bound{spec.name, spec.is_list, {}};
        bound.values.reserve(match->values.size());
        for(const auto &text : match->values)
        {
            auto coerced = coerce_scalar(spec.type, spec.name, text);
            if(!coerced)
                return unexpected(std::move(coerced).error());
            bound.values.push_back(std::move(coerced).value());
        }
        out.add(std::move(bound));
    }
    return out;
}

}

token_result tokenizer::resolve_field(std::string_view name) const
{
    for(const auto &field : m_fields)
        if(field.name == name)
            return field.resolve();
    if(m_wildcard)
        return m_wildcard(name);
    return unexpected(resolve_error(resolve_errc::missing_field,
                                    detail::message("'{}' has no field '{}'", m_category, name)));
}

std::optional<std::string_view> tokenizer::has_empty_resolver() const
{
    for(const token_field &field : m_fields)
        if(!field.resolve)
            return field.name;
    for(const token_function &fn : m_functions)
        if(!fn.resolve)
            return fn.name;
    return std::nullopt;
}

token_result tokenizer::resolve_function(std::string_view                name,
                                         std::span<const token_argument> args) const
{
    for(const auto &fn : m_functions)
        if(fn.name == name)
        {
            auto bound = bind_named_args(m_category, fn, args);
            if(!bound)
                return unexpected(std::move(bound).error());
            return fn.resolve(bound.value());
        }
    return unexpected(resolve_error(resolve_errc::unknown_function,
                                    detail::message("'{}' has no function '{}'", m_category, name)));
}

}
