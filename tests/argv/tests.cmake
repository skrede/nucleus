nucleus_add_test(multispace_argv_test
    SOURCES multispace_argv_test.cpp multispace_argv_for_space_test.cpp
        multispace_argv_lifetime_test.cpp
    LINK nucleus::argv)
nucleus_add_test(recognizer_of_test LINK nucleus::argv)
nucleus_add_test(plain_ordinal_source_test LINK nucleus::argv nucleus::runtime nucleus::env)
nucleus_add_test(ordinal_patch_test LINK nucleus::argv nucleus::runtime)
nucleus_add_test(override_ordinal_test LINK nucleus::argv nucleus::runtime)
nucleus_add_test(doubled_ordinal_test LINK nucleus::argv nucleus::runtime nucleus::env)
nucleus_add_test(override_list_test LINK nucleus::argv nucleus::runtime)
nucleus_add_test(override_two_form_list_test LINK nucleus::argv nucleus::runtime)
nucleus_add_test(bracketed_flag_test LINK nucleus::argv nucleus::runtime)
nucleus_add_test(whole_list_flag_test LINK nucleus::argv nucleus::runtime)
nucleus_add_test(anchored_flag_test
    SOURCES anchored_flag_test.cpp anchored_server_test.cpp
    LINK nucleus::argv nucleus::runtime)
nucleus_add_test(unnamed_inner_instance_test LINK nucleus::argv nucleus::runtime)
nucleus_add_test(merged_override_test LINK nucleus::argv nucleus::env nucleus::runtime)

if(NUCLEUS_BUILD_SOURCE_XML)
    nucleus_add_test(source_test LINK nucleus::argv nucleus::xml nucleus::runtime)
endif()
