nucleus_add_test(token_lexer_test)
nucleus_add_test(token_resolution_test)
nucleus_add_test(named_args_test)
nucleus_add_test(token_cycle_test)
nucleus_add_test(builder_lifecycle_test)
nucleus_add_test(builder_moved_from_test)
nucleus_add_test(space_moved_from_test LINK nucleus::runtime)
nucleus_add_test(reference_resolution_test
    SOURCES reference_resolution_test.cpp reference_resolution_quoting_test.cpp
    LINK nucleus::runtime)
nucleus_add_test(reference_cycle_test
    SOURCES reference_cycle_test.cpp reference_budget_test.cpp
    LINK nucleus::runtime)
nucleus_add_test(reference_fallback_test
    SOURCES reference_fallback_test.cpp reference_fallback_arguments_test.cpp
    LINK nucleus::runtime)
nucleus_add_test(pass_one_fallback_test LINK nucleus::runtime)
nucleus_add_test(pkey_tokenizer_test LINK nucleus::runtime)
