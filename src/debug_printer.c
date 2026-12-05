internal void
print_operator(Operator op) {
    switch (op) {
        case Op_Add: {
            printf("+");
        } break;

        case Op_Negate:
        case Op_Subtract: {
            printf("-");
        } break;

        case Op_Mul: {
            printf("*");
        } break;

        case Op_Div: {
            printf("/");
        } break;

        case Op_Mod: {
            printf("%%");
        } break;

        case Op_Invalid: {
            UNREACHABLE;
        } break;
    }
}

internal Buffer tree_fmt_self_middle = STR_LIT("├── ");
internal Buffer tree_fmt_self_last = STR_LIT("└── ");

internal Buffer tree_fmt_child_middle = STR_LIT("│   ");
internal Buffer tree_fmt_child_last = STR_LIT("    ");

internal u8 ast_print_buf[2048];

internal void
ast_print_tree(Ast *ast, InternPool *intern_pool, AstNodeId node_id, u32 prefix_len, b32 is_last) {
    debug_assert(node_id.id != AST_NULL.id, STR_LIT("print null ast node"));

    Buffer child_fmt = is_last ? tree_fmt_child_last : tree_fmt_child_middle;
    for (u32 i = 0; i < child_fmt.len; i += 1) {
        debug_assert(prefix_len + i < ARRAY_COUNT(ast_print_buf), STR_LIT("ast print buf OOM"));
        ast_print_buf[prefix_len + i] = child_fmt.bytes[i];
    }
    u32 child_prefix_len = prefix_len + (u32)child_fmt.len;

    Buffer self_fmt = is_last ? tree_fmt_self_last : tree_fmt_self_middle;
    printf("%.*s%.*s", (int)prefix_len, ast_print_buf, (int)self_fmt.len, self_fmt.bytes);

    if (node_id.id == AST_POISON.id) {
        printf("POISON\n");
        return;
    }
    AstNode node = ast_get_node(ast, node_id);
    switch (node.type) {
        case Ast_ConstDecl: {
            Buffer name = intern_pool_get_string(intern_pool, node.decl.name);
            printf("const: %.*s\n", (int)name.len, name.bytes);
            if (node.decl.type.id != AST_NULL.id) {
                ast_print_tree(ast, intern_pool, node.decl.type, child_prefix_len, false);
            }
            ast_print_tree(ast, intern_pool, node.decl.value, child_prefix_len, true);
        } break;

        case Ast_VarDecl: {
            Buffer name = intern_pool_get_string(intern_pool, node.decl.name);
            printf("var: %.*s\n", (int)name.len, name.bytes);
            if (node.decl.type.id != AST_NULL.id) {
                ast_print_tree(ast, intern_pool, node.decl.type, child_prefix_len, false);
            }
            ast_print_tree(ast, intern_pool, node.decl.value, child_prefix_len, true);
        } break;

        case Ast_Identifier: {
            Buffer name = intern_pool_get_string(intern_pool, node.identifier);
            printf("identifier: %.*s\n", (int)name.len, name.bytes);
        } break;

        case Ast_FnType: {
            printf("fn_type\n");
            for (u32 i = 0; i < node.fn_type.args.count; i += 1) {
                AstNodeId arg_node = ast_get_list_node(ast, node.fn_type.args, i);
                ast_print_tree(ast, intern_pool, arg_node, child_prefix_len, false);
            }
            ast_print_tree(ast, intern_pool, node.fn_type.ret_type, child_prefix_len, true);
        } break;

        case Ast_FnArg: {
            Buffer arg_name = intern_pool_get_string(intern_pool, node.fn_arg.name);
            printf("fn_arg: %.*s\n", (int)arg_name.len, arg_name.bytes);
            ast_print_tree(ast, intern_pool, node.fn_arg.type, child_prefix_len, true);
        } break;

        case Ast_Ret: {
            printf("return\n");
            ast_print_tree(ast, intern_pool, node.ret_value, child_prefix_len, true);
        } break;

        case Ast_PrefixOp: {
            printf("prefix_op: ");
            print_operator(node.prefix_op.op);
            printf("\n");
            ast_print_tree(ast, intern_pool, node.prefix_op.value, child_prefix_len, true);
        } break;

        case Ast_InfixOp: {
            printf("infix_op: ");
            print_operator(node.infix_op.op);
            printf("\n");
            ast_print_tree(ast, intern_pool, node.infix_op.lhs, child_prefix_len, false);
            ast_print_tree(ast, intern_pool, node.infix_op.rhs, child_prefix_len, true);
        } break;

        case Ast_Assign: {
            printf("assignment\n");
            ast_print_tree(ast, intern_pool, node.assign.lhs, child_prefix_len, false);
            ast_print_tree(ast, intern_pool, node.assign.rhs, child_prefix_len, true);
        } break;

        case Ast_FnLit: {
            printf("fn_lit\n");
            ast_print_tree(ast, intern_pool, node.fn_lit.type, child_prefix_len,
                           node.fn_lit.body.count == 0);
            for (u32 i = 0; i < node.fn_lit.body.count; i += 1) {
                AstNodeId block_node = ast_get_list_node(ast, node.fn_lit.body, i);
                ast_print_tree(ast, intern_pool, block_node, child_prefix_len,
                               i == node.fn_lit.body.count - 1);
            }
        } break;

        case Ast_BoolLit: {
            printf("bool_lit: %d\n", node.bool_lit);
        } break;

        case Ast_NumLit: {
            printf("num_lit: %li\n", node.num_lit);
        } break;

        case Ast_UndefLit: {
            printf("undef_lit\n");
        } break;
    }
}
internal Buffer uir_fmt_indent = STR_LIT("    ");

