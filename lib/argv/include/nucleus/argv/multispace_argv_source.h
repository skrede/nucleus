#ifndef HPP_GUARD_NUCLEUS_ARGV_MULTISPACE_ARGV_SOURCE_H
#define HPP_GUARD_NUCLEUS_ARGV_MULTISPACE_ARGV_SOURCE_H

#include "nucleus/argv/argv_source.h"
#include "nucleus/argv/cli_surface.h"

#include "nucleus/argv/detail/multispace_routing.h"

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"
#include "nucleus/log_sink.h"
#include "nucleus/capability.h"

#include "nucleus/config_source/config_source.h"

#include "nucleus/keyspace/entry.h"
#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"

#include "nucleus/config_source/argv/key_recognizer.h"

#include "nucleus/utility/escaped_text.h"

#include "nucleus/schema/cli_flag.h"

#include <memory>
#include <string>
#include <vector>
#include <utility>
#include <string_view>

namespace nucleus {

// Partitions one argv token vector across named config spaces by the flag's
// first path segment. Every flag MUST begin with a registered space name as its
// first segment (e.g. --alpha-x=1 for space "alpha" with delimiter "-"); a flag
// whose first segment names NO registered space is a loud pull error. Flags
// addressed to another registered space are silently skipped by the current view.
// A view shares the tokens and the live space list with its source and keeps them
// alive after the source is moved or destroyed; a copy of the source gets its own.
class multispace_argv_source
{
    using state = argv::detail::multispace_state;

public:
    explicit multispace_argv_source(std::vector<std::string> args)
            : m_state(std::make_shared<state>(state{std::move(args), {}}))
    {
    }

    multispace_argv_source(const multispace_argv_source &other)
            : m_state(other.m_state ? std::make_shared<state>(*other.m_state) : nullptr)
    {
    }

    multispace_argv_source(multispace_argv_source &&) noexcept = default;

    ~multispace_argv_source() = default;

    multispace_argv_source &operator=(const multispace_argv_source &other)
    {
        if(this == &other)
            return *this;
        if(!m_state)
            m_state = std::make_shared<state>();
        *m_state = other.m_state ? *other.m_state : state{};
        return *this;
    }

    multispace_argv_source &operator=(multispace_argv_source &&) noexcept = default;

    multispace_argv_source &register_space(std::string name)
    {
        if(!m_state)
            m_state = std::make_shared<state>();
        m_state->spaces.push_back(std::move(name));
        return *this;
    }

    class space_view
    {
    public:
        space_view &recognize_with(key_recognizer recognizer)
        {
            m_recognizer = std::move(recognizer);
            return *this;
        }

        space_view &delimit_with(cli_delimiter delimiter)
        {
            m_delimiter = std::move(delimiter);
            return *this;
        }

        space_view &anchor_at(key_path anchor)
        {
            m_anchor = std::move(anchor);
            return *this;
        }

        space_view &policy(unknown_key_policy p) noexcept
        {
            m_policy = p;
            return *this;
        }

        space_view &log_to(log_sink &sink) noexcept
        {
            m_log = &sink;
            return *this;
        }

        static capability_descriptor descriptor() noexcept
        {
            return capability_descriptor{capability::nesting, capability::duplicate_keys};
        }

        static capability_descriptor capabilities() { return descriptor(); }

        config_source_result pull()
        {
            if(!m_state)
                return unexpected(config_source_error{errc::unreadable_source, "pull() on a moved-from space_view"});
            config_source_batch batch;
            batch.entries.reserve(m_state->args.size());
            for(const std::string &token : m_state->args)
                if(auto routed = route(token, batch); !routed)
                    return unexpected(std::move(routed).error());
            return batch;
        }

    private:
        friend class multispace_argv_source;

        std::shared_ptr<const state> m_state;
        std::string                  m_target;
        cli_delimiter                m_delimiter;
        key_path                     m_anchor;
        key_recognizer               m_recognizer;
        unknown_key_policy           m_policy;
        log_sink                    *m_log;

        space_view(std::shared_ptr<const state> shared, std::string target)
                : m_state(std::move(shared))
                , m_target(std::move(target))
                , m_delimiter()
                , m_anchor()
                , m_recognizer()
                , m_policy(unknown_key_policy::strict)
                , m_log(nullptr)
        {
        }

        expected<void, config_source_error> route(const std::string &token, config_source_batch &batch) const
        {
            auto mapped = normalize_arg(token, m_delimiter);
            if(!mapped)
                return unexpected(config_source_error{errc::malformed_source, std::move(mapped).error()});
            const key_path &path = mapped.value().key;
            if(path.size() < 2)
                return argv::detail::route_bare_flag(*m_state, token, path);
            if(path.front() == m_target)
                return take(token, path, std::move(mapped.value().value), batch);
            if(argv::detail::is_registered_space(*m_state, path.front()))
                return {};
            return unexpected(argv::detail::unaddressed_flag(*m_state, token, path.front()));
        }

        expected<void, config_source_error>
        take(const std::string &token, const key_path &path, std::string text, config_source_batch &batch) const
        {
            key_path stripped = path.relative_to(key_path(std::vector<std::string>{path.front()}));
            if(!m_anchor.empty())
                stripped = m_anchor.join(stripped);
            if(m_recognizer && !m_recognizer(stripped))
            {
                if(m_policy == unknown_key_policy::strict)
                    return unexpected(config_source_error{errc::schema_violation,
                                                          nucleus::format("unknown CLI flag '{}' maps to undeclared key '{}'", token, stripped.str())});
                if(m_log)
                    m_log->log(log_level::warn,
                               nucleus::format("unknown CLI flag '{}'; lenient mode -- stored as string at '{}'", token,
                                               stripped.str()));
            }
            batch.entries.push_back(make_entry(stripped.str(), value::owned(std::move(text)), descriptor()));
            return {};
        }
    };

    expected<space_view, error> for_space(std::string_view name)
    {
        if(m_state && argv::detail::is_registered_space(*m_state, name))
            return space_view(m_state, std::string(name));
        return unexpected(error{errc::malformed_source, nucleus::format(
            "multispace_argv_source: '{}' is not a registered space name", escaped_text(name))});
    }

private:
    std::shared_ptr<state> m_state;
};

}

#endif
