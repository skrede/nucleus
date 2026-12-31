#ifndef HPP_GUARD_NUCLEUS_RESOLVE_REFERENCE_RESOLUTION_H
#define HPP_GUARD_NUCLEUS_RESOLVE_REFERENCE_RESOLUTION_H

#include "nucleus/resolve/resolve_types.h"

#include "nucleus/error.h"
#include "nucleus/expected.h"

#include "nucleus/detail/message_format.h"

#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"

#include "nucleus/tokenizer/resolve_error.h"
#include "nucleus/tokenizer/expansion_guard.h"
#include "nucleus/tokenizer/substitution_budget.h"
#include "nucleus/tokenizer/tree_resolver_scope.h"
#include "nucleus/tokenizer/tree_tokenizer_registry.h"

#include <limits>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <optional>
#include <functional>
#include <string_view>
#include <unordered_map>

namespace nucleus {

// Pass-2 tree-reference resolution. It BORROWS the building keyspace it reads
// and writes back into, the tree tokenizer registry a token's category may name,
// and the load-wide substitution count pass 1 has already charged against; the
// cross-leaf guard and the cache live for the duration of one resolve() call.
class reference_resolution
{
public:
    reference_resolution(keyspace &building, const tree_tokenizer_registry &tree_tokenizer, substitution_budget &budget)
            : m_building(building)
            , m_tree_tokenizer(tree_tokenizer)
            , m_budget(budget)
            , m_dispatch_guard(default_expansion_depth_cap)
            , m_copies_left(std::numeric_limits<std::size_t>::max())
            , m_reaching_cb([](const key_path &) {})
    {
    }

    // Resolves every ${abs:} and ${rel:} token in the sliced keyspace in place. A token in a key segment is an error, a cross-leaf cycle
    // and the substitution budget stop the expansion, and ?? falls through on missing_field alone.
    expected<void, resolve_fold_error> resolve()
    {
        if(auto scanned = scan_structural_keys(); !scanned)
            return scanned;

        expansion_guard                              leaf_guard(default_reference_depth_cap);
        std::unordered_map<std::string, std::string> resolved_cache;

        // Snapshot the paths: resolving writes back through m_building.set().
        const std::vector<key_path> all_paths = m_building.paths();
        for(const key_path &kp : all_paths)
            if(auto one = resolve_leaf(kp, leaf_guard, resolved_cache); !one)
                return one;
        return {};
    }

    // Resolves only `leaf` and what it reads, each path shown to `reaching` first, until references have copied more than `copied_bytes`.
    token_result resolved(const key_path &leaf, std::size_t copied_bytes, std::function<void(const key_path &)> reaching)
    {
        m_copies_left = copied_bytes;
        m_reaching_cb = std::move(reaching);
        expansion_guard                              leaf_guard(default_reference_depth_cap);
        std::unordered_map<std::string, std::string> resolved_cache;
        if(auto one = resolve_one_leaf(leaf, leaf_guard, resolved_cache); !one)
            return unexpected(std::move(one).error());
        const auto at = resolved_cache.find(leaf.str());
        if(at == resolved_cache.end())
            return unexpected(resolve_error(resolve_errc::missing_field, detail::message("no value at '{}'", leaf.str())));
        return at->second;
    }

private:
    keyspace                      &m_building;
    const tree_tokenizer_registry &m_tree_tokenizer;
    substitution_budget           &m_budget;
    // The tokenizer-dispatch chain, keyed on category.field. It spans the whole
    // depth-first expansion rather than one leaf, so a hop to another leaf cannot
    // reset it and the reachable nesting is the cap rather than its product with
    // the cross-leaf cap. It stays separate from the cross-leaf chain, so a token
    // label and a key path never appear in one cycle report.
    expansion_guard                       m_dispatch_guard;
    std::size_t                           m_copies_left;
    std::function<void(const key_path &)> m_reaching_cb;

