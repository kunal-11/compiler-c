#include "compiler.h"

#include "intern_pool.c"
#include "lexer.c"
#include "parser.c"
#include "uir.c"
#include "type_pool.c"
#include "const_pool.c"
#include "namespace.c"

#include "debug_printer.c"

#include "codegen.c"
#include "elf_writer.c"
#include "analysis.c"
