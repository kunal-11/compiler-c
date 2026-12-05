// decl id pre declared for refs
typedef struct {
    u32 id;
} DeclId;
#define DECL_NULL ((DeclId){.id = 0})

// Name table
typedef struct {
    u32 id;
} NameId;
#define NAME_NULL ((NameId){.id = 0})

typedef struct {
    InternId intern_id;
    DeclId decl;

    NameId next_in_hash;
} Name;

typedef struct Namespace {
    NameId *buckets;
    u32 bucket_count;

    Name *names;
    u32 name_count;
    u32 name_capacity;
} Namespace;

#define NAMESPACE_BUCKET_COUNT 1024
#define NAMESPACE_CAPACITY 2048

internal Namespace *
namespace_init(Arena *arena);

typedef struct {
    b32 redeclared;
    DeclId old_decl;
} AddNameResult;

internal AddNameResult
namespace_add_name(Namespace *ns, InternId intern_id, DeclId decl);

internal DeclId
namespace_find_name(Namespace *ns, InternId intern_id);

// fn table
typedef enum {
    FnStatus_Ready,
    FnStatus_Queued,
    FnStatus_InProgress,
    FnStatus_Done,
    FnStatus_Failed,
} FnStatus;

typedef struct {
    FileId file;
    Namespace *ns;
    Buffer name;

    Uir uir;
    UirInstId uir_inst;

    TypeId type;
    FnStatus status;
} Fn;

typedef struct {
    u32 id;
} FnId;
#define FN_NULL ((FnId){.id = 0})

typedef struct {
    Fn *fns;
    u32 count;
    u32 capacity;
} FnTable;

#define FN_TABLE_CAPACITY 2048

internal FnTable *
fn_table_init(Arena *arena);

internal FnId
fn_table_alloc(FnTable *table, TypeId type, FileId file, Namespace *ns, Uir uir, UirInstId inst);

internal Fn *
fn_table_get_fn(FnTable *table, FnId id);
