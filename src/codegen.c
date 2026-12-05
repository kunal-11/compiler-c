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

// symbol table
internal SymbolTable *
symbol_table_init(Arena *arena) {
    SymbolTable *table = arena_push_struct(arena, SymbolTable);
    table->symbols = arena_push_array(arena, Symbol, SYMBOL_TABLE_CAPACITY);
    table->capacity = SYMBOL_TABLE_CAPACITY;
    table->count = 1;
    return table;
}

internal SymbolId
symbol_table_alloc(SymbolTable *table, Symbol symbol) {
    debug_assert(table->count < table->capacity, STR_LIT("symbol table OOM"));
    SymbolId result = {.id = table->count};
    table->count += 1;
    table->symbols[result.id] = symbol;
    return result;
}

internal Symbol *
symbol_table_get_symbol(SymbolTable *table, SymbolId id) {
    debug_assert(id.id != SYMBOL_NULL.id, STR_LIT("symbol table get null id"));
    debug_assert(id.id < table->count, STR_LIT("symbol table id OOB"));
    return table->symbols + id.id;
}

// codegen
internal void
inst_stream_push_byte(InstStream *stream, u8 byte) {
    debug_assert(stream->used < stream->capacity, STR_LIT("inst stream OOM"));
    stream->bytes[stream->used] = byte;
    stream->used += 1;
}

internal CodegenState *
codegen_state_init(Arena *arena, TypePool *type_pool, ConstantPool *constant_pool,
                   FnTable *fn_table) {
    CodegenState *state = arena_push_struct(arena, CodegenState);
    state->type_pool = type_pool;
    state->constant_pool = constant_pool;
    state->fn_table = fn_table;
    state->symbol_table = symbol_table_init(arena);
    return state;
}

internal CodegenTypeInfo
codegen_get_type_info(Type type) {
    CodegenTypeInfo result = {0};
    switch (type.format) {
        case TypeFormat_None:
        case TypeFormat_TypeId:
        case TypeFormat_CompInt:
        case TypeFormat_CompFloat:
        case TypeFormat_CompUndef:
        case TypeFormat_Fn: {
            debug_assert(false, STR_LIT("codegen: invalid runtime type"));
        } break;

        case TypeFormat_NoReturn:
        case TypeFormat_Void: {
            result.format = CodegenType_Void;
            result.size_bytes = 0;
            result.align_bytes = 0;
        } break;

        case TypeFormat_Bool: {
            result.format = CodegenType_Int;
            result.size_bytes = 1;
            result.align_bytes = 1;
        } break;

        case TypeFormat_Usize:
        case TypeFormat_Isize:
        case TypeFormat_Ptr: {
            result.format = CodegenType_Int;
            result.size_bytes = 8; // change based on target
            result.align_bytes = 8;
        } break;

        case TypeFormat_FixedInt: {
            debug_assert(type.fixed_int.width != 0, STR_LIT("empty ints not supported"));
            debug_assert(type.fixed_int.width <= 64, STR_LIT("ints more then 64 bits"));
            result.format = CodegenType_Int;
            result.size_bytes = (u8)next_pow2((u32)((type.fixed_int.width + 7) / 8));
            result.align_bytes = result.size_bytes;
        } break;

        case TypeFormat_Float: {
            result.format = CodegenType_Float;
            switch (type.float_format) {
                case Float_64:
                    result.size_bytes = 8;
                    break;
                case Float_32:
                    result.size_bytes = 4;
                    break;
            }
            result.align_bytes = result.size_bytes;
        } break;
    }
    return result;
}

internal u8 fn_arg_int_regs[6] = {7, 6, 2, 1, 8, 9};

