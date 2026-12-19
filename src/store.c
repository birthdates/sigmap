#include "sigmap.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void sigmap_state_init(AppState *st) {
    memset(st, 0, sizeof(*st));
    st->theme_index = 0;
    st->undo_top = 0;
    st->redo_top = 0;
}

void sigmap_state_free(AppState *st) {
    if (!st) return;
    free(st->bookmarks);
    st->bookmarks = NULL;
    st->bm_count = 0;
    st->bm_cap = 0;
}

static void make_key(char *out, size_t out_len, const char *rel_file, const char *sym_name) {
    snprintf(out, out_len, "%s::%s", rel_file, sym_name);
}

static int find_bm(const AppState *st, const char *key) {
    for (uint32_t i = 0; i < st->bm_count; i++) {
        if (strcmp(st->bookmarks[i].key, key) == 0) return (int)i;
    }
    return -1;
}

static void add_bm_raw(AppState *st, const char *key) {
    if (find_bm(st, key) >= 0) return;
    if (st->bm_count >= st->bm_cap) {
        uint32_t ncap = st->bm_cap ? st->bm_cap * 2 : 16;
        Bookmark *nb = realloc(st->bookmarks, ncap * sizeof(Bookmark));
        if (!nb) return;
        st->bookmarks = nb;
        st->bm_cap = ncap;
    }
    snprintf(st->bookmarks[st->bm_count].key, sizeof(st->bookmarks[0].key), "%s", key);
    st->bm_count++;
}

static void remove_bm_raw(AppState *st, const char *key) {
    int idx = find_bm(st, key);
    if (idx < 0) return;
    for (uint32_t i = (uint32_t)idx; i + 1 < st->bm_count; i++) {
        st->bookmarks[i] = st->bookmarks[i + 1];
    }
    st->bm_count--;
}

bool sigmap_state_is_bookmarked(const AppState *st, const char *rel_file, const char *sym_name) {
    char key[SIGMAP_MAX_PATH + SIGMAP_MAX_NAME];
    make_key(key, sizeof(key), rel_file, sym_name);
    return find_bm(st, key) >= 0;
}

void sigmap_state_toggle_bookmark(AppState *st, const char *rel_file, const char *sym_name) {
    char key[SIGMAP_MAX_PATH + SIGMAP_MAX_NAME];
    make_key(key, sizeof(key), rel_file, sym_name);
    int exists = find_bm(st, key) >= 0;

    if (st->undo_top < 64) {
        snprintf(st->undo_stack[st->undo_top], sizeof(st->undo_stack[0]), "%s", key);
        st->undo_add[st->undo_top] = exists ? 0 : 1;
        st->undo_top++;
        st->redo_top = st->undo_top;
    }

    if (exists) remove_bm_raw(st, key);
    else add_bm_raw(st, key);
}

bool sigmap_state_undo(AppState *st) {
    if (st->undo_top <= 0) return false;
    st->undo_top--;
    const char *key = st->undo_stack[st->undo_top];
    if (st->undo_add[st->undo_top]) remove_bm_raw(st, key);
    else add_bm_raw(st, key);
    return true;
}

bool sigmap_state_redo(AppState *st) {
    if (st->undo_top >= st->redo_top) return false;
    const char *key = st->undo_stack[st->undo_top];
    if (st->undo_add[st->undo_top]) add_bm_raw(st, key);
    else remove_bm_raw(st, key);
    st->undo_top++;
    return true;
}

void sigmap_apply_bookmarks(const AppState *st, ScanReport *r) {
    for (uint32_t i = 0; i < r->sym_count; i++) {
        r->symbols[i].bookmarked = sigmap_state_is_bookmarked(st, r->symbols[i].rel_file, r->symbols[i].name);
    }
}

int sigmap_state_load(AppState *st, const char *path) {
    if (!path) return -1;
    FILE *fp = fopen(path, "r");
    if (!fp) return -1;
    char line[SIGMAP_MAX_PATH + SIGMAP_MAX_NAME + 32];
    while (fgets(line, sizeof(line), fp)) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = '\0';
        if (strncmp(line, "theme=", 6) == 0) {
            st->theme_index = atoi(line + 6);
        } else if (strncmp(line, "pin=", 4) == 0 && line[4] != '\0') {
            add_bm_raw(st, line + 4);
        }
    }
    fclose(fp);
    return 0;
}

int sigmap_state_save(const AppState *st, const char *path) {
    if (!path) return -1;
    FILE *fp = fopen(path, "w");
    if (!fp) return -1;
    fprintf(fp, "# sigmap state v%s\n", SIGMAP_VERSION);
    fprintf(fp, "theme=%d\n", st->theme_index);
    for (uint32_t i = 0; i < st->bm_count; i++) {
        fprintf(fp, "pin=%s\n", st->bookmarks[i].key);
    }
    fclose(fp);
    return 0;
}
