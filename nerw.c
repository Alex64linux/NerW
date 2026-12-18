#define _POSIX_C_SOURCE 200809L
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define MAX_CAPTURE_BYTES (4 * 1024 * 1024)

typedef enum {
    TOK_EOF = 0,
    TOK_NEWLINE,
    TOK_END,
    TOK_PLUS,
    TOK_MINUS,
    TOK_NUMBER,
    TOK_STRING,
    TOK_IDENT
} TokenType;

typedef struct {
    TokenType type;
    char *text;
    long num;
    int line;
} Token;

typedef struct {
    Token *items;
    size_t count;
    size_t cap;
} TokenList;

typedef enum {
    VAL_STRING,
    VAL_NUMBER
} ValType;

typedef struct {
    ValType type;
    char *str;
    long num;
} Value;

typedef struct {
    char *name;
    Value val;
    bool is_const;
} Var;

typedef struct {
    Var *items;
    size_t count;
    size_t cap;
    size_t *slots;
    size_t slot_cap;
} Env;

typedef struct {
    TokenList tokens;
    size_t pos;
    Env env;
    int script_argc;
    char **script_argv;
    int last_exit_code;
} VM;

static VM *g_active_vm = NULL;
static char *g_active_source = NULL;
static void toklist_free(TokenList *list);
static void env_free(Env *env);

static void nerw_cleanup_active_vm(void) {
    if (g_active_vm) {
        toklist_free(&g_active_vm->tokens);
        env_free(&g_active_vm->env);
        g_active_vm = NULL;
    }
    if (g_active_source) {
        free(g_active_source);
        g_active_source = NULL;
    }
}

static void die(int line, const char *msg) {
    if (line > 0) {
        fprintf(stderr, "[NerW error at line %d] %s\n", line, msg);
    } else {
        fprintf(stderr, "[NerW error] %s\n", msg);
    }
    nerw_cleanup_active_vm();
    exit(1);
}

static char *xstrdup(const char *s) {
    if (!s) s = "";
    size_t len = strlen(s);
    char *out = malloc(len + 1);
    if (!out) {
        perror("malloc");
        exit(1);
    }
    memcpy(out, s, len + 1);
    return out;
}

static void toklist_push(TokenList *list, Token tok) {
    if (list->count == list->cap) {
        list->cap = list->cap ? list->cap * 2 : 128;
        list->items = realloc(list->items, list->cap * sizeof(Token));
        if (!list->items) {
            perror("realloc");
            exit(1);
        }
    }
    list->items[list->count++] = tok;
}

static TokenList lex_source(const char *src) {
    TokenList list = {0};
    size_t i = 0;
    int line = 1;

    while (src[i] != '\0') {
        char c = src[i];

        if (c == ' ' || c == '\t' || c == '\r') {
            i++;
            continue;
        }
        if (c == '#') {
            while (src[i] != '\0' && src[i] != '\n') i++;
            continue;
        }
        if (c == '\n') {
            toklist_push(&list, (Token){TOK_NEWLINE, NULL, 0, line});
            line++;
            i++;
            continue;
        }
        if (c == '+') {
            toklist_push(&list, (Token){TOK_PLUS, NULL, 0, line});
            i++;
            continue;
        }
        if (c == '-') {
            toklist_push(&list, (Token){TOK_MINUS, NULL, 0, line});
            i++;
            continue;
        }
        if (c == '"') {
            int start_line = line;
            i++;
            size_t cap = 64, len = 0;
            char *buf = malloc(cap);
            if (!buf) { perror("malloc"); exit(1); }

            while (src[i] != '\0' && src[i] != '"') {
                char ch = src[i++];
                if (ch == '\\' && src[i] != '\0') {
                    char esc = src[i++];
                    switch (esc) {
                        case 'n': ch = '\n'; break;
                        case 'r': ch = '\r'; break;
                        case 't': ch = '\t'; break;
                        case '\\': ch = '\\'; break;
                        case '"': ch = '"'; break;
                        default: ch = esc; break;
                    }
                }
                if (len + 2 >= cap) {
                    cap *= 2;
                    buf = realloc(buf, cap);
                    if (!buf) { perror("realloc"); exit(1); }
                }
                buf[len++] = ch;
            }
            if (src[i] != '"') {
                free(buf);
                die(start_line, "Unterminated string literal");
            }
            i++;
            buf[len] = '\0';
            toklist_push(&list, (Token){TOK_STRING, buf, 0, start_line});
            continue;
        }
        if (c >= '0' && c <= '9') {
            char *end = NULL;
            long val = strtol(&src[i], &end, 10);
            i = (size_t)(end - src);
            toklist_push(&list, (Token){TOK_NUMBER, NULL, val, line});
            continue;
        }
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_') {
            size_t start = i;
            while ((src[i] >= 'a' && src[i] <= 'z') ||
                   (src[i] >= 'A' && src[i] <= 'Z') ||
                   (src[i] >= '0' && src[i] <= '9') ||
                   src[i] == '_') {
                i++;
            }
            size_t len = i - start;
            char *id = malloc(len + 1);
            if (!id) { perror("malloc"); exit(1); }
            memcpy(id, &src[start], len);
            id[len] = '\0';
            if (strcmp(id, "end") == 0) {
                free(id);
                toklist_push(&list, (Token){TOK_END, NULL, 0, line});
            } else {
                toklist_push(&list, (Token){TOK_IDENT, id, 0, line});
            }
            continue;
        }

        char msg[64];
        snprintf(msg, sizeof(msg), "Unexpected character '%c'", c);
        die(line, msg);
    }

    toklist_push(&list, (Token){TOK_EOF, NULL, 0, line});
    return list;
}

