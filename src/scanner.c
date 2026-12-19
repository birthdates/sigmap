#define _POSIX_C_SOURCE 200809L
#include "sigmap.h"
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

static double now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

static bool is_ignored_dir(const char *name) {
    static const char *skip[] = {
        ".git", ".hg", ".svn", "node_modules", "target", "build", "dist",
        "out", "__pycache__", ".venv", "venv", ".pytest_cache", ".cache",
        ".idea", ".vscode", "DerivedData", "Pods", NULL
    };
    for (int i = 0; skip[i]; i++) {
        if (strcmp(name, skip[i]) == 0) return true;
    }
    return false;
}

static void push_file(ScanReport *r, const FileEntry *fe) {
    if (r->file_count >= r->file_cap) {
        uint32_t ncap = r->file_cap ? r->file_cap * 2 : 64;
        FileEntry *nf = realloc(r->files, ncap * sizeof(FileEntry));
        if (!nf) return;
        r->files = nf;
        r->file_cap = ncap;
    }
    r->files[r->file_count++] = *fe;
}

static void push_sym(ScanReport *r, const SymbolEntry *se) {
    if (r->sym_count >= r->sym_cap) {
        uint32_t ncap = r->sym_cap ? r->sym_cap * 2 : 128;
        SymbolEntry *ns = realloc(r->symbols, ncap * sizeof(SymbolEntry));
        if (!ns) return;
        r->symbols = ns;
        r->sym_cap = ncap;
    }
    r->symbols[r->sym_count++] = *se;
}

static void push_todo(ScanReport *r, const TodoEntry *te) {
    if (r->todo_count >= r->todo_cap) {
        uint32_t ncap = r->todo_cap ? r->todo_cap * 2 : 64;
        TodoEntry *nt = realloc(r->todos, ncap * sizeof(TodoEntry));
        if (!nt) return;
        r->todos = nt;
        r->todo_cap = ncap;
    }
    r->todos[r->todo_count++] = *te;
}

static bool is_ident_char(unsigned char c) {
    return isalnum(c) || c == '_';
}

static uint32_t line_complexity_delta(const char *s) {
    static const char *kw[] = {
        "if", "else if", "for", "while", "case", "catch", "elif", "switch", NULL
    };
    uint32_t d = 0;
    for (int i = 0; kw[i]; i++) {
        size_t len = strlen(kw[i]);
        const char *p = s;
        while ((p = strstr(p, kw[i])) != NULL) {
            bool left_ok = (p == s) || !is_ident_char((unsigned char)p[-1]);
            bool right_ok = !is_ident_char((unsigned char)p[len]);
            if (left_ok && right_ok) d++;
            p += len;
        }
    }
    for (const char *p = s; *p; p++) {
        if ((p[0] == '&' && p[1] == '&') || (p[0] == '|' && p[1] == '|')) {
            d++;
            p++;
        } else if (*p == '?' && p[1] != '?') {
            d++;
        }
    }
    return d;
}

static bool is_c_keyword(const char *w) {
    static const char *bad[] = {
        "if", "for", "while", "switch", "return", "sizeof", "else", "do",
        "catch", "alignof", "typeof", "typedef", "struct", "union", "enum", NULL
    };
    for (int i = 0; bad[i]; i++) {
        if (strcmp(w, bad[i]) == 0) return true;
    }
    return false;
}