internal CallConvAssignResult
codegen_call_conv_assign_fn(Arena *arena, TypePool *type_pool, TypeId fn_type_id) {
    Type fn_type = type_pool_get_info(type_pool, fn_type_id);
    debug_assert(fn_type.format == TypeFormat_Fn, STR_LIT("codegen: call conv fn type invalid"));
    u8 int_reg = 0;
    u8 float_reg = 0;
    u32 stack_offset = 0;

    Type ret_type = type_pool_get_info(type_pool, fn_type.fn.ret);
    CodegenTypeInfo ret_info = codegen_get_type_info(ret_type);
    CallConvLoc ret_loc = {0};
    switch (ret_info.format) {
        case CodegenType_Void: {
        } break;

        case CodegenType_Int: {
            ret_loc = (CallConvLoc){
                .size_bytes = ret_info.size_bytes,
                .align_bytes = ret_info.align_bytes,
                .type = CallConvLoc_Register,
                .register_info = {.is_float = false, .idx = AMD64_RAX},
            };
        } break;

        case CodegenType_Float: {
            ret_loc = (CallConvLoc){
                .size_bytes = ret_info.size_bytes,
                .align_bytes = ret_info.align_bytes,
                .type = CallConvLoc_Register,
                .register_info = {.is_float = true, .idx = AMD64_XMM(0)},
            };
        } break;
    }

    CallConvLoc *args = arena_push_array(arena, CallConvLoc, fn_type.fn.args.count);
    for (u32 i = 0; i < fn_type.fn.args.count; i += 1) {
        TypeId arg_type_id = type_pool_get_block_type(type_pool, fn_type.fn.args, i);
        Type arg_type = type_pool_get_info(type_pool, arg_type_id);

        CodegenTypeInfo arg_info = codegen_get_type_info(arg_type);
        switch (arg_info.format) {
            case CodegenType_Void: {
                debug_assert(false, STR_LIT("codegen: invalid fn arg type void"));
            } break;

            case CodegenType_Int: {
                if (int_reg < 6) {
                    args[i] = (CallConvLoc){
                        .size_bytes = arg_info.size_bytes,
                        .align_bytes = arg_info.align_bytes,
                        .type = CallConvLoc_Register,
                        .register_info = {.is_float = false, .idx = fn_arg_int_regs[int_reg]},
                    };
                    int_reg += 1;
                } else {
                    args[i] = (CallConvLoc){
                        .size_bytes = arg_info.size_bytes,
                        .align_bytes = arg_info.align_bytes,
                        .type = CallConvLoc_Memory,
                        .memory_offset = stack_offset,
                    };
                    stack_offset += 8;
                }
            } break;

            case CodegenType_Float: {
                if (float_reg < 8) {
                    args[i] = (CallConvLoc){
                        .size_bytes = arg_info.size_bytes,
                        .align_bytes = arg_info.align_bytes,
                        .type = CallConvLoc_Register,
                        .register_info = {.is_float = true, .idx = float_reg},
                    };
                    float_reg += 1;
                } else {
                    args[i] = (CallConvLoc){
                        .size_bytes = arg_info.size_bytes,
                        .align_bytes = arg_info.align_bytes,
                        .type = CallConvLoc_Memory,
                        .memory_offset = stack_offset,
                    };
                    stack_offset += 8;
                }
            } break;
        }
    }
    return (CallConvAssignResult){
        .ret = ret_loc,
        .args = args,
        .stack_used = (u32)align_up(stack_offset, 16),
    };
}

typedef struct {
    b8 is_digit;
    u8 val;
} AMD64RegOperand;

internal void
codegen_amd64_emit_inst_rr(InstStream *stream, u8 opcode, u8 bytes, AMD64RegOperand reg, u8 rm) {
    debug_assert(reg.is_digit ? reg.val < 8 : reg.val < 16,
                 STR_LIT("codegen x64: invalid int register"));
    debug_assert(rm < 16, STR_LIT("codegen x64: invalid int register"));
    debug_assert(is_pow2(bytes) && bytes <= 8, STR_LIT("codegen x64: invalid byte size"));

    if (bytes == 2) {
        u8 prefix = 0x66;
        inst_stream_push_byte(stream, prefix);
    }

    u8 w = (bytes == 8);
    u8 r = ((reg.val >> 3) & 1);
    u8 b = ((rm >> 3) & 1);
    u8 x = 0;
    if (w || r || b ||
        (bytes == 1 &&
         ((!reg.is_digit && reg.val >= 4 && reg.val <= 7) || (rm >= 4 && rm <= 7)))) {
        u8 rex = 0x40;
        rex |= (w << 3);
        rex |= (r << 2);
        rex |= (x << 1);
        rex |= b;
        inst_stream_push_byte(stream, rex);
    }

    inst_stream_push_byte(stream, opcode);

    u8 modrm = 3 << 6;
    modrm |= (reg.val & 7) << 3;
    modrm |= (rm & 7);
    inst_stream_push_byte(stream, modrm);
}

