#include "sigmap.h"
#include <string.h>
#include <strings.h>

static const LangSpec g_langs[LANG_COUNT] = {
    [LANG_UNKNOWN]  = { LANG_UNKNOWN,  "Other",      "OTH", NULL,  NULL,  NULL,   "245", 245 },
    [LANG_C]        = { LANG_C,        "C",          "C",   "//",  "/*",  "*/",   "111", 111 },
    [LANG_CPP]      = { LANG_CPP,      "C++",        "CPP", "//",  "/*",  "*/",   "147", 147 },
    [LANG_RUST]     = { LANG_RUST,     "Rust",       "RS",  "//",  "/*",  "*/",   "209", 209 },
    [LANG_GO]       = { LANG_GO,       "Go",         "GO",  "//",  "/*",  "*/",   "80",  80  },
    [LANG_PYTHON]   = { LANG_PYTHON,   "Python",     "PY",  "#",   "\"\"\"","\"\"\"","221",221 },
    [LANG_JS]       = { LANG_JS,       "JavaScript", "JS",  "//",  "/*",  "*/",   "227", 227 },
    [LANG_TS]       = { LANG_TS,       "TypeScript", "TS",  "//",  "/*",  "*/",   "75",  75  },
    [LANG_JAVA]     = { LANG_JAVA,     "Java",       "JV",  "//",  "/*",  "*/",   "173", 173 },
    [LANG_ZIG]      = { LANG_ZIG,      "Zig",        "ZIG", "//",  NULL,  NULL,   "214", 214 },
    [LANG_SHELL]    = { LANG_SHELL,    "Shell",      "SH",  "#",   NULL,  NULL,   "114", 114 },
    [LANG_LUA]      = { LANG_LUA,      "Lua",        "LUA", "--",  "--[[","]]",   "69",  69  },
    [LANG_RUBY]     = { LANG_RUBY,     "Ruby",       "RB",  "#",   "=begin","=end","167",167 },
    [LANG_MARKDOWN] = { LANG_MARKDOWN, "Markdown",   "MD",  NULL,  NULL,  NULL,   "152", 152 },
    [LANG_JSON]     = { LANG_JSON,     "JSON",       "JSN", NULL,  NULL,  NULL,   "186", 186 },
    [LANG_YAML]     = { LANG_YAML,     "YAML",       "YML", "#",   NULL,  NULL,   "176", 176 },
    [LANG_TOML]     = { LANG_TOML,     "TOML",       "TML", "#",   NULL,  NULL,   "180", 180 },
    [LANG_HTML]     = { LANG_HTML,     "HTML",       "HTM", NULL,  "<!--","-->",  "203", 203 },
    [LANG_CSS]      = { LANG_CSS,      "CSS",        "CSS", NULL,  "/*",  "*/",   "117", 117 },
    [LANG_SQL]      = { LANG_SQL,      "SQL",        "SQL", "--",  "/*",  "*/",   "141", 141 },
    [LANG_MAKEFILE] = { LANG_MAKEFILE, "Makefile",   "MK",  "#",   NULL,  NULL,   "150", 150 },
};

const LangSpec *sigmap_lang_spec(LangId id) {
    if (id < 0 || id >= LANG_COUNT) return &g_langs[LANG_UNKNOWN];
    return &g_langs[id];
}

const char *sigmap_sym_kind_name(SymKind kind) {
    switch (kind) {
        case SYM_FUNCTION:  return "fn";
        case SYM_STRUCT:    return "struct";
        case SYM_CLASS:     return "class";
        case SYM_ENUM:      return "enum";
        case SYM_INTERFACE: return "iface";
        case SYM_METHOD:    return "method";
        default:            return "sym";
    }
}

LangId sigmap_detect_lang(const char *path) {
    if (!path) return LANG_UNKNOWN;
    const char *base = strrchr(path, '/');
    base = base ? base + 1 : path;

    if (strcasecmp(base, "Makefile") == 0 || strcasecmp(base, "GNUmakefile") == 0)
        return LANG_MAKEFILE;
    if (strcasecmp(base, "CMakeLists.txt") == 0)
        return LANG_MAKEFILE;

    const char *dot = strrchr(base, '.');
    if (!dot || dot == base) return LANG_UNKNOWN;
    const char *ext = dot + 1;

    if (strcasecmp(ext, "c") == 0 || strcasecmp(ext, "h") == 0) return LANG_C;
    if (strcasecmp(ext, "cc") == 0 || strcasecmp(ext, "cpp") == 0 ||
        strcasecmp(ext, "cxx") == 0 || strcasecmp(ext, "hpp") == 0 ||
        strcasecmp(ext, "hh") == 0) return LANG_CPP;
    if (strcasecmp(ext, "rs") == 0) return LANG_RUST;
    if (strcasecmp(ext, "go") == 0) return LANG_GO;
    if (strcasecmp(ext, "py") == 0 || strcasecmp(ext, "pyi") == 0) return LANG_PYTHON;
    if (strcasecmp(ext, "js") == 0 || strcasecmp(ext, "mjs") == 0 ||
        strcasecmp(ext, "cjs") == 0 || strcasecmp(ext, "jsx") == 0) return LANG_JS;
    if (strcasecmp(ext, "ts") == 0 || strcasecmp(ext, "mts") == 0 ||
        strcasecmp(ext, "tsx") == 0) return LANG_TS;
    if (strcasecmp(ext, "java") == 0) return LANG_JAVA;
    if (strcasecmp(ext, "zig") == 0) return LANG_ZIG;
    if (strcasecmp(ext, "sh") == 0 || strcasecmp(ext, "bash") == 0 ||
        strcasecmp(ext, "zsh") == 0) return LANG_SHELL;
    if (strcasecmp(ext, "lua") == 0) return LANG_LUA;
    if (strcasecmp(ext, "rb") == 0) return LANG_RUBY;
    if (strcasecmp(ext, "md") == 0 || strcasecmp(ext, "markdown") == 0) return LANG_MARKDOWN;
    if (strcasecmp(ext, "json") == 0) return LANG_JSON;
    if (strcasecmp(ext, "yml") == 0 || strcasecmp(ext, "yaml") == 0) return LANG_YAML;
    if (strcasecmp(ext, "toml") == 0) return LANG_TOML;
    if (strcasecmp(ext, "html") == 0 || strcasecmp(ext, "htm") == 0) return LANG_HTML;
    if (strcasecmp(ext, "css") == 0 || strcasecmp(ext, "scss") == 0) return LANG_CSS;
    if (strcasecmp(ext, "sql") == 0) return LANG_SQL;
    if (strcasecmp(ext, "mk") == 0) return LANG_MAKEFILE;

    return LANG_UNKNOWN;
}