static void extract_symbol(ScanReport *r, const FileEntry *fe, const char *trimmed, uint32_t line_no) {
    SymKind kind = SYM_FUNCTION;
    char name[SIGMAP_MAX_NAME] = {0};

    if (fe->lang == LANG_PYTHON || fe->lang == LANG_RUBY) {
        if (strncmp(trimmed, "def ", 4) == 0) {
            kind = SYM_FUNCTION;
            const char *p = trimmed + 4;
            size_t i = 0;
            while (*p && (is_ident_char((unsigned char)*p) || *p == '.') && i < SIGMAP_MAX_NAME - 1)
                name[i++] = *p++;
        } else if (strncmp(trimmed, "class ", 6) == 0) {
            kind = SYM_CLASS;
            const char *p = trimmed + 6;
            size_t i = 0;
            while (*p && is_ident_char((unsigned char)*p) && i < SIGMAP_MAX_NAME - 1)
                name[i++] = *p++;
        }
    } else if (fe->lang == LANG_RUST) {
        const char *p = NULL;
        if ((p = strstr(trimmed, "fn ")) && (p == trimmed || p[-1] == ' ')) {
            kind = SYM_FUNCTION;
            p += 3;
        } else if ((p = strstr(trimmed, "struct ")) && (p == trimmed || p[-1] == ' ')) {
            kind = SYM_STRUCT;
            p += 7;
        } else if ((p = strstr(trimmed, "enum ")) && (p == trimmed || p[-1] == ' ')) {
            kind = SYM_ENUM;
            p += 5;
        } else if ((p = strstr(trimmed, "trait ")) && (p == trimmed || p[-1] == ' ')) {
            kind = SYM_INTERFACE;
            p += 6;
        }
        if (p) {
            size_t i = 0;
            while (*p && is_ident_char((unsigned char)*p) && i < SIGMAP_MAX_NAME - 1)
                name[i++] = *p++;
        }
    } else if (fe->lang == LANG_GO) {
        if (strncmp(trimmed, "func ", 5) == 0) {
            const char *p = trimmed + 5;
            if (*p == '(') {
                const char *close = strchr(p, ')');
                if (close) p = close + 1;
                while (*p == ' ') p++;
                kind = SYM_METHOD;
            }
            size_t i = 0;
            while (*p && is_ident_char((unsigned char)*p) && i < SIGMAP_MAX_NAME - 1)
                name[i++] = *p++;
        } else if (strncmp(trimmed, "type ", 5) == 0) {
            const char *p = trimmed + 5;
            size_t i = 0;
            while (*p && is_ident_char((unsigned char)*p) && i < SIGMAP_MAX_NAME - 1)
                name[i++] = *p++;
            kind = strstr(trimmed, "interface") ? SYM_INTERFACE : SYM_STRUCT;
        }
    } else if (fe->lang == LANG_JS || fe->lang == LANG_TS) {
        const char *p = NULL;
        if ((p = strstr(trimmed, "function ")) && (p == trimmed || p[-1] == ' ')) {
            kind = SYM_FUNCTION;
            p += 9;
        } else if ((p = strstr(trimmed, "class ")) && (p == trimmed || p[-1] == ' ')) {
            kind = SYM_CLASS;
            p += 6;
        } else if ((p = strstr(trimmed, "interface ")) && (p == trimmed || p[-1] == ' ')) {
            kind = SYM_INTERFACE;
            p += 10;
        }
        if (p) {
            size_t i = 0;
            while (*p && is_ident_char((unsigned char)*p) && i < SIGMAP_MAX_NAME - 1)
                name[i++] = *p++;
        }
    } else if (fe->lang == LANG_ZIG) {
        const char *p = strstr(trimmed, "fn ");
        if (p && (p == trimmed || p[-1] == ' ')) {
            p += 3;
            size_t i = 0;
            while (*p && is_ident_char((unsigned char)*p) && i < SIGMAP_MAX_NAME - 1)
                name[i++] = *p++;
        }
    } else if (fe->lang == LANG_C || fe->lang == LANG_CPP || fe->lang == LANG_JAVA) {
        if (strncmp(trimmed, "struct ", 7) == 0 && strchr(trimmed, '{')) {
            kind = SYM_STRUCT;
            const char *p = trimmed + 7;
            size_t i = 0;
            while (*p && is_ident_char((unsigned char)*p) && i < SIGMAP_MAX_NAME - 1)
                name[i++] = *p++;
        } else if (strncmp(trimmed, "enum ", 5) == 0 && strchr(trimmed, '{')) {
            kind = SYM_ENUM;
            const char *p = trimmed + 5;
            size_t i = 0;
            while (*p && is_ident_char((unsigned char)*p) && i < SIGMAP_MAX_NAME - 1)
                name[i++] = *p++;
        } else if (strncmp(trimmed, "class ", 6) == 0 && strchr(trimmed, '{')) {
            kind = SYM_CLASS;
            const char *p = trimmed + 6;
            size_t i = 0;
            while (*p && is_ident_char((unsigned char)*p) && i < SIGMAP_MAX_NAME - 1)
                name[i++] = *p++;
        } else if (trimmed[0] != '#' && strchr(trimmed, '(') && !strchr(trimmed, ';')) {
            const char *paren = strchr(trimmed, '(');
            const char *end = paren;
            while (end > trimmed && isspace((unsigned char)end[-1])) end--;
            const char *start = end;
            while (start > trimmed && is_ident_char((unsigned char)start[-1])) start--;
            size_t len = (size_t)(end - start);
            if (len > 1 && len < SIGMAP_MAX_NAME - 1 && start > trimmed) {
                memcpy(name, start, len);
                name[len] = '\0';
                if (is_c_keyword(name)) name[0] = '\0';
                kind = SYM_FUNCTION;
            }
        }
    }

    if (name[0] != '\0') {
        SymbolEntry se;
        memset(&se, 0, sizeof(se));
        snprintf(se.name, sizeof(se.name), "%s", name);
        snprintf(se.file, sizeof(se.file), "%s", fe->path);
        snprintf(se.rel_file, sizeof(se.rel_file), "%s", fe->rel_path);
        se.kind = kind;
        se.lang = fe->lang;
        se.line = line_no;
        se.complexity = 1;
        se.est_lines = 1;
        push_sym(r, &se);
    }
}