    // The tree shape is frozen by slice(), so a reference may only appear in a
    // value; one in a key segment would make the tree untraversable.
    expected<void, resolve_fold_error> scan_structural_keys() const
    {
        for(const key_path &kp : m_building.paths())
            for(const std::string &seg : kp.segments())
                if(seg.find("${") != std::string::npos)
                    return unexpected(error{errc::unresolved_token,
                                            detail::message("reference in structural key position: '{}'",
                                                            kp.str())});
        return {};
    }

    // The pass's per-leaf step: skips a leaf carrying no token, and lifts the
    // recursive resolver's resolve_error into the error the stage reports.
    expected<void, resolve_fold_error>
    resolve_leaf(const key_path &kp, expansion_guard &leaf_guard,
                 std::unordered_map<std::string, std::string> &resolved_cache)
    {
        const value *v = m_building.find(kp);
        if(v == nullptr || v->text().find("${") == std::string_view::npos)
            return {};
        auto one = resolve_one_leaf(kp, leaf_guard, resolved_cache);
        if(one)
            return {};
        return unexpected(error{errc::unresolved_token,
                                detail::message("reference resolution failed for '{}': {}",
                                                kp.str(), one.error().message)});
    }

    // Recursive single-leaf resolver: resolves `kp`'s value by first ensuring
    // every leaf it references is itself resolved (depth-first). Returns a
    // resolve_error rather than a resolve_fold_error so it composes with the
    // ensure_resolved_fn callback type tree_resolver_scope takes.
    expected<void, resolve_error>
    resolve_one_leaf(const key_path &kp, expansion_guard &leaf_guard,
                     std::unordered_map<std::string, std::string> &resolved_cache)
    {
        const std::string                     path_str = kp.str();
        const std::optional<std::string_view> text     = pending_text(kp, path_str, resolved_cache);
        if(!text.has_value())
            return {};
        // Enter the cross-leaf guard -- it detects A -> B -> A cycles, and must
        // stay entered for the whole depth-first expansion below.
        auto guard_scope = leaf_guard.enter(path_str);
        if(!guard_scope)
            return unexpected(std::move(guard_scope).error());
        return expand_leaf(kp, text.value(), leaf_guard, resolved_cache);
    }

    // The value awaiting expansion at `kp`, or nothing when the leaf is already
    // resolved in this pass, is absent, or carries no token. After the pass-1
    // fold any remaining ${ is a tree-access token pass-1 left verbatim, so a
    // leaf without one is final and is cached as it stands.
    std::optional<std::string_view>
    pending_text(const key_path &kp, const std::string &path_str,
                 std::unordered_map<std::string, std::string> &resolved_cache) const
    {
        if(resolved_cache.contains(path_str))
            return std::nullopt;
        const value *v = m_building.find(kp);
        if(v == nullptr)
            return std::nullopt;
        const std::string_view text = v->text();
        if(text.find("${") != std::string_view::npos)
            return text;
        resolved_cache[path_str] = std::string(text);
        return std::nullopt;
    }

    expected<void, resolve_error>
    expand_leaf(const key_path &kp, std::string_view text,
                expansion_guard                              &leaf_guard,
                std::unordered_map<std::string, std::string> &resolved_cache)
    {
        ensure_resolved_fn ensure = [&](const key_path &target) -> expected<void, resolve_error>
        {
            m_reaching_cb(target);
            auto one = resolve_one_leaf(target, leaf_guard, resolved_cache);
            return one ? charge_copy(target) : one;
        };
        tree_resolver_scope scope(m_building, kp, m_budget, m_dispatch_guard,
                                  std::move(ensure), &m_tree_tokenizer);
        auto                resolved = scope.resolve_value(text);
        if(!resolved)
            return unexpected(std::move(resolved).error());
        resolved_cache[kp.str()] = resolved.value();
        m_building.set(kp, value::owned(std::move(resolved).value()));
        return {};
    }

    expected<void, resolve_error> charge_copy(const key_path &target)
    {
        const value      *held   = m_building.find(target);
        const std::size_t copied = held == nullptr ? 0 : held->text().size();
        if(copied > m_copies_left)
            return unexpected(resolve_error(resolve_errc::budget_exceeded, "references copy too much text"));
        m_copies_left -= copied;
        return {};
    }
};

}

#endif