internal void
codegen_amd64_emit_inst_rm(InstStream *stream, u8 opcode, u8 bytes, AMD64RegOperand reg,
                           AMD64Memory rm) {
    debug_assert(reg.is_digit ? reg.val < 8 : reg.val < 16,
                 STR_LIT("codegen x64: invalid int register"));
    debug_assert(rm.base_register < 16, STR_LIT("codegen x64: invalid int register"));
    debug_assert(is_pow2(bytes) && bytes <= 8, STR_LIT("codegen x64: invalid byte size"));
    if (bytes == 2) {
        u8 prefix = 0x66;
        inst_stream_push_byte(stream, prefix);
    }

    u8 w = (bytes == 8);
    u8 r = ((reg.val >> 3) & 1);
    u8 b = ((rm.base_register >> 3) & 1);
    u8 x = 0;
    if (w || r || b || (bytes == 1 && !reg.is_digit && reg.val >= 4 && reg.val <= 7)) {
        u8 rex = 0x40;
        rex |= (w << 3);
        rex |= (r << 2);
        rex |= (x << 1);
        rex |= b;
        inst_stream_push_byte(stream, rex);
    }

    inst_stream_push_byte(stream, opcode);

    u8 modrm;
    if (rm.offset == 0 && (rm.base_register & 7) != 5) {
        modrm = 0;
    } else if (rm.offset >= -128 && rm.offset < 128) {
        modrm = 1 << 6;
    } else {
        modrm = 1 << 7;
    }
    modrm |= (reg.val & 7) << 3;
    modrm |= (rm.base_register & 7);
    inst_stream_push_byte(stream, modrm);

    if ((rm.base_register & 7) == 4) {
        u8 sib = 0;
        sib |= (4 << 3); // index
        sib |= 4;        // base
        inst_stream_push_byte(stream, sib);
    }

    if ((modrm >> 6) == 1) {
        u8 disp = (u8)((i8)rm.offset);
        inst_stream_push_byte(stream, disp);
    } else if ((modrm >> 6) == 2) {
        u32 disp = (u32)rm.offset;
        inst_stream_push_byte(stream, disp & 0xFF);
        inst_stream_push_byte(stream, (disp >> 8) & 0xFF);
        inst_stream_push_byte(stream, (disp >> 16) & 0xFF);
        inst_stream_push_byte(stream, (disp >> 24) & 0xFF);
    }
}

internal u32
codegen_amd64_emit_movi_rr(InstStream *stream, u8 dest, u8 src, u8 bytes) {
    u32 offset = stream->used;
    u8 opcode = bytes == 1 ? 0x8A : 0x8B;
    AMD64RegOperand reg = {.is_digit = false, .val = dest};
    codegen_amd64_emit_inst_rr(stream, opcode, bytes, reg, src);
    return offset;
}

internal u32
codegen_amd64_emit_movi_rm(InstStream *stream, u8 dest, AMD64Memory src, u8 bytes) {
    u32 offset = stream->used;
    u8 opcode = bytes == 1 ? 0x8A : 0x8B;
    AMD64RegOperand reg = {.is_digit = false, .val = dest};
    codegen_amd64_emit_inst_rm(stream, opcode, bytes, reg, src);
    return offset;
}

internal u32
codegen_amd64_emit_movi_ri(InstStream *stream, u8 dest, u64 imm, u8 bytes) {
    debug_assert(dest < 16, STR_LIT("codegen x64: invalid register"));
    debug_assert(is_pow2(bytes) && bytes <= 8, STR_LIT("codegen x64: invalid byte size"));

    u32 offset = stream->used;
    if (bytes == 2) {
        u8 prefix = 0x66;
        inst_stream_push_byte(stream, prefix);
    }

    u8 w = (bytes == 8);
    u8 r = 0;
    u8 b = ((dest >> 3) & 1);
    u8 x = 0;
    if (w || r || b || (bytes == 1 && dest >= 4 && dest <= 7)) {
        u8 rex = 0x40;
        rex |= (w << 3);
        rex |= (r << 2);
        rex |= (x << 1);
        rex |= b;
        inst_stream_push_byte(stream, rex);
    }

    u8 opcode = bytes == 1 ? 0xB0 : 0xB8;
    inst_stream_push_byte(stream, opcode + (dest & 7));

    for (u8 i = 0; i < bytes; i += 1) {
        inst_stream_push_byte(stream, ((imm >> (8 * i)) & 0xFF));
    }
    return offset;
}

