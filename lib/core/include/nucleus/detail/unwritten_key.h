#ifndef HPP_GUARD_NUCLEUS_DETAIL_UNWRITTEN_KEY_H
#define HPP_GUARD_NUCLEUS_DETAIL_UNWRITTEN_KEY_H

#include <string>

namespace nucleus {

class config;

}

namespace nucleus::detail {

// The key field of the instance that a load selected and the name of that instance, where no layer wrote the field.
struct unwritten_key
{
    std::string path;
    std::string name;
};

// nullptr when a layer wrote the key field, the load selected no instance or the name does not resolve.
const unwritten_key *unwritten_key_of(const config &loaded);

}

#endif
