#include "dwcas_stack.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <cstdint>
#include <latch>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace {

struct Order : StackNode {
    std::atomic<int> owners{0};
    std::uint64_t uses = 0;  // plain on purpose: handing a node over must order it
};

}  // namespace

TEST(DwcasStack, EmptyPopReturnsNull) {
    DwcasStack<Order> s;
    EXPECT_EQ(s.pop(), nullptr);
    EXPECT_EQ(s.pop(), nullptr);
}

TEST(DwcasStack, LastInFirstOut) {
    std::vector<Order> nodes(100);
    DwcasStack<Order> s;
    for (auto& n : nodes) s.push(&n);
    for (int i = 99; i >= 0; --i) ASSERT_EQ(s.pop(), &nodes[i]);
    EXPECT_EQ(s.pop(), nullptr);
}

TEST(DwcasStack, EveryChangeMovesTheTagByOne) {
    Order a, b;
    DwcasStack<Order> s;
    std::uint64_t t = s.tag();
    for (int i = 0; i < 1000; ++i) {
        s.push(&a);
        ASSERT_EQ(s.tag(), ++t);
        s.push(&b);
        ASSERT_EQ(s.tag(), ++t);
        ASSERT_EQ(s.pop(), &b);
        ASSERT_EQ(s.tag(), ++t);
        ASSERT_EQ(s.pop(), &a);
        ASSERT_EQ(s.tag(), ++t) << "the pop that empties the stack must keep the tag going";
    }
}

// Few nodes and many threads, so the same addresses come back to the head all the time.
TEST(DwcasStackThreads, ANodeHasOneOwnerAtATime) {
    constexpr int kThreads = 8;
    constexpr int kRounds = 50'000;
    std::vector<Order> nodes(kThreads + 2);
    DwcasStack<Order> s;
    for (auto& n : nodes) s.push(&n);
    std::vector<std::string> errors(kThreads);
    std::vector<std::uint64_t> popped(kThreads);
    std::latch start{kThreads};
    std::vector<std::thread> threads;
    for (int t = 0; t < kThreads; ++t)
        threads.emplace_back([&, t] {
            start.arrive_and_wait();
            Order* held[2];
            for (int i = 0; i < kRounds && errors[t].empty(); ++i) {
                int n = 0;
                while (n < 1 + i % 2) {
                    Order* o = s.pop();
                    if (!o) break;
                    if (o->owners.fetch_add(1, std::memory_order_relaxed) != 0) errors[t] = "two threads own one node";
                    ++o->uses;
                    ++popped[t];
                    held[n++] = o;
                }
                while (n > 0) {
                    held[--n]->owners.fetch_sub(1, std::memory_order_relaxed);
                    s.push(held[n]);
                }
            }
        });
    for (auto& th : threads) th.join();
    for (const auto& e : errors) ASSERT_EQ(e, "");
    std::uint64_t uses = 0, total = 0;
    std::set<Order*> left;
    for (std::size_t i = 0; i <= nodes.size(); ++i)
        if (Order* o = s.pop()) left.insert(o);
    EXPECT_EQ(left.size(), nodes.size()) << "nodes were lost, or are in the stack twice";
    EXPECT_EQ(s.pop(), nullptr);
    for (auto& n : nodes) uses += n.uses;
    for (auto p : popped) total += p;
    EXPECT_EQ(uses, total);
}