internal u32
codegen_amd64_emit_movi_mr(InstStream *stream, AMD64Memory dest, u8 src, u8 bytes) {
    u32 offset = stream->used;
    u8 opcode = bytes == 1 ? 0x88 : 0x89;
    AMD64RegOperand reg = {.is_digit = false, .val = src};
    codegen_amd64_emit_inst_rm(stream, opcode, bytes, reg, dest);
    return offset;
}

internal u32
codegen_amd64_emit_addi_rr(InstStream *stream, u8 dest, u8 src, u8 bytes) {
    u32 offset = stream->used;
    u8 opcode = bytes == 1 ? 0x02 : 0x03;
    AMD64RegOperand reg = {.is_digit = false, .val = dest};
    codegen_amd64_emit_inst_rr(stream, opcode, bytes, reg, src);
    return offset;
}

internal u32
codegen_amd64_emit_sub_ri(InstStream *stream, u8 r, i32 imm, u8 bytes) {
    u32 offset = stream->used;

    // if imm >= -128 && imm < 128, we can use op opcode 0x83 to sign extend the imm
    u8 opcode = bytes == 1 ? 0x80 : 0x81;
    AMD64RegOperand reg = {.is_digit = true, .val = 5};
    codegen_amd64_emit_inst_rr(stream, opcode, bytes, reg, r);

    inst_stream_push_byte(stream, (imm & 0xFF));
    if (bytes >= 2) {
        inst_stream_push_byte(stream, ((imm >> 8) & 0xFF));
    }
    if (bytes >= 4) {
        inst_stream_push_byte(stream, ((imm >> 16) & 0xFF));
        inst_stream_push_byte(stream, ((imm >> 24) & 0xFF));
    }
    return offset;
}

internal u32
codegen_amd64_emit_lea_rm(InstStream *stream, u8 r, AMD64Memory mem) {
    u32 offset = stream->used;
    u8 opcode = 0x8D;
    AMD64RegOperand reg = {.is_digit = false, .val = r};
    codegen_amd64_emit_inst_rm(stream, opcode, 8, reg, mem);
    return offset;
}

internal u32
codegen_amd64_emit_push_r(InstStream *stream, u8 r) {
    debug_assert(r < 16, STR_LIT("codegen x64: invalid int register"));
    u32 offset = stream->used;
    if (r >= 8) {
        inst_stream_push_byte(stream, 0x41);
    }
    inst_stream_push_byte(stream, 0x50 + (r & 7));
    return offset;
}

internal u32
codegen_amd64_emit_ret(InstStream *stream) {
    u32 offset = stream->used;
    inst_stream_push_byte(stream, 0xC3);
    return offset;
}

internal u32
codegen_amd64_emit_pop_r(InstStream *stream, u8 r) {
    debug_assert(r < 16, STR_LIT("codegen x64: invalid int register"));
    u32 offset = stream->used;
    if (r >= 8) {
        inst_stream_push_byte(stream, 0x41);
    }
    inst_stream_push_byte(stream, 0x58 + (r & 7));
    return offset;
}

typedef enum {
    AMD64Value_None,
    AMD64Value_StackSlot,
    AMD64Value_StackAddr,
} AMD64ValueType;

typedef struct {
    AMD64ValueType type;
    union {
        i32 stack_offset;
    };
} AMD64Value;

