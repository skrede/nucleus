nucleus_add_test(known_failing_emit_test
    SOURCES argv_replay_test.cpp
            flag_identity_test.cpp
    LINK nucleus::runtime nucleus::argv nucleus::env)

if(NUCLEUS_BUILD_SOURCE_XML)
    nucleus_add_test(known_failing_emit_document_test
        SOURCES directive_key_test.cpp
                document_shape_test.cpp
        LINK nucleus::runtime nucleus::xml)
endif()
