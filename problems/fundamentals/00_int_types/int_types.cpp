#include "int_types.hpp"

#include <stdexcept>

int count_lead_bytes(const char* /*s*/, std::size_t /*n*/) {
    throw std::logic_error("not implemented");
}

std::uint64_t load_be64(const unsigned char* /*p*/) {
    throw std::logic_error("not implemented");
}

void store_be64(unsigned char* /*p*/, std::uint64_t /*v*/) {
    throw std::logic_error("not implemented");
}

std::int64_t floor_div(std::int64_t /*a*/, std::int64_t /*b*/) {
    throw std::logic_error("not implemented");
}

std::int64_t floor_mod(std::int64_t /*a*/, std::int64_t /*b*/) {
    throw std::logic_error("not implemented");
}

std::uint32_t magnitude_u32(std::int32_t /*x*/) {
    throw std::logic_error("not implemented");
}

bool checked_add_i32(std::int32_t /*a*/, std::int32_t /*b*/, std::int32_t* /*out*/) {
    throw std::logic_error("not implemented");
}

bool checked_mul_i64(std::int64_t /*a*/, std::int64_t /*b*/, std::int64_t* /*out*/) {
    throw std::logic_error("not implemented");
}

bool safe_less(std::int64_t /*a*/, std::uint64_t /*b*/) {
    throw std::logic_error("not implemented");
}

std::uint16_t ipv4_checksum(const std::uint8_t* /*data*/, std::size_t /*len*/) {
    throw std::logic_error("not implemented");
}

F32Parts decompose_f32(float /*x*/) {
    throw std::logic_error("not implemented");
}

std::int64_t f64_to_i64_sat(double /*x*/) {
    throw std::logic_error("not implemented");
}

std::uint32_t load_u32_unaligned(const void* /*p*/) {
    throw std::logic_error("not implemented");
}
