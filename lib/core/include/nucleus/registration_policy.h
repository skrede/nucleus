#ifndef HPP_GUARD_NUCLEUS_REGISTRATION_POLICY_H
#define HPP_GUARD_NUCLEUS_REGISTRATION_POLICY_H

#include "nucleus/identity.h"

#include <string>
#include <cstdint>
#include <utility>
#include <string_view>

namespace nucleus {

// Identifies which registry surface a registration is bound for. The core does
// not branch on the owner token, but a host policy may legitimately apply
// different rules per surface, so the kind is surfaced to the seam.
enum class registration_kind : std::uint8_t
{
    schema,
    tokenizer,
    config_source,
    converter,
};

constexpr std::string_view to_string(registration_kind kind)
{
    switch(kind)
    {
        case registration_kind::schema:        return "schema";
        case registration_kind::tokenizer:     return "tokenizer";
        case registration_kind::config_source: return "source";
        case registration_kind::converter:     return "converter";
    }
    return "unknown";
}

// The context a registration-policy seam sees before a registration commits.
// It carries the opaque owner token (which the host may interpret -- it is the
// host's own meaning) and the surface kind, but never the core's interpretation
// of either.
struct registration_request
{
    registration_kind kind{};
    owner_token       owner;
};

// The verdict a policy returns. accept lets the registration commit; reject
// stops it with a host-supplied reason, whose control characters and line breaks
// the core shows as escapes.
class policy_verdict
{
public:
    static policy_verdict accept() { return policy_verdict{true, {}}; }

    static policy_verdict reject(std::string reason)
    {
        return policy_verdict{false, std::move(reason)};
    }

    bool               accepted() const { return m_accepted; }
    const std::string &reason() const { return m_reason; }

private:
    policy_verdict(bool accepted, std::string reason)
            : m_accepted(accepted)
            , m_reason(std::move(reason))
    {
    }

    bool        m_accepted;
    std::string m_reason;
};

// The default accepts everything, and the engine keeps its own rules: well-formed names and
// paths, non-empty callables, the reserved tree-tokenizer names, the `nucleus` identity-group
// prefix and the builder seal. The seal and install_tree_tokenizer's reserved category are checked
// before the policy is consulted and every other rule after it, so an accepted registration can
// still be refused.
class registration_policy
{
public:
    registration_policy()          = default;
    virtual ~registration_policy() = default;

    virtual policy_verdict review(const registration_request &request)
    {
        (void)request;
        return policy_verdict::accept();
    }

protected:
    registration_policy(const registration_policy &)            = default;
    registration_policy &operator=(const registration_policy &) = default;
    registration_policy(registration_policy &&)                 = default;
    registration_policy &operator=(registration_policy &&)      = default;
};

}

#endif
