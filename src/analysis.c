// tir
internal TirInst
tir_get_inst(Tir *tir, TirInstId inst_id) {
    debug_assert(inst_id.id != TIR_NULL.id, STR_LIT("tir get null inst"));
    debug_assert(inst_id.id < tir->inst_count, STR_LIT("tir inst id OOB"));
    return tir->insts[inst_id.id];
}

internal TirInstId
tir_get_block_inst(Tir *tir, TirBlock block, u32 idx) {
    debug_assert(block.first.id + block.count <= tir->extra_count, STR_LIT("tir block OOB"));
    debug_assert(idx < block.count, STR_LIT("tir block idx OOB"));
    return (TirInstId){.id = tir->extras[block.first.id + idx]};
}

internal b32
tir_ref_check_constant(TirRefId id) {
    return (id.id & TIR_REF_BIT) > 0;
}

internal TirRefId
tir_ref_from_constant(ConstantId id) {
    debug_assert((id.id & TIR_REF_BIT) == 0, STR_LIT("constant id top bit set"));
    return (TirRefId){.id = (id.id | TIR_REF_BIT)};
}

internal TirRefId
tir_ref_from_inst(TirInstId id) {
    debug_assert((id.id & TIR_REF_BIT) == 0, STR_LIT("tir inst id top bit set"));
    return (TirRefId){.id = id.id};
}

internal ConstantId
tir_ref_to_constant(TirRefId id) {
    debug_assert((id.id & TIR_REF_BIT) > 0, STR_LIT("tir ref to constant top bit not set"));
    return (ConstantId){.id = (id.id & (~TIR_REF_BIT))};
}

