// Prints a .zlog file as text, one line per record.
//
//   zlog-viewer <log.zlog>                 print to the console
//   zlog-viewer <log.zlog> --out <file>    print to a file
// E.g
//   cc -o nob build.c && ./nob
//   ./build/zlog-viewer dummy/example.zlog --out out.txt
// Exit code: 0 ok (also a log that ends inside a message), 1 usage or IO error, 2 damaged log.
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "zod.h"

enum { EXIT_OK = 0, EXIT_USAGE = 1, EXIT_DAMAGED = 2 };

#define MAX_NAME      256u
#define MAX_FILES     4096u
#define MAX_THREADS   256u
#define MAX_TAGS      256u
#define MAX_POLICIES  (ZOD_POLICY_FIRST_USER + ZOD_POLICY_MAX_USER)
#define LABEL_CAP     (MAX_NAME + 16u)
#define LINE_CAP      256u
#define TAG_WIDTH     7
#define NS_PER_SECOND 1000000000ull
#define OP_COUNT      8u
#define USAGE         "usage: zlog-viewer <log.zlog> [--out <file>]\n"

typedef enum parse_result { ARGS_OK, ARGS_HELP, ARGS_BAD } parse_result;

typedef struct options {
    const char *log_path;
    const char *out_path;  // NULL: the console
} options;

typedef struct name_slot {
    char text[MAX_NAME];
    int  known;
} name_slot;

typedef struct thread_slot {
    unsigned int id;
    char         text[MAX_NAME];
} thread_slot;

// What the log has told us so far: the names its events refer to by id.
typedef struct dump_state {
    FILE              *out;
    zod_memlog_hello   hello;
    unsigned long long messages;
    name_slot          files[MAX_FILES];
    name_slot          tags[MAX_TAGS];
    name_slot          policies[MAX_POLICIES];
    thread_slot        threads[MAX_THREADS];
    unsigned int       thread_count;
} dump_state;

typedef struct label {
    char text[LABEL_CAP];
} label;

static int          run(const options *opts);
static parse_result parse_args(int argc, const char *const *argv, options *opts);
static int          dump_log(zod_memlog_reader *reader, FILE *out);

static int  show_message(dump_state *state, zod_memlog_type type, const zod_memlog_msg *message);
static int  show_batch(dump_state *state, const zod_memlog_rbatch *batch);
static void show_hello(dump_state *state);
static void show_text(dump_state *state, zod_memlog_type type, const zod_memlog_text *text);
static void show_policy(dump_state *state, const zod_memlog_policy_text *policy);
static void show_event(dump_state *state, const zod_mem_event *event);
static void show_drop(dump_state *state, const zod_memlog_drop *drop);
static int  show_damage(dump_state *state, unsigned long long message_number,
                        zod_memlog_result result);

static void remember_text(dump_state *state, zod_memlog_type type, const zod_memlog_text *text);
static void copy_name(char *slot, const zod_memlog_text *text);
static void remember_policy(dump_state *state, const zod_memlog_policy_text *policy);

static label file_label(const dump_state *state, unsigned long long id);
static label tag_label(const dump_state *state, unsigned int id);
static label thread_label(const dump_state *state, unsigned int id);
static label policy_label(const dump_state *state, unsigned long long id);

static void        describe_event(char *line, size_t cap, const zod_mem_event *event);
static const char *op_name(unsigned int op);
static const char *reason_name(unsigned int reason);
static void        format_time(char *buf, size_t cap, long long offset_ns);
static void        format_utc(char *buf, size_t cap, unsigned long long utc_ns);

static int run(const options *opts) {
    static unsigned char        reader_storage[ZOD_MEMLOG_READER_BUF_SIZE];
    zod_file                    log_file = { .storage = { 0 } };
    zod_memlog_transport_source source;
    zod_memlog_reader           reader;
    FILE                       *out = stdout;
    int                         code;

    if (zod_file_open(&log_file, opts->log_path, ZOD_FILE_READ) != ZOD_FILE_OK) {
        fprintf(stderr, "zlog-viewer: cannot open %s\n", opts->log_path);
        return EXIT_USAGE;
    }
    if (opts->out_path != NULL) {
        out = fopen(opts->out_path, "w");
    }
    if (out == NULL) {
        fprintf(stderr, "zlog-viewer: cannot write %s\n", opts->out_path);
        zod_file_close(&log_file);
        return EXIT_USAGE;
    }

    source = zod_memlog_source_from_file(&log_file);
    zod_memlog_reader_init(&reader, &source, reader_storage, sizeof(reader_storage));
    code = dump_log(&reader, out);

    if (out == stdout) {
        fflush(out);
    } else if (fclose(out) != 0) {
        fprintf(stderr, "zlog-viewer: cannot write %s\n", opts->out_path);
        code = EXIT_USAGE;
    }
    zod_file_close(&log_file);

    return code;
}

