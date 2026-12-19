#ifndef SIGMAP_H
#define SIGMAP_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#define SIGMAP_VERSION "0.1.0"
#define SIGMAP_MAX_PATH 1024
#define SIGMAP_MAX_NAME 128
#define SIGMAP_MAX_TEXT 256
#define SIGMAP_MAX_LANGS 32

typedef enum {
    LANG_UNKNOWN = 0,
    LANG_C,
    LANG_CPP,
    LANG_RUST,
    LANG_GO,
    LANG_PYTHON,
    LANG_JS,
    LANG_TS,
    LANG_JAVA,
    LANG_ZIG,
    LANG_SHELL,
    LANG_LUA,
    LANG_RUBY,
    LANG_MARKDOWN,
    LANG_JSON,
    LANG_YAML,
    LANG_TOML,
    LANG_HTML,
    LANG_CSS,
    LANG_SQL,
    LANG_MAKEFILE,
    LANG_COUNT
} LangId;

typedef struct {
    LangId id;
    const char *name;
    const char *short_code;
    const char *line_comment;
    const char *block_start;
    const char *block_end;
    const char *color_fg;
    int color_256;
} LangSpec;

typedef struct {
    LangId lang;
    uint32_t files;
    uint64_t code_lines;
    uint64_t comment_lines;
    uint64_t blank_lines;
    uint64_t bytes;
} LangStat;

typedef struct {
    char path[SIGMAP_MAX_PATH];
    char rel_path[SIGMAP_MAX_PATH];
    LangId lang;
    uint32_t total_lines;
    uint32_t code_lines;
    uint32_t comment_lines;
    uint32_t blank_lines;
    uint64_t bytes;
    uint32_t complexity;
    uint32_t max_depth;
    uint32_t todo_count;
} FileEntry;

typedef enum {
    SYM_FUNCTION = 0,
    SYM_STRUCT,
    SYM_CLASS,
    SYM_ENUM,
    SYM_INTERFACE,
    SYM_METHOD
} SymKind;

typedef struct {
    char name[SIGMAP_MAX_NAME];
    char file[SIGMAP_MAX_PATH];
    char rel_file[SIGMAP_MAX_PATH];
    SymKind kind;
    LangId lang;
    uint32_t line;
    uint32_t complexity;
    uint32_t est_lines;
    bool bookmarked;
} SymbolEntry;

typedef struct {
    char tag[16];
    char file[SIGMAP_MAX_PATH];
    char rel_file[SIGMAP_MAX_PATH];
    uint32_t line;
    char text[SIGMAP_MAX_TEXT];
    LangId lang;
} TodoEntry;

typedef struct {
    char root_path[SIGMAP_MAX_PATH];
    double scan_ms;
    uint32_t file_count;
    uint32_t file_cap;
    FileEntry *files;

    uint32_t sym_count;
    uint32_t sym_cap;
    SymbolEntry *symbols;

    uint32_t todo_count;
    uint32_t todo_cap;
    TodoEntry *todos;

    LangStat lang_stats[LANG_COUNT];
    uint64_t total_code;
    uint64_t total_comments;
    uint64_t total_blanks;
    uint64_t total_bytes;
    uint32_t total_complexity;
    uint32_t ignored_dirs;
    uint32_t binary_skipped;
} ScanReport;

typedef struct {
    char key[SIGMAP_MAX_PATH + SIGMAP_MAX_NAME];
} Bookmark;

typedef struct {
    int theme_index;
    Bookmark *bookmarks;
    uint32_t bm_count;
    uint32_t bm_cap;
    char undo_stack[64][SIGMAP_MAX_PATH + SIGMAP_MAX_NAME];
    int undo_add[64];
    int undo_top;
    int redo_top;
} AppState;

/* lang.c */
const LangSpec *sigmap_lang_spec(LangId id);
LangId sigmap_detect_lang(const char *path);
const char *sigmap_sym_kind_name(SymKind kind);

/* scanner.c */
int sigmap_scan(const char *root_path, ScanReport *out, char *err_buf, size_t err_len);
void sigmap_report_free(ScanReport *r);
void sigmap_sort_langs(const ScanReport *r, LangStat out_sorted[LANG_COUNT], int *out_count);
uint32_t sigmap_count_lines_in_file(const char *path, char *preview_buf, size_t preview_len, uint32_t start_line, uint32_t max_lines);

/* store.c */
void sigmap_state_init(AppState *st);
void sigmap_state_free(AppState *st);
int sigmap_state_load(AppState *st, const char *path);
int sigmap_state_save(const AppState *st, const char *path);
bool sigmap_state_is_bookmarked(const AppState *st, const char *rel_file, const char *sym_name);
void sigmap_state_toggle_bookmark(AppState *st, const char *rel_file, const char *sym_name);
bool sigmap_state_undo(AppState *st);
bool sigmap_state_redo(AppState *st);
void sigmap_apply_bookmarks(const AppState *st, ScanReport *r);

/* cli.c */
int sigmap_cli_stats(const ScanReport *r);
int sigmap_cli_symbols(const ScanReport *r, const char *filter, int limit);
int sigmap_cli_hotspots(const ScanReport *r, int limit);
int sigmap_cli_todos(const ScanReport *r, int limit);
int sigmap_cli_json(const ScanReport *r);
int sigmap_cli_bench(const char *path, int iterations);

/* render.c */
int sigmap_tui_run(ScanReport *r, AppState *st, const char *state_path);
const char *sigmap_theme_name(int idx);
int sigmap_theme_count(void);

#endif /* SIGMAP_H */
