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
    SOURCES reference_fallback_test.cpp reference_fallback_arguments_test.cpp dispatch_reading_test.cpp
    LINK nucleus::runtime)
nucleus_add_test(nested_arm_refusal_test LINK nucleus::runtime)
nucleus_add_test(key_segment_token_test LINK nucleus::runtime nucleus::argv)
nucleus_add_test(expansion_byte_budget_test LINK nucleus::runtime)
nucleus_add_test(name_preview_budget_test LINK nucleus::runtime)
nucleus_add_test(builtin_output_size_test)
nucleus_add_test(builtin_output_cap_test
    SOURCES builtin_output_cap_test.cpp ../known_failing/process/capped_allocation.cpp ../known_failing/replaced_allocation.cpp
    LINK nucleus::runtime)
nucleus_add_test(fallback_scan_cost_test)
nucleus_add_test(relative_path_cost_test
    SOURCES relative_path_cost_test.cpp ../known_failing/strain/counted_allocation.cpp ../known_failing/replaced_allocation.cpp
    LINK nucleus::runtime)
nucleus_add_test(substring_search_test)
nucleus_add_test(pass_one_fallback_test LINK nucleus::runtime)
nucleus_add_test(pkey_tokenizer_test LINK nucleus::runtime)
