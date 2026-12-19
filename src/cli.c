#include "sigmap.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void format_bytes(uint64_t b, char *out, size_t len) {
    if (b < 1024) snprintf(out, len, "%llu B", (unsigned long long)b);
    else if (b < 1024 * 1024) snprintf(out, len, "%.1f KB", (double)b / 1024.0);
    else snprintf(out, len, "%.2f MB", (double)b / (1024.0 * 1024.0));
}

int sigmap_cli_stats(const ScanReport *r) {
    char bstr[32];
    format_bytes(r->total_bytes, bstr, sizeof(bstr));
    uint64_t total_lines = r->total_code + r->total_comments + r->total_blanks;

    printf("sigmap v%s  •  %s\n", SIGMAP_VERSION, r->root_path);
    printf("Scanned %u files (%u symbols, %u TODOs) in %.2f ms  •  %s  •  complexity %u\n\n",
           r->file_count, r->sym_count, r->todo_count, r->scan_ms, bstr, r->total_complexity);

    LangStat sorted[LANG_COUNT];
    int n = 0;
    sigmap_sort_langs(r, sorted, &n);

    printf("%-14s %6s %10s %10s %8s %7s  %s\n",
           "Language", "Files", "Code", "Comments", "Blank", "Share", "Distribution");
    printf("--------------------------------------------------------------------------------\n");
    for (int i = 0; i < n; i++) {
        const LangSpec *ls = sigmap_lang_spec(sorted[i].lang);
        double pct = r->total_code ? (100.0 * (double)sorted[i].code_lines / (double)r->total_code) : 0.0;
        int bars = (int)(pct / 4.0);
        if (bars > 25) bars = 25;
        if (bars == 0 && sorted[i].code_lines > 0) bars = 1;
        char bar[32];
        memset(bar, '#', (size_t)bars);
        bar[bars] = '\0';

        printf("%-14s %6u %10llu %10llu %8llu %6.1f%%  %s\n",
               ls->name, sorted[i].files,
               (unsigned long long)sorted[i].code_lines,
               (unsigned long long)sorted[i].comment_lines,
               (unsigned long long)sorted[i].blank_lines,
               pct, bar);
    }
    printf("--------------------------------------------------------------------------------\n");
    printf("%-14s %6u %10llu %10llu %8llu  (total lines: %llu)\n",
           "TOTAL", r->file_count,
           (unsigned long long)r->total_code,
           (unsigned long long)r->total_comments,
           (unsigned long long)r->total_blanks,
           (unsigned long long)total_lines);
    return 0;
}

static int cmp_file_hotspot(const void *a, const void *b) {
    const FileEntry *fa = (const FileEntry *)a;
    const FileEntry *fb = (const FileEntry *)b;
    if (fb->complexity != fa->complexity) return (int)(fb->complexity - fa->complexity);
    return (int)(fb->code_lines - fa->code_lines);
}

int sigmap_cli_hotspots(const ScanReport *r, int limit) {
    if (r->file_count == 0) {
        printf("No files found.\n");
        return 0;
    }
    FileEntry *copy = malloc(r->file_count * sizeof(FileEntry));
    if (!copy) return 1;
    memcpy(copy, r->files, r->file_count * sizeof(FileEntry));
    qsort(copy, r->file_count, sizeof(FileEntry), cmp_file_hotspot);

    if (limit <= 0 || (uint32_t)limit > r->file_count) limit = (int)r->file_count;
    printf("%-46s %8s %6s %6s %5s\n", "File", "Code", "Cmplx", "Depth", "TODO");
    printf("----------------------------------------------------------------------------\n");
    for (int i = 0; i < limit; i++) {
        const FileEntry *fe = &copy[i];
        printf("%-46s %8u %6u %6u %5u\n",
               fe->rel_path, fe->code_lines, fe->complexity, fe->max_depth, fe->todo_count);
    }
    free(copy);
    return 0;
}

int sigmap_cli_symbols(const ScanReport *r, const char *filter, int limit) {
    int shown = 0;
    printf("%-24s %-8s %6s %6s  %s\n", "Symbol", "Kind", "Cmplx", "Line", "File");
    printf("--------------------------------------------------------------------------------\n");
    for (uint32_t i = 0; i < r->sym_count; i++) {
        const SymbolEntry *se = &r->symbols[i];
        if (filter && filter[0] && !strstr(se->name, filter) && !strstr(se->rel_file, filter))
            continue;
        printf("%-24s %-8s %6u %6u  %s%s\n",
               se->name, sigmap_sym_kind_name(se->kind), se->complexity, se->line,
               se->rel_file, se->bookmarked ? "  ★" : "");
        shown++;
        if (limit > 0 && shown >= limit) break;
    }
    if (shown == 0) printf("No matching symbols.\n");
    return 0;
}

