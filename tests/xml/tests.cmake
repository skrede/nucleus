# The character-grammar regressions assert the same emit contract as the rest of the xml surface, so
# they compile into that target; the include entry reaches the grammar header in the private tree.
nucleus_add_test(xml_emit_contract_test
    SOURCES emit_contract_test.cpp grammar_contract_test.cpp grammar_surface_test.cpp
    LINK nucleus::xml
    INCLUDE ${CMAKE_SOURCE_DIR}/lib/xml/src)

nucleus_add_test(template_test LINK nucleus::xml)

# Proves the copy-out severs every view from the document arena before the arena is dropped, which
# is why this test links the xml module (and pugixml transitively) that core never links.
nucleus_add_test(buffer_lifetime_test LINK nucleus::xml)

nucleus_add_test(robustness_test
    SOURCES robustness_test.cpp pull_failure_test.cpp
    LINK nucleus::xml)
nucleus_add_test(xml_document_checks_test
    SOURCES document_checks_test.cpp document_encoding_test.cpp reference_test.cpp reference_attribute_test.cpp
            white_space_test.cpp declared_encoding_test.cpp doctype_test.cpp misplaced_declaration_test.cpp
            doctype_declaration_test.cpp markup_fault_test.cpp
    LINK nucleus::xml nucleus::runtime)

# Links no pugixml, so it reaches the private headers that are free of it.
nucleus_add_test(xml_reader_unit_test
    SOURCES text_position_test.cpp document_text_test.cpp reference_decoding_test.cpp
            sibling_ledger_test.cpp
    LINK nucleus::xml
    INCLUDE ${CMAKE_SOURCE_DIR}/lib/xml/src)

nucleus_add_test(xml_sibling_test
    SOURCES sibling_test.cpp sibling_pull_test.cpp anonymous_template_test.cpp walk_refusal_test.cpp
            shared_value_test.cpp path_length_test.cpp
    LINK nucleus::xml nucleus::runtime)

nucleus_add_test(xml_root_attribute_test
    SOURCES root_attribute_test.cpp keyed_root_test.cpp
    LINK nucleus::xml nucleus::runtime)

nucleus_add_test(xml_empty_instance_test
    SOURCES empty_instance_test.cpp required_in_marked_instance_test.cpp
    LINK nucleus::xml nucleus::runtime)

nucleus_add_test(keyed_projection_test LINK nucleus::xml)
nucleus_add_test(keyed_selection_test LINK nucleus::xml)
nucleus_add_test(instance_key_test LINK nucleus::xml nucleus::runtime)
nucleus_add_test(empty_container_test LINK nucleus::xml nucleus::runtime)
nucleus_add_test(empty_container_group_test LINK nucleus::xml nucleus::runtime)
nucleus_add_test(empty_container_layer_test LINK nucleus::xml nucleus::runtime)
nucleus_add_test(empty_container_scope_test LINK nucleus::xml nucleus::runtime)
nucleus_add_test(empty_container_plain_scope_test LINK nucleus::xml nucleus::runtime)
nucleus_add_test(arrival_order_test LINK nucleus::xml nucleus::runtime)
nucleus_add_test(identity_contract_test LINK nucleus::xml)
nucleus_add_test(location_token_wiring_test LINK nucleus::xml)

nucleus_add_test(xml_document_rendering_test
    SOURCES document_rendering_test.cpp document_limits_test.cpp key_rendering_test.cpp
    LINK nucleus::xml nucleus::runtime)

nucleus_add_test(xml_declared_path_rendering_test
    SOURCES declared_path_rendering_test.cpp
    LINK nucleus::xml nucleus::runtime)

nucleus_add_test(xml_empty_element_rendering_test
    SOURCES empty_element_rendering_test.cpp empty_element_overlay_test.cpp
    LINK nucleus::xml nucleus::runtime nucleus::env nucleus::argv)

nucleus_add_test(xml_render_cost_test
    SOURCES render_cost_test.cpp ../known_failing/strain/counted_allocation.cpp ../known_failing/replaced_allocation.cpp
    LINK nucleus::xml nucleus::runtime)

nucleus_add_test(xml_persist_test
    SOURCES persist_test.cpp persist_render_test.cpp persist_value_test.cpp
    LINK nucleus::xml)

nucleus_add_test(xml_repeated_container_test
    SOURCES repeated_container_test.cpp repeated_round_trip_test.cpp
            repeated_contract_test.cpp repeated_value_test.cpp
    LINK nucleus::xml nucleus::runtime)
