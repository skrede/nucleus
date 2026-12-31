nucleus_add_test(format_test)
nucleus_add_test(log_sink_test)
nucleus_add_test(diagnostics_test)
nucleus_add_test(message_format_test)
nucleus_add_test(message_rows_test
    SOURCES message_row_test.cpp
            keyed_message_test.cpp
            strain_message_test.cpp
            ordinal_message_test.cpp
            keyspace_message_test.cpp
            token_message_test.cpp
            reference_message_test.cpp
            tree_token_message_test.cpp
            schema_gate_message_test.cpp
    LINK nucleus::runtime nucleus::argv nucleus::env)
