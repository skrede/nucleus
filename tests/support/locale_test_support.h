#ifndef HPP_GUARD_NUCLEUS_TESTS_SUPPORT_LOCALE_TEST_SUPPORT_H
#define HPP_GUARD_NUCLEUS_TESTS_SUPPORT_LOCALE_TEST_SUPPORT_H

#include <string>
#include <clocale>

namespace nucleus::locale_test {

class character_locale_guard
{
public:
    // A locale that does not exist here leaves the current one in force.
    explicit character_locale_guard(const char *name)
            : m_previous(std::setlocale(LC_CTYPE, nullptr))
    {
        std::setlocale(LC_CTYPE, name);
    }

    ~character_locale_guard() { std::setlocale(LC_CTYPE, m_previous.c_str()); }

    character_locale_guard(const character_locale_guard &)            = delete;
    character_locale_guard &operator=(const character_locale_guard &) = delete;
    character_locale_guard(character_locale_guard &&)                 = delete;
    character_locale_guard &operator=(character_locale_guard &&)      = delete;

private:
    std::string m_previous;
};

}

#endif
