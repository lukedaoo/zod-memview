// Turns memtrack messages into text lines, one line per record.
//
// One zlog_text holds what one log has said so far: the names its events refer to by id.
// Keep one per log (per client for a server). Feed it messages in order.
//
//   zlog_text state;
//   zlog_text_init(&state, stdout);
//   zlog_text_dump(&state, &reader);                   // a whole log
//   zlog_text_message(&state, type, &message);         // or one message at a time
//
// Define ZLOG_TEXT_IMPLEMENTATION in exactly one .c file before including this header.
#ifndef ZLOG_TEXT_H
#define ZLOG_TEXT_H

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "zod.h"

#define ZLOG_TEXT_MAX_NAME     256u
#define ZLOG_TEXT_MAX_FILES    4096u
#define ZLOG_TEXT_MAX_THREADS  256u
#define ZLOG_TEXT_MAX_TAGS     256u
#define ZLOG_TEXT_MAX_POLICIES (ZOD_POLICY_FIRST_USER + ZOD_POLICY_MAX_USER)
#define ZLOG_TEXT_LABEL_CAP    (ZLOG_TEXT_MAX_NAME + 16u)

typedef enum zlog_text_result {
    ZLOG_TEXT_OK,
    ZLOG_TEXT_DAMAGED,  // bad bytes in the log. zlog_text_damage_at says where
    ZLOG_TEXT_IO,       // the source failed
} zlog_text_result;

typedef struct zlog_text_name {
    char text[ZLOG_TEXT_MAX_NAME];
    int  known;
} zlog_text_name;

typedef struct zlog_text_thread {
    unsigned int id;
    char         text[ZLOG_TEXT_MAX_NAME];
} zlog_text_thread;

typedef struct zlog_text_label {
    char text[ZLOG_TEXT_LABEL_CAP];
} zlog_text_label;

typedef struct zlog_text {
    FILE              *out;
    zod_memtrack_hello hello;
    unsigned long long messages;
    unsigned long long damage_at;  // 1-based message number, 0 = none
    zlog_text_name     files[ZLOG_TEXT_MAX_FILES];
    zlog_text_name     tags[ZLOG_TEXT_MAX_TAGS];
    zlog_text_name     policies[ZLOG_TEXT_MAX_POLICIES];
    zlog_text_thread   threads[ZLOG_TEXT_MAX_THREADS];
    unsigned int       thread_count;
} zlog_text;

void             zlog_text_init(zlog_text *state, FILE *out);
zlog_text_result zlog_text_message(zlog_text *state, zod_memtrack_msg_type type,
                                   const zod_memtrack_msg *message);
zlog_text_result zlog_text_dump(zlog_text *state, zod_memtrack_reader *reader);

unsigned long long zlog_text_damage_at(const zlog_text *state);
zlog_text_label    zlog_text_file(const zlog_text *state, unsigned long long id);

#endif

#ifdef ZLOG_TEXT_IMPLEMENTATION
#ifndef ZLOG_TEXT_IMPLEMENTATION_DONE
    #define ZLOG_TEXT_IMPLEMENTATION_DONE

    #define ZT_LINE_CAP      256u
    #define ZT_TAG_WIDTH     7  // "REALLOC", the longest record tag
    #define ZT_NS_PER_SECOND 1000000000ull
    #define ZT_OP_COUNT      8u

typedef zlog_text_label label;

static zlog_text_result show_batch(zlog_text *state, const zod_memtrack_rbatch *batch);
static void             show_hello(zlog_text *state);
static void show_text(zlog_text *state, zod_memtrack_msg_type type, const zod_memtrack_text *text);
static void show_policy(zlog_text *state, const zod_memtrack_policy_text *policy);
static void show_event(zlog_text *state, const zod_mem_event *event);
static void show_drop(zlog_text *state, const zod_memtrack_drop *drop);
static zlog_text_result show_damage(zlog_text *state, unsigned long long message_number,
                                    zod_memtrack_result result);

