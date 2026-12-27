#ifndef HPP_GUARD_NUCLEUS_XML_DOCUMENT_FILE_H
#define HPP_GUARD_NUCLEUS_XML_DOCUMENT_FILE_H

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/utility/display_controls.h"

#include "nucleus/config_source/config_source.h"

#include <array>
#include <string>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <istream>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace nucleus::xml {

inline config_source_error unreadable(const std::string &path, std::string_view reason)
{
    return {errc::unreadable_source, nucleus::format("xml source: cannot read file '{}': {}", detail::displayed_text(path), reason)};
}

// On Windows the name is converted from the active code page, which throws for bytes that the page does not hold.
inline expected<std::filesystem::path, config_source_error> path_of(const std::string &name)
{
    try
    {
        return std::filesystem::path(name);
    }
    catch(const std::system_error &)
    {
        return unexpected(unreadable(name, "the name cannot be converted to a path"));
    }
}

// Opening a FIFO would wait for a writer, so the kind of the file is judged first.
inline expected<void, config_source_error> check_regular_file(const std::filesystem::path &path, const std::string &name)
{
    std::error_code                    code;
    const std::filesystem::file_status status = std::filesystem::status(path, code);
    if(status.type() == std::filesystem::file_type::not_found)
        return unexpected(unreadable(name, "the file was not found"));
    if(status.type() == std::filesystem::file_type::none)
        return unexpected(unreadable(name, code.message()));
    if(!std::filesystem::is_regular_file(status))
        return unexpected(unreadable(name, "it is not a regular file"));
    return {};
}

inline std::string read_to_end(std::istream &in)
{
    std::string            bytes;
    std::array<char, 8192> chunk{};
    while(in)
    {
        in.read(chunk.data(), static_cast<std::streamsize>(chunk.size()));
        bytes.append(chunk.data(), static_cast<std::size_t>(in.gcount()));
    }
    return bytes;
}

inline expected<std::string, config_source_error> read_document_file(const std::string &name)
{
    const expected<std::filesystem::path, config_source_error> path = path_of(name);
    if(!path)
        return unexpected(path.error());
    if(auto regular = check_regular_file(*path, name); !regular)
        return unexpected(regular.error());
    std::ifstream in(*path, std::ios::binary);
    if(!in)
        return unexpected(unreadable(name, "the file cannot be opened"));
    std::string bytes = read_to_end(in);
    // Not every standard library reports a read error on the stream; a text shorter than its file shows it too.
    std::error_code      code;
    const std::uintmax_t size = std::filesystem::file_size(*path, code);
    if(in.bad() || code || bytes.size() < size)
        return unexpected(unreadable(name, "the file could not be read to its end"));
    return bytes;
}

}

#endif