static Value val_string(char *owned) {
    Value v;
    v.type = VAL_STRING;
    v.str = owned ? owned : xstrdup("");
    v.num = 0;
    return v;
}

static Value val_number(long n) {
    Value v;
    v.type = VAL_NUMBER;
    v.str = NULL;
    v.num = n;
    return v;
}

static Value val_clone(Value v) {
    if (v.type == VAL_STRING) return val_string(xstrdup(v.str));
    return val_number(v.num);
}

static void val_free(Value *v) {
    if (v->type == VAL_STRING && v->str) {
        free(v->str);
        v->str = NULL;
    }
}

static char *val_to_cstr(Value v) {
    if (v.type == VAL_STRING) return xstrdup(v.str);
    char buf[32];
    snprintf(buf, sizeof(buf), "%ld", v.num);
    return xstrdup(buf);
}

static long val_to_num(Value v, int line) {
    if (v.type == VAL_NUMBER) return v.num;
    char *end = NULL;
    long n = strtol(v.str, &end, 10);
    if (end == v.str) die(line, "Expected numeric value");
    return n;
}

#define NERW_ENV_EMPTY ((size_t)-1)

static size_t env_hash(const char *s) {
    size_t h = 14695981039346656037ULL;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        h ^= (size_t)(*p);
        h *= 1099511628211ULL;
    }
    return h;
}

static void toklist_free(TokenList *list) {
    if (!list) return;
    if (list->items) {
        for (size_t i = 0; i < list->count; i++) {
            free(list->items[i].text);
            list->items[i].text = NULL;
        }
        free(list->items);
        list->items = NULL;
    }
    list->count = 0;
    list->cap = 0;
}

static void env_free(Env *env) {
    if (!env) return;
    if (env->items) {
        for (size_t i = 0; i < env->count; i++) {
            free(env->items[i].name);
            env->items[i].name = NULL;
            val_free(&env->items[i].val);
        }
        free(env->items);
        env->items = NULL;
    }
    free(env->slots);
    env->slots = NULL;
    env->count = 0;
    env->cap = 0;
    env->slot_cap = 0;
}

static void env_rehash(Env *env, size_t new_cap) {
    size_t *new_slots = malloc(new_cap * sizeof(size_t));
    if (!new_slots) { perror("malloc"); exit(1); }
    for (size_t i = 0; i < new_cap; i++) new_slots[i] = NERW_ENV_EMPTY;
    size_t mask = new_cap - 1;
    for (size_t i = 0; i < env->count; i++) {
        size_t idx = env_hash(env->items[i].name) & mask;
        while (new_slots[idx] != NERW_ENV_EMPTY) {
            idx = (idx + 1) & mask;
        }
        new_slots[idx] = i;
    }
    free(env->slots);
    env->slots = new_slots;
    env->slot_cap = new_cap;
}

static void env_ensure_slots(Env *env) {
    if (env->slot_cap == 0) {
        env_rehash(env, 64);
        return;
    }
    if ((env->count + 1) * 10 >= env->slot_cap * 7) {
        env_rehash(env, env->slot_cap * 2);
    }
}

static Var *env_find(Env *env, const char *name) {
    if (env->slot_cap == 0 || env->count == 0) return NULL;
    size_t mask = env->slot_cap - 1;
    size_t idx = env_hash(name) & mask;
    while (true) {
        size_t item_idx = env->slots[idx];
        if (item_idx == NERW_ENV_EMPTY) return NULL;
        if (strcmp(env->items[item_idx].name, name) == 0) {
            return &env->items[item_idx];
        }
        idx = (idx + 1) & mask;
    }
}

static void env_set(Env *env, const char *name, Value val, bool make_const, int line) {
    Var *existing = env_find(env, name);
    if (existing) {
        if (existing->is_const) {
            char msg[128];
            snprintf(msg, sizeof(msg), "Cannot modify constant '%s'", name);
            val_free(&val);
            die(line, msg);
        }
        val_free(&existing->val);
        existing->val = val;
        if (make_const) existing->is_const = true;
        return;
    }
    if (env->count == env->cap) {
        env->cap = env->cap ? env->cap * 2 : 32;
        env->items = realloc(env->items, env->cap * sizeof(Var));
        if (!env->items) { perror("realloc"); exit(1); }
    }
    size_t item_idx = env->count;
    env->items[item_idx].name = xstrdup(name);
    env->items[item_idx].val = val;
    env->items[item_idx].is_const = make_const;
    env->count++;
    env_ensure_slots(env);
    size_t mask = env->slot_cap - 1;
    size_t idx = env_hash(name) & mask;
    while (env->slots[idx] != NERW_ENV_EMPTY) {
        idx = (idx + 1) & mask;
    }
    env->slots[idx] = item_idx;
}

