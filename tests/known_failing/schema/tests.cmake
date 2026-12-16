nucleus_add_test(known_failing_schema_test
    SOURCES absent_container_group_test.cpp
            key_separator_test.cpp
            nested_unique_test.cpp
            query_canonicalization_test.cpp
            registration_test.cpp
            structural_scalar_test.cpp
            undeclared_field_test.cpp
            undeclared_nesting_test.cpp
    LINK nucleus::runtime)

if(NUCLEUS_BUILD_SOURCE_XML)
    nucleus_add_test(known_failing_schema_document_test
        SOURCES anonymous_instance_document_test.cpp
                forged_instance_document_test.cpp
                structural_scalar_document_test.cpp
                undeclared_field_document_test.cpp
        LINK nucleus::runtime nucleus::xml)
endif()
