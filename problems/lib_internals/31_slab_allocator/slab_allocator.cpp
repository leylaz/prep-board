#include "slab_allocator.hpp"

SlabAllocator::SlabAllocator(std::size_t /*payload_size*/, std::size_t /*alignment*/,
                             std::size_t /*slab_bytes*/) {
    throw std::logic_error("not implemented");
}

SlabAllocator::~SlabAllocator() {}

void* SlabAllocator::allocate() {
    throw std::logic_error("not implemented");
}

bool SlabAllocator::deallocate(void* /*p*/) {
    throw std::logic_error("not implemented");
}
