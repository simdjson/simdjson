#include "simdjson.h"

#if SIMDJSON_SUPPORTS_CONCEPTS
const void *address_of_from_in_other_source();
const void *address_of_from_in_other_source() { return &simdjson::from; }
#endif
