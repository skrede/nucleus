#ifndef HPP_GUARD_NUCLEUS_TESTS_SUPPORT_ENVIRONMENT_TEST_SUPPORT_H
#define HPP_GUARD_NUCLEUS_TESTS_SUPPORT_ENVIRONMENT_TEST_SUPPORT_H

#include <string>
#include <cstdlib>

namespace nucleus::environment_test {

inline void set_variable(const std::string &name, const std::string &text)
{
#ifdef _WIN32
    _putenv_s(name.c_str(), text.c_str());
#else
    setenv(name.c_str(), text.c_str(), 1);
#endif
}

}

#endif
