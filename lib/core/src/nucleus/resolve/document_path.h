#ifndef HPP_GUARD_NUCLEUS_RESOLVE_DOCUMENT_PATH_H
#define HPP_GUARD_NUCLEUS_RESOLVE_DOCUMENT_PATH_H

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/utility/escaped_text.h"

#include <string>
#include <optional>
#include <filesystem>
#include <system_error>

namespace nucleus {

inline error unconvertible_path(const std::string &text)
{
    return error{errc::unreadable_source, nucleus::format("the document path '{}' cannot be converted to a file name", escaped_text(text))};
}

// On Windows a path is converted from the active code page and back to it. Either way throws for text that the page does not
// hold, so the conversions of a document path stand here.
inline expected<std::filesystem::path, error> document_path(const std::string &text)
{
    try
    {
        return std::filesystem::path(text);
    }
    catch(const std::system_error &)
    {
        return unexpected(unconvertible_path(text));
    }
}

// A relative parent is meant from the directory of the document that declares it. The result does not depend on the file
// system, so it stays the same across platforms and working directories.
inline expected<std::string, error> parent_document_path(const std::filesystem::path &declaring, const std::string &declared)
{
    try
    {
        const std::filesystem::path parent(declared);
        return (parent.is_relative() ? declaring.parent_path() / parent : parent).lexically_normal().generic_string();
    }
    catch(const std::system_error &)
    {
        return unexpected(unconvertible_path(declared));
    }
}

// Identifies a document within its chain; nullopt for a path that cannot be normalized.
inline std::optional<std::string> normalized_document_key(const std::filesystem::path &path)
{
    try
    {
        return std::filesystem::weakly_canonical(path).generic_string();
    }
    catch(...)
    {
        return std::nullopt;
    }
}

}

#endif