static parse_result parse_args(int argc, const char *const *argv, options *opts) {
    zod_arg      arg;
    unsigned int count;

    if (zod_arg_parse_from_argv(&arg, argc, argv) != ZOD_ARG_OK) {
        return ARGS_BAD;
    }

    count = zod_arg_count(&arg);
    if (count == 2 &&
        (strcmp(zod_arg_at(&arg, 1), "--help") == 0 || strcmp(zod_arg_at(&arg, 1), "-h") == 0)) {
        return ARGS_HELP;
    }
    if (count != 2 && count != 4) {
        return ARGS_BAD;
    }

    opts->log_path = zod_arg_at(&arg, 1);
    if (count == 2) {
        return ARGS_OK;
    }
    if (strcmp(zod_arg_at(&arg, 2), "--out") != 0 ||
        strcmp(zod_arg_at(&arg, 3), opts->log_path) == 0) {
        return ARGS_BAD;
    }
    opts->out_path = zod_arg_at(&arg, 3);

    return ARGS_OK;
}

static int dump_log(zod_memlog_reader *reader, FILE *out) {
    static dump_state state;

    memset(&state, 0, sizeof(state));
    state.out = out;

    for (;;) {
        zod_memlog_type   type;
        zod_memlog_msg    message;
        zod_memlog_result result = zod_memlog_next(reader, &type, &message);

        if (result == ZOD_MEMLOG_END || result == ZOD_MEMLOG_AGAIN) {
            return EXIT_OK;
        }
        if (result == ZOD_MEMLOG_ERR_TRUNC) {
            fputs("# truncated: log ends inside a message\n", out);
            return EXIT_OK;
        }
        if (result != ZOD_MEMLOG_OK) {
            return show_damage(&state, state.messages + 1, result);
        }

        state.messages++;
        if (show_message(&state, type, &message) != EXIT_OK) {
            return EXIT_DAMAGED;
        }
    }
}

static int show_message(dump_state *state, zod_memlog_type type, const zod_memlog_msg *message) {
    switch (type) {
        case ZOD_MEMLOG_HELLO:
            state->hello = message->hello;
            show_hello(state);
            return EXIT_OK;
        case ZOD_MEMLOG_FILE_NAME:
        case ZOD_MEMLOG_TAG:
        case ZOD_MEMLOG_THREAD:
            remember_text(state, type, &message->text);
            show_text(state, type, &message->text);
            return EXIT_OK;
        case ZOD_MEMLOG_POLICY:
            remember_policy(state, &message->policy);
            show_policy(state, &message->policy);
            return EXIT_OK;
        case ZOD_MEMLOG_EVENT:
            return show_batch(state, &message->rbatch);
        case ZOD_MEMLOG_DROP:
            show_drop(state, &message->drop);
            return EXIT_OK;
        default:
            fprintf(state->out, "%-*s type=%u\n", TAG_WIDTH, "UNKNOWN", (unsigned int)type);
            return EXIT_OK;
    }
}

static int show_batch(dump_state *state, const zod_memlog_rbatch *batch) {
    zod_memlog_event_iter iter;
    zod_mem_event         event;
    zod_memlog_result     result;

    fprintf(state->out, "%-*s events=%u %s\n", TAG_WIDTH, "BATCH", (unsigned int)batch->count,
            batch->packed ? "packed" : "wide");

    if (zod_memlog_events_begin(&iter, batch) != ZOD_MEMLOG_OK) {
        return show_damage(state, state->messages, ZOD_MEMLOG_ERR_FORMAT);
    }
    while ((result = zod_memlog_events_next(&iter, &event)) == ZOD_MEMLOG_OK) {
        show_event(state, &event);
    }

    return result == ZOD_MEMLOG_END ? EXIT_OK : show_damage(state, state->messages, result);
}

static void show_hello(dump_state *state) {
    char utc[LINE_CAP];

    format_utc(utc, sizeof(utc), state->hello.utc_base_ns);
    fprintf(state->out, "%-*s version=0x%04x byte_order=%s event_size=%u utc=%s\n", TAG_WIDTH,
            "HELLO", (unsigned int)state->hello.version,
            state->hello.byte_order == ZOD_MEMLOG_LITTLE ? "little" : "unknown",
            (unsigned int)state->hello.event_size, utc);
}

