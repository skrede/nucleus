#ifndef HPP_GUARD_NUCLEUS_DETAIL_EMISSION_RECORD_H
#define HPP_GUARD_NUCLEUS_DETAIL_EMISSION_RECORD_H

#include <string>
#include <vector>
#include <optional>
#include <string_view>

namespace nucleus {

class config;

}

namespace nucleus::detail {

// The key field of the instance that a load selected and the name of that instance, where no layer wrote the field.
struct unwritten_key
{
    std::string path;
    std::string name;
    // Why the field does not take the name; empty when it does. A load judges only a name that stands in the field.
    std::optional<std::string> refusal;
};

// What a load tells the emitters beside the values. A configuration that no load made has an empty record.
struct emission_record
{
    emission_record()
            : without_schema(false)
    {
    }

    // Whether the space of the load declares no path. Only such a load takes an ordinal on an element that nothing declares repeated.
    bool without_schema;
    // The path of the container that holds the primary key. Empty without a key and for one at the root, which has no ordinal.
    std::string keyed_container;
    // The path of the key field, also of one at the root. Empty without a key.
    std::string key_field;
    // Empty when a layer wrote the key field, the load selected no instance or the name does not resolve.
    std::optional<unwritten_key> unwritten;
    // The path of the key field where it is required and the name of the selected instance finds no value, otherwise empty.
    std::string required_without_name;
    // The containers that an empty element made present, whether or not another source gives them content.
    std::vector<std::string> marks;
};

const emission_record &emission_record_of(const config &loaded);

// A load reads the first "${" of a text as the opening of a token, a complete one or not, and no character before it escapes it.
inline bool opens_token(std::string_view text)
{
    return text.find("${") != std::string_view::npos;
}

}

#endif
