#define _POSIX_C_SOURCE 200809L
#include "sigmap.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int tests_run = 0;

static void test_lang_detection(void) {
    assert(sigmap_detect_lang("src/main.c") == LANG_C);
    assert(sigmap_detect_lang("include/foo.h") == LANG_C);
    assert(sigmap_detect_lang("engine.cpp") == LANG_CPP);
    assert(sigmap_detect_lang("lib.rs") == LANG_RUST);
    assert(sigmap_detect_lang("server.go") == LANG_GO);
    assert(sigmap_detect_lang("app.py") == LANG_PYTHON);
    assert(sigmap_detect_lang("index.ts") == LANG_TS);
    assert(sigmap_detect_lang("Makefile") == LANG_MAKEFILE);
    assert(sigmap_detect_lang("README.md") == LANG_MARKDOWN);
    assert(sigmap_detect_lang("unknown.xyz") == LANG_UNKNOWN);
    tests_run++;
}

static void test_scan_demo(void) {
    ScanReport r;
    char err[256];
    int rc = sigmap_scan("demo", &r, err, sizeof(err));
    assert(rc == 0);
    assert(r.file_count >= 4);
    assert(r.total_code > 20);
    assert(r.sym_count >= 4);
    assert(r.todo_count >= 2);
    assert(r.total_complexity > 5);
    sigmap_report_free(&r);
    tests_run++;
}

static void test_scan_missing_path(void) {
    ScanReport r;
    char err[256] = {0};
    int rc = sigmap_scan("this_path_does_not_exist_12345", &r, err, sizeof(err));
    assert(rc != 0);
    assert(strlen(err) > 0);
    tests_run++;
}

static void test_state_bookmarks_undo_redo(void) {
    AppState st;
    sigmap_state_init(&st);
    assert(!sigmap_state_is_bookmarked(&st, "a.c", "main"));
    sigmap_state_toggle_bookmark(&st, "a.c", "main");
    assert(sigmap_state_is_bookmarked(&st, "a.c", "main"));
    assert(sigmap_state_undo(&st));
    assert(!sigmap_state_is_bookmarked(&st, "a.c", "main"));
    assert(sigmap_state_redo(&st));
    assert(sigmap_state_is_bookmarked(&st, "a.c", "main"));
    sigmap_state_free(&st);
    tests_run++;
}

static void test_state_persistence(void) {
    const char *tmp = ".test_sigmap_state.tmp";
    AppState st;
    sigmap_state_init(&st);
    st.theme_index = 2;
    sigmap_state_toggle_bookmark(&st, "src/core.c", "run_loop");
    assert(sigmap_state_save(&st, tmp) == 0);
    sigmap_state_free(&st);

    AppState st2;
    sigmap_state_init(&st2);
    assert(sigmap_state_load(&st2, tmp) == 0);
    assert(st2.theme_index == 2);
    assert(sigmap_state_is_bookmarked(&st2, "src/core.c", "run_loop"));
    sigmap_state_free(&st2);
    remove(tmp);
    tests_run++;
}

int main(void) {
    test_lang_detection();
    test_scan_demo();
    test_scan_missing_path();
    test_state_bookmarks_undo_redo();
    test_state_persistence();
    printf("All %d test groups passed!\n", tests_run);
    return 0;
}