static void show_text(dump_state *state, zod_memlog_type type, const zod_memlog_text *text) {
    const char *name = type == ZOD_MEMLOG_FILE_NAME ? "FILE"
                       : type == ZOD_MEMLOG_TAG     ? "TAG"
                                                    : "THREAD";

    fprintf(state->out, "%-*s id=%u \"%.*s\"\n", TAG_WIDTH, name, (unsigned int)text->id,
            (int)text->length, text->text);
}

static const char *kind_name(unsigned int kind) {
    return kind == ZOD_POLICY_KIND_GENERAL ? "general"
           : kind == ZOD_POLICY_KIND_AREA  ? "area"
                                           : "user";
}

static void show_policy(dump_state *state, const zod_memlog_policy_text *policy) {
    fprintf(state->out, "%-*s id=%u kind=%s \"%.*s\"\n", TAG_WIDTH, "POLICY",
            (unsigned int)policy->id, kind_name(policy->kind), (int)policy->length, policy->text);
}

static void show_event(dump_state *state, const zod_mem_event *event) {
    char  when[LINE_CAP];
    char  fields[LINE_CAP];
    label thread = thread_label(state, event->thread);
    label file   = file_label(state, event->file);
    label tag    = tag_label(state, event->tag);
    label policy = policy_label(state, event->policy);

    format_time(when, sizeof(when), (long long)(event->time_ns - state->hello.ticks_base));
    describe_event(fields, sizeof(fields), event);

    fprintf(state->out, "  %s t=%s %-*s %s %s:%u tag=%s policy=%s\n", when, thread.text, TAG_WIDTH,
            op_name(event->op), fields, file.text, (unsigned int)event->line, tag.text,
            policy.text);
}

static void show_drop(dump_state *state, const zod_memlog_drop *drop) {
    char  when[LINE_CAP];
    label thread = thread_label(state, drop->thread);

    format_time(when, sizeof(when), (long long)(drop->time_ns - state->hello.ticks_base));
    fprintf(state->out, "%-*s thread=%s count=%llu time=%s\n", TAG_WIDTH, "DROP",
            drop->thread == ZOD_MEMLOG_DROP_ALL_THREADS ? "all" : thread.text,
            (unsigned long long)drop->count, when);
}

static int show_damage(dump_state *state, unsigned long long message_number,
                       zod_memlog_result result) {
    const char *why = result == ZOD_MEMLOG_ERR_IO ? "read error" : "bad format";

    fprintf(state->out, "%-*s damaged log at message %llu: %s\n", TAG_WIDTH, "ERROR",
            message_number, why);
    if (state->out != stdout) {
        fprintf(stderr, "zlog-viewer: damaged log at message %llu: %s\n", message_number, why);
    }

    return result == ZOD_MEMLOG_ERR_IO ? EXIT_USAGE : EXIT_DAMAGED;
}

static void copy_name(char *slot, const zod_memlog_text *text) {
    size_t length = text->length < MAX_NAME - 1 ? text->length : MAX_NAME - 1;

    memcpy(slot, text->text, length);
    slot[length] = '\0';
}

static void remember_text(dump_state *state, zod_memlog_type type, const zod_memlog_text *text) {
    if (type == ZOD_MEMLOG_FILE_NAME && text->id < MAX_FILES) {
        copy_name(state->files[text->id].text, text);
        state->files[text->id].known = 1;
    }
    if (type == ZOD_MEMLOG_TAG && text->id < MAX_TAGS) {
        copy_name(state->tags[text->id].text, text);
        state->tags[text->id].known = 1;
    }
    if (type != ZOD_MEMLOG_THREAD) {
        return;
    }

    for (unsigned int i = 0; i < state->thread_count; i++) {
        if (state->threads[i].id == text->id) {
            copy_name(state->threads[i].text, text);
            return;
        }
    }
    if (state->thread_count < MAX_THREADS) {
        state->threads[state->thread_count].id = text->id;
        copy_name(state->threads[state->thread_count++].text, text);
    }
}

static void remember_policy(dump_state *state, const zod_memlog_policy_text *policy) {
    zod_memlog_text name = { policy->id, policy->text, policy->length };

    if (policy->id >= MAX_POLICIES) {
        return;
    }

    copy_name(state->policies[policy->id].text, &name);
    state->policies[policy->id].known = 1;
}

static label policy_label(const dump_state *state, unsigned long long id) {
    label result;

    if (id < MAX_POLICIES && state->policies[id].known) {
        snprintf(result.text, sizeof(result.text), "%s", state->policies[id].text);
    } else {
        snprintf(result.text, sizeof(result.text), "#%llu", id);
    }

    return result;
}

static label file_label(const dump_state *state, unsigned long long id) {
    label result;

    if (id < MAX_FILES && state->files[id].known) {
        snprintf(result.text, sizeof(result.text), "%s", state->files[id].text);
    } else {
        snprintf(result.text, sizeof(result.text), "file#%llu", id);
    }

    return result;
}

