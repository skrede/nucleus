#ifndef HPP_GUARD_NUCLEUS_ARGV_ARGV_EMITTER_H
#define HPP_GUARD_NUCLEUS_ARGV_ARGV_EMITTER_H

#include "nucleus/argv/detail/argv_key_render.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/detail/flat_emitter.h"
#include "nucleus/detail/emission_record.h"
#include "nucleus/detail/emitter_delivery.h"

#include "nucleus/schema/cli_flag.h"

#include "nucleus/keyspace/key_path.h"

#include <string>
#include <ostream>
#include <string_view>

namespace nucleus::argv {

namespace detail {

inline std::string render_prefix(const cli_delimiter &delimiter,
                                 std::string_view     space_name)
{
    return space_name.empty()
            ? std::string("--")
            : std::string("--") + std::string(space_name) + delimiter.str();
}

}

inline expected<std::string, error> render_template(
        const config_space &space, const cli_delimiter &delimiter = {},
        const key_path &anchor = {}, std::string_view space_name = {})
{
    const detail::flag_spelling spelling{{}, anchor, delimiter, std::string(space_name)};
    return nucleus::detail::render_flat_template(
            space, detail::render_prefix(delimiter, space_name), anchor,
            [&spelling](const key_path &concrete, const key_path &path)
            {
                return detail::render_argv_key(concrete, path, spelling);
            });
}

inline expected<std::string, error> render_document(
        const config &config, const cli_delimiter &delimiter = {},
        const key_path &anchor = {}, std::string_view space_name = {})
{
    const nucleus::detail::emission_record &record = nucleus::detail::emission_record_of(config);
    const detail::flag_spelling             spelling{key_path::parse(record.keyed_container).value_or(key_path{}), anchor, delimiter, std::string(space_name)};
    return nucleus::detail::render_flat_document(
            config, detail::render_prefix(delimiter, space_name), anchor,
            [&spelling](const key_path &concrete, const key_path &path)
            {
                return detail::render_argv_key(concrete, path, spelling);
            },
            record.unwritten ? &*record.unwritten : nullptr);
}

inline expected<void, error> emit_template(
        const config_space &space, std::ostream &out,
        const cli_delimiter &delimiter = {}, const key_path &anchor = {},
        std::string_view space_name = {})
{
    return nucleus::detail::deliver_rendered(
            render_template(space, delimiter, anchor, space_name), out);
}

inline expected<void, error> emit_document(
        const config &config, std::ostream &out,
        const cli_delimiter &delimiter = {}, const key_path &anchor = {},
        std::string_view space_name = {})
{
    return nucleus::detail::deliver_rendered(
            render_document(config, delimiter, anchor, space_name), out);
}

struct emitter
{
    cli_delimiter delimiter;
    key_path      anchor;
    std::string   space_name;

    expected<std::string, error> render_template(const config_space &space) const
    {
        return nucleus::argv::render_template(space, delimiter, anchor, space_name);
    }

    expected<std::string, error> render_document(
            const config &config, const config_space &) const
    {
        return nucleus::argv::render_document(config, delimiter, anchor, space_name);
    }

    expected<void, error> emit_template(const config_space &space,
                                        std::ostream       &out) const
    {
        return nucleus::argv::emit_template(space, out, delimiter, anchor, space_name);
    }

    expected<void, error> emit_document(const config &config,
                                        std::ostream &out) const
    {
        return nucleus::argv::emit_document(config, out, delimiter, anchor, space_name);
    }
};

}

#endif
