#ifndef HPP_GUARD_NUCLEUS_DETAIL_EMISSION_RECORD_H
#define HPP_GUARD_NUCLEUS_DETAIL_EMISSION_RECORD_H

#include <string>
#include <optional>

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
    // The path of the container that holds the primary key. Empty without a key and for one at the root, which has no ordinal.
    std::string keyed_container;
    // Empty when a layer wrote the key field, the load selected no instance or the name does not resolve.
    std::optional<unwritten_key> unwritten;
    // The path of the key field where it is required and the name of the selected instance finds no value, otherwise empty.
    std::string required_without_name;
};

const emission_record &emission_record_of(const config &loaded);

}

#endif