static Token *peek(VM *vm) {
    return &vm->tokens.items[vm->pos];
}

static Token *advance(VM *vm) {
    Token *t = &vm->tokens.items[vm->pos];
    if (t->type != TOK_EOF) vm->pos++;
    return t;
}

static bool match_ident(VM *vm, const char *kw) {
    Token *t = peek(vm);
    if (t->type == TOK_IDENT && strcmp(t->text, kw) == 0) {
        advance(vm);
        return true;
    }
    return false;
}

static bool check_ident(VM *vm, const char *kw) {
    Token *t = peek(vm);
    return (t->type == TOK_IDENT && strcmp(t->text, kw) == 0);
}

static void expect_ident(VM *vm, const char *kw) {
    Token *t = peek(vm);
    if (!match_ident(vm, kw)) {
        char msg[128];
        snprintf(msg, sizeof(msg), "Expected '%s'", kw);
        die(t->line, msg);
    }
}

static char *expect_var_name(VM *vm) {
    Token *t = peek(vm);
    if (t->type != TOK_IDENT) die(t->line, "Expected variable name");
    advance(vm);
    return t->text;
}

static void skip_newlines(VM *vm) {
    while (peek(vm)->type == TOK_NEWLINE) advance(vm);
}

static bool is_stmt_end(Token *t) {
    return t->type == TOK_NEWLINE || t->type == TOK_EOF || t->type == TOK_END;
}

static bool is_implicit_concat_next(Token *t) {
    if (t->type == TOK_STRING || t->type == TOK_NUMBER) return true;
    if (t->type == TOK_IDENT) {
        const char *s = t->text;
        if (!s) return false;
        if (strcmp(s, "from") == 0 || strcmp(s, "into") == 0 ||
            strcmp(s, "errors") == 0 || strcmp(s, "status") == 0 ||
            strcmp(s, "or") == 0 || strcmp(s, "stop") == 0 ||
            strcmp(s, "else") == 0 || strcmp(s, "then") == 0 ||
            strcmp(s, "and") == 0 || strcmp(s, "is") == 0 ||
            strcmp(s, "not") == 0 || strcmp(s, "to") == 0 ||
            strcmp(s, "as") == 0 || strcmp(s, "be") == 0 ||
            strcmp(s, "times") == 0 || strcmp(s, "exists") == 0 ||
            strcmp(s, "second") == 0 || strcmp(s, "seconds") == 0) {
            return false;
        }
        return true;
    }
    return false;
}

static Value parse_primary(VM *vm) {
    Token *t = peek(vm);
    if (t->type == TOK_STRING) {
        advance(vm);
        return val_string(xstrdup(t->text));
    }
    if (t->type == TOK_NUMBER) {
        advance(vm);
        return val_number(t->num);
    }
    if (t->type == TOK_MINUS) {
        advance(vm);
        Token *n = peek(vm);
        if (n->type != TOK_NUMBER) die(t->line, "Expected number after '-'");
        advance(vm);
        return val_number(-n->num);
    }
    if (t->type == TOK_IDENT) {
        Var *v = env_find(&vm->env, t->text);
        if (!v) {
            char msg[128];
            snprintf(msg, sizeof(msg), "Undefined variable '%s'", t->text);
            die(t->line, msg);
        }
        advance(vm);
        return val_clone(v->val);
    }
    die(t->line, "Expected value (string, number, or variable)");
    return val_number(0);
}

static Value parse_expr(VM *vm) {
    Value left = parse_primary(vm);
    while (peek(vm)->type == TOK_PLUS || peek(vm)->type == TOK_MINUS ||
           (left.type == VAL_STRING && is_implicit_concat_next(peek(vm)))) {
        Token *next = peek(vm);
        if (next->type == TOK_PLUS || next->type == TOK_MINUS) {
            Token *op = advance(vm);
            Value right = parse_primary(vm);
            if (op->type == TOK_PLUS && (left.type == VAL_STRING || right.type == VAL_STRING)) {
                char *ls = val_to_cstr(left);
                char *rs = val_to_cstr(right);
                size_t l1 = strlen(ls), l2 = strlen(rs);
                char *comb = malloc(l1 + l2 + 1);
                if (!comb) { perror("malloc"); exit(1); }
                memcpy(comb, ls, l1);
                memcpy(comb + l1, rs, l2 + 1);
                free(ls);
                free(rs);
                val_free(&left);
                val_free(&right);
                left = val_string(comb);
            } else {
                long a = val_to_num(left, op->line);
                long b = val_to_num(right, op->line);
                val_free(&left);
                val_free(&right);
                left = val_number(op->type == TOK_PLUS ? (a + b) : (a - b));
            }
        } else {
            Value right = parse_primary(vm);
            char *ls = val_to_cstr(left);
            char *rs = val_to_cstr(right);
            size_t l1 = strlen(ls), l2 = strlen(rs);
            char *comb = malloc(l1 + l2 + 1);
            if (!comb) { perror("malloc"); exit(1); }
            memcpy(comb, ls, l1);
            memcpy(comb + l1, rs, l2 + 1);
            free(ls);
            free(rs);
            val_free(&left);
            val_free(&right);
            left = val_string(comb);
        }
    }
    return left;
}


