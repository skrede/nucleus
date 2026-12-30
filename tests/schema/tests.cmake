nucleus_add_test(registry_test)
nucleus_add_test(enforcer_test)
nucleus_add_test(element_text_test SOURCES element_text_test.cpp allowed_value_text_test.cpp)
nucleus_add_test(group_text_test)
nucleus_add_test(root_key_test LINK nucleus::runtime)
nucleus_add_test(root_key_layer_test LINK nucleus::runtime)
nucleus_add_test(root_identity_group_test LINK nucleus::runtime)
nucleus_add_test(registration_order_test LINK nucleus::runtime)
nucleus_add_test(unique_nesting_test LINK nucleus::runtime)
nucleus_add_test(strain_unique_test LINK nucleus::runtime)
nucleus_add_test(unique_reference_test LINK nucleus::runtime)
nucleus_add_test(unique_scoped_value_test LINK nucleus::runtime)
nucleus_add_test(unique_shared_collection_test LINK nucleus::runtime nucleus::argv)
nucleus_add_test(unique_merged_gap_test LINK nucleus::argv nucleus::runtime)
nucleus_add_test(unique_key_reference_test LINK nucleus::runtime nucleus::argv)
nucleus_add_test(unique_own_key_test LINK nucleus::runtime nucleus::argv nucleus::env)
nucleus_add_test(unique_leaf_test LINK nucleus::runtime)
nucleus_add_test(unique_reference_cost_test
    SOURCES unique_reference_cost_test.cpp ../known_failing/strain/counted_allocation.cpp ../known_failing/replaced_allocation.cpp
    LINK nucleus::runtime)
nucleus_add_test(empty_element_cost_test
    SOURCES empty_element_cost_test.cpp ../known_failing/strain/counted_allocation.cpp ../known_failing/replaced_allocation.cpp
    LINK nucleus::runtime)
nucleus_add_test(keyed_merge_cost_test
    SOURCES keyed_merge_cost_test.cpp ../known_failing/strain/counted_allocation.cpp ../known_failing/replaced_allocation.cpp
    LINK nucleus::runtime)
nucleus_add_test(keyed_preview_cost_test
    SOURCES keyed_preview_cost_test.cpp ../known_failing/strain/counted_allocation.cpp ../known_failing/replaced_allocation.cpp
    LINK nucleus::runtime nucleus::argv)
nucleus_add_test(ordinal_instance_cost_test
    SOURCES ordinal_instance_cost_test.cpp ../known_failing/strain/counted_allocation.cpp ../known_failing/replaced_allocation.cpp
    LINK nucleus::runtime nucleus::argv)
nucleus_add_test(absent_anchor_test LINK nucleus::runtime)
nucleus_add_test(key_value_load_test
    SOURCES key_value_load_test.cpp key_reference_load_test.cpp
    LINK nucleus::runtime nucleus::env nucleus::argv)
nucleus_add_test(entry_admission_test LINK nucleus::runtime)
nucleus_add_test(ordinal_rule_test
    SOURCES ordinal_rule_test.cpp instance_naming_test.cpp
    LINK nucleus::runtime nucleus::env nucleus::argv)
nucleus_add_test(indexed_instance_test
    SOURCES indexed_instance_test.cpp unnamed_content_test.cpp
    LINK nucleus::runtime)
nucleus_add_test(ordinal_instance_inheritance_test LINK nucleus::runtime nucleus::argv)
nucleus_add_test(ordinal_instance_keyed_test LINK nucleus::runtime)
nucleus_add_test(leaf_list_forms_test LINK nucleus::runtime nucleus::argv)
nucleus_add_test(leaf_list_compaction_test LINK nucleus::runtime nucleus::argv)
nucleus_add_test(leaf_list_replacement_test LINK nucleus::runtime nucleus::env nucleus::argv)
nucleus_add_test(leaf_list_cost_test
    SOURCES leaf_list_cost_test.cpp ../known_failing/strain/counted_allocation.cpp ../known_failing/replaced_allocation.cpp
    LINK nucleus::runtime nucleus::argv)
