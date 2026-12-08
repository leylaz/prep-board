# 00 C++ fundamental and integer types

## Problem

An in-depth warm-up on the C++ type system, the way performance and quant interviews probe it: integer widths and data models, the three `char` types, signed versus unsigned behavior, promotions and the usual arithmetic conversions, fixed-width types, `bool` and IEEE-754, layout and aliasing, C++-only type features, and the x86-64 instructions underneath all of it.

There are three kinds of work:

1. **Written questions** (most of this page). Answer them on paper or in your own notes first. The worked answers, with the standard's section names (for example [conv.prom]), are in `SOLUTIONS.md` on the solutions branch.
2. **Write-the-code tasks in C++**, marked **(code)**. Fill in `int_types.cpp` (and `magnitude` and `Order` in `int_types.hpp`). The tests in `test_int_types.cpp` fail until they are right.
3. **Assembly**, Part 9. Write the functions in `int_types_asm.S` (GAS, `.intel_syntax noprefix`). `test_int_types_asm.cpp` calls them from C++ and checks edge cases.

Questions inside each part go from mechanics, to why, to tradeoffs.

## Conventions

- **Language.** All code is C++20 unless a question names another standard on purpose. C-versus-C++ differences are asked as a C++ snippet followed by "What would C do?". You never write C.
- **Default target.** Unless a question says otherwise: x86-64 Linux, System V ABI, LP64 data model, glibc and libstdc++, GCC 15 or Clang 21, `-std=c++20 -O2 -Wall -Wextra`. "LLP64" means Windows x64 with MSVC, and those contrast questions are labeled **[Windows x64 / MSVC]**.
- **Predict the output** means: what does the program print on the stated target with both GCC and Clang? If the two compilers differ, say how and why.
- **UB / implementation-defined / well-defined.** Name which one, and why. For UB, say what a compiler can do with it and how you would catch it (for example `-fsanitize=undefined`).
- `main(int argc, char**)` with `argc` used in the snippet is a trick to make a value unknown at compile time (`argc` is 1 when the program is run with no arguments), so the compiler cannot fold the expression.

## Part 1: Integer types and their guarantees

### 1.1 Minimum widths and real widths

For `char`, `short`, `int`, `long` and `long long`:

1. Give the minimum width in bits that the C++ standard guarantees.
2. Give the actual width on x86-64 Linux (LP64) and on **[Windows x64 / MSVC]** (LLP64).
3. What ordering between the five types does the standard guarantee, and what does it not guarantee? Is a platform with `sizeof(int) == sizeof(long long) == 8` conforming?

### 1.2 What `sizeof` counts

1. What is `sizeof(char)`, and is that a fact about the target or about the language?
2. `sizeof` returns a count of what unit? How do you get the width of a type in bits?
3. The TI C2000 (C28x) DSP compiler has `CHAR_BIT == 16` and `sizeof(int) == 1`. Is that conforming C++? Does `std::uint8_t` exist there? What does `sizeof(std::uint16_t)` return?

### 1.3 Data models and porting bugs

1. Fill in the sizes in bytes:

   | Type | ILP32 (i386 Linux) | LP64 (x86-64 Linux, AArch64 Linux, macOS) | LLP64 (Windows x64) |
   |---|---|---|---|
   | `int` | | | |
   | `long` | | | |
   | `long long` | | | |
   | pointer | | | |
   | `size_t` | | | |

2. This code works on x86-64 Linux. Find every bug that appears when it is built for **[Windows x64 / MSVC]**, and fix each one portably. Assume the heap is above 4 GiB on Windows (normal with 64-bit ASLR) and that `trace.bin` is a 6 GiB performance trace.

   ```cpp
   #include <cstdio>

   long tag_ptr(void* p) { return reinterpret_cast<long>(p) | 1; }   // low bit marks "dirty"
   void report(std::size_t bytes) { std::printf("%ld bytes\n", bytes); }
   long trace_end(std::FILE* f) {
       std::fseek(f, 0, SEEK_END);
       return std::ftell(f);
   }
   ```

3. A colleague stores a TSC cycle count in `long` "because long is 64-bit". When is that wrong, and what type should it be?

### 1.4 `numeric_limits`

Predict the output.

```cpp
#include <iostream>
#include <limits>

int main() {
    using I = std::numeric_limits<int>;
    using UL = std::numeric_limits<unsigned long>;
    using D = std::numeric_limits<double>;
    std::cout << I::min() << ' ' << I::max() << ' ' << I::digits << ' ' << I::is_signed << '\n';
    std::cout << UL::max() << ' ' << UL::digits << ' ' << std::numeric_limits<char>::is_signed << '\n';
    std::cout << D::digits << ' ' << D::digits10 << ' ' << D::max_digits10 << '\n';
    std::cout << D::min() << ' ' << D::lowest() << ' ' << D::denorm_min() << '\n';
}
```

Then: why is `digits` 31 for `int` and not 32, and which one of `D::min()` and `D::lowest()` is the most negative `double`?

### 1.5 Why `-2147483648` is not an `int` literal

```cpp
auto a = -2147483648;
auto b = -2147483647 - 1;
auto c = -0x80000000;
```

1. What are the types and values of `a`, `b` and `c` on LP64? On **[Windows x64 / MSVC]**?
2. Why does `<climits>` define `INT_MIN` as `(-INT_MAX - 1)` and not as `-2147483648`?

### 1.6 Integer literal types

1. Give the type of each literal on LP64 and on **[Windows x64 / MSVC]**:
   `2147483648`, `0x80000000`, `4294967295`, `0xFFFFFFFF`, `037777777777`, `0x7FFFFFFFFFFFFFFF`, `0x8000000000000000`, `18446744073709551615u`, `0100`, `0b1010'0000u`, `4096ul`, `1'000'000'000ull`.
2. State the rule: how is the type chosen for a decimal literal without a suffix, and how for hex, octal and binary literals? Why the difference?
3. C++23 adds the `z` and `uz` suffixes. What are the types of `64z` and `64uz` on LP64, and what problem do they solve? (Hint: `std::max(v.size(), 64)`.)
4. Predict the output, with GCC and with Clang. Is the program well-formed?

   ```cpp
   #include <cstdio>

   int main() {
       std::printf("%d %zu\n", -9223372036854775808 < 0, sizeof(9223372036854775808));
   }
   ```

### 1.7 Overflow inside constant expressions

```cpp
#include <cstdint>

constexpr std::int64_t kDayNs = 24 * 60 * 60 * 1000 * 1000 * 1000;   // line A
const std::int64_t kTimeoutNs = 5 * 1000 * 1000 * 1000;               // line B
std::int64_t to_ns(int seconds) { return seconds * 1000 * 1000 * 1000; }  // line C
```

1. What happens at each line (compile error, warning, wrong value, UB at run time)? What value does `kTimeoutNs` hold?
2. Why is line A a hard error while line C compiles silently?
3. Fix all three.

## Part 2: `char` is three types

### 2.1 Overloads and specializations

Predict the output on x86-64 Linux. Then say what changes on AArch64 Linux (simulate it with `-funsigned-char`).

```cpp
#include <cstdint>
#include <iostream>
#include <type_traits>

void f(char) { std::cout << "char\n"; }
void f(signed char) { std::cout << "signed char\n"; }
void f(unsigned char) { std::cout << "unsigned char\n"; }

template <class T> struct Name { static constexpr const char* v = "primary"; };
template <> struct Name<signed char> { static constexpr const char* v = "signed char"; };

int main() {
    std::cout << std::is_same_v<char, signed char> << std::is_same_v<char, unsigned char>
              << std::is_signed_v<char> << '\n';
    f('A');
    f(std::int8_t{65});
    f(std::uint8_t{65});
    std::cout << (static_cast<char>(-1) < 0 ? "signed\n" : "unsigned\n");
    std::cout << Name<char>::v << ' ' << Name<std::int8_t>::v << '\n';
}
```

