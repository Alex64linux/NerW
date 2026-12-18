#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char *name;
    long val;
    int is_str;
    char *sval;
} Var;

static int run_vars_1k(void) {
    int n = 1000;
    Var *vars = calloc((size_t)n, sizeof(Var));
    if (!vars) return 1;
    char buf[32];
    for (int i = 0; i < n; i++) {
        snprintf(buf, sizeof(buf), "v%d", i + 1);
        vars[i].name = strdup(buf);
        vars[i].val = i + 1;
        if (!vars[i].name) return 1;
    }
    printf("%ld\n", vars[n - 1].val);
    for (int i = 0; i < n; i++) {
        free(vars[i].name);
        free(vars[i].sval);
    }
    free(vars);
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 2) return 2;
    const char *m = argv[1];

    if (!strcmp(m, "empty")) return 0;
    if (!strcmp(m, "print")) { printf("ok\n"); return 0; }
    if (!strcmp(m, "assign")) { volatile long x = 1; (void)x; return 0; }
    if (!strcmp(m, "reassign")) { volatile long x = 1; x = 2; (void)x; return 0; }
    if (!strcmp(m, "arith")) { volatile long x = 10 - 3 + 5; (void)x; return 0; }
    if (!strcmp(m, "concat")) {
        char out[64];
        snprintf(out, sizeof(out), "%s%d", "hi", 5);
        printf("%s\n", out);
        return 0;
    }
    if (!strcmp(m, "cond")) {
        if (1 == 1) printf("ok\n");
        return 0;
    }
    if (!strcmp(m, "loop_1k")) {
        long s = 0;
        for (int i = 0; i < 1000; i++) s += 1;
        printf("%ld\n", s);
        return 0;
    }
    if (!strcmp(m, "loop_100k")) {
        long s = 0;
        for (int i = 0; i < 100000; i++) s += 1;
        printf("%ld\n", s);
        return 0;
    }
    if (!strcmp(m, "nested_100")) {
        long s = 0;
        for (int i = 0; i < 100; i++)
            for (int j = 0; j < 100; j++)
                s += 1;
        printf("%ld\n", s);
        return 0;
    }
    if (!strcmp(m, "vars_1k")) return run_vars_1k();
    if (!strcmp(m, "io_rw")) {
        if (argc < 3) return 2;
        FILE *fp = fopen(argv[2], "wb");
        if (!fp) return 1;
        fwrite("hello", 1, 5, fp);
        fclose(fp);
        fp = fopen(argv[2], "rb");
        if (!fp) return 1;
        char buf[16] = {0};
        size_t n = fread(buf, 1, 5, fp);
        fclose(fp);
        fwrite(buf, 1, n, stdout);
        putchar('\n');
        return 0;
    }
    if (!strcmp(m, "proc")) {
        int rc = system("true");
        return (rc == 0) ? 0 : 1;
    }
    return 2;
}
