# 34 Double-checked locking

## Problem

Write `Lazy<T>` in `lazy.hpp`, in C++20. `get()` creates the object the first time it is called, exactly once, whatever the number of threads. After that, `get()` takes no lock.

Use one atomic pointer and one mutex: check the pointer, take the mutex, check again, create, publish.

## The contract

- **Who destroys the object.** The `Lazy` owns it, and `~Lazy()` destroys it. If `get()` was never called, there is nothing to destroy. No thread may still be using the object by then.
- **What happens if the constructor of `T` throws.** The exception reaches the thread that ran the constructor. Nothing is stored, the mutex is released, and the next `get()` tries again. A thread that was already waiting for the mutex may be the one that retries.

The mutex type is a template parameter only so that the tests can count who asks for it. Use it like a `std::mutex`.

## Your memory orders

Fill in this table before you run the tests.

| Operation | My order | Pairs with (operation, thread) | What breaks if it is weaker |
|---|---|---|---|
| First check, without the mutex | | | |
| Second check, under the mutex | | | |
| Store of the pointer | | | |
| `~Lazy`: load of the pointer | | | |

## Explain aloud

1. Why is this broken with a plain `T*` instead of an atomic? Give one reason from the C++ standard, one thing the compiler may do, and one thing the hardware may do.
2. What can go wrong between `new T` and the store of the pointer? Write it down as a two-thread timeline:

   | Step | Thread 1 (creates) | Thread 2 (first check) |
   |---|---|---|
   | 1 | | |
   | 2 | | |
   | 3 | | |
   | 4 | | |

3. What does each load and each store need, and why?
4. Why can the second check be weaker than the first? What does the work for it instead?
5. What goes wrong without the second check?
6. On x86-64, which of your operations compile to a plain `mov`? Does that make the plain-pointer version safe there?
7. On AArch64, which instructions do they become? What does the fast path cost?

## Compare

| | `Lazy<T>` | Function-local `static` | `std::call_once` |
|---|---|---|---|
| Who makes it thread-safe | | | |
| Fast path, in instructions | | | |
| Constructor throws | | | |
| When the object is destroyed | | | |
| One per program, or one per object | | | |
| Constructor asks for the object again | | | |

Look at the assembly that GCC makes for a function-local `static` with a constructor. What does it load first, and with which order?

## What the tests check

- Nothing is built before the first `get()`, and exactly one object is built after it.
- The object is destroyed once, with the `Lazy`.
- `get()` doesn't touch the mutex once the object exists.
- A thread that waited for the mutex doesn't build a second object.
- With 8 threads, everyone sees the same, fully built object.
- After a constructor throws, a later `get()` retries, on one thread and on many.

A missing memory order rarely fails on x86, so run the `tsan` preset too.

## Follow-ups (not tested)

1. Drop the mutex: every thread builds an object, and a CAS decides which one stays. When is that acceptable?
2. Store the object inside the `Lazy` instead of using `new`. What do you publish then?
3. The fast path runs on 64 cores at once. What state is the cache line with the pointer in, and what could spoil it?
4. Why was double-checked locking impossible to write portably before C++11 (Meyers and Alexandrescu, "C++ and the Perils of Double-Checked Locking", 2004)?

## Run

`ctest` doesn't rebuild, so build first.

```
cmake --preset debug && cmake --build --preset debug --target test_lazy && ctest --preset debug -L 34_double_checked_locking
cmake --preset asan  && cmake --build --preset asan  --target test_lazy && ctest --preset asan  -L 34_double_checked_locking
cmake --preset tsan  && cmake --build --preset tsan  --target test_lazy && ctest --preset tsan  -L 34_double_checked_locking
```
