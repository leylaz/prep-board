#include "moesi.hpp"

#include <gtest/gtest.h>

#include <ostream>
#include <string>

namespace {

struct Row {
    State from;
    Event event;
    bool others_have_copy;
    Transition expected;
};

// Shorthand for action sets.
constexpr Actions kNone{};
constexpr Actions kBusRd{.bus_read = true};
constexpr Actions kBusRdX{.bus_read_exclusive = true};
constexpr Actions kUpgrade{.bus_upgrade = true};
constexpr Actions kSend{.send_data = true};
constexpr Actions kWb{.writeback = true};

// The full expected table: 5 states x 5 events, plus the shared/unshared split for I + LocalRead.
const Row kTable[] = {
    // M: dirty, exclusive
    {State::M, Event::LocalRead, false, {State::M, kNone}},
    {State::M, Event::LocalWrite, false, {State::M, kNone}},
    {State::M, Event::RemoteRead, false, {State::O, kSend}},
    {State::M, Event::RemoteWrite, false, {State::I, kSend}},
    {State::M, Event::Evict, false, {State::I, kWb}},
    // O: dirty, shared, this cache owns it
    {State::O, Event::LocalRead, true, {State::O, kNone}},
    {State::O, Event::LocalWrite, true, {State::M, kUpgrade}},
    {State::O, Event::RemoteRead, true, {State::O, kSend}},
    {State::O, Event::RemoteWrite, true, {State::I, kSend}},
    {State::O, Event::Evict, true, {State::I, kWb}},
    // E: clean, exclusive
    {State::E, Event::LocalRead, false, {State::E, kNone}},
    {State::E, Event::LocalWrite, false, {State::M, kNone}},
    {State::E, Event::RemoteRead, false, {State::S, kNone}},
    {State::E, Event::RemoteWrite, false, {State::I, kNone}},
    {State::E, Event::Evict, false, {State::I, kNone}},
    // S: clean or dirty-elsewhere, shared
    {State::S, Event::LocalRead, true, {State::S, kNone}},
    {State::S, Event::LocalWrite, true, {State::M, kUpgrade}},
    {State::S, Event::RemoteRead, true, {State::S, kNone}},
    {State::S, Event::RemoteWrite, true, {State::I, kNone}},
    {State::S, Event::Evict, true, {State::I, kNone}},
    // I: not present
    {State::I, Event::LocalRead, false, {State::E, kBusRd}},
    {State::I, Event::LocalRead, true, {State::S, kBusRd}},
    {State::I, Event::LocalWrite, false, {State::M, kBusRdX}},
    {State::I, Event::RemoteRead, false, {State::I, kNone}},
    {State::I, Event::RemoteWrite, false, {State::I, kNone}},
    {State::I, Event::Evict, false, {State::I, kNone}},
};

std::string describe(const Actions& a) {
    std::string s;
    if (a.bus_read) s += "BusRd ";
    if (a.bus_read_exclusive) s += "BusRdX ";
    if (a.bus_upgrade) s += "Upgrade ";
    if (a.send_data) s += "SendData ";
    if (a.writeback) s += "Writeback ";
    return s.empty() ? "none" : s;
}

}  // namespace

// Readable failure messages.
std::ostream& operator<<(std::ostream& os, const Transition& t) {
    return os << to_string(t.next) << " / " << describe(t.actions);
}

class MoesiTable : public ::testing::TestWithParam<Row> {};

TEST_P(MoesiTable, Matches) {
    const Row& r = GetParam();
    EXPECT_EQ(transition(r.from, r.event, r.others_have_copy), r.expected);
}

INSTANTIATE_TEST_SUITE_P(
    AllRows, MoesiTable, ::testing::ValuesIn(kTable),
    [](const ::testing::TestParamInfo<Row>& info) {
        std::string name = std::string(to_string(info.param.from)) + "_" +
                           std::string(to_string(info.param.event));
        if (info.param.from == State::I && info.param.event == Event::LocalRead)
            name += info.param.others_have_copy ? "_Shared" : "_Unshared";
        return name;
    });

TEST(Moesi, SharedFlagIgnoredOutsideIRead) {
    for (const Row& r : kTable) {
        if (r.from == State::I && r.event == Event::LocalRead) continue;
        EXPECT_EQ(transition(r.from, r.event, !r.others_have_copy), r.expected)
            << to_string(r.from) << " " << to_string(r.event);
    }
}

TEST(Moesi, DirtyDataNeverLostAcrossSharing) {
    // Core 0 writes (I -> M), core 1 reads (M -> O, data sent), core 0 evicts (writeback).
    Transition t = transition(State::I, Event::LocalWrite);
    ASSERT_EQ(t.next, State::M);
    t = transition(t.next, Event::RemoteRead);
    ASSERT_EQ(t.next, State::O);
    EXPECT_TRUE(t.actions.send_data);
    EXPECT_FALSE(t.actions.writeback);  // the point of O: no writeback on sharing
    t = transition(t.next, Event::Evict);
    EXPECT_EQ(t.next, State::I);
    EXPECT_TRUE(t.actions.writeback);
}
