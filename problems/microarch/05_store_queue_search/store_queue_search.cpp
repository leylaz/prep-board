#include "store_queue_search.hpp"

#include <stdexcept>

ForwardResult search_store_queue(const std::vector<StoreEntry>& /*stores*/, const LoadOp& /*load*/) {
    throw std::logic_error("not implemented");
}
