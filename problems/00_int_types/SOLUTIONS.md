# 00 Solutions

Worked answers for [README.md](README.md). Code answers are in `int_types.cpp`, `int_types.hpp` (`Order`, `magnitude`) and `int_types_asm.S` on this branch.

How the answers were checked: every snippet was compiled with GCC 15.2 and Clang 21.1 (`-std=c++20 -O2 -Wall -Wextra`) on x86-64 Linux (Ubuntu 26.04, glibc, libstdc++) and run, and the outputs below are the real outputs. Programs called well-defined were also run clean under `-fsanitize=undefined,address`. Every "UB" answer names the sanitizer report that fired. Sizes, alignments and types were checked with `static_assert`. AArch64 behavior of plain `char` was checked with `-funsigned-char`. Answers marked **(documented)** are about MSVC, AArch64 or other targets that were not compiled here, and rely on the vendor's documentation.

Standard references use the stable section names of C++20 (for example [conv.prom]).

## Part 1: Integer types and their guarantees

### 1.1 Minimum widths and real widths

1. [basic.fundamental] gives minimum widths directly since C++20 (before, through C's `<limits.h>` ranges): `signed char` 8, `short` 16, `int` 16, `long` 32, `long long` 64. `char` has the same width as `signed char` and `unsigned char`, which is `CHAR_BIT`, at least 8.
2. | Type | LP64 (x86-64 Linux) | LLP64 (Windows x64) **(documented)** |
   |---|---|---|
   | `char` | 8 | 8 |
   | `short` | 16 | 16 |
   | `int` | 32 | 32 |
   | `long` | 64 | 32 |
   | `long long` | 64 | 64 |
3. Each type in the list `signed char`, `short`, `int`, `long`, `long long` provides at least as much storage as the one before it, and the range of each is a superset of the previous one's ([basic.fundamental]). Nothing more: `int` may equal `long`, and all of them may be 64 bits. A platform with `sizeof(int) == sizeof(long long) == 8` is conforming (Cray's ILP64 C compilers did this). What is not guaranteed: that `int` is 32 bits, that `long` can hold a pointer, or that any exact-width type exists.

### 1.2 What `sizeof` counts

1. `sizeof(char) == 1` by definition ([expr.sizeof]/1), on every target. It is a fact about the language.
2. `sizeof` counts bytes, where a byte is the size of `char`, which is `CHAR_BIT` bits (not necessarily 8). Width in bits: `sizeof(T) * CHAR_BIT` for the storage, or `std::numeric_limits<T>::digits` (plus 1 for the sign bit of signed types) for the value bits, which excludes padding bits.
3. Yes, it is conforming: a byte may be 16 bits, and `sizeof(int) == 1` with a 16-bit `int` meets every minimum. `std::uint8_t` does not exist there, because no type has exactly 8 bits with no padding, and [cstdint.syn] makes the exact-width types optional. `sizeof(std::uint16_t)` is 1. **(documented: TI C28x compiler guide, SPRU514, data types table.)**

### 1.3 Data models and porting bugs

1. | Type | ILP32 | LP64 | LLP64 |
   |---|---|---|---|
   | `int` | 4 | 4 | 4 |
   | `long` | 4 | 8 | 4 |
   | `long long` | 8 | 8 | 8 |
   | pointer | 4 | 8 | 8 |
   | `size_t` | 4 | 8 | 8 |

   The LP64 column was checked with `static_assert`. ILP32 and LLP64 are **(documented)**.
2. Three bugs:
   - `tag_ptr`: `long` is 32 bits on Windows x64, too small for a pointer. A `reinterpret_cast` from a pointer to an integer type that cannot hold it is ill-formed ([expr.reinterpret.cast]/4), but not every compiler enforces that:
     - MSVC accepts the line with level-1 warning C4311 ("'reinterpret_cast': pointer truncation from 'void \*' to 'long'") and keeps the low 32 bits. With `p == 0x000001A34F200040` it returns `0x4F200041`, and the `0x1A3` above bit 31 is gone. The build succeeds, so the bug ships unless warnings are errors (`/WX`).
     - Clang targeting MSVC (`x86_64-pc-windows-msvc`) also accepts it, with a `-Wvoid-pointer-to-int-cast` warning.
     - GCC and Clang targeting MinGW-w64 reject it: "cast from 'void\*' to 'long int' loses precision" and "cast from pointer to smaller type 'long' loses information".
     - Converting the `long` back to a pointer, MSVC sign-extends (`movsxd rax, ecx`), so a truncated value with bit 31 set comes back as a `0xFFFFFFFF'xxxxxxxx` kernel-range address.

     (MSVC 19 latest x64, Clang 21.1 and MinGW-w64 GCC 14.3 checked on Compiler Explorer.) The usual "fix" of casting through `long long` first silently drops the upper 32 bits of a pointer above 4 GiB. (The same rule checked on LP64: `reinterpret_cast<int>(p)` is an error in GCC, "cast from 'void*' to 'int' loses precision", and in Clang.) On LP64 the round trip through `long` works (checked: a pointer `0x7f3a1c200040` survives, while its low 32 bits alone are `0x1c200040`). Fix: `std::uintptr_t tag_ptr(void* p) { return reinterpret_cast<std::uintptr_t>(p) | 1; }`.

     To untag, mask with `~std::uintptr_t{1}`: `reinterpret_cast<void*>(t & ~std::uintptr_t{1})`. Not `~1u`: `1u` is a 32-bit `unsigned int`, so `~1u` is `0xFFFFFFFE`, and the usual arithmetic conversions zero-extend it to `0x00000000FFFFFFFE`. With `t == 0x00007F3A1C200041` that gives `0x1C200040`, bits 32 to 47 wiped (checked: GCC compiles `t & ~1u` to `and eax, 4294967294`). `~1` happens to work, because the `int` -2 converts to `0xFFFFFFFFFFFFFFFE`, the same bits a sign extension gives.
   - `report`: `%ld` for a `size_t`. On LP64 `size_t` is `unsigned long`, so this prints the right digits by luck (GCC still warns under `-Wformat`). On LLP64 `size_t` is `unsigned long long` and `%ld` reads a 32-bit `long`: 6 GiB is `0x180000000`, and `%ld` takes its low 32 bits, `0x80000000`, as a signed `long`, so a size of 6 GiB prints as `-2147483648`. It is UB by [cstdio.syn] / C 7.21.6.1. Fix: `%zu`.
   - `trace_end`: `ftell` returns `long`. On LLP64 a 6 GiB offset does not fit in 32 bits, and MSVC's `ftell` fails (returns -1). Fix: `_ftelli64` / `_fseeki64` on Windows, `ftello` / `fseeko` with `off_t` on POSIX (with `_FILE_OFFSET_BITS=64` on 32-bit Linux), or `std::filesystem::file_size`.
3. `long` is 32 bits on Windows x64 (and on every 32-bit target), and a TSC at 3 GHz overflows 32 bits in under 1.5 seconds. Use `std::uint64_t` (what `__rdtsc()` returns).

### 1.4 `numeric_limits`

Output (both compilers):

```
-2147483648 2147483647 31 1
18446744073709551615 64 1
53 15 17
2.22507e-308 -1.79769e+308 4.94066e-324
```

- `digits` counts value bits without the sign bit ([numeric.limits.members]), so it is 31 for a 32-bit `int` and 64 for `unsigned long`.
- `char` is signed on x86-64 (the psABI says so), so `is_signed` is 1.
- `double` has 53 significand bits (52 stored plus the implicit 1). `digits10 == 15` is the number of decimal digits that survive a decimal-to-double-to-decimal round trip, and `max_digits10 == 17` is the number needed to round-trip a double through text.
- `D::min()` is the smallest positive normal double (2^-1022), not the most negative one. The most negative is `D::lowest() == -D::max()`. `denorm_min()` is 2^-1074. For integers `min() == lowest()`.

### 1.5 Why `-2147483648` is not an `int` literal

1. There are no negative literals. `-2147483648` is unary minus applied to the literal `2147483648`. That decimal literal does not fit in `int`, so [lex.icon] picks the next type in the list `int`, `long`, `long long` that can hold it.
   - LP64: `a` is `long` with value -2147483648. `b` is `int` with value -2147483648: `2147483647` fits in `int`, its negation -2147483647 does too, and subtracting 1 gives `INT_MIN` without leaving the range. `c`: the hex literal `0x80000000` does not fit in `int` but does fit in `unsigned int`, and hex literals may take unsigned types, so it is `unsigned int`. Negating an `unsigned` is well-defined modulo 2^32, so `c` is `unsigned int` 2147483648. All checked with `static_assert`.
   - LLP64: `a` is `long long` (32-bit `long` cannot hold 2147483648). `b` and `c` are the same as on LP64. **(documented)**
2. Because `-2147483648` would have type `long` (or `long long`) on common targets, and `INT_MIN` must have type `int`. `(-INT_MAX - 1)` computes the value entirely in `int`.

### 1.6 Integer literal types

1. | Literal | LP64 | LLP64 |
   |---|---|---|
   | `2147483648` | `long` | `long long` |
   | `0x80000000` | `unsigned int` | `unsigned int` |
   | `4294967295` | `long` | `long long` |
   | `0xFFFFFFFF` | `unsigned int` | `unsigned int` |
   | `037777777777` | `unsigned int` | `unsigned int` |
   | `0x7FFFFFFFFFFFFFFF` | `long` | `long long` |
   | `0x8000000000000000` | `unsigned long` | `unsigned long long` |
   | `18446744073709551615u` | `unsigned long` | `unsigned long long` |
   | `0100` | `int` (value 64, octal) | `int` |
   | `0b1010'0000u` | `unsigned int` (160) | `unsigned int` |
   | `4096ul` | `unsigned long` | `unsigned long` |
   | `1'000'000'000ull` | `unsigned long long` | `unsigned long long` |

   LP64 column checked with `static_assert`. LLP64 column follows from the same table with a 32-bit `long`.
2. [lex.icon] table: a decimal literal without a suffix tries `int`, `long`, `long long` only, never an unsigned type. Hex, octal and binary literals try `int`, `unsigned int`, `long`, `unsigned long`, `long long`, `unsigned long long`. The reason: a hex or octal constant is usually a bit pattern (`0xFFFFFFFF` is a mask), where unsigned is what you want, while a decimal number is usually a quantity, where silently becoming unsigned would change comparisons.
3. `64z` is `std::make_signed_t<std::size_t>` (`long` on LP64) and `64uz` is `std::size_t` (both checked with `-std=c++23`). They let you write a `size_t` constant without a cast: `std::max(v.size(), 64)` fails to deduce (`unsigned long` against `int`), `std::max(v.size(), 64uz)` works on every data model, where `64ul` would be wrong on LLP64.
4. `9223372036854775808` (2^63) fits in no type of the decimal list, so the program is ill-formed unless an extended integer type can hold it ([lex.icon]/4). The compilers differ:
   - GCC gives it type `__int128` (an extended integer type) with the warning "integer constant is so large that it is unsigned". Output: `1 16`.
   - Clang gives it type `unsigned long long` (a non-conforming extension) with `-Wimplicitly-unsigned-literal`. Output: `0 8`, because `-x` of an unsigned value is positive.
   - Both reject it with `-pedantic-errors`. Write `INT64_MIN` or `-9223372036854775807 - 1`.

### 1.7 Overflow inside constant expressions

1. - Line A: compile error. GCC: "overflow in constant expression". Clang: "constexpr variable 'kDayNs' must be initialized by a constant expression". `24 * 60 * 60 * 1000 * 1000 * 1000` is computed in `int` and 86 400 000 000 000 does not fit.
   - Line B: compiles with a warning (`-Woverflow` in GCC, `-Winteger-overflow` in Clang). The initializer is not a constant expression (it overflows), so the variable is dynamically initialized with an overflowing `int` multiplication, which is UB. Both compilers fold it to the wrapped value: `kTimeoutNs == 705032704` (checked). 5 000 000 000 mod 2^32 = 705 032 704.
   - Line C: compiles silently and is UB at run time for `seconds >= 3`. UBSan reports "signed integer overflow: 5 * 1000000000 cannot be represented in type 'int'" (GCC) or "5000000 * 1000" (Clang, which associated differently).
2. Undefined behavior is not allowed inside a constant expression ([expr.const]/5), so a `constexpr` variable whose initializer overflows is ill-formed and needs a diagnostic. At run time the standard requires nothing ([expr.pre]/4).
3. Make the first operand 64-bit so the whole chain is evaluated in `int64_t`: `constexpr std::int64_t kDayNs = std::int64_t{24} * 60 * 60 * 1000 * 1000 * 1000;` (checked: 86 400 000 000 000), `const std::int64_t kTimeoutNs = 5'000'000'000;` and `return std::int64_t{seconds} * 1'000'000'000;`. Better still, use `std::chrono::nanoseconds` and let the library do the arithmetic in `int64_t`.

## Part 2: `char` is three types

### 2.1 Overloads and specializations

x86-64 (both compilers):

```
001
char
signed char
unsigned char
signed
primary signed char
```

With `-funsigned-char` (AArch64 Linux behavior):

```
000
char
signed char
unsigned char
unsigned
primary signed char
```

`char`, `signed char` and `unsigned char` are three distinct types ([basic.fundamental]/1), so `char` is never the same type as either of the others, on any target. Only the signedness of `char` changes (implementation-defined, signed in the x86-64 psABI, unsigned in the AArch64 psABI). `std::int8_t` is a typedef for `signed char` in glibc, so `f(std::int8_t{65})` picks the `signed char` overload, and `Name<char>` does not match the `signed char` specialization.

### 2.2 `int8_t` and `uint8_t` through iostream and `std::format`

Output (byte 0x11 is the DC1 control character, invisible in a terminal):

```
ttl=@ proto=<0x11> rssi=-67
ttl=64 proto=17
ttl=64 proto=17 rssi=-67
```

