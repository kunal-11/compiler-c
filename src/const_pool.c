#define CONST_POOL_BUCKETS 4096
#define CONST_POOL_CAPACITY 8192

internal u32
constant_hash(Constant c) {
    u32 hash = FNV_INIT;
    hash = fnv_hash(hash, to_buffer(c.type.id));
    hash = fnv_hash(hash, to_buffer(c.format));
    switch (c.format) {
        case ConstFormat_Invalid:
        case ConstFormat_Void:
        case ConstFormat_Undefined: {
        } break;

        case ConstFormat_Float: {
            hash = fnv_hash(hash, to_buffer(c.floating));
        } break;

        case ConstFormat_Boolean: {
            hash = fnv_hash(hash, to_buffer(c.boolean));
        } break;

        case ConstFormat_Integer: {
            hash = fnv_hash(hash, to_buffer(c.integer));
        } break;
    }
    return hash;
}

internal b32
constant_eql(Constant c1, Constant c2) {
    if (c1.type.id != c2.type.id)
        return false;

    if (c1.format != c2.format)
        return false;

    b32 result = true;
    switch (c1.format) {
        case ConstFormat_Invalid:
        case ConstFormat_Void:
        case ConstFormat_Undefined: {
        } break;

        case ConstFormat_Float: {
            result = (c1.floating == c2.floating);
        } break;

        case ConstFormat_Boolean: {
            result = (c1.boolean == c2.boolean);
        } break;

        case ConstFormat_Integer: {
            result = (c1.integer == c2.integer);
        } break;
    }
    return result;
}

internal ConstantId *
constant_pool_get_slot(ConstantPool *pool, Constant c) {
    ConstantId *result = &pool->buckets[constant_hash(c) % pool->bucket_count];
    while (result->id != CONST_NULL.id) {
        debug_assert(result->id < pool->constant_count, STR_LIT("const pool id OOB"));
        if (constant_eql(c, pool->constants[result->id])) {
            break;
        }
        result = &pool->constants[result->id].next_in_hash;
    }
    return result;
}

internal ConstantPool *
constant_pool_init(Arena *arena) {
    ConstantPool *pool = arena_push_struct(arena, ConstantPool);
    pool->buckets = arena_push_array(arena, ConstantId, CONST_POOL_BUCKETS);
    pool->bucket_count = CONST_POOL_BUCKETS;
    for (u32 i = 0; i < pool->bucket_count; i += 1) {
        pool->buckets[i] = CONST_NULL;
    }

    pool->constants = arena_push_array(arena, Constant, CONST_POOL_CAPACITY);
    pool->constant_count = 1;
    pool->constant_capacity = CONST_POOL_CAPACITY;
    return pool;
}

internal ConstantId
constant_get_id(ConstantPool *pool, Constant c) {
    ConstantId *slot = constant_pool_get_slot(pool, c);
    if (slot->id == CONST_NULL.id) {
        debug_assert(pool->constant_count < pool->constant_capacity, STR_LIT("const pool OOM"));
        slot->id = pool->constant_count;
        pool->constant_count += 1;
        pool->constants[slot->id] = c;
    }
    return *slot;
}

internal ConstantId
constant_void(ConstantPool *pool) {
    Constant c = {
        .type = TYPE_ID(Type_Void),
        .format = ConstFormat_Void,
    };
    return constant_get_id(pool, c);
}

internal ConstantId
constant_undef(ConstantPool *pool, TypeId type) {
    Constant c = {
        .type = type,
        .format = ConstFormat_Undefined,
    };
    return constant_get_id(pool, c);
}

internal ConstantId
constant_bool(ConstantPool *pool, b32 val) {
    Constant c = {
        .type = TYPE_ID(Type_Bool),
        .format = ConstFormat_Boolean,
        .boolean = val,
    };
    return constant_get_id(pool, c);
}

internal ConstantId
constant_int(ConstantPool *pool, TypeId type, i64 val) {
    Constant c = {
        .type = type,
        .format = ConstFormat_Integer,
        .integer = val,
    };
    return constant_get_id(pool, c);
}

internal Constant
constant_get_info(ConstantPool *pool, ConstantId id) {
    debug_assert(id.id != CONST_NULL.id, STR_LIT("const get null"));
    debug_assert(id.id < pool->constant_count, STR_LIT("const get id OOB"));
    return pool->constants[id.id];
}
