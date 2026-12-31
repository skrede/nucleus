nucleus_add_test(format_test)
nucleus_add_test(log_sink_test)
nucleus_add_test(diagnostics_test)
nucleus_add_test(message_format_test)
nucleus_add_test(message_rows_test
    SOURCES message_row_test.cpp
            flag_message_test.cpp
            chain_message_test.cpp
            group_message_test.cpp
            keyed_message_test.cpp
            config_message_test.cpp
            report_message_test.cpp
            strain_message_test.cpp
            ordinal_message_test.cpp
            host_text_message_test.cpp
            keyspace_message_test.cpp
            token_message_test.cpp
            reference_message_test.cpp
            flat_output_message_test.cpp
            tree_token_message_test.cpp
            completion_message_test.cpp
            schema_gate_message_test.cpp
            registration_message_test.cpp
    LINK nucleus::runtime nucleus::argv nucleus::env)

if(NUCLEUS_BUILD_SOURCE_XML)
    nucleus_add_test(xml_message_rows_test
        SOURCES xml_message_test.cpp
        LINK nucleus::xml nucleus::runtime nucleus::env nucleus::argv)
endif()
