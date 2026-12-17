#ifndef HPP_GUARD_NUCLEUS_TESTS_KNOWN_FAILING_KEYED_KEYED_TEST_SUPPORT_H
#define HPP_GUARD_NUCLEUS_TESTS_KNOWN_FAILING_KEYED_KEYED_TEST_SUPPORT_H

#include "support/builder_result_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

namespace nucleus::known_failing {

inline schema_element output_field(const std::string &name)
{
    return element(name, anchor::keyspace("endpoints/output"));
}

inline schema_element repeated_output_field(const std::string &name)
{
    return repeated_element(name, anchor::keyspace("endpoints/output"));
}

inline config_space_builder output_builder(merge_mode mode, const std::vector<schema_element> &fields)
{
    config_space_builder builder;
    REQUIRE(builder.register_element(element("endpoints", anchor::root())));
    REQUIRE(builder.register_element(merging(repeated_element("output", anchor::keyspace("endpoints")), mode)));
    REQUIRE(builder.register_element(output_field("name")));
    for(const schema_element &field : fields)
        REQUIRE(builder.register_element(field));
    return builder;
}

inline void key_by_name(config_space_builder &builder)
{
    REQUIRE(builder.register_identity_group(identity_group("names", anchor::keyspace("endpoints")).members({"output"}).field("name")));
}

inline config_space keyed_space(merge_mode mode, const std::vector<schema_element> &fields)
{
    config_space_builder builder = output_builder(mode, fields);
    key_by_name(builder);
    return builder_result_test::built(builder);
}

}

#endif
