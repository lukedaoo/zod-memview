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

#define CC  CC_BIN " -std=c99 -O2 -Wall -Wextra -DZOD_LIB_STATIC -I. -Ithirdparty/zod-corelib"
#define ZOD "thirdparty/zod-corelib/zod.c"
#define OBJ "build/zod.o"
// Memtrack needs the hooks on: the program and zod.c must be built with the same mode.
#define OBJ_TRACK   "build/zod_track.o"
#define TRACK_FLAGS "-DZOD_MEM_MODE=ZOD_MEM_MODE_PROFILE"

static const char *programs[][4] = {
    // main source, more sources, output, compile flags (TRACK_FLAGS: memtrack on)
    { "tools/zlog-viewer.c", "memview_dump.c", "zlog-viewer", "" },
    { "tools/example-server.c", "memview_config.c memview_server.c server/tcp_server.c",
      "example-server", "" },
    { "tools/example-client.c", "memview_config.c", "example-client", TRACK_FLAGS },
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

// zod.c built with the same flags as the program that links it.
static const char *object_for(const char *flags) {
    char cmd[512];
    const char *obj = flags[0] ? OBJ_TRACK : OBJ;

    snprintf(cmd, sizeof(cmd), CC " %s -c " ZOD " -o %s", flags, obj);

    return !stale(obj, ZOD) || !run(cmd) ? obj : NULL;
}

static int build(const char *main_c, const char *more_c, const char *out, const char *flags) {
    char        cmd[512];
    const char *obj = object_for(flags);

    if (obj == NULL) {
        return 1;
    }
    snprintf(cmd, sizeof(cmd), CC " %s %s %s %s -o %s " LIBS, flags, main_c, more_c, obj, out);

    return run(cmd);
}

static const char *tests[][2] = {
    // test source, compile flags (TRACK_FLAGS: memtrack on)
    { "tests/zlog_text_test.c", "" },
    { "tests/memview_dump_test.c", "" },
    { "tests/zlog_viewer_args_test.c", "" },
    { "tests/tcp_server_life_test.c", "" },
    { "tests/tcp_server_feed_test.c", "" },
    { "tests/example_server_test.c", "" },
    { "tests/example_server_args_test.c", "" },
    { "tests/memview_server_config_test.c", "" },
    { "tests/memview_server_test.c", "" },
    { "tests/example_client_args_test.c", "" },
    { "tests/example_client_config_test.c", "" },
    { "tests/example_client_run_test.c", TRACK_FLAGS },
};

int main(int argc, char **argv) {
    char cmd[512];

    mkdir("build", 0755);
    for (size_t i = 0; i < sizeof(programs) / sizeof(programs[0]); i++) {
        if (!has_code(programs[i][0])) {
            printf("skip %s (missing or empty)\n", programs[i][0]);
            continue;
        }
        snprintf(cmd, sizeof(cmd), "build/%s", programs[i][2]);
        if (build(programs[i][0], programs[i][1], cmd, programs[i][3])) {
            return 1;
        }
    }

    if (argc < 2 || strcmp(argv[1], "test")) {
        return 0;
    }
    for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); i++) {
        if (build(tests[i][0], "", "build/test", tests[i][1]) || run("build/test")) {
            return 1;
        }
    }

    return 0;
}
