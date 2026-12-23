nucleus_add_test(known_failing_strain_test
    SOURCES artifact_replay_test.cpp
            instance_replacement_test.cpp
    LINK nucleus::runtime nucleus::argv)

# Replaces the global allocation functions, so it shares its process with no other test.
nucleus_add_test(known_failing_strain_cost_test
    SOURCES counted_allocation.cpp
            resolution_cost_test.cpp
            ../replaced_allocation.cpp
    LINK nucleus::runtime nucleus::argv)

if(NUCLEUS_BUILD_SOURCE_XML)
    nucleus_add_test(known_failing_strain_document_test
        SOURCES scope_policy_document_test.cpp
        LINK nucleus::runtime nucleus::xml)
endif()