static void remember_text(zlog_text *state, zod_memtrack_msg_type type,
                          const zod_memtrack_text *text);
static void copy_name(char *slot, const zod_memtrack_text *text);
static void remember_policy(zlog_text *state, const zod_memtrack_policy_text *policy);

static label tag_label(const zlog_text *state, unsigned int id);
static label thread_label(const zlog_text *state, unsigned int id);
static label policy_label(const zlog_text *state, unsigned long long id);

static void        describe_event(char *line, size_t cap, const zod_mem_event *event);
static const char *op_name(unsigned int op);
static const char *reason_name(unsigned int reason);
static void        format_time(char *buf, size_t cap, long long offset_ns);
static void        format_utc(char *buf, size_t cap, unsigned long long utc_ns);

void zlog_text_init(zlog_text *state, FILE *out) {
    memset(state, 0, sizeof(*state));
    state->out = out;
}

unsigned long long zlog_text_damage_at(const zlog_text *state) { return state->damage_at; }

zlog_text_result zlog_text_dump(zlog_text *state, zod_memtrack_reader *reader) {
    for (;;) {
        zod_memtrack_msg_type type;
        zod_memtrack_msg      message;
        zod_memtrack_result   result = zod_memtrack_next(reader, &type, &message);

        if (result == ZOD_MEMTRACK_END || result == ZOD_MEMTRACK_AGAIN) {
            return ZLOG_TEXT_OK;
        }
        if (result == ZOD_MEMTRACK_ERR_TRUNC) {
            fputs("# truncated: log ends inside a message\n", state->out);
            return ZLOG_TEXT_OK;
        }
        if (result != ZOD_MEMTRACK_OK) {
            return show_damage(state, state->messages + 1, result);
        }

        state->messages++;
        if (zlog_text_message(state, type, &message) != ZLOG_TEXT_OK) {
            return ZLOG_TEXT_DAMAGED;
        }
    }
}

zlog_text_result zlog_text_message(zlog_text *state, zod_memtrack_msg_type type,
                                   const zod_memtrack_msg *message) {
    switch (type) {
        case ZOD_MEMTRACK_MSG_HELLO:
            state->hello = message->hello;
            show_hello(state);
            return ZLOG_TEXT_OK;
        case ZOD_MEMTRACK_MSG_FILE_NAME:
        case ZOD_MEMTRACK_MSG_TAG:
        case ZOD_MEMTRACK_MSG_THREAD:
            remember_text(state, type, &message->text);
            show_text(state, type, &message->text);
            return ZLOG_TEXT_OK;
        case ZOD_MEMTRACK_MSG_POLICY:
            remember_policy(state, &message->policy);
            show_policy(state, &message->policy);
            return ZLOG_TEXT_OK;
        case ZOD_MEMTRACK_MSG_EVENT:
            return show_batch(state, &message->rbatch);
        case ZOD_MEMTRACK_MSG_DROP:
            show_drop(state, &message->drop);
            return ZLOG_TEXT_OK;
        default:
            fprintf(state->out, "%-*s type=%u\n", ZT_TAG_WIDTH, "UNKNOWN", (unsigned int)type);
            return ZLOG_TEXT_OK;
    }
}

static zlog_text_result show_batch(zlog_text *state, const zod_memtrack_rbatch *batch) {
    zod_memtrack_event_iter iter;
    zod_mem_event           event;
    zod_memtrack_result     result;

    fprintf(state->out, "%-*s events=%u %s\n", ZT_TAG_WIDTH, "BATCH", (unsigned int)batch->count,
            batch->packed ? "packed" : "wide");

    if (zod_memtrack_events_begin(&iter, batch) != ZOD_MEMTRACK_OK) {
        return show_damage(state, state->messages, ZOD_MEMTRACK_ERR_FORMAT);
    }
    while ((result = zod_memtrack_events_next(&iter, &event)) == ZOD_MEMTRACK_OK) {
        show_event(state, &event);
    }

    return result == ZOD_MEMTRACK_END ? ZLOG_TEXT_OK : show_damage(state, state->messages, result);
}