static bool proc_is_running_name(const char *name) {
    if (!name || !*name) return false;
    DIR *d = opendir("/proc");
    if (!d) return false;
    bool found = false;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        if (ent->d_name[0] < '0' || ent->d_name[0] > '9') continue;
        char path[280];
        snprintf(path, sizeof(path), "/proc/%s/comm", ent->d_name);
        FILE *f = fopen(path, "r");
        if (!f) continue;
        char comm[256];
        if (fgets(comm, sizeof(comm), f)) {
            size_t len = strlen(comm);
            while (len > 0 && (comm[len - 1] == '\n' || comm[len - 1] == '\r')) {
                comm[--len] = '\0';
            }
            if (strcmp(comm, name) == 0) {
                found = true;
                fclose(f);
                break;
            }
        }
        fclose(f);
    }
    closedir(d);
    return found;
}

static bool value_is_truthy(Value v) {
    if (v.type == VAL_NUMBER) return v.num != 0;
    return v.str && v.str[0] != '\0';
}

static bool eval_single_condition(VM *vm) {
    bool negate = match_ident(vm, "not");
    int line = peek(vm)->line;
    bool result = false;

    if (match_ident(vm, "failed")) {
        result = (vm->last_exit_code != 0);
        return negate ? !result : result;
    }
    if (match_ident(vm, "succeeded")) {
        result = (vm->last_exit_code == 0);
        return negate ? !result : result;
    }

    if (check_ident(vm, "file") || check_ident(vm, "folder")) {
        size_t saved_pos = vm->pos;
        bool want_dir = check_ident(vm, "folder");
        advance(vm);
        Value pval = parse_expr(vm);
        if (check_ident(vm, "exists")) {
            advance(vm);
            char *path = val_to_cstr(pval);
            val_free(&pval);
            struct stat st;
            if (stat(path, &st) == 0) {
                result = want_dir ? S_ISDIR(st.st_mode) : S_ISREG(st.st_mode);
            } else {
                result = false;
            }
            free(path);
            return negate ? !result : result;
        }
        val_free(&pval);
        vm->pos = saved_pos;
    }

    Value left = parse_expr(vm);
    if (!check_ident(vm, "is")) {
        result = value_is_truthy(left);
        val_free(&left);
        return negate ? !result : result;
    }
    advance(vm);

    if (match_ident(vm, "running")) {
        char *pname = val_to_cstr(left);
        val_free(&left);
        result = proc_is_running_name(pname);
        free(pname);
        return negate ? !result : result;
    }

    bool op_not = match_ident(vm, "not");
    int cmp_mode = 0; // 0 = eq, -1 = less, 1 = greater
    if (match_ident(vm, "less")) {
        expect_ident(vm, "than");
        cmp_mode = -1;
    } else if (match_ident(vm, "greater")) {
        expect_ident(vm, "than");
        cmp_mode = 1;
    }
    Value right = parse_expr(vm);

    if (cmp_mode == 0) {
        if (left.type == VAL_NUMBER && right.type == VAL_NUMBER) {
            result = (left.num == right.num);
        } else {
            char *ls = val_to_cstr(left);
            char *rs = val_to_cstr(right);
            result = (strcmp(ls, rs) == 0);
            free(ls);
            free(rs);
        }
        if (op_not) result = !result;
    } else {
        long a = val_to_num(left, line);
        long b = val_to_num(right, line);
        result = (cmp_mode < 0) ? (a < b) : (a > b);
        if (op_not) result = !result;
    }

    val_free(&left);
    val_free(&right);
    return negate ? !result : result;
}

static bool eval_condition(VM *vm) {
    bool result = eval_single_condition(vm);
    while (match_ident(vm, "and")) {
        if (!result) {
            while (!is_stmt_end(peek(vm))) {
                advance(vm);
            }
            return false;
        }
        result = eval_single_condition(vm);
    }
    return result;
}

static void trim_trailing_newline(char *s) {
    if (!s) return;
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r')) {
        s[--len] = '\0';
    }
}

static bool cmd_needs_shell(const char *cmd) {
    if (!cmd || !*cmd) return true;
    for (const char *p = cmd; *p; p++) {
        switch (*p) {
            case '|': case '&': case ';': case '<': case '>':
            case '$': case '`': case '*': case '?': case '[': case ']':
            case '(': case ')': case '{': case '}': case '~': case '#':
            case '\'': case '"': case '\\': case '\n': case '\r':
                return true;
            default:
                break;
        }
    }
    return false;
}

