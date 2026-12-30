#ifndef HPP_GUARD_NUCLEUS_CONFIG_SOURCE_SOURCE_HANDLE_H
#define HPP_GUARD_NUCLEUS_CONFIG_SOURCE_SOURCE_HANDLE_H

#include "nucleus/config_source/config_source.h"
#include "nucleus/config_source/source_concept.h"
#include "nucleus/config_source/inherit_declaration.h"

#include "nucleus/error.h"
#include "nucleus/expected.h"
#include "nucleus/capability.h"

#include <memory>
#include <cassert>
#include <cstddef>
#include <utility>

namespace nucleus {

class cli_ordinal;
class strain_ledger;
class ordinal_instances;

// Move-only value type that erases a concept-satisfying source behind a manual vtable.
// Erasure hides (does not remove) the vtable dispatch; the dispatch cost equals today's virtual.
class source_handle
{
public:
    // Constructs a handle owning a moved-in source. Constrained to concept-satisfying types.
    template<config_source S>
    explicit source_handle(S s)
            : m_self(std::make_unique<model<S>>(std::move(s)))
    {
    }

    source_handle(source_handle &&) noexcept            = default;
    source_handle &operator=(source_handle &&) noexcept = default;

    source_handle(const source_handle &)            = delete;
    source_handle &operator=(const source_handle &) = delete;

    ~source_handle() = default;

    // A moved-from handle is empty. Debug builds assert on any dispatch through it; release builds refuse the pull
    // and answer the other members as a source with no capabilities, no inheritance and no projection would.
    bool valid() const { return m_self != nullptr; }

    capability_descriptor capabilities() const
    {
        assert(valid() && "capabilities() on a moved-from source_handle");
        if(!valid())
            return {};
        return m_self->do_caps();
    }

    void apply_projection(const schema_projection &p)
    {
        assert(valid() && "apply_projection() on a moved-from source_handle");
        if(!valid())
            return;
        m_self->do_project(p);
    }

    inherit_declaration inheritance() const
    {
        assert(valid() && "inheritance() on a moved-from source_handle");
        if(!valid())
            return {};
        return m_self->do_inherit();
    }

    config_source_result pull()
    {
        assert(valid() && "pull() on a moved-from source_handle");
        if(!valid())
            return unexpected(config_source_error{errc::unreadable_source, "pull() on a moved-from source_handle"});
        return m_self->do_pull();
    }

private:
    friend class cli_ordinal;
    friend class strain_ledger;
    friend class ordinal_instances;

    struct concept_t
    {
        concept_t()                                                         = default;
        concept_t(const concept_t &)                                        = default;
        concept_t &operator=(const concept_t &)                             = default;
        concept_t(concept_t &&)                                             = default;
        concept_t &operator=(concept_t &&)                                  = default;
        virtual ~concept_t()                                                = default;
        virtual capability_descriptor do_caps() const                       = 0;
        virtual void                  do_project(const schema_projection &) = 0;
        virtual inherit_declaration   do_inherit() const                    = 0;
        virtual config_source_result  do_pull()                             = 0;
        virtual bool                  models_document() const               = 0;
        virtual bool                  patches_by_plain_ordinal() const      = 0;
        virtual std::size_t           anchor_depth() const                  = 0;
    };

    template<class S>
    struct model final : concept_t
    {
        explicit model(S s)
                : m_src(std::move(s))
        {
        }

        capability_descriptor do_caps() const override { return m_src.capabilities(); }

        void do_project(const schema_projection &p) override
        {
            if constexpr(projects_source<S>)
                m_src.apply_projection(p);
            // else no-op: flat sources ignore projections
        }

        inherit_declaration do_inherit() const override
        {
            if constexpr(inheriting_source<S>)
                return m_src.inheritance();
            else
                return {};
        }

        config_source_result do_pull() override { return m_src.pull(); }

        bool models_document() const override { return projects_source<S> || inheriting_source<S>; }

        bool patches_by_plain_ordinal() const override { return detail::patches_by_plain_ordinal<S>; }

        std::size_t anchor_depth() const override
        {
            if constexpr(detail::patches_by_plain_ordinal<S>)
                return m_src.anchor_depth();
            else
                return 0;
        }

        S m_src;
    };

    std::unique_ptr<concept_t> m_self;

    // Only a source that reads documents has a use for the schema's projection or names a parent, so either tells it from a flat one.
    bool models_document() const { return valid() && m_self->models_document(); }

    bool patches_by_plain_ordinal() const { return valid() && m_self->patches_by_plain_ordinal(); }

    std::size_t anchor_depth() const { return valid() ? m_self->anchor_depth() : 0; }
};

}

#endif