static void extract_todo(ScanReport *r, FileEntry *fe, const char *line, uint32_t line_no) {
    static const char *tags[] = { "TODO", "FIXME", "HACK", "XXX", "BUG", NULL };
    for (int i = 0; tags[i]; i++) {
        const char *p = strstr(line, tags[i]);
        if (!p) continue;
        bool left_ok = (p == line) || !is_ident_char((unsigned char)p[-1]);
        size_t tlen = strlen(tags[i]);
        bool right_ok = (p[tlen] == ':' || p[tlen] == ' ' || p[tlen] == '(' || p[tlen] == '\t' || p[tlen] == '\0');
        if (!left_ok || !right_ok) continue;

        TodoEntry te;
        memset(&te, 0, sizeof(te));
        snprintf(te.tag, sizeof(te.tag), "%s", tags[i]);
        snprintf(te.file, sizeof(te.file), "%s", fe->path);
        snprintf(te.rel_file, sizeof(te.rel_file), "%s", fe->rel_path);
        te.line = line_no;
        te.lang = fe->lang;

        const char *msg = p + tlen;
        while (*msg == ':' || *msg == ' ' || *msg == '\t') msg++;
        size_t mlen = strlen(msg);
        while (mlen > 0 && (msg[mlen - 1] == '\n' || msg[mlen - 1] == '\r' || msg[mlen - 1] == ' ')) mlen--;
        if (mlen >= sizeof(te.text)) mlen = sizeof(te.text) - 1;
        memcpy(te.text, msg, mlen);
        te.text[mlen] = '\0';

        fe->todo_count++;
        push_todo(r, &te);
        return;
    }
}

static void scan_file(ScanReport *r, const char *full_path, const char *rel_path, const struct stat *st) {
    FILE *fp = fopen(full_path, "rb");
    if (!fp) return;

    unsigned char probe[512];
    size_t n = fread(probe, 1, sizeof(probe), fp);
    for (size_t i = 0; i < n; i++) {
        if (probe[i] == 0) {
            r->binary_skipped++;
            fclose(fp);
            return;
        }
    }
    rewind(fp);

    FileEntry fe;
    memset(&fe, 0, sizeof(fe));
    snprintf(fe.path, sizeof(fe.path), "%s", full_path);
    snprintf(fe.rel_path, sizeof(fe.rel_path), "%s", rel_path);
    fe.lang = sigmap_detect_lang(full_path);
    fe.bytes = (uint64_t)st->st_size;
    fe.complexity = 1;

    const LangSpec *ls = sigmap_lang_spec(fe.lang);
    bool in_block = false;
    uint32_t depth = 0;
    uint32_t sym_start_idx = r->sym_count;
    char line[4096];

    while (fgets(line, sizeof(line), fp)) {
        fe.total_lines++;
        const char *p = line;
        while (*p == ' ' || *p == '\t') p++;

        if (*p == '\n' || *p == '\r' || *p == '\0') {
            fe.blank_lines++;
            continue;
        }

        extract_todo(r, &fe, p, fe.total_lines);

        bool is_comment = false;
        if (in_block) {
            is_comment = true;
            if (ls->block_end && strstr(p, ls->block_end)) in_block = false;
        } else if (ls->block_start && strncmp(p, ls->block_start, strlen(ls->block_start)) == 0) {
            is_comment = true;
            const char *after = p + strlen(ls->block_start);
            if (!ls->block_end || !strstr(after, ls->block_end)) in_block = true;
        } else if (ls->line_comment && strncmp(p, ls->line_comment, strlen(ls->line_comment)) == 0) {
            is_comment = true;
        }

        if (is_comment) {
            fe.comment_lines++;
            continue;
        }

        fe.code_lines++;
        for (const char *c = p; *c; c++) {
            if (*c == '{') {
                depth++;
                if (depth > fe.max_depth) fe.max_depth = depth;
            } else if (*c == '}' && depth > 0) {
                depth--;
            }
        }

        uint32_t cd = line_complexity_delta(p);
        fe.complexity += cd;

        if (fe.lang != LANG_UNKNOWN && fe.lang != LANG_MARKDOWN &&
            fe.lang != LANG_JSON && fe.lang != LANG_YAML && fe.lang != LANG_TOML) {
            if (depth <= 1 || fe.lang == LANG_PYTHON || fe.lang == LANG_RUBY) {
                extract_symbol(r, &fe, p, fe.total_lines);
            }
        }

        if (r->sym_count > sym_start_idx) {
            r->symbols[r->sym_count - 1].complexity += cd;
            r->symbols[r->sym_count - 1].est_lines = fe.total_lines - r->symbols[r->sym_count - 1].line + 1;
        }
    }
    fclose(fp);

    push_file(r, &fe);

    LangStat *lst = &r->lang_stats[fe.lang];
    lst->lang = fe.lang;
    lst->files++;
    lst->code_lines += fe.code_lines;
    lst->comment_lines += fe.comment_lines;
    lst->blank_lines += fe.blank_lines;
    lst->bytes += fe.bytes;

    r->total_code += fe.code_lines;
    r->total_comments += fe.comment_lines;
    r->total_blanks += fe.blank_lines;
    r->total_bytes += fe.bytes;
    r->total_complexity += fe.complexity;
}