### 2.2 `int8_t` and `uint8_t` through iostream and `std::format`

Predict the output exactly, including any non-printing bytes.

```cpp
#include <cstdint>
#include <format>
#include <iostream>

int main() {
    std::uint8_t ttl = 64;      // Linux default IPv4 TTL
    std::uint8_t proto = 17;    // IPPROTO_UDP
    std::int8_t rssi_dbm = -67; // Wi-Fi signal strength
    std::cout << "ttl=" << ttl << " proto=" << proto << " rssi=" << +rssi_dbm << '\n';
    std::cout << "ttl=" << +ttl << " proto=" << unsigned{proto} << '\n';
    std::cout << std::format("ttl={} proto={} rssi={}\n", ttl, proto, rssi_dbm);
}
```

Why does iostream treat `uint8_t` as a character and `std::format` treat it as a number?

### 2.3 Signedness of plain `char` (code)

```cpp
// Count UTF-8 lead bytes of multi-byte sequences (0xC2..0xF4).
int count_lead_bytes(const char* s, std::size_t n) {
    int count = 0;
    for (std::size_t i = 0; i < n; ++i)
        if (s[i] >= 0xC2 && s[i] <= 0xF4) ++count;
    return count;
}
```

1. For the input `"héllo 日本"` (UTF-8: `68 C3 A9 6C 6C 6F 20 E6 97 A5 E6 9C AC`), what does this return on x86-64 Linux, and on AArch64 Linux? Which warning flags catch it?
2. **(code)** Write `count_lead_bytes` in `int_types.cpp` so it is right on both.

### 2.4 Negative indices and `<cctype>`

```cpp
#include <cctype>
#include <string>

int histogram[256];

void tally(const std::string& s) {
    for (char c : s) ++histogram[c];
}

bool is_word(const std::string& s) {
    for (char c : s)
        if (!std::isalpha(c)) return false;
    return true;
}
```

1. What goes wrong when `s` is `"café"` in UTF-8? Is it UB, and which tool catches it?
2. Why is `std::isalpha(c)` with a negative `c` a problem, even though `isalpha` takes an `int`? What do glibc and **[Windows x64 / MSVC]** (debug CRT) do with it?
3. Fix both functions.

### 2.5 `EOF`

```cpp
#include <cstdio>

int main() {
    char c;
    while ((c = std::getchar()) != EOF) std::putchar(c);
}
```

The input is the 5 bytes `41 42 FF 43 44`. What happens on x86-64 Linux, and on AArch64 Linux? Fix it.

### 2.6 `char8_t` and `u8` literals

1. This line compiled in C++17. Why is it an error in C++20? Give three ways to fix it, with their tradeoffs.

   ```cpp
   const char* unit = u8"µs";
   ```

2. What is `sizeof(u8"µs")`?
3. Can a `char8_t*` be used to read the bytes of any object, the way `unsigned char*` can?

### 2.7 `wchar_t`, `char16_t`, `char32_t`

1. Give `sizeof(wchar_t)` and the signedness of `wchar_t` on x86-64 Linux and **[Windows x64 / MSVC]**. What encoding does a `wchar_t` string use on each?
2. Give `sizeof(L"日本")`, `sizeof(u"😀")`, `sizeof(U"😀")` and `sizeof(u8"😀")` on Linux. Which of them changes on Windows?
3. Does `char16_t c = u'😀';` compile? Why or why not?
4. A portable library wants one string type for file paths on Linux and Windows. What does `std::filesystem::path::value_type` do, and why?

### 2.8 Character literal type, and C

```cpp
#include <cstdio>

int main() {
    std::printf("%zu %zu %d %d\n", sizeof('a'), sizeof("a"), '\xFF' == 0xFF, 'RIFF');
}
```

1. Predict the output.
2. What would C do here? (Assume the same target, `gcc -std=c17`.)
3. `'RIFF'` is a multicharacter literal. What is its type, is its value portable, and where do you meet these in real code?

### 2.9 Choosing a byte type

For a buffer of raw bytes (a packet, a file block, a serialized message), compare `char`, `signed char`, `unsigned char`, `std::uint8_t` and `std::byte` on:

1. Which of them may alias any object ([basic.lval])?
2. Arithmetic and comparisons (which ones surprise you)?
3. Printing through iostream.
4. Which one you would pick for a parser's input buffer, and why.

## Part 3: Signed versus unsigned behavior

### 3.1 Unsigned arithmetic wraps

Predict the output.

```cpp
#include <cstdint>
#include <cstdio>

// RFC 1982 serial-number comparison, as in Linux's before() for TCP sequence numbers.
bool seq_before(std::uint32_t a, std::uint32_t b) { return static_cast<std::int32_t>(a - b) < 0; }

int main() {
    std::uint32_t a = 0;
    --a;
    std::uint16_t b = 65535;
    ++b;
    unsigned c = 3'000'000'000u + 2'000'000'000u;
    std::uint64_t d = 0 - std::uint64_t{1};
    std::printf("%u %u %u %llu\n", a, unsigned{b}, c, static_cast<unsigned long long>(d));
    std::printf("%d %d\n", seq_before(0xFFFF'FF00u, 0x0000'0100u), seq_before(0x0000'0100u, 0xFFFF'FF00u));
}
```

1. Which lines rely on well-defined wraparound, and which on a conversion? Was `seq_before` well-defined in C++17?
2. Why is `++b` on a `uint16_t` not "unsigned 16-bit arithmetic"?

### 3.2 Signed overflow is UB, two's complement or not

```cpp
#include <climits>
#include <cstdio>

__attribute__((noinline)) bool will_wrap(int x) { return x + 1 < x; }
__attribute__((noinline)) bool will_wrap_u(unsigned x) { return x + 1 < x; }

int main(int argc, char**) {
    int x = INT_MAX - 1 + argc;   // INT_MAX
    std::printf("%d %d\n", will_wrap(x), will_wrap_u(static_cast<unsigned>(x) * 2 + 1));
}
```

1. Predict the output at `-O2` with GCC and Clang, at `-O0` with each, and with `-fwrapv`.
2. C++20 requires two's complement representation. Why is signed overflow still undefined?
3. How do you prove the overflow happens at run time?

### 3.3 Why compilers want signed overflow to be UB

Both functions sum a window of a price series. The target is x86-64, where pointers are 64-bit and `int` is 32-bit.

```cpp
long window_sum_i(const int* x, int off, int n) {
    long s = 0;
    for (int i = 0; i < n; ++i) s += x[off + i];
    return s;
}

long window_sum_u(const int* x, unsigned off, unsigned n) {
    long s = 0;
    for (unsigned i = 0; i < n; ++i) s += x[off + i];
    return s;
}
```

1. In `window_sum_u`, what can `off + i` do that `off + i` in `window_sum_i` is assumed never to do?
2. What does that let the compiler do with the `int` version's address computation (think 64-bit pointer, 32-bit index)? This is called induction-variable widening. Question 9.12 has the real GCC and Clang output to check against.
3. Name one more classic transformation that depends on signed loop counters not wrapping.

### 3.4 Shifts

For each expression on x86-64 (32-bit `int`), say whether it is UB, implementation-defined or well-defined, and give the value if defined. Answer for C++17, C++20 and C (C17). `n` is an `unsigned` equal to 32 at run time, and `b` is a `std::uint8_t` equal to `0x80`.

| Expression | C++17 | C++20 | C17 |
|---|---|---|---|
| `1 << 31` | | | |
| `-1 << 3` | | | |
| `-16 >> 2` | | | |
| `0xDEADBEEFu << n` | | | |
| `b << 24` | | | |