static void show_hello(zlog_text *state) {
    char utc[ZT_LINE_CAP];

    format_utc(utc, sizeof(utc), state->hello.utc_base_ns);
    fprintf(state->out, "%-*s version=0x%04x byte_order=%s event_size=%u utc=%s\n", ZT_TAG_WIDTH,
            "HELLO", (unsigned int)state->hello.version,
            state->hello.byte_order == ZOD_MEMTRACK_LITTLE ? "little" : "unknown",
            (unsigned int)state->hello.event_size, utc);
}

static void show_text(zlog_text *state, zod_memtrack_msg_type type, const zod_memtrack_text *text) {
    const char *name = type == ZOD_MEMTRACK_MSG_FILE_NAME ? "FILE"
                       : type == ZOD_MEMTRACK_MSG_TAG     ? "TAG"
                                                          : "THREAD";

    fprintf(state->out, "%-*s id=%u \"%.*s\"\n", ZT_TAG_WIDTH, name, (unsigned int)text->id,
            (int)text->length, text->text);
}

static const char *kind_name(unsigned int kind) {
    return kind == ZOD_POLICY_KIND_GENERAL ? "general"
           : kind == ZOD_POLICY_KIND_AREA  ? "area"
                                           : "user";
}

static void show_policy(zlog_text *state, const zod_memtrack_policy_text *policy) {
    fprintf(state->out, "%-*s id=%u kind=%s \"%.*s\"\n", ZT_TAG_WIDTH, "POLICY",
            (unsigned int)policy->id, kind_name(policy->kind), (int)policy->length, policy->text);
}

static void show_event(zlog_text *state, const zod_mem_event *event) {
    char  when[ZT_LINE_CAP];
    char  fields[ZT_LINE_CAP];
    label thread = thread_label(state, event->thread);
    label file   = zlog_text_file(state, event->file);
    label tag    = tag_label(state, event->tag);
    label policy = policy_label(state, event->policy);

    format_time(when, sizeof(when), (long long)(event->time_ns - state->hello.ticks_base));
    describe_event(fields, sizeof(fields), event);

    fprintf(state->out, "  %s t=%s %-*s %s %s:%u tag=%s policy=%s\n", when, thread.text,
            ZT_TAG_WIDTH, op_name(event->op), fields, file.text, (unsigned int)event->line,
            tag.text, policy.text);
}

static void show_drop(zlog_text *state, const zod_memtrack_drop *drop) {
    char  when[ZT_LINE_CAP];
    label thread = thread_label(state, drop->thread);

    format_time(when, sizeof(when), (long long)(drop->time_ns - state->hello.ticks_base));
    fprintf(state->out, "%-*s thread=%s count=%llu time=%s\n", ZT_TAG_WIDTH, "DROP",
            drop->thread == ZOD_MEMTRACK_DROP_ALL_THREADS ? "all" : thread.text,
            (unsigned long long)drop->count, when);
}

static zlog_text_result show_damage(zlog_text *state, unsigned long long message_number,
                                    zod_memtrack_result result) {
    const char *why  = result == ZOD_MEMTRACK_ERR_IO ? "read error" : "bad format";

    state->damage_at = message_number;
    fprintf(state->out, "%-*s damaged log at message %llu: %s\n", ZT_TAG_WIDTH, "ERROR",
            message_number, why);

    return result == ZOD_MEMTRACK_ERR_IO ? ZLOG_TEXT_IO : ZLOG_TEXT_DAMAGED;
}

static void copy_name(char *slot, const zod_memtrack_text *text) {
    size_t length = text->length < ZLOG_TEXT_MAX_NAME - 1 ? text->length : ZLOG_TEXT_MAX_NAME - 1;

    memcpy(slot, text->text, length);
    slot[length] = '\0';
}

