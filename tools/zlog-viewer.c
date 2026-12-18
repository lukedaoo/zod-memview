// Prints a .zlog file as text, one line per record.
//
//   zlog-viewer <log.zlog>                 print to the console
//   zlog-viewer <log.zlog> --out <file>    print to a file
// E.g
//   cc -o nob build.c && ./nob
//   ./build/zlog-viewer misc/dummy/example.zlog --out out.txt
// Exit code: 0 ok (also a log that ends inside a message), 1 usage or IO error, 2 damaged log.
#include <stdio.h>
#include <string.h>

#include "../memview/memview.h"
#include "zod.h"

#define VIEWER_USAGE "usage: zlog-viewer <log.zlog> [--out <file>]\n"

enum { EXIT_OK = 0, EXIT_USAGE = 1, EXIT_DAMAGED = 2 };

enum {
    ARGS_PATH_ONLY       = 2,
    ARGS_PATH_AND_OUT    = 4,
    ARG_LOG_PATH_OR_FLAG = 1,
    ARG_OUT_FLAG         = 2,
    ARG_OUT_PATH         = 3,
};

typedef enum viewer_parse { VIEWER_PARSE_RUN, VIEWER_PARSE_HELP, VIEWER_PARSE_BAD } viewer_parse;

typedef struct viewer_options {
    const char *log_path;
    const char *out_path;  // NULL: the console
} viewer_options;

static int is_help(const char *word) {
    return strcmp(word, "--help") == 0 || strcmp(word, "-h") == 0;
}

static viewer_parse viewer_parse_args(int argc, const char *const *argv, viewer_options *options) {
    zod_arg      arg;
    unsigned int count;

    if (zod_arg_parse_from_argv(&arg, argc, argv) != ZOD_ARG_OK) {
        return VIEWER_PARSE_BAD;
    }

    count = zod_arg_count(&arg);
    if (count == ARGS_PATH_ONLY && is_help(zod_arg_at(&arg, ARG_LOG_PATH_OR_FLAG))) {
        return VIEWER_PARSE_HELP;
    }
    if (count != ARGS_PATH_ONLY && count != ARGS_PATH_AND_OUT) {
        return VIEWER_PARSE_BAD;
    }

    options->log_path = zod_arg_at(&arg, ARG_LOG_PATH_OR_FLAG);
    if (count == ARGS_PATH_ONLY) {
        return VIEWER_PARSE_RUN;
    }
    if (strcmp(zod_arg_at(&arg, ARG_OUT_FLAG), "--out") != 0 ||
        strcmp(zod_arg_at(&arg, ARG_OUT_PATH), options->log_path) == 0) {
        return VIEWER_PARSE_BAD;
    }
    options->out_path = zod_arg_at(&arg, ARG_OUT_PATH);

    return VIEWER_PARSE_RUN;
}

static int viewer_exit_code(memview_result result) {
    switch (result) {
        case MEMVIEW_OK:
            return EXIT_OK;
        case MEMVIEW_ERR_DAMAGED:
            return EXIT_DAMAGED;
        case MEMVIEW_ERR_OPEN:
        case MEMVIEW_ERR_WRITE:
        case MEMVIEW_ERR_IO:
        case MEMVIEW_ERR_CONFIG:
        case MEMVIEW_ERR_SERVER:
            return EXIT_USAGE;
    }

    return EXIT_USAGE;
}

int main(int argc, char **argv) {
    viewer_options options = { NULL, NULL };

    switch (viewer_parse_args(argc, (const char *const *)argv, &options)) {
        case VIEWER_PARSE_RUN:
            return viewer_exit_code(memview_dump(options.log_path, options.out_path));
        case VIEWER_PARSE_HELP:
            fputs(VIEWER_USAGE, stdout);
            return EXIT_OK;
        case VIEWER_PARSE_BAD:
            break;
    }
    fputs(VIEWER_USAGE, stderr);

    return EXIT_USAGE;
}