Then: what does the x86 `shl` instruction do with a count of 32 for a 32-bit register, what do AArch64 `lsl` (register form) and 32-bit Arm do, and why does that make the C++ rule a portability rule and not just pedantry?

### 3.5 Big-endian load (code)

```cpp
std::uint64_t load_be64(const unsigned char* p) {
    return (p[0] << 56) | (p[1] << 48) | (p[2] << 40) | (p[3] << 32) |
           (p[4] << 24) | (p[5] << 16) | (p[6] << 8) | p[7];
}
```

The input is a nanosecond timestamp from a packet capture, `18 0F 31 DB 69 96 80 00` (2024-12-08 12:00:00 UTC).

1. Find every bug. Which of them is UB, and which compiles to a wrong value without any UB?
2. A 32-bit version, `p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]`, is used everywhere. Is it correct in C++20? In C++17? What would C do?
3. **(code)** Write `load_be64` and `store_be64`.

### 3.6 Division and modulo of negative numbers (code)

```cpp
#include <cstdio>

int main(int argc, char**) {
    const int seven = 6 + argc;
    std::printf("%d %d %d %d %d\n", -seven / 2, -seven % 2, seven % -2, -seven / -2, (-seven / 2) * 2 + (-seven % 2));
    const int hash = -1'640'531'527 * argc;  // a 32-bit multiplicative hash that came out negative
    std::printf("%d %d\n", hash % 1024, hash & 1023);
}
```

1. Predict the output. What rule fixes the sign of `%`, and since which standard?
2. `buckets[hash % 1024]` is used to pick one of 1024 buckets. What goes wrong, and why is `hash & 1023` different?
3. What do `INT_MIN / -1` and `INT_MIN % -1` do on x86-64 Linux at run time, and what does the standard say? Why is `%` included, when the mathematical answer is 0? What happens on AArch64?
4. **(code)** Write `floor_div` and `floor_mod` (round toward negative infinity, remainder takes the sign of the divisor). Use case: bucketing a trade at -1.5 ms relative to the session start into 1 ms bars must give bar -2.

### 3.7 Negation and `abs` (code)

```cpp
int m = INT_MIN;      // at run time
unsigned u = 5;
```

1. What are `-m`, `std::abs(m)`, `-u` and `0u - static_cast<unsigned>(m)`? Which are UB?
2. **(code)** Write `magnitude_u32(int32_t)` returning |x| as `uint32_t`, correct for `INT32_MIN`.

### 3.8 Conversions

Predict the output, and classify each conversion as well-defined, implementation-defined or UB in C++20, C++17 and C.

```cpp
#include <cstdint>
#include <cstdio>

int main(int argc, char**) {
    int s = -argc;                                   // -1
    unsigned u = s;
    std::uint64_t u64 = s;
    std::uint32_t big = 2'999'999'999u + argc;       // 3'000'000'000
    std::int32_t back = static_cast<std::int32_t>(big);
    int n = 99'999 + argc;                           // 100'000
    std::int16_t narrow = n;
    std::uint8_t pct = n / 333;                      // 300
    std::printf("%u %llu %d %d %u\n", u, static_cast<unsigned long long>(u64), back, narrow, unsigned{pct});
}
```

Then: which of these lines fail to compile with GCC and with Clang, and why?

```cpp
int n = 100'000;
int x{3'000'000'000u};
std::int16_t narrow{n};
unsigned v{-1};
std::uint8_t ok{255};
```

### 3.9 Checking for overflow (code)

1. What do `__builtin_add_overflow` and `__builtin_mul_overflow` return, what do they store, and what happens with mixed argument types, for example `__builtin_add_overflow(-1, 0u, &u32)`?
2. C23 has `<stdckdint.h>` with `ckd_add`, `ckd_sub` and `ckd_mul`, and C++26 adopts it. Can you use it with GCC 15 or Clang 21 in C++20 mode? In C++26 mode?
3. Why is "compute it, then check whether it overflowed" (`if (a + b < a)`) wrong for `int` but right for `unsigned`?
4. **(code)** Write `checked_add_i32` and `checked_mul_i64` with the builtins' semantics (store the wrapped result, return true on overflow), without builtins and without a wider type.
5. Which of these compiles to the cheapest code on x86-64, and what instruction does it use? (Question 9.4 has you write it.)

### 3.10 Tradeoffs: signed or unsigned

1. You compute `end_ns - start_ns` from two `CLOCK_MONOTONIC` readings, or from TSC readings on two different sockets. Should the difference be `int64_t` or `uint64_t`? What range does `int64_t` nanoseconds cover?
2. What do `-fwrapv` and `-ftrapv` (or `-fsanitize=signed-integer-overflow`) each trade away? Would you ship either?
3. The Google C++ style guide and Stroustrup prefer signed integers for arithmetic, even for sizes. What is the argument, and what is the counterargument?

## Part 4: Integer promotions and the usual arithmetic conversions

### 4.1 Types of expressions

Give the type of each expression on LP64. All variables are as declared.

```cpp
std::uint8_t a = 200, b = 100;
short s = 0;
bool t = true;
char c = 'x';
std::uint16_t h = 0;
unsigned u = 0;
std::uint32_t x = 0;
```

`a + b`, `a & 0x0F`, `~a`, `s * s`, `t + t`, `+c`, `-u`, `h * h`, `a += b`, `x - 1`, `a << 1u`, `x << 1LL`, `u + 1L`, `1ul + 1ll`, `std::int64_t{} + std::uint32_t{}`, `std::int64_t{} + std::uint64_t{}`.

Then state the integer promotion rule ([conv.prom]) and the five steps of the usual arithmetic conversions ([expr.arith.conv]) for two integer operands.

### 4.2 Small unsigned types

Predict the output.

```cpp
#include <cstdint>
#include <iostream>

int main() {
    std::uint8_t a = 200, b = 100;
    auto sum = a + b;
    std::uint8_t wrapped = a + b;
    std::cout << sum << ' ' << +wrapped << ' ' << ((a + b) > 255) << '\n';

    std::uint8_t data = 0xC5, check = 0x3A;  // check byte is the one's complement of data
    std::cout << (~data == check) << ' ' << (static_cast<std::uint8_t>(~data) == check) << ' ' << ~data << '\n';
}
```

### 4.3 `uint16_t * uint16_t`

```cpp
// Energy of a 16-bit ADC sample.
std::uint32_t square(std::uint16_t sample) { return sample * sample; }
```

1. What is `square(65535)`? Is there UB anywhere? Which tool shows it?
2. The function only uses unsigned types. Explain why it can still have signed overflow.
3. On a 16-bit-`int` target (AVR, MSP430), what type is `sample * sample`, and what is `square(65535)` there?
4. Fix it. Does the same problem exist for `std::uint32_t * std::uint32_t` on LP64? For `std::uint64_t`?

### 4.4 Comparisons across signedness

Give the value of each comparison on LP64 and on **[Windows x64 / MSVC]**.

| Expression | LP64 | LLP64 |
|---|---|---|
| `-1 < 0u` | | |
| `-1 < 0L` | | |
| `-1L < 0u` | | |
| `-1 < static_cast<unsigned short>(0)` | | |
| `-1LL < 0ul` | | |

Explain each one from [expr.arith.conv], not from memory.

### 4.5 Sizes and loop counters

Find the bug in each, say what happens at run time, and fix it.

```cpp
long sum_deltas(const std::vector<long>& ts_ns) {   // called with an empty trace
    long total = 0;
    for (int i = 0; i < ts_ns.size() - 1; ++i) total += ts_ns[i + 1] - ts_ns[i];
    return total;
}

long sum_backwards(const std::vector<int>& v) {
    long s = 0;
    for (unsigned i = v.size() - 1; i >= 0; --i) s += v[i];
    return s;
}
```

