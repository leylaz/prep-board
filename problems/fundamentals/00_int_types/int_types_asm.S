// Part 9: x86-64 assembly, GAS with Intel syntax. Prototypes and questions are in int_types_asm.h.
// Every function is a stub that returns 0 (or 0.0) until you write it.
// System V AMD64 ABI: args in rdi, rsi, rdx, rcx, r8, r9 (xmm0-xmm7 for doubles), return in rax / xmm0.
// Caller-saved: rax, rcx, rdx, rsi, rdi, r8-r11, xmm0-xmm15. Callee-saved: rbx, rbp, r12-r15.

        .intel_syntax noprefix
        .text

#define FUNC(name) .globl name; .type name, @function; .p2align 4; name:
#define END(name) .size name, .-name

// ---- 9.2 sign and zero extension -------------------------------------------
FUNC(asm_widen_i8)
        xor     eax, eax
        ret
END(asm_widen_i8)

FUNC(asm_widen_u8)
        xor     eax, eax
        ret
END(asm_widen_u8)

FUNC(asm_widen_u32)
        xor     eax, eax
        ret
END(asm_widen_u32)

// ---- 9.3 signed vs unsigned compare ----------------------------------------
FUNC(asm_less_i32)
        xor     eax, eax
        ret
END(asm_less_i32)

FUNC(asm_less_u32)
        xor     eax, eax
        ret
END(asm_less_u32)

// ---- 9.4 overflow and carry ------------------------------------------------
FUNC(asm_checked_add_i32)
        xor     eax, eax
        ret
END(asm_checked_add_i32)

FUNC(asm_checked_add_u64)
        xor     eax, eax
        ret
END(asm_checked_add_u64)

// ---- 9.5 shifts and rotates ------------------------------------------------
FUNC(asm_sar_i64)
        xor     eax, eax
        ret
END(asm_sar_i64)

FUNC(asm_rotl_u64)
        xor     eax, eax
        ret
END(asm_rotl_u64)

// ---- 9.6 division ----------------------------------------------------------
FUNC(asm_divmod_i64)
        xor     eax, eax
        ret
END(asm_divmod_i64)

FUNC(asm_divmod_u64)
        xor     eax, eax
        ret
END(asm_divmod_u64)

// ---- 9.7 widening multiply -------------------------------------------------
FUNC(asm_mulhi_u64)
        xor     eax, eax
        ret
END(asm_mulhi_u64)

// ---- 9.8 branchless --------------------------------------------------------
FUNC(asm_sat_add_i32)
        xor     eax, eax
        ret
END(asm_sat_add_i32)

FUNC(asm_abs_u64)
        xor     eax, eax
        ret
END(asm_abs_u64)

// ---- 9.9 floating point ----------------------------------------------------
FUNC(asm_f64_to_i64_trunc)
        xor     eax, eax
        ret
END(asm_f64_to_i64_trunc)

FUNC(asm_i64_to_f64)
        pxor    xmm0, xmm0
        ret
END(asm_i64_to_f64)

FUNC(asm_f64_unordered)
        xor     eax, eax
        ret
END(asm_f64_unordered)

FUNC(asm_f64_equal)
        xor     eax, eax
        ret
END(asm_f64_equal)

// ---- 9.10 Microsoft x64 ABI ------------------------------------------------
FUNC(asm_win_sum5)
        xor     eax, eax
        ret
END(asm_win_sum5)

        .section .note.GNU-stack,"",@progbits
