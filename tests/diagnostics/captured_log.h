#ifndef HPP_GUARD_NUCLEUS_TESTS_DIAGNOSTICS_CAPTURED_LOG_H
#define HPP_GUARD_NUCLEUS_TESTS_DIAGNOSTICS_CAPTURED_LOG_H

#include "nucleus/log_sink.h"

#include <string>
#include <vector>
#include <string_view>

namespace nucleus::message_test {

class captured_log final : public log_sink
{
public:
    captured_log()
            : m_lines()
    {
    }

    void log(log_level, std::string_view message) override
    {
        m_lines.emplace_back(message);
    }

    // Empty unless exactly one message was logged, so that a row does not judge another message in its place.
    std::string only_line() const
    {
        return m_lines.size() == 1 ? m_lines.front() : std::string();
    }

private:
    std::vector<std::string> m_lines;
};

}

#endif
