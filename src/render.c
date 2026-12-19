#define _POSIX_C_SOURCE 200809L
#include "sigmap.h"
#include <ctype.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

typedef struct {
    const char *name;
    int accent;
    int accent2;
    int dim;
    int ok;
    int warn;
    int err;
    int bg_sel;
} Theme;

static const Theme g_themes[] = {
    { "catppuccin", 111, 183, 245, 114, 222, 211, 237 },
    { "tokyonight", 75,  141, 244, 78,  221, 203, 236 },
    { "nord",       110, 146, 245, 108, 222, 174, 238 },
    { "mono",       255, 250, 243, 252, 250, 248, 238 },
};

#define THEME_COUNT ((int)(sizeof(g_themes) / sizeof(g_themes[0])))

const char *sigmap_theme_name(int idx) {
    if (idx < 0 || idx >= THEME_COUNT) idx = 0;
    return g_themes[idx].name;
}

int sigmap_theme_count(void) { return THEME_COUNT; }

static struct termios g_orig_term;
static int g_raw_active = 0;
#ifdef SIGWINCH
static volatile sig_atomic_t g_resized = 0;

static void handle_winch(int sig) {
    (void)sig;
    g_resized = 1;
}
#endif

static void term_disable_raw(void) {
    if (g_raw_active) {
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &g_orig_term);
        printf("\033[?25h\033[?1049l\033[0m");
        fflush(stdout);
        g_raw_active = 0;
    }
}

static int term_enable_raw(void) {
    if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) return -1;
    if (tcgetattr(STDIN_FILENO, &g_orig_term) == -1) return -1;
    struct termios raw = g_orig_term;
    raw.c_lflag &= (tcflag_t)~(ECHO | ICANON | ISIG);
    raw.c_iflag &= (tcflag_t)~(IXON | ICRNL);
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == -1) return -1;
    g_raw_active = 1;
    atexit(term_disable_raw);
    printf("\033[?1049h\033[?25l");
    fflush(stdout);
    return 0;
}

static void get_term_size(int *rows, int *cols) {
    struct winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_row > 0 && ws.ws_col > 0) {
        *rows = ws.ws_row;
        *cols = ws.ws_col;
    } else {
        *rows = 24;
        *cols = 80;
    }
}

static int read_key(void) {
    unsigned char c;
    if (read(STDIN_FILENO, &c, 1) != 1) return -1;
    if (c == 27) {
        unsigned char seq[2];
        if (read(STDIN_FILENO, &seq[0], 1) != 1) return 27;
        if (read(STDIN_FILENO, &seq[1], 1) != 1) return 27;
        if (seq[0] == '[') {
            if (seq[1] == 'A') return 1001; /* up */
            if (seq[1] == 'B') return 1002; /* down */
            if (seq[1] == 'C') return 1003; /* right */
            if (seq[1] == 'D') return 1004; /* left */
        }
        return 27;
    }
    return c;
}

static void draw_bar(int len, int max_len, int color_fg) {
    if (len < 0) len = 0;
    if (len > max_len) len = max_len;
    printf("\033[38;5;%dm", color_fg);
    for (int i = 0; i < len; i++) printf("█");
    printf("\033[38;5;238m");
    for (int i = len; i < max_len; i++) printf("░");
    printf("\033[0m");
}

static void render_header(const ScanReport *r, const AppState *st, int tab, int cols, const char *search) {
    const Theme *th = &g_themes[st->theme_index % THEME_COUNT];
    printf("\033[1;1H\033[2K");
    printf("\033[1;38;5;%dm ◆ sigmap \033[0m\033[38;5;%dmv%s  │  %s\033[0m",
           th->accent, th->dim, SIGMAP_VERSION, r->root_path);
    if (cols > 75) {
        printf("\033[1;%dH\033[38;5;%dm%.1f ms • %u files • %u syms\033[0m",
               cols - 32, th->accent2, r->scan_ms, r->file_count, r->sym_count);
    }

    const char *tabs[5] = { "1 Overview", "2 Languages", "3 Symbols", "4 Hotspots", "5 TODOs" };
    printf("\033[2;1H\033[2K ");
    for (int i = 0; i < 5; i++) {
        if (i == tab) {
            printf("\033[1;48;5;%dm\033[38;5;%dm %s \033[0m ", th->bg_sel, th->accent, tabs[i]);
        } else {
            printf("\033[38;5;%dm %s \033[0m ", th->dim, tabs[i]);
        }
    }
    if (search && search[0]) {
        printf("  \033[38;5;%dm/%s\033[0m", th->warn, search);
    }
    printf("\033[3;1H\033[38;5;%dm", th->dim);
    for (int i = 0; i < cols; i++) printf("─");
    printf("\033[0m");
}