static char **split_simple_argv(const char *cmd, char **backing_out) {
    char *copy = strdup(cmd);
    if (!copy) { perror("strdup"); exit(1); }
    size_t cap = 8, argc = 0;
    char **argv = malloc(cap * sizeof(char *));
    if (!argv) { perror("malloc"); exit(1); }

    char *p = copy;
    while (*p) {
        while (*p == ' ' || *p == '\t') p++;
        if (!*p) break;
        if (argc + 1 >= cap) {
            cap *= 2;
            argv = realloc(argv, cap * sizeof(char *));
            if (!argv) { perror("realloc"); exit(1); }
        }
        argv[argc++] = p;
        while (*p && *p != ' ' && *p != '\t') p++;
        if (*p) *p++ = '\0';
    }
    argv[argc] = NULL;
    if (argc == 0) {
        free(argv);
        free(copy);
        *backing_out = NULL;
        return NULL;
    }
    *backing_out = copy;
    return argv;
}

static int exec_shell_cmd(
    const char *cmd,
    const char *stdin_data,
    bool cap_stdout,
    char **out_stdout,
    bool cap_stderr,
    char **out_stderr,
    int line
) {
    bool use_direct = (!stdin_data || stdin_data[0] == '\0') && !cmd_needs_shell(cmd);
    char *argv_backing = NULL;
    char **direct_argv = use_direct ? split_simple_argv(cmd, &argv_backing) : NULL;
    if (use_direct && !direct_argv) use_direct = false;

    int in_pipe[2] = {-1, -1};
    int out_pipe[2] = {-1, -1};
    int err_pipe[2] = {-1, -1};

    if (stdin_data && pipe(in_pipe) < 0) die(line, "Failed to create stdin pipe");
    if (cap_stdout && pipe(out_pipe) < 0) die(line, "Failed to create stdout pipe");
    if (cap_stderr && pipe(err_pipe) < 0) die(line, "Failed to create stderr pipe");

    struct sigaction sa_ign, sa_old_int, sa_old_quit;
    memset(&sa_ign, 0, sizeof(sa_ign));
    sa_ign.sa_handler = SIG_IGN;
    sigaction(SIGINT, &sa_ign, &sa_old_int);
    sigaction(SIGQUIT, &sa_ign, &sa_old_quit);

    pid_t pid = fork();
    if (pid < 0) die(line, "fork() failed");

    if (pid == 0) {
        sigaction(SIGINT, &sa_old_int, NULL);
        sigaction(SIGQUIT, &sa_old_quit, NULL);

        if (stdin_data) {
            close(in_pipe[1]);
            dup2(in_pipe[0], STDIN_FILENO);
            close(in_pipe[0]);
        }
        if (cap_stdout) {
            close(out_pipe[0]);
            dup2(out_pipe[1], STDOUT_FILENO);
            close(out_pipe[1]);
        }
        if (cap_stderr) {
            close(err_pipe[0]);
            dup2(err_pipe[1], STDERR_FILENO);
            close(err_pipe[1]);
        }
        if (use_direct && direct_argv) {
            execvp(direct_argv[0], direct_argv);
            _exit(127);
        }
        execl("/bin/sh", "sh", "-c", cmd, (char *)NULL);
        _exit(127);
    }

    if (stdin_data) close(in_pipe[0]);
    if (cap_stdout) close(out_pipe[1]);
    if (cap_stderr) close(err_pipe[1]);

    size_t in_len = stdin_data ? strlen(stdin_data) : 0;
    size_t in_off = 0;

    if (stdin_data && in_len == 0) {
        close(in_pipe[1]);
        in_pipe[1] = -1;
    }

    if (in_pipe[1] >= 0) fcntl(in_pipe[1], F_SETFL, O_NONBLOCK);
    if (cap_stdout) fcntl(out_pipe[0], F_SETFL, O_NONBLOCK);
    if (cap_stderr) fcntl(err_pipe[0], F_SETFL, O_NONBLOCK);

    size_t out_cap = 256, out_len = 0;
    char *out_buf = cap_stdout ? malloc(out_cap) : NULL;
    if (out_buf) out_buf[0] = '\0';

    size_t err_cap = 256, err_len = 0;
    char *err_buf = cap_stderr ? malloc(err_cap) : NULL;
    if (err_buf) err_buf[0] = '\0';

    while (in_pipe[1] >= 0 || (cap_stdout && out_pipe[0] >= 0) || (cap_stderr && err_pipe[0] >= 0)) {
        struct pollfd pfds[3];
        int nfds = 0;

        if (in_pipe[1] >= 0) {
            pfds[nfds++] = (struct pollfd){in_pipe[1], POLLOUT, 0};
        }
        if (cap_stdout && out_pipe[0] >= 0) {
            pfds[nfds++] = (struct pollfd){out_pipe[0], POLLIN, 0};
        }
        if (cap_stderr && err_pipe[0] >= 0) {
            pfds[nfds++] = (struct pollfd){err_pipe[0], POLLIN, 0};
        }

        if (nfds == 0) break;
        int pr = poll(pfds, nfds, -1);
        if (pr < 0) {
            if (errno == EINTR) continue;
            break;
        }

        for (int i = 0; i < nfds; i++) {
            int fd = pfds[i].fd;
            short rev = pfds[i].revents;
            if (!rev) continue;

            if (fd == in_pipe[1]) {
                if (rev & (POLLERR | POLLHUP)) {
                    close(in_pipe[1]);
                    in_pipe[1] = -1;
                } else if (rev & POLLOUT) {
                    ssize_t w = write(in_pipe[1], stdin_data + in_off, in_len - in_off);
                    if (w > 0) {
                        in_off += (size_t)w;
                        if (in_off >= in_len) {
                            close(in_pipe[1]);
                            in_pipe[1] = -1;
                        }
                    } else if (w < 0 && errno != EAGAIN && errno != EINTR) {
                        close(in_pipe[1]);
                        in_pipe[1] = -1;
                    }
                }
            } else if (cap_stdout && fd == out_pipe[0]) {
                char chunk[4096];
                ssize_t r = read(out_pipe[0], chunk, sizeof(chunk));
                if (r > 0) {
                    for (ssize_t k = 0; k < r; k++) {
                        if (chunk[k] == '\0') chunk[k] = ' ';
                    }
                    if (out_len < MAX_CAPTURE_BYTES) {
                        size_t take = (size_t)r;
                        if (out_len + take > MAX_CAPTURE_BYTES) take = MAX_CAPTURE_BYTES - out_len;
                        while (out_len + take + 1 >= out_cap) {
                            out_cap *= 2;
                            out_buf = realloc(out_buf, out_cap);
                        }
                        memcpy(out_buf + out_len, chunk, take);
                        out_len += take;
                        out_buf[out_len] = '\0';
                    }
                } else if (r == 0 || (r < 0 && errno != EAGAIN && errno != EINTR)) {
                    close(out_pipe[0]);
                    out_pipe[0] = -1;
                }
            } else if (cap_stderr && fd == err_pipe[0]) {
                char chunk[4096];
                ssize_t r = read(err_pipe[0], chunk, sizeof(chunk));
                if (r > 0) {
                    for (ssize_t k = 0; k < r; k++) {
                        if (chunk[k] == '\0') chunk[k] = ' ';
                    }
                    if (err_len < MAX_CAPTURE_BYTES) {
                        size_t take = (size_t)r;
                        if (err_len + take > MAX_CAPTURE_BYTES) take = MAX_CAPTURE_BYTES - err_len;
                        while (err_len + take + 1 >= err_cap) {
                            err_cap *= 2;
                            err_buf = realloc(err_buf, err_cap);
                        }
                        memcpy(err_buf + err_len, chunk, take);
                        err_len += take;
                        err_buf[err_len] = '\0';
                    }
                } else if (r == 0 || (r < 0 && errno != EAGAIN && errno != EINTR)) {
                    close(err_pipe[0]);
                    err_pipe[0] = -1;
                }
            }
        }
    }

    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) break;
    }

    sigaction(SIGINT, &sa_old_int, NULL);
    sigaction(SIGQUIT, &sa_old_quit, NULL);

    int exit_code = 1;
    if (WIFEXITED(status)) exit_code = WEXITSTATUS(status);
    else if (WIFSIGNALED(status)) exit_code = 128 + WTERMSIG(status);

    if (cap_stdout) {
        trim_trailing_newline(out_buf);
        *out_stdout = out_buf;
    }
    if (cap_stderr) {
        trim_trailing_newline(err_buf);
        *out_stderr = err_buf;
    }
    free(direct_argv);
    free(argv_backing);
    return exit_code;
}

