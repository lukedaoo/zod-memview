#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#if defined(__clang__)
    #define CC_BIN "clang"
#elif defined(__GNUC__)
    #define CC_BIN "gcc"
#else
    #error "build.c needs gcc or clang. Edit CC_BIN for another compiler."
#endif

#ifdef _WIN32
    #include <direct.h>
    #define mkdir(path, mode) _mkdir(path)
    #define LIBS              "-lws2_32"
#else
    #define LIBS "-lpthread"
#endif

#define CC  CC_BIN " -std=c99 -O2 -Wall -Wextra -DZOD_LIB_STATIC -Ithirdparty/zod-corelib"
#define ZOD "thirdparty/zod-corelib/zod.c"
#define OBJ "build/zod.o"

static const char *programs[][2] = {
    // source, output
    { "cli.c", "cli" },
    { "example-client.c", "example-client" },
    { "zlog-viewer.c", "zlog-viewer" },
};

static int stale(const char *out, const char *in) {
    struct stat out_info, in_info;

    return stat(out, &out_info) || (!stat(in, &in_info) && in_info.st_mtime > out_info.st_mtime);
}

static int has_code(const char *path) {
    struct stat info;

    return !stat(path, &info) && info.st_size > 0;
}

static int run(const char *cmd) {
    printf("> %s\n", cmd);

    return system(cmd);
}

static const char *tests[] = { "tests/zlog_dump_test.c" };

int main(int argc, char **argv) {
    char cmd[512];

    mkdir("build", 0755);
    if (stale(OBJ, ZOD) && run(CC " -c " ZOD " -o " OBJ)) {
        return 1;
    }
    for (size_t i = 0; i < sizeof(programs) / sizeof(programs[0]); i++) {
        if (!has_code(programs[i][0])) {
            printf("skip %s (missing or empty)\n", programs[i][0]);
            continue;
        }
        snprintf(cmd, sizeof(cmd), CC " %s " OBJ " -o build/%s " LIBS, programs[i][0],
                 programs[i][1]);
        if (run(cmd)) {
            return 1;
        }
    }

    if (argc < 2 || strcmp(argv[1], "test")) {
        return 0;
    }
    for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); i++) {
        snprintf(cmd, sizeof(cmd), CC " %s " OBJ " -o build/test " LIBS, tests[i]);
        if (run(cmd) || run("build/test")) {
            return 1;
        }
    }

    return 0;
}
