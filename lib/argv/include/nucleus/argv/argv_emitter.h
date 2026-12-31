#ifndef HPP_GUARD_NUCLEUS_ARGV_ARGV_EMITTER_H
#define HPP_GUARD_NUCLEUS_ARGV_ARGV_EMITTER_H

#include "nucleus/argv/detail/argv_key_render.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/detail/flag_anchor.h"
#include "nucleus/detail/flat_emitter.h"
#include "nucleus/detail/message_format.h"
#include "nucleus/detail/emission_record.h"
#include "nucleus/detail/emitter_delivery.h"

#include "nucleus/query/schema_query_context.h"

#include "nucleus/schema/schema.h"
#include "nucleus/schema/cli_flag.h"

#include "nucleus/keyspace/key_path.h"

#include <string>
#include <ostream>
#include <utility>
#include <optional>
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

// Judged on the anchor as given, so that a refusal names that one and not its canonical form.
inline expected<void, error> check_template_anchor(const config_space &space, const schema_query_context &schema, const key_path &anchor)
{
    if(const std::optional<std::string> element = nucleus::detail::misplaced_ordinal(schema, anchor))
        return unexpected(error{errc::malformed_source,
                                nucleus::detail::message("argv render: the anchor '{}' carries an ordinal on '{}', which is neither a repeated container nor the one with the primary key",
                                                         anchor.str(), *element)});
    const key_path canonical = nucleus::detail::canonical_anchor(anchor);
    for(const schema_element &element : space.schema_elements())
        if(nucleus::detail::is_flat_leaf(element, schema) && element.declared_path() == canonical)
            return unexpected(nucleus::detail::anchor_on_scalar(anchor, canonical));
    return {};
}

}

inline expected<std::string, error> render_template(
        const config_space &space, const cli_delimiter &delimiter = {},
        const key_path &anchor = {}, std::string_view space_name = {})
{
    const schema_query_context schema = space.query_context();
    if(auto valid = detail::check_template_anchor(space, schema, anchor); !valid)
        return unexpected(std::move(valid).error());
    const key_path              canonical = nucleus::detail::canonical_anchor(anchor);
    const detail::flag_spelling spelling{false, {}, canonical, delimiter, std::string(space_name)};
    if(auto valid = detail::check_space_name(spelling); !valid)
        return unexpected(std::move(valid).error());
    auto rendered = nucleus::detail::render_flat_template(
            space, detail::render_prefix(delimiter, space_name), canonical,
            [&spelling](const key_path &concrete, const key_path &path)
            {
                return detail::render_argv_key(concrete, path, spelling);
            });
    // What cannot be rendered is refused also where no flag is listed.
    if(rendered && nucleus::detail::leaves_ordinal_out(schema, anchor))
        return std::string{};
    return rendered;
}

inline expected<std::string, error> render_document(
        const config &config, const cli_delimiter &delimiter = {},
        const key_path &anchor = {}, std::string_view space_name = {})
{
    const nucleus::detail::emission_record &record = nucleus::detail::emission_record_of(config);
    const detail::flag_spelling             spelling{record.without_schema, key_path::parse(record.keyed_container).value_or(key_path{}), anchor, delimiter, std::string(space_name)};
    return nucleus::detail::render_flat_document(
            config, detail::render_prefix(delimiter, space_name), anchor,
            [&spelling](const key_path &concrete, const key_path &path)
            {
                return detail::render_argv_key(concrete, path, spelling);
            });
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