static void render_footer(const AppState *st, const char *status, int rows, int cols) {
    const Theme *th = &g_themes[st->theme_index % THEME_COUNT];
    printf("\033[%d;1H\033[2K\033[38;5;%dm", rows - 1, th->dim);
    for (int i = 0; i < cols; i++) printf("─");
    printf("\033[%d;1H\033[2K ", rows);
    printf("\033[38;5;%dm1-5/Tab\033[0m view  \033[38;5;%dmj/k\033[0m move  \033[38;5;%dm/\033[0m search  "
           "\033[38;5;%dmb\033[0m pin  \033[38;5;%dmu/r\033[0m undo/redo  \033[38;5;%dmt\033[0m theme(%s)  "
           "\033[38;5;%dm?\033[0m help  \033[38;5;%dmq\033[0m quit",
           th->accent, th->accent, th->accent, th->accent, th->accent,
           th->accent, th->name, th->accent, th->accent);
    if (status && status[0] && cols > 88) {
        printf("  │ \033[38;5;%dm%s\033[0m", th->ok, status);
    }
}

static void render_help(int rows, int cols, const Theme *th) {
    int h = 14, w = 54;
    int r0 = (rows - h) / 2;
    int c0 = (cols - w) / 2;
    if (r0 < 3) r0 = 3;
    if (c0 < 2) c0 = 2;
    const char *lines[] = {
        "  sigmap — Keyboard Shortcuts                       ",
        "  ───────────────────────────────────────────────── ",
        "  1..5 / Tab     Switch dashboard view              ",
        "  j / k / ↑ / ↓  Navigate list rows                 ",
        "  /              Live filter (Esc clears)           ",
        "  s              Cycle sort mode (Hotspots/Symbols) ",
        "  b              Bookmark / pin selected symbol     ",
        "  u / r          Undo / Redo bookmark toggle        ",
        "  t              Cycle color theme                  ",
        "  ?              Toggle this help overlay           ",
        "  q              Save state & quit                  ",
        "                                                    ",
        "         Press any key to close this overlay        ",
    };
    for (int i = 0; i < 13; i++) {
        printf("\033[%d;%dH\033[48;5;235m\033[38;5;%dm%s\033[0m",
               r0 + i, c0, (i == 0) ? th->accent : 252, lines[i]);
    }
}