iostream has `operator<<(ostream&, unsigned char)` and `(ostream&, signed char)` overloads that insert a character ([ostream.inserters.character]), and `uint8_t` / `int8_t` are those types, so 64 prints as `@`. Unary `+` promotes to `int` ([conv.prom]). `std::format` only treats the stream's own character type (`char`) as a character. `signed char` and `unsigned char` are formatted as integers ([format.formatter.spec]).

### 2.3 Signedness of plain `char` (code)

1. On x86-64 `char` is signed, so the bytes `C3` and `E6` are -61 and -26, and `s[i] >= 0xC2` (an `int` comparison against 194) is never true. It returns 0. On AArch64 Linux (`char` unsigned) it returns 3. Checked with and without `-funsigned-char`: `0 3` and `3 3` for the broken and fixed versions. Clang's `-Wtautological-constant-out-of-range-compare` (on by default) flags the comparison as always false. GCC flags it with `-Wtype-limits` (in `-Wextra`) when it can prove it.
2. Convert to `unsigned char` first:

   ```cpp
   const unsigned char b = static_cast<unsigned char>(s[i]);
   if (b >= 0xC2 && b <= 0xF4) ++count;
   ```

### 2.4 Negative indices and `<cctype>`

1. `"café"` ends in `C3 A9`, which are -61 and -87 as `char` on x86-64, so `++histogram[c]` writes 61 and 87 `int`s before the start of the array. That is UB (out-of-bounds access, [expr.add]/4). UBSan reports "index -61 out of bounds for type 'int [256]'" with both compilers (checked). ASan may or may not land in a redzone, depending on what is placed before the array.
2. `isalpha` requires a value representable as `unsigned char` or equal to `EOF` (C 7.4/1, incorporated by [cctype.syn]), otherwise the behavior is undefined. A negative `char` other than -1 violates that. And `(char)0xFF` (`ÿ` in Latin-1) is -1, which equals `EOF`, so it is classified as not a letter. glibc's table happens to accept -128 to -1 (it indexes a table that extends below 0), so the UB is silent there. The MSVC debug CRT asserts on values outside -1..255 **(documented)**. No sanitizer reports this one because it is UB in the library contract, not in the language.
3. Convert every `char` to `unsigned char` before using it as an index or passing it to `<cctype>`:

   ```cpp
   for (char c : s) ++histogram[static_cast<unsigned char>(c)];
   for (char c : s) if (!std::isalpha(static_cast<unsigned char>(c))) return false;
   ```

### 2.5 `EOF`

`getchar` returns an `int`: a byte value 0..255 or `EOF` (-1). Storing it in `char` loses that distinction.

- x86-64 (signed `char`): the byte `FF` becomes -1, which equals `EOF`, so the loop stops early and prints `AB` (checked).
- AArch64 Linux (unsigned `char`): `EOF` becomes 255, and 255 never equals -1 (both sides are promoted to `int`), so the loop never ends. Checked with `-funsigned-char`: still looping after 1 000 000 reads.

Fix: `int c;`.

### 2.6 `char8_t` and `u8` literals

1. C++20 (P0482) made `u8"..."` an array of `const char8_t`, a new distinct type, and there is no implicit conversion from `const char8_t*` to `const char*`. Both compilers reject it in C++20 and accept it with `-std=c++17` (checked). Fixes:
   - `const char8_t* unit = u8"µs";` or `std::u8string`. Correct, but most APIs (`printf`, `std::string`, POSIX) take `char`, so the conversion moves elsewhere.
   - `reinterpret_cast<const char*>(u8"µs")`. Well-defined to read through (`char` may alias anything), but noisy.
   - Drop the `u8` prefix and compile with UTF-8 as the execution character set (the default with GCC and Clang, `/utf-8` with MSVC). Simplest for code that treats strings as UTF-8 bytes anyway.
   - `-fno-char8_t` restores the C++17 meaning for a whole build, as a migration aid.
2. 4: `µ` is `C2 B5`, then `s`, then the terminating NUL (checked).
3. No. [basic.lval]/11 lets `char`, `unsigned char` and `std::byte` glvalues access any object. `char8_t` has `unsigned char` as its underlying type but is not in that list, so reading an `int` through a `char8_t*` violates strict aliasing.

### 2.7 `wchar_t`, `char16_t`, `char32_t`

1. Linux: `sizeof(wchar_t) == 4`, signed (`WCHAR_MAX == 2147483647`), UTF-32 (checked). Windows: 2 bytes, unsigned, UTF-16 **(documented)**.
2. Linux (checked): `sizeof(L"日本") == 12` (3 × 4), `sizeof(u"😀") == 6` (a surrogate pair plus NUL, 3 × 2), `sizeof(U"😀") == 8`, `sizeof(u8"😀") == 5`. On Windows only the `L` literal changes: `L"日本"` is 6 bytes, and `L"😀"` would also be a surrogate pair. `char16_t` and `char32_t` are the same on every platform, which is why they exist.
3. No. U+1F600 needs two UTF-16 code units, so it is not representable in a single `char16_t`, and C++23 (P1854) makes that ill-formed (before, it was conditionally supported). Both compilers reject it (checked). `U'😀'` (`char32_t`) is fine.
4. `path::value_type` is `char` on POSIX and `wchar_t` on Windows, because each matches the OS's native path API (byte strings on Linux, UTF-16 `wchar_t` strings in Win32). Conversion happens at the API boundary.

### 2.8 Character literal type, and C

1. C++: `1 2 0 1380533830`. `'a'` has type `char` ([lex.ccon]), so `sizeof('a') == 1`. `"a"` is `const char[2]`. `'\xFF'` is the `char` value -1 on x86-64, and `-1 == 255` is false. `'RIFF'` is `0x52494646 == 1380533830`.
2. C: `4 2 0 1380533830` (checked with `gcc -std=c17` and `clang -std=c17`). In C a character constant has type `int` (C17 6.4.4.4/10), so `sizeof('a') == sizeof(int) == 4`. `'\xFF'` is still -1 in C on this target (the value of a single-char constant is that of a `char` converted to `int`).
3. A multicharacter literal has type `int` and an implementation-defined value ([lex.ccon]/2). GCC, Clang and MSVC all pack the characters big-endian (first character in the high byte), so `'RIFF' == 0x52494646` in practice, but nothing guarantees it, and `-Wmultichar` warns. They appear as FourCC codes: RIFF/WAV chunk IDs, `'mp4a'` and `'avc1'` in MP4 boxes, Apple's `OSType`. Since the file stores `R I F F` in that byte order, comparing a little-endian `uint32_t` load against `'RIFF'` is wrong anyway. Compare 4 bytes with `memcmp`.

### 2.9 Choosing a byte type

1. `char`, `unsigned char` and `std::byte` may alias anything ([basic.lval]/11). `signed char` may not in C++ (it may in C). `std::uint8_t` is `unsigned char` on every mainstream implementation, so it works, but the standard does not promise that it is a character type.
2. `char`'s signedness varies by target (2.3). `signed char` makes bytes above 0x7F negative. `unsigned char` and `uint8_t` promote to `int` in arithmetic (4.2), so `~b` is negative. `std::byte` has only bitwise operators, which prevents accidental arithmetic.
3. `char`, `signed char`, `unsigned char` and `uint8_t` all print as characters through iostream. `std::byte` has no `operator<<`, so you must write `std::to_integer<int>(b)`.
4. For a parser: `const unsigned char*` or `std::span<const std::byte>`. `unsigned char` when you compare against byte values (`b >= 0xC2`), since it compares correctly and still aliases. `std::byte` when the buffer is opaque storage. Avoid plain `char` for anything that compares byte values.

## Part 3: Signed versus unsigned behavior

### 3.1 Unsigned arithmetic wraps

Output (both compilers, clean under UBSan):

```
4294967295 0 705032704 18446744073709551615
1 0
```

1. `--a`, `c` and `d` are unsigned arithmetic, which is defined modulo 2^N ([basic.fundamental]/2, [expr.pre]/4 exempts it). `++b` and `seq_before` involve conversions. `seq_before(0xFFFFFF00, 0x100)`: `a - b` is `0xFFFFFE00` (modulo 2^32), converted to `int32_t` gives -512, so it is "before", which is right for TCP sequence numbers that wrapped. Before C++20 that conversion of an out-of-range value to a signed type was implementation-defined ([conv.integral]/3 in C++17), and every mainstream compiler documented it as modulo 2^N. C++20 (P1236) made it well-defined modulo 2^N.
2. `b` promotes to `int` ([conv.prom]), `65535 + 1 == 65536` is computed in `int` without overflow, and the result is converted back to `uint16_t` modulo 2^16, giving 0. There is no 16-bit arithmetic in C++.

### 3.2 Signed overflow is UB, two's complement or not

1. Checked:

   | Build | GCC 15 | Clang 21 |
   |---|---|---|
   | `-O2` | `0 1` | `0 1` |
   | `-O0` | `0 1` | `1 1` |
   | `-O2 -fwrapv` | `1 1` | `1 1` |

   GCC folds `x + 1 < x` to `false` even at `-O0` (in its front-end folder). Clang at `-O0` computes the wrapped `INT_MIN < INT_MAX` and returns 1. With `-fwrapv`, signed arithmetic is defined to wrap, so the fold is no longer allowed. `will_wrap_u` is always 1 for `UINT_MAX`.