int sigmap_cli_todos(const ScanReport *r, int limit) {
    if (r->todo_count == 0) {
        printf("No TODO/FIXME/HACK/XXX/BUG annotations found.\n");
        return 0;
    }
    if (limit <= 0 || (uint32_t)limit > r->todo_count) limit = (int)r->todo_count;
    printf("%-7s %-36s %6s  %s\n", "Tag", "File", "Line", "Note");
    printf("--------------------------------------------------------------------------------\n");
    for (int i = 0; i < limit; i++) {
        const TodoEntry *te = &r->todos[i];
        printf("%-7s %-36s %6u  %s\n", te->tag, te->rel_file, te->line, te->text);
    }
    return 0;
}

static void json_escape_print(const char *s) {
    putchar('"');
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') printf("\\%c", c);
        else if (c == '\n') printf("\\n");
        else if (c == '\r') printf("\\r");
        else if (c == '\t') printf("\\t");
        else if (c < 0x20) printf("\\u%04x", c);
        else putchar(c);
    }
    putchar('"');
}

int sigmap_cli_json(const ScanReport *r) {
    LangStat sorted[LANG_COUNT];
    int n = 0;
    sigmap_sort_langs(r, sorted, &n);

    printf("{\n");
    printf("  \"version\": \"%s\",\n", SIGMAP_VERSION);
    printf("  \"root\": "); json_escape_print(r->root_path); printf(",\n");
    printf("  \"scan_ms\": %.3f,\n", r->scan_ms);
    printf("  \"files\": %u,\n", r->file_count);
    printf("  \"code_lines\": %llu,\n", (unsigned long long)r->total_code);
    printf("  \"comment_lines\": %llu,\n", (unsigned long long)r->total_comments);
    printf("  \"blank_lines\": %llu,\n", (unsigned long long)r->total_blanks);
    printf("  \"complexity\": %u,\n", r->total_complexity);
    printf("  \"symbols_count\": %u,\n", r->sym_count);
    printf("  \"todos_count\": %u,\n", r->todo_count);
    printf("  \"languages\": [\n");
    for (int i = 0; i < n; i++) {
        const LangSpec *ls = sigmap_lang_spec(sorted[i].lang);
        printf("    {\"name\": \"%s\", \"files\": %u, \"code\": %llu, \"comments\": %llu, \"blank\": %llu}%s\n",
               ls->name, sorted[i].files,
               (unsigned long long)sorted[i].code_lines,
               (unsigned long long)sorted[i].comment_lines,
               (unsigned long long)sorted[i].blank_lines,
               (i + 1 < n) ? "," : "");
    }
    printf("  ]\n}\n");
    return 0;
}

int sigmap_cli_bench(const char *path, int iterations) {
    if (iterations < 1) iterations = 5;
    double total_ms = 0.0, min_ms = 1e9, max_ms = 0.0;
    uint32_t files = 0;
    uint64_t lines = 0;

    for (int i = 0; i < iterations; i++) {
        ScanReport r;
        char err[256];
        if (sigmap_scan(path, &r, err, sizeof(err)) != 0) {
            fprintf(stderr, "error: %s\n", err);
            return 1;
        }
        total_ms += r.scan_ms;
        if (r.scan_ms < min_ms) min_ms = r.scan_ms;
        if (r.scan_ms > max_ms) max_ms = r.scan_ms;
        files = r.file_count;
        lines = r.total_code + r.total_comments + r.total_blanks;
        sigmap_report_free(&r);
    }

    double avg = total_ms / (double)iterations;
    double fps = avg > 0 ? (double)files / (avg / 1000.0) : 0.0;
    double lps = avg > 0 ? (double)lines / (avg / 1000.0) : 0.0;

    printf("sigmap benchmark (%d runs) on %s\n", iterations, path);
    printf("  Files:      %u\n", files);
    printf("  Lines:      %llu\n", (unsigned long long)lines);
    printf("  Avg / Min:  %.2f ms / %.2f ms (max %.2f ms)\n", avg, min_ms, max_ms);
    printf("  Throughput: %.0f files/s  •  %.0f lines/s\n", fps, lps);
    return 0;
}
