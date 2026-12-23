#include "aligned_malloc.hpp"

#include <stdexcept>

void* aligned_malloc(std::size_t /*size*/, std::size_t /*alignment*/) {
    // TODO: over-allocate with std::malloc, round the address up, and store what
    // aligned_free needs.
    throw std::logic_error("not implemented");
}

void aligned_free(void* /*p*/) {
    // TODO: recover the pointer std::malloc returned and pass it to std::free.
    throw std::logic_error("not implemented");
}
