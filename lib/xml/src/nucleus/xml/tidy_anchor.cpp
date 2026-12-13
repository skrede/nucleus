// clang-tidy analyzes only the headers a compiled translation unit reaches. This TU
// exists solely to pull every public xml header into an analyzed compile, whatever
// the module's sources include.

#include "nucleus/xml/xml_source.h"
#include "nucleus/xml/xml_emitter.h"
