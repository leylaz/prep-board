#pragma once

#include <cstdint>
#include <string_view>

// MOESI coherence for one cache line in one private cache, snooping protocol.
enum class State : std::uint8_t { M, O, E, S, I };

enum class Event : std::uint8_t {
    LocalRead,    // this core loads
    LocalWrite,   // this core stores
    RemoteRead,   // another cache issues a read (BusRd)
    RemoteWrite,  // another cache issues a read-for-ownership (BusRdX), i.e. remote write/invalidate
    Evict,        // this cache replaces the line
};

// What this cache does on the transition. More than one action can be set.
struct Actions {
    bool bus_read = false;            // issue BusRd (fetch the line, shared)
    bool bus_read_exclusive = false;  // issue BusRdX (fetch the line and invalidate others)
    bool bus_upgrade = false;         // issue an upgrade: invalidate others without fetching data
    bool send_data = false;           // supply the line to the requesting cache
    bool writeback = false;           // write the dirty line back to memory
    bool operator==(const Actions&) const = default;
};

struct Transition {
    State next;
    Actions actions;
    bool operator==(const Transition&) const = default;
};

// Conventions (what the tests check):
//   - others_have_copy only matters for LocalRead in I. It is the snoop "shared"
//     response: true means another cache holds the line.
//   - Only a dirty owner (M or O) supplies data on a remote request. On a
//     remote request to a clean line (E or S), memory supplies the data.
//   - Clean lines are evicted silently. Dirty lines are written back.
Transition transition(State s, Event e, bool others_have_copy = false);

std::string_view to_string(State s);
std::string_view to_string(Event e);
