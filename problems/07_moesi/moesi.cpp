#include "moesi.hpp"

#include <stdexcept>

Transition transition(State /*s*/, Event /*e*/, bool /*others_have_copy*/) {
    throw std::logic_error("not implemented");
}

// Provided (not part of the exercise): names for readable test output.
std::string_view to_string(State s) {
    switch (s) {
        case State::M: return "M";
        case State::O: return "O";
        case State::E: return "E";
        case State::S: return "S";
        case State::I: return "I";
    }
    return "?";
}

std::string_view to_string(Event e) {
    switch (e) {
        case Event::LocalRead: return "LocalRead";
        case Event::LocalWrite: return "LocalWrite";
        case Event::RemoteRead: return "RemoteRead";
        case Event::RemoteWrite: return "RemoteWrite";
        case Event::Evict: return "Evict";
    }
    return "?";
}