Which warning catches each, and is it on with `-Wall -Wextra` in GCC? In Clang?

### 4.6 Safe comparisons (code)

1. What do `std::cmp_less(-1, 0u)`, `std::in_range<std::uint8_t>(300)` and `std::in_range<unsigned>(-1)` return?
2. Why does `std::cmp_less('a', 1)` not compile?
3. Which of `-Wsign-compare`, `-Wsign-conversion` and `-Wconversion` are enabled by `-Wall` or `-Wextra` in GCC and in Clang?
4. **(code)** Write `safe_less(int64_t a, uint64_t b)` without `<utility>` and without a wider type.

### 4.7 Compound assignment and `++` on small types

Predict the output. Which line is UB?

```cpp
#include <cstdint>
#include <cstdio>

int main() {
    std::uint8_t x = 255;
    x += 1;
    std::int8_t y = 127;
    ++y;
    short s = 32767;
    s *= 2;
    std::uint16_t z = 0;
    z -= 1;
    std::printf("%d %d %d %d\n", x, y, s, z);
}
```

Compare `++y` on an `int8_t` holding 127 with `++i` on an `int` holding `INT_MAX`. Which tool would flag the `int8_t` case, and is that a UB check?

### 4.8 Bit-fields

```cpp
#include <cstdint>
#include <iostream>

struct Flags {
    int valid : 1;
    unsigned dirty : 1;
    int ref : 3;
    std::uint8_t kind : 4;
};

int main(int argc, char**) {
    Flags f{};
    f.valid = argc;      // 1
    f.ref = 4 + argc;    // 5
    f.dirty = argc;
    f.kind = 9;
    std::cout << f.valid << ' ' << f.ref << ' ' << f.dirty << ' ' << f.kind + 0 << ' ' << sizeof(Flags) << '\n';
}
```

1. Predict the output.
2. What is the type of `f.dirty + 0`, and why is it not `unsigned`?
3. Is a plain `int` bit-field signed in C++? In C?
4. `struct S { int a : 4; std::uint8_t b : 4; };` What is `sizeof(S)` with GCC on Linux, and with **[Windows x64 / MSVC]**? What else about bit-field layout is implementation-defined, and what does that mean for using bit-fields to describe a hardware register or a wire format?

### 4.9 Tradeoffs: warnings policy

A trading-system codebase builds with `-Wall -Wextra`. A teammate proposes adding `-Wconversion -Wsign-conversion -Werror`. What will it catch, what does it cost, and how would you roll it out?

## Part 5: Fixed-width and purpose types (`<cstdint>`, `<cstddef>`)

### 5.1 The `least` and `fast` types

1. Give `sizeof` of `int_least8_t`, `int_least16_t`, `int_fast8_t`, `int_fast16_t`, `int_fast32_t`, `int_fast64_t` and `intmax_t` on x86-64 glibc and on **[Windows x64 / MSVC]**.
2. Why is `int_fast32_t` 8 bytes on glibc x86-64, and is that actually faster? What does musl choose?
3. Why is `intmax_t` still 64-bit when GCC and Clang have `__int128`? Is `__int128` an integral type according to `std::is_integral` with libstdc++?

### 5.2 Exact-width types

1. What does the standard promise about `std::int32_t` (width, padding, representation)? Why is it optional?
2. On LP64 glibc, is `std::int64_t` `long` or `long long`? Why does that matter for overloads and for `printf`? What is it on **[Windows x64 / MSVC]** and on macOS?
3. Is `std::uint8_t` guaranteed to be `unsigned char`? Why would it matter?

### 5.3 `size_t`, `ptrdiff_t`, `intptr_t`

1. Give the underlying types on LP64 and **[Windows x64 / MSVC]**.
2. A trace reader maps a 6 GiB file and computes `int len = end - begin;`. What happens? Which type should `len` have?
3. What are `PTRDIFF_MAX` and `SIZE_MAX` on LP64? What happens when an object is larger than `PTRDIFF_MAX` bytes?
4. Why is `reinterpret_cast<std::uintptr_t>(p) & 63` the idiom for "offset within a 64-byte cache line", and not `(long)p & 63`?

### 5.4 `std::byte`

Which lines compile? For those that do, give the value.

```cpp
#include <cstddef>
std::byte b{0x3C};

auto r = b + 1;                          // 1
std::byte c = 0x3C;                      // 2
std::byte d{300};                        // 3
bool z = (b == 0);                       // 4
std::byte e = b << 2;                    // 5
void f() { b |= std::byte{0x80}; }       // 6
int i = std::to_integer<int>(b);         // 7
std::byte g = std::byte(300);            // 8
```

What is `std::byte` (what kind of type), and why does `std::byte{0x3C}` work at all?

### 5.5 `max_align_t`, `nullptr_t`, `new` alignment

1. What are `alignof(std::max_align_t)` and `sizeof(std::max_align_t)` on x86-64 Linux, and on **[Windows x64 / MSVC]**? Why do they differ?
2. What alignment does `malloc` return on glibc x86-64? What does `new` do for `struct alignas(64) Line { char b[64]; };` in C++17 and later, and what did it do before?
3. What is `sizeof(std::nullptr_t)`?

### 5.6 `ssize_t` and signed sizes

1. What is `ssize_t`, which standard defines it, and what range is it guaranteed to hold?
2. What does `std::ssize(v)` return for a `std::vector<int>`? Write the reverse loop over `v` with it.
3. Why did the committee add `std::ssize` (P1227), and why are containers' `size()` still unsigned?

### 5.7 `printf` format specifiers

```cpp
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>

int main() {
    std::int64_t ts_ns = 1'733'659'200'123'456'789;   // CLOCK_REALTIME, 2024-12-08 12:00:00.123456789 UTC
    std::size_t page = 4096;
    std::ptrdiff_t back = -64;
    std::uint32_t order_id = 3'000'000'000u;
    std::printf("%ld %d %d %d\n", ts_ns, page, back, order_id);
    std::printf("%" PRId64 " %zu %td %" PRIu32 "\n", ts_ns, page, back, order_id);
}
```

1. Predict the output on x86-64 Linux. Which specifiers in the first `printf` are wrong, and which warnings catch them?
2. Which of the bugs show up as a visibly wrong number on **[Windows x64 / MSVC]**, and why does the System V and Windows x64 calling convention keep one bad specifier from corrupting the arguments after it, when i386 cdecl does not?
3. What do iostream and `std::format` do differently, and when is a mismatch caught at compile time?

### 5.8 Internet checksum (code)

**(code)** Write `ipv4_checksum(data, len)` (RFC 1071): the 16-bit one's complement of the one's-complement sum of the data as big-endian 16-bit words, padding an odd final byte with a zero byte. The test header is `45 00 00 73 00 00 40 00 40 11 [00 00] C0 A8 00 01 C0 A8 00 C7` (192.168.0.1 to 192.168.0.199, UDP, TTL 64), whose checksum is `B8 61`. Watch out for the type of `~sum`.

### 5.9 Which type when

For each use, pick a type and say why, including the performance side:

1. An index into a `std::vector<float>` inside a hot loop.
2. A loop counter that counts down to 0.
3. A field in a binary market-data message.
4. A 64-bit mask of ready reservation-station entries.
5. The difference between two pointers into the same buffer.
6. Column indices of a 2-billion-edge sparse graph in CSR form, where the number of vertices is under 2^31.

## Part 6: `bool` and floating point

### 6.1 `bool` conversions and `std::vector<bool>`

