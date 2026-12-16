add_custom_target(feature_matrix)

function(nucleus_add_matrix_test name)
    nucleus_add_test(${name} ${ARGN}
        LINK nucleus::runtime nucleus::env nucleus::argv nucleus::xml
        PROPERTIES LABELS feature_matrix)
    add_dependencies(feature_matrix ${name})
endfunction()

nucleus_add_matrix_test(feature_matrix_run_set_test
    SOURCES run_set_test.cpp)
