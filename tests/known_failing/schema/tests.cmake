nucleus_add_test(known_failing_schema_test
    SOURCES undeclared_field_test.cpp
    LINK nucleus::runtime)

if(NUCLEUS_BUILD_SOURCE_XML)
    nucleus_add_test(known_failing_schema_document_test
        SOURCES undeclared_field_document_test.cpp
        LINK nucleus::runtime nucleus::xml)
endif()