1. Predict the output.

   ```cpp
   #include <iostream>
   #include <vector>

   int main() {
       bool b = 256;
       bool c = 0.1;
       int n = true + true;
       bool d = -0.0;
       std::cout << sizeof(bool) << ' ' << b << c << ' ' << n << ' ' << d << ' ' << std::boolalpha << b << '\n';

       std::vector<bool> flags(8);
       auto x = flags[0];   // what type?
       x = true;
       std::cout << std::noboolalpha << flags[0] << ' ' << sizeof(x) << '\n';
   }
   ```

2. Which of these compile?

   ```cpp
   std::vector<bool> v(8);
   bool* p = &v[0];                                   // 1
   void f() { for (bool& e : v) e = true; }           // 2
   void g() { bool b = false; b++; }                  // 3
   void h() { for (auto&& e : v) e = true; }          // 4
   ```

3. Two threads write `v[0]` and `v[1]` of a `std::vector<bool>` with no lock. Is that a data race? What about a `std::vector<char>`?

### 6.2 What a `bool` can hold

```cpp
unsigned char raw = 2;   // e.g. a byte read from a file
bool flag;
std::memcpy(&flag, &raw, 1);
std::printf("%d %d\n", flag ? 1 : 0, !flag ? 1 : 0);
```

What does the System V ABI say a `bool` holds in memory? Is this program UB? What can a compiler emit for `!flag` that makes the result look impossible?

### 6.3 IEEE-754 layout (code)

1. Give the sign, exponent and significand field widths and the exponent bias for binary32 and binary64.
2. Decode by hand: `0x3F800000`, `0x40490FDB`, `0x7F7FFFFF`, `0x00000001`.
3. Encode by hand: `-0.15625f` and `0.1f`. Why is `0.1f` not exact, and which way did it round?
4. Give `FLT_DIG`, `max_digits10` for `float`, `DBL_DIG`, `max_digits10` for `double`, `FLT_EPSILON` and `DBL_EPSILON`. What does each one mean?
5. **(code)** Write `decompose_f32`.

### 6.4 Denormals, FTZ and DAZ

```cpp
#include <cfloat>
#include <cstdio>
#include <xmmintrin.h>

__attribute__((noinline)) float halve(float x) { return x * 0.5f; }

int main() {
    volatile float tiny = FLT_MIN;                       // smallest normal float, 2^-126
    std::printf("mxcsr=%#x\n", _mm_getcsr());
    float r1 = halve(tiny);
    std::printf("%g\n", r1);
    _mm_setcsr((_mm_getcsr() & ~0x3Fu) | (1u << 15) | (1u << 6));   // clear sticky flags, set FTZ and DAZ
    std::printf("mxcsr=%#x\n", _mm_getcsr());
    float r2 = halve(tiny);
    std::printf("%g\n", r2);
    volatile float denormal = 5.87747175e-39f;           // 2^-127
    float r3 = denormal * 1.0f;
    std::printf("%g\n", r3);
}
```

1. Predict the output.
2. A reverb plugin's CPU use jumps 10x a few seconds after the input goes silent. What is happening in the hardware, roughly how many cycles does a denormal operation cost on recent Intel cores, and how does AMD Zen compare?
3. What are the downsides of turning FTZ and DAZ on for the whole process? How does `-ffast-math` turn them on with GCC?

### 6.5 Signed zero, infinity and NaN

```cpp
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>

int main(int argc, char**) {
    const double z = 0.0 * argc, nz = -0.0 * argc;
    const double nan = std::numeric_limits<double>::quiet_NaN() * argc;
    std::cout << (z == nz) << std::signbit(nz) << std::signbit(z) << ' '
              << (nan == nan) << (nan != nan) << (nan < 1.0) << (nan >= 1.0) << std::isnan(nan) << ' '
              << std::max(nan, 1.0) << ' ' << std::max(1.0, nan) << ' ' << std::fmax(nan, 1.0) << ' '
              << std::copysign(1.0, nz) << ' ' << std::sqrt(-1.0 * argc) << '\n';
}
```

1. Predict the output.
2. Why does `std::max` give different answers depending on argument order? What happens if you `std::sort` a vector that contains a NaN?
3. Is `1.0 / -0.0` UB in C++? What do GCC and Clang do on x86-64, and which sanitizer flag reports it?

### 6.6 Rounding and literals

Predict the output.

```cpp
#include <cstdio>

int main() {
    float f = 0.1f;
    std::printf("%d %d %d\n", f == 0.1, f == 0.1f, 0.1 + 0.2 == 0.3);
    std::printf("%.17g %.20f\n", 0.1 + 0.2, 0.1f);
    float acc = 0.0f;
    for (int i = 0; i < 10; ++i) acc += 0.1f;
    std::printf("%.9g %d\n", acc, acc == 1.0f);
}
```

What is the type of `0.1`, `0.1f + 1` and `0.1f + 1.0`? What does `FLT_EVAL_METHOD` say on x86-64, and what was different on 32-bit x87 builds?

### 6.7 `long double`

Give `sizeof`, `alignof` and `std::numeric_limits<long double>::digits` on:

1. x86-64 Linux.
2. **[Windows x64 / MSVC]**.
3. AArch64 Linux.
4. AArch64 macOS.

For each, what hardware does the arithmetic, and what does that cost compared with `double`?

### 6.8 Integer to floating point

```cpp
#include <cstdint>
#include <cstdio>

int main() {
    std::int32_t big = 16'777'217;                         // 2^24 + 1
    float f = big;
    std::int64_t ts_ns = 1'733'659'200'123'456'789;        // 2024-12-08 12:00:00.123456789 UTC
    double d = static_cast<double>(ts_ns);
    std::printf("%.1f %lld %lld\n", f, static_cast<long long>(d), static_cast<long long>(d) - ts_ns);
    float count = 0.0f;
    for (int i = 0; i < 20'000'000; ++i) count += 1.0f;
    std::printf("%.1f\n", count);
}
```

1. Predict the output.
2. What is the spacing between adjacent `double` values near this timestamp, in ns? Is storing epoch-nanosecond timestamps in a `double` (as JSON numbers and some dataframe libraries do) acceptable for latency measurements?

### 6.9 Floating point to integer (code)

```cpp
double price_ticks = 3e9;   // at run time
int i = static_cast<int>(price_ticks);
std::int64_t j = static_cast<std::int64_t>(1e19);
std::int64_t k = static_cast<std::int64_t>(std::nan(""));
```

