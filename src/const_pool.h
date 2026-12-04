typedef struct {
    u32 id;
} ConstantId;

#define CONST_NULL ((ConstantId){.id = 0})

typedef enum {
    ConstFormat_Invalid,

    ConstFormat_Void,
    ConstFormat_Undefined,
    ConstFormat_Boolean,
    ConstFormat_Integer,
    ConstFormat_Float,
} ConstantFormat;

typedef struct {
    TypeId type;
    ConstantFormat format;
    union {
        i64 integer;
        b32 boolean;
        f64 floating;
    };

    ConstantId next_in_hash;
} Constant;

typedef struct {
    ConstantId *buckets;
    u32 bucket_count;

    Constant *constants;
    u32 constant_count;
    u32 constant_capacity;
} ConstantPool;

internal ConstantPool *
constant_pool_init(Arena *arena);

internal ConstantId
constant_void(ConstantPool *pool);

internal ConstantId
constant_undef(ConstantPool *pool, TypeId type);

internal ConstantId
constant_bool(ConstantPool *pool, b32 val);

internal ConstantId
constant_int(ConstantPool *pool, TypeId type, i64 val);

internal Constant
constant_get_info(ConstantPool *pool, ConstantId id);