static bool token_opens_block(Token *t) {
    return t->type == TOK_IDENT && t->text &&
           (strcmp(t->text, "if") == 0 ||
            strcmp(t->text, "repeat") == 0 ||
            strcmp(t->text, "while") == 0);
}

static void skip_block(VM *vm) {
    int start_line = peek(vm)->line;
    int depth = 1;
    while (depth > 0 && peek(vm)->type != TOK_EOF) {
        Token *cur = advance(vm);
        if (token_opens_block(cur)) {
            depth++;
        } else if (depth == 1 && cur->type == TOK_IDENT && cur->text && strcmp(cur->text, "else") == 0) {
            vm->pos--;
            return;
        } else if (cur->type == TOK_END) {
            depth--;
        }
    }
    if (depth != 0) die(start_line, "Unclosed block, expected 'end'");
}

static void exec_statement(VM *vm);

static void exec_block(VM *vm) {
    int start_line = peek(vm)->line;
    while (peek(vm)->type != TOK_END &&
           peek(vm)->type != TOK_EOF &&
           !check_ident(vm, "else")) {
        skip_newlines(vm);
        if (peek(vm)->type == TOK_END ||
            peek(vm)->type == TOK_EOF ||
            check_ident(vm, "else")) break;
        exec_statement(vm);
    }
    if (check_ident(vm, "else")) {
        return;
    }
    if (peek(vm)->type != TOK_END) die(start_line, "Expected 'end'");
    advance(vm);
}

