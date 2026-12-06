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
    char *name;
    ElfSectionHeader header;
} ElfSection;

typedef struct {
    u8 ident[16];
    u16 type;
    u16 machine;
    u32 version;
    u64 entry;
    u64 phoff;
    u64 shoff;
    u32 flags;
    u16 ehsize;
    u16 phentsize;
    u16 phnum;
    u16 shentsize;
    u16 shnum;
    u16 shstrndx;
} ElfHeader;

char *output = "testdata/mod1/test.o";
u8 null_byte = 0;

internal u32
elf_align_file(FILE *file, u32 align) {
    u8 pad_byte = 0xCC;
    u32 pads = 0;
    while (ftell(file) % align != 0) {
        fwrite(&pad_byte, 1, 1, file);
        pads += 1;
    }
    return pads;
}

internal void
elf_write_object(SymbolTable *symbol_table) {
    FILE *file = fopen(output, "wb");
    if (file == 0) {
        debug_log_error(STR_LIT("open output file failed"));
        goto cleanup;
    }

    // leave space for elf header
    if (fseek(file, sizeof(ElfHeader), SEEK_SET) != 0) {
        debug_log_error(STR_LIT("object file seek failed"));
        goto cleanup;
    }

    // write text section
    u64 text_offset = (u64)ftell(file);
    usize text_len = 0;
    for (u32 i = 1; i < symbol_table->count; i += 1) {
        Symbol *symbol = &symbol_table->symbols[i];
        switch (symbol->type) {
            case SymbolType_Fn: {
                InstStream stream = symbol->inst_stream;
                text_len += elf_align_file(file, 16);

                symbol->section_offset = text_len;
                symbol->section_size = stream.used;
                fwrite(stream.bytes, 1, stream.used, file);
                text_len += stream.used;
            } break;
        }
    }

    // write symbol names
    u64 strtab_offset = (u64)ftell(file);
    u32 strtab_len = 1;
    fwrite(&null_byte, 1, 1, file);
    for (u32 i = 1; i < symbol_table->count; i += 1) {
        Symbol *symbol = &symbol_table->symbols[i];
        if (symbol->name.len != 0) {
            symbol->name_offset = strtab_len;
            symbol->name_size = (u32)(symbol->name.len + 1);
            fwrite(symbol->name.bytes, 1, symbol->name.len, file);
            fwrite(&null_byte, 1, 1, file);
            strtab_len += symbol->name.len + 1;
        }
    }

    // write symbol table
    elf_align_file(file, __alignof__(ElfSymbol));
    u64 symtab_offset = (u64)ftell(file);
    u32 symbol_count = 1;
    ElfSymbol null_symbol = (ElfSymbol){0};
    fwrite(&null_symbol, sizeof(ElfSymbol), 1, file);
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
            fwrite(&elf_symbol, sizeof(ElfSymbol), 1, file);
            symbol_count += 1;
        }
    }

    // write section names
    u64 shstrtab_offset = (u64)ftell(file);
    u32 shstrtab_len = 1;
    fwrite(&null_byte, 1, 1, file);

    u32 text_name_offset = shstrtab_len;
    fwrite(".text", 1, sizeof(".text"), file);
    shstrtab_len += sizeof(".text");

    u32 symtab_name_offset = shstrtab_len;
    fwrite(".symtab", 1, sizeof(".symtab"), file);
    shstrtab_len += sizeof(".symtab");

    u32 strtab_name_offset = shstrtab_len;
    fwrite(".strtab", 1, sizeof(".strtab"), file);
    shstrtab_len += sizeof(".strtab");

    u32 shstrtab_name_offset = shstrtab_len;
    fwrite(".shstrtab", 1, sizeof(".shstrtab"), file);
    shstrtab_len += sizeof(".shstrtab");

    // write section headers
    elf_align_file(file, __alignof__(ElfSectionHeader));
    u64 sh_offset = (u64)ftell(file);
    ElfSectionHeader null_section = {0};
    fwrite(&null_section, sizeof(ElfSectionHeader), 1, file);

    ElfSectionHeader text_header = {
        .name = text_name_offset,
        .type = 1,  // SHT_PROGBITS
        .flags = 6, // SHF_ALLOC | SHF_EXECINSTR
        .offset = text_offset,
        .size = text_len,
        .addr_align = 16,
    };
    fwrite(&text_header, sizeof(ElfSectionHeader), 1, file);

    ElfSectionHeader symtab_header = {
        .name = symtab_name_offset,
        .type = 2, // SHT_SYMTAB
        .offset = symtab_offset,
        .size = symbol_count * sizeof(ElfSymbol),
        .link = 3, // index of strtab
        .info = 1, // index of first global symbol
        .addr_align = __alignof__(ElfSymbol),
        .ent_size = sizeof(ElfSymbol),
    };
    fwrite(&symtab_header, sizeof(ElfSectionHeader), 1, file);

    ElfSectionHeader strtab_header = {
        .name = strtab_name_offset,
        .type = 3, // SHT_STRTAB
        .offset = strtab_offset,
        .size = strtab_len,
        .addr_align = 1,
    };
    fwrite(&strtab_header, sizeof(ElfSectionHeader), 1, file);

    ElfSectionHeader shstrtab_header = {
        .name = shstrtab_name_offset,
        .type = 3, // SHT_STRTAB
        .offset = shstrtab_offset,
        .size = shstrtab_len,
        .addr_align = 1,
    };
    fwrite(&shstrtab_header, sizeof(ElfSectionHeader), 1, file);

    if (fseek(file, 0, SEEK_SET) != 0) {
        debug_log_error(STR_LIT("object file seek failed"));
        goto cleanup;
    }

    ElfHeader header = {
        .ident = {0x7F, 'E', 'L', 'F', 2, 1, 1, 0},
        .type = 1,     // ET_REL
        .machine = 62, // EM_X86_64
        .version = 1,
        .shoff = sh_offset,
        .ehsize = sizeof(ElfHeader),
        .shentsize = sizeof(ElfSectionHeader),
        .shnum = 5,
        .shstrndx = 4,
    };
    fwrite(&header, sizeof(ElfHeader), 1, file);

    if (ferror(file) != 0) {
        debug_log_error(STR_LIT("error writing object file"));
    }
cleanup:
    if (file != 0) {
        fclose(file);
    }
}