internal void
uir_print(Uir *uir, InternPool *intern_pool, UirInstId inst_id, u32 indent) {
    debug_assert(inst_id.id != UIR_NULL.id, STR_LIT("uir null inst print"));
    for (u32 i = 0; i < indent; i += 1) {
        printf("%.*s", (int)uir_fmt_indent.len, uir_fmt_indent.bytes);
    }
    if (inst_id.id == UIR_POISON.id) {
        printf("POISON\n");
        return;
    }

    printf("%%%d = ", inst_id.id);
    UirInst inst = uir_get_inst(uir, inst_id);
    switch (inst.type) {
        case Uir_CompBlock: {
            printf("comp_block {\n");
            for (u32 i = 0; i < inst.block.count; i += 1) {
                UirInstId child = uir_get_block_inst_id(uir, inst.block, i);
                uir_print(uir, intern_pool, child, indent + 1);
            }
            for (u32 i = 0; i < indent; i += 1) {
                printf("%.*s", (int)uir_fmt_indent.len, uir_fmt_indent.bytes);
            }
            printf("}\n");
        } break;

        case Uir_FnLit: {
            printf("fn_lit %%%d {\n", inst.fn_lit.fn_type.id);
            for (u32 i = 0; i < inst.fn_lit.body.count; i += 1) {
                UirInstId child = uir_get_block_inst_id(uir, inst.fn_lit.body, i);
                uir_print(uir, intern_pool, child, indent + 1);
            }
            for (u32 i = 0; i < indent; i += 1) {
                printf("%.*s", (int)uir_fmt_indent.len, uir_fmt_indent.bytes);
            }
            printf("}\n");
        } break;

        case Uir_FnArg: {
            printf("fn_arg #%d\n", inst.fn_arg_idx);
        } break;

        case Uir_FnType: {
            printf("fn_type ( ");
            for (u32 i = 0; i < inst.fn_type.args.count; i += 1) {
                UirInstId arg_id = uir_get_block_inst_id(uir, inst.fn_type.args, i);
                printf("%%%d ", arg_id.id);
            }
            printf(") %%%d\n", inst.fn_type.ret_type.id);
        } break;

        case Uir_VoidLit: {
            printf("void_lit\n");
        } break;

        case Uir_NumLit: {
            printf("num_lit #%li\n", inst.num_lit);
        } break;

        case Uir_BoolLit: {
            printf("bool_lit #");
            if (inst.bool_lit) {
                printf("true\n");
            } else {
                printf("false\n");
            };
        } break;

        case Uir_UndefLit: {
            printf("undef_lit\n");
        } break;

        case Uir_Coerce: {
            printf("coerce (%%%d) %%%d\n", inst.coerce.type.id, inst.coerce.value.id);
        } break;

        case Uir_TypeOf: {
            printf("type_of %%%d\n", inst.type_of.id);
        } break;

        case Uir_PrefixOp: {
            printf("prefix_op ");
            print_operator(inst.prefix_op.op);
            printf(" %%%d\n", inst.prefix_op.value.id);
        } break;

        case Uir_InfixOp: {
            printf("infix_op %%%d ", inst.infix_op.lhs.id);
            print_operator(inst.infix_op.op);
            printf(" %%%d\n", inst.infix_op.rhs.id);
        } break;

        case Uir_GlobalValue: {
            Buffer name = intern_pool_get_string(intern_pool, inst.global);
            printf("global_value #%.*s\n", (int)name.len, name.bytes);
        } break;

        case Uir_GlobalPointer: {
            Buffer name = intern_pool_get_string(intern_pool, inst.global);
            printf("global_ptr #%.*s\n", (int)name.len, name.bytes);
        } break;

        case Uir_Alloc: {
            printf("alloc %%%d\n", inst.alloc_type.id);
        } break;

        case Uir_Load: {
            printf("load %%%d\n", inst.load.id);
        } break;

        case Uir_Store: {
            printf("store %%%d %%%d\n", inst.store.lhs.id, inst.store.rhs.id);
        } break;

        case Uir_BreakImplicit:
        case Uir_Break: {
            printf("break :%%%d %%%d\n", inst.break_block.block_id.id, inst.break_block.value.id);
        } break;

        case Uir_RetImplicit:
        case Uir_Ret: {
            printf("return %%%d\n", inst.ret.id);
        } break;

        case Uir_Null:
            UNREACHABLE;
            break;
    }
}