internal void
codegen_load_constant(CodegenState *state, InstStream *stream, ConstantId id, AMD64Register reg) {
    Constant c = constant_get_info(state->constant_pool, id);
    u64 imm = 0;
    switch (c.format) {
        case ConstFormat_Invalid:
        case ConstFormat_Void: {
            debug_assert(false, STR_LIT("codegen x64: load constant invalid"));
        } break;

        case ConstFormat_Undefined: {
            imm = UNDEFINED_BITS;
        } break;

        case ConstFormat_Boolean: {
            imm = (u64)c.boolean;
        } break;

        case ConstFormat_Integer: {
            imm = (u64)c.integer;
        } break;

        case ConstFormat_Float: {
            imm = *(u64 *)&c.floating;
        } break;
    }

    Type t = type_pool_get_info(state->type_pool, c.type);
    CodegenTypeInfo type_info = codegen_get_type_info(t);

    if (reg.is_float) {
        debug_assert(type_info.format == CodegenType_Float,
                     STR_LIT("codegen x64: load non float in xmm"));
        debug_assert(false, STR_LIT("TODO: float amd64 instruction"));
    } else {
        codegen_amd64_emit_movi_ri(stream, reg.idx, imm, type_info.size_bytes);
    }
}

internal AMD64Memory
codegen_deref(CodegenState *state, InstStream *stream, AMD64Value *values, TirRefId ptr,
              u8 scratch) {
    AMD64Memory result;
    if (tir_ref_check_constant(ptr)) {
        ConstantId c_id = tir_ref_to_constant(ptr);
        AMD64Register reg = {.is_float = false, .idx = scratch};
        codegen_load_constant(state, stream, c_id, reg);
        result = (AMD64Memory){
            .base_register = scratch,
            .offset = 0,
        };
    } else {
        TirInstId addr_inst_id = tir_ref_to_inst(ptr);
        AMD64Value value = values[addr_inst_id.id];
        switch (value.type) {
            case AMD64Value_None: {
                debug_assert(false, STR_LIT("load on none"));
                result = (AMD64Memory){0};
            } break;

            case AMD64Value_StackAddr: {
                result = (AMD64Memory){
                    .base_register = AMD64_RBP,
                    .offset = value.stack_offset,
                };
            } break;

            case AMD64Value_StackSlot: {
                AMD64Memory addr_mem = {
                    .base_register = AMD64_RBP,
                    .offset = value.stack_offset,
                };
                codegen_amd64_emit_movi_rm(stream, scratch, addr_mem, 8);

                result = (AMD64Memory){
                    .base_register = scratch,
                    .offset = 0,
                };
            } break;
        }
    }
    return result;
}

#define AMD64_INST_STREAM_CAPACITY 8192

internal CodegenTypeInfo
codegen_ref_type_info(CodegenState *state, Tir *tir, TirRefId ref) {
    TypeId t_id;
    if (tir_ref_check_constant(ref)) {
        ConstantId c_id = tir_ref_to_constant(ref);
        Constant c = constant_get_info(state->constant_pool, c_id);
        t_id = c.type;
    } else {
        TirInstId inst_id = tir_ref_to_inst(ref);
        TirInst inst = tir_get_inst(tir, inst_id);
        t_id = inst.eval_type;
    }

    Type t = type_pool_get_info(state->type_pool, t_id);
    return codegen_get_type_info(t);
}

internal void
codegen_value_to_reg(CodegenState *state, InstStream *stream, AMD64Value *values, Tir *tir,
                     TirRefId ref, AMD64Register reg) {

    CodegenTypeInfo type_info = codegen_ref_type_info(state, tir, ref);
    if (tir_ref_check_constant(ref)) {
        ConstantId c_id = tir_ref_to_constant(ref);
        codegen_load_constant(state, stream, c_id, reg);
    } else {
        TirInstId val_inst_id = tir_ref_to_inst(ref);
        AMD64Value value = values[val_inst_id.id];
        switch (value.type) {
            case AMD64Value_None: {
                debug_assert(false, STR_LIT(""));
            } break;

            case AMD64Value_StackAddr: {
                debug_assert(type_info.size_bytes == 8,
                             STR_LIT("codegen x64: stack addr invalid size"));
                AMD64Memory mem = {
                    .base_register = AMD64_RBP,
                    .offset = value.stack_offset,
                };
                debug_assert(!reg.is_float, STR_LIT("codgen amd64: addr in float reg"));
                codegen_amd64_emit_lea_rm(stream, reg.idx, mem);
            } break;

            case AMD64Value_StackSlot: {
                AMD64Memory mem = {
                    .base_register = AMD64_RBP,
                    .offset = value.stack_offset,
                };
                if (reg.is_float) {
                    debug_assert(false, STR_LIT("TODO: load floats"));
                } else {
                    codegen_amd64_emit_movi_rm(stream, reg.idx, mem, type_info.size_bytes);
                }
            } break;
        }
    }
}

