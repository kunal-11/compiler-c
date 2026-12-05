// eval value
typedef enum {
    EvalValue_Pending,
    EvalValue_Poison,

    EvalValue_NoReturn,
    EvalValue_Void,
    EvalValue_Undef,
    EvalValue_Int,
    EvalValue_Bool,
    EvalValue_Type,
    EvalValue_FnLit,

    EvalValue_Runtime,
} EvalValueFormat;

typedef struct EvalValue {
    EvalValueFormat format;
    TypeId type;
    union {
        i64 integer;
        b32 boolean;
        TypeId type_val;
        FnId fn_lit;
        TirInstId runtime;
    };
} EvalValue;

#define EVAL_VALUE_POISON ((EvalValue){.format = EvalValue_Poison})

#define EVAL_VALUE_NORETURN                                                                       \
    ((EvalValue){.format = EvalValue_NoReturn, .type = TYPE_ID(Type_NoReturn)})

// decl table
typedef enum {
    DeclStatus_Ready,
    DeclStatus_Queued,
    DeclStatus_InProgress,
    DeclStatus_Done,
} DeclStatus;

typedef struct {
    FileId file;
    u32 pos;

    InternId name;
    b32 is_const;

    Uir uir;
    UirInstId uir_inst;

    Namespace *ns;
    EvalValue eval_value;

    DeclStatus status;
} Decl;

typedef struct {
    Decl *decls;
    u32 count;
    u32 capacity;
} DeclTable;

#define DECL_TABLE_CAPACITY 2048

internal DeclTable *
decl_table_init(Arena *arena);

internal DeclId
decl_table_alloc(DeclTable *table, FileId file, u32 pos, InternId name, b32 is_const, Uir uir,
                 Namespace *ns, UirInstId uir_inst);

internal Decl *
decl_table_get_decl(DeclTable *table, DeclId id);

// eval state
typedef enum {
    EvalControl_None,
    EvalControl_Break,
} EvalControlType;

typedef struct {
    EvalControlType type;
    EvalValue value;
    UirInstId break_block;
} EvalControl;

typedef struct {
    FileId file;
    Namespace *ns;
    Uir uir;
    EvalValue *values; // length is equal to uir insts

    EvalControl control;

    TypeId fn_type; // only in case of emit mode
} EvalFrame;

// analysis
typedef enum {
    AnalysisType_Decl,
    AnalysisType_Fn,
} AnalysisType;

typedef struct {
    AnalysisType type;
    union {
        DeclId decl;
        FnId fn;
    };
} AnalysisEntry;

typedef struct {
    AnalysisEntry *entries;
    u32 capacity;

    u32 read_idx;
    u32 queued_count;
} AnalysisQueue;

#define EVAL_MAX_MESSAGE_COUNT 1024
typedef struct {
    Arena scratch;

    TypePool *type_pool;
    ConstantPool *constant_pool;
    InternPool *intern_pool;

    DeclTable *decl_table;
    FnTable *fn_table;

    CodegenState *codegen;

    TirInst *tir_insts;
    u32 inst_count;
    u32 inst_capacity;

    u32 *tir_extras;
    u32 extra_count;
    u32 extra_capacity;

    TirInstId *tir_stack;
    u32 tir_stack_count;
    u32 tir_stack_capacity;

    AnalysisQueue queue;

    Message messages[EVAL_MAX_MESSAGE_COUNT];
    u32 message_count;
} AnalysisState;

#define ANALYSIS_SCRATCH_SIZE (4 * MB)
#define ANALYSIS_TIR_INST_CAPACITY 4096
#define ANALYSIS_TIR_EXTRA_CAPACITY 4096
#define ANALYSIS_TIR_STACK_CAPACITY 4096
#define ANALYSIS_QUEUE_CAPACITY 2048

internal AnalysisState *
analysis_state_init(Arena *arena, InternPool *intern_pool);

internal void
analysis_queue_decl(AnalysisState *state, DeclId decl_id);

internal EvalValue
analysis_exec_decl(AnalysisState *state, DeclId decl_id);

internal void
analysis_analyze(AnalysisState *state);