1. Which of these are UB ([conv.fpint])?
2. What values do you get at run time on x86-64, and why that particular value? What do you get if the compiler constant-folds `static_cast<int>(3e9)` instead?
3. Which sanitizer flag catches it with GCC, and with Clang? Is it part of `-fsanitize=undefined` in both?
4. **(code)** Write `f64_to_i64_sat`: truncate, NaN gives 0, out-of-range values saturate (the semantics of Rust's `as`).

### 6.10 Associativity and `-ffast-math`

```cpp
#include <cmath>
#include <cstdio>

__attribute__((noinline)) bool is_bad(double x) { return std::isnan(x); }

int main(int argc, char**) {
    float a = 1e8f * argc, b = -1e8f, c = 1.0f;
    std::printf("%g %g\n", (a + b) + c, a + (b + c));
    double nan = 0.0 * argc;
    nan = nan / nan;
    std::printf("%d\n", is_bad(nan));
}
```

1. Predict the output at `-O2`, and at `-O2 -ffast-math`.
2. Why can't GCC vectorize `float s = 0; for (...) s += a[i];` at `-O2` without `-ffast-math` (or `-fassociative-math`)? How do you get a vectorized, reproducible sum anyway?
3. Which flags inside `-ffast-math` change program meaning, not just precision?

## Part 7: Derived types, layout and aliasing

### 7.1 Arrays, decay and `std::span`

```cpp
#include <cstdio>
#include <iterator>
#include <span>

void by_pointer(int a[64]) { std::printf("%zu ", sizeof(a)); }
void by_span(std::span<int, 64> s) { std::printf("%zu %zu ", sizeof(s), s.size_bytes()); }
template <std::size_t N> void by_ref(int (&a)[N]) { std::printf("%zu\n", sizeof(a)); }

int main() {
    int buf[64] = {};
    std::printf("%zu %zu %zu %zu\n", sizeof buf, sizeof(&buf[0]), std::size(buf), sizeof(std::span<int>));
    std::printf("%td %td\n", reinterpret_cast<char*>(buf + 1) - reinterpret_cast<char*>(buf),
                reinterpret_cast<char*>(&buf + 1) - reinterpret_cast<char*>(&buf));
    by_pointer(buf);
    by_span(buf);
    by_ref(buf);
}
```

1. Predict the output.
2. List the contexts where an array does not decay to a pointer.
3. Why is `sizeof(std::span<int, 64>)` smaller than `sizeof(std::span<int>)`? When would you take `std::span<const T>` instead of `const std::vector<T>&`?

### 7.2 Struct layout (code)

```cpp
struct Order {            // as received from a feed handler
    char side;            // 'B' or 'S'
    std::uint64_t order_id;
    std::uint16_t qty_lots;
    std::uint32_t price_ticks;
    bool is_ioc;
    std::int64_t ts_ns;
};
```

1. Give `offsetof` of every member, `sizeof(Order)` and `alignof(Order)` on x86-64 Linux. Does **[Windows x64 / MSVC]** differ?
2. What rules produce that layout? Is the compiler allowed to reorder members to remove the padding?
3. **(code)** Reorder the members in `int_types.hpp` so that `sizeof(Order) == 24`. An order book holds 2 million resting orders: how much memory and how many 64-byte cache lines does that save?

### 7.3 Cache lines and false sharing

```cpp
struct Counters {
    std::atomic<std::uint64_t> produced;   // written by the producer thread
    std::atomic<std::uint64_t> consumed;   // written by the consumer thread
};
```

1. What is wrong with this for a producer and a consumer on different cores? How big is the slowdown, roughly, and why?
2. Fix it with `alignas`. What are the new `sizeof` and `offsetof(..., consumed)`?
3. What are `std::hardware_destructive_interference_size` and `std::hardware_constructive_interference_size` with GCC on x86-64? Why does GCC warn (`-Winterference-size`) when you use them in a header? Why do some libraries (Folly, crossbeam) use 128 on x86-64?

### 7.4 `#pragma pack`

```cpp
#pragma pack(push, 1)
struct WireHdr {
    std::uint8_t type;
    std::uint32_t seq;
    std::uint64_t ts_ns;
};
#pragma pack(pop)

std::uint32_t read_seq(const std::uint32_t* p) { return *p; }
// ... read_seq(&h.seq)
```

1. What are `sizeof(WireHdr)`, `alignof(WireHdr)` and `offsetof(WireHdr, seq)`?
2. `h.seq` works, but `read_seq(&h.seq)` is UB. Why the difference? Which sanitizer reports it?
3. What does a misaligned load cost on a modern x86-64 core, and when does it get expensive? What happens on a strict-alignment CPU? What about a `std::atomic` member of a packed struct?
4. What would you use instead of `#pragma pack` to parse a wire format?

### 7.5 Unions and type punning

```cpp
union U { float f; std::uint32_t u; };
U x;
x.f = 1.0f;
std::uint32_t bits = x.u;
```

1. Is this well-defined in C++? What would C do?
2. No sanitizer reports this. How can you get the compiler itself to prove that it is UB?
3. Write the two correct C++20 ways to get the bits of a `float`, and say which one is `constexpr`.

### 7.6 Strict aliasing (code)

```cpp
__attribute__((noinline)) int store_and_reload(int* i, float* f) {
    *i = 1;
    *f = 0.0f;
    return *i;
}

int main() {
    int x = 0;
    std::printf("%d\n", store_and_reload(&x, reinterpret_cast<float*>(&x)));
}
```

1. Predict the output at `-O2`, at `-O0` and at `-O2 -fno-strict-aliasing`. Why do they differ?
2. State the aliasing rule ([basic.lval]): through which glvalue types may an `int` object be accessed? Is `signed char` in the list? Is it in C's list?
3. Is `*(std::uint32_t*)&f` (with `float f`) ever OK? Which tool detects this class of bug at run time?
4. **(code)** Write `load_u32_unaligned(const void* p)`. What does it compile to at `-O2`?

### 7.7 Enumerations

```cpp
enum Color { Red, Green, Blue };
enum class Side : char { Buy = 'B', Sell = 'S' };
enum Big { Huge = 0x1'0000'0000 };
enum class Plain { A, B };
```

1. Give `sizeof` and `std::underlying_type_t` of each on x86-64 Linux. Which one differs on **[Windows x64 / MSVC]**?
2. Which of these are UB? `static_cast<Color>(3)`, `static_cast<Color>(7)`, `static_cast<Side>('X')`. Which compiler diagnoses the UB one in a `constexpr` context, and which run-time check catches it?
3. What do `Red + 1`, `Side::Buy + 1` and `std::to_underlying(Side::Sell)` (C++23) give?
4. What would C do? Compare C17 enums (type of the enumerators, `sizeof`, assigning 7) and C23's `enum Side : unsigned char`.

### 7.8 `volatile`

```cpp
volatile bool ready = false;
int payload = 0;

// thread 1                         // thread 2
payload = 42;                       while (!ready) {}
ready = true;                       use(payload);
```

1. Is this correct? Name every guarantee it is missing. Which tool shows the problem?
2. Fix it.
3. What does `volatile` guarantee, and what is it for (name three legitimate uses)?
4. What did C++20 deprecate about `volatile`, and what did C++23 un-deprecate?

### 7.9 `const` linkage and `restrict`

1. This header is included by two `.cpp` files that are linked together. Does it link in C++? What would C do?

   ```cpp
   // config.h
   const int kLineSize = 64;
   ```

   What does C++17 `inline constexpr int kLineSize = 64;` change?

2. `restrict` is C only. What does `__restrict` do in GCC and Clang C++ for this function, and what does the compiler emit without it at `-O3`?

   ```cpp
   void add(float* a, const float* b, int n) { for (int i = 0; i < n; ++i) a[i] += b[i]; }
   ```

## Part 8: C++-specific type features

### 8.1 References to integers

```cpp
std::uint8_t level = 1;
const int& r = level;
const std::uint8_t& same = level;
level = 2;
std::cout << r << ' ' << +same << ' ' << (static_cast<const void*>(&r) == static_cast<const void*>(&level)) << '\n';
```

Predict the output. Why does `int& r2 = level;` not compile while `const int& r = level;` does? Where does this bite in real code?

### 8.2 `auto` and `decltype` with integer expressions

Give the deduced type of each (on LP64):

```cpp
char c = 'a';
std::uint8_t a = 1, b = 2;
std::int16_t s = 0;
std::vector<int> v;

decltype(c + c)                // 1
auto x = 0u - 1;               // 2 (and its value)
auto y = 1 - 0u;               // 3
decltype((c))                  // 4
auto w{c};                     // 5
auto il = {c};                 // 6
auto m = std::max(a, b);       // 7
auto n = v.size() - 1;         // 8 (and its value for an empty v)
decltype(auto) e = (c);        // 9
auto t = true + 1;             // 10
decltype(s += 1)               // 11
decltype(c++), decltype(++c)   // 12
auto big = 3'000'000'000;      // 13
```

Why does `std::max(a, 3)` not compile, and what are two fixes?

### 8.3 Brace initialization and narrowing

Which lines compile with GCC and with Clang? For those that do not, quote the rule ([dcl.init.list]).

```cpp
int i{3.0};                              // 1
char ch{300};                            // 2
float big{1e40};                         // 3
double d{9'007'199'254'740'993LL};       // 4
float f{0.1};                            // 5
double k{9'007'199'254'740'992LL};       // 6
int j{'x'};                              // 7
int n = 100'000;
std::int16_t narrow{n};                  // 8
```

What is the difference between `std::vector<int> v{10, 20};` and `std::vector<int> v(10, 20);`?

### 8.4 `nullptr`, `NULL` and `0`

```cpp
#include <cstddef>
#include <cstdio>

void log(int) { std::puts("int"); }
void log(long) { std::puts("long"); }
void log(const char*) { std::puts("ptr"); }

template <class T> void forward_log(T arg) { log(arg); }

int main() {
    log(0);
    log(0L);
    log(nullptr);
    log(NULL);
    forward_log(nullptr);
    forward_log(0);
}
```

1. Predict the output with GCC and Clang on Linux. What changes with **[Windows x64 / MSVC]**?
2. Why does `forward_log(0)` not pick the pointer overload, while `log(0)` with only the pointer overload would compile?

### 8.5 `void*` and `malloc`

```cpp
int* p = std::malloc(64 * sizeof(int));
```

1. Why is this an error in C++? What would C do?
2. After the cast is fixed, is it OK to write `p[0] = 1;` without a placement `new`? What did C++20 (P0593, implicit object creation) change?

### 8.6 `<type_traits>` for integers (code)

Give the result of each:

1. `std::is_integral_v` of `bool`, `char8_t`, `wchar_t`, `std::byte`, `enum Color`.
2. `std::make_unsigned_t` of `char`, `std::int8_t`, `long`, `Color`, `const int`, and `bool`.
3. `std::make_signed_t<char>`.
4. `std::common_type_t` of `<int, unsigned>`, `<long, unsigned>`, `<std::uint8_t, std::uint8_t>`, `<std::uint8_t, std::int8_t>`, `<std::int64_t, std::uint64_t>`, `<float, std::int64_t>`. Why is `common_type_t<uint8_t, uint8_t>` not `int`, when `uint8_t + uint8_t` is?
5. **(code)** Write `magnitude<T>` in `int_types.hpp`: |x| in the unsigned type of the same width, for every integer type except `bool`. Watch the promotion trap for 8- and 16-bit `T`.

### 8.7 `<bit>`

1. Give the values: `std::popcount(0xF0F0u)`, `std::countl_zero(1u)`, `std::countl_zero(0u)`, `std::bit_width(4096u)`, `std::bit_width(0u)`, `std::bit_ceil(4097u)`, `std::bit_floor(4097u)`, `std::bit_ceil(0u)`, `std::rotl(0x8000'0001u, 1)`, `std::rotl(0x8000'0001u, -1)`, `std::byteswap(0x1234'5678u)` (C++23).
2. Why does `std::popcount(-1)` not compile?
3. `__builtin_clz(mask)` is used to find the highest ready entry in a scheduler. What happens when `mask == 0`, in C++ terms and on x86-64 with and without `-mlzcnt`? What does `std::countl_zero(0u)` do instead?
4. How do you write `to_big_endian(std::uint32_t)` portably with `std::endian` and `std::byteswap`, and what does it compile to on x86-64?

## Part 9: x86-64 assembly

You write the functions in `int_types_asm.S`, in GAS syntax with `.intel_syntax noprefix`. The prototypes are in `int_types_asm.h`. Everything is System V AMD64 except 9.10.

System V AMD64 reminders: integer arguments in `rdi`, `rsi`, `rdx`, `rcx`, `r8`, `r9`, floating-point arguments in `xmm0` to `xmm7`, return in `rax` (or `xmm0`). Caller-saved: `rax`, `rcx`, `rdx`, `rsi`, `rdi`, `r8` to `r11`, all `xmm`. Callee-saved: `rbx`, `rbp`, `r12` to `r15`. A `bool` is returned in `al`.

The tests also call some functions through thunks that put garbage in the upper bits of the argument registers (`test_dirty_args.S`), so do not assume an 8- or 32-bit argument arrives extended.

### 9.1 Partial register writes

Give `rax` after each sequence, in hex.

```asm
mov rax, -1
mov eax, 1                   # 1

mov rax, -1
mov ax, 1                    # 2

mov rax, -1
mov al, 0                    # 3

mov rax, -1
movzx eax, al                # 4

mov rax, 0x00000000FFFFFFFF
movsxd rax, eax              # 5
```

Why did AMD64 make 32-bit writes zero the upper half, but keep 8- and 16-bit writes as merges? What does the merge cost on a modern out-of-order core?

### 9.2 Sign and zero extension (code)

Write `asm_widen_i8` (int8 to int64), `asm_widen_u8` (uint8 to uint64) and `asm_widen_u32` (uint32 to uint64). What is the cheapest instruction for each? Does the System V ABI let you assume the caller already extended `dil` to 32 or 64 bits? (GCC and Clang disagree on this in practice.)

### 9.3 Signed and unsigned compare (code)

Write `asm_less_i32` and `asm_less_u32`, both returning `a < b`.

1. Which flags does `cmp` set, and which ones do `setl` and `setb` read?
2. Tie it to Part 4: for `bool lt_mixed(int a, unsigned b) { return a < b; }`, does the compiler emit `setl` or `setb`, and why? What does it emit for `std::cmp_less(a, b)`?

### 9.4 Overflow and carry (code)

Write `asm_checked_add_i32` (signed, report overflow) and `asm_checked_add_u64` (unsigned, report carry). Both store the wrapped sum to `*out`.

1. Give an `add` of two 64-bit values that sets OF but not CF, one that sets CF but not OF, and one that sets both.
2. What does `__builtin_add_overflow(a, b, &r)` compile to for `int` and for `uint64_t`?

### 9.5 Shifts and rotates (code)

Write `asm_sar_i64(x, n)` and `asm_rotl_u64(x, n)`.

1. Why must the count be in `cl`? What does the hardware do with a count of 64 or more for a 64-bit shift, and with a count of 8 or more for an 8-bit shift?
2. `sar` versus `shr`: which one does `x >> n` use for `int64_t`, and for `uint64_t`? Does `sar` round toward zero or toward negative infinity?
3. How does `std::rotl` compile, and why did C++ not need a rotate before `<bit>` for the compiler to emit `rol`?

### 9.6 Division (code)

Write `asm_divmod_i64` (returns the quotient, stores the remainder) and `asm_divmod_u64`.

1. What do `cqo` and `xor edx, edx` do, and what goes wrong if you forget them?
2. Explain the `INT64_MIN / -1` case: what does the CPU do, what does Linux turn it into, and how does that line up with [expr.mul]? (The test checks that your function dies.)
3. How many cycles is a 64-bit `idiv` on Intel Ice Lake or Golden Cove compared with Skylake, and on AMD Zen 4? Why do compilers avoid it for constant divisors (see 9.14)?

### 9.7 Widening multiply (code)

Write `asm_mulhi_u64`: the high 64 bits of the 128-bit product.

1. `mul` versus one-operand `imul` versus two- and three-operand `imul`: which ones produce the high half, and which ones are signed?
2. Write the same in C++ with `unsigned __int128`. Where does mulhi show up in performance code (name two)?

### 9.8 Branchless code (code)

Write `asm_sat_add_i32` (saturating add) and `asm_abs_u64` (|x| as `uint64_t`, correct for `INT64_MIN`), both without branches.

1. For the saturating add, why does the saturation bound depend only on the sign of `a`?
2. Give two different branchless `abs` sequences, one with `cmov` and one with `sar`, `xor` and `sub`. What do they return for `INT64_MIN`?
3. When is a branch faster than `cmov`?

### 9.9 Floating point (code)

Write `asm_f64_to_i64_trunc`, `asm_i64_to_f64`, `asm_f64_unordered` and `asm_f64_equal`.

1. What does `cvttsd2si` return for NaN, for 1e19 and for -1e19? How does that connect to the UB in 6.9?
2. Why do compilers emit `pxor xmm0, xmm0` before `cvtsi2sd xmm0, rdi`?
3. What flags does `ucomisd` set for less, equal, greater and unordered? Why does `==` on doubles need two flag checks? What is the difference between `ucomisd` and `comisd`?

### 9.10 Windows x64 calling convention (code) [Windows x64 / MSVC]

Write `asm_win_sum5(a, b, c, d, e)`, returning the sum of five `int64_t`, using the Microsoft x64 ABI. The test declares it `__attribute__((ms_abi))`, so GCC calls it with that convention on Linux.

1. Where are the five arguments at the first instruction?
2. What is the shadow space (home space), who allocates it, and what may the callee do with it?
3. Which registers are callee-saved on Windows x64 but caller-saved in System V? What does that mean for a function that uses `xmm6`?
4. What changes for a function that calls another function (stack alignment at the call, shadow space)?

### 9.11 Reading: `x + 1 < x`

GCC 15 and Clang 21, `-O2 -fcf-protection=none`, for the functions in 3.2:

```asm
will_wrap(int):
        xor     eax, eax
        ret
will_wrap_u(unsigned int):
        cmp     edi, -1
        sete    al
        ret
```

Explain each function. Why `cmp edi, -1` and not an `add` and a compare?

### 9.12 Reading: induction-variable widening

GCC 15 `-O2` for the functions in 3.3:

```asm
window_sum_i(int const*, int, int):
        test    edx, edx
        jle     .L7
        movsxd  rsi, esi
        movsxd  rdx, edx
        add     rdx, rsi
        lea     rax, [rdi+rsi*4]
        lea     rsi, [rdi+rdx*4]
        xor     edx, edx
.L6:
        movsxd  rcx, DWORD PTR [rax]
        add     rax, 4
        add     rdx, rcx
        cmp     rax, rsi
        jne     .L6
        mov     rax, rdx
        ret
.L7:
        xor     edx, edx
        mov     rax, rdx
        ret

window_sum_u(int const*, unsigned int, unsigned int):
        test    edx, edx
        je      .L12
        add     edx, esi
        xor     eax, eax
.L11:
        mov     ecx, esi
        add     esi, 1
        movsxd  rcx, DWORD PTR [rdi+rcx*4]
        add     rax, rcx
        cmp     edx, esi
        jne     .L11
        ret
.L12:
        xor     eax, eax
        ret
```

1. Map each register in each loop to a C++ variable.
2. Where in `window_sum_i` did the compiler use "signed overflow cannot happen"?
3. Why does `window_sum_u` recompute `mov ecx, esi` every iteration instead of keeping a pointer?
4. Clang 21 vectorizes both. For `window_sum_u` it first checks `off + n - 1` for 32-bit wraparound (`add edx, eax` then `setb`) and falls back to a scalar loop that does `lea r10d, [rsi + r8]` per element. Explain why that check is needed.

### 9.13 Reading: `uint16_t * uint16_t` into a `uint64_t`

```cpp
std::uint64_t mul16_64(std::uint16_t a, std::uint16_t b) { return a * b; }
```

```asm
; GCC 15 -O2                    # Clang 21 -O2
movzx   esi, si                 mov     ecx, edi
movzx   edi, di                 mov     eax, esi
imul    edi, esi                imul    rax, rcx
movsxd  rax, edi                ret
ret
```

1. Why does GCC sign-extend the product, when both inputs are unsigned?
2. What do the two compilers return for `mul16_64(65535, 65535)`? Which one is "right"?
3. Why may Clang use a 64-bit `imul` and skip the extension? Is Clang's `mov ecx, edi` (no `movzx`) a bug, given 9.2?

### 9.14 Reading: division by constants

```asm
div10(int):                     # GCC 15 -O2
        movsxd  rax, edi
        sar     edi, 31
        imul    rax, rax, 1717986919
        sar     rax, 34
        sub     eax, edi
        ret
div10u(unsigned int):
        mov     eax, edi
        mov     edx, 3435973837
        imul    rax, rdx
        shr     rax, 35
        ret
div4(int):
        test    edi, edi
        lea     eax, 3[rdi]
        cmovns  eax, edi
        sar     eax, 2
        ret
mod8(int):
        mov     edx, edi
        sar     edx, 31
        shr     edx, 29
        lea     eax, [rdi+rdx]
        and     eax, 7
        sub     eax, edx
        ret
```

1. Where do 1717986919 and 3435973837 come from, and why the shifts of 34 and 35?
2. What are the `sar edi, 31` / `sub` in `div10` and the `lea eax, 3[rdi]` / `cmovns` in `div4` for? Connect them to 3.6.
3. How many instructions would `unsigned` `x / 4` and `x % 8` take? What is the lesson for hash-table and ring-buffer index code?

### 9.15 Reading: conversions and aliasing

```asm
to_u64(double):                 # GCC 15 -O2, std::uint64_t to_u64(double d) { return d; }
        movsd   xmm1, QWORD PTR .LC0[rip]    # .LC0 = 0x43E0000000000000
        comisd  xmm0, xmm1
        jnb     .L20
        cvttsd2si rax, xmm0
        ret
.L20:
        subsd   xmm0, xmm1
        cvttsd2si rax, xmm0
        btc     rax, 63
        ret

from_i64(long):                 # GCC 15 -O2. Clang 21 emits only the cvtsi2sd.
        pxor    xmm0, xmm0
        cvtsi2sd xmm0, rdi
        ret

store_and_reload(int*, float*): # GCC 15 -O2, the function from 7.6
        mov     DWORD PTR [rdi], 1
        mov     eax, 1
        mov     DWORD PTR [rsi], 0x00000000
        ret
```

1. What double is `0x43E0000000000000`, and how does `to_u64` handle inputs at or above it? Why is there no single instruction for this before AVX-512 (`vcvttsd2usi`)?
2. Why does `store_and_reload` return the constant 1, and what would have to change in the source for the compiler to reload `[rdi]`?

## What the tests check

- `test_int_types.cpp`: every **(code)** task, with edge cases (`INT_MIN`, `INT64_MIN / -1` excluded where it is a precondition, `UINT64_MAX`, `-0.0`, NaN, odd checksum lengths, misaligned pointers) and randomized comparisons against `__builtin_*_overflow` and `std::cmp_less`.
- `test_int_types_asm.cpp`: every Part 9 function, including garbage in the upper bits of narrow arguments, a death test for `INT64_MIN / -1`, NaN and signed-zero compares, and the Microsoft x64 fifth argument on the stack.

## Constraints

- No `__builtin_*`, `<bit>`, `<utility>` comparison helpers or `__int128` in the **(code)** tasks unless the question allows it. The tests use them as references.
- No UB for any input the precondition allows. The `asan` preset runs UBSan too.
- Assembly: no calls, no stack frame needed except where the question asks, and no branches in 9.8.

## Follow-ups

1. Compile your `checked_mul_i64` at `-O2` and compare it with `__builtin_mul_overflow`. How many instructions does each take on the no-overflow path?
2. Build the C++ part with `-fsanitize=undefined,address -fsanitize=float-cast-overflow` and with Clang's `-fsanitize=implicit-conversion,integer`. Which of the snippets on this page would each one flag?
3. Rewrite 9.8's saturating add for four `int32` lanes with SSE4.1. SSE has saturating adds only for 8- and 16-bit lanes (`paddsb`, `paddsw`), so how do you detect and fix overflow per lane without branches?

## Run

```
ctest --preset debug -L 00_int_types
ctest --preset asan -L 00_int_types
```
