#ifndef HPP_GUARD_NUCLEUS_CONFIG_SOURCE_DISCOVERY_H
#define HPP_GUARD_NUCLEUS_CONFIG_SOURCE_DISCOVERY_H

#include "nucleus/config_source/path_text.h"
#include "nucleus/config_source/source_handle.h"
#include "nucleus/config_source/extension_registry.h"

#include <string>
#include <vector>
#include <utility>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace nucleus {

// One discovered candidate: the path that was found and the extension that
// matched it (so a caller can attribute or order by format if it wishes).
struct discovered_source
{
    std::string path;
    std::string extension;
};

// The outcome of opening a discovered set: handles that opened, in discovery
// order, and the candidates that were found but could not be opened. A found
// path fails to open when its parser factory is not resolvable for the path
// (e.g. a multi-dot extension the registry claims whole but the path resolves
// by its last suffix only). The host decides what to do with the failures.
struct open_result
{
    std::vector<source_handle>     handles;
    std::vector<discovered_source> failures;
};

// The mechanism, never the policy. The host supplies WHAT to look for (a base
// name, with no extension), WHERE to look (an ordered list of search
// directories), and WHICH formats are understood (the extension registry). The
// core does the cross product -- for each directory, for each claimed extension,
// the candidate `<dir>/<base><ext>` -- and reports the ones that exist on disk,
// in the order the host's directories and the registry imply.
//
// The core ships NO default base name, NO default directory, NO hardcoded
// filename: a host that wants "config.cfg under the exe directory" expresses that
// by passing "config" and that directory, and registering ".cfg". Precedence is
// the host's to impose by ordering its directories; this preserves that order.
class discovery
{
public:
    // Finds existing candidate files for `base_name` across `search_paths`,
    // restricted to the extensions the registry understands. Order: outer loop
    // over search_paths (host precedence), inner loop over claimed extensions.
    static std::vector<discovered_source>
    find(std::string_view base_name,
         const std::vector<std::filesystem::path> &search_paths,
         const extension_registry &registry)
    {
        const std::vector<std::string> extensions = registry.extensions();
        std::vector<discovered_source> found;
        for(const std::filesystem::path &dir : search_paths)
        {
            for(const std::string &ext : extensions)
            {
                const std::filesystem::path candidate = dir / (std::string(base_name) + ext);
                std::error_code ec;
                // A filesystem error (e.g. permission-denied) reports the
                // ec-overload as not-a-regular-file, so the candidate is treated
                // as absent rather than surfaced. Documented as known behavior in
                // docs/api-implementations.md.
                if(std::filesystem::is_regular_file(candidate, ec))
                    found.push_back({path_to_text(candidate), ext});
            }
        }
        return found;
    }

    // Builds source handles for every discovered candidate using the registry's
    // parser factories. Handles are ready to fold, in discovery order; a
    // candidate the registry cannot open is surfaced in `failures` rather than
    // silently dropped.
    static open_result
    open_all(std::string_view base_name,
             const std::vector<std::filesystem::path> &search_paths,
             const extension_registry &registry)
    {
        open_result result;
        for(const discovered_source &hit : find(base_name, search_paths, registry))
        {
            if(auto src = registry.open(hit.path))
                result.handles.push_back(std::move(*src));
            else
                result.failures.push_back(hit);
        }
        return result;
    }
};

}

#endif