int sigmap_tui_run(ScanReport *r, AppState *st, const char *state_path) {
    if (term_enable_raw() != 0) {
        fprintf(stderr, "sigmap: interactive TUI requires a TTY. Use 'sigmap stats' for non-interactive output.\n");
        return 1;
    }
#ifdef SIGWINCH
    signal(SIGWINCH, handle_winch);
#endif

    int tab = 0;
    int cursor = 0;
    int sort_mode = 0;
    bool show_help = false;
    bool searching = false;
    char search[64] = {0};
    char status[160] = "ready";

    while (1) {
        int rows, cols;
        get_term_size(&rows, &cols);
        const Theme *th = &g_themes[st->theme_index % THEME_COUNT];
        int body_h = rows - 6;
        if (body_h < 5) body_h = 5;

        printf("\033[2J");
        render_header(r, st, tab, cols, search);

        if (tab == 0) {
            /* Overview */
            printf("\033[5;3H\033[1;38;5;%dmCODEBASE SUMMARY\033[0m", th->accent2);
            printf("\033[6;3HFiles: \033[1m%u\033[0m    Code lines: \033[1m%llu\033[0m    Comments: \033[1m%llu\033[0m    Blank: \033[1m%llu\033[0m",
                   r->file_count, (unsigned long long)r->total_code,
                   (unsigned long long)r->total_comments, (unsigned long long)r->total_blanks);
            printf("\033[7;3HSymbols: \033[1m%u\033[0m    Complexity: \033[1m%u\033[0m    TODOs: \033[1m%u\033[0m    Pinned: \033[1m%u\033[0m",
                   r->sym_count, r->total_complexity, r->todo_count, st->bm_count);

            LangStat sorted[LANG_COUNT];
            int n = 0;
            sigmap_sort_langs(r, sorted, &n);
            printf("\033[9;3H\033[1;38;5;%dmTOP LANGUAGES\033[0m", th->accent2);
            int max_show = (n < 6) ? n : 6;
            for (int i = 0; i < max_show; i++) {
                const LangSpec *ls = sigmap_lang_spec(sorted[i].lang);
                double pct = r->total_code ? (100.0 * (double)sorted[i].code_lines / (double)r->total_code) : 0.0;
                printf("\033[%d;3H%-12s ", 10 + i, ls->name);
                draw_bar((int)(pct / 3.0), 30, ls->color_256);
                printf("  %5.1f%%  (%llu lines, %u files)",
                       pct, (unsigned long long)sorted[i].code_lines, sorted[i].files);
            }

            if (r->file_count > 0 && rows > 19) {
                printf("\033[17;3H\033[1;38;5;%dmHOTSPOT PREVIEW\033[0m", th->accent2);
                int show = (r->file_count < 4) ? (int)r->file_count : 4;
                for (int i = 0; i < show && 18 + i < rows - 2; i++) {
                    const FileEntry *fe = &r->files[i];
                    printf("\033[%d;3H%-40s  code:%5u  cmplx:%3u  todos:%2u",
                           18 + i, fe->rel_path, fe->code_lines, fe->complexity, fe->todo_count);
                }
            }
        } else if (tab == 1) {
            /* Languages */
            LangStat sorted[LANG_COUNT];
            int n = 0;
            sigmap_sort_langs(r, sorted, &n);
            printf("\033[4;3H\033[1;38;5;%dm%-14s %6s %10s %10s %8s %7s  %s\033[0m",
                   th->accent2, "Language", "Files", "Code", "Comments", "Blank", "Share", "Bar");
            for (int i = 0; i < n && i < body_h; i++) {
                const LangSpec *ls = sigmap_lang_spec(sorted[i].lang);
                double pct = r->total_code ? (100.0 * (double)sorted[i].code_lines / (double)r->total_code) : 0.0;
                printf("\033[%d;3H", 5 + i);
                if (i == cursor) printf("\033[48;5;%dm", th->bg_sel);
                printf("%-14s %6u %10llu %10llu %8llu %6.1f%%  ",
                       ls->name, sorted[i].files,
                       (unsigned long long)sorted[i].code_lines,
                       (unsigned long long)sorted[i].comment_lines,
                       (unsigned long long)sorted[i].blank_lines, pct);
                draw_bar((int)(pct / 4.0), 22, ls->color_256);
                printf("\033[0m");
            }
        } else if (tab == 2) {
            /* Symbols */
            printf("\033[4;3H\033[1;38;5;%dm%-22s %-7s %6s %6s  %s\033[0m",
                   th->accent2, "Symbol", "Kind", "Cmplx", "Line", "File");
            int drawn = 0, match_idx = 0;
            int offset = (cursor >= body_h) ? cursor - body_h + 1 : 0;
            for (uint32_t i = 0; i < r->sym_count && drawn < body_h; i++) {
                const SymbolEntry *se = &r->symbols[i];
                if (search[0] && !strstr(se->name, search) && !strstr(se->rel_file, search)) continue;
                if (match_idx >= offset) {
                    printf("\033[%d;3H", 5 + drawn);
                    if (match_idx == cursor) printf("\033[48;5;%dm", th->bg_sel);
                    printf("%-22s %-7s %6u %6u  %s%s\033[0m",
                           se->name, sigmap_sym_kind_name(se->kind), se->complexity, se->line,
                           se->rel_file, se->bookmarked ? " \033[38;5;222m★\033[0m" : "");
                    drawn++;
                }
                match_idx++;
            }
        } else if (tab == 3) {
            /* Hotspots */
            printf("\033[4;3H\033[1;38;5;%dm%-44s %8s %6s %6s %5s  %s\033[0m",
                   th->accent2, "File", "Code", "Cmplx", "Depth", "TODO", sort_mode ? "(by lines)" : "(by cmplx)");
            int drawn = 0;
            for (uint32_t i = 0; i < r->file_count && drawn < body_h; i++) {
                const FileEntry *fe = &r->files[i];
                if (search[0] && !strstr(fe->rel_path, search)) continue;
                printf("\033[%d;3H", 5 + drawn);
                if (drawn == cursor) printf("\033[48;5;%dm", th->bg_sel);
                int ccol = fe->complexity > 25 ? th->err : (fe->complexity > 10 ? th->warn : th->ok);
                printf("%-44s %8u \033[38;5;%dm%6u\033[0m %6u %5u\033[0m",
                       fe->rel_path, fe->code_lines, ccol, fe->complexity, fe->max_depth, fe->todo_count);
                drawn++;
            }
        } else if (tab == 4) {
            /* TODOs */
            printf("\033[4;3H\033[1;38;5;%dm%-7s %-32s %5s  %s\033[0m",
                   th->accent2, "Tag", "File", "Line", "Note");
            int drawn = 0;
            for (uint32_t i = 0; i < r->todo_count && drawn < body_h; i++) {
                const TodoEntry *te = &r->todos[i];
                if (search[0] && !strstr(te->text, search) && !strstr(te->rel_file, search)) continue;
                printf("\033[%d;3H", 5 + drawn);
                if (drawn == cursor) printf("\033[48;5;%dm", th->bg_sel);
                printf("\033[38;5;%dm%-7s\033[0m %-32s %5u  %s\033[0m",
                       (strcmp(te->tag, "FIXME") == 0 || strcmp(te->tag, "BUG") == 0) ? th->err : th->warn,
                       te->tag, te->rel_file, te->line, te->text);
                drawn++;
            }
            if (drawn == 0) {
                printf("\033[6;3H\033[38;5;%dmNo TODO/FIXME annotations match.\033[0m", th->dim);
            }
        }

        if (show_help) render_help(rows, cols, th);
        render_footer(st, searching ? "type filter, Enter/Esc done" : status, rows, cols);
        fflush(stdout);

        int k = read_key();
        if (show_help) { show_help = false; continue; }
        if (searching) {
            size_t len = strlen(search);
            if (k == 27 || k == '\r' || k == '\n') {
                searching = false;
                if (k == 27) search[0] = '\0';
            } else if ((k == 127 || k == 8) && len > 0) {
                search[len - 1] = '\0';
            } else if (k >= 32 && k < 127 && len < sizeof(search) - 1) {
                search[len] = (char)k;
                search[len + 1] = '\0';
            }
            cursor = 0;
            continue;
        }

        if (k == 'q' || k == 'Q') break;
        else if (k == '?') show_help = !show_help;
        else if (k == '\t') { tab = (tab + 1) % 5; cursor = 0; }
        else if (k >= '1' && k <= '5') { tab = k - '1'; cursor = 0; }
        else if (k == 'j' || k == 1002) cursor++;
        else if (k == 'k' || k == 1001) { if (cursor > 0) cursor--; }
        else if (k == '/') { searching = true; search[0] = '\0'; }
        else if (k == 't') {
            st->theme_index = (st->theme_index + 1) % THEME_COUNT;
            snprintf(status, sizeof(status), "theme: %s", sigmap_theme_name(st->theme_index));
        } else if (k == 's') {
            sort_mode = !sort_mode;
            snprintf(status, sizeof(status), "sort toggled");
        } else if (k == 'b' && tab == 2) {
            int match_idx = 0;
            for (uint32_t i = 0; i < r->sym_count; i++) {
                if (search[0] && !strstr(r->symbols[i].name, search) && !strstr(r->symbols[i].rel_file, search)) continue;
                if (match_idx == cursor) {
                    sigmap_state_toggle_bookmark(st, r->symbols[i].rel_file, r->symbols[i].name);
                    sigmap_apply_bookmarks(st, r);
                    snprintf(status, sizeof(status), "pinned %s", r->symbols[i].name);
                    break;
                }
                match_idx++;
            }
        } else if (k == 'u') {
            if (sigmap_state_undo(st)) {
                sigmap_apply_bookmarks(st, r);
                snprintf(status, sizeof(status), "undone");
            }
        } else if (k == 'r') {
            if (sigmap_state_redo(st)) {
                sigmap_apply_bookmarks(st, r);
                snprintf(status, sizeof(status), "redone");
            }
        }
    }

    if (state_path) sigmap_state_save(st, state_path);
    term_disable_raw();
    return 0;
}
