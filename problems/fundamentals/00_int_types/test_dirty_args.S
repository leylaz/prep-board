// Test helpers (not part of the exercise). The ABI does not promise that the upper bits of a
// register holding an 8-, 16- or 32-bit argument are zero or sign-extended. These thunks are
// declared in the test with 64-bit parameters, so the test can pass garbage in those upper
// bits, and then tail-call your function unchanged.

        .intel_syntax noprefix
        .text

#define THUNK(name, target) .globl name; .type name, @function; name: jmp target; .size name, .-name

THUNK(dirty_widen_i8, asm_widen_i8)
THUNK(dirty_widen_u8, asm_widen_u8)
THUNK(dirty_widen_u32, asm_widen_u32)
THUNK(dirty_less_i32, asm_less_i32)
THUNK(dirty_less_u32, asm_less_u32)
THUNK(dirty_sat_add_i32, asm_sat_add_i32)
THUNK(dirty_checked_add_i32, asm_checked_add_i32)

        .section .note.GNU-stack,"",@progbits
