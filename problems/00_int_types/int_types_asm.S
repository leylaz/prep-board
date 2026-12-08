// Part 9: x86-64 assembly, GAS with Intel syntax. Prototypes and questions are in int_types_asm.h.
// System V AMD64 ABI: args in rdi, rsi, rdx, rcx, r8, r9 (xmm0-xmm7 for doubles), return in rax / xmm0.
// Caller-saved: rax, rcx, rdx, rsi, rdi, r8-r11, xmm0-xmm15. Callee-saved: rbx, rbp, r12-r15.

        .intel_syntax noprefix
        .text

#define FUNC(name) .globl name; .type name, @function; .p2align 4; name:
#define END(name) .size name, .-name

// ---- 9.2 sign and zero extension -------------------------------------------
// Only dil is the argument: bits 8-63 of rdi are not guaranteed by the ABI.
FUNC(asm_widen_i8)
        movsx   rax, dil                // copy bit 7 into bits 8-63
        ret
END(asm_widen_i8)

FUNC(asm_widen_u8)
        movzx   eax, dil                // bits 8-31 zeroed, and the 32-bit write zeroes 32-63
        ret
END(asm_widen_u8)

FUNC(asm_widen_u32)
        mov     eax, edi                // any 32-bit write zero-extends into rax
        ret
END(asm_widen_u32)

// ---- 9.3 signed vs unsigned compare ----------------------------------------
// The same cmp sets all flags. The condition code picks the interpretation.
FUNC(asm_less_i32)
        cmp     edi, esi
        setl    al                      // SF != OF
        ret
END(asm_less_i32)

FUNC(asm_less_u32)
        cmp     edi, esi
        setb    al                      // CF = 1 (borrow)
        ret
END(asm_less_u32)

// ---- 9.4 overflow and carry ------------------------------------------------
FUNC(asm_checked_add_i32)
        add     edi, esi                // OF: signed overflow of the 32-bit add
        mov     DWORD PTR [rdx], edi    // mov does not touch flags
        seto    al
        ret
END(asm_checked_add_i32)

FUNC(asm_checked_add_u64)
        add     rdi, rsi                // CF: carry out of bit 63
        mov     QWORD PTR [rdx], rdi
        setc    al
        ret
END(asm_checked_add_u64)

// ---- 9.5 shifts and rotates ------------------------------------------------
// A variable count must be in cl. The CPU masks it to 6 bits for 64-bit operands.
FUNC(asm_sar_i64)
        mov     rax, rdi
        mov     ecx, esi
        sar     rax, cl
        ret
END(asm_sar_i64)

FUNC(asm_rotl_u64)
        mov     rax, rdi
        mov     ecx, esi
        rol     rax, cl
        ret
END(asm_rotl_u64)

// ---- 9.6 division ----------------------------------------------------------
// idiv/div divide rdx:rax by the operand: quotient to rax, remainder to rdx.
// rdx holds the third argument, so save the pointer first.
FUNC(asm_divmod_i64)
        mov     r8, rdx
        mov     rax, rdi
        cqo                             // rdx = sign of rax (all 0s or all 1s)
        idiv    rsi                     // #DE if rsi == 0 or the quotient does not fit
        mov     QWORD PTR [r8], rdx
        ret
END(asm_divmod_i64)

FUNC(asm_divmod_u64)
        mov     r8, rdx
        mov     rax, rdi
        xor     edx, edx                // high half of the dividend is 0
        div     rsi
        mov     QWORD PTR [r8], rdx
        ret
END(asm_divmod_u64)

// ---- 9.7 widening multiply -------------------------------------------------
FUNC(asm_mulhi_u64)
        mov     rax, rdi
        mul     rsi                     // rdx:rax = rax * rsi, unsigned 128-bit
        mov     rax, rdx
        ret
END(asm_mulhi_u64)

// ---- 9.8 branchless --------------------------------------------------------
// Overflow needs a and b with the same sign, so the saturation bound follows a's sign:
// a >= 0 -> INT32_MAX, a < 0 -> INT32_MIN. Compute it first, because sar and xor change OF.
FUNC(asm_sat_add_i32)
        mov     ecx, edi
        sar     ecx, 31                 // 0 or -1
        xor     ecx, 0x7FFFFFFF         // 0x7FFFFFFF or 0x80000000
        mov     eax, edi
        add     eax, esi
        cmovo   eax, ecx
        ret
END(asm_sat_add_i32)

// |x| = x < 0 ? -x : x. neg sets SF from the negated value.
// For INT64_MIN, neg leaves 0x8000000000000000 with SF=1, cmovs picks rdi, which is the same
// bit pattern: 2^63 as an unsigned result, which is correct.
FUNC(asm_abs_u64)
        mov     rax, rdi
        neg     rax
        cmovs   rax, rdi
        ret
END(asm_abs_u64)

// ---- 9.9 floating point ----------------------------------------------------
FUNC(asm_f64_to_i64_trunc)
        cvttsd2si rax, xmm0             // out of range or NaN: 0x8000000000000000
        ret
END(asm_f64_to_i64_trunc)

FUNC(asm_i64_to_f64)
        pxor    xmm0, xmm0              // break the false dependency on xmm0's old upper bits
        cvtsi2sd xmm0, rdi
        ret
END(asm_i64_to_f64)

// ucomisd: unordered -> ZF=PF=CF=1, less -> CF=1, equal -> ZF=1, greater -> all 0.
FUNC(asm_f64_unordered)
        ucomisd xmm0, xmm1
        setp    al
        ret
END(asm_f64_unordered)

FUNC(asm_f64_equal)
        ucomisd xmm0, xmm1
        sete    al                      // ZF=1 for equal, but also for unordered
        setnp   cl                      // so also require PF=0
        and     al, cl
        ret
END(asm_f64_equal)

// ---- 9.10 Microsoft x64 ABI ------------------------------------------------
// Args 1-4 in rcx, rdx, r8, r9. The caller reserves 32 bytes of shadow space above the return
// address, so at entry: [rsp] = return address, [rsp+8..rsp+39] = shadow space, [rsp+40] = arg 5.
FUNC(asm_win_sum5)
        lea     rax, [rcx+rdx]
        add     rax, r8
        add     rax, r9
        add     rax, QWORD PTR [rsp+40]
        ret
END(asm_win_sum5)

        .section .note.GNU-stack,"",@progbits
