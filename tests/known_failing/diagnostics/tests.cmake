nucleus_add_test(known_failing_diagnostics_test
    SOURCES input_message_test.cpp
            schema_message_test.cpp
    LINK nucleus::runtime nucleus::argv)
