
#define AMD64_RAX 0
#define AMD64_RCX 1
#define AMD64_RDX 2
#define AMD64_RBX 3
#define AMD64_RSP 4
#define AMD64_RBP 5
#define AMD64_RSI 6
#define AMD64_RDI 7
#define AMD64_Rxx(idx) ((u8)(idx))

#define AMD64_XMM(idx) ((u8)(idx))

#define UNDEFINED_BITS ((u64)0xFAFAFAFAFAFAFAFA)

typedef struct {
    // can only be an int register
    u8 base_register;
    i32 offset;
} AMD64Memory;

typedef struct {
    b8 is_float;
    u8 idx;
} AMD64Register;

typedef enum {
    CallConvLoc_None,
    CallConvLoc_Register,
    CallConvLoc_Memory,
} CallConvLocType;

typedef struct {
    u8 size_bytes;
    u8 align_bytes;
    CallConvLocType type;
    union {
        u32 memory_offset;
        AMD64Register register_info;
    };
} CallConvLoc;

typedef struct {
    u32 stack_used;
    CallConvLoc ret;
    CallConvLoc *args;
} CallConvAssignResult;

internal InstStream
codegen_fn(Arena *arena, TypePool *type_pool, ConstantPool *constant_pool, FnTable *fn_table,
           FnId fn_id, Tir tir, TirBlock body);
