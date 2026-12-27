#ifndef HPP_GUARD_NUCLEUS_RESOLVE_CONTAINER_MARKS_H
#define HPP_GUARD_NUCLEUS_RESOLVE_CONTAINER_MARKS_H

#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/provenance.h"

#include "nucleus/schema/path_admission.h"
#include "nucleus/schema/schema_registry.h"

#include <map>
#include <string>
#include <vector>
#include <cstddef>

namespace nucleus {

// An empty container element is folded as an empty value at the container's path, so that layers, selection and scope treat it
// as they treat any entry. It leaves before references resolve, and only constraint groups and the check for required fields see
// it again. No other value can be there, since the admission refuses a value on a container. The admission counts each mark it
// stores, so a load without one skips the scan.
class container_marks
{
public:
    explicit container_marks(const schema_registry &schema)
            : m_admitted(0)
            , m_schema(schema)
    {
    }

    void admit() { ++m_admitted; }

    void withdraw(keyspace &building, provenance &prov) { m_marks = withdrawn_from(building, prov); }

    bool withdrew_any() const { return !m_marks.empty(); }

    const std::vector<std::string> &withdrawn() const { return m_marks; }

    // The fold stores a mark as an owned empty string, so its text, not its tag, tells it apart.
    std::vector<std::string> withdrawn_from(keyspace &building, provenance &prov) const
    {
        std::vector<std::string> marks;
        if(m_admitted == 0)
            return marks;
        for(const key_path &path : building.paths())
            if(building.find(path)->text().empty() && names_container(m_schema, m_schema.canonical(path.str())))
            {
                marks.push_back(path.str());
                building.remove(path);
                prov.forget(path.str());
            }
        return marks;
    }

    std::map<std::string, std::string> shown_in(std::map<std::string, std::string> values, bool shown) const
    {
        if(shown)
            for(const std::string &mark : m_marks)
                values.try_emplace(mark);
        return values;
    }

private:
    std::size_t              m_admitted;
    const schema_registry   &m_schema;
    std::vector<std::string> m_marks;
};

}

#endif
