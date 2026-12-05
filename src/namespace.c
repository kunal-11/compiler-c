// namespace
internal Namespace *
namespace_init(Arena *arena) {
    Namespace *ns = arena_push_struct(arena, Namespace);
    ns->buckets = arena_push_array(arena, NameId, NAMESPACE_BUCKET_COUNT);
    ns->bucket_count = NAMESPACE_BUCKET_COUNT;
    for (u32 i = 0; i < NAMESPACE_BUCKET_COUNT; i += 1) {
        ns->buckets[i] = NAME_NULL;
    }

    ns->names = arena_push_array(arena, Name, NAMESPACE_CAPACITY);
    ns->name_count = 1;
    ns->name_capacity = NAMESPACE_CAPACITY;

    return ns;
}

internal Name
namespace_get_name(Namespace *ns, NameId id) {
    debug_assert(id.id < ns->name_count, STR_LIT("name id OOB"));
    return ns->names[id.id];
}

internal NameId *
namespace_get_slot(Namespace *ns, InternId id) {
    debug_assert(id.id != INTERN_NULL.id, STR_LIT("ns get null slot"));
    NameId *slot = &ns->buckets[id.id % ns->bucket_count];
    while (slot->id != NAME_NULL.id) {
        if (namespace_get_name(ns, *slot).intern_id.id == id.id) {
            break;
        }
        slot = &ns->names[slot->id].next_in_hash;
    }
    return slot;
}

internal AddNameResult
namespace_add_name(Namespace *ns, InternId intern_id, DeclId decl) {
    NameId *slot = namespace_get_slot(ns, intern_id);
    AddNameResult res = {.redeclared = false};
    if (slot->id != NAME_NULL.id) {
        res = (AddNameResult){
            .redeclared = true,
            .old_decl = namespace_get_name(ns, *slot).decl,
        };
    } else {
        debug_assert(ns->name_count < ns->name_capacity, STR_LIT("namespace OOM"));
        slot->id = ns->name_count;
        ns->names[ns->name_count] = (Name){
            .intern_id = intern_id,
            .decl = decl,
            .next_in_hash = NAME_NULL,
        };
        ns->name_count += 1;
    }
    return res;
}

internal DeclId
namespace_find_name(Namespace *ns, InternId intern_id) {
    NameId *slot = namespace_get_slot(ns, intern_id);
    if (slot->id == NAME_NULL.id) {
        return DECL_NULL;
    }
    return namespace_get_name(ns, *slot).decl;
}

// fn table
internal FnTable *
fn_table_init(Arena *arena) {
    FnTable *table = arena_push_struct(arena, FnTable);
    table->fns = arena_push_array(arena, Fn, FN_TABLE_CAPACITY);
    table->capacity = FN_TABLE_CAPACITY;
    table->count = 1;
    return table;
}

internal FnId
fn_table_alloc(FnTable *table, TypeId type, FileId file, Namespace *ns, Uir uir, UirInstId inst) {
    debug_assert(table->count < table->capacity, STR_LIT("fn table OOM"));
    FnId result = {.id = table->count};
    table->count += 1;
    table->fns[result.id] = (Fn){
        .type = type,
        .status = FnStatus_Ready,

        .file = file,
        .ns = ns,
        .uir = uir,
        .uir_inst = inst,

        .name = {0},
    };
    return result;
}

internal Fn *
fn_table_get_fn(FnTable *table, FnId id) {
    debug_assert(id.id != FN_NULL.id, STR_LIT("fn table get null id"));
    debug_assert(id.id < table->count, STR_LIT("fn table id OOB"));
    return table->fns + id.id;
}

// decl table
internal DeclTable *
decl_table_init(Arena *arena) {
    DeclTable *table = arena_push_struct(arena, DeclTable);
    table->decls = arena_push_array(arena, Decl, DECL_TABLE_CAPACITY);
    table->capacity = DECL_TABLE_CAPACITY;
    table->count = 1;
    return table;
}

internal DeclId
decl_table_alloc(DeclTable *table, FileId file, u32 pos, InternId name, b32 is_const, Uir uir,
                 Namespace *ns, UirInstId uir_inst) {
    debug_assert(table->count < table->capacity, STR_LIT("decl table OOM"));
    DeclId result = {.id = table->count};
    table->count += 1;
    table->decls[result.id] = (Decl){
        .file = file,
        .uir = uir,
        .ns = ns,
        .uir_inst = uir_inst,
        .name = name,
        .is_const = is_const,
        .pos = pos,
        .status = DeclStatus_Ready,
    };
    return result;
}

internal Decl *
decl_table_get_decl(DeclTable *table, DeclId id) {
    debug_assert(id.id != DECL_NULL.id, STR_LIT("decl table get null id"));
    debug_assert(id.id < table->count, STR_LIT("decl table id OOB"));
    return table->decls + id.id;
}