internal void
type_print(TypePool *pool, TypeId id) {
    Type type = type_pool_get_info(pool, id);
    switch (type.format) {
        case TypeFormat_None: {
            printf("none");
        } break;

        case TypeFormat_Void: {
            printf("void");
        } break;

        case TypeFormat_NoReturn: {
            printf("noreturn");
        } break;

        case TypeFormat_TypeId: {
            printf("typeid");
        } break;

        case TypeFormat_Bool: {
            printf("bool");
        } break;

        case TypeFormat_CompUndef: {
            printf("comp_undef");
        } break;

        case TypeFormat_CompInt: {
            printf("comp_int");
        } break;

        case TypeFormat_CompFloat: {
            printf("comp_float");
        } break;

        case TypeFormat_Isize: {
            printf("isize");
        } break;

        case TypeFormat_Usize: {
            printf("usize");
        } break;

        case TypeFormat_Float: {
            switch (type.float_format) {
                case Float_32: {
                    printf("f32");
                } break;

                case Float_64: {
                    printf("f64");
                } break;
            }
        } break;

        case TypeFormat_FixedInt: {
            if (type.fixed_int.is_signed) {
                printf("i");
            } else {
                printf("u");
            }
            printf("%d", type.fixed_int.width);
        } break;

        case TypeFormat_Fn: {
            printf("fn ( ");
            for (u32 i = 0; i < type.fn.args.count; i += 1) {
                TypeId arg = type_pool_get_block_type(pool, type.fn.args, i);
                type_print(pool, arg);
                printf(" ");
            }
            printf(") ");
            type_print(pool, type.fn.ret);
        } break;

        case TypeFormat_Ptr: {
            printf("*");
            type_print(pool, type.ptr_info.to);
        } break;
    }
}

internal void
constant_print(ConstantPool *const_pool, TypePool *type_pool, ConstantId id) {
    Constant c = constant_get_info(const_pool, id);
    type_print(type_pool, c.type);
    printf(": ");
    switch (c.format) {
        case ConstFormat_Invalid: {
            debug_assert(false, STR_LIT("print null constant"));
        } break;

        case ConstFormat_Void: {
            printf("void");
        } break;

        case ConstFormat_Undefined: {
            printf("undef");
        } break;

        case ConstFormat_Boolean: {
            if (c.boolean) {
                printf("true");
            } else {
                printf("false");
            }
        } break;

        case ConstFormat_Integer: {
            printf("%li", c.integer);
        } break;

        case ConstFormat_Float: {
            printf("%f", c.floating);
        } break;
    }
}

internal void
tir_print_ref(TypePool *type_pool, ConstantPool *const_pool, TirRefId ref) {
    if (tir_ref_check_constant(ref)) {
        ConstantId const_id = tir_ref_to_constant(ref);
        printf("#(");
        constant_print(const_pool, type_pool, const_id);
        printf(")");
    } else {
        TirInstId inst_id = tir_ref_to_inst(ref);
        printf("%%%d", inst_id.id);
    }
}