static void exec_statement(VM *vm) {
    skip_newlines(vm);
    Token *t = peek(vm);
    if (t->type == TOK_EOF || t->type == TOK_END) return;

    if (match_ident(vm, "let")) {
        int line = t->line;
        char *name = expect_var_name(vm);
        expect_ident(vm, "be");
        Value v = parse_expr(vm);
        env_set(&vm->env, name, v, false, line);
        return;
    }

    if (match_ident(vm, "keep")) {
        int line = t->line;
        char *name = expect_var_name(vm);
        expect_ident(vm, "as");
        Value v = parse_expr(vm);
        env_set(&vm->env, name, v, true, line);
        return;
    }

    if (match_ident(vm, "log")) {
        bool first = true;
        while (!is_stmt_end(peek(vm))) {
            Value v = parse_expr(vm);
            char *s = val_to_cstr(v);
            if (!first) putchar(' ');
            fputs(s, stdout);
            first = false;
            free(s);
            val_free(&v);
        }
        putchar('\n');
        fflush(stdout);
        return;
    }

    if (match_ident(vm, "wait")) {
        int line = t->line;
        Value v = parse_expr(vm);
        long sec = val_to_num(v, line);
        val_free(&v);
        if (!match_ident(vm, "second") && !match_ident(vm, "seconds")) {
            die(line, "Expected 'second' or 'seconds' after wait duration");
        }
        if (sec > 0) sleep((unsigned int)sec);
        return;
    }

    if (match_ident(vm, "arg")) {
        int line = t->line;
        Value idx_val = parse_expr(vm);
        long idx = val_to_num(idx_val, line);
        val_free(&idx_val);
        expect_ident(vm, "into");
        char *var_name = expect_var_name(vm);

        bool has_default = false;
        Value def_val = val_string(xstrdup(""));
        if (match_ident(vm, "or")) {
            has_default = true;
            val_free(&def_val);
            def_val = parse_expr(vm);
        }

        if (idx >= 1 && idx <= vm->script_argc) {
            val_free(&def_val);
            env_set(&vm->env, var_name, val_string(xstrdup(vm->script_argv[idx - 1])), false, line);
        } else if (has_default) {
            env_set(&vm->env, var_name, def_val, false, line);
        } else {
            val_free(&def_val);
            char msg[128];
            snprintf(msg, sizeof(msg), "Missing required CLI argument %ld", idx);
            die(line, msg);
        }
        return;
    }

    if (match_ident(vm, "write")) {
        int line = t->line;
        Value content_val = parse_expr(vm);
        char *content = val_to_cstr(content_val);
        val_free(&content_val);

        expect_ident(vm, "to");
        Value path_val = parse_expr(vm);
        char *path = val_to_cstr(path_val);
        val_free(&path_val);

        FILE *f = fopen(path, "w");
        if (!f) {
            char msg[256];
            snprintf(msg, sizeof(msg), "Cannot write to '%s': %s", path, strerror(errno));
            free(content);
            free(path);
            die(line, msg);
        }
        fputs(content, f);
        fclose(f);
        free(content);
        free(path);
        return;
    }

    if (match_ident(vm, "read")) {
        int line = t->line;
        Value path_val = parse_expr(vm);
        char *path = val_to_cstr(path_val);
        val_free(&path_val);

        expect_ident(vm, "into");
        char *var_name = expect_var_name(vm);

        FILE *f = fopen(path, "r");
        if (!f) {
            char msg[256];
            snprintf(msg, sizeof(msg), "Cannot read '%s': %s", path, strerror(errno));
            free(path);
            die(line, msg);
        }
        fseek(f, 0, SEEK_END);
        long sz = ftell(f);
        if (sz < 0) sz = 0;
        fseek(f, 0, SEEK_SET);
        char *buf = malloc((size_t)sz + 1);
        if (!buf) { perror("malloc"); exit(1); }
        size_t n = fread(buf, 1, (size_t)sz, f);
        buf[n] = '\0';
        fclose(f);
        free(path);

        env_set(&vm->env, var_name, val_string(buf), false, line);
        return;
    }

    if (match_ident(vm, "run")) {
        int line = t->line;
        Value cmd_val = parse_expr(vm);
        char *cmd = val_to_cstr(cmd_val);
        val_free(&cmd_val);

        char *from_var = NULL;
        char *into_var = NULL;
        char *err_var = NULL;
        char *status_var = NULL;
        char *or_stop_msg = NULL;

        while (!is_stmt_end(peek(vm))) {
            if (match_ident(vm, "from")) {
                from_var = expect_var_name(vm);
            } else if (match_ident(vm, "into")) {
                into_var = expect_var_name(vm);
            } else if (match_ident(vm, "errors")) {
                err_var = expect_var_name(vm);
            } else if (match_ident(vm, "status")) {
                status_var = expect_var_name(vm);
            } else if (match_ident(vm, "or")) {
                expect_ident(vm, "stop");
                Value msg_val = parse_expr(vm);
                free(or_stop_msg);
                or_stop_msg = val_to_cstr(msg_val);
                val_free(&msg_val);
            } else {
                die(peek(vm)->line, "Unexpected clause after 'run'");
            }
        }

        char *stdin_str = NULL;
        if (from_var) {
            Var *fv = env_find(&vm->env, from_var);
            if (!fv) {
                char msg[128];
                snprintf(msg, sizeof(msg), "Undefined variable '%s' in 'from'", from_var);
                die(line, msg);
            }
            stdin_str = val_to_cstr(fv->val);
        }

        char *captured_out = NULL;
        char *captured_err = NULL;
        int exit_code = exec_shell_cmd(
            cmd,
            stdin_str,
            into_var != NULL,
            &captured_out,
            err_var != NULL,
            &captured_err,
            line
        );

        free(stdin_str);
        free(cmd);

        vm->last_exit_code = exit_code;
        if (into_var) env_set(&vm->env, into_var, val_string(captured_out), false, line);
        if (err_var) env_set(&vm->env, err_var, val_string(captured_err), false, line);
        if (status_var) env_set(&vm->env, status_var, val_number(exit_code), false, line);

        bool has_else = false;
        bool has_if_check = false;
        size_t saved_pos = vm->pos;
        skip_newlines(vm);
        if (check_ident(vm, "else")) {
            has_else = true;
        } else if (check_ident(vm, "if")) {
            has_if_check = true;
            vm->pos = saved_pos;
        } else {
            vm->pos = saved_pos;
        }

        if (exit_code != 0) {
            if (or_stop_msg) {
                fprintf(stderr, "%s\n", or_stop_msg);
                free(or_stop_msg);
                exit(exit_code);
            }
            if (has_else) {
                advance(vm); // consume 'else'
                skip_newlines(vm);
                exec_block(vm);
                free(or_stop_msg);
                return;
            }
            if (!status_var && !has_if_check) {
                char msg[128];
                snprintf(msg, sizeof(msg), "Command failed with exit code %d", exit_code);
                die(line, msg);
            }
        } else if (has_else) {
            advance(vm); // consume 'else'
            skip_newlines(vm);
            skip_block(vm);
        }

        free(or_stop_msg);
        return;
    }

    if (match_ident(vm, "if")) {
        bool cond = eval_condition(vm);
        match_ident(vm, "then");
        skip_newlines(vm);
        if (cond) {
            exec_block(vm);
            size_t saved = vm->pos;
            skip_newlines(vm);
            if (match_ident(vm, "else")) {
                skip_newlines(vm);
                skip_block(vm);
            } else {
                vm->pos = saved;
            }
        } else {
            skip_block(vm);
            size_t saved = vm->pos;
            skip_newlines(vm);
            if (match_ident(vm, "else")) {
                skip_newlines(vm);
                exec_block(vm);
            } else {
                vm->pos = saved;
            }
        }
        return;
    }

    if (match_ident(vm, "repeat")) {
        int line = t->line;
        Value count_val = parse_expr(vm);
        long times = val_to_num(count_val, line);
        val_free(&count_val);
        expect_ident(vm, "times");
        skip_newlines(vm);
        size_t block_pos = vm->pos;
        if (times <= 0) {
            skip_block(vm);
            return;
        }
        for (long i = 0; i < times; i++) {
            vm->pos = block_pos;
            exec_block(vm);
        }
        return;
    }

    if (match_ident(vm, "while")) {
        size_t cond_pos = vm->pos;
        while (true) {
            vm->pos = cond_pos;
            bool cond = eval_condition(vm);
            skip_newlines(vm);
            if (!cond) {
                skip_block(vm);
                break;
            }
            exec_block(vm);
        }
        return;
    }

    char msg[128];
    snprintf(msg, sizeof(msg), "Unknown statement starting with '%s'", t->text ? t->text : "token");
    die(t->line, msg);
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <script.Nerw> [args...]\n", argv[0]);
        return 1;
    }

    const char *script_path = argv[1];
    FILE *f = fopen(script_path, "r");
    if (!f) {
        fprintf(stderr, "Cannot open '%s': %s\n", script_path, strerror(errno));
        return 1;
    }

    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    if (sz < 0) sz = 0;
    fseek(f, 0, SEEK_SET);

    char *source = malloc((size_t)sz + 1);
    if (!source) { perror("malloc"); return 1; }
    g_active_source = source;
    size_t n = fread(source, 1, (size_t)sz, f);
    source[n] = '\0';
    fclose(f);

    VM vm = {0};
    g_active_vm = &vm;
    vm.tokens = lex_source(source);
    vm.script_argc = argc - 2;
    vm.script_argv = &argv[2];

    while (peek(&vm)->type != TOK_EOF) {
        skip_newlines(&vm);
        if (peek(&vm)->type == TOK_EOF) break;

        if (peek(&vm)->type == TOK_END) {
            Token *t = peek(&vm);
            die(t->line, "Unexpected 'end' outside a block");
        }

        exec_statement(&vm);
    }

    nerw_cleanup_active_vm();
    return 0;
}
