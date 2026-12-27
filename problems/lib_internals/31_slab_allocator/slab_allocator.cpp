#include "slab_allocator.hpp"

SlabAllocator::SlabAllocator(std::size_t payload_size, std::size_t alignment, std::size_t slab_bytes)
{
    if (!payload_size || payload_size == SIZE_MAX) throw std::invalid_argument("unsupported payload size");

    if (!std::has_single_bit(alignment)) throw std::invalid_argument("alignment must be power of two");

    payload_size_ = payload_size;
    alignment_ = std::max(alignment, alignof(Slot*));

    /* XXX reserve space for free bit later */
    std::size_t min_size = std::max(payload_size, sizeof(Slot*)) + 1;
    free_bit_pos = min_size - 1;

    if (slab_bytes < sizeof(Slab*)) throw std::invalid_argument("slab size must fit the next slab pointer");

    if (min_size > (slab_bytes - sizeof(Slab*))) throw std::invalid_argument("slab size must fit the slot");

    stride_ = (min_size + alignment_ - 1) & ~(alignment_ - 1);

    // std::size_t default_alignment = static_cast<std::size_t>(__STDCPP_DEFAULT_NEW_ALIGNMENT__);
    // std::size_t max_mismatch = alignment_ > default_alignment ? alignment_ - default_alignment : 0;

    if (stride_ + std::max(sizeof(Slot*), alignment_) > slab_bytes) throw std::invalid_argument("slab size must fit slot");

    slab_size_ = slab_bytes;

    addr_range_map_shift = std::bit_width(slab_bytes - 1);
}

SlabAllocator::~SlabAllocator() {
    /* destructor: free all of the slabs of memory that we point to, one slab at a time */

    Slab* curr = p_slab_list_head;
    while (curr) {
        void* p_slab = curr;
        curr = curr->p_next;
        ::operator delete(p_slab, slab_size_);
    }
}

void* SlabAllocator::allocate() {

    if (p_free_list_head) {
        Slot* ret_slot = p_free_list_head;

        std::byte* p_ret_slot = reinterpret_cast<std::byte*>(ret_slot);
        p_ret_slot[free_bit_pos] = std::byte{0};

        p_free_list_head = p_free_list_head->p_next;

        return static_cast<void*>(ret_slot);

    } else if (p_slab_start != p_slab_end) {
        /* allocate slot sized piece from slab */
        void* ret_slot   = p_slab_start;

        std::byte* p_ret_slot = static_cast<std::byte*>(ret_slot);
        p_ret_slot[free_bit_pos] = std::byte{0};

        p_slab_start    += stride_;
        return ret_slot;

    } else {
        /* request a slab of memory by using the new operator. reserve sizeof(pointer) for slab intrusive linked list. */

        void* raw       = ::operator new(slab_size_);
        auto base       = reinterpret_cast<std::uintptr_t>(raw) + sizeof(Slab*);

        /* the start of this slab of memory is not necessarily aligned to our requirements. we must determine the offset if we need one */
        std::uintptr_t new_base         = ((base + alignment_ - 1)) & ~(alignment_ - 1);
        p_slab_start                    = reinterpret_cast<std::byte*>(new_base);

        std::uintptr_t end              = base - sizeof(Slab*) + slab_size_;
        std::size_t slots_per_slab      = (end - new_base) / stride_;
        p_slab_end                      = reinterpret_cast<std::byte*>(new_base + stride_ * slots_per_slab);

        /* slab linked list*/
        Slab* new_slab   = static_cast<Slab*>(raw);
        new_slab->p_next = p_slab_list_head;
        p_slab_list_head = new_slab;

        /* track valid address range */
        std::uintptr_t key_start = new_base >> addr_range_map_shift;
        std::vector<SlabRange>& addr_ranges = addr_range_map[key_start];
        addr_ranges.push_back(SlabRange(p_slab_start, p_slab_end));

        std::uintptr_t key_end = end >> addr_range_map_shift;
        if (key_end != key_start) {
            std::vector<SlabRange>& addr_ranges = addr_range_map[key_end];
            addr_ranges.push_back(SlabRange(p_slab_start, p_slab_end));
        }

        /* allocate slot sized piece from the slab */
        void* ret_slot           = p_slab_start;
        std::byte* p_ret_slot    = static_cast<std::byte*>(ret_slot);
        p_ret_slot[free_bit_pos] = std::byte{0};
        p_slab_start            += stride_;

        return ret_slot;
    }
}

bool SlabAllocator::deallocate(void* p) {
    if (p == nullptr) return true;

    Slot* p_slot               = static_cast<Slot*>(p);
    std::byte* p_free_slot     = static_cast<std::byte*>(p);

    /* check that slot address is valid */
    std::uintptr_t addr  = reinterpret_cast<std::uintptr_t>(p);
    std::uintptr_t key   = addr >> addr_range_map_shift;
    auto it              = addr_range_map.find(key);

    if (it == addr_range_map.end()) return false;
    std::vector<SlabRange>& addr_ranges = it->second;
    bool valid_ptr = false;

    for (const SlabRange& range : addr_ranges) {
        std::uintptr_t first_slot_addr = reinterpret_cast<std::uintptr_t>(range.p_first_slot);
        std::uintptr_t slots_end_addr  = reinterpret_cast<std::uintptr_t>(range.p_slots_end);

        /* falls within range */
        if (first_slot_addr <= addr && addr < slots_end_addr) {

            /* on proper stride boundary */
            if ((addr - first_slot_addr) % stride_ == 0) {

                /* isn't in fresh slab region */
                bool is_current_slab = (range.p_slots_end == p_slab_end);
                if (is_current_slab && addr >= reinterpret_cast<std::uintptr_t>(p_slab_start))
                    return false;

                if (p_free_slot[free_bit_pos] == std::byte{1}) return false;
                valid_ptr = true;
            } else {
                break;
            }
        }
    }

    if (!valid_ptr) return false;

    /* push onto free list */
    p_free_slot[free_bit_pos]  = std::byte{1};
    p_slot->p_next             = p_free_list_head;
    p_free_list_head           = p_slot;

    return true;
}
