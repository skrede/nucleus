nucleus_add_test(known_failing_keyed_test
    SOURCES flat_grouping_test.cpp
            merge_key_test.cpp
            nested_replacement_test.cpp
    LINK nucleus::runtime)

if(NUCLEUS_BUILD_SOURCE_XML)
    nucleus_add_test(known_failing_keyed_document_test
        SOURCES repeated_leaf_document_test.cpp
        LINK nucleus::runtime nucleus::xml)
endif()