internal void
tir_print(Tir *tir, TypePool *type_pool, ConstantPool *const_pool, TirInstId inst_id, u32 indent) {
    debug_assert(inst_id.id != TIR_NULL.id, STR_LIT("tir null inst print"));
    for (u32 i = 0; i < indent; i += 1) {
        printf("%.*s", (int)uir_fmt_indent.len, uir_fmt_indent.bytes);
    }

    TirInst inst = tir_get_inst(tir, inst_id);
    printf("%%%d: ", inst_id.id);
    type_print(type_pool, inst.eval_type);
    printf(" = ");
    switch (inst.type) {
        case Tir_Alloc: {
            printf("alloc ");
            type_print(type_pool, inst.alloc_type);
        } break;

        case Tir_Store: {
            printf("store ");
            tir_print_ref(type_pool, const_pool, inst.store.lhs);
            printf(" ");
            tir_print_ref(type_pool, const_pool, inst.store.rhs);
        } break;

        case Tir_Load: {
            printf("load ");
            tir_print_ref(type_pool, const_pool, inst.load_addr);
        } break;

        case Tir_Ret: {
            printf("return ");
            tir_print_ref(type_pool, const_pool, inst.ret_value);
        } break;

        case Tir_FnArg: {
            printf("arg #%d", inst.fn_arg_idx);
        } break;

        case Tir_Add: {
            printf("add ");
            tir_print_ref(type_pool, const_pool, inst.bin_op.lhs);
            printf(" ");
            tir_print_ref(type_pool, const_pool, inst.bin_op.rhs);
        } break;

        case Tir_Subtract: {
            printf("sub ");
            tir_print_ref(type_pool, const_pool, inst.bin_op.lhs);
            printf(" ");
            tir_print_ref(type_pool, const_pool, inst.bin_op.rhs);
        } break;

        case Tir_Mul: {
            printf("mul ");
            tir_print_ref(type_pool, const_pool, inst.bin_op.lhs);
            printf(" ");
            tir_print_ref(type_pool, const_pool, inst.bin_op.rhs);
        } break;

        case Tir_Div: {
            printf("div ");
            tir_print_ref(type_pool, const_pool, inst.bin_op.lhs);
            printf(" ");
            tir_print_ref(type_pool, const_pool, inst.bin_op.rhs);
        } break;

        case Tir_Mod: {
            printf("mod ");
            tir_print_ref(type_pool, const_pool, inst.bin_op.lhs);
            printf(" ");
            tir_print_ref(type_pool, const_pool, inst.bin_op.rhs);
        } break;
    }
    printf("\n");
}

internal void
eval_value_print(TypePool *type_pool, EvalValue val) {
    if (val.format != EvalValue_Pending && val.format != EvalValue_Poison) {
        type_print(type_pool, val.type);
    }
    switch (val.format) {
        case EvalValue_Pending: {
            printf("Pending");
        } break;

        case EvalValue_Poison: {
            printf("Poison");
        } break;

        case EvalValue_NoReturn: {
        } break;

        case EvalValue_Void: {
        } break;

        case EvalValue_Undef: {
            printf(" = Undefined");
        } break;

        case EvalValue_Bool: {
            if (val.boolean) {
                printf(" = true");
            } else {
                printf(" = false");
            }
        } break;

        case EvalValue_Int: {
            printf(" = %li", val.integer);
        } break;

        case EvalValue_Type: {
            printf(" = ");
            type_print(type_pool, val.type_val);
        } break;

        case EvalValue_FnLit: {
            printf(" = #%d", val.fn_lit.id);
        } break;

        case EvalValue_Runtime: {
            printf(" = TIR %%%d", val.runtime.id);
        } break;
    }
}

internal void
eval_frame_print(TypePool *type_pool, EvalFrame *frame) {
    for (u32 i = 2; i < frame->uir.inst_count; i += 1) {
        printf("%%%d: ", i);
        eval_value_print(type_pool, frame->values[i]);
        printf("\n");
    }
    printf("\n");
}

internal void
inst_stream_print(InstStream *stream) {
    printf("Asm: \n");
    FILE *p = popen("llvm-mc --disassemble -triple=x86_64 -output-asm-variant=1", "w");
    for (u32 i = 0; i < stream->used; i += 1)
        fprintf(p, "0x%02x ", stream->bytes[i]);
    pclose(p);
    printf("\n");
}
