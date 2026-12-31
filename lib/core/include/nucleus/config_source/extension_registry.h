#ifndef HPP_GUARD_NUCLEUS_CONFIG_SOURCE_EXTENSION_REGISTRY_H
#define HPP_GUARD_NUCLEUS_CONFIG_SOURCE_EXTENSION_REGISTRY_H

#include "nucleus/config_source/source_handle.h"

#include "nucleus/error.h"
#include "nucleus/expected.h"
#include "nucleus/identity.h"

#include "nucleus/detail/message_format.h"

#include <map>
#include <memory>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <variant>
#include <optional>
#include <algorithm>
#include <functional>
#include <string_view>
#include <initializer_list>

namespace nucleus {

// Builds a source handle for a concrete file path. A parser registration carries
// one of these; discovery invokes it to turn a found path into a live source.
// The core stays format-neutral: it never names a parser, only stores the host's factory.
using parser_factory = std::function<source_handle(const std::string &path)>;

// The error a registration can produce.
using extension_error = error;

using extension_result = expected<void, extension_error>;

// Maps each file extension to exactly one parser.
//
// A parser may claim several extensions (one parser claims ".cfg" and
// ".conf", say). But each extension resolves to exactly one parser: a second
// registration claiming an already-claimed extension is a registration-time
// error that names the conflicting owner tokens, never a silent overwrite. The
// registry is pure mechanism -- it stores host factories and host owner tokens
// and interprets neither.
class extension_registry
{
public:
    extension_registry() = default;

    // Registers a parser that claims `extensions`. Each extension is normalized
    // to start with a single dot. If any requested extension is already claimed,
    // the whole registration is rejected (atomic: nothing is committed) with a
    // message naming the surface.
    extension_result claim(std::initializer_list<std::string_view> extensions,
                           parser_factory                          factory,
                           owner_token                             owner = {})
    {
        if(!factory)
            return unexpected(extension_error{errc::rejected_registration, "parser factory is empty; claiming an extension needs a callable that builds its source"});
        std::vector<std::string> normalized;
        normalized.reserve(extensions.size());
        for(const std::string_view ext : extensions)
        {
            std::string key = normalize(ext);
            if(auto it = m_parsers.find(key); it != m_parsers.end())
            {
                return unexpected(extension_error{errc::rejected_registration,
                                                  detail::message(
                                                          "extension '{}' is already claimed by {} parser",
                                                          key, it->second.owner == owner ? "the same" : "another")});
            }
            // A double claim within one call would make the map silently drop the second emplace, so it is refused
            // here, before anything is committed.
            if(std::find(normalized.begin(), normalized.end(), key) != normalized.end())
                return unexpected(extension_error{errc::rejected_registration,
                                                  detail::message(
                                                          "extension '{}' is claimed twice in the same registration", key)});
            normalized.push_back(std::move(key));
        }

        const entry claimed{std::move(factory), std::move(owner)};
        for(std::string &key : normalized)
            m_parsers.emplace(std::move(key), claimed);
        return extension_result();
    }

    bool claims(std::string_view extension) const
    {
        return m_parsers.find(normalize(extension)) != m_parsers.end();
    }

    // Builds a source handle for `path` if its extension is claimed; nullopt otherwise.
    // The extension is the final dot-suffix of the path's last segment.
    std::optional<source_handle> open(const std::string &path) const
    {
        auto it = m_parsers.find(extension_of(path));
        if(it == m_parsers.end())
            return std::nullopt;
        return it->second.factory(path);
    }

    // The set of extensions currently claimed, in canonical form. Discovery reads
    // this to build its candidate set -- it never enumerates arbitrary extensions
    // of its own, only the ones a host registered here.
    std::vector<std::string> extensions() const
    {
        std::vector<std::string> keys;
        keys.reserve(m_parsers.size());
        for(const auto &[key, parser] : m_parsers)
            keys.push_back(key);
        return keys;
    }

    std::size_t size() const { return m_parsers.size(); }

    // Normalizes an extension to a leading-dot, lower-effort canonical form. An
    // empty string maps to "" (no extension). Exposed so discovery shares the
    // exact same normalization.
    //
    // Case-sensitive: ".CFG" and ".cfg" are distinct keys. On case-insensitive
    // filesystems (Windows, default macOS) a document whose on-disk extension
    // differs in case from the registered one will not match. Documented as
    // known platform-divergent behavior in docs/api-implementations.md.
    static std::string normalize(std::string_view extension)
    {
        if(extension.empty())
            return std::string{};
        if(extension.front() == '.')
            return std::string(extension);
        std::string out;
        out.reserve(extension.size() + 1);
        out.push_back('.');
        out.append(extension);
        return out;
    }

    // The extension of a path: the substring from the last '.' in the final path
    // segment. No dot (or a leading-dot dotfile) yields "".
    static std::string extension_of(std::string_view path)
    {
        const std::size_t      slash = path.find_last_of("/\\");
        const std::string_view name  = slash == std::string_view::npos
                 ? path
                 : path.substr(slash + 1);
        const std::size_t      dot   = name.find_last_of('.');
        if(dot == std::string_view::npos || dot == 0)
            return std::string{};
        return std::string(name.substr(dot));
    }

private:
    struct entry
    {
        parser_factory factory;
        owner_token    owner;
    };

    std::map<std::string, entry> m_parsers;
};

}

#endif
