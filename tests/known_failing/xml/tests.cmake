if(NUCLEUS_BUILD_SOURCE_XML)
    nucleus_add_test(known_failing_xml_test
        SOURCES anonymous_instance_test.cpp
                character_reference_test.cpp
                document_text_test.cpp
                duplicate_sibling_test.cpp
                empty_instance_test.cpp
        LINK nucleus::runtime nucleus::xml)
endif()