2. P1236 (C++20) fixed the representation of signed integers (two's complement) and made out-of-range conversions modular, but deliberately left arithmetic overflow undefined ([expr.pre]/4): "If during the evaluation of an expression, the result is not mathematically defined or not in the range of representable values for its type, the behavior is undefined". The committee kept it UB because optimizers depend on it (3.3) and because a defined wrap would hide bugs that `-ftrapv` and sanitizers can catch today.
3. `-fsanitize=signed-integer-overflow` (part of `undefined`): "signed integer overflow: 2147483647 + 1 cannot be represented in type 'int'" (both compilers, checked).

### 3.3 Why compilers want signed overflow to be UB

1. `off + i` in the `unsigned` version can wrap from 4294967295 to 0. The compiler must preserve that: element `x[0]` follows `x[4294967295]`, so the addresses are not contiguous across the wrap. In the `int` version, `off + i` overflowing is UB, so the compiler may assume it never happens.
2. With no wrap, `x + (long)(off + i)` equals `x + (long)off + i`, so the compiler can sign-extend `off` once, compute a 64-bit pointer `p = x + off` before the loop, and increment it by 4 each iteration. This is induction-variable widening (promoting the 32-bit `i` to a 64-bit induction variable). The `unsigned` loop must recompute the 32-bit sum and zero-extend it every iteration. In 9.12, GCC's `int` loop is pointer-increment only, its `unsigned` loop does `mov ecx, esi` (zero-extend) per element, and Clang adds a run-time wraparound check before its vector loop.
3. Trip-count computation: `for (int i = 0; i <= n; ++i)` is known to run exactly `n + 1` times (for `n >= 0`), because the alternative (`n == INT_MAX`, an infinite loop) requires overflow. With `unsigned i` and `n == UINT_MAX` the loop is infinite, so the compiler cannot compute a trip count, which blocks vectorization and unrolling. Also: `(x * 2) / 2 == x`, `x + 1 > x`, and `i * 4 < n * 4` becoming `i < n`.

### 3.4 Shifts

| Expression | C++17 | C++20 | C17 |
|---|---|---|---|
| `1 << 31` | Implementation-defined result: 2^31 fits in `unsigned int`, so it is that value converted to `int` (CWG 1457). GCC: `INT_MIN` | Well-defined: `INT_MIN` | UB: 2^31 is not representable in `int` |
| `-1 << 3` | UB (negative left operand) | Well-defined: -8 | UB |
| `-16 >> 2` | Implementation-defined (GCC and Clang: arithmetic, -4) | Well-defined: -4 (floor of -16 / 4) | Implementation-defined |
| `0xDEADBEEFu << n` (n = 32) | UB | UB | UB |
| `b << 24` (b = 0x80) | `b` promotes to `int`, same as `0x80 << 24`: implementation-defined, `INT_MIN` | Well-defined: `INT_MIN` | UB |

C++20 [expr.shift]/2: `E1 << E2` is the unique value congruent to E1 × 2^E2 modulo 2^N, and /3: `E1 >> E2` is E1 / 2^E2 rounded down. The right operand must still be less than the width of the promoted left operand, for every standard. Checked:

- C++20, run-time values: `-2147483648 -8 -4 -1` and `0x80000000`, clean under UBSan.
- C++17: `-1 << 3` gives UBSan "left shift of negative value -1", and `1 << 31` runs clean.
- C: `1 << 31` gives "left shift of 1 by 31 places cannot be represented in type 'int'", and `-1 << 3` gives "left shift of negative value -1".
- All: `x << 32` gives "shift exponent 32 is too large for 32-bit type".

Hardware: x86 `shl r32, cl` masks the count to 5 bits, so a count of 32 is a shift by 0 and `0xDEADBEEF << 32` gives `0xDEADBEEF` (checked in assembly). 8- and 16-bit shifts are also masked to 5 bits (an 8-bit `shl` by 9 gives 0, checked), and 64-bit shifts to 6 bits. AArch64 `lsl w0, w1, w2` uses the count modulo 32, so it also gives `x`. 32-bit Arm (A32) `LSL` by register uses the bottom 8 bits of the count, so a count of 32 gives 0. A shift by the width has three different answers on three popular targets, and on top of that the compiler may assume it never happens. That is why it is UB and not merely implementation-defined.

### 3.5 Big-endian load (code)

1. Each `p[k]` is an `unsigned char` that promotes to `int`. So `p[0] << 56`, `p[1] << 48`, `p[2] << 40` and `p[3] << 32` shift a 32-bit `int` by 32 or more: UB. UBSan: "shift exponent 56 is too large for 32-bit type 'int'" (both compilers). `p[4] << 24` with `p[4] >= 0x80` produces a negative `int` (well-defined in C++20), and OR-ing that negative `int` into a `uint64_t` result sign-extends it, which sets bits 32 to 63: a wrong value without UB. Here `p[4] == 0x69`, but a timestamp whose byte 4 is `0x80` or more would be corrupted even after fixing the first four shifts.
2. In C++20 the 32-bit version is correct: `p[0] << 24` with `p[0] >= 0x80` gives a negative `int` (defined), the ORs give the right bit pattern as an `int`, and converting it to `uint32_t` is modular. In C++17 `p[0] << 24` is implementation-defined (CWG 1457, the value fits in `unsigned int`), correct on every real compiler. In C it is UB whenever `p[0] >= 0x80`, because 0x80 × 2^24 is not representable in `int`.
3. Widen first: see `load_be64` / `store_be64` in `int_types.cpp`. The test input decodes to 1 733 659 200 000 000 000 (2024-12-08 12:00:00 UTC in ns). Written out as eight `std::uint64_t{p[k]} << s` terms, both compilers recognize the pattern and emit `mov rax, QWORD PTR [rdi]` and `bswap rax` (the store becomes `bswap` and one `mov`), checked at `-O2`. Written as a loop over the bytes, GCC keeps a byte-at-a-time loop and Clang unrolls it into 8 loads with shifts, neither finds the `bswap` (checked). `std::byteswap` on a `memcpy`'d value (C++23) states the intent directly.

### 3.6 Division and modulo of negative numbers (code)

1. Output: `-3 -1 1 3 -7` and `-583 441`. Since C++11 ([expr.mul]/4) integer division truncates toward zero, and `(a / b) * b + a % b == a`, so `a % b` has the sign of `a` (C++03 left the sign implementation-defined, and so did C89).
2. `hash % 1024` is -583 for this negative hash, so `buckets[-583]` is out of bounds (UB). `hash & 1023` keeps the low 10 bits of the two's complement pattern, which is the mathematical (floor) modulo 1024 for a power-of-two divisor: 441 = -1640531527 mod 1024. Use `uint32_t` for hashes, and then `% 1024` and `& 1023` agree and both compile to `and`.
3. Both are UB ([expr.mul]/4: "if the quotient a/b is representable in the type of the result, (a/b)*b + a%b is equal to a, otherwise the behavior of both a/b and a%b is undefined"). `INT_MIN / -1` is 2^31, not representable, and `%` is tied to `/` by that sentence even though its mathematical value is 0. On x86-64, `idiv` raises #DE when the quotient does not fit, and Linux delivers SIGFPE: the program dies with "Floating point exception" (exit status 136 from the shell, checked with `INT_MIN % -1` at run time). UBSan reports "division of -2147483648 by -1 cannot be represented in type 'int'" for both `/` and `%`. On AArch64, `sdiv` never traps: it returns `INT_MIN` for `INT_MIN / -1` and 0 for division by zero, and `msub` then gives 0 for `%` **(documented, Arm ARM)**. It is still UB in C++.
4. See `floor_div` / `floor_mod` in `int_types.cpp`: start from the truncated result and correct by one when the remainder is nonzero and its sign differs from the divisor's. -1 500 000 ns floor-divided by 1 000 000 is -2, remainder 500 000.

### 3.7 Negation and `abs` (code)

1. - `-m`: UB, 2^31 does not fit in `int`. UBSan: "negation of -2147483648 cannot be represented in type 'int'".
   - `std::abs(m)`: UB, [c.math.abs] says the behavior is undefined if the result cannot be represented. UBSan reports the same negation message for both compilers (checked). In practice it returns `INT_MIN`, a negative "absolute value".
   - `-u` with `u == 5`: well-defined, 2^32 - 5 = 4294967291.
   - `0u - static_cast<unsigned>(m)`: 2147483648, well-defined (the conversion is modular, the subtraction is modular).

   Output of the checked program: `4294967291 2147483648 2147483648`.
2. See `magnitude_u32`: convert to `uint32_t` first, then negate in unsigned arithmetic. Compiles to `mov eax, edi`, `neg eax`, `cmovs eax, edi`.

### 3.8 Conversions

Output: `4294967295 18446744073709551615 -1294967296 -31072 44` (both compilers, clean under UBSan, because none of these is UB).

| Conversion | C++20 | C++17 | C |
|---|---|---|---|
| `int -1` to `unsigned`, to `uint64_t` | Well-defined, modulo 2^N ([conv.integral]/3) | Same | Same |
| `uint32_t 3e9` to `int32_t` | Well-defined: 3 000 000 000 - 2^32 = -1 294 967 296 | Implementation-defined | Implementation-defined result, or an implementation-defined signal (C17 6.3.1.3/3, unchanged in C23) |
| `int 100000` to `int16_t` | Well-defined: 100000 - 2^17 = -31072 | Implementation-defined | Same as above |
| `int 300` to `uint8_t` | Well-defined: 300 mod 256 = 44 | Same | Same |

None of these is UB, only out-of-range floating-to-integer conversion is. Brace initialization:

- `int x{3'000'000'000u}`: error on both. The source is a constant whose value does not fit in the target, so it is narrowing ([dcl.init.list]/7).
- `std::int16_t narrow{n}` with a non-constant `n`: narrowing, so ill-formed. Clang: error. GCC: only a warning (`-Wnarrowing`) by default for non-constants, and an error with `-pedantic-errors` (checked). A warning satisfies "a diagnostic is required".
- `unsigned v{-1}`: error on both (negative constant to unsigned).
- `std::uint8_t ok{255}`: fine, a constant that fits is not narrowing.

### 3.9 Checking for overflow (code)

1. They compute the result in infinite precision, store it converted (modulo 2^N) to the type of `*res`, and return `true` if the stored value differs from the infinite-precision one. With mixed types there is no promotion trap: `__builtin_add_overflow(-1, 0u, &u32)` computes -1, which does not fit in `uint32_t`, so it returns `true` and stores 4294967295 (checked). `3'037'000'500 * 3'037'000'500` overflows `int64_t` (it is about 9.2234e18 > 2^63 - 1), and the stored value is -9223372036709301616 (checked).
2. Not in C++20 mode: the header exists, but neither compiler declares `ckd_add` there (checked: "was not declared in this scope"). With `-std=c++26` both GCC 15 and Clang 21 accept it and give the same results as the builtins (checked).
3. Signed: the overflow itself is UB, so by the time you test the result the compiler is allowed to assume it did not happen and delete the test (3.2). Unsigned: wrapping is defined, and `a + b < a` is exactly the carry-out condition.
4. See `checked_add_i32` (add in unsigned, then overflow iff both inputs have the sign opposite to the result: `((a ^ r) & (b ^ r)) < 0`) and `checked_mul_i64` (wrapped product from unsigned multiplication, then a division-based range check for each sign combination, with `a == -1` and `b == -1` handled first because `INT64_MIN / -1` would trap). The tests compare both against the builtins on edge values and random values.
5. The builtin: `add edi, esi`, `mov [rdx], edi`, `seto al` (both compilers, checked). The hand-written add is branch-free but not recognized as an overflow check: both compilers emit `lea`, two `xor`, `and`, `shr 31` and the store (checked), about twice the instructions. The hand-written multiply cannot come close to a single `imul` plus `seto`, since it needs divisions. Use the builtin (or `ckd_*` in C++26) when you can, and the hand-written forms when you cannot.

### 3.10 Tradeoffs: signed or unsigned

1. `int64_t`. A difference of timestamps is a duration and can be negative: `CLOCK_REALTIME` can step backwards, and TSCs on different sockets or after a VM migration are not perfectly synchronized. With `uint64_t`, a -50 ns skew becomes 18 446 744 073 709 551 566 ns and corrupts every histogram and average it touches. With `int64_t` it is -50, easy to detect. `int64_t` ns covers ±2^63 ns ≈ ±292 years, enough for any epoch timestamp until 2262.
2. `-fwrapv` makes signed overflow defined (wrapping), which removes UB but also removes the optimizations from 3.3 (measurable in tight loops) and hides real bugs, since a wrapped value is usually still wrong. `-ftrapv` (or the sanitizer with `-fsanitize-trap`) turns overflow into a crash: safe but with a cost on every signed operation. Common practice: sanitizers in CI and tests, neither flag in production, and explicit checked arithmetic (3.9) at trust boundaries (parsing, sizes from the network). The Linux kernel builds with `-fno-strict-overflow` (which implies wrap semantics) because it prefers predictable behavior to the last few percent.
3. For signed: subtraction of indices and sizes gives negative numbers naturally (`a.size() - b.size()`), loops counting down work, mixing with `int` does not silently convert negatives to huge values, and overflow is UB, which sanitizers can catch and optimizers exploit. Against: container `size()` is unsigned, so you convert at every boundary, the range is halved (irrelevant on 64-bit), and bit manipulation and wraparound (hashes, sequence numbers, ring indices) need unsigned semantics. A reasonable rule: signed for quantities and arithmetic, unsigned for bit patterns and modular arithmetic.

## Part 4: Integer promotions and the usual arithmetic conversions

### 4.1 Types of expressions

All checked with `static_assert` on LP64:

| Expression | Type | Why |
|---|---|---|
| `a + b` | `int` | Both `uint8_t` promote to `int` |
| `a & 0x0F` | `int` | Promotion, then both `int` |
| `~a` | `int` | Unary operators promote too |
| `s * s` | `int` | `short` promotes |
| `t + t` | `int` | `bool` promotes to `int` (`true` is 1) |
| `+c` | `int` | |
| `-u` | `unsigned int` | Already rank ≥ `int`, no promotion |
| `h * h` | `int` | `uint16_t` promotes to `int` (int holds all of its values) |
| `a += b` | `uint8_t&` | Compound assignment yields the left operand |
| `x - 1` | `unsigned int` | Same rank, so the signed one converts to unsigned |
| `a << 1u` | `int` | Shift: type of the promoted left operand only |
| `x << 1LL` | `unsigned int` | Same rule, the right operand does not matter |
| `u + 1L` | `long` | `long` has higher rank and can represent every `unsigned int` |
| `1ul + 1ll` | `unsigned long long` | `long long` has higher rank but cannot represent all `unsigned long` (same width), so both go to the unsigned type of `long long` |
| `int64_t + uint32_t` | `int64_t` | Signed type is wider and represents all values |
| `int64_t + uint64_t` | `uint64_t` | Same width: unsigned wins |

[conv.prom]: a prvalue of an integer type with rank less than `int` (`bool`, `char` types, `short`, their unsigned versions) is converted to `int` if `int` can represent all its values, otherwise to `unsigned int`. A bit-field converts to `int` if `int` can represent all values of the bit-field, otherwise to `unsigned int` if that can. Then [expr.arith.conv]/1 for two integer operands, after promoting both:

1. If both have the same type, done.
2. If both are signed or both unsigned, convert to the one with higher rank.
3. If the unsigned one has rank ≥ the signed one's rank, convert the signed one to the unsigned type.
4. Otherwise, if the signed type can represent every value of the unsigned type, convert the unsigned one to the signed type.
5. Otherwise, convert both to the unsigned type corresponding to the signed type.

### 4.2 Small unsigned types

Output: `300 44 1` and `0 1 -198`.

`a + b` is `int` 300. Assigning to `uint8_t` keeps 300 mod 256 = 44. `~data` promotes `0xC5` to the `int` 197 first, and `~197 == -198`, which is not 58 (`0x3A`), so the check fails even though the byte is right. Casting the result back to `uint8_t` gives `0x3A`. This is a classic bug in checksum and parity code ("one's complement byte" checks in serial protocols).

### 4.3 `uint16_t * uint16_t`

1. `sample` promotes to `int`, and 65535 × 65535 = 4 294 836 225 > `INT_MAX`, so this is signed overflow: UB. UBSan: "signed integer overflow: 65535 * 65535 cannot be represented in type 'int'" (both compilers). In practice it returns 4294836225 when the result is converted straight to `uint32_t`, which is why it goes unnoticed. 9.13 shows a variant where GCC and Clang return different values.
2. Promotion happens before the multiplication, and promotion picks `int`, a signed type, because `int` can represent every `uint16_t` value. "Unsigned in, unsigned out" is not a property of C++ expressions narrower than `int`.
3. With a 16-bit `int`, `int` cannot represent 65535, so `uint16_t` promotes to `unsigned int` and the multiply is unsigned 16-bit: 65535 × 65535 mod 65536 = 1, and `square(65535) == 1`. The same source has UB on one target and a defined (but wrapped) answer on another.
4. `return std::uint32_t{sample} * sample;` (or `1u * sample * sample`). `uint32_t * uint32_t` on LP64 is `unsigned int` arithmetic: no promotion, well-defined wraparound. `uint64_t` likewise. The trap is only for types narrower than `int`, and it would return for `uint32_t` on a platform with a 64-bit `int` (ILP64).

### 4.4 Comparisons across signedness

| Expression | LP64 | LLP64 | Why |
|---|---|---|---|
| `-1 < 0u` | false | false | Same rank, -1 converts to `UINT_MAX` |
| `-1 < 0L` | true | true | Both signed |
| `-1L < 0u` | true | false | LP64: `long` holds every `unsigned int`, so 0u becomes `long`. LLP64: same width, so both become `unsigned long` |
| `-1 < (unsigned short)0` | true | true | `unsigned short` promotes to `int` first |
| `-1LL < 0ul` | false | true | LP64: same width, `long long` cannot hold all `unsigned long`, both become `unsigned long long`. LLP64: `long long` holds every 32-bit `unsigned long` |

LP64 column checked with `static_assert`. LLP64 column follows from the same rules with a 32-bit `long`.

### 4.5 Sizes and loop counters

- `sum_deltas` with an empty vector: `ts_ns.size() - 1` is `size_t` 0 - 1 = 18446744073709551615, and `i < ...` converts `i` to `size_t`, so the loop runs and reads `ts_ns[1]` from an empty vector. Checked: ASan reports "SEGV on unknown address 0x000000000008" (reading `data()[1]` with `data() == nullptr`). Fix: `for (std::size_t i = 1; i < ts_ns.size(); ++i) total += ts_ns[i] - ts_ns[i - 1];`.
- `sum_backwards`: `i >= 0` is always true for an `unsigned`, so after `i == 0`, `--i` wraps to 4294967295 and `v[i]` is out of bounds. Checked with `-D_GLIBCXX_ASSERTIONS`: "Assertion '__n < this->size()' failed". (With only the sanitizers, the GCC `-O1` build hung instead of crashing: once the loop has no exit, the compiler may assume the out-of-bounds index never happens. Clang's build crashed with an ASan SEGV.) Fix: `for (std::size_t i = v.size(); i-- > 0;)` or `for (auto i = std::ssize(v) - 1; i >= 0; --i)`.

Warnings (checked):

- GCC `-Wall` includes `-Wsign-compare` for C++ (in C it needs `-Wextra`). Clang's `-Wall` does not, Clang needs `-Wextra`.
- GCC `-Wextra` includes `-Wtype-limits`: "comparison of unsigned expression in '>= 0' is always true". Clang reports it only with `-Wtype-limits` (or `-Wtautological-unsigned-zero-compare`), which neither `-Wall` nor `-Wextra` turns on.

### 4.6 Safe comparisons (code)

1. `std::cmp_less(-1, 0u)` is `true`, `std::in_range<std::uint8_t>(300)` is `false`, `std::in_range<unsigned>(-1)` is `false` (checked with `static_assert`).
2. [utility.intcmp] requires standard or extended integer types and excludes `bool`, `char`, `char8_t`, `char16_t`, `char32_t` and `wchar_t`, because their signedness or their meaning as characters makes a numeric comparison suspicious. Both compilers reject `std::cmp_less('a', 1)` (checked).
3. GCC: `-Wsign-compare` in `-Wall` (C++). Clang: `-Wsign-compare` in `-Wextra`. `-Wconversion` and `-Wsign-conversion` are in neither, for both compilers (checked: `std::int16_t narrow = n;` gives no warning with `-Wall -Wextra`). GCC reports the narrowing as `-Wconversion`, Clang as `-Wimplicit-int-conversion` (a subgroup of `-Wconversion`).
4. See `safe_less`: a negative `a` is less than every `b`, otherwise convert `a` to `uint64_t` (exact for non-negative values) and compare. This is what `std::cmp_less` does. GCC compiles `cmp_less(int, unsigned)` to `shr edx, 31` (sign bit), `cmp`, `setb`, `or`.

### 4.7 Compound assignment and `++` on small types

Output: `0 -128 -2 65535`. No line is UB.

`x += 1` is `x = x + 1` with `x` evaluated once ([expr.ass]/6): `int` 256, converted to `uint8_t` modulo 256. `++y` is `y += 1`: `int` 128, converted to `int8_t`. That conversion is modular in C++20 (implementation-defined before, GCC documented modulo), not an overflow. `s *= 2`: 65534 in `int`, converted to `short` gives -2. `z -= 1`: -1 in `int`, converted to 65535.

`++i` on an `int` holding `INT_MAX` is an arithmetic overflow in `int` itself, which is UB. The `int8_t` case overflows nothing (the arithmetic is in `int`), so it is only a lossy conversion. UBSan's `undefined` group does not flag it. Clang's `-fsanitize=implicit-conversion` does: "implicit conversion from type 'int' of value 128 (32-bit, signed) to type 'std::int8_t' (aka 'signed char') changed the value to -128" (checked). That is a bug-finding check, not a UB check.

### 4.8 Bit-fields

1. Output: `-1 -3 1 9 4`. A 1-bit signed bit-field holds -1 and 0, so storing 1 gives -1. A 3-bit signed field holds -4..3, so 5 becomes 5 - 8 = -3 (modular since C++20). `sizeof(Flags)` is 4: all four fields (1 + 1 + 3 + 4 bits) pack into one 4-byte unit.
2. `int`. [conv.prom]/5: a bit-field promotes to `int` if `int` can represent all values of the bit-field, and every value of a 1-bit unsigned field (0 and 1) fits in `int` (checked with `static_assert`).
3. C++: a plain `int` bit-field is signed (since C++14, CWG 739). C: implementation-defined whether a plain `int` bit-field is signed (C17 6.7.2/5). GCC makes it signed, and `-funsigned-bitfields` changes that.
4. GCC (System V): `a` uses bits 0 to 3 of an `int` unit, and `b` fits in the same unit at bits 4 to 7, `sizeof(S) == 4`. MSVC starts a new allocation unit whenever the declared type's size changes, so `a` takes an `int` unit and `b` takes a new `unsigned char` unit, padded to 8 bytes. Checked by emulating the Microsoft layout with GCC and Clang's `__attribute__((ms_struct))`: 4 and 8. Also implementation-defined ([class.bit]/1): the allocation order within a unit (LSB-first on x86 and little-endian Arm, MSB-first on big-endian PowerPC), whether a field may straddle a unit boundary, and the unit size. So bit-fields cannot portably describe a wire format or a hardware register. Use explicit shifts and masks on a fixed-width integer.

### 4.9 Tradeoffs: warnings policy

`-Wconversion` catches implicit narrowing (`int64_t` to `int32_t`, `double` to `float`, `int` to `uint8_t`), `-Wsign-conversion` catches signed to unsigned and back. Together they catch real bugs: 4.3 (the fix site), 1.3, 4.5 (`int i` against `size()`), truncated timestamps. The cost is noise: every `uint8_t x = a + b` warns because of promotion, and the fix (a cast) can hide a real bug just as well. Rollout: enable them without `-Werror` first and measure the count, fix or annotate per directory, use `std::in_range` / `gsl::narrow` / a checked cast helper for conversions that can fail, and `static_cast` only where the value is known to fit. Turn on `-Werror` for directories that are clean, and keep it off for third-party code (`-isystem`).

## Part 5: Fixed-width and purpose types

### 5.1 The `least` and `fast` types

1. | Type | x86-64 glibc (checked) | Windows x64 MSVC (documented) |
   |---|---|---|
   | `int_least8_t` | 1 | 1 |
   | `int_least16_t` | 2 | 2 |
   | `int_fast8_t` | 1 | 1 |
   | `int_fast16_t` | 8 | 4 |
   | `int_fast32_t` | 8 | 4 |
   | `int_fast64_t` | 8 | 8 |
   | `intmax_t` | 8 | 8 |
2. glibc chose `long` for `int_fast16_t` and `int_fast32_t` on 64-bit targets, reasoning that a register-width type never needs extension when used as an index. Once that is in the ABI (it changes function signatures and struct layouts), it cannot change. On x86-64 it is not faster: 32-bit operations are the same speed as 64-bit, often have shorter encodings (no REX prefix), and writing a 32-bit register already zero-extends. And an array of `int_fast32_t` uses twice the memory and cache of `int32_t`. musl uses `int32_t` for both **(documented)**. In practice, use `int32_t` or `int64_t` deliberately.
3. `intmax_t` is part of the ABI: `printf("%jd")`, `imaxabs`, `strtoimax` and every library compiled against it use its size, so widening it would break binary compatibility. That is why `__int128` is not an extended integer type in the standard's sense on these compilers. libstdc++ says `std::is_integral_v<__int128>` is `false` with `-std=c++20` and `true` with `-std=gnu++20` (checked), although `std::numeric_limits<__int128>` is specialized in both modes (checked).

### 5.2 Exact-width types

1. `intN_t` has exactly N bits, no padding bits, and two's complement representation ([cstdint.syn] via C 7.20.1.1). It is optional because an implementation provides it only if it has such a type (no 8-bit type on the TI C28x, 1.2).
2. `long` (checked: `std::is_same_v<std::int64_t, long>`, and not `long long`). Overloads on `long long` do not catch `int64_t` arguments on Linux but do on Windows and macOS, where `int64_t` is `long long` **(documented)**. `printf("%lld", i64)` is a format mismatch on Linux (`-Wformat` warns), which is why `PRId64` exists.
3. No. [cstdint.syn] only says `uint8_t` is an unsigned integer type of width exactly 8. An implementation could make it an extended integer type, and then it would not be a character type and would lose the aliasing exemption (2.9). GCC, Clang and MSVC all define it as `unsigned char`.

### 5.3 `size_t`, `ptrdiff_t`, `intptr_t`

1. LP64 (checked): `size_t` is `unsigned long`, `ptrdiff_t` and `intptr_t` are `long`, `uintptr_t` is `unsigned long`. LLP64 **(documented)**: `unsigned long long` and `long long` (`long` is too small).
2. `end - begin` is a `ptrdiff_t` of about 6.4e9, and converting it to `int` keeps the low 32 bits (modular in C++20), so `len` is some unrelated number, possibly negative. `len` should be `std::ptrdiff_t` (a difference) or `std::size_t` (a size).
3. `PTRDIFF_MAX` = 2^63 - 1 and `SIZE_MAX` = 2^64 - 1 (checked). Subtracting pointers into an object larger than `PTRDIFF_MAX` bytes can produce a difference that does not fit in `ptrdiff_t`, which is UB ([expr.add]/5). GCC and glibc refuse to create such objects (`malloc` fails above `PTRDIFF_MAX`, GCC rejects such array types).
4. `uintptr_t` is the integer type guaranteed (when it exists) to round-trip a `void*`, and it is unsigned, so `& 63` is plain bit arithmetic. `long` is 32 bits on LLP64 (1.3) and signed.

### 5.4 `std::byte`

Checked on both compilers:

| Line | Compiles? | Why |
|---|---|---|
| 1 `b + 1` | No | `std::byte` defines no arithmetic operators |
| 2 `std::byte c = 0x3C;` | No | Scoped enum: no implicit conversion from `int` |
| 3 `std::byte d{300};` | No | Narrowing: 300 does not fit in `unsigned char` |
| 4 `b == 0` | No | No comparison with `int` |
| 5 `b << 2` | Yes, `std::byte{0xF0}` | Shifts are defined (the result keeps the low 8 bits) |
| 6 `b \|= std::byte{0x80}` | Yes, `0xBC` | Bitwise operators are defined |
| 7 `std::to_integer<int>(b)` | Yes, 60 | |
| 8 `std::byte(300)` | Yes, `std::byte{44}` | Explicit conversion to an enum with fixed underlying type `unsigned char` is modulo 256 |

`std::byte` is `enum class byte : unsigned char {}` ([cstddef.syn]). `std::byte{0x3C}` works because C++17 allows list-initializing an enumeration with a fixed underlying type from an integer, as long as it is not narrowing ([dcl.init.list]/3.8).

### 5.5 `max_align_t`, `nullptr_t`, `new` alignment

1. x86-64 Linux: `alignof == 16`, `sizeof == 32` (checked). glibc's `max_align_t` contains a `long long` and a `long double`, and the x87 `long double` has 16-byte alignment. MSVC: `max_align_t` is `double`, so 8 and 8 **(documented)**, because MSVC's `long double` is `double`.
2. glibc `malloc` returns 16-byte-aligned memory on x86-64 (`2 * sizeof(size_t)`). Since C++17 (P0035), `new` for a type with alignment greater than `__STDCPP_DEFAULT_NEW_ALIGNMENT__` (16 here, checked) calls `operator new(std::size_t, std::align_val_t)`, so `new Line` is 64-byte aligned. Before C++17 the alignment was silently ignored and `new Line` could return a 16-byte-aligned pointer: an over-aligned type with a misaligned object.
3. `sizeof(std::nullptr_t) == sizeof(void*)` == 8 ([basic.fundamental]/16, checked).

### 5.6 `ssize_t` and signed sizes

1. POSIX defines `ssize_t` (in `<sys/types.h>`), not C or C++. It is a signed type used for "a count of bytes or an error indication" (`read`, `write` return -1 on error). It is only guaranteed to hold values in [-1, `SSIZE_MAX`], with `SSIZE_MAX` at least 32767. On Linux x86-64 it is `long`.
2. `std::ptrdiff_t` for `std::vector<int>` (checked: it is `std::common_type_t<std::ptrdiff_t, std::make_signed_t<decltype(v.size())>>`). Reverse loop: `for (auto i = std::ssize(v) - 1; i >= 0; --i) use(v[i]);`.
3. P1227 (Jonathan Müller and others, with Stroustrup's support) added `std::ssize` because mixing signed indices with unsigned `size()` produces 4.5's bugs and sign-compare warnings, and because signed arithmetic is what people mean by indices. Containers keep unsigned `size()` for ABI and API compatibility (it dates from the STL in the 1990s, when the extra bit of range mattered on 16- and 32-bit machines), and changing it would break every caller.

### 5.7 `printf` format specifiers

1. Output on x86-64 Linux (both compilers):

   ```
   1733659200123456789 4096 -64 -1294967296
   1733659200123456789 4096 -64 3000000000
   ```

   - `%ld` for `int64_t`: right type on LP64 by accident (`int64_t` is `long`), wrong on every target where it is `long long`.
   - `%d` for `size_t`: wrong (`-Wformat`). On System V the argument is in a 64-bit register and `printf` reads its low 32 bits, so 4096 prints correctly by luck.
   - `%d` for `ptrdiff_t`: wrong, -64 prints correctly by the same luck (low 32 bits of -64 are -64).
   - `%d` for `uint32_t` 3 000 000 000: a sign mismatch, and the value is not representable as `int`, so it prints -1294967296.

   GCC and Clang flag all four with `-Wformat` (in `-Wall`, checked for `%d` with `size_t`). The fixed line uses `PRId64`, `%zu`, `%td`, `PRIu32`.
2. **(documented)** On Windows x64, `%ld` reads a 32-bit `long` from the 64-bit `ts_ns`, so it prints the low 32 bits: 1733659200123456789 mod 2^32 = 1894927637 (below 2^31, so it prints as that positive number). `%d` with `size_t` and `ptrdiff_t` still print 4096 and -64 by the same luck as on Linux, and `%d` with the `uint32_t` prints -1294967296. Neither x86-64 convention shifts later arguments: System V passes the first six integer arguments in registers, and both pass every variadic argument in its own 8-byte slot (register or stack), so a wrong-size specifier reads the wrong part of one slot. i386 cdecl pushes arguments contiguously on the stack, so a `%d` for an 8-byte argument consumes only 4 bytes, and every later specifier reads from the wrong offset.
3. iostream picks the output by overload resolution on the static type, so there is nothing to mismatch (except the `uint8_t` character trap, 2.2). `std::format` also deduces types, and the format string is checked at compile time since C++20 (P2216): `std::format("{:d}", "ttl")` fails to compile on both compilers (checked). Output of `std::format("{} {} {} {:#x}", ts_ns, order_id, ttl, order_id)` is `1733659200123456789 3000000000 64 0xb2d05e00` (checked).

### 5.8 Internet checksum (code)

See `ipv4_checksum`. Points to get right:

- Words are big-endian: `(data[i] << 8) | data[i + 1]`, with `data[i]` widened to `uint32_t` first.
- Accumulate in `uint32_t` and fold the carries back (`sum = (sum & 0xFFFF) + (sum >> 16)`) until no carry is left. Folding at the end is equivalent to end-around carry after each addition.
- `~sum` on a `uint32_t` sets the upper 16 bits too, and on a `uint16_t` it would promote to `int` and be negative (4.2). Cast the result to `uint16_t`.
- An odd final byte is the high byte of a word padded with zero.

For the test header, with the checksum field 0: 0x4500 + 0x0073 + 0x0000 + 0x4000 + 0x4011 + 0x0000 + 0xC0A8 + 0x0001 + 0xC0A8 + 0x00C7 = 0x2479C, fold: 0x479C + 0x2 = 0x479E, complement: 0xB861. With `B8 61` in place, the sum is 0x479E + 0xB861 = 0xFFFF and the checksum is 0, which is how a receiver validates a header.

### 5.9 Which type when

1. Index in a hot loop: `std::size_t` or `std::ptrdiff_t` (64-bit, no extension needed in the address computation). A 32-bit `int` index is fine too when the compiler can widen it (signed, 3.3), but an `unsigned` 32-bit index can cost a zero-extension per iteration (9.12).
2. Counting down to 0: signed (`std::ptrdiff_t`, or `int` when the range is small), so `i >= 0` works. With unsigned use `for (i = n; i-- > 0;)`.
3. A field in a binary message: an exact-width type (`uint32_t`, `int64_t`), with explicit byte order (`load_be64`, `std::byteswap`) and explicit offsets. Never `long`, `size_t`, `bool` or an `enum` without a fixed underlying type, whose sizes vary by platform.
4. A 64-bit ready mask: `std::uint64_t`, built with `std::uint64_t{1} << k` (not `1 << k`, which is a 32-bit `int` shift and UB for k ≥ 31), queried with `std::countr_zero` and `std::popcount`.
5. A pointer difference: `std::ptrdiff_t`.
6. CSR column indices: `std::uint32_t` (or `int32_t`). The edge count needs 64-bit offsets in the row-pointer array (2e9 edges is near `INT32_MAX`, and any growth exceeds it), but each column index fits in 32 bits. Halving the 2-billion-entry array from 16 GB to 8 GB halves the memory traffic of an SpMV that is bandwidth-bound.

## Part 6: `bool` and floating point

### 6.1 `bool` conversions and `std::vector<bool>`

1. Output: `1 11 2 0 true` and `1 16`. Any nonzero arithmetic value converts to `true` ([conv.bool]), including 256 and 0.1, and -0.0 compares equal to zero, so it converts to `false`. `true + true` promotes both to `int` 1. `flags[0]` on a `vector<bool>` returns a proxy (`std::vector<bool>::reference`), so `auto x` is a proxy object that refers to the bit, and `x = true` writes `flags[0]`. With libstdc++ the proxy holds a word pointer and a mask: 16 bytes.
2. Checked on both compilers: line 1 fails (cannot take the address of a bit), line 2 fails (cannot bind `bool&` to a proxy prvalue), line 3 fails (`++` and `--` on `bool` were removed in C++17), line 4 compiles (`auto&&` binds to the proxy prvalue, and assigning through it writes the bit).
3. Yes for `vector<bool>`: both writes are read-modify-writes of the same word. [container.requirements.dataraces] explicitly exempts `vector<bool>` from the rule that distinct elements may be modified concurrently. `std::vector<char>` is fine: different elements are different memory locations ([intro.memory]).

### 6.2 What a `bool` can hold

The x86-64 psABI says a `bool` occupies one byte with value 0 or 1 (and when passed or returned in a register, bit 0 holds the value and bits 1 to 7 are zero). C++ leaves the object representation of `bool` implementation-defined ([basic.fundamental]/10), and reading a value representation that does not correspond to `true` or `false` is UB. UBSan (`-fsanitize=bool`, part of `undefined`) reports "load of value 2, which is not a valid value for type 'bool'" (both compilers, checked). Without the sanitizer, with `flag` passed to a non-inlined function that prints `flag ? 1 : 0` and `!flag ? 1 : 0`, GCC prints `1 0` and Clang prints `0 1` at both `-O0` and `-O2` (checked). Each compiler is entitled to assume the byte is 0 or 1: GCC tests the whole byte against 0, Clang uses bit 0 only (`flag & 1` is 0 for the value 2). The same byte is `true` in one build and `false` in the other, and `!flag` can likewise be computed as `flag ^ 1`, which gives 3. Validate bytes from files and the network (`raw != 0`) before treating them as `bool`.

### 6.3 IEEE-754 layout (code)

1. binary32: 1 sign bit, 8 exponent bits, 23 fraction bits, bias 127. binary64: 1, 11, 52, bias 1023.
2. Checked with `std::bit_cast`:
   - `0x3F800000`: sign 0, exponent 127, fraction 0: 1.0 × 2^0 = 1.
   - `0x40490FDB`: exponent 128, fraction `0x490FDB`: 1.5707963... × 2 = 3.14159274 (π rounded to float).
   - `0x7F7FFFFF`: exponent 254, all fraction bits set: (2 - 2^-23) × 2^127 = 3.40282347e+38 (`FLT_MAX`).
   - `0x00000001`: exponent 0, fraction 1: a denormal, 2^-149 = 1.40129846e-45.
3. -0.15625 = -1.25 × 2^-3: sign 1, exponent 127 - 3 = 124 (`0x7C`), fraction 0.25 × 2^23 = `0x200000`, giving `0xBE200000`. 0.1 = 1.6 × 2^-4: exponent 123, and 0.6 is a repeating binary fraction (0.1001 1001 ...), so it is rounded to nearest at bit 23: `0x3DCCCCCD`, which rounded up (the next bits after `...CCCC` are `1100...`, more than half). `0.1f` is 0.100000001490116119384765625 (checked).
4. Checked: `FLT_DIG 6`, `max_digits10 9` for `float`, `DBL_DIG 15`, `max_digits10 17` for `double`, `FLT_EPSILON` 2^-23 = 1.1920929e-07, `DBL_EPSILON` 2^-52 = 2.2204460492503131e-16. `DIG` is the decimal digits that survive text to float to text, `max_digits10` the digits needed for float to text to float, and epsilon is the gap between 1.0 and the next larger value (the relative precision, not a tolerance for comparisons).
5. See `decompose_f32`: `memcpy` (or `std::bit_cast`) into a `uint32_t`, then `bits >> 31`, `(bits >> 23) & 0xFF`, `bits & 0x7FFFFF`.

### 6.4 Denormals, FTZ and DAZ

1. Output (both compilers):

   ```
   mxcsr=0x1f80
   5.87747e-39
   mxcsr=0x9fc0
   0
   0
   ```

   `0x1F80` is the default MXCSR: all six exception masks set, round to nearest. FLT_MIN / 2 = 2^-127 is representable as a denormal, exact. Setting FTZ (bit 15, `0x8000`) and DAZ (bit 6, `0x40`) gives `0x9FC0`. With FTZ, a result that would be denormal is flushed to 0. With DAZ, the denormal input 2^-127 is treated as 0 before the multiply. The program clears the sticky flags (bits 0 to 5) first, because printing the denormal `r1` (converted to `double` for `printf`) set the denormal-operand flag DE (bit 1).
2. An IIR reverb's state decays geometrically toward 0 and spends a long time in the denormal range once the input is silent. On Intel cores, an SSE/AVX operation that produces or consumes a denormal takes a microcode assist costing on the order of 100 to 150 cycles, instead of 4. AMD Zen handles most denormal cases in hardware with little or no penalty **(documented: Agner Fog's microarchitecture guide, not measured here)**. Fixes: FTZ/DAZ for the audio thread, or add a tiny DC offset (1e-20) to the feedback path.
3. MXCSR is per thread, and FTZ/DAZ change results: gradual underflow is gone, so `x - y == 0` no longer implies `x == y`, and code that relies on denormals (some numerical libraries, tests comparing to a reference) breaks. Setting it process-wide from a library surprises its callers. GCC links `crtfastmath.o` when an executable is linked with `-ffast-math` (or `-Ofast`), and its constructor sets FTZ and DAZ at startup, for the whole program, even code that was not compiled with `-ffast-math`.

### 6.5 Signed zero, infinity and NaN

1. Output: `110 01001 nan 1 1 -1 -nan` (both compilers).
   - `0.0 == -0.0` is true, `signbit(-0.0)` is 1, `signbit(0.0)` is 0.
   - Every ordered comparison with NaN is false and `!=` is true: `nan == nan` 0, `nan != nan` 1, `nan < 1.0` 0, `nan >= 1.0` 0, `isnan` 1.
   - `std::max(nan, 1.0)` is `nan`, `std::max(1.0, nan)` is 1, `std::fmax(nan, 1.0)` is 1 (fmax ignores a NaN operand).
   - `copysign(1.0, -0.0)` is -1, and `sqrt(-1)` is the default NaN, which on x86 has the sign bit set, so glibc prints `-nan`.
2. `std::max(a, b)` is `(a < b) ? b : a` ([alg.min.max]), and `a < b` is false whenever either is NaN, so it returns the first argument. `std::sort` requires a strict weak ordering. NaN is incomparable with everything, which breaks transitivity of equivalence ("not less and not greater") and is UB ([alg.sorting]/3). In practice libstdc++'s sort can read out of bounds or produce an unsorted result. Filter NaNs out, or use `std::ranges::sort` with `std::strong_order` / a comparator that puts NaNs at one end.
3. [expr.mul]/4 says division by zero is UB, with no exception for floating types. But GCC and Clang on x86-64 implement IEEE 754 (`numeric_limits<double>::is_iec559` is true), and both give `-inf` for `1.0 / -0.0` and NaN (printed `-nan`) for `0.0 / -0.0` (checked, clean under `-fsanitize=undefined`). UBSan's `-fsanitize=float-divide-by-zero` reports it ("division by zero", checked on both), and it is deliberately left out of `undefined` because so much code relies on the IEEE result.

### 6.6 Rounding and literals

Output: `0 1 0`, `0.30000000000000004 0.10000000149011611938`, `1.00000012 0`.

- `f == 0.1` converts `f` to `double`: 0.100000001490116... is not the double nearest 0.1, so false. `f == 0.1f` is true.
- 0.1 + 0.2 in `double` rounds to the double just above 0.3, so it differs from the literal `0.3`.
- Adding `0.1f` ten times accumulates rounding error to 1.00000012 (one ulp above 1).
- `0.1` is `double`, `0.1f + 1` is `float` (the `int` converts to `float`), `0.1f + 1.0` is `double` ([expr.arith.conv]). Checked with `static_assert`.

`FLT_EVAL_METHOD == 0` on x86-64 (checked): SSE2 evaluates every operation in its own type. 32-bit x87 builds had `FLT_EVAL_METHOD == 2`: intermediates were kept in 80-bit registers and rounded only when spilled to memory, so the same expression could give different results depending on register allocation, and `x == x_stored` could fail.

### 6.7 `long double`

| Target | `sizeof` | `alignof` | `digits` | Hardware |
|---|---|---|---|---|
| x86-64 Linux | 16 | 16 | 64 | x87 80-bit extended (64-bit significand, 15-bit exponent) stored in 16 bytes with 6 bytes of padding. Checked with `static_assert` |
| Windows x64 MSVC | 8 | 8 | 53 | Same as `double` **(documented)** |
| AArch64 Linux | 16 | 16 | 113 | IEEE binary128, no hardware support: every operation is a call into libgcc's soft-float (`__addtf3`, `__multf3`), tens to hundreds of times slower than `double` **(documented, AAPCS64)** |
| AArch64 macOS | 8 | 8 | 53 | Same as `double` **(documented, Apple ABI)** |

On x86-64 the x87 unit is scalar only and has a stack-based register file, so `long double` code cannot be vectorized and every operation takes the slow path, compared with SSE/AVX `double`. Results also differ across platforms, so `long double` is not a portable "more precision" switch.

### 6.8 Integer to floating point

1. Output: `16777216.0 1733659200123456768 -21` and `16777216.0` (both compilers).
   - 2^24 + 1 needs 25 significant bits, `float` has 24, so it rounds to nearest even: 16777216 ([conv.fpint]/2: the result is the nearest representable value).
   - `count += 1.0f` stops at 2^24: 16777216 + 1 is exactly halfway between 16777216 and 16777218, and ties go to even, which is 16777216.
2. The timestamp is between 2^60 and 2^61, so the spacing of doubles there is 2^(60 - 52) = 256 ns, and the conversion error is up to ±128 ns (here -21). That is too coarse for latency work, where you measure tens of ns. Keep timestamps as `int64_t` ns and only convert differences (small numbers) to `double`.

### 6.9 Floating point to integer (code)

1. All three are UB: [conv.fpint]/1 says the behavior is undefined if the truncated value cannot be represented in the destination type, and NaN has no truncated value.
2. Checked: at run time GCC and Clang both give -2147483648 for `(int)3e9` and `(int)-3e9`, and -9223372036854775808 for `(int64_t)1e19` and `(int64_t)NaN`. That is the "integer indefinite" value `0x80000000` / `0x8000000000000000` that `cvttsd2si` returns for any out-of-range or NaN input (9.9). Constant-folded: GCC folds `static_cast<int>(3e9)` to -2147483648, but Clang folds it to an arbitrary value (it printed 66 at `-O2` and `-O0`, and -1702091360 in a UBSan build). The same expression gives different answers depending on whether the compiler saw a constant.
3. `-fsanitize=float-cast-overflow` reports "3e+09 is outside the range of representable values of type 'int'" on both. Clang includes it in `-fsanitize=undefined` (checked). GCC does not: you must name it explicitly (checked: a GCC `-fsanitize=undefined` build ran silently).
4. See `f64_to_i64_sat`: NaN check (`x != x`), then compare against the exact bounds 2^63 and -2^63, then convert. Note the asymmetry: -2^63 converts exactly, 2^63 does not fit.

### 6.10 Associativity and `-ffast-math`

1. `-O2`: `1 0` and `1`. `(1e8f + -1e8f) + 1` is 1. `-1e8f + 1` rounds back to -1e8 (the float spacing near 1e8 is 8), so `a + (b + c)` is 0. `isnan(NaN)` is 1.
   `-O2 -ffast-math`: `0 0` and `0` (both compilers, checked). Reassociation lets the compiler rewrite `(a + b) + c` as `a + (b + c)`, and `-ffinite-math-only` lets it assume no NaN exists, so `isnan` folds to `false`.
2. Vectorizing `s += a[i]` means keeping 4 or 8 partial sums and adding them at the end, which changes the order of additions and therefore the rounding. Without permission to reassociate, the compiler must keep the strict left-to-right order. For a vectorized and reproducible sum, write the partial sums yourself (an array of 8 accumulators, or intrinsics), which fixes the order in the source, or use pairwise or Kahan summation.
3. `-ffinite-math-only` (NaN and infinity checks fold away, so input validation silently disappears), `-fno-signed-zeros`, `-fassociative-math` (reassociation, which also breaks Kahan summation because `(t - s) - y` simplifies to 0), `-freciprocal-math`, and at link time FTZ/DAZ (6.4). `-fno-math-errno` and `-fno-trapping-math` are the relatively safe parts.

## Part 7: Derived types, layout and aliasing

### 7.1 Arrays, decay and `std::span`

1. Output (both compilers):

   ```
   256 8 64 16
   4 256
   8 8 256 256
   ```

   `sizeof buf` is 64 × 4. `buf + 1` advances one `int` (4 bytes), `&buf + 1` advances one whole `int[64]` (256 bytes). The parameter `int a[64]` is adjusted to `int*` ([dcl.fct]/5), so `sizeof(a)` is 8, and both compilers warn (`-Wsizeof-array-argument`, checked). `std::span<int, 64>` stores only a pointer (8 bytes), `std::span<int>` stores a pointer and a size (16 bytes, checked). `by_ref` deduces `N = 64` and keeps the array type.
2. Array-to-pointer conversion ([conv.array]) does not happen for the operand of `sizeof`, `alignof` (on the type), unary `&`, `decltype`, `typeid`, when binding a reference to the array, when initializing a `char` array from a string literal, and in a range-`for` over the array.
3. With a static extent the size is part of the type, so only the pointer is stored. Take `std::span<const T>` when the function only needs a contiguous range: it accepts a `vector`, an `array`, a C array or a sub-range without copying and without templates. Keep `const std::vector<T>&` when you need the vector itself (capacity, or passing it on to an API that wants a vector).

### 7.2 Struct layout (code)

1. Checked with `static_assert`: `side` 0, `order_id` 8, `qty_lots` 16, `price_ticks` 20, `is_ioc` 24, `ts_ns` 32, `sizeof == 40`, `alignof == 8`. MSVC gives the same layout, since the alignments of these types are the same on Windows x64 **(documented)**.
2. Each member is placed at the next offset that is a multiple of its alignment, members keep declaration order (with the same access control, [class.mem]/19), and the size is rounded up to a multiple of the struct's alignment (the largest member alignment) so that arrays work. The compiler may not reorder. So: 1 byte of `side` + 7 padding, 8 `order_id`, 2 `qty_lots` + 2 padding, 4 `price_ticks`, 1 `is_ioc` + 7 padding, 8 `ts_ns`: 40, of which 16 bytes are padding.
3. Sort by decreasing alignment: `order_id`, `ts_ns`, `price_ticks`, `qty_lots`, `side`, `is_ioc` = 8 + 8 + 4 + 2 + 1 + 1 = 24, no padding. For 2 000 000 orders: 2 000 000 × 40 B = 80 000 000 B against 2 000 000 × 24 B = 48 000 000 B, saving 32 000 000 B (about 30.5 MiB). In 64-byte lines that is 80 000 000 / 64 = 1 250 000 lines against 48 000 000 / 64 = 750 000 lines, so 500 000 fewer cache lines to touch in a full scan.

### 7.3 Cache lines and false sharing

1. Both counters are in one 64-byte line (`sizeof(Counters) == 16`). Every write by the producer invalidates the consumer's copy and the reverse, so the line ping-pongs between the two cores' L1 caches even though they never touch the same variable. Each transfer costs a cross-core coherence miss (roughly 40 to 100 ns on a large server die, less between cores sharing an L2), so a loop that would do one increment per few cycles drops to one per transfer: easily a 5 to 20 times slowdown. Problem 20 in this repo measures it.
2. Put each counter on its own line:

   ```cpp
   struct PaddedCounters {
       alignas(64) std::atomic<std::uint64_t> produced;
       alignas(64) std::atomic<std::uint64_t> consumed;
   };
   ```

   `sizeof == 128`, `alignof == 64`, `offsetof(..., consumed) == 64` (checked).
3. GCC on x86-64: both are 64 (checked with both compilers, Clang uses libstdc++ here). GCC derives the value from the `-mtune` target, so two translation units compiled with different `-mtune` could disagree on a struct layout that uses it, an ODR violation. That is why it warns when the constant is used in a header ("use of 'std::hardware_destructive_interference_size' [-Winterference-size]", checked: the warning appears only when the use is in a header), and you silence it with `--param hardware_destructive_interference_size=64`. Folly and crossbeam use 128 on x86-64 because Intel's L2 spatial prefetcher fetches lines in 128-byte-aligned pairs, so two 64-byte lines in the same pair still interfere **(documented, Intel optimization manual)**.

### 7.4 `#pragma pack`

1. `sizeof == 13`, `alignof == 1`, `offsetof(WireHdr, seq) == 1` (checked).
2. When you access `h.seq`, the compiler knows the member is at a misaligned offset of a packed struct and emits a load that tolerates it (on x86 a plain `mov`, on strict-alignment targets byte loads). `&h.seq` is a plain `uint32_t*`, and the type promises 4-byte alignment, so dereferencing it at an address that is not a multiple of 4 is UB. UBSan (`-fsanitize=alignment`) reports "load of misaligned address ... for type 'const uint32_t', which requires 4 byte alignment" (both compilers, checked). Neither compiler warned about taking the address in this code with `-Wall -Wextra` (checked).
3. On recent x86-64 cores a misaligned load that stays within one 64-byte line costs the same as an aligned one. A load that splits two lines costs extra (a second cache access, and a lower throughput), and one that splits two 4 KiB pages costs far more (two TLB lookups, on the order of 10 to 100+ cycles depending on the core). On strict-alignment CPUs (older Arm, SPARC, some DSPs) a misaligned access traps or is emulated by the kernel. An atomic member of a packed struct may be misaligned, and a misaligned `lock`-prefixed instruction that splits a line takes a "split lock", which stalls the whole system's memory bus (Linux can now kill or throttle processes that do it).
4. Parse the bytes explicitly: `memcpy` each field from its offset into a naturally aligned struct, with byte-order conversion (`load_be64`). It is portable, has no UB, and compiles to the same loads.

### 7.5 Unions and type punning

1. UB in C++. Only one member of a union is active at a time ([class.union]/2), and reading `x.u` after writing `x.f` reads an object whose lifetime has not started ([basic.life]). C explicitly allows it (C17 6.5.2.3, footnote 97: the bytes are reinterpreted as the new type). GCC documents that it supports union punning in C++ as an extension, so it "works" there.
2. Make the compiler evaluate it in a constant expression, where UB must be diagnosed: a `constexpr` function that writes `x.f` and returns `x.u`, used in a `static_assert`. GCC: "non-constant condition for static assertion". Clang: "constexpr function never produces a constant expression" because of reading the inactive member (both checked).
3. `std::bit_cast<std::uint32_t>(f)` (C++20, `constexpr`, checked in a `static_assert`) or `std::memcpy(&bits, &f, sizeof bits)` (not `constexpr`, works in every standard). Both compile to a single `movd eax, xmm0`.

### 7.6 Strict aliasing (code)

1. Checked on both compilers: `-O2` prints 1, `-O0` prints 0, `-O2 -fno-strict-aliasing` prints 0. At `-O2` the compiler assumes an `int*` and a `float*` never refer to the same object, so the store through `f` cannot change `*i`, and it returns the constant 1 without reloading (see 9.15). The program writes a `float` into an `int` object, so the reload is the only way to observe it, and the optimizer removed it.
2. [basic.lval]/11: an object may be accessed through a glvalue of its own type (cv-qualified or not), of the signed or unsigned type corresponding to it (`unsigned int` for an `int`), or of type `char`, `unsigned char` or `std::byte`. `signed char` is not in the C++ list. C's list includes every character type, `signed char` too (C17 6.5/7).
3. No: `float` and `uint32_t` are unrelated types, so the access is UB however you arrange the casts. Clang 21's TypeSanitizer (`-fsanitize=type`) detects it at run time: "TypeSanitizer: type-aliasing-violation" on this program (checked). GCC has no run-time checker. `-Wstrict-aliasing` catches only some direct cases.
4. See `load_u32_unaligned`: `memcpy` into a local `uint32_t`. Both compilers compile it to `mov eax, DWORD PTR [rdi]` (checked).

### 7.7 Enumerations

1. Checked with `static_assert` on x86-64 Linux:

   | Enum | `sizeof` | Underlying type |
   |---|---|---|
   | `Color` | 4 | `unsigned int` (GCC and Clang pick `unsigned int` when no enumerator is negative) |
   | `Side` | 1 | `char` (fixed) |
   | `Big` | 8 | `unsigned long` (needs more than 32 bits) |
   | `Plain` | 4 | `int` (a scoped enum without a fixed type is always `int`) |

   MSVC always uses `int` for an unscoped enum without a fixed type **(documented)**, so `Color` is `int` there, and `Big` gets truncated to `int` (MSVC warns) unless you write `enum Big : std::uint64_t`.
2. An unscoped enum without a fixed type has the range of values of the smallest bit-field that can hold all enumerators ([dcl.enum]/8): for `Color` (0 to 2) that is 2 bits, values 0 to 3. `static_cast<Color>(3)` is fine (no enumerator, but in range). `static_cast<Color>(7)` is UB since C++17 ([expr.static.cast]/10). `static_cast<Side>('X')` is fine: with a fixed underlying type every value of `char` is a valid `Side`. Clang rejects `constexpr Color c = static_cast<Color>(7);` ("must be initialized by a constant expression", "integer value 7 is outside the valid range of values [0, 3]"). GCC 15 accepts it silently (checked, a known GCC gap). At run time Clang's `-fsanitize=enum` (part of `undefined`) reports "load of value 7, which is not a valid value for type 'Color'" (checked). GCC has no equivalent check.
3. `Red + 1` is the `int` 1 (unscoped enums promote). `Side::Buy + 1` does not compile (scoped enums do not convert implicitly). `std::to_underlying(Side::Sell)` is the `char` `'S'` (checked with `-std=c++23`).
4. C17: enumerators have type `int`, the enum type is "compatible with `char`, a signed or an unsigned integer type" chosen by the implementation (GCC: `unsigned int` or `int`, 4 bytes, unless `-fshort-enums`), and `enum Color c = 7;` is allowed with no diagnostic (no range-of-values rule). C23 adds fixed underlying types with the same syntax as C++ (`enum Side : unsigned char { ... }`), which pin the size and the enumerator types, and allows enumerator values outside `int` range.

### 7.8 `volatile`

1. Incorrect. `volatile` gives no atomicity, no ordering between the volatile access and the non-volatile `payload` access (the compiler may move the `payload` store after the `ready` store, and on a weakly ordered CPU like Arm the hardware may too), and no happens-before between the threads. Two threads accessing `ready` and `payload` without synchronization is a data race, which is UB ([intro.races]/21). ThreadSanitizer reports "WARNING: ThreadSanitizer: data race" (both compilers, checked).
2. `std::atomic<bool> ready{false};`, the producer does `payload = 42; ready.store(true, std::memory_order_release);`, the consumer does `while (!ready.load(std::memory_order_acquire)) {}` and then reads `payload`. The release store and acquire load create the happens-before that makes `payload == 42` visible.
3. `volatile` makes each access to the object an observable side effect ([intro.execution]/7): the compiler must perform every volatile read and write the abstract machine performs, in order relative to other volatile accesses, and may not merge or remove them. Uses: memory-mapped I/O registers, a `volatile std::sig_atomic_t` flag written by a signal handler, locals modified between `setjmp` and `longjmp`, and benchmarks that must keep a load or store alive.
4. C++20 (P1152) deprecated `++` and `--` on volatile objects, compound assignment on volatile objects, volatile function parameters and return types, and volatile structured bindings, because `v += 1` looks atomic but is a separate read and write. GCC warns with `-Wvolatile`, Clang with `-Wdeprecated-volatile` (checked). C++23 (P2327) un-deprecated the bitwise compound assignments (`|=`, `&=`, `^=`), because embedded code uses them on device registers everywhere (checked: `gpio_out |= 1u << 5` gives no warning with `-std=c++23`).

### 7.9 `const` linkage and `restrict`

1. C++: links. A `const`-qualified variable at namespace scope that is not `inline`, not `extern` and not previously declared `extern` has internal linkage ([basic.link]/3.2), so each translation unit gets its own `kLineSize`. C: link error "multiple definition of `kLineSize`" (checked with `gcc` and `clang` in C17 mode), because in C a file-scope `const int` has external linkage, and with an initializer both files define it (GCC 10 and later default to `-fno-common`). In C, write `static const int`, or `extern const int` in the header with one definition. `inline constexpr int kLineSize = 64;` (C++17) gives one entity with external linkage shared by all translation units, so `&kLineSize` is the same everywhere and there is no per-TU copy.
2. `__restrict` promises the compiler that, for the lifetime of the pointer, the memory it accesses is not accessed through any other pointer. Checked with GCC 15 `-O3 -fopt-info-vec-optimized`: without it the loop is "versioned for vectorization because of possible aliasing", meaning a run-time check that `a` and `b` do not overlap selects between the vector loop and a scalar fallback. With `__restrict` the check and the fallback disappear. At `-O2` GCC vectorizes only the `__restrict` version (its `-O2` cost model does not allow versioning).

## Part 8: C++-specific type features

### 8.1 References to integers

Output: `1 2 0`. `const int& r = level;` cannot bind directly to a `uint8_t`, so it creates a temporary `int` copy (value 1), binds `r` to it, and extends its lifetime ([dcl.init.ref]/5). Later changes to `level` are invisible through `r`, and `&r != &level`. `int& r2 = level;` is ill-formed because a non-const lvalue reference cannot bind to a temporary. Real code: `void set_mask(const std::uint32_t& m)` called with a `uint64_t` field silently binds to a truncated copy, and a function that returns a `const T&` built that way returns a dangling reference.

### 8.2 `auto` and `decltype` with integer expressions

All checked with `static_assert` on LP64:

1. `int`.
2. `unsigned int`, value 4294967295.
3. `unsigned int` (value 1).
4. `char&` (parenthesized lvalue expression).
5. `char` (since C++17, `auto x{v}` with one element deduces `T`, N3922).
6. `std::initializer_list<char>`.
7. `std::uint8_t` (`std::max` returns `const uint8_t&` and `auto` drops the reference).
8. `std::size_t`, value 18446744073709551615 for an empty `v`.
9. `char&`.
10. `int`.
11. `std::int16_t&`.
12. `char` and `char&`.
13. `long` on LP64 (`long long` on LLP64).

`std::max(a, 3)` fails because template argument deduction deduces `T` from both arguments ([temp.deduct.call]) and gets `uint8_t` and `int`, a conflict. Fixes: `std::max<int>(a, 3)` (checked) or `std::max(a, std::uint8_t{3})`.

### 8.3 Brace initialization and narrowing

Checked on both compilers:

| Line | Result | Rule ([dcl.init.list]/7) |
|---|---|---|
| 1 `int i{3.0}` | Error | Floating to integer is always narrowing, even if exact |
| 2 `char ch{300}` | Error | Integer constant whose value does not fit |
| 3 `float big{1e40}` | Error | Constant out of the range of `float` |
| 4 `double d{2^53 + 1}` | Error | Integer to floating: narrowing unless the constant is exactly representable |
| 5 `float f{0.1}` | Compiles | `double` to `float` from a constant is allowed if the value is within range, even though it is not exact |
| 6 `double k{2^53}` | Compiles | Exactly representable |
| 7 `int j{'x'}` | Compiles | Widening |

`std::vector<int> v{10, 20}` uses the `initializer_list` constructor: two elements, 10 and 20. `std::vector<int> v(10, 20)`: ten elements, each 20.

### 8.4 `nullptr`, `NULL` and `0`

1. Output with GCC and Clang (checked): `int`, `long`, `ptr`, `long`, `ptr`, `int`.
   - `log(0)`: `0` is an `int`, exact match for `log(int)`.
   - `log(nullptr)`: `nullptr_t` converts only to pointer types.
   - `log(NULL)`: libstdc++ and glibc define `NULL` as `__null`, a GCC/Clang built-in null pointer constant whose type is an integer of pointer size, `long` on LP64. So it is an exact match for `log(long)`, with GCC's warning "passing NULL to non-pointer argument 1 of 'void log(long int)'" (`-Wconversion-null`).
   - MSVC **(documented)**: `NULL` is `0`, so `log(NULL)` calls `log(int)`. With only `log(long)` and `log(const char*)` it would be ambiguous. The same line picks a different overload on each platform, and never the pointer one.
2. A literal `0` is a null pointer constant ([conv.ptr]/1), but once it is passed through a template parameter `T`, `arg` is just a variable of type `int`, which is not a null pointer constant, so `log(arg)` can only pick `log(int)` (and with only the pointer overload, `forward_log(0)` would not compile). `nullptr` keeps its type `nullptr_t` through forwarding, which is why it was added.

### 8.5 `void*` and `malloc`

1. C++ has no implicit conversion from `void*` to `T*` ([conv.ptr]/2 only goes the other way), so it needs `static_cast<int*>` (checked: both compilers reject the original and accept the cast). C converts `void*` to any object pointer type implicitly (C17 6.3.2.3/1), and idiomatic C does not cast `malloc`.
2. Since C++20 yes: `malloc` implicitly creates objects of implicit-lifetime types (like `int` and arrays of `int`) in the storage it returns, if that gives the program defined behavior ([intro.object]/10, [c.malloc]/4, P0593). Before C++20, writing `p[0] = 1` accessed an `int` object that was never created, technically UB, although every compiler compiled it as intended. P0593 was applied as a defect report, so compilers treat it this way in all modes.

### 8.6 `<type_traits>` for integers (code)

All checked with `static_assert`:

1. `is_integral_v`: `bool` true, `char8_t` true, `wchar_t` true, `std::byte` false (it is an enum), `Color` false (an enum).
2. `make_unsigned_t`: `char` gives `unsigned char`, `int8_t` gives `unsigned char`, `long` gives `unsigned long`, `Color` gives `unsigned int` (the unsigned integer type with the same size as the enum, [meta.trans.sign]), `const int` gives `const unsigned`. `make_unsigned_t<bool>` is ill-formed (checked).
3. `signed char`.
4. `<int, unsigned>` gives `unsigned`, `<long, unsigned>` gives `long` (LP64), `<uint8_t, uint8_t>` gives `uint8_t`, `<uint8_t, int8_t>` gives `int`, `<int64_t, uint64_t>` gives `uint64_t`, `<float, int64_t>` gives `float`. `common_type` is the decayed type of `true ? declval<T>() : declval<U>()` ([meta.trans.other]). The conditional operator with two operands of the same type yields that type without promotion ([expr.cond]/4, /7), while `uint8_t + uint8_t` applies the usual arithmetic conversions, which promote. With different types, the conditional operator applies them too, hence `int`.
5. See `magnitude` in `int_types.hpp`: convert to `U = make_unsigned_t<T>` first (modular, defined), then negate in `U`. For 8- and 16-bit `U`, `U{0} - u` promotes to `int` (so `0 - 128 == -128`), and the result must be cast back to `U` to get 128.

### 8.7 `<bit>`

1. Checked with `static_assert`: `popcount(0xF0F0u)` 8, `countl_zero(1u)` 31, `countl_zero(0u)` 32, `bit_width(4096u)` 13, `bit_width(0u)` 0, `bit_ceil(4097u)` 8192, `bit_floor(4097u)` 4096, `bit_ceil(0u)` 1, `rotl(0x80000001u, 1)` 3, `rotl(0x80000001u, -1)` `0xC0000000` (a negative count rotates right), `byteswap(0x12345678u)` `0x78563412`.
2. The `<bit>` functions are constrained to unsigned integer types ([bit.count]: "T is an unsigned integer type"), because counting bits of a negative number depends on its width and representation in ways the committee did not want to bake in. Both compilers reject `std::popcount(-1)` (checked). Write `std::popcount(static_cast<unsigned>(x))`.
3. `__builtin_clz(0)` is undefined (GCC's documentation: "if x is 0, the result is undefined"). UBSan reports "passing zero to __builtin_clz(), which is not a valid argument" (both compilers, checked). Without `-mlzcnt`, `31 - __builtin_clz(mask)` compiles to a single `bsr eax, edi` (checked), and `bsr` with a zero source sets ZF and leaves the destination unchanged on real hardware (AMD documents this, Intel documents the destination as undefined), so you get a stale register. With `-mlzcnt` it compiles to `lzcnt` (checked), which returns 32 for 0, so `31 - 32 == -1`. `std::countl_zero(0u)` is defined to return 32, and GCC adds a `test` and `cmove` around `bsr` to guarantee it (Clang preloads 63 into the destination and relies on `bsr` leaving it unchanged). Check `mask != 0` first, or use `std::countl_zero` and handle 32.
4. With `if constexpr` on `std::endian::native`:

   ```cpp
   std::uint32_t to_big_endian(std::uint32_t x) {
       if constexpr (std::endian::native == std::endian::little) return std::byteswap(x);
       else return x;
   }
   ```
   It compiles to `mov eax, edi` and `bswap eax` on both compilers (checked, `-std=c++23`). Mixed-endian platforms (where `native` is neither `big` nor `little`) are left out, which is fine for every current CPU.

## Part 9: x86-64 assembly

The functions are in `int_types_asm.S` on this branch and pass `test_int_types_asm.cpp` (built with GCC and Clang, also under ASan and UBSan). The answers to the questions follow.

### 9.1 Partial register writes

Checked by assembling the sequences and returning `rax` to C++:

1. `0x0000000000000001`: a 32-bit write zeroes bits 32 to 63.
2. `0xFFFFFFFFFFFF0001`: a 16-bit write merges into the old value.
3. `0xFFFFFFFFFFFFFF00`: an 8-bit write merges.
4. `0x00000000000000FF`: `movzx eax, al` writes all of `eax`, which zeroes the top.
5. `0xFFFFFFFFFFFFFFFF`: `movsxd` sign-extends `0xFFFFFFFF` (-1).

AMD64 made 32-bit writes zero-extend so that a 32-bit result never depends on the old upper half of the register, so register renaming needs no merge (and the very common 32-bit operations stay dependency-free). 8- and 16-bit writes kept the old merge semantics for compatibility with existing 16/32-bit code. On modern cores a merge creates a dependency on the old value of the full register (the write becomes a read-modify-write), which can serialize otherwise independent instructions. Some Intel cores (Sandy Bridge to Haswell) insert a merge uop when the full register is later read. Compilers avoid partial writes (`movzx` to load bytes, `xor eax, eax` before `setcc`).

### 9.2 Sign and zero extension (code)

- `asm_widen_i8`: `movsx rax, dil`.
- `asm_widen_u8`: `movzx eax, dil` (the 32-bit destination zero-extends the rest, and it is one byte shorter than `movzx rax, dil`).
- `asm_widen_u32`: `mov eax, edi` (one 32-bit move zero-extends).

The System V psABI does not say that the caller extends `char` or `short` arguments, so the bits above `dil` are unspecified (it only promises that a `bool`'s bits 1 to 7 are zero). Clang assumes the caller has extended 8- and 16-bit arguments to 32 bits (and its callers do), GCC does not assume it as a callee. Mixing the two can break hand-written code, so always extend from the argument's real width. The tests pass values such as `0x123456789ABCDE80` (for the `int8_t` -128) through the thunks in `test_dirty_args.S` to enforce it.

### 9.3 Signed and unsigned compare (code)

```asm
asm_less_i32:
        cmp     edi, esi
        setl    al              # SF != OF
        ret
asm_less_u32:
        cmp     edi, esi
        setb    al              # CF = 1
        ret
```

1. `cmp` computes `edi - esi` and sets all of CF, ZF, SF, OF, PF and AF. `setl` reads `SF != OF` (signed less), `setb` reads `CF == 1` (a borrow, unsigned less).
2. `setb` (checked for both compilers): the usual arithmetic conversions turn `a < b` with `int` and `unsigned` into an `unsigned` comparison (4.4), and the machine code just reflects that. `std::cmp_less(a, b)` compiles to a check of `a`'s sign bit OR'ed with the unsigned compare: GCC `shr edx, 31`, `cmp edi, esi`, `setb al`, `or eax, edx`, and Clang `test edi, edi`, `sets cl`, `cmp`, `setb al`, `or al, cl` (checked).

### 9.4 Overflow and carry (code)

`add edi, esi`, `mov [rdx], edi`, `seto al` for `int32_t` and `add rdi, rsi`, `mov [rdx], rdi`, `setc al` for `uint64_t`. `mov` does not change flags, so the store can go between the `add` and the `setcc`.

1. Checked with `pushfq` after the `add`:
   - `0x7FFFFFFFFFFFFFFF + 1`: OF=1, CF=0 (signed overflow, no unsigned carry).
   - `0xFFFFFFFFFFFFFFFF + 1`: CF=1, OF=0 (-1 + 1 = 0 is fine signed, but carries out unsigned).
   - `0x8000000000000000 + 0x8000000000000000`: CF=1 and OF=1 (two negatives give 0).
2. Exactly the code above: GCC and Clang both emit `add`, `seto` for `int` and `add`, `setc` (Clang spells it `setb`) for `uint64_t` (checked). That is why the builtins are the cheapest way to check (3.9).

### 9.5 Shifts and rotates (code)

`mov rax, rdi`, `mov ecx, esi`, `sar rax, cl` and the same with `rol`.

1. Variable-count shifts and rotates take their count only in `cl` (an encoding limitation from the 8086, BMI2's `sarx`/`shlx`/`shrx` take any register). The CPU masks the count to 6 bits for 64-bit operands and to 5 bits for all smaller operand sizes, so a 64-bit shift by 64 shifts by 0, and an 8-bit `shl` by 9 shifts by 9 (giving 0), not by 1 (checked). The masking is why `x << 64` in C++ "returns x" on x86 and why the standard cannot define it portably (3.4).
2. `sar` for signed `x >> n` (arithmetic, copies the sign bit), `shr` for unsigned (logical). `sar` rounds toward negative infinity: `-7 >> 1 == -4` (tested), which matches C++20's definition of `>>` as floor division by 2^n, and differs from `/`, which truncates (`-7 / 2 == -3`).
3. `std::rotl(x, n)` compiles to `rol rax, cl` on both compilers. So does the hand-written `(x << (n & 63)) | (x >> (-n & 63))` (checked), because compilers recognize the rotate idiom. The masking makes the idiom UB-free for every `n` including 0.

### 9.6 Division (code)

```asm
asm_divmod_i64:
        mov     r8, rdx         # rdx is about to be overwritten
        mov     rax, rdi
        cqo
        idiv    rsi
        mov     [r8], rdx
        ret
```

The unsigned version uses `xor edx, edx` and `div`.

1. `idiv r64` divides the 128-bit `rdx:rax` by the operand. `cqo` sign-extends `rax` into `rdx` (all zeros or all ones), `xor edx, edx` zeroes it for unsigned division. Forgetting it divides by whatever was in `rdx` (here, the `rem` pointer) as the high half, which gives a wrong answer or, more often, #DE because the quotient does not fit in 64 bits.
2. `INT64_MIN / -1` = 2^63 does not fit in a signed 64-bit quotient, so `idiv` raises the divide-error exception #DE, the same as division by zero. Linux delivers SIGFPE (FPE_INTDIV), and the default action kills the process. The C++ rule ([expr.mul]/4, 3.6) makes the operation UB, which lets compilers emit a bare `idiv` with no check. The test checks that the process dies (under ASan, the sanitizer intercepts SIGFPE and exits with an error instead).
3. **(documented: uops.info and Agner Fog's tables, not measured here)** 64-bit `idiv` on Skylake has a latency of roughly 40 to 90 cycles, depending on the operands. Ice Lake and Golden Cove brought it down to roughly 15 cycles, and Zen 4 is in the same 10 to 20 cycle range. A multiply is 3 cycles with a throughput of 1 per cycle, so a constant divisor is always turned into a multiply by a magic reciprocal and shifts (9.14).

### 9.7 Widening multiply (code)

`mov rax, rdi`, `mul rsi`, `mov rax, rdx`.

1. One-operand `mul r64` (unsigned) and `imul r64` (signed) write the full 128-bit product to `rdx:rax`. Two- and three-operand `imul` keep only the low 64 bits, which are the same for signed and unsigned, so there is no unsigned two-operand form. BMI2's `mulx` gives the unsigned high half without touching flags and with free choice of destinations.
2. `return static_cast<std::uint64_t>((static_cast<unsigned __int128>(a) * b) >> 64);` compiles to the same three instructions (checked). Uses: division by a constant (9.14) and Lemire's fast range reduction `(hash * n) >> 64` (a uniform index in [0, n) without `%`), 64-bit multiplicative hashing and fixed-point arithmetic (Q64), 128-bit products in big-integer and modular arithmetic (Montgomery multiplication), random number generators (wyrand, PCG).

### 9.8 Branchless code (code)

```asm
asm_sat_add_i32:
        mov     ecx, edi
        sar     ecx, 31             # 0 if a >= 0, -1 if a < 0
        xor     ecx, 0x7FFFFFFF     # INT32_MAX or INT32_MIN
        mov     eax, edi
        add     eax, esi            # sets OF
        cmovo   eax, ecx
        ret
```

1. Signed addition can only overflow when both operands have the same sign (otherwise the result lies between them). So if it overflowed, `a` and `b` share a sign, and that sign is the direction of the overflow: both positive saturates to `INT32_MAX`, both negative to `INT32_MIN`. The bound is computed before the `add`, because `sar` and `xor` would clobber OF.
2. With `cmov`: `mov rax, rdi`, `neg rax`, `cmovs rax, rdi` (after `neg`, SF=1 means `-x` is negative, so `x` was positive and is the answer). With masks: `mov rax, rdi`, `sar rax, 63` (mask m = 0 or -1), `xor rdi, rax`, `sub rdi, rax`, `mov rax, rdi` (`(x ^ m) - m` is `x` for m = 0 and `~x + 1 = -x` for m = -1). Both return `0x8000000000000000` for `INT64_MIN` (checked for the `sar` version in assembly, and the `cmov` version passes the test): -2^63 wraps to itself, which read as `uint64_t` is 2^63, the correct magnitude.
3. When the branch is predictable. A `cmov` creates a data dependency on both inputs and the flags, so the result is not available until both values are computed, while a correctly predicted branch lets execution continue speculatively with one value. For data that is almost always in range (saturation that rarely triggers), a branch can be faster. For random data (about 50% taken), `cmov` avoids a mispredict penalty of 15 to 20 cycles.

### 9.9 Floating point (code)

`cvttsd2si rax, xmm0`, then `pxor xmm0, xmm0` and `cvtsi2sd xmm0, rdi`, then `ucomisd xmm0, xmm1` with `setp al` (unordered), and for equality `sete al`, `setnp cl`, `and al, cl`.

1. All three give `0x8000000000000000` (-2^63), the "integer indefinite" value, for NaN, 1e19 and -1e19 (tested). The instruction raises the invalid-operation flag, which is masked by default. This is where the run-time values in 6.9 come from, and since the compiler may also fold the conversion at compile time to something else, the C++ result is UB rather than "whatever the instruction does".
2. `cvtsi2sd` writes only the low 64 bits of `xmm0` and keeps the upper bits, so it has a false dependency on the previous value of `xmm0` (the last instruction that wrote it, possibly a long-latency one). `pxor xmm0, xmm0` is a zeroing idiom that the renamer handles without executing it and that breaks the dependency. GCC emits it, Clang 21 at default tuning does not here (9.15, checked).
3. `ucomisd a, b` (checked with `pushfq`): less sets CF=1, equal sets ZF=1, greater clears all three, unordered sets ZF=PF=CF=1. So `sete` alone would say NaN == NaN. Equality needs ZF=1 and PF=0. GCC's `a == b` is `ucomisd xmm0, xmm1`, `mov edx, 0`, `setnp al`, `cmovne eax, edx`, and Clang's is `cmpeqsd xmm0, xmm1`, `movq rax, xmm0`, `and eax, 1` (both checked). `ucomisd` raises the invalid-operation exception only for signaling NaNs, `comisd` for any NaN, which matches IEEE's quiet `==` and signaling `<`. GCC uses `ucomisd` for `==` and `!=`, and `comisd` for `<`, `<=`, `>`, `>=`, because `-ftrapping-math` is on by default (the `comisd` in `to_u64` in 9.15 is an example).

### 9.10 Windows x64 calling convention (code) [Windows x64 / MSVC]

```asm
asm_win_sum5:
        lea     rax, [rcx+rdx]
        add     rax, r8
        add     rax, r9
        add     rax, QWORD PTR [rsp+40]
        ret
```

Verified by calling it from GCC on Linux through `__attribute__((ms_abi))`, which makes GCC use the Microsoft convention for the call. Points 2 to 4 are **(documented: Microsoft "x64 calling convention" and "x64 software conventions")**.

1. `a` in `rcx`, `b` in `rdx`, `c` in `r8`, `d` in `r9`. At the first instruction `[rsp]` is the return address, `[rsp+8]` to `[rsp+39]` is the 32-byte shadow space, and `e` is at `[rsp+40]`.
2. The caller always reserves 32 bytes directly above the return address, even for functions with fewer than four arguments. The callee owns it and may store `rcx`, `rdx`, `r8` and `r9` there ("home" them), which debug builds and variadic functions do, so that all arguments form one contiguous array on the stack.
3. Callee-saved on Windows x64: `rbx`, `rbp`, `rdi`, `rsi`, `rsp`, `r12` to `r15`, and `xmm6` to `xmm15`. In System V `rdi` and `rsi` are argument registers and caller-saved, and all `xmm` registers are caller-saved. A Windows function that uses `xmm6` must save its 128 bits and restore them, and describe that in its unwind data.
4. A non-leaf function must keep `rsp` 16-byte aligned at each `call` (at entry `rsp` is 8 mod 16 because of the return address), reserve at least 32 bytes of shadow space for its callees plus room for any stack arguments, use a prolog and epilog in the restricted forms the unwinder understands, and have unwind information (`.pdata`/`.xdata`, or `.seh_*` directives in GAS). A leaf function that does not touch the stack or nonvolatile registers, like this one, needs none of that.

### 9.11 Reading: `x + 1 < x`

`will_wrap`: `x + 1 < x` can only be true if `x + 1` overflows, which is UB, so both compilers fold it to `false` (`xor eax, eax`). `will_wrap_u`: unsigned wraps, and `x + 1 < x` is true exactly when `x + 1` wraps to 0, which is when `x == UINT_MAX`. The compilers simplify the comparison to `x == -1` (`cmp edi, -1` / `sete al`), which needs no addition at all.

### 9.12 Reading: induction-variable widening

1. `window_sum_i`: `rax` is the pointer `&x[off + i]`, `rsi` the end pointer `&x[off + n]`, `rdx` the sum `s`, `rcx` the loaded element (sign-extended to 64 bits for the `long` sum). `window_sum_u`: `esi` is `off + i` (a 32-bit value), `edx` is `off + n` (the 32-bit end value), `rax` is `s`, and `ecx`/`rcx` is the zero-extended index and then the loaded element.
2. Before the loop: `movsxd rsi, esi` and `movsxd rdx, edx`, then `lea rax, [rdi+rsi*4]`. It sign-extended `off` and `n` once and computed 64-bit start and end pointers. That is only valid if `off + i` never overflows, because then `(long)(off + i) == (long)off + i`, so the address is a simple 64-bit induction variable.
3. In `window_sum_u` the 32-bit value `off + i` can wrap modulo 2^32, so the address is `x + zext(off + i)`, and `zext(a + b) != zext(a) + b` across a wrap. The compiler must compute the 32-bit sum (`add esi, 1`) and zero-extend it (`mov ecx, esi`) every iteration. No pointer induction variable is possible.
4. Clang vectorizes only when the elements are contiguous, which holds for the `unsigned` loop only if `off + i` does not wrap for any `i < n`. It computes `n - 1` (`lea rax, [rcx - 1]`), checks `off + (n - 1)` for a 32-bit carry (`add edx, eax`, `setb dl`) and that `n - 1` fits in 32 bits (`shr rax, 32`, `setne al`), and takes the scalar loop if either fails. The `int` version needs no check because overflow is assumed impossible.

### 9.13 Reading: `uint16_t * uint16_t` into a `uint64_t`

1. `a * b` is an `int` multiplication (4.3), and converting a (possibly negative) `int` to `uint64_t` is defined as modulo 2^64, which for a negative value means sign extension ([conv.integral]). GCC implements the conversion literally with `movsxd`.
2. Checked: GCC returns 18446744073709420545 (`0xFFFFFFFFFFFE0001`: the 32-bit product `0xFFFE0001` read as a negative `int` and sign-extended). Clang returns 4294836225. The source has UB for these inputs (65535 × 65535 overflows `int`), so neither is "right". Clang's answer is the one the programmer meant, by luck.
3. Clang reasons that the product of two values in [0, 65535] cannot be negative unless it overflowed, and overflow is UB, so the `int` is non-negative, sign extension equals zero extension, and a 64-bit multiply of the zero-extended inputs gives the same result for every defined input. `mov ecx, edi` (zero-extending from 32 bits) instead of `movzx ecx, di` relies on Clang's ABI assumption from 9.2 that callers have already zero-extended 16-bit arguments to 32 bits. That is not a bug in Clang's world, where callers do extend, but the psABI text does not require it, which is exactly why the tests in this problem pass garbage upper bits to the assembly functions.

### 9.14 Reading: division by constants

1. 1717986919 = ⌈2^34 / 10⌉ (2^34 / 10 = 1717986918.4) and 3435973837 = ⌈2^35 / 10⌉ (3435973836.8). For a 32-bit `x`, `(x × M) >> 34` equals `⌊x / 10⌋` for every `x` in range, because the error of the rounded-up reciprocal (less than 1 / 2^34 per unit of `x`) never reaches the next integer. The unsigned case needs one more bit of precision, hence 35 (Granlund and Montgomery, "Division by Invariant Integers using Multiplication", 1994, and Hacker's Delight chapter 10).
2. The multiply-and-shift computes `⌊x / 10⌋`, but C++ division truncates toward zero (3.6). For negative `x` the floor is one less than the truncated result whenever the division is not exact. `sar edi, 31` gives -1 for negative `x` (0 otherwise), and `sub eax, edi` adds 1 back. Clang's `shr rcx, 63` / `add` does the same with the sign bit of the 64-bit product. In `div4`, an arithmetic shift is a floor division, so for negative `x` it first adds 3 (divisor - 1) to turn floor into truncation: `lea eax, [rdi+3]`, `cmovns eax, edi` picks `x` itself for non-negative `x`. `mod8` uses the same bias (7 for negative `x`): `((x + bias) & 7) - bias`.
3. `unsigned x / 4` is `shr eax, 2` and `x % 8` is `and eax, 7`: one instruction each. Signed division by a power of two costs 3 to 6 instructions because of truncation toward zero. For hash-table buckets and ring-buffer indices use unsigned types (or mask with `&` explicitly), and the code is both faster and free of the negative-index bug from 3.6.

### 9.15 Reading: conversions and aliasing

1. `0x43E0000000000000` is 2^63 as a double (exponent 1023 + 63 = 1086 = `0x43E`, fraction 0). Below 2^63 the value fits in `int64_t`, so plain `cvttsd2si` works. At or above 2^63, it subtracts 2^63 (exact), converts, and adds 2^63 back by flipping bit 63 (`btc rax, 63`). Clang does both conversions and selects with a mask instead of a branch. SSE2 only has signed conversions (`cvttsd2si` to a 32- or 64-bit signed integer), and an unsigned version (`vcvttsd2usi`) arrived with AVX-512F.
2. Strict aliasing (7.6): the store through `float* f` cannot modify an `int` object, so after `*i = 1` the compiler knows `*i` is still 1 and returns the constant. To make it reload, the source must give it a reason to think the store could alias: pass both as the same type (or one as `char*` / `unsigned char*` / `std::byte*`), compile with `-fno-strict-aliasing`, or (the right fix for type punning) do the float write and int read through `std::memcpy` or `std::bit_cast` on separate objects.
