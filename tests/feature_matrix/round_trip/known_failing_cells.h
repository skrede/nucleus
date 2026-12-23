#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_ROUND_TRIP_KNOWN_FAILING_CELLS_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_ROUND_TRIP_KNOWN_FAILING_CELLS_H

#include "feature_matrix/axes.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/mechanism.h"

#include <array>

namespace nucleus::feature_matrix {

// The recognizer knows the ordinals of containers only.
inline constexpr mechanism argv_flag_indexes_a_repeated_leaf{
        [](const cell &at)
        { return at.artifact == artifact_kind::argv && at.leaf == leaf_shape::repeated_leaf; },
        outcome::refused_reload, reason_fragments{"/hop/0'"}};

inline constexpr std::array round_trip_mechanisms{argv_flag_indexes_a_repeated_leaf};

inline bool known_failing_round_trip(const cell &at)
{
    return listed_in(round_trip_mechanisms, at);
}

}

#endif
