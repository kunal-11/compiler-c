#define TIR_NULL ((TirInstId){.id = 0})

typedef struct {
    u32 id;
} TirInstId;

// this may refer to a constant id or another TIR instruction
// TIR_REF_BIT == 0 means TirInstId otherwise ConstantId with the bit masked
typedef struct {
    u32 id;
} TirRefId;

#define TIR_REF_NULL ((TirRefId){.id = 0})
#define TIR_REF_BIT (((u32)1) << 31)

typedef struct {
    u32 id;
} TirExtraId;

typedef enum {
    Tir_FnArg,
    Tir_Ret,

    Tir_Alloc,
    Tir_Store,
    Tir_Load,

    Tir_Add,
    Tir_Subtract,
    Tir_Mul,
    Tir_Div,
    Tir_Mod,
} TirType;

typedef struct {
    TirExtraId first;
    u32 count;
} TirBlock;

typedef struct {
    TirRefId lhs;
    TirRefId rhs;
} TirBinOp;

typedef struct {
    u32 pos;
    TirType type;

    TypeId eval_type;
    union {
        b32 bool_lit;
        u64 num_lit;

        u32 fn_arg_idx;

        TypeId alloc_type;
        TirBinOp store;
        TirRefId load_addr;

        TirBinOp bin_op;
        TirRefId ret_value;
    };
} TirInst;

typedef struct {
    TirInst *insts;
    u32 inst_count;

    u32 *extras;
    u32 extra_count;
} Tir;

internal TirInst
tir_get_inst(Tir *tir, TirInstId inst_id);

internal TirInstId
tir_get_block_inst(Tir *tir, TirBlock block, u32 idx);

internal b32
tir_ref_check_constant(TirRefId id);

internal TirRefId
tir_ref_from_constant(ConstantId id);

internal TirRefId
tir_ref_from_inst(TirInstId id);

internal ConstantId
tir_ref_to_constant(TirRefId id);

internal TirInstId
tir_ref_to_inst(TirRefId id);

// Symbol Table
typedef enum {
    ObjSection_Null,
    ObjSection_Text,
} ObjSectionId;

typedef struct {
    u32 id;
} SymbolId;

#define SYMBOL_NULL ((SymbolId){.id = 0})
typedef enum {
    SymbolType_Fn,
} SymbolType;

typedef struct {
    u8 *bytes;
    u32 used;
    u32 capacity;
} InstStream;

typedef struct {
    Buffer name;
    b8 is_exported;
    u8 align_bytes;

    u64 section_offset;
    u64 section_size;

    u32 name_offset;
    u32 name_size;

    ObjSectionId section_id;
    SymbolType type;
    union {
        InstStream inst_stream;
    };
} Symbol;

typedef struct {
    Symbol *symbols;
    u32 count;
    u32 capacity;
} SymbolTable;

#define SYMBOL_TABLE_CAPACITY 2048

internal SymbolTable *
symbol_table_init(Arena *arena);

internal SymbolId
symbol_table_alloc(SymbolTable *table, Symbol symbol);

internal Symbol *
symbol_table_get_symbol(SymbolTable *table, SymbolId id);

typedef struct {
    TypePool *type_pool;
    ConstantPool *constant_pool;
    FnTable *fn_table;

    SymbolTable *symbol_table;
} CodegenState;

internal CodegenState *
codegen_state_init(Arena *arena, TypePool *type_pool, ConstantPool *constant_pool,
                   FnTable *fn_table);

internal InstStream
codegen_fn(Arena *arena, CodegenState *state, FnId fn_id, Tir tir, TirBlock body);

// amd64 stuff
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

typedef enum {
    CodegenType_Void,
    CodegenType_Int,
    CodegenType_Float,
} CodegenTypeFormat;

typedef struct {
    CodegenTypeFormat format;
    u8 size_bytes;
    u8 align_bytes;
} CodegenTypeInfo;
