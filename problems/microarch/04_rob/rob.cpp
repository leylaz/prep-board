#include "rob.hpp"

#include <stdexcept>

ReorderBuffer::ReorderBuffer(std::size_t /*capacity*/) {
    throw std::logic_error("not implemented");
}

std::optional<std::size_t> ReorderBuffer::allocate(std::uint64_t /*tag*/) {
    throw std::logic_error("not implemented");
}

void ReorderBuffer::complete(std::size_t /*index*/) {
    throw std::logic_error("not implemented");
}

std::vector<std::uint64_t> ReorderBuffer::retire(std::size_t /*width*/) {
    throw std::logic_error("not implemented");
}

void ReorderBuffer::flush_younger_than(std::size_t /*index*/) {
    throw std::logic_error("not implemented");
}

std::size_t ReorderBuffer::size() const {
    throw std::logic_error("not implemented");
}

std::size_t ReorderBuffer::capacity() const {
    throw std::logic_error("not implemented");
}

bool ReorderBuffer::empty() const {
    throw std::logic_error("not implemented");
}

bool ReorderBuffer::full() const {
    throw std::logic_error("not implemented");
}

std::size_t ReorderBuffer::head() const {
    throw std::logic_error("not implemented");
}
