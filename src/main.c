#include "sigmap.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void print_usage(void) {
    printf("sigmap v%s — Fast codebase architecture, symbol & complexity explorer\n\n", SIGMAP_VERSION);
    printf("Usage:\n");
    printf("  sigmap [command] [path]\n\n");
    printf("Commands:\n");
    printf("  tui [path]          Launch interactive TUI dashboard (default when TTY)\n");
    printf("  stats [path]        Show language breakdown and line statistics\n");
    printf("  symbols [path]      List extracted functions, structs, classes, enums\n");
    printf("  hotspots [path]     Rank files by cyclomatic complexity and size\n");
    printf("  todos [path]        List TODO, FIXME, HACK, XXX, and BUG annotations\n");
    printf("  json [path]         Emit machine-readable JSON report\n");
    printf("  bench [path] [N]    Run reproducible scan benchmark (default N=5)\n");
    printf("  --version, -v       Print version\n");
    printf("  --help, -h          Show this help message\n");
}

static const char *default_state_path(char *buf, size_t len) {
    const char *home = getenv("HOME");
    if (home && home[0]) {
        snprintf(buf, len, "%s/.sigmap_state.conf", home);
        return buf;
    }
    return ".sigmap_state.conf";
}

int main(int argc, char **argv) {
    const char *cmd = "tui";
    const char *path = ".";
    const char *filter = NULL;
    int bench_runs = 5;

    if (argc >= 2) {
        if (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
            print_usage();
            return 0;
        }
        if (strcmp(argv[1], "-v") == 0 || strcmp(argv[1], "--version") == 0) {
            printf("sigmap %s\n", SIGMAP_VERSION);
            return 0;
        }
        if (strcmp(argv[1], "tui") == 0 || strcmp(argv[1], "stats") == 0 ||
            strcmp(argv[1], "symbols") == 0 || strcmp(argv[1], "hotspots") == 0 ||
            strcmp(argv[1], "todos") == 0 || strcmp(argv[1], "json") == 0 ||
            strcmp(argv[1], "bench") == 0) {
            cmd = argv[1];
            if (argc >= 3) path = argv[2];
            if (argc >= 4) {
                if (strcmp(cmd, "bench") == 0) bench_runs = atoi(argv[3]);
                else filter = argv[3];
            }
        } else {
            path = argv[1];
        }
    }

    if (strcmp(cmd, "bench") == 0) {
        return sigmap_cli_bench(path, bench_runs);
    }

    ScanReport r;
    char err[256];
    if (sigmap_scan(path, &r, err, sizeof(err)) != 0) {
        fprintf(stderr, "sigmap: %s\n", err);
        return 1;
    }

    char state_buf[SIGMAP_MAX_PATH];
    const char *state_path = default_state_path(state_buf, sizeof(state_buf));
    AppState st;
    sigmap_state_init(&st);
    sigmap_state_load(&st, state_path);
    sigmap_apply_bookmarks(&st, &r);

    int rc = 0;
    if (strcmp(cmd, "stats") == 0) rc = sigmap_cli_stats(&r);
    else if (strcmp(cmd, "symbols") == 0) rc = sigmap_cli_symbols(&r, filter, 50);
    else if (strcmp(cmd, "hotspots") == 0) rc = sigmap_cli_hotspots(&r, 25);
    else if (strcmp(cmd, "todos") == 0) rc = sigmap_cli_todos(&r, 50);
    else if (strcmp(cmd, "json") == 0) rc = sigmap_cli_json(&r);
    else rc = sigmap_tui_run(&r, &st, state_path);

    sigmap_state_free(&st);
    sigmap_report_free(&r);
    return rc;
}
