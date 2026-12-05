typedef struct {
    u32 name;
    u8 info; // (binding << 4) | type
    u8 other;
    u16 shndx;
    u64 value;
    u64 size;
} ElfSymbol;

typedef enum {
    ElfSymbolBinding_Local = 0,
    ElfSymbolBinding_Global = 1,
} ElfSymbolbBinding;

typedef enum {
    ElfSymbolType_NoType = 0,
    ElfSymbolType_Object = 1,
    ElfSymbolType_Func = 2,
    ElfSymbolType_Section = 3,
} ElfSymbolType;

typedef struct {
    u32 name;
    u32 type;
    u64 flags;
    u64 addr;
    u64 offset;
    u64 size;
    u32 link;
    u32 info;
    u64 addr_align;
    u64 ent_size;
} ElfSectionHeader;

typedef struct {
    u8 ident[16];  // 7F 'E' 'L' 'F', class=2, data=1, version=1, osabi=0, abiver=0, 7 zero bytes
    u16 type;      // 1   = ET_REL (relocatable)
    u16 machine;   // 62  = EM_X86_64
    u32 version;   // 1
    u64 entry;     // 0   (no entry point in a .o)
    u64 phoff;     // 0   (no program headers)
    u64 shoff;     // file offset of the section header table
    u32 flags;     // 0
    u16 ehsize;    // 64
    u16 phentsize; // 0
    u16 phnum;     // 0
    u16 shentsize; // 64
    u16 shnum;     // number of sections (5)
    u16 shstrndx;  // index of .shstrtab (4)
} ElfHeader;

internal void
arena_push_buffer(Arena *arena, Buffer buf) {
    for (u32 i = 0; i < buf.len; i += 1) {
        *arena_push_struct(arena, u8) = buf.bytes[i];
    }
}

internal void
elf_write_object(Arena *arena, SymbolTable *symbol_table) {
    u8 *text_bytes = arena_peek_struct(arena, u8);
    u32 text_len = 0;
    for (u32 i = 1; i < symbol_table->count; i += 1) {
        Symbol *symbol = &symbol_table->symbols[i];
        switch (symbol->type) {
            case SymbolType_Fn: {
                InstStream stream = symbol->inst_stream;

                // align to 16
                u32 old_len = text_len;
                text_len = (u32)align_up(text_len, 16);
                for (u32 i = old_len; i < text_len; i += 1) {
                    *arena_push_struct(arena, u8) = 0xCC;
                }

                symbol->section_offset = text_len;
                symbol->section_size = stream.used;
                for (u32 i = 0; i < stream.used; i += 1) {
                    *arena_push_struct(arena, u8) = stream.bytes[i];
                }
                text_len += stream.used;
            } break;
        }
    }

    u8 *strtab_bytes = arena_peek_struct(arena, u8);
    u32 strtab_len = 1;
    *arena_push_struct(arena, u8) = 0;
    for (u32 i = 1; i < symbol_table->count; i += 1) {
        Symbol *symbol = &symbol_table->symbols[i];
        if (symbol->name.len != 0) {
            symbol->name_offset = strtab_len;
            symbol->name_size = (u32)(symbol->name.len + 1);
            for (u32 i = 0; i < symbol->name.len; i += 1) {
                *arena_push_struct(arena, u8) = symbol->name.bytes[i];
            }
            *arena_push_struct(arena, u8) = 0;
            strtab_len += symbol->name.len + 1;
        }
    }

    ElfSymbol *symbols = arena_peek_struct(arena, ElfSymbol);
    u32 symbol_len = 1;
    *arena_push_struct(arena, ElfSymbol) = (ElfSymbol){0};
    for (u32 i = 1; i < symbol_table->count; i += 1) {
        Symbol *symbol = &symbol_table->symbols[i];
        if (symbol->name.len != 0) {
            ElfSymbolType elf_type = ElfSymbolType_NoType;
            switch (symbol->type) {
                case SymbolType_Fn: {
                    elf_type = ElfSymbolType_Func;
                } break;
            }

            ElfSymbolbBinding binding = ElfSymbolBinding_Global;
            ElfSymbol elf_symbol = {
                .name = symbol->name_offset,
                .info = (u8)((binding << 4) | (elf_type)),
                .other = 0,
                .shndx = 1, // TODO: check this later
                .value = symbol->section_offset,
                .size = symbol->section_size,
            };
            *arena_push_struct(arena, ElfSymbol) = elf_symbol;
            symbol_len += 1;
        }
    }

    u8 *shstrtab_bytes = arena_peek_struct(arena, u8);
    u32 shstrtab_len = 1;
    *arena_push_struct(arena, u8) = 0;

    u32 text_name_offset = shstrtab_len;
    Buffer text_name = STR_LIT(".text");
    arena_push_buffer(arena, text_name);
    *arena_push_struct(arena, u8) = 0;
    shstrtab_len += text_name.len + 1;

    u32 symtab_name_offset = shstrtab_len;
    Buffer symtab_name = STR_LIT(".symtab");
    arena_push_buffer(arena, symtab_name);
    *arena_push_struct(arena, u8) = 0;
    shstrtab_len += symtab_name.len + 1;

    u32 strtab_name_offset = shstrtab_len;
    Buffer strtab_name = STR_LIT(".strtab");
    arena_push_buffer(arena, strtab_name);
    *arena_push_struct(arena, u8) = 0;
    shstrtab_len += strtab_name.len + 1;

    u32 shstrtab_name_offset = shstrtab_len;
    Buffer shstrtab_name = STR_LIT(".shstrtab");
    arena_push_buffer(arena, shstrtab_name);
    *arena_push_struct(arena, u8) = 0;
    shstrtab_len += shstrtab_name.len + 1;
}