nucleus_add_test(structural_value_test LINK nucleus::runtime nucleus::env nucleus::argv)
nucleus_add_test(projection_test)
nucleus_add_test(cli_bijection_test LINK nucleus::argv)
nucleus_add_test(constraint_group_test LINK nucleus::runtime)
nucleus_add_test(identity_group_test LINK nucleus::runtime)
nucleus_add_test(keyed_composition_test LINK nucleus::runtime nucleus::argv nucleus::env)
nucleus_add_test(keyed_flat_grouping_test LINK nucleus::runtime nucleus::env nucleus::argv)
nucleus_add_test(keyed_flat_marks_test LINK nucleus::runtime)
nucleus_add_test(keyed_sibling_sweep_test LINK nucleus::runtime nucleus::argv)
nucleus_add_test(keyed_declaration_test LINK nucleus::runtime)
nucleus_add_test(defining_layer_test LINK nucleus::runtime)
nucleus_add_test(instance_key_flag_test LINK nucleus::runtime nucleus::env nucleus::argv)
nucleus_add_test(reopen_index_test)
nucleus_add_test(strain_replacement_test LINK nucleus::runtime nucleus::env nucleus::argv)
nucleus_add_test(converter_registry_test LINK nucleus::env)
nucleus_add_test(converter_edge_cases_test)

# The definition forces the strtof/strtod fallback so that path is exercised on every platform,
# not only where the standard library lacks the fast conversion.
# Catch2 exits 4 when every test skips, which happens here on a host with no comma-decimal locale.
nucleus_add_test(converter_locale_test
    DEFINES NUCLEUS_FORCE_FP_FROM_CHARS_FALLBACK
    PROPERTIES SKIP_RETURN_CODE 4)

if(NUCLEUS_BUILD_SOURCE_XML)
    nucleus_add_test(repeated_element_test
        LINK nucleus::xml nucleus::runtime nucleus::env)
    nucleus_add_test(typed_element_test LINK nucleus::xml)
    nucleus_add_test(unique_replaced_value_test LINK nucleus::xml nucleus::runtime)
    nucleus_add_test(unique_list_element_test LINK nucleus::xml nucleus::runtime nucleus::argv)
    nucleus_add_test(unique_override_scope_test LINK nucleus::xml nucleus::runtime nucleus::argv)
    nucleus_add_test(typed_shape_test LINK nucleus::xml nucleus::env)
    nucleus_add_test(path_declared_child_test
        LINK nucleus::xml nucleus::runtime nucleus::env nucleus::argv)
    nucleus_add_test(empty_identity_test LINK nucleus::xml nucleus::runtime nucleus::env nucleus::argv)
    nucleus_add_test(keyed_repeated_leaf_test LINK nucleus::xml nucleus::runtime nucleus::env nucleus::argv)
    nucleus_add_test(keyed_replacement_test LINK nucleus::xml nucleus::runtime)
    nucleus_add_test(strain_inheritance_test LINK nucleus::xml nucleus::runtime nucleus::env nucleus::argv)
    nucleus_add_test(strain_identity_test LINK nucleus::xml nucleus::runtime nucleus::argv)
    nucleus_add_test(instance_name_test LINK nucleus::xml nucleus::runtime nucleus::argv)
    nucleus_add_test(instance_replay_test LINK nucleus::xml nucleus::runtime nucleus::argv)
    nucleus_add_test(unwritten_key_artifact_test
        SOURCES unwritten_key_artifact_test.cpp unnamed_instance_artifact_test.cpp
        LINK nucleus::xml nucleus::runtime nucleus::env nucleus::argv)
    nucleus_add_test(key_verdict_sweep_test LINK nucleus::xml nucleus::runtime nucleus::env nucleus::argv)
    nucleus_add_test(strain_keyed_scope_test LINK nucleus::xml nucleus::runtime)
    nucleus_add_test(strain_keyed_inheritance_test LINK nucleus::xml nucleus::runtime)
    nucleus_add_test(two_form_element_test LINK nucleus::xml nucleus::runtime nucleus::argv)
    nucleus_add_test(unique_preview_inputs_test LINK nucleus::xml nucleus::runtime)
    nucleus_add_test(strain_composition_sweep_test LINK nucleus::xml nucleus::runtime nucleus::argv nucleus::env)
endif()
