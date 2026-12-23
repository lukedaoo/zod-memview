#define ZLOG_TEXT_IMPLEMENTATION
#include <stdio.h>

#include "../lib/zlog_text.h"
#include "memview.h"
#include "zod.h"

static memview_result result_of(zlog_text_result result) {
    switch (result) {
        case ZLOG_TEXT_OK:
            return MEMVIEW_OK;
        case ZLOG_TEXT_DAMAGED:
            return MEMVIEW_ERR_DAMAGED;
        case ZLOG_TEXT_IO:
            return MEMVIEW_ERR_IO;
    }

    return MEMVIEW_ERR_IO;
}

static memview_result close_out(FILE *out, const char *out_path) {
    if (out == stdout) {
        fflush(out);
        return MEMVIEW_OK;
    }
    if (fclose(out) != 0) {
        fprintf(stderr, "memview: cannot write %s\n", out_path);
        return MEMVIEW_ERR_WRITE;
    }

    return MEMVIEW_OK;
}

memview_result memview_dump(const char *log_path, const char *out_path) {
    static unsigned char          reader_storage[ZOD_MEMTRACK_READER_BUF_SIZE];
    static zlog_text              state;
    zod_file                      log_file = { .storage = { 0 } };
    zod_memtrack_transport_source source;
    zod_memtrack_reader           reader;
    FILE                         *out = stdout;
    memview_result                result;
    memview_result                closed;

    if (zod_file_open(&log_file, log_path, ZOD_FILE_READ) != ZOD_FILE_OK) {
        fprintf(stderr, "memview: cannot open %s\n", log_path);
        return MEMVIEW_ERR_OPEN;
    }
    if (out_path != NULL) {
        out = fopen(out_path, "w");
    }
    if (out == NULL) {
        fprintf(stderr, "memview: cannot write %s\n", out_path);
        zod_file_close(&log_file);
        return MEMVIEW_ERR_WRITE;
    }

    source = zod_memtrack_source_from_file(&log_file);
    zod_memtrack_reader_init(&reader, &source, reader_storage, sizeof(reader_storage));
    zlog_text_init(&state, out);
    result = result_of(zlog_text_dump(&state, &reader));

    if (result != MEMVIEW_OK && out != stdout) {
        fprintf(stderr, "memview: damaged log at message %llu\n", zlog_text_damage_at(&state));
    }
    closed = close_out(out, out_path);
    zod_file_close(&log_file);

    return result != MEMVIEW_OK ? result : closed;
}