static label tag_label(const dump_state *state, unsigned int id) {
    label result;

    if (id < MAX_TAGS && state->tags[id].known) {
        snprintf(result.text, sizeof(result.text), "%s", state->tags[id].text);
    } else {
        snprintf(result.text, sizeof(result.text), "#%u", id);
    }

    return result;
}

static label thread_label(const dump_state *state, unsigned int id) {
    label result;

    for (unsigned int i = 0; i < state->thread_count; i++) {
        if (state->threads[i].id == id) {
            snprintf(result.text, sizeof(result.text), "%s", state->threads[i].text);
            return result;
        }
    }
    snprintf(result.text, sizeof(result.text), "#%u", id);

    return result;
}

static void describe_event(char *line, size_t cap, const zod_mem_event *event) {
    unsigned long long ptr     = event->ptr;
    unsigned long long old_ptr = event->old_ptr;

    switch (event->op) {
        case ZOD_MEM_EVENT_ALLOC:
            snprintf(line, cap, "ptr=0x%llx size=%u align=%u", ptr, (unsigned int)event->size,
                     (unsigned int)event->align);
            return;
        case ZOD_MEM_EVENT_REALLOC:
            snprintf(line, cap, "ptr=0x%llx old_ptr=0x%llx size=%u old_size=%u align=%u", ptr,
                     old_ptr, (unsigned int)event->size, (unsigned int)event->old_size,
                     (unsigned int)event->align);
            return;
        case ZOD_MEM_EVENT_FREE:
            snprintf(line, cap, "ptr=0x%llx size=%u", ptr, (unsigned int)event->size);
            return;
        case ZOD_MEM_EVENT_REFUSE:
            snprintf(line, cap, "size=%u reason=%s", (unsigned int)event->size,
                     reason_name(event->reason));
            return;
        case ZOD_MEM_EVENT_AREA_CREATE:
            snprintf(line, cap, "area=0x%llx data=0x%llx capacity=%u", ptr, old_ptr,
                     (unsigned int)event->size);
            return;
        case ZOD_MEM_EVENT_AREA_RESET:
        case ZOD_MEM_EVENT_AREA_DESTROY:
            snprintf(line, cap, "area=0x%llx used=%u capacity=%u", ptr, (unsigned int)event->size,
                     (unsigned int)event->old_size);
            return;
        default:
            snprintf(line, cap, "op=%u", (unsigned int)event->op);
            return;
    }
}

static const char *op_name(unsigned int op) {
    static const char *const names[OP_COUNT] = {
        "INVALID", "ALLOC",       "REALLOC",    "FREE",
        "REFUSE",  "AREA_CREATE", "AREA_RESET", "AREA_DESTROY",
    };

    return op < OP_COUNT ? names[op] : "UNKNOWN";
}

static const char *reason_name(unsigned int reason) {
    switch (reason) {
        case ZOD_MEM_REFUSE_SIZE_ZERO:
            return "size_zero";
        case ZOD_MEM_REFUSE_SIZE_EACH:
            return "size_each";
        case ZOD_MEM_REFUSE_ALLOC_FAILED:
            return "alloc_failed";
        default:
            return "unknown";
    }
}

static void format_time(char *buf, size_t cap, long long offset_ns) {
    unsigned long long magnitude =
        offset_ns < 0 ? 0ull - (unsigned long long)offset_ns : (unsigned long long)offset_ns;

    snprintf(buf, cap, "%c%llu.%09llu", offset_ns < 0 ? '-' : '+', magnitude / NS_PER_SECOND,
             magnitude % NS_PER_SECOND);
}

static void format_utc(char *buf, size_t cap, unsigned long long utc_ns) {
    time_t     seconds = (time_t)(utc_ns / NS_PER_SECOND);
    struct tm *parts   = gmtime(&seconds);

    if (parts == NULL) {
        snprintf(buf, cap, "?");
        return;
    }
    snprintf(buf, cap, "%04d-%02d-%02dT%02d:%02d:%02d.%09lluZ", parts->tm_year + 1900,
             parts->tm_mon + 1, parts->tm_mday, parts->tm_hour, parts->tm_min, parts->tm_sec,
             utc_ns % NS_PER_SECOND);
}

int main(int argc, char **argv) {
    options opts = { 0 };

    switch (parse_args(argc, (const char *const *)argv, &opts)) {
        case ARGS_OK:
            return run(&opts);
        case ARGS_HELP:
            fputs(USAGE, stdout);
            return EXIT_OK;
        case ARGS_BAD:
            break;
    }
    fputs(USAGE, stderr);

    return EXIT_USAGE;
}