internal TirInstId
tir_ref_to_inst(TirRefId id) {
    debug_assert((id.id & TIR_REF_BIT) == 0, STR_LIT("tir ref to inst id top bit set"));
    return (TirInstId){.id = id.id};
}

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
decl_table_alloc(DeclTable *table, FileId file, u32 pos, b32 is_const, Uir uir, Namespace *ns,
                 UirInstId uir_inst) {
    debug_assert(table->count < table->capacity, STR_LIT("decl table OOM"));
    DeclId result = {.id = table->count};
    table->count += 1;
    table->decls[result.id] = (Decl){
        .file = file,
        .uir = uir,
        .ns = ns,
        .uir_inst = uir_inst,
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

// eval
internal void
analysis_add_message(AnalysisState *state, Message message);

internal EvalFrame *
eval_frame_init(Arena *arena, Namespace *ns, FileId file, Uir uir) {
    EvalFrame *frame = arena_push_struct(arena, EvalFrame);
    frame->file = file;
    frame->ns = ns;
    frame->uir = uir;
    frame->values = arena_push_array(arena, EvalValue, uir.inst_count);
    for (u32 i = 0; i < uir.inst_count; i += 1) {
        frame->values[i] = (EvalValue){
            .type = TYPE_ID(Type_None),
            .format = EvalValue_Pending,
        };
    }
    frame->control = (EvalControl){.type = EvalControl_None};
    frame->fn_type = TYPE_ID(Type_None);
    return frame;
}

internal EvalValue
eval_value_type(TypeId type) {
    debug_assert(type.id != Type_None, STR_LIT("eval invalid type value"));
    return (EvalValue){
        .format = EvalValue_Type,
        .type = TYPE_ID(Type_TypeId),
        .type_val = type,
    };
}

internal EvalValue
eval_get_operand(EvalFrame *frame, UirInstId inst_id) {
    debug_assert(inst_id.id != UIR_NULL.id, STR_LIT("eval get null operand"));
    if (inst_id.id == UIR_POISON.id) {
        return EVAL_VALUE_POISON;
    }
    debug_assert(inst_id.id < frame->uir.inst_count, STR_LIT("eval get inst id OOB"));

    EvalValue result = frame->values[inst_id.id];
    debug_assert(result.format != EvalValue_Pending, STR_LIT("eval operand not valid"));
    return result;
}

internal b32
eval_expect_type(AnalysisState *state, EvalFrame *frame, UirInstId inst_id, TypeId *out) {
    EvalValue value = eval_get_operand(frame, inst_id);
    if (value.format != EvalValue_Poison) {
        if (value.type.id == Type_TypeId && value.format == EvalValue_Type) {
            *out = value.type_val;
            return true;
        } else {
            UirInst inst = uir_get_inst(&frame->uir, inst_id);
            Message message = {
                .file = frame->file,
                .pos = inst.pos,
                .severity = Severity_Error,
                .type = Message_ExpectedType,
            };
            analysis_add_message(state, message);
        }
    }
    return false;
}

internal EvalValue
eval_emit_runtime_inst(AnalysisState *state, TirInst inst) {
    debug_assert(state->inst_count < state->inst_capacity, STR_LIT("eval TIR OOM"));
    TirInstId inst_id = {.id = state->inst_count};
    state->inst_count += 1;
    state->tir_insts[inst_id.id] = inst;

    debug_assert(state->tir_stack_count < state->tir_stack_capacity,
                 STR_LIT("eval TIR stack OOM"));

    state->tir_stack[state->tir_stack_count] = inst_id;
    state->tir_stack_count += 1;

    return (EvalValue){
        .format = EvalValue_Runtime,
        .type = inst.eval_type,
        .runtime = inst_id,
    };
}

internal TirBlock
eval_alloc_tir_block(AnalysisState *state, TirInstId *ids, u32 count) {
    debug_assert(state->extra_count + count <= state->extra_capacity, STR_LIT("tir extra OOM"));
    TirExtraId offset = {.id = state->extra_count};
    for (u32 i = 0; i < count; i += 1) {
        state->tir_extras[state->extra_count + i] = ids[i].id;
    }
    state->extra_count += count;
    return (TirBlock){.first = offset, .count = count};
}

typedef enum {
    EvalMode_Exec,
    EvalMode_Emit,
} EvalMode;

internal EvalValue
eval_inst(AnalysisState *state, EvalFrame *frame, UirInstId inst_id, EvalMode mode);

internal EvalValue
eval_comp_block(AnalysisState *state, EvalFrame *frame, UirInstId inst_id) {
    UirInst inst = uir_get_inst(&frame->uir, inst_id);
    debug_assert(inst.type == Uir_CompBlock, STR_LIT("eval invalid comp block"));
    for (u32 i = 0; i < inst.block.count; i += 1) {
        UirInstId child_id = uir_get_block_inst_id(&frame->uir, inst.block, i);
        eval_inst(state, frame, child_id, EvalMode_Exec);

        switch (frame->control.type) {
            case EvalControl_None: {
            } break;

            case EvalControl_Break: {
                debug_assert(frame->control.break_block.id != UIR_NULL.id,
                             STR_LIT("eval break block null"));
                if (frame->control.break_block.id == inst_id.id) {
                    EvalValue result = frame->control.value;
                    frame->control = (EvalControl){.type = EvalControl_None};
                    return result;
                }
                return EVAL_VALUE_NORETURN;
            } break;
        }
    }
    debug_assert(false, STR_LIT("comp block end without break"));
    return (EvalValue){0};
}

internal EvalValue
eval_fn_type(AnalysisState *state, EvalFrame *frame, UirInstId inst_id, EvalMode mode) {
    Flusher flusher = flusher_init(&state->scratch);
    UirInst inst = uir_get_inst(&frame->uir, inst_id);
    debug_assert(inst.type == Uir_FnType, STR_LIT("eval invalid fn type"));
    EvalValue result = EVAL_VALUE_POISON;
    switch (mode) {
        case EvalMode_Emit: {
            debug_assert(false, STR_LIT("fn type in runtime block"));
        } break;
        case EvalMode_Exec: {
            b32 poisoned = false;
            TypeId *args = arena_push_array(&state->scratch, TypeId, inst.fn_type.args.count);
            for (u32 i = 0; i < inst.fn_type.args.count; i += 1) {
                UirInstId arg_inst_id = uir_get_block_inst_id(&frame->uir, inst.fn_type.args, i);
                TypeId arg_type;
                if (eval_expect_type(state, frame, arg_inst_id, &arg_type)) {
                    args[i] = arg_type;
                } else {
                    poisoned = true;
                }
            }

            TypeId ret_type;
            if (!eval_expect_type(state, frame, inst.fn_type.ret_type, &ret_type)) {
                poisoned = true;
            }

            if (!poisoned) {
                TypeId type_id =
                    type_pool_fn(state->type_pool, args, inst.fn_type.args.count, ret_type);
                result = eval_value_type(type_id);
            }
        } break;
    }
    flusher_flush(flusher);
    return result;
}

internal EvalValue
eval_break(AnalysisState *state, EvalFrame *frame, UirInstId inst_id, EvalMode mode) {
    UirInst inst = uir_get_inst(&frame->uir, inst_id);
    debug_assert(inst.type == Uir_Break || inst.type == Uir_BreakImplicit,
                 STR_LIT("eval invalid break"));
    EvalValue result;
    switch (mode) {
        case EvalMode_Emit: {
            // TODO: add runtime breaks
            (void)state;
            result = EVAL_VALUE_POISON;
            UNREACHABLE;
        } break;

        case EvalMode_Exec: {
            frame->control = (EvalControl){
                .type = EvalControl_Break,
                .break_block = inst.break_block.block_id,
                .value = eval_get_operand(frame, inst.break_block.value),
            };
            result = EVAL_VALUE_NORETURN;
        } break;
    }
    return result;
}

internal b32
eval_resolve_intrinsic(AnalysisState *state, InternId intern_id, EvalValue *out) {
    Buffer name = intern_pool_get_string(state->intern_pool, intern_id);
    b32 found = true;
    if (buffer_eql(name, STR_LIT("bool"))) {
        *out = eval_value_type(TYPE_ID(Type_Bool));
    } else if (buffer_eql(name, STR_LIT("noreturn"))) {
        *out = eval_value_type(TYPE_ID(Type_NoReturn));
    } else if (buffer_eql(name, STR_LIT("void"))) {
        *out = eval_value_type(TYPE_ID(Type_Void));
    } else if (buffer_eql(name, STR_LIT("typeid"))) {
        *out = eval_value_type(TYPE_ID(Type_TypeId));
    } else if (buffer_eql(name, STR_LIT("compint"))) {
        *out = eval_value_type(TYPE_ID(Type_CompInt));
    } else if (buffer_eql(name, STR_LIT("compfloat"))) {
        *out = eval_value_type(TYPE_ID(Type_CompFloat));
    } else if (buffer_eql(name, STR_LIT("usize"))) {
        *out = eval_value_type(TYPE_ID(Type_Usize));
    } else if (buffer_eql(name, STR_LIT("isize"))) {
        *out = eval_value_type(TYPE_ID(Type_Isize));
    } else if (buffer_eql(name, STR_LIT("u8"))) {
        *out = eval_value_type(type_pool_int(state->type_pool, false, 8));
    } else if (buffer_eql(name, STR_LIT("u16"))) {
        *out = eval_value_type(type_pool_int(state->type_pool, false, 16));
    } else if (buffer_eql(name, STR_LIT("u32"))) {
        *out = eval_value_type(type_pool_int(state->type_pool, false, 32));
    } else if (buffer_eql(name, STR_LIT("u64"))) {
        *out = eval_value_type(type_pool_int(state->type_pool, false, 64));
    } else if (buffer_eql(name, STR_LIT("i8"))) {
        *out = eval_value_type(type_pool_int(state->type_pool, true, 8));
    } else if (buffer_eql(name, STR_LIT("i16"))) {
        *out = eval_value_type(type_pool_int(state->type_pool, true, 16));
    } else if (buffer_eql(name, STR_LIT("i32"))) {
        *out = eval_value_type(type_pool_int(state->type_pool, true, 32));
    } else if (buffer_eql(name, STR_LIT("i64"))) {
        *out = eval_value_type(type_pool_int(state->type_pool, true, 64));
    } else {
        found = false;
    }
    return found;
}

internal EvalValue
eval_global_value(AnalysisState *state, EvalFrame *frame, UirInstId inst_id, EvalMode mode) {
    UirInst inst = uir_get_inst(&frame->uir, inst_id);
    debug_assert(inst.type == Uir_GlobalValue, STR_LIT("eval invalid break"));

    DeclId decl_id = namespace_find_name(frame->ns, inst.global);
    EvalValue result = EVAL_VALUE_POISON;
    if (decl_id.id == DECL_NULL.id) {
        EvalValue intrinsic;
        if (eval_resolve_intrinsic(state, inst.global, &intrinsic)) {
            result = intrinsic;
        } else {
            Message message = {
                .file = frame->file,
                .pos = inst.pos,
                .severity = Severity_Error,
                .type = Message_UndeclaredIdentifier,
            };
            analysis_add_message(state, message);
            result = EVAL_VALUE_POISON;
        }
    } else {
        Decl *decl = decl_table_get_decl(state->decl_table, decl_id);
        if (decl->is_const) {
            result = analysis_exec_decl(state, decl_id);
        } else {
            switch (mode) {
                case EvalMode_Emit: {
                    debug_log_error(STR_LIT("TODO: handle global vars"));
                    result = EVAL_VALUE_POISON;
                } break;

                case EvalMode_Exec: {
                    Message message = {
                        .file = frame->file,
                        .pos = inst.pos,
                        .severity = Severity_Error,
                        .type = Message_GlobalVarInCompMode,
                    };
                    analysis_add_message(state, message);
                    result = EVAL_VALUE_POISON;
                } break;
            }
        }
    }
    return result;
}

internal EvalValue
eval_coerce(AnalysisState *state, EvalFrame *frame, u32 pos, EvalValue val, TypeId type_id) {
    debug_assert(val.format != EvalValue_Pending, STR_LIT("eval coerce invalid value format"));
    if (val.format == EvalValue_Poison || val.type.id == type_id.id ||
        val.type.id == Type_NoReturn) {
        return val;
    }

    if (val.type.id == Type_CompUndef) {
        val.type = type_id;
        return val;
    }

    Type t = type_pool_get_info(state->type_pool, type_id);
    if (val.type.id == Type_CompInt) {
        if (t.format == TypeFormat_FixedInt || t.format == TypeFormat_Usize ||
            t.format == TypeFormat_Isize) {
            // TODO: check if this fits
            val.type = type_id;
            return val;
        }
    }

    Message message = {
        .file = frame->file,
        .pos = pos,
        .severity = Severity_Error,
        .type = Message_CoersionFailed,
    };
    analysis_add_message(state, message);
    return EVAL_VALUE_POISON;
}

internal TirRefId
eval_emit_value(AnalysisState *state, EvalValue val) {
    TirRefId result = TIR_REF_NULL;
    switch (val.format) {
        case EvalValue_Runtime: {
            result = tir_ref_from_inst(val.runtime);
        } break;

        case EvalValue_Pending:
        case EvalValue_Poison: {
            debug_assert(false, STR_LIT("invalid eval value for TIR"));
        } break;

        case EvalValue_Type:
        case EvalValue_FnLit:
        case EvalValue_NoReturn: {
            debug_log_error(STR_LIT("TODO: report error for invalid runtime value"));
        } break;

        case EvalValue_Void: {
            ConstantId c = constant_void(state->constant_pool);
            result = tir_ref_from_constant(c);
        } break;

        case EvalValue_Undef: {
            ConstantId c = constant_undef(state->constant_pool, val.type);
            result = tir_ref_from_constant(c);
        } break;

        case EvalValue_Int: {
            ConstantId c = constant_int(state->constant_pool, val.type, val.integer);
            result = tir_ref_from_constant(c);
        } break;

        case EvalValue_Bool: {
            debug_assert(val.type.id == Type_Bool, STR_LIT("bool eval value invalid type"));
            ConstantId c = constant_bool(state->constant_pool, val.boolean);
            result = tir_ref_from_constant(c);
        } break;
    }
    return result;
}

internal TypeId
eval_peer_type(AnalysisState *state, TypeId t1, TypeId t2) {
    if (t1.id == t2.id) {
        return t1;
    }

    Type info2 = type_pool_get_info(state->type_pool, t2);
    if (t1.id == Type_CompInt &&
        (info2.format == TypeFormat_FixedInt || t2.id == Type_Usize || t2.id == Type_Isize)) {
        return t2;
    }

    Type info1 = type_pool_get_info(state->type_pool, t1);
    if (t2.id == Type_CompInt &&
        (info1.format == TypeFormat_FixedInt || t1.id == Type_Usize || t1.id == Type_Isize)) {
        return t1;
    }

    return TYPE_ID(Type_None);
}

internal EvalValue
eval_inst(AnalysisState *state, EvalFrame *frame, UirInstId inst_id, EvalMode mode) {
    debug_assert(inst_id.id != UIR_NULL.id, STR_LIT("eval null inst"));
    if (inst_id.id == UIR_POISON.id) {
        return EVAL_VALUE_POISON;
    }

    UirInst inst = uir_get_inst(&frame->uir, inst_id);
    EvalValue result = EVAL_VALUE_POISON;
    switch (inst.type) {
        case Uir_Null: {
            debug_assert(false, STR_LIT("lower null uir"));
        } break;

        case Uir_PrefixOp:
        case Uir_GlobalPointer: {
            debug_assert(false, STR_LIT("TODO: implement eval uir"));
        } break;

        case Uir_FnArg: {
            Type fn_info = type_pool_get_info(state->type_pool, frame->fn_type);
            debug_assert(fn_info.format == TypeFormat_Fn, STR_LIT("fn type invalid format"));

            TypeId arg_type =
                type_pool_get_block_type(state->type_pool, fn_info.fn.args, inst.fn_arg_idx);

            switch (mode) {
                case EvalMode_Exec: {
                    debug_assert(false, STR_LIT("TODO: fn arg in exec mode"));
                } break;

                case EvalMode_Emit: {
                    TirInst t_inst = {
                        .pos = inst.pos,
                        .type = Tir_FnArg,
                        .eval_type = arg_type,
                        .fn_arg_idx = inst.fn_arg_idx,
                    };
                    result = eval_emit_runtime_inst(state, t_inst);
                } break;
            }
        } break;

        case Uir_TypeOf: {
            EvalValue val = eval_get_operand(frame, inst.type_of);
            if (val.format == EvalValue_Poison) {
                break;
            }
            result = (EvalValue){
                .format = EvalValue_Type,
                .type = TYPE_ID(Type_TypeId),
                .type_val = val.type,
            };
        } break;

        case Uir_CompBlock: {
            result = eval_comp_block(state, frame, inst_id);
        } break;

        case Uir_Alloc: {
            TypeId alloc_type;
            if (!eval_expect_type(state, frame, inst.alloc_type, &alloc_type)) {
                break;
            }
            // TODO: validate alloc type
            TypeId ptr_type = type_pool_ptr(state->type_pool, alloc_type);
            switch (mode) {
                case EvalMode_Exec: {
                    debug_log_error(STR_LIT("TODO: eval alloc in exec mode"));
                } break;

                case EvalMode_Emit: {
                    TirInst t_inst = {
                        .pos = inst.pos,
                        .type = Tir_Alloc,
                        .eval_type = ptr_type,
                        .alloc_type = alloc_type,
                    };
                    result = eval_emit_runtime_inst(state, t_inst);
                } break;
            }
        } break;

        case Uir_Store: {
            EvalValue lhs = eval_get_operand(frame, inst.store.lhs);
            if (lhs.format == EvalValue_Poison) {
                break;
            }
            Type lhs_type = type_pool_get_info(state->type_pool, lhs.type);
            if (lhs_type.format != TypeFormat_Ptr) {
                Message msg = {
                    .file = frame->file,
                    .pos = inst.pos,
                    .severity = Severity_Error,
                    .type = Message_ExpectedAddressable,
                };
                analysis_add_message(state, msg);
                break;
            }

            EvalValue rhs = eval_get_operand(frame, inst.store.rhs);
            rhs = eval_coerce(state, frame, inst.pos, rhs, lhs_type.ptr_info.to);
            if (rhs.format == EvalValue_Poison) {
                break;
            }

            switch (mode) {
                case EvalMode_Exec: {
                    debug_log_error(STR_LIT("TODO: eval store in exec mode"));
                } break;

                case EvalMode_Emit: {
                    TirInst t_inst = {
                        .pos = inst.pos,
                        .type = Tir_Store,
                        .eval_type = TYPE_ID(Type_Void),
                        .store =
                            {
                                .lhs = eval_emit_value(state, lhs),
                                .rhs = eval_emit_value(state, rhs),
                            },
                    };
                    result = eval_emit_runtime_inst(state, t_inst);
                } break;
            }
        } break;

        case Uir_Load: {
            EvalValue addr = eval_get_operand(frame, inst.load);
            if (addr.format == EvalValue_Poison) {
                break;
            }
            Type addr_type = type_pool_get_info(state->type_pool, addr.type);
            if (addr_type.format != TypeFormat_Ptr) {
                Message msg = {
                    .file = frame->file,
                    .pos = inst.pos,
                    .severity = Severity_Error,
                    .type = Message_ExpectedAddressable,
                };
                analysis_add_message(state, msg);
                break;
            }
            switch (mode) {
                case EvalMode_Exec: {
                    debug_log_error(STR_LIT("TODO: eval load in exec mode"));
                } break;

                case EvalMode_Emit: {
                    TirInst t_inst = {
                        .pos = inst.pos,
                        .type = Tir_Load,
                        .eval_type = addr_type.ptr_info.to,
                        .load_addr = eval_emit_value(state, addr),
                    };
                    result = eval_emit_runtime_inst(state, t_inst);
                } break;
            }
        } break;

        case Uir_InfixOp: {
            EvalValue lhs = eval_get_operand(frame, inst.infix_op.lhs);
            if (lhs.format == EvalValue_Poison) {
                break;
            }

            EvalValue rhs = eval_get_operand(frame, inst.infix_op.rhs);
            if (rhs.format == EvalValue_Poison) {
                break;
            }

            // TODO: handle shift and other asymmetric ops separately
            TypeId peer_type = eval_peer_type(state, lhs.type, rhs.type);
            if (peer_type.id == Type_None) {
                Message msg = {
                    .file = frame->file,
                    .pos = inst.pos,
                    .severity = Severity_Error,
                    .type = Message_IncompatiblePeerType,
                };
                analysis_add_message(state, msg);
                break;
            }

            lhs = eval_coerce(state, frame, inst.pos, lhs, peer_type);
            if (lhs.format == EvalValue_Poison) {
                break;
            }

            rhs = eval_coerce(state, frame, inst.pos, rhs, peer_type);
            if (rhs.format == EvalValue_Poison) {
                break;
            }

            switch (inst.infix_op.op) {
                case Op_Invalid:
                case Op_Negate: {
                    debug_assert(false, STR_LIT("invalid infix op"));
                } break;

                case Op_Add: {
                    if (lhs.format != EvalValue_Runtime && rhs.format != EvalValue_Runtime) {
                        if (lhs.format != EvalValue_Int || rhs.format != EvalValue_Int) {
                            // TODO: emit error
                        } else {
                            result = (EvalValue){
                                .format = EvalValue_Int,
                                .type = peer_type,
                                .integer = lhs.integer + rhs.integer,
                            };
                        }
                    } else {
                        TirInst t_inst = {
                            .pos = inst.pos,
                            .type = Tir_Add,
                            .eval_type = peer_type,
                            .bin_op =
                                {
                                    .lhs = eval_emit_value(state, lhs),
                                    .rhs = eval_emit_value(state, rhs),
                                },
                        };
                        result = eval_emit_runtime_inst(state, t_inst);
                    }
                } break;
                case Op_Subtract: {
                } break;
                case Op_Mul: {
                } break;
                case Op_Div: {
                } break;
                case Op_Mod: {
                } break;
            }
        } break;

        case Uir_FnLit: {
            TypeId fn_type;
            if (eval_expect_type(state, frame, inst.fn_lit.fn_type, &fn_type)) {
                debug_assert(type_pool_get_info(state->type_pool, fn_type).format == TypeFormat_Fn,
                             STR_LIT("fn lit invalid type"));
                FnId fn_id = fn_table_alloc(state->fn_table, fn_type, frame->file, frame->ns,
                                            frame->uir, inst_id);
                result = (EvalValue){
                    .format = EvalValue_FnLit,
                    .type = fn_type,
                    .fn_lit = fn_id,
                };
            }
        } break;

        case Uir_Ret:
        case Uir_RetImplicit: {
            Type fn_info = type_pool_get_info(state->type_pool, frame->fn_type);
            debug_assert(fn_info.format == TypeFormat_Fn, STR_LIT("fn type invalid format"));

            EvalValue val = eval_get_operand(frame, inst.ret);
            val = eval_coerce(state, frame, inst.pos, val, fn_info.fn.ret);
            if (val.format == EvalValue_Poison) {
                break;
            }

            switch (mode) {
                case EvalMode_Exec: {
                    debug_assert(false, STR_LIT("TODO: implement ret in exec mode"));
                } break;

                case EvalMode_Emit: {
                    TirInst t_inst = {
                        .pos = inst.pos,
                        .type = Tir_Ret,
                        .eval_type = TYPE_ID(Type_NoReturn),
                        .ret_value = eval_emit_value(state, val),
                    };
                    result = eval_emit_runtime_inst(state, t_inst);
                } break;
            }
        } break;

        case Uir_Coerce: {
            TypeId to_type;
            if (eval_expect_type(state, frame, inst.coerce.type, &to_type)) {
                EvalValue value = eval_get_operand(frame, inst.coerce.value);
                result = eval_coerce(state, frame, inst.pos, value, to_type);
            }
        } break;

        case Uir_GlobalValue: {
            result = eval_global_value(state, frame, inst_id, mode);
        } break;

        case Uir_NumLit: {
            debug_assert((inst.num_lit & ((u64)1 << 63)) == 0, STR_LIT("handle large ints"));
            result = (EvalValue){
                .format = EvalValue_Int,
                .type = TYPE_ID(Type_CompInt),
                .integer = (i64)inst.num_lit,
            };
        } break;

        case Uir_VoidLit: {
            result = (EvalValue){.format = EvalValue_Void, .type = TYPE_ID(Type_Void)};
        } break;

        case Uir_UndefLit: {
            result = (EvalValue){.format = EvalValue_Undef, .type = TYPE_ID(Type_CompUndef)};
        } break;

        case Uir_BoolLit: {
            result = (EvalValue){
                .format = EvalValue_Bool,
                .type = TYPE_ID(Type_Bool),
                .boolean = inst.bool_lit,
            };
        } break;

        case Uir_FnType: {
            result = eval_fn_type(state, frame, inst_id, mode);
        } break;

        case Uir_BreakImplicit:
        case Uir_Break: {
            result = eval_break(state, frame, inst_id, mode);
        } break;
    }

    frame->values[inst_id.id] = result;
    return result;
}

// analysis
internal void
analysis_queue_push_entry(AnalysisQueue *queue, AnalysisEntry entry) {
    debug_assert(queue->queued_count < queue->capacity, STR_LIT("analysis queue OOM"));
    queue->entries[(queue->read_idx + queue->queued_count) % queue->capacity] = entry;
    queue->queued_count += 1;
}

internal AnalysisEntry
analysis_queue_pop_entry(AnalysisQueue *queue) {
    debug_assert(queue->queued_count > 0, STR_LIT("analysis pop on empty queue"));
    AnalysisEntry entry = queue->entries[queue->read_idx];
    queue->read_idx = (queue->read_idx + 1) % queue->capacity;
    queue->queued_count -= 1;
    return entry;
}

internal void
analysis_add_message(AnalysisState *state, Message message) {
    debug_assert(state->message_count < EVAL_MAX_MESSAGE_COUNT, STR_LIT("uir message OOM"));
    state->messages[state->message_count] = message;
    state->message_count += 1;
}

internal AnalysisState *
analysis_state_init(Arena *arena, InternPool *intern_pool) {
    AnalysisState *state = arena_push_struct(arena, AnalysisState);
    state->scratch = sub_arena(arena, ANALYSIS_SCRATCH_SIZE);

    state->intern_pool = intern_pool;
    state->decl_table = decl_table_init(arena);
    state->type_pool = type_pool_init(arena);
    state->constant_pool = constant_pool_init(arena);
    state->fn_table = fn_table_init(arena);

    state->tir_insts = arena_push_array(arena, TirInst, ANALYSIS_TIR_INST_CAPACITY);
    state->inst_count = 1;
    state->inst_capacity = ANALYSIS_TIR_INST_CAPACITY;

    state->tir_extras = arena_push_array(arena, u32, ANALYSIS_TIR_EXTRA_CAPACITY);
    state->extra_count = 0;
    state->extra_capacity = ANALYSIS_TIR_EXTRA_CAPACITY;

    state->tir_stack = arena_push_array(arena, TirInstId, ANALYSIS_TIR_STACK_CAPACITY);
    state->tir_stack_count = 0;
    state->tir_stack_capacity = ANALYSIS_TIR_STACK_CAPACITY;

    state->queue = (AnalysisQueue){
        .entries = arena_push_array(arena, AnalysisEntry, ANALYSIS_QUEUE_CAPACITY),
        .capacity = ANALYSIS_QUEUE_CAPACITY,
        .read_idx = 0,
        .queued_count = 0,
    };

    state->message_count = 0;
    return state;
}

internal void
analysis_queue_decl(AnalysisState *state, DeclId decl_id) {
    Decl *decl = decl_table_get_decl(state->decl_table, decl_id);
    if (decl->status == DeclStatus_Ready) {
        AnalysisEntry entry = {
            .type = AnalysisType_Decl,
            .decl = decl_id,
        };
        analysis_queue_push_entry(&state->queue, entry);
        decl->status = DeclStatus_Queued;
    }
}

internal void
analysis_queue_fn(AnalysisState *state, FnId fn_id) {

    Fn *fn = fn_table_get_fn(state->fn_table, fn_id);
    if (fn->status == FnStatus_Ready) {
        AnalysisEntry entry = {
            .type = AnalysisType_Fn,
            .fn = fn_id,
        };
        analysis_queue_push_entry(&state->queue, entry);
        fn->status = FnStatus_Queued;
    }
}

#include "debug_printer.c"

internal EvalValue
analysis_exec_decl(AnalysisState *state, DeclId decl_id) {
    Decl *decl = decl_table_get_decl(state->decl_table, decl_id);
    EvalValue result = EVAL_VALUE_POISON;
    switch (decl->status) {
        case DeclStatus_InProgress: {
            Message msg = {
                .file = decl->file,
                .pos = decl->pos,
                .severity = Severity_Error,
                .type = Message_GlobalCycleDetected,
            };
            analysis_add_message(state, msg);
            result = EVAL_VALUE_POISON;
        } break;

        case DeclStatus_Ready:
        case DeclStatus_Queued: {
            Flusher flusher = flusher_init(&state->scratch);

            decl->status = DeclStatus_InProgress;
            EvalFrame *frame = eval_frame_init(&state->scratch, decl->ns, decl->file, decl->uir);
            EvalValue value = eval_inst(state, frame, decl->uir_inst, EvalMode_Exec);

            if (value.format == EvalValue_FnLit) {
                analysis_queue_fn(state, value.fn_lit);
            }
            decl->status = DeclStatus_Done;
            decl->eval_value = value;

            // debug
            eval_frame_print(state->type_pool, frame);

            flusher_flush(flusher);
            result = value;
        } break;

        case DeclStatus_Done: {
            result = decl->eval_value;
        } break;
    }
    return result;
}

internal Tir
analysis_emit_tir_chunk(AnalysisState *state) {
    Tir tir = {
        .insts = state->tir_insts,
        .inst_count = state->inst_count,
        .extras = state->tir_extras,
        .extra_count = state->extra_count,
    };

    state->tir_insts += state->inst_count;
    state->inst_capacity -= state->inst_count;

    state->tir_extras += state->extra_count;
    state->extra_capacity -= state->extra_count;

    state->inst_count = 1;
    state->extra_count = 0;

    return tir;
}

internal void
analysis_emit_fn(AnalysisState *state, FnId fn_id) {
    Fn *fn = fn_table_get_fn(state->fn_table, fn_id);
    switch (fn->status) {
        case FnStatus_Ready:
        case FnStatus_InProgress: {
            debug_assert(false, STR_LIT("analysis fn invalid status"));
        } break;

        case FnStatus_Queued: {
            Flusher flusher = flusher_init(&state->scratch);
            fn->status = FnStatus_InProgress;

            EvalFrame *frame = eval_frame_init(&state->scratch, fn->ns, fn->file, fn->uir);
            frame->fn_type = fn->type;

            UirInst inst = uir_get_inst(&fn->uir, fn->uir_inst);
            debug_assert(inst.type == Uir_FnLit, STR_LIT("fn lit invalid uir type"));

            b32 poisoned = false;
            u32 stack_marker = state->tir_stack_count;
            for (u32 i = 0; i < inst.fn_lit.body.count; i += 1) {
                UirInstId child_id = uir_get_block_inst_id(&frame->uir, inst.fn_lit.body, i);
                EvalValue value = eval_inst(state, frame, child_id, EvalMode_Emit);
                if (value.format == EvalValue_Poison) {
                    poisoned = true;
                } else if (value.type.id == Type_NoReturn) {
                    // TODO: continue the loop to check for unreachable code
                    break;
                }
            }

            if (!poisoned) {
                u32 count = state->tir_stack_count - stack_marker;
                TirBlock block =
                    eval_alloc_tir_block(state, state->tir_stack + stack_marker, count);
                Tir tir = analysis_emit_tir_chunk(state);

                printf("TIR:\n");
                for (u32 i = 0; i < block.count; i += 1) {
                    TirInstId inst_id = tir_get_block_inst(&tir, block, i);
                    tir_print(&tir, state->type_pool, state->constant_pool, inst_id, 0);
                }
                printf("\n");

                InstStream stream =
                    codegen_fn(&state->scratch, state->type_pool, state->constant_pool,
                               state->fn_table, fn_id, tir, block);
                fn->inst_stream = stream;
                inst_stream_print(&stream);

                fn->status = FnStatus_Done;
            } else {
                fn->status = FnStatus_Failed;
            }

            // debug
            eval_frame_print(state->type_pool, frame);

            state->tir_stack_count = stack_marker;
            flusher_flush(flusher);
        } break;

        case FnStatus_Failed:
        case FnStatus_Done: {
        } break;
    }
}

internal void
analysis_analyze(AnalysisState *state) {
    while (state->queue.queued_count > 0) {
        AnalysisEntry entry = analysis_queue_pop_entry(&state->queue);
        switch (entry.type) {
            case AnalysisType_Decl: {
                Decl *decl = decl_table_get_decl(state->decl_table, entry.decl);
                debug_assert(decl->status == DeclStatus_Queued || decl->status == DeclStatus_Done,
                             STR_LIT("analysis decl status invalid"));

                printf("Decl #%d:\n", entry.decl.id);
                EvalValue value = analysis_exec_decl(state, entry.decl);

                printf("Result:\n");
                debug_assert(decl->status == DeclStatus_Done,
                             STR_LIT("analysis decl status invalid"));

                eval_value_print(state->type_pool, value);
                printf("\n\n");
            } break;

            case AnalysisType_Fn: {
                Fn *fn = fn_table_get_fn(state->fn_table, entry.fn);
                debug_assert(fn->status != FnStatus_Ready && fn->status != FnStatus_InProgress,
                             STR_LIT("analysis fn status invalid"));

                printf("analysis fn #%d:\n", entry.fn.id);
                analysis_emit_fn(state, entry.fn);
            } break;
        }
    }
}