static void remember_text(zlog_text *state, zod_memtrack_msg_type type,
                          const zod_memtrack_text *text) {
    if (type == ZOD_MEMTRACK_MSG_FILE_NAME && text->id < ZLOG_TEXT_MAX_FILES) {
        copy_name(state->files[text->id].text, text);
        state->files[text->id].known = 1;
    }
    if (type == ZOD_MEMTRACK_MSG_TAG && text->id < ZLOG_TEXT_MAX_TAGS) {
        copy_name(state->tags[text->id].text, text);
        state->tags[text->id].known = 1;
    }
    if (type != ZOD_MEMTRACK_MSG_THREAD) {
        return;
    }

    for (unsigned int i = 0; i < state->thread_count; i++) {
        if (state->threads[i].id == text->id) {
            copy_name(state->threads[i].text, text);
            return;
        }
    }
    if (state->thread_count < ZLOG_TEXT_MAX_THREADS) {
        state->threads[state->thread_count].id = text->id;
        copy_name(state->threads[state->thread_count++].text, text);
    }
}

static void remember_policy(zlog_text *state, const zod_memtrack_policy_text *policy) {
    zod_memtrack_text name = { policy->id, policy->text, policy->length };

    if (policy->id >= ZLOG_TEXT_MAX_POLICIES) {
        return;
    }

    copy_name(state->policies[policy->id].text, &name);
    state->policies[policy->id].known = 1;
}

static label policy_label(const zlog_text *state, unsigned long long id) {
    label result;

    if (id < ZLOG_TEXT_MAX_POLICIES && state->policies[id].known) {
        snprintf(result.text, sizeof(result.text), "%s", state->policies[id].text);
    } else {
        snprintf(result.text, sizeof(result.text), "#%llu", id);
    }

    return result;
}

zlog_text_label zlog_text_file(const zlog_text *state, unsigned long long id) {
    label result;

    if (id < ZLOG_TEXT_MAX_FILES && state->files[id].known) {
        snprintf(result.text, sizeof(result.text), "%s", state->files[id].text);
    } else {
        snprintf(result.text, sizeof(result.text), "file#%llu", id);
    }

    return result;
}

static label tag_label(const zlog_text *state, unsigned int id) {
    label result;

    if (id < ZLOG_TEXT_MAX_TAGS && state->tags[id].known) {
        snprintf(result.text, sizeof(result.text), "%s", state->tags[id].text);
    } else {
        snprintf(result.text, sizeof(result.text), "#%u", id);
    }

    return result;
}

static label thread_label(const zlog_text *state, unsigned int id) {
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
    static const char *const names[ZT_OP_COUNT] = {
        "INVALID", "ALLOC",       "REALLOC",    "FREE",
        "REFUSE",  "AREA_CREATE", "AREA_RESET", "AREA_DESTROY",
    };

    return op < ZT_OP_COUNT ? names[op] : "UNKNOWN";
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

    snprintf(buf, cap, "%c%llu.%09llu", offset_ns < 0 ? '-' : '+', magnitude / ZT_NS_PER_SECOND,
             magnitude % ZT_NS_PER_SECOND);
}

static void format_utc(char *buf, size_t cap, unsigned long long utc_ns) {
    time_t     seconds = (time_t)(utc_ns / ZT_NS_PER_SECOND);
    struct tm *parts   = gmtime(&seconds);

    if (parts == NULL) {
        snprintf(buf, cap, "?");
        return;
    }
    snprintf(buf, cap, "%04d-%02d-%02dT%02d:%02d:%02d.%09lluZ", parts->tm_year + 1900,
             parts->tm_mon + 1, parts->tm_mday, parts->tm_hour, parts->tm_min, parts->tm_sec,
             utc_ns % ZT_NS_PER_SECOND);
}

#endif
#endif