internal InstStream
codegen_fn(Arena *arena, CodegenState *state, FnId fn_id, Tir tir, TirBlock body) {
    Fn *fn = fn_table_get_fn(state->fn_table, fn_id);
    CallConvAssignResult call_conv_table =
        codegen_call_conv_assign_fn(arena, state->type_pool, fn->type);

    AMD64Value *values = arena_push_array(arena, AMD64Value, tir.inst_count);
    InstStream stream = {
        .bytes = arena_push_array(arena, u8, AMD64_INST_STREAM_CAPACITY),
        .used = 0,
        .capacity = AMD64_INST_STREAM_CAPACITY,
    };

    // fn prologue
    codegen_amd64_emit_push_r(&stream, AMD64_RBP);
    codegen_amd64_emit_movi_rr(&stream, AMD64_RBP, AMD64_RSP, 8);

    // the imm value to be updated at end with the actual stack size
    u32 patch_offset = codegen_amd64_emit_sub_ri(&stream, AMD64_RSP, 0xFAFAFA0, 8);

    // fn body
    u32 cur_offset = 0;
    for (u32 i = 0; i < body.count; i += 1) {
        TirInstId inst_id = tir_get_block_inst(&tir, body, i);
        TirInst inst = tir_get_inst(&tir, inst_id);
        switch (inst.type) {
            case Tir_FnArg: {
                CallConvLoc arg_loc = call_conv_table.args[inst.fn_arg_idx];
                switch (arg_loc.type) {
                    case CallConvLoc_Register: {
                        cur_offset += arg_loc.size_bytes;
                        cur_offset = (u32)align_up(cur_offset, arg_loc.align_bytes);
                        values[inst_id.id] = (AMD64Value){
                            .type = AMD64Value_StackSlot,
                            .stack_offset = -(i32)cur_offset,

                        };
                        AMD64Memory stack_slot = {
                            .base_register = AMD64_RBP,
                            .offset = -(i32)cur_offset,
                        };
                        if (arg_loc.register_info.is_float) {
                            debug_assert(false, STR_LIT("TODO: float mov from xmm to memory"));
                        } else {
                            codegen_amd64_emit_movi_mr(&stream, stack_slot,
                                                       arg_loc.register_info.idx,
                                                       arg_loc.size_bytes);
                        }
                    } break;

                    case CallConvLoc_Memory: {
                        values[inst_id.id] = (AMD64Value){
                            .type = AMD64Value_StackSlot,
                            .stack_offset = (i32)(16 + arg_loc.memory_offset),
                        };
                    } break;

                    case CallConvLoc_None: {
                        UNREACHABLE;
                    } break;
                }
            } break;

            case Tir_Ret: {
                CallConvLoc loc = call_conv_table.ret;
                CodegenTypeInfo type_info = codegen_ref_type_info(state, &tir, inst.ret_value);
                switch (loc.type) {
                    case CallConvLoc_None: {
                        debug_assert(type_info.format == CodegenType_Void,
                                     STR_LIT("codegen x64: call conv and ret type mismatch"));
                    } break;

                    case CallConvLoc_Memory: {
                        debug_assert(false, STR_LIT("TODO: struct memory returns"));
                    } break;

                    case CallConvLoc_Register: {
                        codegen_value_to_reg(state, &stream, values, &tir, inst.ret_value,
                                             loc.register_info);
                    } break;
                }

                // fn epilogue
                codegen_amd64_emit_movi_rr(&stream, AMD64_RSP, AMD64_RBP, 8);
                codegen_amd64_emit_pop_r(&stream, AMD64_RBP);
                codegen_amd64_emit_ret(&stream);
            } break;

            case Tir_Alloc: {
                Type t = type_pool_get_info(state->type_pool, inst.alloc_type);
                CodegenTypeInfo type_info = codegen_get_type_info(t);
                debug_assert(type_info.size_bytes > 0, STR_LIT("alloc zero type"));

                cur_offset += type_info.size_bytes;
                cur_offset = (u32)align_up(cur_offset, type_info.align_bytes);
                values[inst_id.id] = (AMD64Value){
                    .type = AMD64Value_StackAddr,
                    .stack_offset = -(i32)cur_offset,
                };
            } break;

            case Tir_Load: {
                Type t = type_pool_get_info(state->type_pool, inst.eval_type);
                CodegenTypeInfo type_info = codegen_get_type_info(t);

                AMD64Memory deref =
                    codegen_deref(state, &stream, values, inst.load_addr, AMD64_RCX);
                codegen_amd64_emit_movi_rm(&stream, AMD64_RAX, deref, type_info.size_bytes);

                cur_offset += type_info.size_bytes;
                cur_offset = (u32)align_up(cur_offset, type_info.align_bytes);
                values[inst_id.id] = (AMD64Value){
                    .type = AMD64Value_StackSlot,
                    .stack_offset = -(i32)cur_offset,
                };
                AMD64Memory stack_slot = {
                    .base_register = AMD64_RBP,
                    .offset = -(i32)cur_offset,
                };
                codegen_amd64_emit_movi_mr(&stream, stack_slot, AMD64_RAX, type_info.size_bytes);
            } break;

            case Tir_Store: {
                AMD64Register reg = {.is_float = false, .idx = AMD64_RAX};
                codegen_value_to_reg(state, &stream, values, &tir, inst.store.rhs, reg);
                AMD64Memory deref =
                    codegen_deref(state, &stream, values, inst.store.lhs, AMD64_RCX);

                CodegenTypeInfo type_info = codegen_ref_type_info(state, &tir, inst.store.rhs);
                codegen_amd64_emit_movi_mr(&stream, deref, AMD64_RAX, type_info.size_bytes);
            } break;

            case Tir_Add: {
                Type t = type_pool_get_info(state->type_pool, inst.eval_type);
                CodegenTypeInfo type_info = codegen_get_type_info(t);
                switch (type_info.format) {
                    case CodegenType_Void: {
                        debug_assert(false, STR_LIT("codegen x64: add on void"));
                    } break;

                    case CodegenType_Int: {
                        AMD64Register lhs = {.is_float = false, .idx = AMD64_RAX};
                        codegen_value_to_reg(state, &stream, values, &tir, inst.bin_op.lhs, lhs);
                        AMD64Register rhs = {.is_float = false, .idx = AMD64_RCX};
                        codegen_value_to_reg(state, &stream, values, &tir, inst.bin_op.rhs, rhs);
                        codegen_amd64_emit_addi_rr(&stream, AMD64_RAX, AMD64_RCX,
                                                   type_info.size_bytes);
                    } break;

                    case CodegenType_Float: {
                        debug_assert(false, STR_LIT("TODO: float adds"));
                    } break;
                }
                cur_offset += type_info.size_bytes;
                cur_offset = (u32)align_up(cur_offset, type_info.align_bytes);
                values[inst_id.id] = (AMD64Value){
                    .type = AMD64Value_StackSlot,
                    .stack_offset = -(i32)cur_offset,
                };
                AMD64Memory stack_slot = {
                    .base_register = AMD64_RBP,
                    .offset = -(i32)cur_offset,
                };
                codegen_amd64_emit_movi_mr(&stream, stack_slot, AMD64_RAX, type_info.size_bytes);
            } break;

            case Tir_Subtract:
            case Tir_Div:
            case Tir_Mul:
            case Tir_Mod: {
                debug_assert(false, STR_LIT("TODO: codegen arithmatic"));
            } break;
        }
    }

    cur_offset = (u32)align_up(cur_offset, 16);
    {
        u32 stream_len = stream.used;
        stream.used = patch_offset;
        codegen_amd64_emit_sub_ri(&stream, AMD64_RSP, (i32)cur_offset, 8);
        debug_assert(stream.used == patch_offset + 7, STR_LIT("codegen x64: stack patch invalid"));
        stream.used = stream_len;
    }

    Symbol symbol = {
        .name = fn->name,
        .align_bytes = 16,
        .is_exported = true,
        .section_id = ObjSection_Text,
        .type = SymbolType_Fn,
        .inst_stream = stream,
    };
    // TODO: store this symbol id, so we can find it via TIR refs
    symbol_table_alloc(state->symbol_table, symbol);

    // debug
    inst_stream_print(&stream);
    return stream;
}