static void walk_dir(ScanReport *r, const char *root, const char *current) {
    DIR *dir = opendir(current);
    if (!dir) return;

    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) continue;

        char full[SIGMAP_MAX_PATH];
        int written = snprintf(full, sizeof(full), "%s/%s", current, ent->d_name);
        if (written <= 0 || (size_t)written >= sizeof(full)) continue;

        struct stat st;
        if (lstat(full, &st) != 0) continue;

        if (S_ISDIR(st.st_mode)) {
            if (is_ignored_dir(ent->d_name)) {
                r->ignored_dirs++;
                continue;
            }
            walk_dir(r, root, full);
        } else if (S_ISREG(st.st_mode)) {
            if (st.st_size > 10 * 1024 * 1024) continue; /* skip >10MB files */
            size_t rlen = strlen(root);
            const char *rel = full;
            if (strncmp(full, root, rlen) == 0) {
                rel = full + rlen;
                while (*rel == '/') rel++;
            }
            scan_file(r, full, rel, &st);
        }
    }
    closedir(dir);
}

int sigmap_scan(const char *root_path, ScanReport *out, char *err_buf, size_t err_len) {
    memset(out, 0, sizeof(*out));
    if (!root_path || !root_path[0]) root_path = ".";

    struct stat st;
    if (stat(root_path, &st) != 0) {
        if (err_buf) snprintf(err_buf, err_len, "Cannot access '%s': %s", root_path, strerror(errno));
        return -1;
    }

    char resolved[SIGMAP_MAX_PATH];
    char *rp = realpath(root_path, NULL);
    if (rp) {
        snprintf(resolved, sizeof(resolved), "%s", rp);
        free(rp);
    } else {
        snprintf(resolved, sizeof(resolved), "%s", root_path);
    }
    snprintf(out->root_path, sizeof(out->root_path), "%s", resolved);

    double t0 = now_ms();
    if (S_ISREG(st.st_mode)) {
        const char *base = strrchr(resolved, '/');
        base = base ? base + 1 : resolved;
        scan_file(out, resolved, base, &st);
    } else if (S_ISDIR(st.st_mode)) {
        walk_dir(out, resolved, resolved);
    } else {
        if (err_buf) snprintf(err_buf, err_len, "'%s' is not a regular file or directory", root_path);
        return -1;
    }
    out->scan_ms = now_ms() - t0;
    return 0;
}

void sigmap_report_free(ScanReport *r) {
    if (!r) return;
    free(r->files);
    free(r->symbols);
    free(r->todos);
    memset(r, 0, sizeof(*r));
}

static int cmp_lang_stat(const void *a, const void *b) {
    const LangStat *la = (const LangStat *)a;
    const LangStat *lb = (const LangStat *)b;
    if (lb->code_lines > la->code_lines) return 1;
    if (lb->code_lines < la->code_lines) return -1;
    return 0;
}

void sigmap_sort_langs(const ScanReport *r, LangStat out_sorted[LANG_COUNT], int *out_count) {
    int n = 0;
    for (int i = 0; i < LANG_COUNT; i++) {
        if (r->lang_stats[i].files > 0) {
            out_sorted[n++] = r->lang_stats[i];
        }
    }
    qsort(out_sorted, (size_t)n, sizeof(LangStat), cmp_lang_stat);
    if (out_count) *out_count = n;
}

uint32_t sigmap_count_lines_in_file(const char *path, char *preview_buf, size_t preview_len,
                                    uint32_t start_line, uint32_t max_lines) {
    if (preview_buf && preview_len) preview_buf[0] = '\0';
    FILE *fp = fopen(path, "r");
    if (!fp) return 0;

    uint32_t cur = 0, copied = 0;
    size_t pos = 0;
    char line[512];
    while (fgets(line, sizeof(line), fp)) {
        cur++;
        if (preview_buf && cur >= start_line && copied < max_lines) {
            int n = snprintf(preview_buf + pos, preview_len - pos, "%4u | %s", cur, line);
            if (n > 0 && (size_t)n < preview_len - pos) pos += (size_t)n;
            copied++;
        }
    }
    fclose(fp);
    return cur;
}
