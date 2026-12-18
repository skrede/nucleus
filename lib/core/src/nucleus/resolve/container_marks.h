#ifndef HPP_GUARD_NUCLEUS_RESOLVE_CONTAINER_MARKS_H
#define HPP_GUARD_NUCLEUS_RESOLVE_CONTAINER_MARKS_H

#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/provenance.h"

#include "nucleus/schema/path_admission.h"
#include "nucleus/schema/schema_registry.h"

#include <map>
#include <string>
#include <vector>

namespace nucleus {

// An empty container element is folded as an empty value at the container's path, so that layers, selection and scope treat it
// as they treat any entry. It leaves before references resolve, and only constraint groups see it again. No other value can be
// there, since the admission refuses a value on a container.
class container_marks
{
public:
    explicit container_marks(const schema_registry &schema)
            : m_schema(schema)
    {
    }

    void withdraw(keyspace &building, provenance &prov)
    {
        m_marks.clear();
        for(const key_path &path : building.paths())
            if(names_container(m_schema, m_schema.canonical(path.str())))
            {
                m_marks.push_back(path.str());
                building.remove(path);
                prov.forget(path.str());
            }
    }

    std::map<std::string, std::string> shown_in(std::map<std::string, std::string> values, bool shown) const
    {
        if(shown)
            for(const std::string &mark : m_marks)
                values.try_emplace(mark);
        return values;
    }

private:
    const schema_registry   &m_schema;
    std::vector<std::string> m_marks;
};

}

#endif
