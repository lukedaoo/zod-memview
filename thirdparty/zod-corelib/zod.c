#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE
#endif
#include "zod.h"

#ifndef ZOD_MEMTRACK_INTERNAL_H
#define ZOD_MEMTRACK_INTERNAL_H

ZOD_INTERNAL bool memtrack_hooks_attach(void);
ZOD_INTERNAL void memtrack_hooks_detach(void);
ZOD_INTERNAL void memtrack_hooks_filter_set(unsigned int min_size, unsigned int sample_every);

ZOD_INTERNAL bool memtrack_mute_begin(void);
ZOD_INTERNAL void memtrack_mute_end(void);

ZOD_INTERNAL bool memtrack_tracking_ready(void);

ZOD_INTERNAL zod_memtrack_result memtrack_target_setup(zod_memtrack_target           *target,
                                                       const zod_memtrack_target_cfg *cfg);
ZOD_INTERNAL zod_memtrack_result memtrack_target_hello(zod_memtrack_target *target);
ZOD_INTERNAL void                memtrack_target_consume(void *target, const zod_mem_event *event);
ZOD_INTERNAL void memtrack_target_tick(zod_memtrack_target *target, unsigned long long now_ns);
ZOD_INTERNAL zod_memtrack_result memtrack_target_finish(zod_memtrack_target *target);

ZOD_INTERNAL bool               memtrack_targets_contains(const zod_memtrack_target *target);
ZOD_INTERNAL bool               memtrack_targets_full(void);
ZOD_INTERNAL void               memtrack_targets_add(zod_memtrack_target *target);
ZOD_INTERNAL void               memtrack_targets_remove(zod_memtrack_target *target);
ZOD_INTERNAL unsigned int       memtrack_targets_count(void);
ZOD_INTERNAL unsigned long long memtrack_targets_unnamed_files(void);

ZOD_INTERNAL zod_memtrack_result memtrack_targets_pump(unsigned long long now_ns);

ZOD_INTERNAL zod_memtrack_result memtrack_targets_shutdown(void);

ZOD_INTERNAL void memtrack_registry_push(const zod_mem_event *e);

ZOD_INTERNAL unsigned int       memtrack_registry_drain(zod_memtrack_consume_fn fn, void *ctx);
ZOD_INTERNAL zod_memtrack_stats memtrack_registry_stats(void);

ZOD_INTERNAL void memtrack_registry_reset(unsigned int ring_capacity);

ZOD_INTERNAL void memtrack_registry_thread_name_set(const char *name);
ZOD_INTERNAL bool memtrack_registry_thread_name(unsigned int id, char *out, size_t cap);

ZOD_INTERNAL void memtrack_registry_thread_exit(void *slot);

ZOD_INTERNAL bool memtrack_tls_arm(void *slot);
ZOD_INTERNAL void memtrack_tls_os_name(char *out, size_t cap);

#endif

#if ZOD_MEM_HOOKS

    #define GOLDEN_RATIO_64 0x9E3779B97F4A7C15ull
    #define HASH_SHIFT      32

ZOD_THREAD_LOCAL_GUARD(memtrack)

static zod_atomic_u32 g_min_size;
static zod_atomic_u32 g_sample_every;

void memtrack_hooks_filter_set(unsigned int min_size, unsigned int sample_every) {
    zod_atomic_u32_store_release(&g_min_size, min_size);
    zod_atomic_u32_store_release(&g_sample_every, sample_every);
}

ZOD_STATIC_INLINE bool size_passes(unsigned int size) {
    return size >= zod_atomic_u32_load_relaxed(&g_min_size);
}

ZOD_STATIC_INLINE bool block_sampled(_8byte block) {
    unsigned int every = zod_atomic_u32_load_relaxed(&g_sample_every);

    if (every <= 1) {
        return true;
    }

    return ((block * GOLDEN_RATIO_64) >> HASH_SHIFT) % every == 0;
}

ZOD_STATIC_INLINE void record(zod_mem_event *e) {
    if (!zod_guard_memtrack_enter()) {
        return;
    }

    e->time_ns = zod_time_ticks_ns();
    memtrack_registry_push(e);

    zod_guard_memtrack_leave();
}

ZOD_STATIC_INLINE void site_set(zod_mem_event *e, const char *file, int line) {
    e->file = zod_mem_event_token(file);
    e->line = (_4byte)line;
}

static void on_alloc(const zod_mem_policy *policy, void *ptr, unsigned int size, unsigned int align,
                     zod_mem_tag tag, const char *file, int line) {
    zod_mem_event e = { 0 };

    if (!size_passes(size) || !block_sampled(zod_mem_event_token(ptr))) {
        return;
    }

    e.op     = ZOD_MEM_EVENT_ALLOC;
    e.policy = policy->id;
    e.ptr    = zod_mem_event_token(ptr);
    e.size   = size;
    e.align  = (_2byte)align;
    e.tag    = tag;
    site_set(&e, file, line);

    record(&e);
}

static void on_realloc(const zod_mem_policy *policy, void *old_ptr, void *new_ptr,
                       unsigned int old_size, unsigned int new_size, zod_mem_tag tag,
                       const char *file, int line) {
    zod_mem_event e = { 0 };

    if (!size_passes(old_size) && !size_passes(new_size)) {
        return;
    }
    if (!block_sampled(zod_mem_event_token(old_ptr)) &&
        !block_sampled(zod_mem_event_token(new_ptr))) {
        return;
    }

    e.op       = ZOD_MEM_EVENT_REALLOC;
    e.policy   = policy->id;
    e.ptr      = zod_mem_event_token(new_ptr);
    e.old_ptr  = zod_mem_event_token(old_ptr);
    e.size     = new_size;
    e.old_size = old_size;
    e.tag      = tag;
    site_set(&e, file, line);

    record(&e);
}

static void on_free(const zod_mem_policy *policy, void *ptr, unsigned int size, const char *file,
                    int line) {
    zod_mem_event e = { 0 };

    if ((size != 0 && !size_passes(size)) || !block_sampled(zod_mem_event_token(ptr))) {
        return;
    }

    e.op     = ZOD_MEM_EVENT_FREE;
    e.policy = policy->id;
    e.ptr    = zod_mem_event_token(ptr);
    e.size   = size;
    site_set(&e, file, line);

    record(&e);
}

static void on_refuse(const zod_mem_policy *policy, zod_mem_refuse_reason reason, unsigned int size,
                      const char *file, int line) {
    zod_mem_event e = { 0 };

    e.op            = ZOD_MEM_EVENT_REFUSE;
    e.policy        = policy->id;
    e.size          = size;
    e.reason        = (_1byte)reason;
    site_set(&e, file, line);

    record(&e);
}

static void on_area_create(const zod_mem_policy *policy, void *data, unsigned int capacity) {
    zod_mem_event e = { 0 };

    e.op            = ZOD_MEM_EVENT_AREA_CREATE;
    e.policy        = policy->id;
    e.ptr           = zod_mem_event_token(policy);
    e.old_ptr       = zod_mem_event_token(data);
    e.size          = capacity;
    e.old_size      = capacity;

    record(&e);
}

static void area_end(zod_mem_event_op op, const zod_mem_policy *policy, unsigned int used,
                     unsigned int capacity) {
    zod_mem_event e = { 0 };

    e.op            = (_1byte)op;
    e.policy        = policy->id;
    e.ptr           = zod_mem_event_token(policy);
    e.size          = used;
    e.old_size      = capacity;

    record(&e);
}

static void on_area_reset(const zod_mem_policy *policy, unsigned int used, unsigned int capacity) {
    area_end(ZOD_MEM_EVENT_AREA_RESET, policy, used, capacity);
}

static void on_area_destroy(const zod_mem_policy *policy, unsigned int used,
                            unsigned int capacity) {
    area_end(ZOD_MEM_EVENT_AREA_DESTROY, policy, used, capacity);
}

static const zod_mem_hooks g_hooks = {
    .on_alloc        = on_alloc,
    .on_realloc      = on_realloc,
    .on_free         = on_free,
    .on_refuse       = on_refuse,
    .on_area_create  = on_area_create,
    .on_area_reset   = on_area_reset,
    .on_area_destroy = on_area_destroy,
};

bool memtrack_hooks_attach(void) { return zod_mem_hooks_add(&g_hooks); }

void memtrack_hooks_detach(void) { zod_mem_hooks_remove(&g_hooks); }

bool memtrack_mute_begin(void) { return zod_guard_memtrack_enter(); }

void memtrack_mute_end(void) { zod_guard_memtrack_leave(); }

#else

bool memtrack_mute_begin(void) { return false; }

void memtrack_mute_end(void) {}

#endif

#if ZOD_MEM_HOOKS

    #include <string.h>

    #define THREAD_NAME_CAP 32u

ZOD_SPSC_RING_BUFFER_DEF(event, zod_mem_event);

typedef zod_spsc_ring_buffer_event event_ring;

    #define RING_BLOCK_BYTES(_events_) \
        (sizeof(event_ring) + (size_t)(_events_) * sizeof(zod_mem_event))

enum {
    SLOT_EMPTY,
    SLOT_CLAIMED,
    SLOT_ACTIVE,
    SLOT_ORPHAN,
};

typedef struct slot {
    zod_atomic_u32 state;
    event_ring    *ring;
    zod_atomic_u64 pushed;
    zod_atomic_u64 dropped;
    unsigned int   id;
    char           name[THREAD_NAME_CAP];
    bool           started;
} slot;

static slot           g_slots[ZOD_MEMTRACK_MAX_THREADS];
static zod_atomic_u64 g_orphan_dropped;
static zod_atomic_u32 g_ring_capacity;
static zod_atomic_u32 g_next_thread_id;
static zod_atomic_u64 g_retired_pushed;
static zod_atomic_u64 g_retired_dropped;

static ZOD_THREAD_LOCAL slot *t_slot;
static ZOD_THREAD_LOCAL int   t_no_slot;

void memtrack_registry_thread_exit(void *arg) {
    slot *s   = (slot *)arg;

    t_slot    = NULL;
    t_no_slot = 1;
    zod_atomic_u32_store_release(&s->state, SLOT_ORPHAN);
}

static void slot_release(slot *s) {
    zod_atomic_u64_fetch_add_relaxed(&g_retired_pushed, zod_atomic_u64_load_relaxed(&s->pushed));
    zod_atomic_u64_fetch_add_relaxed(&g_retired_dropped, zod_atomic_u64_load_relaxed(&s->dropped));
    zod_atomic_u64_store_relaxed(&s->pushed, 0);
    zod_atomic_u64_store_relaxed(&s->dropped, 0);

    zod_mem_pt_free(s->ring);
    s->ring = NULL;
    zod_atomic_u32_store_release(&s->state, SLOT_EMPTY);
}

static slot *slot_claim(void) {
    for (unsigned int i = 0; i < ZOD_MEMTRACK_MAX_THREADS; i++) {
        slot        *s        = &g_slots[i];
        unsigned int expected = SLOT_EMPTY;

        if (!zod_atomic_u32_cas_acquire_release(&s->state, &expected, SLOT_CLAIMED)) {
            continue;
        }

        unsigned int capacity = zod_atomic_u32_load_relaxed(&g_ring_capacity);

        s->ring               = zod_mem_pt_alloc(RING_BLOCK_BYTES(capacity), ZOD_DEFAULT_ALIGN);

        if (!s->ring) {
            zod_atomic_u32_store_release(&s->state, SLOT_EMPTY);
            return NULL;
        }

        zod_spsc_ring_buffer_init(s->ring, (zod_mem_event *)(s->ring + 1), capacity);
        s->id      = zod_atomic_u32_fetch_add_relaxed(&g_next_thread_id, 1);
        s->started = false;
        memtrack_tls_os_name(s->name, sizeof(s->name));
        memtrack_tls_arm(s);
        zod_atomic_u32_store_release(&s->state, SLOT_ACTIVE);

        return s;
    }

    return NULL;
}

ZOD_STATIC_INLINE slot *slot_mine(void) {
    if (t_slot) {
        return t_slot;
    }
    if (t_no_slot) {
        return NULL;
    }

    t_slot    = slot_claim();
    t_no_slot = t_slot == NULL;

    return t_slot;
}

void memtrack_registry_push(const zod_mem_event *e) {
    slot *s = slot_mine();
    if (!s) {
        zod_atomic_u64_fetch_add_relaxed(&g_orphan_dropped, 1);
        return;
    }

    s->started = true;

    if (zod_spsc_ring_buffer_push(s->ring, *e) == ZOD_ARRAY_OK) {
        zod_atomic_u64_fetch_add_relaxed(&s->pushed, 1);
        return;
    }

    zod_atomic_u64_fetch_add_relaxed(&s->dropped, 1);
}

void memtrack_registry_reset(unsigned int ring_capacity) {
    zod_atomic_u32_store_relaxed(&g_ring_capacity, ring_capacity);
    zod_atomic_u64_store_relaxed(&g_orphan_dropped, 0);
    zod_atomic_u64_store_relaxed(&g_retired_pushed, 0);
    zod_atomic_u64_store_relaxed(&g_retired_dropped, 0);

    for (unsigned int i = 0; i < ZOD_MEMTRACK_MAX_THREADS; i++) {
        zod_atomic_u64_store_relaxed(&g_slots[i].pushed, 0);
        zod_atomic_u64_store_relaxed(&g_slots[i].dropped, 0);
    }
}

void memtrack_registry_thread_name_set(const char *name) {
    slot *s = slot_mine();

    if (!s || s->started) {
        return;
    }

    strncpy(s->name, name, THREAD_NAME_CAP - 1);
    s->name[THREAD_NAME_CAP - 1] = '\0';
}

bool memtrack_registry_thread_name(unsigned int id, char *out, size_t cap) {
    for (unsigned int i = 0; i < ZOD_MEMTRACK_MAX_THREADS; i++) {
        slot        *s     = &g_slots[i];
        unsigned int state = zod_atomic_u32_load_acquire(&s->state);

        if ((state != SLOT_ACTIVE && state != SLOT_ORPHAN) || s->id != id || s->name[0] == '\0') {
            continue;
        }

        strncpy(out, s->name, cap - 1);
        out[cap - 1] = '\0';

        return true;
    }

    return false;
}

unsigned int memtrack_registry_drain(zod_memtrack_consume_fn fn, void *ctx) {
    unsigned int taken = 0;

    for (unsigned int i = 0; i < ZOD_MEMTRACK_MAX_THREADS; i++) {
        slot        *s     = &g_slots[i];
        unsigned int state = zod_atomic_u32_load_acquire(&s->state);
        if (state != SLOT_ACTIVE && state != SLOT_ORPHAN) {
            continue;
        }

        zod_mem_event e;
        while (zod_spsc_ring_buffer_pop(s->ring, &e) == ZOD_ARRAY_OK) {
            e.thread = s->id;
            if (fn) {
                fn(ctx, &e);
            }
            taken++;
        }

        if (state == SLOT_ORPHAN) {
            slot_release(s);
        }
    }

    return taken;
}

zod_memtrack_stats memtrack_registry_stats(void) {
    zod_memtrack_stats stats = { 0 };

    stats.dropped            = zod_atomic_u64_load_relaxed(&g_orphan_dropped) +
                               zod_atomic_u64_load_relaxed(&g_retired_dropped);
    stats.events             = zod_atomic_u64_load_relaxed(&g_retired_pushed);
    stats.ring_events        = zod_atomic_u32_load_relaxed(&g_ring_capacity);

    for (unsigned int i = 0; i < ZOD_MEMTRACK_MAX_THREADS; i++) {
        slot        *s     = &g_slots[i];
        unsigned int state = zod_atomic_u32_load_acquire(&s->state);
        if (state != SLOT_ACTIVE && state != SLOT_ORPHAN) {
            continue;
        }

        stats.threads += state == SLOT_ACTIVE;
        stats.events += zod_atomic_u64_load_relaxed(&s->pushed);
        stats.dropped += zod_atomic_u64_load_relaxed(&s->dropped);
    }

    return stats;
}

#endif

#ifndef ZOD_SYS_MEM_POLICY_REGISTRY_H
#define ZOD_SYS_MEM_POLICY_REGISTRY_H

#include <stdbool.h>

#define SYS_MEM_AREA_POLICY_NAME "area"

ZOD_INTERNAL bool sys_mem_internal_policy_info(unsigned int id, zod_policy_kind *kind,
                                               char name[ZOD_POLICY_NAME_MAX]);

#endif

#if ZOD_MEM_HOOKS

    #include <stdint.h>
    #include <stdio.h>
    #include <string.h>

    #define UNKNOWN_FILE     0u
    #define FIRST_FILE_ID    1u
    #define NAME_CAP         32u
    #define THREAD_TABLE_CAP 1024u
    #define TAG_CAP          32u
    #define POLICY_CAP       (ZOD_POLICY_FIRST_USER + ZOD_POLICY_MAX_USER)

    #ifndef ZOD_MEMTRACK_CLOSE_WAIT_NS
        #define ZOD_MEMTRACK_CLOSE_WAIT_NS 1000000000ull
    #endif
    #ifndef ZOD_MEMTRACK_CLOSE_RETRY_MS
        #define ZOD_MEMTRACK_CLOSE_RETRY_MS 1u
    #endif

    #define MEM_TAG(name) #name,
static const char *const TAG_NAMES[] = {

MEM_TAG(GENERAL)
MEM_TAG(AREA)
MEM_TAG(DYNAMIC_ARRAY)
MEM_TAG(STATIC_ARRAY)
MEM_TAG(CONFIG)
};
    #undef MEM_TAG

    #define TAG_NAME_COUNT (sizeof(TAG_NAMES) / sizeof(TAG_NAMES[0]))

static unsigned int file_hash(unsigned long long pointer) { return zod_hash_u64(pointer); }

static int file_eq(unsigned long long left, unsigned long long right) { return left == right; }

ZOD_HASH_TABLE_DEF(file_ids, unsigned long long, unsigned int, ZOD_MEMTRACK_MAX_FILES, file_hash,
                   file_eq);

struct target_state {
    zod_memtrack_writer     writer;
    zod_hash_table_file_ids file_ids;
    unsigned int            thread_named[THREAD_TABLE_CAP];
    unsigned int            thread_named_count;
    unsigned char           tag_named[TAG_CAP];
    unsigned char           policy_named[POLICY_CAP];
    unsigned long long      dropped_reported;
    unsigned long long      unnamed_files;
    void (*on_close)(void *ctx);
    void *on_close_ctx;
    bool  running;
};

typedef char
    target_storage_fits[sizeof(struct target_state) <= sizeof(zod_memtrack_target) ? 1 : -1];

static struct target_state *target_state_of(zod_memtrack_target *target) {
    return (struct target_state *)(void *)target;
}

static const struct target_state *target_state_of_const(const zod_memtrack_target *target) {
    return (const struct target_state *)(const void *)target;
}

static const char *file_base_name(const char *path) {
    const char *name = path;
    size_t      length;

    for (const char *at = path; *at; at++) {
        if (*at == '/' || *at == '\\') {
            name = at + 1;
        }
    }

    length = strlen(name);

    return length > ZOD_MEMTRACK_MAX_TEXT ? name + (length - ZOD_MEMTRACK_MAX_TEXT) : name;
}

static unsigned int name_new_file(struct target_state *st, unsigned long long pointer) {
    unsigned int id = st->file_ids.count + FIRST_FILE_ID;

    if (zod_hash_table_file_ids_put(&st->file_ids, pointer, id) != ZOD_HASH_TABLE_ADDED) {
        st->unnamed_files++;

        return UNKNOWN_FILE;
    }

    zod_memtrack_write_file_name(&st->writer, id, file_base_name((const char *)(uintptr_t)pointer));

    return id;
}

static unsigned int file_id_of(struct target_state *st, unsigned long long pointer) {
    unsigned int *known;

    if (pointer == 0) {
        return UNKNOWN_FILE;
    }

    known = zod_hash_table_file_ids_get(&st->file_ids, pointer);
    if (known) {
        return *known;
    }

    return name_new_file(st, pointer);
}

static bool find_thread(const struct target_state *st, unsigned int id, size_t *index) {
    size_t low  = 0;
    size_t high = st->thread_named_count;

    while (low < high) {
        size_t middle = low + (high - low) / 2;

        if (st->thread_named[middle] == id) {
            *index = middle;
            return true;
        }
        if (st->thread_named[middle] < id) {
            low = middle + 1;
            continue;
        }
        high = middle;
    }

    *index = low;

    return false;
}

static void name_thread_once(struct target_state *st, unsigned int thread) {
    char   name[NAME_CAP];
    size_t index;

    if (find_thread(st, thread, &index) || st->thread_named_count >= THREAD_TABLE_CAP) {
        return;
    }

    memmove(&st->thread_named[index + 1], &st->thread_named[index],
            (st->thread_named_count - index) * sizeof(unsigned int));
    st->thread_named[index] = thread;
    st->thread_named_count++;

    if (!memtrack_registry_thread_name(thread, name, sizeof(name))) {
        snprintf(name, sizeof(name), "thread %u", thread);
    }
    zod_memtrack_write_thread(&st->writer, thread, name);
}

static void name_tag_once(struct target_state *st, unsigned int tag) {
    char name[NAME_CAP];

    if (st->tag_named[tag]) {
        return;
    }

    st->tag_named[tag] = 1;
    if (tag < TAG_NAME_COUNT) {
        zod_memtrack_write_tag(&st->writer, (unsigned char)tag, TAG_NAMES[tag]);
        return;
    }

    snprintf(name, sizeof(name), "tag %u", tag);
    zod_memtrack_write_tag(&st->writer, (unsigned char)tag, name);
}

static void name_policy_once(struct target_state *st, unsigned long long id) {
    zod_policy_kind kind;
    char            name[ZOD_POLICY_NAME_MAX];

    if (id >= POLICY_CAP || st->policy_named[id]) {
        return;
    }
    if (!sys_mem_internal_policy_info((unsigned int)id, &kind, name)) {
        return;
    }

    st->policy_named[id] = 1;
    zod_memtrack_write_policy(&st->writer, (unsigned int)id, (unsigned char)kind, name);
}

void memtrack_target_consume(void *ctx, const zod_mem_event *event) {
    struct target_state *st   = target_state_of(ctx);
    zod_mem_event        sent = *event;

    if (zod_memtrack_writer_error(&st->writer) != ZOD_MEMTRACK_OK) {
        return;
    }

    sent.file = file_id_of(st, event->file);
    name_thread_once(st, event->thread);
    name_tag_once(st, event->tag);
    name_policy_once(st, event->policy);

    zod_memtrack_write_events(&st->writer, &sent, 1);
}

static void report_drops(struct target_state *st, unsigned long long now_ns) {
    unsigned long long dropped = memtrack_registry_stats().dropped;

    if (dropped <= st->dropped_reported) {
        return;
    }

    if (zod_memtrack_write_drop(&st->writer, ZOD_MEMTRACK_DROP_ALL_THREADS,
                                dropped - st->dropped_reported, now_ns) != ZOD_MEMTRACK_OK) {
        return;
    }

    st->dropped_reported = dropped;
}

static bool nothing_owed(const struct target_state *st) {
    return zod_memtrack_writer_lost(&st->writer) == 0 &&
           memtrack_registry_stats().dropped == st->dropped_reported;
}

static void wait_for_sink(const struct target_state *st) {
    const zod_memtrack_transport_sink *sink = &st->writer.policy->sink;

    if (sink->wait) {
        sink->wait(sink->ctx);
        return;
    }

    zod_thread_sleep_ms(ZOD_MEMTRACK_CLOSE_RETRY_MS);
}

static void settle_debts(struct target_state *st) {
    unsigned long long deadline_ns = zod_time_ticks_ns() + ZOD_MEMTRACK_CLOSE_WAIT_NS;

    zod_memtrack_flush(&st->writer);

    while (!nothing_owed(st) && zod_memtrack_writer_error(&st->writer) == ZOD_MEMTRACK_OK &&
           zod_time_ticks_ns() < deadline_ns) {
        wait_for_sink(st);
        report_drops(st, zod_time_ticks_ns());
        zod_memtrack_flush(&st->writer);
    }
}

zod_memtrack_result memtrack_target_setup(zod_memtrack_target           *target,
                                          const zod_memtrack_target_cfg *cfg) {
    struct target_state *st = target_state_of(target);

    if (!cfg || !cfg->policy || !cfg->scratch) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    memset(st, 0, sizeof(*st));
    zod_hash_table_clear(&st->file_ids);

    if (zod_memtrack_writer_init(&st->writer, cfg->policy, cfg->scratch, cfg->scratch_cap) !=
        ZOD_MEMTRACK_OK) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    st->on_close     = cfg->on_close;
    st->on_close_ctx = cfg->on_close_ctx;

    return ZOD_MEMTRACK_OK;
}

zod_memtrack_result memtrack_target_hello(zod_memtrack_target *target) {
    struct target_state *st = target_state_of(target);

    if (zod_memtrack_write_hello(&st->writer, zod_time_ticks_ns(), zod_time_utc_ns()) !=
        ZOD_MEMTRACK_OK) {
        return ZOD_MEMTRACK_ERR_SYS;
    }

    st->running = true;

    return ZOD_MEMTRACK_OK;
}

void memtrack_target_tick(zod_memtrack_target *target, unsigned long long now_ns) {
    struct target_state *st = target_state_of(target);

    report_drops(st, now_ns);
    zod_memtrack_tick(&st->writer, now_ns);
}

zod_memtrack_result memtrack_target_finish(zod_memtrack_target *target) {
    struct target_state *st = target_state_of(target);
    zod_memtrack_result  result;

    report_drops(st, zod_time_ticks_ns());
    settle_debts(st);
    st->running = false;

    result      = zod_memtrack_writer_error(&st->writer);
    if (st->on_close) {
        st->on_close(st->on_close_ctx);
    }

    return result;
}

zod_memtrack_result zod_memtrack_target_open(zod_memtrack_target           *target,
                                             const zod_memtrack_target_cfg *cfg) {
    zod_memtrack_result result;
    bool                muted;

    if (!target || !cfg) {
        return ZOD_MEMTRACK_ERR_ARG;
    }
    if (!memtrack_tracking_ready() || memtrack_targets_contains(target)) {
        return ZOD_MEMTRACK_ERR_STATE;
    }
    if (memtrack_targets_full()) {
        return ZOD_MEMTRACK_ERR_SPACE;
    }

    result = memtrack_target_setup(target, cfg);
    if (result != ZOD_MEMTRACK_OK) {
        return result;
    }

    target_state_of(target)->dropped_reported = memtrack_registry_stats().dropped;

    muted                                     = memtrack_mute_begin();
    result                                    = memtrack_target_hello(target);
    if (muted) {
        memtrack_mute_end();
    }
    if (result != ZOD_MEMTRACK_OK) {
        return result;
    }

    memtrack_targets_add(target);

    return ZOD_MEMTRACK_OK;
}

zod_memtrack_result zod_memtrack_target_close(zod_memtrack_target *target) {
    zod_memtrack_result result;
    bool                muted;

    if (!target || !memtrack_targets_contains(target)) {
        return ZOD_MEMTRACK_OK;
    }

    muted = memtrack_mute_begin();
    memtrack_targets_pump(zod_time_ticks_ns());
    result = memtrack_target_finish(target);
    memtrack_targets_remove(target);
    if (muted) {
        memtrack_mute_end();
    }

    return result;
}

zod_memtrack_target_state zod_memtrack_target_state_of(const zod_memtrack_target *target) {
    if (!target || !memtrack_targets_contains(target)) {
        return ZOD_MEMTRACK_TARGET_CLOSED;
    }

    return zod_memtrack_target_error(target) == ZOD_MEMTRACK_OK ? ZOD_MEMTRACK_TARGET_OPEN
                                                                : ZOD_MEMTRACK_TARGET_FAILED;
}

zod_memtrack_result zod_memtrack_target_error(const zod_memtrack_target *target) {
    return zod_memtrack_writer_error(&target_state_of_const(target)->writer);
}

unsigned long long zod_memtrack_target_unnamed_files(const zod_memtrack_target *target) {
    return target_state_of_const(target)->unnamed_files;
}

#else

zod_memtrack_result zod_memtrack_target_open(zod_memtrack_target           *target,
                                             const zod_memtrack_target_cfg *cfg) {
    (void)target;
    (void)cfg;

    return ZOD_MEMTRACK_ERR_MODE;
}

zod_memtrack_result zod_memtrack_target_close(zod_memtrack_target *target) {
    (void)target;

    return ZOD_MEMTRACK_OK;
}

zod_memtrack_target_state zod_memtrack_target_state_of(const zod_memtrack_target *target) {
    (void)target;

    return ZOD_MEMTRACK_TARGET_CLOSED;
}

zod_memtrack_result zod_memtrack_target_error(const zod_memtrack_target *target) {
    (void)target;

    return ZOD_MEMTRACK_OK;
}

unsigned long long zod_memtrack_target_unnamed_files(const zod_memtrack_target *target) {
    (void)target;

    return 0;
}

#endif

#if ZOD_MEM_HOOKS

static zod_memtrack_target *g_open_targets[ZOD_MEMTRACK_MAX_TARGETS];
static unsigned int         g_open_target_count;

bool memtrack_targets_contains(const zod_memtrack_target *target) {
    for (unsigned int i = 0; i < g_open_target_count; i++) {
        if (g_open_targets[i] == target) {
            return true;
        }
    }

    return false;
}

bool memtrack_targets_full(void) { return g_open_target_count >= ZOD_MEMTRACK_MAX_TARGETS; }

void memtrack_targets_add(zod_memtrack_target *target) {
    g_open_targets[g_open_target_count++] = target;
}

void memtrack_targets_remove(zod_memtrack_target *target) {
    for (unsigned int i = 0; i < g_open_target_count; i++) {
        if (g_open_targets[i] != target) {
            continue;
        }

        g_open_target_count--;
        g_open_targets[i] = g_open_targets[g_open_target_count];

        return;
    }
}

unsigned int memtrack_targets_count(void) { return g_open_target_count; }

unsigned long long memtrack_targets_unnamed_files(void) {
    unsigned long long total = 0;

    for (unsigned int i = 0; i < g_open_target_count; i++) {
        total += zod_memtrack_target_unnamed_files(g_open_targets[i]);
    }

    return total;
}

static void give_to_all(void *ctx, const zod_mem_event *event) {
    (void)ctx;

    for (unsigned int i = 0; i < g_open_target_count; i++) {
        memtrack_target_consume(g_open_targets[i], event);
    }
}

zod_memtrack_result memtrack_targets_pump(unsigned long long now_ns) {
    zod_memtrack_result result = ZOD_MEMTRACK_OK;
    bool                muted  = memtrack_mute_begin();

    memtrack_registry_drain(give_to_all, NULL);

    for (unsigned int i = 0; i < g_open_target_count; i++) {
        zod_memtrack_result error;

        memtrack_target_tick(g_open_targets[i], now_ns);
        error = zod_memtrack_target_error(g_open_targets[i]);
        if (result == ZOD_MEMTRACK_OK) {
            result = error;
        }
    }

    if (muted) {
        memtrack_mute_end();
    }

    return result;
}

zod_memtrack_result memtrack_targets_shutdown(void) {
    zod_memtrack_result result = ZOD_MEMTRACK_OK;
    bool                muted;

    if (g_open_target_count == 0) {
        return ZOD_MEMTRACK_OK;
    }

    muted = memtrack_mute_begin();
    memtrack_targets_pump(zod_time_ticks_ns());

    for (unsigned int i = 0; i < g_open_target_count; i++) {
        zod_memtrack_result closed = memtrack_target_finish(g_open_targets[i]);

        if (result == ZOD_MEMTRACK_OK) {
            result = closed;
        }
    }
    g_open_target_count = 0;

    if (muted) {
        memtrack_mute_end();
    }

    return result;
}

#endif

#if ZOD_MEM_HOOKS
    #if defined(_WIN32)
#include <windows.h>

typedef HRESULT(WINAPI *get_description_fn)(HANDLE, PWSTR *);

static DWORD     g_exit_slot = FLS_OUT_OF_INDEXES;
static INIT_ONCE g_exit_once = INIT_ONCE_STATIC_INIT;

static VOID NTAPI exit_callback(PVOID arg) {
    if (arg) {
        memtrack_registry_thread_exit(arg);
    }
}

static BOOL CALLBACK exit_slot_create(PINIT_ONCE once, PVOID param, PVOID *ctx) {
    (void)once;
    (void)param;
    (void)ctx;
    g_exit_slot = FlsAlloc(exit_callback);

    return TRUE;
}

bool memtrack_tls_arm(void *arg) {
    InitOnceExecuteOnce(&g_exit_once, exit_slot_create, NULL, NULL);
    if (g_exit_slot == FLS_OUT_OF_INDEXES) {
        return false;
    }

    return FlsSetValue(g_exit_slot, arg) != 0;
}

void memtrack_tls_os_name(char *out, size_t cap) {
    HMODULE            kernel = GetModuleHandleA("kernel32.dll");
    get_description_fn describe =
        kernel ? (get_description_fn)(void *)GetProcAddress(kernel, "GetThreadDescription") : NULL;
    PWSTR wide = NULL;

    out[0]     = '\0';
    if (!describe || FAILED(describe(GetCurrentThread(), &wide)) || !wide) {
        return;
    }

    if (WideCharToMultiByte(CP_UTF8, 0, wide, -1, out, (int)cap, NULL, NULL) == 0) {
        out[0] = '\0';
    }
    LocalFree(wide);
}
    #else
#ifndef _GNU_SOURCE
#endif

#include <pthread.h>

static pthread_key_t  g_exit_key;
static pthread_once_t g_exit_key_once = PTHREAD_ONCE_INIT;
static int            g_exit_key_ok;

static void exit_key_create(void) {
    g_exit_key_ok = pthread_key_create(&g_exit_key, memtrack_registry_thread_exit) == 0;
}

bool memtrack_tls_arm(void *arg) {
    pthread_once(&g_exit_key_once, exit_key_create);
    if (!g_exit_key_ok) {
        return false;
    }

    return pthread_setspecific(g_exit_key, arg) == 0;
}

void memtrack_tls_os_name(char *out, size_t cap) {
    out[0] = '\0';
#if defined(__linux__) || defined(__APPLE__)
    if (pthread_getname_np(pthread_self(), out, cap) != 0) {
        out[0] = '\0';
    }
#endif
}
    #endif
#endif

#include <stddef.h>
#include <string.h>

#ifndef ZOD_MEMTRACK_PACKED_H
#define ZOD_MEMTRACK_PACKED_H

#include <stddef.h>

zod_memtrack_result zod_memtrack_packed_encode(const zod_memtrack_wbatch *batch, void *out,
                                               size_t cap, size_t *out_len);

size_t zod_memtrack_packed_append(unsigned char *out, zod_memtrack_packed_state *state,
                                  const zod_mem_event *event);

zod_memtrack_result zod_memtrack_packed_count(const unsigned char *body, size_t len, _4byte *count);

void zod_memtrack_packed_begin(zod_memtrack_event_iter *iter);

zod_memtrack_result zod_memtrack_packed_next(zod_memtrack_event_iter *iter, zod_mem_event *out);

#endif

typedef char event_fields_fill_the_record
    [(8 * 5 + 4 * 3 + 2 + 3 + ZOD_MEMTRACK_PAD_SIZE + 4) == ZOD_MEMTRACK_EVENT_SIZE ? 1 : -1];

#ifndef ZOD_MEMTRACK_EVENT_COPY
    #if defined(_WIN32) || (defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)
        #define ZOD_MEMTRACK_EVENT_COPY 1
    #else
        #define ZOD_MEMTRACK_EVENT_COPY 0
    #endif
#endif

typedef char event_struct_is_the_wire_layout
    [(sizeof(zod_mem_event) == ZOD_MEMTRACK_EVENT_SIZE && offsetof(zod_mem_event, file) == 32 &&
      offsetof(zod_mem_event, size) == 40 && offsetof(zod_mem_event, align) == 52 &&
      offsetof(zod_mem_event, pad_) == 57 && offsetof(zod_mem_event, thread) == 60)
         ? 1
         : -1];

size_t zod_memtrack_encode_header(const zod_memtrack_header *header, void *out, size_t cap) {
    zod_bytes_writer writer = zod_bytes_writer_of(out, cap);

    if (cap < ZOD_MEMTRACK_HEADER_SIZE) {
        return 0;
    }

    zod_bytes_put_u8(&writer, header->type);
    zod_bytes_put_u8(&writer, header->flags);
    zod_bytes_put_u32(&writer, header->length);

    return writer.len;
}

zod_memtrack_result zod_memtrack_decode_header(const void *in, size_t len,
                                               zod_memtrack_header *header) {
    zod_bytes_reader    reader = zod_bytes_reader_of(in, len);
    zod_memtrack_header got;

    got.type   = (_1byte)zod_bytes_get_u8(&reader);
    got.flags  = (_1byte)zod_bytes_get_u8(&reader);
    got.length = (_4byte)zod_bytes_get_u32(&reader);

    if (reader.underflow) {
        return ZOD_MEMTRACK_ERR_TRUNC;
    }
    if (got.length > ZOD_MEMTRACK_MAX_PAYLOAD) {
        return ZOD_MEMTRACK_ERR_FORMAT;
    }

    *header = got;

    return ZOD_MEMTRACK_OK;
}

static void put_event_fields(zod_bytes_writer *writer, const zod_mem_event *event) {
    zod_bytes_put_u64(writer, event->time_ns);
    zod_bytes_put_u64(writer, event->ptr);
    zod_bytes_put_u64(writer, event->old_ptr);
    zod_bytes_put_u64(writer, event->policy);
    zod_bytes_put_u64(writer, event->file);
    zod_bytes_put_u32(writer, event->size);
    zod_bytes_put_u32(writer, event->old_size);
    zod_bytes_put_u32(writer, event->line);
    zod_bytes_put_u16(writer, event->align);
    zod_bytes_put_u8(writer, event->op);
    zod_bytes_put_u8(writer, event->tag);
    zod_bytes_put_u8(writer, event->reason);
    zod_bytes_put(writer, 0,
                  ZOD_MEMTRACK_PAD_SIZE);
    zod_bytes_put_u32(writer, event->thread);
}

static void put_event(zod_bytes_writer *writer, const zod_mem_event *event) {
    unsigned char *at;

    if (!ZOD_MEMTRACK_EVENT_COPY) {
        put_event_fields(writer, event);
        return;
    }
    if (writer->overflow || writer->cap - writer->len < ZOD_MEMTRACK_EVENT_SIZE) {
        writer->overflow = 1;
        return;
    }

    at = writer->p + writer->len;
    memcpy(at, event, ZOD_MEMTRACK_EVENT_SIZE);
    memset(at + offsetof(zod_mem_event, pad_), 0, ZOD_MEMTRACK_PAD_SIZE);
    writer->len += ZOD_MEMTRACK_EVENT_SIZE;
}

static void get_event_fields(zod_bytes_reader *reader, zod_mem_event *event) {
    memset(event, 0, sizeof(*event));

    event->time_ns  = (_8byte)zod_bytes_get_u64(reader);
    event->ptr      = (_8byte)zod_bytes_get_u64(reader);
    event->old_ptr  = (_8byte)zod_bytes_get_u64(reader);
    event->policy   = (_8byte)zod_bytes_get_u64(reader);
    event->file     = (_8byte)zod_bytes_get_u64(reader);
    event->size     = (_4byte)zod_bytes_get_u32(reader);
    event->old_size = (_4byte)zod_bytes_get_u32(reader);
    event->line     = (_4byte)zod_bytes_get_u32(reader);
    event->align    = (_2byte)zod_bytes_get_u16(reader);
    event->op       = (_1byte)zod_bytes_get_u8(reader);
    event->tag      = (_1byte)zod_bytes_get_u8(reader);
    event->reason   = (_1byte)zod_bytes_get_u8(reader);
    (void)zod_bytes_get(reader, ZOD_MEMTRACK_PAD_SIZE);
    event->thread = (_4byte)zod_bytes_get_u32(reader);
}

static void get_event(zod_bytes_reader *reader, zod_mem_event *event) {
    if (!ZOD_MEMTRACK_EVENT_COPY) {
        get_event_fields(reader, event);
        return;
    }
    if (reader->underflow || reader->pos > reader->len ||
        reader->len - reader->pos < ZOD_MEMTRACK_EVENT_SIZE) {
        reader->underflow = 1;
        return;
    }

    memcpy(event, reader->p + reader->pos, ZOD_MEMTRACK_EVENT_SIZE);
    memset(event->pad_, 0, sizeof(event->pad_));
    reader->pos += ZOD_MEMTRACK_EVENT_SIZE;
}

static zod_memtrack_result encode_hello(const zod_memtrack_hello *hello, void *out, size_t cap,
                                        size_t *out_len) {
    zod_bytes_writer writer = zod_bytes_writer_of(out, cap);

    if ((hello->version >> 8) != (ZOD_MEMTRACK_VERSION >> 8) ||
        hello->byte_order != ZOD_MEMTRACK_LITTLE || hello->event_size != ZOD_MEMTRACK_EVENT_SIZE) {
        return ZOD_MEMTRACK_ERR_ARG;
    }
    if (cap < ZOD_MEMTRACK_HELLO_SIZE) {
        return ZOD_MEMTRACK_ERR_SPACE;
    }

    for (size_t i = 0; i < ZOD_MEMTRACK_MAGIC_SIZE; i++) {
        zod_bytes_put_u8(&writer, (_1byte)ZOD_MEMTRACK_MAGIC[i]);
    }
    zod_bytes_put_u16(&writer, hello->version);
    zod_bytes_put_u8(&writer, hello->byte_order);
    zod_bytes_put_u8(&writer, hello->event_size);
    zod_bytes_put_u64(&writer, hello->ticks_base);
    zod_bytes_put_u64(&writer, hello->utc_base_ns);

    *out_len = writer.len;

    return ZOD_MEMTRACK_OK;
}

static zod_memtrack_result encode_text(const zod_memtrack_text *text, size_t id_size, void *out,
                                       size_t cap, size_t *out_len) {
    zod_bytes_writer writer = zod_bytes_writer_of(out, cap);

    if (text->length > ZOD_MEMTRACK_MAX_TEXT || (!text->text && text->length)) {
        return ZOD_MEMTRACK_ERR_ARG;
    }
    if (id_size == ZOD_MEMTRACK_TAG_ID_SIZE && text->id > ZOD_MEMTRACK_TAG_ID_MAX) {
        return ZOD_MEMTRACK_ERR_ARG;
    }
    if (cap < id_size + text->length) {
        return ZOD_MEMTRACK_ERR_SPACE;
    }

    zod_bytes_put(&writer, text->id, id_size);
    zod_bytes_put_bytes(&writer, text->text, text->length);

    *out_len = writer.len;

    return ZOD_MEMTRACK_OK;
}

static zod_memtrack_result encode_policy(const zod_memtrack_policy_text *policy, void *out,
                                         size_t cap, size_t *out_len) {
    zod_bytes_writer writer = zod_bytes_writer_of(out, cap);

    if (policy->length > ZOD_MEMTRACK_MAX_TEXT || (!policy->text && policy->length)) {
        return ZOD_MEMTRACK_ERR_ARG;
    }
    if (cap < ZOD_MEMTRACK_POLICY_HEAD_SIZE + policy->length) {
        return ZOD_MEMTRACK_ERR_SPACE;
    }

    zod_bytes_put_u32(&writer, policy->id);
    zod_bytes_put_u8(&writer, policy->kind);
    zod_bytes_put_bytes(&writer, policy->text, policy->length);

    *out_len = writer.len;

    return ZOD_MEMTRACK_OK;
}

static zod_memtrack_result encode_drop(const zod_memtrack_drop *drop, void *out, size_t cap,
                                       size_t *out_len) {
    zod_bytes_writer writer = zod_bytes_writer_of(out, cap);

    if (cap < ZOD_MEMTRACK_DROP_SIZE) {
        return ZOD_MEMTRACK_ERR_SPACE;
    }

    zod_bytes_put_u32(&writer, drop->thread);
    zod_bytes_put_u64(&writer, drop->count);
    zod_bytes_put_u64(&writer, drop->time_ns);

    *out_len = writer.len;

    return ZOD_MEMTRACK_OK;
}

static zod_memtrack_result encode_events(const zod_memtrack_wbatch *batch, void *out, size_t cap,
                                         size_t *out_len) {
    zod_bytes_writer writer = zod_bytes_writer_of(out, cap);

    if ((batch->count > 0 && !batch->events) || batch->count > ZOD_MEMTRACK_MAX_BATCH) {
        return ZOD_MEMTRACK_ERR_ARG;
    }
    if (cap < ZOD_MEMTRACK_COUNT_SIZE + (size_t)batch->count * ZOD_MEMTRACK_EVENT_SIZE) {
        return ZOD_MEMTRACK_ERR_SPACE;
    }

    zod_bytes_put(&writer, batch->count, ZOD_MEMTRACK_COUNT_SIZE);
    for (_4byte i = 0; i < batch->count; i++) {
        put_event(&writer, &batch->events[i]);
    }

    *out_len = writer.len;

    return ZOD_MEMTRACK_OK;
}

zod_memtrack_result zod_memtrack_encode_message(zod_memtrack_msg_type   type,
                                                const zod_memtrack_msg *msg, void *out, size_t cap,
                                                size_t *out_len) {
    size_t              encoded_len = 0;
    zod_memtrack_result result      = ZOD_MEMTRACK_ERR_ARG;

    if (out_len) {
        *out_len = 0;
    }
    if (!msg || !out) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    switch (type) {
        case ZOD_MEMTRACK_MSG_HELLO:
            result = encode_hello(&msg->hello, out, cap, &encoded_len);
            break;
        case ZOD_MEMTRACK_MSG_FILE_NAME:
            result =
                encode_text(&msg->text, ZOD_MEMTRACK_FILE_NAME_ID_SIZE, out, cap, &encoded_len);
            break;
        case ZOD_MEMTRACK_MSG_TAG:
            result = encode_text(&msg->text, ZOD_MEMTRACK_TAG_ID_SIZE, out, cap, &encoded_len);
            break;
        case ZOD_MEMTRACK_MSG_THREAD:
            result = encode_text(&msg->text, ZOD_MEMTRACK_THREAD_ID_SIZE, out, cap, &encoded_len);
            break;
        case ZOD_MEMTRACK_MSG_EVENT:
            result = encode_events(&msg->wbatch, out, cap, &encoded_len);
            break;
        case ZOD_MEMTRACK_MSG_EVENT_PACKED:
            result = zod_memtrack_packed_encode(&msg->wbatch, out, cap, &encoded_len);
            break;
        case ZOD_MEMTRACK_MSG_POLICY:
            result = encode_policy(&msg->policy, out, cap, &encoded_len);
            break;
        case ZOD_MEMTRACK_MSG_DROP:
            result = encode_drop(&msg->drop, out, cap, &encoded_len);
            break;
        default:
            break;
    }

    if (result == ZOD_MEMTRACK_OK && out_len) {
        *out_len = encoded_len;
    }

    return result;
}

static zod_memtrack_result decode_hello(const unsigned char *body, size_t len,
                                        zod_memtrack_msg *msg) {
    zod_bytes_reader   reader = zod_bytes_reader_of(body, len);
    unsigned char      magic[ZOD_MEMTRACK_MAGIC_SIZE];
    zod_memtrack_hello h;

    for (size_t i = 0; i < ZOD_MEMTRACK_MAGIC_SIZE; i++) {
        magic[i] = (unsigned char)zod_bytes_get_u8(&reader);
    }
    h.version     = (_2byte)zod_bytes_get_u16(&reader);
    h.byte_order  = (_1byte)zod_bytes_get_u8(&reader);
    h.event_size  = (_1byte)zod_bytes_get_u8(&reader);
    h.ticks_base  = (_8byte)zod_bytes_get_u64(&reader);
    h.utc_base_ns = (_8byte)zod_bytes_get_u64(&reader);

    if (reader.underflow || memcmp(magic, ZOD_MEMTRACK_MAGIC, ZOD_MEMTRACK_MAGIC_SIZE) != 0 ||
        (h.version >> 8) != (ZOD_MEMTRACK_VERSION >> 8) || h.byte_order != ZOD_MEMTRACK_LITTLE ||
        h.event_size != ZOD_MEMTRACK_EVENT_SIZE) {
        return ZOD_MEMTRACK_ERR_FORMAT;
    }

    msg->hello = h;

    return ZOD_MEMTRACK_OK;
}

static zod_memtrack_result decode_text(const unsigned char *body, size_t len, size_t id_size,
                                       zod_memtrack_msg *msg) {
    zod_bytes_reader  reader = zod_bytes_reader_of(body, len);
    zod_memtrack_text t;

    if (len < id_size || len - id_size > ZOD_MEMTRACK_MAX_TEXT) {
        return ZOD_MEMTRACK_ERR_FORMAT;
    }

    t.id      = (_4byte)zod_bytes_get(&reader, id_size);
    t.text    = (const char *)body + id_size;
    t.length  = len - id_size;

    msg->text = t;

    return ZOD_MEMTRACK_OK;
}

static zod_memtrack_result decode_policy(const unsigned char *body, size_t len,
                                         zod_memtrack_msg *msg) {
    zod_bytes_reader         reader = zod_bytes_reader_of(body, len);
    zod_memtrack_policy_text p;

    if (len < ZOD_MEMTRACK_POLICY_HEAD_SIZE ||
        len - ZOD_MEMTRACK_POLICY_HEAD_SIZE > ZOD_MEMTRACK_MAX_TEXT) {
        return ZOD_MEMTRACK_ERR_FORMAT;
    }

    p.id        = (_4byte)zod_bytes_get_u32(&reader);
    p.kind      = (_1byte)zod_bytes_get_u8(&reader);
    p.text      = (const char *)body + ZOD_MEMTRACK_POLICY_HEAD_SIZE;
    p.length    = len - ZOD_MEMTRACK_POLICY_HEAD_SIZE;

    msg->policy = p;

    return ZOD_MEMTRACK_OK;
}

static zod_memtrack_result decode_drop(const unsigned char *body, size_t len,
                                       zod_memtrack_msg *msg) {
    zod_bytes_reader  reader = zod_bytes_reader_of(body, len);
    zod_memtrack_drop d;

    d.thread  = (_4byte)zod_bytes_get_u32(&reader);
    d.count   = (_8byte)zod_bytes_get_u64(&reader);
    d.time_ns = (_8byte)zod_bytes_get_u64(&reader);

    if (reader.underflow) {
        return ZOD_MEMTRACK_ERR_FORMAT;
    }

    msg->drop = d;

    return ZOD_MEMTRACK_OK;
}

static zod_memtrack_result events_count(const unsigned char *body, size_t len, _4byte *count) {
    zod_bytes_reader reader = zod_bytes_reader_of(body, len);
    _4byte           got;
    size_t           rest;

    if (len < ZOD_MEMTRACK_COUNT_SIZE) {
        return ZOD_MEMTRACK_ERR_FORMAT;
    }

    got  = (_4byte)zod_bytes_get(&reader, ZOD_MEMTRACK_COUNT_SIZE);
    rest = len - ZOD_MEMTRACK_COUNT_SIZE;

    if (rest % ZOD_MEMTRACK_EVENT_SIZE != 0 || rest / ZOD_MEMTRACK_EVENT_SIZE != got) {
        return ZOD_MEMTRACK_ERR_FORMAT;
    }

    *count = got;

    return ZOD_MEMTRACK_OK;
}

static zod_memtrack_result decode_events(const unsigned char *body, size_t len,
                                         zod_memtrack_msg *msg) {
    zod_memtrack_rbatch rb;
    zod_memtrack_result result = events_count(body, len, &rb.count);

    if (result != ZOD_MEMTRACK_OK) {
        return result;
    }

    rb.body     = body;
    rb.body_len = len;
    rb.packed   = 0;

    msg->rbatch = rb;

    return ZOD_MEMTRACK_OK;
}

static zod_memtrack_result decode_packed(const unsigned char *body, size_t len,
                                         zod_memtrack_msg *msg) {
    zod_memtrack_rbatch rb;
    zod_memtrack_result result = zod_memtrack_packed_count(body, len, &rb.count);

    if (result != ZOD_MEMTRACK_OK) {
        return result;
    }

    rb.body     = body;
    rb.body_len = len;
    rb.packed   = 1;

    msg->rbatch = rb;

    return ZOD_MEMTRACK_OK;
}

zod_memtrack_result zod_memtrack_decode_message(zod_memtrack_msg_type type, const void *body,
                                                size_t len, zod_memtrack_msg *msg) {
    const unsigned char *bytes = (const unsigned char *)body;

    if (!body || !msg) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    switch (type) {
        case ZOD_MEMTRACK_MSG_HELLO:
            return decode_hello(bytes, len, msg);
        case ZOD_MEMTRACK_MSG_FILE_NAME:
            return decode_text(bytes, len, ZOD_MEMTRACK_FILE_NAME_ID_SIZE, msg);
        case ZOD_MEMTRACK_MSG_TAG:
            return decode_text(bytes, len, ZOD_MEMTRACK_TAG_ID_SIZE, msg);
        case ZOD_MEMTRACK_MSG_THREAD:
            return decode_text(bytes, len, ZOD_MEMTRACK_THREAD_ID_SIZE, msg);
        case ZOD_MEMTRACK_MSG_EVENT:
            return decode_events(bytes, len, msg);
        case ZOD_MEMTRACK_MSG_EVENT_PACKED:
            return decode_packed(bytes, len, msg);
        case ZOD_MEMTRACK_MSG_POLICY:
            return decode_policy(bytes, len, msg);
        case ZOD_MEMTRACK_MSG_DROP:
            return decode_drop(bytes, len, msg);
        default:
            return ZOD_MEMTRACK_ERR_ARG;
    }
}

static zod_memtrack_result packed_event_at(const zod_memtrack_rbatch *batch, _4byte index,
                                           zod_mem_event *out) {
    zod_memtrack_event_iter iter;
    zod_memtrack_result     result = zod_memtrack_events_begin(&iter, batch);

    for (_4byte skipped = 0; result == ZOD_MEMTRACK_OK && skipped <= index; skipped++) {
        result = zod_memtrack_events_next(&iter, out);
    }

    return result;
}

zod_memtrack_result zod_memtrack_event_at(const zod_memtrack_rbatch *batch, _4byte index,
                                          zod_mem_event *out) {
    zod_bytes_reader reader;
    size_t           offset;

    if (!batch || !batch->body || !out || index >= batch->count) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    if (batch->packed) {
        return packed_event_at(batch, index, out);
    }

    offset = ZOD_MEMTRACK_COUNT_SIZE + (size_t)index * ZOD_MEMTRACK_EVENT_SIZE;
    if (offset > batch->body_len || batch->body_len - offset < ZOD_MEMTRACK_EVENT_SIZE) {
        return ZOD_MEMTRACK_ERR_FORMAT;
    }

    reader     = zod_bytes_reader_of(batch->body, batch->body_len);
    reader.pos = offset;
    get_event(&reader, out);

    return ZOD_MEMTRACK_OK;
}

zod_memtrack_result zod_memtrack_events_begin(zod_memtrack_event_iter   *iter,
                                              const zod_memtrack_rbatch *batch) {
    if (!iter || !batch || !batch->body) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    iter->body      = (const unsigned char *)batch->body;
    iter->body_len  = batch->body_len;
    iter->remaining = batch->count;
    iter->packed    = batch->packed;
    iter->pos       = ZOD_MEMTRACK_COUNT_SIZE;

    if (iter->packed) {
        zod_memtrack_packed_begin(iter);
    }

    return ZOD_MEMTRACK_OK;
}

static zod_memtrack_result wide_next(zod_memtrack_event_iter *iter, zod_mem_event *out) {
    zod_bytes_reader reader;

    if (iter->body_len - iter->pos < ZOD_MEMTRACK_EVENT_SIZE) {
        return ZOD_MEMTRACK_ERR_FORMAT;
    }

    reader     = zod_bytes_reader_of(iter->body, iter->body_len);
    reader.pos = iter->pos;
    get_event(&reader, out);
    iter->pos = reader.pos;

    return ZOD_MEMTRACK_OK;
}

zod_memtrack_result zod_memtrack_events_next(zod_memtrack_event_iter *iter, zod_mem_event *out) {
    zod_memtrack_result result;

    if (!iter || !out) {
        return ZOD_MEMTRACK_ERR_ARG;
    }
    if (iter->remaining == 0) {
        return iter->pos == iter->body_len ? ZOD_MEMTRACK_END : ZOD_MEMTRACK_ERR_FORMAT;
    }

    result = iter->packed ? zod_memtrack_packed_next(iter, out) : wide_next(iter, out);
    if (result == ZOD_MEMTRACK_OK) {
        iter->remaining--;
    }

    return result;
}

#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum {
    FLAG_OP_MASK     = 0x0F,
    FLAG_HAS_OLD     = 0x10,
    FLAG_HAS_REASON  = 0x20,
    FLAG_NEW_THREAD  = 0x40,
    FLAG_NEW_POLICY  = 0x80,
    VARINT_MORE      = 0x80,
    VARINT_BITS      = 7,
    VARINT_PAYLOAD   = 0x7F,
    VARINT_MAX_BYTES = 10,
    VARINT_LAST_BYTE = 1,
    WORD_BITS        = 63,
};

static void put_varint(zod_bytes_writer *writer, _8byte value) {
    while (value >= VARINT_MORE) {
        zod_bytes_put_u8(writer, (_8byte)((value & VARINT_PAYLOAD) | VARINT_MORE));
        value >>= VARINT_BITS;
    }
    zod_bytes_put_u8(writer, value);
}

static _8byte zigzag(_8byte delta) { return (delta << 1) ^ (0 - (delta >> WORD_BITS)); }

static _8byte unzigzag(_8byte coded) { return (coded >> 1) ^ (0 - (coded & 1)); }

static void packed_put_event(zod_bytes_writer *writer, const zod_mem_event *event,
                             zod_memtrack_packed_state *state) {
    _8byte flags = event->op;

    flags |= (event->old_ptr || event->old_size) ? FLAG_HAS_OLD : 0;
    flags |= event->reason ? FLAG_HAS_REASON : 0;
    flags |= event->thread != state->thread ? FLAG_NEW_THREAD : 0;
    flags |= event->policy != state->policy ? FLAG_NEW_POLICY : 0;

    zod_bytes_put_u8(writer, flags);
    put_varint(writer, zigzag(event->time_ns - state->time_ns));
    put_varint(writer, event->ptr);
    put_varint(writer, event->size);
    put_varint(writer, event->file);
    put_varint(writer, event->line);
    put_varint(writer, event->align);
    zod_bytes_put_u8(writer, event->tag);

    if (flags & FLAG_NEW_THREAD) {
        put_varint(writer, event->thread);
    }
    if (flags & FLAG_NEW_POLICY) {
        zod_bytes_put_u64(writer, event->policy);
    }
    if (flags & FLAG_HAS_OLD) {
        put_varint(writer, event->old_ptr);
        put_varint(writer, event->old_size);
    }
    if (flags & FLAG_HAS_REASON) {
        zod_bytes_put_u8(writer, event->reason);
    }

    state->time_ns = event->time_ns;
    state->thread  = event->thread;
    state->policy  = event->policy;
}

size_t zod_memtrack_packed_append(unsigned char *out, zod_memtrack_packed_state *state,
                                  const zod_mem_event *event) {
    zod_bytes_writer writer = zod_bytes_writer_of(out, ZOD_MEMTRACK_PACKED_EVENT_MAX);

    packed_put_event(&writer, event, state);

    return writer.len;
}

zod_memtrack_result zod_memtrack_packed_encode(const zod_memtrack_wbatch *batch, void *out,
                                               size_t cap, size_t *out_len) {
    zod_bytes_writer          writer = zod_bytes_writer_of(out, cap);
    zod_memtrack_packed_state state  = { 0, 0, 0 };

    if (batch->count > 0 && !batch->events) {
        return ZOD_MEMTRACK_ERR_ARG;
    }
    for (_4byte i = 0; i < batch->count; i++) {
        if (batch->events[i].op > ZOD_MEMTRACK_PACKED_MAX_OP) {
            return ZOD_MEMTRACK_ERR_ARG;
        }
    }

    state.time_ns = batch->count > 0 ? batch->events[0].time_ns : 0;

    zod_bytes_put(&writer, batch->count, ZOD_MEMTRACK_COUNT_SIZE);
    zod_bytes_put_u64(&writer, state.time_ns);
    for (_4byte i = 0; i < batch->count; i++) {
        packed_put_event(&writer, &batch->events[i], &state);
    }

    if (writer.overflow) {
        return ZOD_MEMTRACK_ERR_SPACE;
    }
    *out_len = writer.len;

    return ZOD_MEMTRACK_OK;
}

zod_memtrack_result zod_memtrack_packed_count(const unsigned char *body, size_t len,
                                              _4byte *count) {
    zod_bytes_reader reader = zod_bytes_reader_of(body, len);
    _4byte           got;

    if (len < ZOD_MEMTRACK_PACKED_HEAD_SIZE) {
        return ZOD_MEMTRACK_ERR_FORMAT;
    }

    got = (_4byte)zod_bytes_get(&reader, ZOD_MEMTRACK_COUNT_SIZE);
    if (got > (len - ZOD_MEMTRACK_PACKED_HEAD_SIZE) / ZOD_MEMTRACK_PACKED_EVENT_MIN) {
        return ZOD_MEMTRACK_ERR_FORMAT;
    }

    *count = got;

    return ZOD_MEMTRACK_OK;
}

void zod_memtrack_packed_begin(zod_memtrack_event_iter *iter) {
    zod_bytes_reader reader = zod_bytes_reader_of(iter->body, iter->body_len);

    reader.pos              = ZOD_MEMTRACK_COUNT_SIZE;
    iter->time_ns           = zod_bytes_get_u64(&reader);
    iter->pos               = ZOD_MEMTRACK_PACKED_HEAD_SIZE;
    iter->policy            = 0;
    iter->thread            = 0;
}

typedef struct cursor {
    const unsigned char *at;
    const unsigned char *end;
} cursor;

static int get_byte(cursor *cur, _8byte *out) {
    if (cur->at >= cur->end) {
        return 0;
    }
    *out = *cur->at++;

    return 1;
}

static int get_varint_long(cursor *cur, _8byte first, _8byte *out) {
    _8byte value = first & VARINT_PAYLOAD;

    for (unsigned int index = 1; index < VARINT_MAX_BYTES; index++) {
        _8byte byte;

        if (!get_byte(cur, &byte)) {
            return 0;
        }
        if (index == VARINT_MAX_BYTES - 1 && byte > VARINT_LAST_BYTE) {
            return 0;
        }

        value |= (byte & VARINT_PAYLOAD) << (index * VARINT_BITS);
        if (!(byte & VARINT_MORE)) {
            *out = value;
            return 1;
        }
    }

    return 0;
}

static int get_varint(cursor *cur, _8byte *out) {
    _8byte first;

    if (!get_byte(cur, &first)) {
        return 0;
    }
    if (!(first & VARINT_MORE)) {
        *out = first;
        return 1;
    }

    return get_varint_long(cur, first, out);
}

static int get_narrow(cursor *cur, _8byte limit, _8byte *out) {
    return get_varint(cur, out) && *out <= limit;
}

static int get_policy(cursor *cur, _8byte *out) {
    _8byte value = 0;

    if (cur->end - cur->at < (ptrdiff_t)sizeof(value)) {
        return 0;
    }
    for (unsigned int index = 0; index < sizeof(value); index++) {
        value |= (_8byte)cur->at[index] << (index * CHAR_BIT);
    }
    cur->at += sizeof(value);
    *out = value;

    return 1;
}

static int get_optional(cursor *cur, zod_memtrack_event_iter *iter, _8byte flags,
                        zod_mem_event *event) {
    _8byte value;

    if (flags & FLAG_NEW_THREAD) {
        if (!get_narrow(cur, UINT32_MAX, &value)) {
            return 0;
        }
        iter->thread = (_4byte)value;
    }
    if ((flags & FLAG_NEW_POLICY) && !get_policy(cur, &iter->policy)) {
        return 0;
    }
    if (flags & FLAG_HAS_OLD) {
        if (!get_varint(cur, &event->old_ptr) || !get_narrow(cur, UINT32_MAX, &value)) {
            return 0;
        }
        event->old_size = (_4byte)value;
    }
    if (flags & FLAG_HAS_REASON) {
        if (!get_byte(cur, &value)) {
            return 0;
        }
        event->reason = (_1byte)value;
    }

    return 1;
}

static int packed_get_event(cursor *cur, zod_memtrack_event_iter *iter, zod_mem_event *event) {
    _8byte flags;
    _8byte value;

    if (!get_byte(cur, &flags) || !get_varint(cur, &value)) {
        return 0;
    }
    iter->time_ns += unzigzag(value);
    event->time_ns = iter->time_ns;
    event->op      = (_1byte)(flags & FLAG_OP_MASK);

    if (!get_varint(cur, &event->ptr) || !get_narrow(cur, UINT32_MAX, &value)) {
        return 0;
    }
    event->size = (_4byte)value;

    if (!get_varint(cur, &event->file) || !get_narrow(cur, UINT32_MAX, &value)) {
        return 0;
    }
    event->line = (_4byte)value;

    if (!get_narrow(cur, UINT16_MAX, &value)) {
        return 0;
    }
    event->align = (_2byte)value;

    if (!get_byte(cur, &value)) {
        return 0;
    }
    event->tag = (_1byte)value;

    return get_optional(cur, iter, flags, event);
}

zod_memtrack_result zod_memtrack_packed_next(zod_memtrack_event_iter *iter, zod_mem_event *out) {
    cursor cur = { iter->body + iter->pos, iter->body + iter->body_len };
    int    good;

    out->old_ptr  = 0;
    out->old_size = 0;
    out->reason   = 0;
    memset(out->pad_, 0, sizeof(out->pad_));

    good      = packed_get_event(&cur, iter, out);
    iter->pos = (size_t)(cur.at - iter->body);
    if (!good) {
        return ZOD_MEMTRACK_ERR_FORMAT;
    }

    out->thread = iter->thread;
    out->policy = iter->policy;

    return ZOD_MEMTRACK_OK;
}

#include <string.h>

static zod_memtrack_result reader_fail(zod_memtrack_reader *reader, zod_memtrack_result result) {
    reader->error = result;

    return result;
}

static bool is_known(unsigned type) {
    return (type >= ZOD_MEMTRACK_MSG_HELLO && type <= ZOD_MEMTRACK_MSG_DROP) ||
           type == ZOD_MEMTRACK_MSG_EVENT_PACKED || type == ZOD_MEMTRACK_MSG_POLICY;
}

static void drop_last_message(zod_memtrack_reader *reader) {
    if (reader->last_len == 0) {
        return;
    }

    reader->start += reader->last_len;
    reader->held_bytes -= reader->last_len;
    reader->last_len = 0;

    if (reader->held_bytes == 0) {
        reader->start = 0;
    }
}

static void compact_for(zod_memtrack_reader *reader, size_t want) {
    if (reader->start == 0 || reader->start + want <= reader->storage_cap) {
        return;
    }

    memmove(reader->storage, reader->storage + reader->start, reader->held_bytes);
    reader->start = 0;
}

static zod_memtrack_result reader_fill(zod_memtrack_reader *reader, size_t want) {
    const zod_memtrack_transport_source *source = &reader->source;

    compact_for(reader, want);

    while (reader->held_bytes < want) {
        size_t              end = reader->start + reader->held_bytes;
        size_t              got = 0;
        zod_memtrack_result result =
            source->read(source->ctx, reader->storage + end, reader->storage_cap - end, &got);

        reader->held_bytes += got;

        if (result == ZOD_MEMTRACK_OK) {
            continue;
        }
        if (result == ZOD_MEMTRACK_AGAIN) {
            return ZOD_MEMTRACK_AGAIN;
        }
        if (result == ZOD_MEMTRACK_END) {
            return reader->held_bytes == 0 ? ZOD_MEMTRACK_END : ZOD_MEMTRACK_ERR_TRUNC;
        }

        return ZOD_MEMTRACK_ERR_IO;
    }

    return ZOD_MEMTRACK_OK;
}

static zod_memtrack_result reader_settle(zod_memtrack_reader *reader, zod_memtrack_result result) {
    if (result == ZOD_MEMTRACK_OK || result == ZOD_MEMTRACK_AGAIN) {
        return result;
    }

    return reader_fail(reader, result);
}

zod_memtrack_result zod_memtrack_reader_init(zod_memtrack_reader                 *reader,
                                             const zod_memtrack_transport_source *source,
                                             void *storage, size_t storage_cap) {
    if (!reader || !source || !source->read || !storage ||
        storage_cap < ZOD_MEMTRACK_READER_BUF_MIN) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    memset(reader, 0, sizeof(*reader));
    reader->source      = *source;
    reader->storage     = (unsigned char *)storage;
    reader->storage_cap = storage_cap;
    reader->error       = ZOD_MEMTRACK_OK;

    return ZOD_MEMTRACK_OK;
}

zod_memtrack_result zod_memtrack_next(zod_memtrack_reader *reader, zod_memtrack_msg_type *type,
                                      zod_memtrack_msg *msg) {
    if (!reader || !type || !msg) {
        return ZOD_MEMTRACK_ERR_ARG;
    }
    if (reader->error != ZOD_MEMTRACK_OK) {
        return reader->error;
    }

    drop_last_message(reader);

    for (;;) {
        zod_memtrack_header header;
        zod_memtrack_result result;
        size_t              total;

        result = reader_fill(reader, ZOD_MEMTRACK_HEADER_SIZE);
        if (result != ZOD_MEMTRACK_OK) {
            return reader_settle(reader, result);
        }

        result = zod_memtrack_decode_header(reader->storage + reader->start, reader->held_bytes,
                                            &header);
        if (result != ZOD_MEMTRACK_OK) {
            return reader_fail(reader, ZOD_MEMTRACK_ERR_FORMAT);
        }

        total = ZOD_MEMTRACK_HEADER_SIZE + (size_t)header.length;
        if (total > reader->storage_cap) {
            return reader_fail(reader, ZOD_MEMTRACK_ERR_SPACE);
        }

        result = reader_fill(reader, total);
        if (result == ZOD_MEMTRACK_END) {
            result = ZOD_MEMTRACK_ERR_TRUNC;
        }
        if (result != ZOD_MEMTRACK_OK) {
            return reader_settle(reader, result);
        }

        if (!reader->hello_seen && header.type != ZOD_MEMTRACK_MSG_HELLO) {
            return reader_fail(reader, ZOD_MEMTRACK_ERR_FORMAT);
        }
        if (reader->hello_seen && header.type == ZOD_MEMTRACK_MSG_HELLO) {
            return reader_fail(reader, ZOD_MEMTRACK_ERR_FORMAT);
        }

        reader->last_len = total;

        if (!is_known(header.type)) {
            drop_last_message(reader);
            continue;
        }

        result = zod_memtrack_decode_message(
            (zod_memtrack_msg_type)header.type,
            reader->storage + reader->start + ZOD_MEMTRACK_HEADER_SIZE, header.length, msg);
        if (result != ZOD_MEMTRACK_OK) {
            return reader_fail(reader, ZOD_MEMTRACK_ERR_FORMAT);
        }

        reader->hello_seen = true;
        *type              = (zod_memtrack_msg_type)header.type;
        if (header.type == ZOD_MEMTRACK_MSG_EVENT_PACKED) {
            *type =
                ZOD_MEMTRACK_MSG_EVENT;
        }

        return ZOD_MEMTRACK_OK;
    }
}

#include <string.h>

#define ONE_EVENT (ZOD_MEMTRACK_COUNT_SIZE + ZOD_MEMTRACK_EVENT_SIZE)
#define BODY_MAX                     \
    (ZOD_MEMTRACK_POLICY_HEAD_SIZE + \
     ZOD_MEMTRACK_MAX_TEXT)
#define RECORD_MAX (ZOD_MEMTRACK_HEADER_SIZE + BODY_MAX)

static zod_memtrack_result fail(zod_memtrack_writer *writer, zod_memtrack_result result) {
    if (writer->error == ZOD_MEMTRACK_OK) {
        writer->error = result;
    }

    return writer->error;
}

static zod_memtrack_result try_write(zod_memtrack_writer *writer, const void *bytes, size_t len) {
    const zod_memtrack_transport_sink *sink    = &writer->policy->sink;
    u64                                started = 0;

    for (;;) {
        zod_memtrack_result result = sink->write(sink->ctx, bytes, len);

        if (result != ZOD_MEMTRACK_ERR_SINK ||
            writer->policy->overflow != ZOD_MEMTRACK_OVERFLOW_BLOCK) {
            return result;
        }

        if (writer->policy->max_block_ns != ZOD_MEMTRACK_NEVER) {
            started = started ? started : zod_time_ticks_ns();
            if (zod_time_ticks_ns() - started >= writer->policy->max_block_ns) {
                return result;
            }
        }
        if (sink->wait) {
            sink->wait(sink->ctx);
        }
    }
}

static void pay_loss(zod_memtrack_writer *writer) {
    unsigned char       record[ZOD_MEMTRACK_HEADER_SIZE + 20u];
    zod_memtrack_msg    msg;
    zod_memtrack_header header;
    size_t              body = 0;
    zod_memtrack_result result;

    if (writer->lost_events == 0) {
        return;
    }

    msg.drop.thread  = ZOD_MEMTRACK_DROP_ALL_THREADS;
    msg.drop.count   = writer->lost_events;
    msg.drop.time_ns = writer->lost_first_ns;
    zod_memtrack_encode_message(ZOD_MEMTRACK_MSG_DROP, &msg, record + ZOD_MEMTRACK_HEADER_SIZE,
                                sizeof(record) - ZOD_MEMTRACK_HEADER_SIZE, &body);

    header.type   = ZOD_MEMTRACK_MSG_DROP;
    header.flags  = 0;
    header.length = (u32)body;
    zod_memtrack_encode_header(&header, record, ZOD_MEMTRACK_HEADER_SIZE);

    result = try_write(writer, record, ZOD_MEMTRACK_HEADER_SIZE + body);
    if (result == ZOD_MEMTRACK_OK) {
        writer->lost_events = 0;
        return;
    }
    if (result != ZOD_MEMTRACK_ERR_SINK) {
        fail(writer, result);
    }
}

static zod_memtrack_result deliver(zod_memtrack_writer *writer, const void *bytes, size_t len,
                                   u32 events, u64 first_ns) {
    zod_memtrack_result result;

    pay_loss(writer);
    if (writer->error != ZOD_MEMTRACK_OK) {
        return writer->error;
    }

    result = try_write(writer, bytes, len);
    if (result == ZOD_MEMTRACK_OK) {
        return ZOD_MEMTRACK_OK;
    }
    if (result != ZOD_MEMTRACK_ERR_SINK) {
        return fail(writer, result);
    }

    if (writer->policy->overflow == ZOD_MEMTRACK_OVERFLOW_FAIL) {
        return fail(writer, result);
    }
    if (events == 0) {
        return result;
    }

    if (writer->lost_events == 0) {
        writer->lost_first_ns = first_ns;
    }
    writer->lost_events += events;

    return ZOD_MEMTRACK_OK;
}

static int is_packed(const zod_memtrack_writer *writer) {
    return writer->policy->event_format == ZOD_MEMTRACK_FORMAT_PACKED;
}

static size_t body_bytes(const zod_memtrack_writer *writer) {
    if (is_packed(writer)) {
        return writer->pending_bytes;
    }

    return ZOD_MEMTRACK_COUNT_SIZE + (size_t)writer->pending_events * ZOD_MEMTRACK_EVENT_SIZE;
}

static zod_memtrack_result flush_events(zod_memtrack_writer *writer) {
    zod_memtrack_header header;
    zod_bytes_writer    count_field;
    u32                 events = writer->pending_events;

    if (events == 0) {
        return writer->error;
    }

    header.type   = is_packed(writer) ? ZOD_MEMTRACK_MSG_EVENT_PACKED : ZOD_MEMTRACK_MSG_EVENT;
    header.flags  = 0;
    header.length = (u32)body_bytes(writer);
    zod_memtrack_encode_header(&header, writer->scratch, ZOD_MEMTRACK_HEADER_SIZE);

    count_field =
        zod_bytes_writer_of(writer->scratch + ZOD_MEMTRACK_HEADER_SIZE, ZOD_MEMTRACK_COUNT_SIZE);
    zod_bytes_put_u32(&count_field, events);

    writer->pending_events = 0;

    return deliver(writer, writer->scratch, ZOD_MEMTRACK_HEADER_SIZE + header.length, events,
                   writer->oldest_pending_ns);
}

static void append_packed(zod_memtrack_writer *writer, const zod_mem_event *event) {
    unsigned char *body = writer->scratch + ZOD_MEMTRACK_HEADER_SIZE;

    if (writer->pending_events == 0) {
        zod_bytes_writer base =
            zod_bytes_writer_of(body + ZOD_MEMTRACK_COUNT_SIZE, ZOD_MEMTRACK_PACKED_BASE_SIZE);

        zod_bytes_put_u64(&base, event->time_ns);
        memset(&writer->packed_state, 0, sizeof(writer->packed_state));
        writer->packed_state.time_ns = event->time_ns;
        writer->pending_bytes        = ZOD_MEMTRACK_PACKED_HEAD_SIZE;
        writer->oldest_pending_ns    = event->time_ns;
    }

    writer->pending_bytes +=
        zod_memtrack_packed_append(body + writer->pending_bytes, &writer->packed_state, event);
    writer->pending_events++;
}

static void append_event(zod_memtrack_writer *writer, const zod_mem_event *event) {
    unsigned char one_event[ONE_EVENT];

    if (is_packed(writer)) {
        append_packed(writer, event);
        return;
    }

    zod_memtrack_msg msg;
    size_t           encoded = 0;

    msg.wbatch.events        = event;
    msg.wbatch.count         = 1;
    zod_memtrack_encode_message(ZOD_MEMTRACK_MSG_EVENT, &msg, one_event, sizeof(one_event),
                                &encoded);

    memcpy(writer->scratch + ZOD_MEMTRACK_EVENT_OFFSET +
               (size_t)writer->pending_events * ZOD_MEMTRACK_EVENT_SIZE,
           one_event + ZOD_MEMTRACK_COUNT_SIZE, ZOD_MEMTRACK_EVENT_SIZE);

    if (writer->pending_events == 0) {
        writer->oldest_pending_ns = event->time_ns;
    }
    writer->pending_events++;
}

static zod_memtrack_result send_control(zod_memtrack_writer *writer, zod_memtrack_msg_type type,
                                        const zod_memtrack_msg *msg) {
    unsigned char       record[RECORD_MAX];
    zod_memtrack_header header;
    size_t              body = 0;
    zod_memtrack_result result;

    if (!writer) {
        return ZOD_MEMTRACK_ERR_ARG;
    }
    if (writer->error != ZOD_MEMTRACK_OK) {
        return writer->error;
    }

    result = zod_memtrack_encode_message(type, msg, record + ZOD_MEMTRACK_HEADER_SIZE,
                                         sizeof(record) - ZOD_MEMTRACK_HEADER_SIZE, &body);
    if (result != ZOD_MEMTRACK_OK) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    if (flush_events(writer) != ZOD_MEMTRACK_OK) {
        return writer->error;
    }

    header.type   = (u8)type;
    header.flags  = 0;
    header.length = (u32)body;
    zod_memtrack_encode_header(&header, record, ZOD_MEMTRACK_HEADER_SIZE);

    return deliver(writer, record, ZOD_MEMTRACK_HEADER_SIZE + body, 0, 0);
}

static size_t text_length(const char *text) {
    size_t length = 0;

    while (length <= ZOD_MEMTRACK_MAX_TEXT && text[length] != '\0') {
        length++;
    }

    return length;
}

static zod_memtrack_result send_text(zod_memtrack_writer *writer, zod_memtrack_msg_type type,
                                     u32 id, const char *text) {
    zod_memtrack_msg msg;

    if (!text) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    msg.text.id     = id;
    msg.text.text   = text;
    msg.text.length = text_length(text);

    return send_control(writer, type, &msg);
}

zod_memtrack_result zod_memtrack_write_hello(zod_memtrack_writer *writer, u64 ticks_base,
                                             u64 utc_base_ns) {
    zod_memtrack_msg msg;

    msg.hello.version     = ZOD_MEMTRACK_VERSION;
    msg.hello.byte_order  = ZOD_MEMTRACK_LITTLE;
    msg.hello.event_size  = ZOD_MEMTRACK_EVENT_SIZE;
    msg.hello.ticks_base  = ticks_base;
    msg.hello.utc_base_ns = utc_base_ns;

    return send_control(writer, ZOD_MEMTRACK_MSG_HELLO, &msg);
}

zod_memtrack_result zod_memtrack_write_file_name(zod_memtrack_writer *writer, u32 id,
                                                 const char *text) {
    return send_text(writer, ZOD_MEMTRACK_MSG_FILE_NAME, id, text);
}

zod_memtrack_result zod_memtrack_write_tag(zod_memtrack_writer *writer, u8 id, const char *text) {
    return send_text(writer, ZOD_MEMTRACK_MSG_TAG, id, text);
}

zod_memtrack_result zod_memtrack_write_thread(zod_memtrack_writer *writer, u32 index,
                                              const char *text) {
    return send_text(writer, ZOD_MEMTRACK_MSG_THREAD, index, text);
}

zod_memtrack_result zod_memtrack_write_policy(zod_memtrack_writer *writer, u32 id, u8 kind,
                                              const char *text) {
    zod_memtrack_msg message;

    if (!text) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    message.policy.id     = id;
    message.policy.kind   = kind;
    message.policy.text   = text;
    message.policy.length = text_length(text);

    return send_control(writer, ZOD_MEMTRACK_MSG_POLICY, &message);
}

zod_memtrack_result zod_memtrack_write_drop(zod_memtrack_writer *writer, u32 thread, u64 count,
                                            u64 time_ns) {
    zod_memtrack_msg msg;

    msg.drop.thread  = thread;
    msg.drop.count   = count;
    msg.drop.time_ns = time_ns;

    return send_control(writer, ZOD_MEMTRACK_MSG_DROP, &msg);
}

static int scratch_fits(const zod_memtrack_writer_policy *policy, size_t scratch_cap) {
    u32 max_events = policy->flush.max_events;

    if (policy->event_format == ZOD_MEMTRACK_FORMAT_WIDE) {
        return scratch_cap >= ZOD_MEMTRACK_SCRATCH_SIZE(max_events);
    }
    if (policy->event_format != ZOD_MEMTRACK_FORMAT_PACKED) {
        return 0;
    }

    return ZOD_MEMTRACK_PACKED_SCRATCH_SIZE(max_events) - ZOD_MEMTRACK_HEADER_SIZE <=
               ZOD_MEMTRACK_MAX_PAYLOAD &&
           scratch_cap >= ZOD_MEMTRACK_PACKED_SCRATCH_SIZE(max_events);
}

zod_memtrack_result zod_memtrack_writer_init(zod_memtrack_writer              *writer,
                                             const zod_memtrack_writer_policy *policy,
                                             void *scratch, size_t scratch_cap) {
    if (!writer || !policy || !scratch || !policy->sink.write) {
        return ZOD_MEMTRACK_ERR_ARG;
    }
    if (policy->flush.max_events == 0 || policy->flush.max_events > ZOD_MEMTRACK_MAX_BATCH) {
        return ZOD_MEMTRACK_ERR_ARG;
    }
    if (!scratch_fits(policy, scratch_cap)) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    memset(writer, 0, sizeof(*writer));
    writer->policy      = policy;
    writer->scratch     = (unsigned char *)scratch;
    writer->scratch_cap = scratch_cap;
    writer->error       = ZOD_MEMTRACK_OK;

    return ZOD_MEMTRACK_OK;
}

zod_memtrack_result zod_memtrack_write_events(zod_memtrack_writer *writer,
                                              const zod_mem_event *events, u32 count) {
    const zod_memtrack_flush_rule *rule;

    if (!writer || (count > 0 && !events)) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    rule = &writer->policy->flush;

    for (u32 i = 0; is_packed(writer) && i < count; i++) {
        if (events[i].op > ZOD_MEMTRACK_PACKED_MAX_OP) {
            return ZOD_MEMTRACK_ERR_ARG;
        }
    }

    for (u32 i = 0; i < count; i++) {
        if (writer->error != ZOD_MEMTRACK_OK) {
            return writer->error;
        }

        append_event(writer, &events[i]);

        if (writer->pending_events >= rule->max_events || body_bytes(writer) >= rule->max_bytes) {
            flush_events(writer);
        }
    }

    return writer->error;
}

zod_memtrack_result zod_memtrack_tick(zod_memtrack_writer *writer, u64 now_ns) {
    u64 age;

    if (!writer) {
        return ZOD_MEMTRACK_ERR_ARG;
    }
    if (writer->error != ZOD_MEMTRACK_OK || writer->pending_events == 0) {
        return writer->error;
    }

    age = now_ns > writer->oldest_pending_ns ? now_ns - writer->oldest_pending_ns : 0;
    if (age >= writer->policy->flush.max_latency_ns) {
        flush_events(writer);
    }

    return writer->error;
}

zod_memtrack_result zod_memtrack_flush(zod_memtrack_writer *writer) {
    const zod_memtrack_transport_sink *sink;
    zod_memtrack_result                result;

    if (!writer) {
        return ZOD_MEMTRACK_ERR_ARG;
    }
    if (writer->error != ZOD_MEMTRACK_OK) {
        return writer->error;
    }

    flush_events(writer);
    pay_loss(writer);
    if (writer->error != ZOD_MEMTRACK_OK) {
        return writer->error;
    }

    sink = &writer->policy->sink;
    if (sink->flush) {
        result = sink->flush(sink->ctx);
        if (result != ZOD_MEMTRACK_OK) {
            return fail(writer, result);
        }
    }

    return writer->error;
}

zod_memtrack_result zod_memtrack_writer_error(const zod_memtrack_writer *writer) {
    return writer ? writer->error : ZOD_MEMTRACK_ERR_ARG;
}

u64 zod_memtrack_writer_lost(const zod_memtrack_writer *writer) {
    return writer ? writer->lost_events : 0;
}

static zod_memtrack_result file_write(void *ctx, const void *bytes, size_t len) {
    zod_file *log_file = (zod_file *)ctx;

    if (len == 0) {
        return ZOD_MEMTRACK_OK;
    }
    if (!bytes) {
        return ZOD_MEMTRACK_ERR_ARG;
    }
    if (zod_file_write(log_file, bytes, len) != ZOD_FILE_OK) {
        return ZOD_MEMTRACK_ERR_IO;
    }

    return ZOD_MEMTRACK_OK;
}

static zod_memtrack_result file_flush(void *ctx) {
    zod_file *log_file = (zod_file *)ctx;

    if (zod_file_flush(log_file) != ZOD_FILE_OK) {
        return ZOD_MEMTRACK_ERR_IO;
    }

    return ZOD_MEMTRACK_OK;
}

static zod_memtrack_result file_read(void *ctx, void *buf, size_t want, size_t *got) {
    zod_file *log_file = (zod_file *)ctx;
    size_t    read_len = 0;

    if (!got) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    *got = 0;

    if (want == 0) {
        return ZOD_MEMTRACK_OK;
    }
    if (!buf) {
        return ZOD_MEMTRACK_ERR_ARG;
    }
    if (zod_file_read(log_file, buf, want, &read_len) != ZOD_FILE_OK) {
        return ZOD_MEMTRACK_ERR_IO;
    }
    if (read_len == 0) {
        return ZOD_MEMTRACK_END;
    }

    *got = read_len;

    return ZOD_MEMTRACK_OK;
}

zod_memtrack_transport_sink zod_memtrack_sink_to_file(zod_file *log_file) {
    zod_memtrack_transport_sink sink;

    sink.write = log_file ? file_write : NULL;
    sink.flush = log_file ? file_flush : NULL;
    sink.wait  = NULL;
    sink.ctx   = log_file;

    return sink;
}

zod_memtrack_transport_source zod_memtrack_source_from_file(zod_file *log_file) {
    zod_memtrack_transport_source source;

    source.read = log_file ? file_read : NULL;
    source.ctx  = log_file;

    return source;
}

static zod_memtrack_result mem_write(void *ctx, const void *bytes, size_t len) {
    zod_bytes_writer *writer = (zod_bytes_writer *)ctx;

    if (len == 0) {
        return ZOD_MEMTRACK_OK;
    }
    if (!bytes) {
        return ZOD_MEMTRACK_ERR_ARG;
    }
    if (writer->overflow) {
        return ZOD_MEMTRACK_ERR_SINK;
    }
    if (len > writer->cap - writer->len) {
        return ZOD_MEMTRACK_ERR_SINK;
    }

    zod_bytes_put_bytes(writer, bytes, len);

    return ZOD_MEMTRACK_OK;
}

static zod_memtrack_result mem_flush(void *ctx) {
    (void)ctx;

    return ZOD_MEMTRACK_OK;
}

static zod_memtrack_result mem_read(void *ctx, void *buf, size_t want, size_t *got) {
    zod_bytes_reader *reader = (zod_bytes_reader *)ctx;
    size_t            left;
    size_t            chunk_len;

    if (!got) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    *got = 0;

    if (want == 0) {
        return ZOD_MEMTRACK_OK;
    }
    if (!buf) {
        return ZOD_MEMTRACK_ERR_ARG;
    }
    if (reader->underflow) {
        return ZOD_MEMTRACK_ERR_IO;
    }

    left = reader->len - reader->pos;
    if (left == 0) {
        return ZOD_MEMTRACK_END;
    }

    chunk_len = want < left ? want : left;
    zod_bytes_get_bytes(reader, buf, chunk_len);
    *got = chunk_len;

    return ZOD_MEMTRACK_OK;
}

zod_memtrack_transport_sink zod_memtrack_sink_to_ram(zod_bytes_writer *log_writer) {
    zod_memtrack_transport_sink sink;

    sink.write = log_writer ? mem_write : NULL;
    sink.flush = log_writer ? mem_flush : NULL;
    sink.wait  = NULL;
    sink.ctx   = log_writer;

    return sink;
}

zod_memtrack_transport_source zod_memtrack_source_from_ram(zod_bytes_reader *log_reader) {
    zod_memtrack_transport_source source;

    source.read = log_reader ? mem_read : NULL;
    source.ctx  = log_reader;

    return source;
}

#include <string.h>

#define WAIT_SLEEP_MS 1u

static int is_tcp(const zod_memtrack_socket *state) {
    return state->kind == ZOD_MEMTRACK_SOCKET_TCP;
}

static size_t tail_length(const zod_memtrack_socket *state) {
    return state->staging_end - state->staging_start;
}

static zod_memtrack_result map_net_error(zod_net_result result) {
    return result == ZOD_NET_ERR_ARG ? ZOD_MEMTRACK_ERR_ARG : ZOD_MEMTRACK_ERR_IO;
}

static zod_memtrack_result drain_tail(zod_memtrack_socket *state) {
    while (tail_length(state) > 0) {
        size_t         sent   = 0;
        zod_net_result result = zod_net_send(state->socket, state->staging + state->staging_start,
                                             tail_length(state), &sent);

        if (result == ZOD_NET_AGAIN) {
            return ZOD_MEMTRACK_OK;
        }
        if (result != ZOD_NET_OK) {
            return map_net_error(result);
        }
        if (sent == 0) {
            return ZOD_MEMTRACK_OK;
        }

        state->staging_start += sent;
    }

    state->staging_start = 0;
    state->staging_end   = 0;
    return ZOD_MEMTRACK_OK;
}

static zod_memtrack_result tcp_write(zod_memtrack_socket *state, const void *bytes, size_t length) {
    zod_memtrack_result drained;
    zod_net_result      result;
    size_t              sent = 0;

    if (length > state->max_write) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    drained = drain_tail(state);
    if (drained != ZOD_MEMTRACK_OK) {
        return drained;
    }
    if (tail_length(state) > 0) {
        return ZOD_MEMTRACK_ERR_SINK;
    }

    result = zod_net_send(state->socket, bytes, length, &sent);
    if (result == ZOD_NET_AGAIN || (result == ZOD_NET_OK && sent == 0)) {
        return ZOD_MEMTRACK_ERR_SINK;
    }
    if (result != ZOD_NET_OK) {
        return map_net_error(result);
    }
    if (sent == length) {
        return ZOD_MEMTRACK_OK;
    }

    memcpy(state->staging, (const unsigned char *)bytes + sent, length - sent);
    state->staging_start = 0;
    state->staging_end   = length - sent;
    return ZOD_MEMTRACK_OK;
}

static zod_memtrack_result udp_write(zod_memtrack_socket *state, const void *bytes, size_t length) {
    zod_net_result result;

    if (length > state->max_write || state->peer == NULL) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    result = zod_net_sendto(state->socket, state->peer, bytes, length);
    if (result == ZOD_NET_OK) {
        return ZOD_MEMTRACK_OK;
    }

    return result == ZOD_NET_AGAIN ? ZOD_MEMTRACK_ERR_SINK : map_net_error(result);
}

static zod_memtrack_result socket_write(void *ctx, const void *bytes, size_t length) {
    zod_memtrack_socket *state = (zod_memtrack_socket *)ctx;

    if (length == 0) {
        return ZOD_MEMTRACK_OK;
    }
    if (bytes == NULL) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    return is_tcp(state) ? tcp_write(state, bytes, length) : udp_write(state, bytes, length);
}

static zod_memtrack_result socket_flush(void *ctx) {
    zod_memtrack_socket *state = (zod_memtrack_socket *)ctx;

    return is_tcp(state) ? drain_tail(state) : ZOD_MEMTRACK_OK;
}

static void socket_wait(void *ctx) {
    (void)ctx;
    zod_thread_sleep_ms(WAIT_SLEEP_MS);
}

static zod_memtrack_result tcp_read(zod_memtrack_socket *state, void *buffer, size_t want,
                                    size_t *got) {
    zod_net_result result = zod_net_recv(state->socket, buffer, want, got);

    if (result == ZOD_NET_OK) {
        return ZOD_MEMTRACK_OK;
    }
    if (result == ZOD_NET_AGAIN) {
        return ZOD_MEMTRACK_AGAIN;
    }

    return result == ZOD_NET_CLOSED ? ZOD_MEMTRACK_END : ZOD_MEMTRACK_ERR_IO;
}

static zod_memtrack_result udp_read(zod_memtrack_socket *state, void *buffer, size_t want,
                                    size_t *got) {
    size_t count = 0;

    if (tail_length(state) == 0) {
        zod_net_result result =
            zod_net_recvfrom(state->socket, state->staging, state->staging_capacity, &count, NULL);

        if (result == ZOD_NET_AGAIN || (result == ZOD_NET_OK && count == 0)) {
            return ZOD_MEMTRACK_AGAIN;
        }
        if (result != ZOD_NET_OK) {
            return ZOD_MEMTRACK_ERR_IO;
        }

        state->staging_start = 0;
        state->staging_end   = count;
    }

    count = tail_length(state) < want ? tail_length(state) : want;
    memcpy(buffer, state->staging + state->staging_start, count);
    state->staging_start += count;
    *got = count;

    return ZOD_MEMTRACK_OK;
}

static zod_memtrack_result socket_read(void *ctx, void *buffer, size_t want, size_t *got) {
    zod_memtrack_socket *state = (zod_memtrack_socket *)ctx;

    if (got == NULL) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    *got = 0;

    if (want == 0) {
        return ZOD_MEMTRACK_OK;
    }
    if (buffer == NULL) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    return is_tcp(state) ? tcp_read(state, buffer, want, got) : udp_read(state, buffer, want, got);
}

zod_memtrack_result zod_memtrack_socket_init(zod_memtrack_socket           *state,
                                             const zod_memtrack_socket_cfg *cfg) {
    zod_net_policy   policy;
    zod_net_protocol wanted;
    size_t           max_write;

    if (state == NULL || cfg == NULL || cfg->socket == NULL) {
        return ZOD_MEMTRACK_ERR_ARG;
    }
    if (zod_net_policy_of(cfg->socket, &policy) != ZOD_NET_OK) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    wanted = cfg->kind == ZOD_MEMTRACK_SOCKET_TCP ? ZOD_NET_TCP : ZOD_NET_UDP;
    if (policy.type != wanted || (cfg->staging == NULL && cfg->staging_capacity > 0)) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    if (wanted == ZOD_NET_TCP) {
        max_write = cfg->staging == NULL ? 0 : cfg->staging_capacity;
    } else {
        max_write = policy.protocol.udp.max_payload;
        if (cfg->staging == NULL || cfg->staging_capacity < max_write) {
            return ZOD_MEMTRACK_ERR_ARG;
        }
    }

    memset(state, 0, sizeof(*state));
    state->kind             = cfg->kind;
    state->socket           = cfg->socket;
    state->peer             = cfg->peer;
    state->staging          = (unsigned char *)cfg->staging;
    state->staging_capacity = cfg->staging_capacity;
    state->max_write        = max_write;

    return ZOD_MEMTRACK_OK;
}

zod_memtrack_transport_sink zod_memtrack_sink_to_socket(zod_memtrack_socket *state) {
    zod_memtrack_transport_sink sink;

    sink.write = state ? socket_write : NULL;
    sink.flush = state ? socket_flush : NULL;
    sink.wait  = (state && is_tcp(state)) ? socket_wait : NULL;
    sink.ctx   = state;

    return sink;
}

zod_memtrack_transport_source zod_memtrack_source_from_socket(zod_memtrack_socket *state) {
    zod_memtrack_transport_source source;

    source.read = state ? socket_read : NULL;
    source.ctx  = state;

    return source;
}

size_t zod_memtrack_socket_max_write(const zod_memtrack_socket *state) {
    return state ? state->max_write : 0;
}

size_t zod_memtrack_socket_pending(const zod_memtrack_socket *state) {
    return (state && is_tcp(state)) ? tail_length(state) : 0;
}

static zod_memtrack_result tee_write(void *ctx, const void *bytes, size_t len) {
    zod_memtrack_tee *tee = (zod_memtrack_tee *)ctx;

    for (unsigned int i = 0; i < tee->count; i++) {
        zod_memtrack_transport_sink *sink   = &tee->sinks[i];
        zod_memtrack_result          result = sink->write(sink->ctx, bytes, len);

        if (result == ZOD_MEMTRACK_OK) {
            continue;
        }
        if (result == ZOD_MEMTRACK_ERR_SINK && i > 0) {
            return ZOD_MEMTRACK_ERR_IO;
        }

        return result;
    }

    return ZOD_MEMTRACK_OK;
}

static zod_memtrack_result tee_flush(void *ctx) {
    zod_memtrack_tee   *tee   = (zod_memtrack_tee *)ctx;
    zod_memtrack_result first = ZOD_MEMTRACK_OK;

    for (unsigned int i = 0; i < tee->count; i++) {
        zod_memtrack_transport_sink *sink   = &tee->sinks[i];
        zod_memtrack_result          result = ZOD_MEMTRACK_OK;

        if (sink->flush) {
            result = sink->flush(sink->ctx);
        }
        if (result != ZOD_MEMTRACK_OK && first == ZOD_MEMTRACK_OK) {
            first = result;
        }
    }

    return first;
}

static void tee_wait(void *ctx) {
    zod_memtrack_tee *tee = (zod_memtrack_tee *)ctx;

    tee->sinks[0].wait(tee->sinks[0].ctx);
}

static bool tee_is_usable(const zod_memtrack_tee *tee, const zod_memtrack_transport_sink *sinks,
                          unsigned int count) {
    if (!tee || !sinks || count == 0 || count > ZOD_MEMTRACK_TEE_MAX) {
        return false;
    }

    for (unsigned int i = 0; i < count; i++) {
        if (!sinks[i].write) {
            return false;
        }
    }

    return true;
}

zod_memtrack_transport_sink zod_memtrack_sink_tee(zod_memtrack_tee                  *tee,
                                                  const zod_memtrack_transport_sink *sinks,
                                                  unsigned int                       count) {
    zod_memtrack_transport_sink sink = { NULL, NULL, NULL, NULL };

    if (!tee_is_usable(tee, sinks, count)) {
        return sink;
    }

    for (unsigned int i = 0; i < count; i++) {
        tee->sinks[i] = sinks[i];
    }
    tee->count = count;

    sink.write = tee_write;
    sink.flush = tee_flush;
    sink.wait  = sinks[0].wait ? tee_wait : NULL;
    sink.ctx   = tee;

    return sink;
}

#if ZOD_MEM_HOOKS

enum {
    TRACKING_IDLE,
    TRACKING_STARTING,
    TRACKING_READY,
    TRACKING_STOPPING,
};

static zod_atomic_u32 g_tracking_state;

static bool state_move(unsigned int from, unsigned int to) {
    unsigned int expected = from;

    return zod_atomic_u32_cas_acquire_release(&g_tracking_state, &expected, to);
}

static void state_set(unsigned int state) {
    zod_atomic_u32_store_release(&g_tracking_state, state);
}

bool memtrack_tracking_ready(void) {
    return zod_atomic_u32_load_acquire(&g_tracking_state) == TRACKING_READY;
}

static int ring_events_ok(unsigned int ring_events) {
    return zod_spsc_ring_buffer_pow2_(ring_events) && ring_events <= ZOD_SPSC_RING_BUFFER_MAX_CAP;
}

zod_memtrack_result zod_memtrack_start(const zod_memtrack_cfg *cfg) {
    unsigned int ring_events = cfg ? cfg->ring_events : 0;

    if (!state_move(TRACKING_IDLE, TRACKING_STARTING)) {
        return ZOD_MEMTRACK_ERR_STATE;
    }
    if (ring_events == 0) {
        ring_events = ZOD_MEMTRACK_RING_EVENTS;
    }
    if (!ring_events_ok(ring_events)) {
        state_set(TRACKING_IDLE);

        return ZOD_MEMTRACK_ERR_ARG;
    }

    memtrack_registry_reset(ring_events);
    memtrack_hooks_filter_set(cfg ? cfg->min_size : 0, cfg ? cfg->sample_every : 0);
    if (!memtrack_hooks_attach()) {
        state_set(TRACKING_IDLE);

        return ZOD_MEMTRACK_ERR_SYS;
    }

    state_set(TRACKING_READY);

    return ZOD_MEMTRACK_OK;
}

zod_memtrack_result zod_memtrack_stop(void) {
    zod_memtrack_result closed = ZOD_MEMTRACK_OK;

    if (!state_move(TRACKING_READY, TRACKING_STOPPING)) {
        return ZOD_MEMTRACK_OK;
    }

    memtrack_hooks_detach();
    closed = memtrack_targets_shutdown();
    state_set(TRACKING_IDLE);

    return closed;
}

zod_memtrack_result zod_memtrack_pump(unsigned long long now_ns) {
    if (!memtrack_tracking_ready()) {
        return ZOD_MEMTRACK_ERR_STATE;
    }

    return memtrack_targets_pump(now_ns);
}

unsigned int zod_memtrack_drain(zod_memtrack_consume_fn fn, void *ctx) {
    if (memtrack_targets_count() > 0) {
        return 0;
    }

    return memtrack_registry_drain(fn, ctx);
}

void zod_memtrack_thread_name(const char *name) {
    if (!memtrack_tracking_ready() || !name) {
        return;
    }

    memtrack_registry_thread_name_set(name);
}

zod_memtrack_stats zod_memtrack_stats_get(void) {
    zod_memtrack_stats stats = memtrack_registry_stats();

    stats.unnamed_files      = memtrack_targets_unnamed_files();

    return stats;
}

#else

zod_memtrack_result zod_memtrack_start(const zod_memtrack_cfg *cfg) {
    (void)cfg;

    return ZOD_MEMTRACK_ERR_MODE;
}

zod_memtrack_result zod_memtrack_stop(void) { return ZOD_MEMTRACK_OK; }

zod_memtrack_result zod_memtrack_pump(unsigned long long now_ns) {
    (void)now_ns;

    return ZOD_MEMTRACK_ERR_STATE;
}

unsigned int zod_memtrack_drain(zod_memtrack_consume_fn fn, void *ctx) {
    (void)fn;
    (void)ctx;

    return 0;
}

void zod_memtrack_thread_name(const char *name) { (void)name; }

zod_memtrack_stats zod_memtrack_stats_get(void) {
    zod_memtrack_stats stats = { 0 };

    return stats;
}

#endif
#include <string.h>

#ifndef ZOD_MEMTRACK_BUILDER_INTERNAL_H
#define ZOD_MEMTRACK_BUILDER_INTERNAL_H

ZOD_INTERNAL void memtrack_builder_out_defaults(zod_memtrack_out_cfg *out,
                                                zod_memtrack_overflow overflow);

ZOD_INTERNAL zod_memtrack_result memtrack_builder_out_check(const zod_memtrack_out_cfg *out);

ZOD_INTERNAL zod_memtrack_writer_policy memtrack_builder_policy(const zod_memtrack_out_cfg *out,
                                                                zod_memtrack_transport_sink sink);

ZOD_INTERNAL zod_memtrack_result memtrack_builder_gate(const zod_memtrack_target *target);

ZOD_INTERNAL zod_memtrack_output_state memtrack_builder_state_of(const zod_memtrack_target *target);

ZOD_INTERNAL void memtrack_builder_warn_unbounded(const char                 *kind,
                                                  const zod_memtrack_out_cfg *out);

#endif

#if ZOD_MEM_HOOKS
#endif

typedef char
    builder_scratch_holds_stream[ZOD_MEMTRACK_STREAM_EVENTS <= ZOD_MEMTRACK_BATCH_EVENTS ? 1 : -1];

void memtrack_builder_out_defaults(zod_memtrack_out_cfg *out, zod_memtrack_overflow overflow) {
    out->mode         = ZOD_MEMTRACK_MODE_FRAME;
    out->format       = ZOD_MEMTRACK_FORMAT_WIDE;
    out->overflow     = overflow;
    out->max_block_ns = ZOD_MEMTRACK_NEVER;
}

zod_memtrack_result memtrack_builder_out_check(const zod_memtrack_out_cfg *out) {
    if (out->mode != ZOD_MEMTRACK_MODE_FRAME && out->mode != ZOD_MEMTRACK_MODE_LIVE) {
        return ZOD_MEMTRACK_ERR_ARG;
    }
    if (out->format != ZOD_MEMTRACK_FORMAT_WIDE && out->format != ZOD_MEMTRACK_FORMAT_PACKED) {
        return ZOD_MEMTRACK_ERR_ARG;
    }
    if (out->overflow != ZOD_MEMTRACK_OVERFLOW_DROP &&
        out->overflow != ZOD_MEMTRACK_OVERFLOW_BLOCK &&
        out->overflow != ZOD_MEMTRACK_OVERFLOW_FAIL) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    return ZOD_MEMTRACK_OK;
}

void memtrack_builder_warn_unbounded(const char *kind, const zod_memtrack_out_cfg *out) {
    if (out->overflow != ZOD_MEMTRACK_OVERFLOW_BLOCK || out->max_block_ns != ZOD_MEMTRACK_NEVER) {
        return;
    }

    ZOD_LOG_WARN("memtrack",
                 "%s target blocks without limit: if its sink stays full, pump freezes. Set "
                 "max_block_ns, or use overflow DROP.",
                 kind);
}

zod_memtrack_writer_policy memtrack_builder_policy(const zod_memtrack_out_cfg *out,
                                                   zod_memtrack_transport_sink sink) {
    zod_memtrack_writer_policy policy = out->mode == ZOD_MEMTRACK_MODE_FRAME
                                            ? zod_memtrack_writer_batch(sink)
                                            : zod_memtrack_writer_stream(sink);

    policy.event_format               = out->format;
    policy.overflow                   = out->overflow;
    policy.max_block_ns               = out->max_block_ns;

    return policy;
}

#if ZOD_MEM_HOOKS

zod_memtrack_result memtrack_builder_gate(const zod_memtrack_target *target) {
    if (!memtrack_tracking_ready() || memtrack_targets_contains(target)) {
        return ZOD_MEMTRACK_ERR_STATE;
    }

    return memtrack_targets_full() ? ZOD_MEMTRACK_ERR_SPACE : ZOD_MEMTRACK_OK;
}

zod_memtrack_output_state memtrack_builder_state_of(const zod_memtrack_target *target) {
    zod_memtrack_target_state state = zod_memtrack_target_state_of(target);

    if (state == ZOD_MEMTRACK_TARGET_OPEN) {
        return ZOD_MEMTRACK_OUTPUT_OPEN;
    }

    return state == ZOD_MEMTRACK_TARGET_FAILED ? ZOD_MEMTRACK_OUTPUT_FAILED
                                               : ZOD_MEMTRACK_OUTPUT_CLOSED;
}

#else

zod_memtrack_result memtrack_builder_gate(const zod_memtrack_target *target) {
    (void)target;

    return ZOD_MEMTRACK_ERR_MODE;
}

zod_memtrack_output_state memtrack_builder_state_of(const zod_memtrack_target *target) {
    (void)target;

    return ZOD_MEMTRACK_OUTPUT_CLOSED;
}

#endif

static zod_memtrack_result target_open_with(zod_memtrack_target              *target,
                                            const zod_memtrack_writer_policy *policy,
                                            unsigned char *scratch, size_t  scratch_cap,
                                            void (*on_close)(void *), void *on_close_ctx) {
    zod_memtrack_target_cfg cfg = { 0 };

    cfg.policy                  = policy;
    cfg.scratch                 = scratch;
    cfg.scratch_cap             = scratch_cap;
    cfg.on_close                = on_close;
    cfg.on_close_ctx            = on_close_ctx;

    return zod_memtrack_target_open(target, &cfg);
}

zod_memtrack_result zod_memtrack_builder_file(zod_memtrack_file_target *target, const char *path) {
    if (!target) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    memset(target, 0, sizeof(*target));
    memtrack_builder_out_defaults(&target->out, ZOD_MEMTRACK_OVERFLOW_BLOCK);
    target->path      = path;
    target->file_mode = ZOD_FILE_WRITE;

    return ZOD_MEMTRACK_OK;
}

static void file_released(void *ctx) { zod_file_close(&((zod_memtrack_file_target *)ctx)->file); }

static zod_memtrack_result file_check(const zod_memtrack_file_target *target) {
    if (!target->path || !target->path[0]) {
        return ZOD_MEMTRACK_ERR_ARG;
    }
    if (target->file_mode != ZOD_FILE_WRITE && target->file_mode != ZOD_FILE_APPEND) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    return memtrack_builder_out_check(&target->out);
}

zod_memtrack_result zod_memtrack_file_open(zod_memtrack_file_target *target) {
    zod_memtrack_result result;

    if (!target) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    result = file_check(target);
    if (result != ZOD_MEMTRACK_OK) {
        return result;
    }

    result = memtrack_builder_gate(&target->target);
    if (result != ZOD_MEMTRACK_OK) {
        return result;
    }
    if (zod_file_open(&target->file, target->path, target->file_mode) != ZOD_FILE_OK) {
        return ZOD_MEMTRACK_ERR_IO;
    }

    target->policy =
        memtrack_builder_policy(&target->out, zod_memtrack_sink_to_file(&target->file));
    result = target_open_with(&target->target, &target->policy, target->scratch,
                              sizeof(target->scratch), file_released, target);
    if (result != ZOD_MEMTRACK_OK) {
        zod_file_close(&target->file);
    }

    return result;
}

zod_memtrack_result zod_memtrack_file_close(zod_memtrack_file_target *target) {
    zod_memtrack_result result;

    if (!target) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    result = zod_memtrack_target_close(&target->target);
    zod_file_close(&target->file);

    return result;
}

zod_memtrack_output_state zod_memtrack_file_state(const zod_memtrack_file_target *target) {
    return target ? memtrack_builder_state_of(&target->target) : ZOD_MEMTRACK_OUTPUT_CLOSED;
}

zod_memtrack_result zod_memtrack_builder_ram(zod_memtrack_ram_target *target, void *buffer,
                                             size_t capacity) {
    if (!target) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    memset(target, 0, sizeof(*target));
    memtrack_builder_out_defaults(&target->out, ZOD_MEMTRACK_OVERFLOW_DROP);
    target->buffer   = buffer;
    target->capacity = capacity;

    return ZOD_MEMTRACK_OK;
}

zod_memtrack_result zod_memtrack_ram_open(zod_memtrack_ram_target *target) {
    zod_memtrack_result result;

    if (!target || !target->buffer || target->capacity == 0) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    result = memtrack_builder_out_check(&target->out);
    if (result != ZOD_MEMTRACK_OK) {
        return result;
    }

    result = memtrack_builder_gate(&target->target);
    if (result != ZOD_MEMTRACK_OK) {
        return result;
    }

    memtrack_builder_warn_unbounded("ram", &target->out);

    target->written = zod_bytes_writer_of(target->buffer, target->capacity);
    target->policy =
        memtrack_builder_policy(&target->out, zod_memtrack_sink_to_ram(&target->written));

    return target_open_with(&target->target, &target->policy, target->scratch,
                            sizeof(target->scratch), NULL, NULL);
}

zod_memtrack_result zod_memtrack_ram_close(zod_memtrack_ram_target *target) {
    return target ? zod_memtrack_target_close(&target->target) : ZOD_MEMTRACK_ERR_ARG;
}

zod_memtrack_output_state zod_memtrack_ram_state(const zod_memtrack_ram_target *target) {
    return target ? memtrack_builder_state_of(&target->target) : ZOD_MEMTRACK_OUTPUT_CLOSED;
}

size_t zod_memtrack_ram_size(const zod_memtrack_ram_target *target) {
    return target ? target->written.len : 0;
}
#include <stdbool.h>
#include <string.h>

#define NET_LOG_CATEGORY "memtrack"
#define LOCALHOST_NAME   "localhost"
#define LOCALHOST_IPV4   "127.0.0.1"

#ifndef ZOD_MEMTRACK_NET_FLUSH_NS
    #define ZOD_MEMTRACK_NET_FLUSH_NS 1000000000ull
#endif
#define NET_FLUSH_RETRY_MS 1u

zod_memtrack_result zod_memtrack_builder_net(zod_memtrack_net_target *target, const char *host,
                                             unsigned short port) {
    if (!target) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    memset(target, 0, sizeof(*target));
    memtrack_builder_out_defaults(&target->out, ZOD_MEMTRACK_OVERFLOW_DROP);
    target->host = host;
    target->port = port;

    return ZOD_MEMTRACK_OK;
}

static void net_released(void *ctx) {
    zod_memtrack_net_target    *target = (zod_memtrack_net_target *)ctx;
    zod_memtrack_transport_sink sink   = zod_memtrack_sink_to_socket(&target->transport);
    unsigned long long          limit  = zod_time_ticks_ns() + ZOD_MEMTRACK_NET_FLUSH_NS;

    while (zod_memtrack_socket_pending(&target->transport) > 0 && zod_time_ticks_ns() < limit) {
        if (sink.flush(sink.ctx) != ZOD_MEMTRACK_OK) {
            break;
        }
        zod_thread_sleep_ms(NET_FLUSH_RETRY_MS);
    }

    zod_net_close(&target->socket);
}

#define IPV4_FIELDS     4u
#define IPV4_FIELD_MAX  255u
#define IPV4_DIGITS_MAX 3u

static bool host_is_dotted_quad(const char *host) {
    unsigned int fields = 0;

    while (fields < IPV4_FIELDS) {
        unsigned int digits = 0;
        unsigned int value  = 0;

        for (; host[0] >= '0' && host[0] <= '9'; host++, digits++) {
            value = value * 10u + (unsigned int)(host[0] - '0');
            if (digits >= IPV4_DIGITS_MAX) {
                return false;
            }
        }
        if (digits == 0 || value > IPV4_FIELD_MAX) {
            return false;
        }

        fields++;
        if (fields == IPV4_FIELDS) {
            break;
        }
        if (*host++ != '.') {
            return false;
        }
    }

    return *host == '\0';
}

static bool host_is_localhost(const char *host) { return strcmp(host, LOCALHOST_NAME) == 0; }

static bool host_needs_resolver(const char *host) {
    return !host_is_dotted_quad(host) && !host_is_localhost(host);
}

static zod_memtrack_result net_check(const zod_memtrack_net_target *target) {
    if (!target->host || !target->host[0] || target->port == 0) {
        return ZOD_MEMTRACK_ERR_ARG;
    }
    if (target->resolve != ZOD_MEMTRACK_RESOLVE_NUMERIC &&
        target->resolve != ZOD_MEMTRACK_RESOLVE_NAMES) {
        return ZOD_MEMTRACK_ERR_ARG;
    }
    if (target->resolve == ZOD_MEMTRACK_RESOLVE_NUMERIC && host_needs_resolver(target->host)) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    return memtrack_builder_out_check(&target->out);
}

static void log_if_resolving(const zod_memtrack_net_target *target) {
    if (!host_needs_resolver(target->host)) {
        return;
    }

    ZOD_LOG_INFO(NET_LOG_CATEGORY,
                 "net target resolves the name %s: open blocks until DNS answers. Set resolve "
                 "to NUMERIC to refuse names.",
                 target->host);
}

static zod_memtrack_result net_attach(zod_memtrack_net_target *target) {
    zod_memtrack_socket_cfg transport_cfg = { ZOD_MEMTRACK_SOCKET_TCP, &target->socket, NULL,
                                              target->staging, sizeof(target->staging) };
    zod_memtrack_target_cfg target_cfg    = { 0 };
    zod_memtrack_result     result = zod_memtrack_socket_init(&target->transport, &transport_cfg);

    if (result == ZOD_MEMTRACK_OK) {
        target->policy =
            memtrack_builder_policy(&target->out, zod_memtrack_sink_to_socket(&target->transport));
        target_cfg.policy       = &target->policy;
        target_cfg.scratch      = target->scratch;
        target_cfg.scratch_cap  = sizeof(target->scratch);
        target_cfg.on_close     = net_released;
        target_cfg.on_close_ctx = target;
        result                  = zod_memtrack_target_open(&target->target, &target_cfg);
    }
    if (result != ZOD_MEMTRACK_OK) {
        zod_net_close(&target->socket);
    }

    return result;
}

zod_memtrack_result zod_memtrack_net_open(zod_memtrack_net_target *target) {
    zod_net_policy      policy;
    zod_net_address     address;
    zod_net_result      begun;
    zod_memtrack_result result;

    if (!target) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    result = net_check(target);
    if (result != ZOD_MEMTRACK_OK) {
        return result;
    }

    result = memtrack_builder_gate(&target->target);
    if (result != ZOD_MEMTRACK_OK) {
        return result;
    }
    if (zod_net_state_of(&target->socket) != ZOD_NET_STATE_CLOSED) {
        return ZOD_MEMTRACK_ERR_STATE;
    }
    log_if_resolving(target);
    if (zod_net_address_make(&address,
                             host_is_localhost(target->host) ? LOCALHOST_IPV4 : target->host,
                             target->port) != ZOD_NET_OK) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    policy = target->out.mode == ZOD_MEMTRACK_MODE_FRAME ? zod_net_policy_tcp_bulk()
                                                         : zod_net_policy_tcp_live();
    if (target->connect_timeout_ns != 0) {
        policy.protocol.tcp.connect_timeout_ns = target->connect_timeout_ns;
    }

    memtrack_builder_warn_unbounded("net", &target->out);

    begun = zod_net_connect_begin(&target->socket, &policy, &address);
    if (begun == ZOD_NET_AGAIN) {
        return ZOD_MEMTRACK_AGAIN;
    }

    return begun == ZOD_NET_OK ? net_attach(target) : ZOD_MEMTRACK_ERR_IO;
}

zod_memtrack_result zod_memtrack_net_poll(zod_memtrack_net_target *target) {
    zod_net_state  state;
    zod_net_result connected;

    if (!target) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    state = zod_net_state_of(&target->socket);
    if (state == ZOD_NET_STATE_CLOSED) {
        return ZOD_MEMTRACK_ERR_STATE;
    }
    if (state == ZOD_NET_STATE_OPEN) {
        return ZOD_MEMTRACK_OK;
    }

    connected = zod_net_connect_poll(&target->socket);
    if (connected == ZOD_NET_AGAIN) {
        return ZOD_MEMTRACK_AGAIN;
    }

    return connected == ZOD_NET_OK ? net_attach(target) : ZOD_MEMTRACK_ERR_IO;
}

zod_memtrack_result zod_memtrack_net_close(zod_memtrack_net_target *target) {
    zod_memtrack_result result;

    if (!target) {
        return ZOD_MEMTRACK_ERR_ARG;
    }

    result = zod_memtrack_target_close(&target->target);
    zod_net_close(&target->socket);

    return result;
}

zod_memtrack_output_state zod_memtrack_net_state(const zod_memtrack_net_target *target) {
    zod_net_state state;

    if (!target) {
        return ZOD_MEMTRACK_OUTPUT_CLOSED;
    }

    state = zod_net_state_of(&target->socket);
    if (state == ZOD_NET_STATE_CLOSED) {
        return ZOD_MEMTRACK_OUTPUT_CLOSED;
    }

    return state == ZOD_NET_STATE_CONNECTING ? ZOD_MEMTRACK_OUTPUT_CONNECTING
                                             : memtrack_builder_state_of(&target->target);
}

#include <stddef.h>
#include <string.h>

#define QUOTE '"'

static int is_space(char ch) { return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r'; }

void zod_arg_clear(zod_arg *arg) {
    if (arg == NULL) {
        return;
    }

    arg->count = 0;
}

unsigned int zod_arg_count(const zod_arg *arg) { return arg == NULL ? 0 : arg->count; }

const char *zod_arg_at(const zod_arg *arg, unsigned int index) {
    if (arg == NULL || index >= arg->count) {
        return "";
    }

    return arg->tokens[index];
}

static zod_arg_result push_token(zod_arg *arg, const char *token) {
    if (arg->count >= ZOD_ARG_MAX_COUNT) {
        zod_arg_clear(arg);
        return ZOD_ARG_ERR_LIMIT;
    }

    arg->tokens[arg->count++] = token;

    return ZOD_ARG_OK;
}

zod_arg_result zod_arg_parse_from_argv(zod_arg *arg, int argc, const char *const *argv) {
    if (arg == NULL || argc < 0 || (argc > 0 && argv == NULL)) {
        return ZOD_ARG_ERR_ARG;
    }

    zod_arg_clear(arg);

    for (int i = 0; i < argc; i++) {
        zod_arg_result result;

        if (argv[i] == NULL) {
            zod_arg_clear(arg);
            return ZOD_ARG_ERR_ARG;
        }

        result = push_token(arg, argv[i]);
        if (result != ZOD_ARG_OK) {
            return result;
        }
    }

    return ZOD_ARG_OK;
}

static int arg_needs_quotes(const char *token) {
    if (token[0] == '\0') {
        return 1;
    }

    for (; *token; token++) {
        if (is_space(*token)) {
            return 1;
        }
    }

    return 0;
}

static zod_arg_result arg_append(char *out, size_t cap, size_t *used, const char *token) {
    int    quoted = arg_needs_quotes(token);
    size_t length = strlen(token);
    size_t needed = length + (quoted ? 2 : 0) + (*used ? 1 : 0);
    char  *write;

    if (strchr(token, QUOTE)) {
        return ZOD_ARG_ERR_SYNTAX;
    }
    if (*used + needed >= cap) {
        return ZOD_ARG_ERR_SIZE;
    }

    write = out + *used;

    if (*used) {
        *write++ = ' ';
    }
    if (quoted) {
        *write++ = QUOTE;
    }
    memcpy(write, token, length);
    write += length;
    if (quoted) {
        *write++ = QUOTE;
    }

    *write = '\0';
    *used  = (size_t)(write - out);

    return ZOD_ARG_OK;
}

zod_arg_result zod_arg_rest(const zod_arg *arg, unsigned int first, char *out, size_t cap) {
    size_t used = 0;

    if (arg == NULL || out == NULL || cap == 0) {
        return ZOD_ARG_ERR_ARG;
    }

    out[0] = '\0';

    for (unsigned int i = first; i < arg->count; i++) {
        zod_arg_result result = arg_append(out, cap, &used, arg->tokens[i]);

        if (result != ZOD_ARG_OK) {
            out[0] = '\0';
            return result;
        }
    }

    return ZOD_ARG_OK;
}

zod_arg_result zod_arg_parse_from_line(zod_arg *arg, char *line) {
    if (arg == NULL || line == NULL) {
        return ZOD_ARG_ERR_ARG;
    }

    zod_arg_clear(arg);

    for (;;) {
        zod_arg_result result;
        char          *token;
        int            quoted = 0;

        while (is_space(*line)) {
            line++;
        }
        if (*line == '\0') {
            return ZOD_ARG_OK;
        }

        if (*line == QUOTE) {
            quoted = 1;
            line++;
        }

        token = line;
        while (*line != '\0' && (quoted ? *line != QUOTE : !is_space(*line))) {
            line++;
        }

        if (quoted && *line == '\0') {
            zod_arg_clear(arg);
            return ZOD_ARG_ERR_SYNTAX;
        }

        result = push_token(arg, token);
        if (result != ZOD_ARG_OK) {
            return result;
        }

        if (*line == '\0') {
            return ZOD_ARG_OK;
        }
        *line++ = '\0';
    }
}

#include <string.h>

static zod_cmd_result g_cmd_boot_error;
static const char    *g_cmd_boot_name;

typedef struct cmd_each_ctx {
    zod_cmd_each_fn fn;
    void           *ctx;
} cmd_each_ctx;

static zod_cmd_store *cmd_store(void) { return zod_cmd_store_default(); }

static int cmd_name_valid(const char *name) {
    size_t length = 0;

    if (!name) {
        return 0;
    }

    for (; name[length]; length++) {
        char c  = name[length];
        int  ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';

        if (!ok || length >= ZOD_CMD_NAME_MAX) {
            return 0;
        }
    }

    return length > 0;
}

static void cmd_record_boot_error(zod_cmd_result result, const char *name) {
    if (g_cmd_boot_error != ZOD_CMD_OK) {
        return;
    }

    g_cmd_boot_error = result;
    g_cmd_boot_name  = name;
}

zod_cmd_result zod_cmd_boot_error(const char **name) {
    if (name) {
        *name = g_cmd_boot_name;
    }

    return g_cmd_boot_error;
}

void zod_cmd_init(zod_cmd *cmd, const char *name, const char *description, const char *help,
                  zod_cmd_fn fn, void *ctx) {
    if (!cmd) {
        return;
    }

    cmd->node.name   = name;
    cmd->description = description;
    cmd->help        = help;
    cmd->fn          = fn;
    cmd->ctx         = ctx;

    if (!cmd_name_valid(name)) {
        cmd_record_boot_error(ZOD_CMD_ERR_NAME, name);
        return;
    }
    if (!fn) {
        cmd_record_boot_error(ZOD_CMD_ERR_ARG, name);
        return;
    }

    zod_cmd_result result = zod_cmd_store_insert(cmd_store(), &cmd->node, NULL);

    if (result != ZOD_CMD_OK) {
        cmd_record_boot_error(result, name);
    }
}

zod_cmd *zod_cmd_find(const char *name) { return (zod_cmd *)zod_cmd_store_find(cmd_store(), name); }

static void cmd_each_node(zod_cmd_node *node, void *ctx) {
    cmd_each_ctx *pair = (cmd_each_ctx *)ctx;

    pair->fn((zod_cmd *)node, pair->ctx);
}

void zod_cmd_each(zod_cmd_each_fn fn, void *ctx) {
    if (!fn) {
        return;
    }

    cmd_each_ctx pair = { fn, ctx };

    zod_cmd_store_each(cmd_store(), cmd_each_node, &pair);
}

static zod_cmd_result cmd_from_arg(zod_arg_result result) {
    switch (result) {
        case ZOD_ARG_OK:
            return ZOD_CMD_OK;
        case ZOD_ARG_ERR_SYNTAX:
            return ZOD_CMD_ERR_SYNTAX;
        case ZOD_ARG_ERR_LIMIT:
            return ZOD_CMD_ERR_LIMIT;
        case ZOD_ARG_ERR_SIZE:
            return ZOD_CMD_ERR_LONG;
        case ZOD_ARG_ERR_ARG:
            break;
    }

    return ZOD_CMD_ERR_ARG;
}

static int cmd_has_inner_quote(const zod_arg *tokens) {
    for (unsigned int i = 0; i < tokens->count; i++) {
        if (strchr(tokens->tokens[i], '"')) {
            return 1;
        }
    }

    return 0;
}

zod_cmd_result zod_cmd_args_parse(zod_cmd_args *args, const char *text) {
    if (!args || !text) {
        return ZOD_CMD_ERR_ARG;
    }

    zod_arg_clear(&args->tokens);

    size_t length = strlen(text);

    if (length >= ZOD_CMD_LINE_MAX) {
        return ZOD_CMD_ERR_LONG;
    }

    memcpy(args->text, text, length + 1);

    zod_cmd_result result = cmd_from_arg(zod_arg_parse_from_line(&args->tokens, args->text));

    if (result == ZOD_CMD_OK && cmd_has_inner_quote(&args->tokens)) {
        result = ZOD_CMD_ERR_SYNTAX;
    }
    if (result != ZOD_CMD_OK) {
        zod_arg_clear(&args->tokens);
    }

    return result;
}

zod_cmd_result zod_cmd_args_parse_argv(zod_cmd_args *args, int argc, const char *const *argv) {
    if (!args) {
        return ZOD_CMD_ERR_ARG;
    }

    zod_arg_clear(&args->tokens);

    zod_cmd_result result = cmd_from_arg(zod_arg_parse_from_argv(&args->tokens, argc, argv));

    if (result != ZOD_CMD_OK) {
        zod_arg_clear(&args->tokens);
    }

    return result;
}

zod_cmd_result zod_cmd_args_rest(const zod_cmd_args *args, unsigned int first, char *out,
                                 size_t cap) {
    if (!args) {
        return ZOD_CMD_ERR_ARG;
    }

    return cmd_from_arg(zod_arg_rest(&args->tokens, first, out, cap));
}

zod_cmd_result zod_cmd_run(const zod_cmd_args *args) {
    if (!args) {
        return ZOD_CMD_ERR_ARG;
    }
    if (zod_arg_count(&args->tokens) == 0) {
        return ZOD_CMD_OK;
    }

    zod_cmd *cmd = zod_cmd_find(zod_arg_at(&args->tokens, 0));

    if (!cmd) {
        return ZOD_CMD_ERR_UNKNOWN;
    }

    cmd->fn(args, cmd->ctx);

    return ZOD_CMD_OK;
}

#include <string.h>

static zod_cmd_store g_cmd_default;

zod_cmd_store *zod_cmd_store_default(void) { return &g_cmd_default; }

zod_cmd_result zod_cmd_store_insert(zod_cmd_store *store, zod_cmd_node *node,
                                    zod_cmd_node **existing) {
    if (!store || !node || !node->name) {
        return ZOD_CMD_ERR_ARG;
    }

    zod_cmd_node **found = zod_hash_table_zod_cmd_nodes_get(&store->table, node->name);

    if (found) {
        if (existing) {
            *existing = *found;
        }

        return ZOD_CMD_ERR_EXISTS;
    }
    if (store->table.count >= ZOD_CMD_MAX_ENTRIES) {
        return ZOD_CMD_ERR_FULL;
    }

    zod_hash_table_zod_cmd_nodes_put(&store->table, node->name, node);

    return ZOD_CMD_OK;
}

zod_cmd_node *zod_cmd_store_find(const zod_cmd_store *store, const char *name) {
    if (!store || !name) {
        return NULL;
    }

    unsigned int pos = zod_hash_table_zod_cmd_nodes_find(&store->table, name);

    return pos == ZOD_HASH_NONE ? NULL : store->table.values[pos];
}

void zod_cmd_store_each(const zod_cmd_store *store, zod_cmd_node_fn fn, void *ctx) {
    if (!store || !fn) {
        return;
    }

    for (unsigned int i = 0; i < store->table.count; i++) {
        fn(store->table.values[i], ctx);
    }
}

unsigned int zod_cmd_store_count(const zod_cmd_store *store) {
    return store ? store->table.count : 0;
}

void zod_cmd_store_reset(zod_cmd_store *store) {
    if (!store) {
        return;
    }

    memset(store, 0, sizeof(*store));
}
#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
    #define NOMINMAX
#endif

#include <process.h>
#include <string.h>
#include <windows.h>

enum {
    STATE_EMPTY = 0,
    STATE_JOINABLE,
};

struct win32_thread {
    HANDLE       handle;
    unsigned int state;
};

struct start_ctx {
    zod_thread_fn fn;
    void         *arg;
    char          name[ZOD_THREAD_NAME_MAX + 1];
    HANDLE        started;
};

typedef HRESULT(WINAPI *set_description_fn)(HANDLE, PCWSTR);

typedef char thread_storage_fits[sizeof(struct win32_thread) <= ZOD_THREAD_STORAGE_SIZE ? 1 : -1];
typedef char thread_storage_aligned[sizeof(unsigned long long) >= sizeof(HANDLE) ? 1 : -1];

ZOD_STATIC_INLINE struct win32_thread *thread_impl(zod_thread *t) {
    return (struct win32_thread *)t->storage;
}

static void set_thread_name(const char *name) {
    wchar_t            wide[ZOD_THREAD_NAME_MAX + 1];
    HMODULE            kernel = GetModuleHandleW(L"kernel32.dll");
    set_description_fn set_description;

    if (kernel == NULL) {
        return;
    }
    set_description =
        (set_description_fn)(void (*)(void))GetProcAddress(kernel, "SetThreadDescription");
    if (set_description == NULL) {
        return;
    }
    if (MultiByteToWideChar(CP_UTF8, 0, name, -1, wide, ZOD_THREAD_NAME_MAX + 1) > 0) {
        set_description(GetCurrentThread(), wide);
    }
}

static unsigned __stdcall trampoline(void *p) {
    struct start_ctx *ctx = (struct start_ctx *)p;
    zod_thread_fn     fn  = ctx->fn;
    void             *arg = ctx->arg;
    char              name[ZOD_THREAD_NAME_MAX + 1];

    memcpy(name, ctx->name, sizeof(name));
    SetEvent(ctx->started);

    if (name[0] != '\0') {
        set_thread_name(name);
    }
    return (unsigned)fn(arg);
}

ZOD_STATIC_INLINE void fill_ctx(struct start_ctx *ctx, const zod_thread_cfg *cfg) {
    ctx->fn  = cfg->fn;
    ctx->arg = cfg->arg;

    memset(ctx->name, 0, sizeof(ctx->name));
    if (cfg->name != NULL) {
        strncpy(ctx->name, cfg->name, ZOD_THREAD_NAME_MAX);
    }
}

zod_thread_result zod_thread_create(zod_thread *t, const zod_thread_cfg *cfg) {
    struct start_ctx ctx;
    uintptr_t        h;

    if (t == NULL || cfg == NULL || cfg->fn == NULL) {
        return ZOD_THREAD_ERR_ARG;
    }
    if (thread_impl(t)->state == STATE_JOINABLE) {
        return ZOD_THREAD_ERR_STATE;
    }

    fill_ctx(&ctx, cfg);
    ctx.started = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (ctx.started == NULL) {
        return ZOD_THREAD_ERR_SYS;
    }

    h = _beginthreadex(NULL, (unsigned)cfg->stack_size, trampoline, &ctx, 0, NULL);
    if (h == 0) {
        CloseHandle(ctx.started);
        return ZOD_THREAD_ERR_SYS;
    }

    WaitForSingleObject(ctx.started, INFINITE);
    CloseHandle(ctx.started);

    thread_impl(t)->handle = (HANDLE)h;
    thread_impl(t)->state  = STATE_JOINABLE;
    return ZOD_THREAD_OK;
}

zod_thread_result zod_thread_join(zod_thread *t, int *out_code) {
    DWORD code = 0;

    if (t == NULL) {
        return ZOD_THREAD_ERR_ARG;
    }
    if (thread_impl(t)->state != STATE_JOINABLE) {
        return ZOD_THREAD_ERR_STATE;
    }
    if (WaitForSingleObject(thread_impl(t)->handle, INFINITE) != WAIT_OBJECT_0) {
        return ZOD_THREAD_ERR_SYS;
    }
    GetExitCodeThread(thread_impl(t)->handle, &code);
    CloseHandle(thread_impl(t)->handle);

    thread_impl(t)->handle = NULL;
    thread_impl(t)->state  = STATE_EMPTY;
    if (out_code != NULL) {
        *out_code = (int)code;
    }
    return ZOD_THREAD_OK;
}

zod_thread_result zod_thread_detach(zod_thread *t) {
    if (t == NULL) {
        return ZOD_THREAD_ERR_ARG;
    }
    if (thread_impl(t)->state != STATE_JOINABLE) {
        return ZOD_THREAD_ERR_STATE;
    }
    if (!CloseHandle(thread_impl(t)->handle)) {
        return ZOD_THREAD_ERR_SYS;
    }

    thread_impl(t)->handle = NULL;
    thread_impl(t)->state  = STATE_EMPTY;
    return ZOD_THREAD_OK;
}

zod_thread_id zod_thread_self(void) { return (zod_thread_id)GetCurrentThreadId(); }

void zod_thread_yield(void) { SwitchToThread(); }

void zod_thread_sleep_ms(unsigned int ms) { Sleep(ms); }
#else

#include <limits.h>
#include <pthread.h>
#include <sched.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define MS_PER_SEC 1000u

enum {
    STATE_EMPTY = 0,
    STATE_JOINABLE,
};

struct posix_thread {
    pthread_t    handle;
    unsigned int state;
};

struct start_ctx {
    zod_thread_fn   fn;
    void           *arg;
    char            name[ZOD_THREAD_NAME_MAX + 1];
    pthread_mutex_t lock;
    pthread_cond_t  cv;
    int             started;
};

typedef char thread_storage_fits[sizeof(struct posix_thread) <= ZOD_THREAD_STORAGE_SIZE ? 1 : -1];
typedef char thread_storage_aligned[sizeof(unsigned long long) >= sizeof(pthread_t) ? 1 : -1];

ZOD_STATIC_INLINE struct posix_thread *thread_impl(zod_thread *t) {
    return (struct posix_thread *)t->storage;
}

ZOD_STATIC_INLINE void set_thread_name(const char *name) {
    if (name[0] == '\0') {
        return;
    }

#if defined(__APPLE__)
    pthread_setname_np(name);
#else
    pthread_setname_np(pthread_self(), name);
#endif
}

static void *trampoline(void *p) {
    struct start_ctx *ctx = (struct start_ctx *)p;
    zod_thread_fn     fn  = ctx->fn;
    void             *arg = ctx->arg;
    char              name[ZOD_THREAD_NAME_MAX + 1];

    memcpy(name, ctx->name, sizeof(name));

    pthread_mutex_lock(&ctx->lock);
    ctx->started = 1;
    pthread_cond_signal(&ctx->cv);
    pthread_mutex_unlock(&ctx->lock);

    set_thread_name(name);
    return (void *)(long)fn(arg);
}

ZOD_STATIC_INLINE size_t round_stack(size_t size) {
    size_t page = (size_t)sysconf(_SC_PAGESIZE);

    if (size < (size_t)PTHREAD_STACK_MIN) {
        size = (size_t)PTHREAD_STACK_MIN;
    }
    return (size + page - 1) / page * page;
}

ZOD_STATIC_INLINE void fill_ctx(struct start_ctx *ctx, const zod_thread_cfg *cfg) {
    ctx->fn      = cfg->fn;
    ctx->arg     = cfg->arg;
    ctx->started = 0;

    memset(ctx->name, 0, sizeof(ctx->name));
    if (cfg->name != NULL) {
        strncpy(ctx->name, cfg->name, ZOD_THREAD_NAME_MAX);
    }
}

zod_thread_result zod_thread_create(zod_thread *t, const zod_thread_cfg *cfg) {
    struct start_ctx ctx;
    pthread_attr_t   attr;

    if (t == NULL || cfg == NULL || cfg->fn == NULL) {
        return ZOD_THREAD_ERR_ARG;
    }
    if (thread_impl(t)->state == STATE_JOINABLE) {
        return ZOD_THREAD_ERR_STATE;
    }

    fill_ctx(&ctx, cfg);
    pthread_mutex_init(&ctx.lock, NULL);
    pthread_cond_init(&ctx.cv, NULL);
    pthread_attr_init(&attr);

    if (cfg->stack_size > 0) {
        pthread_attr_setstacksize(&attr, round_stack(cfg->stack_size));
    }

    if (pthread_create(&thread_impl(t)->handle, &attr, trampoline, &ctx) != 0) {
        pthread_attr_destroy(&attr);
        pthread_cond_destroy(&ctx.cv);
        pthread_mutex_destroy(&ctx.lock);
        return ZOD_THREAD_ERR_SYS;
    }

    pthread_mutex_lock(&ctx.lock);
    while (!ctx.started) {
        pthread_cond_wait(&ctx.cv, &ctx.lock);
    }
    pthread_mutex_unlock(&ctx.lock);

    pthread_attr_destroy(&attr);
    pthread_cond_destroy(&ctx.cv);
    pthread_mutex_destroy(&ctx.lock);

    thread_impl(t)->state = STATE_JOINABLE;
    return ZOD_THREAD_OK;
}

zod_thread_result zod_thread_join(zod_thread *t, int *out_code) {
    void *ret = NULL;

    if (t == NULL) {
        return ZOD_THREAD_ERR_ARG;
    }
    if (thread_impl(t)->state != STATE_JOINABLE) {
        return ZOD_THREAD_ERR_STATE;
    }
    if (pthread_join(thread_impl(t)->handle, &ret) != 0) {
        return ZOD_THREAD_ERR_SYS;
    }

    thread_impl(t)->state = STATE_EMPTY;
    if (out_code != NULL) {
        *out_code = (int)(long)ret;
    }
    return ZOD_THREAD_OK;
}

zod_thread_result zod_thread_detach(zod_thread *t) {
    if (t == NULL) {
        return ZOD_THREAD_ERR_ARG;
    }
    if (thread_impl(t)->state != STATE_JOINABLE) {
        return ZOD_THREAD_ERR_STATE;
    }
    if (pthread_detach(thread_impl(t)->handle) != 0) {
        return ZOD_THREAD_ERR_SYS;
    }

    thread_impl(t)->state = STATE_EMPTY;
    return ZOD_THREAD_OK;
}

zod_thread_id zod_thread_self(void) { return (zod_thread_id)pthread_self(); }

void zod_thread_yield(void) { sched_yield(); }

void zod_thread_sleep_ms(unsigned int ms) {
    struct timespec req;
    struct timespec rem;

    req.tv_sec  = (time_t)(ms / MS_PER_SEC);
    req.tv_nsec = (long)((ms % MS_PER_SEC) * ZOD_NS_PER_MS);

    while (nanosleep(&req, &rem) != 0) {
        req = rem;
    }
}
#endif

#include <limits.h>
#include <string.h>

#ifndef ZOD_SYS_CONFIG_ENTRIES_SINK_H
#define ZOD_SYS_CONFIG_ENTRIES_SINK_H

ZOD_EXTERN_C_BEGIN

ZOD_INTERNAL zod_config_file_sink zod_config_entries_sink(zod_config                   *cfg,
                                                          const zod_config_file_policy *policy);

ZOD_EXTERN_C_END

#endif

#define NUL_LEN  1u
#define PATH_SEP "."

static const char KIND_KEY[] = "$kind";

ZOD_DYNAMIC_ARRAY_DEF(chars, char);
ZOD_DYNAMIC_ARRAY_DEF(sizes, size_t);

typedef struct builder {
    zod_config                   *cfg;
    const zod_config_file_policy *policy;
    zod_dynamic_array_chars       path;
    zod_dynamic_array_sizes       marks;
} builder;

static char *dup_text(zod_mem_area *area, const char *text, size_t len) {
    char *copy;

    if (len >= UINT_MAX) {
        return NULL;
    }

    copy = zod_area_alloc(area, (unsigned int)(len + NUL_LEN));
    if (copy == NULL) {
        return NULL;
    }

    if (len > 0) {
        memcpy(copy, text, len);
    }
    copy[len] = '\0';

    return copy;
}

static int path_add(builder *bld, const char *text, size_t len) {
    size_t used = zod_dynamic_array_num(&bld->path);

    if (zod_dynamic_array_reserve(&bld->path, used + len + NUL_LEN) != ZOD_ARRAY_OK) {
        return 0;
    }

    if (len > 0) {
        memcpy(bld->path.data + used, text, len);
    }
    bld->path.num              = used + len;
    bld->path.data[used + len] = '\0';

    return 1;
}

static int path_add_part(builder *bld, zod_string_view part) {
    if (!zod_dynamic_array_empty(&bld->path) &&
        !path_add(bld, PATH_SEP, sizeof(PATH_SEP) - NUL_LEN)) {
        return 0;
    }

    return path_add(bld, part.data, part.len);
}

static void path_truncate(builder *bld, size_t len) {
    bld->path.num = len;
    if (bld->path.data != NULL) {
        bld->path.data[len] = '\0';
    }
}

static size_t find_index(const zod_config *cfg, const char *key) {
    size_t count = zod_dynamic_array_num(&cfg->keys);

    for (size_t idx = 0; idx < count; idx++) {
        if (strcmp(zod_dynamic_array_at(&cfg->keys, idx), key) == 0) {
            return idx;
        }
    }

    return count;
}

static zod_config_file_result replace_value(builder *bld, size_t index, zod_string_view value) {
    char *copy = dup_text(bld->cfg->area, value.data, value.len);

    if (copy == NULL) {
        return ZOD_CONFIG_FILE_ERR_MEM;
    }

    zod_dynamic_array_at(&bld->cfg->values, index) = copy;

    return ZOD_CONFIG_FILE_OK;
}

static size_t max_entries(const builder *bld) {
    size_t limit = bld->policy != NULL && bld->policy->max_entries != 0
                       ? bld->policy->max_entries
                       : ZOD_CONFIG_FILE_DEFAULT_MAX_ENTRIES;

    return limit < ZOD_DYNAMIC_ARRAY_MAX_CAP ? limit : ZOD_DYNAMIC_ARRAY_MAX_CAP;
}

static size_t max_text_len(const builder *bld) {
    return bld->policy != NULL && bld->policy->max_text_len != 0
               ? bld->policy->max_text_len
               : ZOD_CONFIG_FILE_DEFAULT_MAX_TEXT_LEN;
}

static zod_config_file_result append_entry(builder *bld, zod_string_view value) {
    zod_config *cfg  = bld->cfg;
    size_t      next = zod_dynamic_array_num(&cfg->keys) + 1;
    char       *key;
    char       *copy;

    if (next > max_entries(bld)) {
        return ZOD_CONFIG_FILE_ERR_LIMIT;
    }

    if (zod_dynamic_array_reserve(&cfg->keys, next) != ZOD_ARRAY_OK ||
        zod_dynamic_array_reserve(&cfg->values, next) != ZOD_ARRAY_OK) {
        return ZOD_CONFIG_FILE_ERR_MEM;
    }

    key  = dup_text(cfg->area, bld->path.data, zod_dynamic_array_num(&bld->path));
    copy = dup_text(cfg->area, value.data, value.len);
    if (key == NULL || copy == NULL) {
        return ZOD_CONFIG_FILE_ERR_MEM;
    }

    zod_dynamic_array_push(&cfg->keys, key);
    zod_dynamic_array_push(&cfg->values, copy);

    return ZOD_CONFIG_FILE_OK;
}

static zod_config_file_result on_begin(void *ctx, zod_string_view name) {
    builder *bld = ctx;

    if (zod_dynamic_array_push(&bld->marks, zod_dynamic_array_num(&bld->path)) != ZOD_ARRAY_OK ||
        !path_add_part(bld, name)) {
        return ZOD_CONFIG_FILE_ERR_MEM;
    }

    return ZOD_CONFIG_FILE_OK;
}

static zod_config_file_result on_entry(void *ctx, zod_string_view key, zod_string_view value);

static zod_config_file_result on_begin_kind(void *ctx, zod_string_view kind, zod_string_view name) {
    zod_string_view        kind_key = { KIND_KEY, sizeof(KIND_KEY) - NUL_LEN };
    zod_config_file_result res      = on_begin(ctx, name);

    if (res != ZOD_CONFIG_FILE_OK || kind.len == 0) {
        return res;
    }

    return on_entry(ctx, kind_key, kind);
}

static zod_config_file_result on_end(void *ctx) {
    builder *bld = ctx;
    size_t   mark;

    if (zod_dynamic_array_pop(&bld->marks, &mark) == ZOD_ARRAY_OK) {
        path_truncate(bld, mark);
    }

    return ZOD_CONFIG_FILE_OK;
}

static zod_config_file_result on_entry(void *ctx, zod_string_view key, zod_string_view value) {
    builder               *bld       = ctx;
    size_t                 saved_len = zod_dynamic_array_num(&bld->path);
    size_t                 index;
    zod_config_file_result res;

    if (key.len > max_text_len(bld) || value.len > max_text_len(bld)) {
        return ZOD_CONFIG_FILE_ERR_LIMIT;
    }

    if (!path_add_part(bld, key)) {
        path_truncate(bld, saved_len);

        return ZOD_CONFIG_FILE_ERR_MEM;
    }

    index = find_index(bld->cfg, bld->path.data);
    res   = index < zod_dynamic_array_num(&bld->cfg->keys) ? replace_value(bld, index, value)
                                                           : append_entry(bld, value);
    path_truncate(bld, saved_len);

    return res;
}

static zod_config_file_result on_begin_no_mem(void *ctx, zod_string_view name) {
    (void)ctx;
    (void)name;

    return ZOD_CONFIG_FILE_ERR_MEM;
}

static zod_config_file_result on_begin_bad_arg(void *ctx, zod_string_view name) {
    (void)ctx;
    (void)name;

    return ZOD_CONFIG_FILE_ERR_ARG;
}

void zod_config_init(zod_config *cfg, zod_mem_area *area) {
    if (cfg == NULL) {
        return;
    }

    const zod_mem_policy *policy = area == NULL ? NULL : &area->policy;

    zod_dynamic_array_init_with(&cfg->keys, policy);
    zod_dynamic_array_init_with(&cfg->values, policy);
    cfg->area = area;
}

zod_config_file_sink zod_config_entries_sink(zod_config                   *cfg,
                                             const zod_config_file_policy *policy) {
    builder *bld;

    if (cfg == NULL || cfg->area == NULL) {
        return (zod_config_file_sink){ .group_begin = on_begin_bad_arg };
    }

    bld = zod_area_alloc(cfg->area, sizeof(builder));
    if (bld == NULL) {
        return (zod_config_file_sink){ .group_begin = on_begin_no_mem };
    }

    bld->cfg    = cfg;
    bld->policy = policy;
    zod_dynamic_array_init_with(&bld->path, &cfg->area->policy);
    zod_dynamic_array_init_with(&bld->marks, &cfg->area->policy);

    return (zod_config_file_sink){ .ctx              = bld,
                                   .group_begin      = on_begin,
                                   .entry            = on_entry,
                                   .group_end        = on_end,
                                   .policy           = policy,
                                   .group_begin_kind = on_begin_kind };
}

zod_config_file_result zod_config_add_text(zod_config *cfg, zod_config_file_kind kind,
                                           const char *text, size_t len,
                                           const zod_config_file_policy *policy,
                                           unsigned int                 *out_line) {
    if (cfg == NULL || cfg->area == NULL || kind == ZOD_CONFIG_FILE_CFG) {
        return ZOD_CONFIG_FILE_ERR_ARG;
    }

    zod_config_file_sink sink;

    sink = zod_config_entries_sink(cfg, policy);

    return zod_config_file_parse(kind, text, len, &sink, out_line);
}

zod_config_file_result zod_config_add_file(zod_config *cfg, zod_config_file_kind kind,
                                           const char *path, const zod_config_file_policy *policy,
                                           unsigned int *out_line) {
    if (cfg == NULL || cfg->area == NULL || kind == ZOD_CONFIG_FILE_CFG) {
        return ZOD_CONFIG_FILE_ERR_ARG;
    }

    zod_config_file_sink sink;

    sink = zod_config_entries_sink(cfg, policy);

    return zod_config_file_load(kind, path, &sink, out_line);
}

const char *zod_config_find(const zod_config *cfg, const char *key) {
    if (cfg == NULL || key == NULL) {
        return NULL;
    }

    size_t index;

    index = find_index(cfg, key);

    return index < zod_dynamic_array_num(&cfg->keys) ? zod_dynamic_array_at(&cfg->values, index)
                                                     : NULL;
}

#include <string.h>

#ifndef ZOD_SYS_CONFIG_FILE_INTERNAL_H
#define ZOD_SYS_CONFIG_FILE_INTERNAL_H

#include <stddef.h>

typedef enum config_file_hash {
    CONFIG_FILE_HASH_DATA,
    CONFIG_FILE_HASH_COMMENT,
} config_file_hash;

typedef struct config_file_parser {
    zod_config_file_kind        kind;
    const zod_config_file_sink *sink;
    unsigned int                line;
    unsigned int                depth;
} config_file_parser;

ZOD_INTERNAL int             config_file_is_space(char ch);
ZOD_INTERNAL zod_string_view config_file_trim(zod_string_view text);
ZOD_INTERNAL int             config_file_has_space(zod_string_view text);
ZOD_INTERNAL int             config_file_starts_with(zod_string_view text, const char *prefix,
                                                     size_t prefix_len);

ZOD_INTERNAL zod_string_view config_file_strip_comment(zod_string_view value);

ZOD_INTERNAL zod_config_file_result config_file_emit_begin(config_file_parser *ps,
                                                           zod_string_view     name);
ZOD_INTERNAL zod_config_file_result config_file_emit_begin_kind(config_file_parser *ps,
                                                                zod_string_view     kind,
                                                                zod_string_view     name);
ZOD_INTERNAL zod_config_file_result config_file_emit_values(config_file_parser     *ps,
                                                            zod_string_view         key,
                                                            const zod_config_value *values,
                                                            unsigned int            count);

ZOD_INTERNAL zod_config_file_result config_file_emit_raw_entry(config_file_parser *ps,
                                                               zod_string_view     key,
                                                               zod_string_view     value);
ZOD_INTERNAL zod_config_file_result config_file_emit_end(config_file_parser *ps);
ZOD_INTERNAL zod_config_file_result config_file_emit_entry(config_file_parser *ps,
                                                           zod_string_view     key,
                                                           zod_string_view     value);
ZOD_INTERNAL zod_config_file_result config_file_switch_group(config_file_parser *ps,
                                                             zod_string_view     name);
ZOD_INTERNAL zod_config_file_result config_file_entry_by_space(config_file_parser *ps,
                                                               zod_string_view     line,
                                                               config_file_hash    hash);

ZOD_INTERNAL zod_config_file_result config_file_line_ini(config_file_parser *ps,
                                                         zod_string_view     line);
ZOD_INTERNAL zod_config_file_result config_file_line_scf(config_file_parser *ps,
                                                         zod_string_view     line);
ZOD_INTERNAL zod_config_file_result config_file_parse_zcf(const char *text, size_t len,
                                                          const zod_config_file_sink *sink,
                                                          zod_config_file_pos        *out_pos);

ZOD_INTERNAL zod_config_file_result config_file_parse_cfg(const char *text, size_t len,
                                                          const zod_config_file_sink *sink,
                                                          zod_config_file_pos        *out_pos);

#endif

#define COMMENT_PREFIX     "//"
#define COMMENT_PREFIX_LEN 2u
#define HASH_COMMENT       "#"
#define HASH_COMMENT_LEN   1u
#define QUOTE              '"'
#define MIN_QUOTED_LEN     2u
#define BOM                "\xEF\xBB\xBF"
#define BOM_LEN            3u

int config_file_is_space(char ch) { return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n'; }

zod_string_view config_file_trim(zod_string_view text) {
    while (text.len > 0 && config_file_is_space(text.data[0])) {
        text.data++;
        text.len--;
    }
    while (text.len > 0 && config_file_is_space(text.data[text.len - 1])) {
        text.len--;
    }

    return text;
}

static zod_string_view unquote(zod_string_view text) {
    if (text.len < MIN_QUOTED_LEN || text.data[0] != QUOTE || text.data[text.len - 1] != QUOTE) {
        return text;
    }

    text.data++;
    text.len -= MIN_QUOTED_LEN;

    return text;
}

zod_string_view config_file_strip_comment(zod_string_view value) {
    size_t start = 0;

    if (value.len > 0 && value.data[0] == QUOTE) {
        const char *close = memchr(value.data + 1, QUOTE, value.len - 1);

        if (close == NULL) {
            return value;
        }

        start = (size_t)(close - value.data) + 1;
        if (start == value.len || !config_file_is_space(value.data[start])) {
            return value;
        }
        while (start < value.len && config_file_is_space(value.data[start])) {
            start++;
        }
        if (start == value.len || value.data[start] != HASH_COMMENT[0]) {
            return value;
        }

        value.len = (size_t)(close - value.data) + 1;

        return value;
    }

    for (size_t i = 1; i < value.len; i++) {
        if (value.data[i] == HASH_COMMENT[0] && config_file_is_space(value.data[i - 1])) {
            value.len = i;

            return config_file_trim(value);
        }
    }

    return value;
}

int config_file_has_space(zod_string_view text) {
    for (size_t i = 0; i < text.len; i++) {
        if (config_file_is_space(text.data[i])) {
            return 1;
        }
    }

    return 0;
}

int config_file_starts_with(zod_string_view text, const char *prefix, size_t prefix_len) {
    return text.len >= prefix_len && memcmp(text.data, prefix, prefix_len) == 0;
}

static zod_config_file_result sink_result(zod_config_file_result sink_ret) {
    if (sink_ret == ZOD_CONFIG_FILE_OK || sink_ret == ZOD_CONFIG_FILE_ERR_MEM ||
        sink_ret == ZOD_CONFIG_FILE_ERR_ARG || sink_ret == ZOD_CONFIG_FILE_ERR_LIMIT) {
        return sink_ret;
    }

    return ZOD_CONFIG_FILE_ERR_ABORT;
}

static int has_any_of(zod_string_view text, const char *banned) {
    if (banned == NULL) {
        return 0;
    }

    for (size_t i = 0; i < text.len; i++) {
        if (strchr(banned, text.data[i]) != NULL) {
            return 1;
        }
    }

    return 0;
}

static int text_breaks_policy(const config_file_parser *ps, zod_string_view text) {
    const zod_config_file_policy *policy = ps->sink->policy;

    return policy != NULL && has_any_of(text, policy->reject);
}

static int value_breaks_policy(const config_file_parser *ps, zod_string_view value) {
    const zod_config_file_policy *policy = ps->sink->policy;

    if (policy == NULL) {
        return 0;
    }
    if (value.len == 0 && policy->empty_value == ZOD_CONFIG_FILE_EMPTY_REJECT) {
        return 1;
    }

    return has_any_of(value, policy->reject);
}

zod_config_file_result config_file_emit_begin(config_file_parser *ps, zod_string_view name) {
    if (text_breaks_policy(ps, name)) {
        return ZOD_CONFIG_FILE_ERR_POLICY;
    }

    ps->depth++;
    if (ps->sink->group_begin == NULL) {
        return ZOD_CONFIG_FILE_OK;
    }

    return sink_result(ps->sink->group_begin(ps->sink->ctx, name));
}

zod_config_file_result config_file_emit_begin_kind(config_file_parser *ps, zod_string_view kind,
                                                   zod_string_view name) {
    if (ps->sink->group_begin_kind == NULL) {
        return config_file_emit_begin(ps, name);
    }
    if (text_breaks_policy(ps, kind) || text_breaks_policy(ps, name)) {
        return ZOD_CONFIG_FILE_ERR_POLICY;
    }

    ps->depth++;

    return sink_result(ps->sink->group_begin_kind(ps->sink->ctx, kind, name));
}

static unsigned int values_limit(const config_file_parser *ps) {
    const zod_config_file_policy *policy = ps->sink->policy;

    if (policy == NULL || policy->max_values == 0 ||
        policy->max_values > ZOD_CONFIG_FILE_MAX_VALUES) {
        return ZOD_CONFIG_FILE_MAX_VALUES;
    }

    return policy->max_values;
}

zod_config_file_result config_file_emit_values(config_file_parser *ps, zod_string_view key,
                                               const zod_config_value *values, unsigned int count) {
    if (ps->depth == 0 || key.len == 0) {
        return ZOD_CONFIG_FILE_ERR_SYNTAX;
    }
    if (count > values_limit(ps)) {
        return ZOD_CONFIG_FILE_ERR_LIMIT;
    }
    if (text_breaks_policy(ps, key)) {
        return ZOD_CONFIG_FILE_ERR_POLICY;
    }
    for (unsigned int i = 0; i < count; i++) {
        if (value_breaks_policy(ps, values[i].text)) {
            return ZOD_CONFIG_FILE_ERR_POLICY;
        }
    }

    return sink_result(ps->sink->entry_values(ps->sink->ctx, key, values, count));
}

zod_config_file_result config_file_emit_end(config_file_parser *ps) {
    ps->depth--;
    if (ps->sink->group_end == NULL) {
        return ZOD_CONFIG_FILE_OK;
    }

    return sink_result(ps->sink->group_end(ps->sink->ctx));
}

zod_config_file_result config_file_emit_entry(config_file_parser *ps, zod_string_view key,
                                              zod_string_view value) {
    if (ps->depth == 0 || key.len == 0) {
        return ZOD_CONFIG_FILE_ERR_SYNTAX;
    }

    value = unquote(value);
    if (text_breaks_policy(ps, key) || value_breaks_policy(ps, value)) {
        return ZOD_CONFIG_FILE_ERR_POLICY;
    }
    if (ps->sink->entry == NULL) {
        return ZOD_CONFIG_FILE_OK;
    }

    return sink_result(ps->sink->entry(ps->sink->ctx, key, value));
}

zod_config_file_result config_file_emit_raw_entry(config_file_parser *ps, zod_string_view key,
                                                  zod_string_view value) {
    if (key.len == 0) {
        return ZOD_CONFIG_FILE_ERR_SYNTAX;
    }
    if (text_breaks_policy(ps, key) || value_breaks_policy(ps, value)) {
        return ZOD_CONFIG_FILE_ERR_POLICY;
    }
    if (ps->sink->entry == NULL) {
        return ZOD_CONFIG_FILE_OK;
    }

    return sink_result(ps->sink->entry(ps->sink->ctx, key, value));
}

zod_config_file_result config_file_switch_group(config_file_parser *ps, zod_string_view name) {
    if (name.len == 0) {
        return ZOD_CONFIG_FILE_ERR_SYNTAX;
    }
    if (ps->depth > 0) {
        zod_config_file_result res = config_file_emit_end(ps);

        if (res != ZOD_CONFIG_FILE_OK) {
            return res;
        }
    }

    return config_file_emit_begin(ps, name);
}

zod_config_file_result config_file_entry_by_space(config_file_parser *ps, zod_string_view line,
                                                  config_file_hash hash) {
    size_t          key_len = 0;
    zod_string_view key;
    zod_string_view value;

    while (key_len < line.len && !config_file_is_space(line.data[key_len])) {
        key_len++;
    }

    key.data   = line.data;
    key.len    = key_len;
    value.data = line.data + key_len;
    value.len  = line.len - key_len;
    value      = config_file_trim(value);
    if (value.len == 0) {
        return ZOD_CONFIG_FILE_ERR_SYNTAX;
    }
    if (hash == CONFIG_FILE_HASH_COMMENT) {
        value = config_file_strip_comment(value);
    }

    return config_file_emit_entry(ps, key, value);
}

static void set_pos(zod_config_file_pos *out_pos, unsigned int line) {
    if (out_pos == NULL) {
        return;
    }
    out_pos->line   = line;
    out_pos->column = 0;
}

static zod_config_file_result parse_line(config_file_parser *ps, zod_string_view line) {
    switch (ps->kind) {
        case ZOD_CONFIG_FILE_INI:
            return config_file_line_ini(ps, line);
        case ZOD_CONFIG_FILE_SCF:
            return config_file_line_scf(ps, line);
        case ZOD_CONFIG_FILE_ZCF:
        case ZOD_CONFIG_FILE_CFG:
            break;
    }

    return ZOD_CONFIG_FILE_ERR_ARG;
}

static zod_config_file_result finish(config_file_parser *ps) {
    if (ps->depth == 0) {
        return ZOD_CONFIG_FILE_OK;
    }
    return config_file_emit_end(ps);
}

static int kind_is_valid(zod_config_file_kind kind) {
    return kind == ZOD_CONFIG_FILE_INI || kind == ZOD_CONFIG_FILE_SCF ||
           kind == ZOD_CONFIG_FILE_ZCF || kind == ZOD_CONFIG_FILE_CFG;
}

zod_config_file_result zod_config_file_parse_at(zod_config_file_kind kind, const char *text,
                                                size_t len, const zod_config_file_sink *sink,
                                                zod_config_file_pos *out_pos) {
    config_file_parser ps  = { .kind = kind, .sink = sink, .line = 0, .depth = 0 };
    size_t             pos = 0;

    if (!kind_is_valid(kind) || sink == NULL || (text == NULL && len > 0)) {
        return ZOD_CONFIG_FILE_ERR_ARG;
    }
    if (kind == ZOD_CONFIG_FILE_ZCF) {
        return config_file_parse_zcf(text, len, sink, out_pos);
    }
    if (len >= BOM_LEN && memcmp(text, BOM, BOM_LEN) == 0) {
        pos = BOM_LEN;
    }
    if (kind == ZOD_CONFIG_FILE_CFG) {
        return config_file_parse_cfg(text == NULL ? NULL : text + pos, len - pos, sink, out_pos);
    }

    while (pos < len) {
        zod_string_view        line;
        zod_config_file_result res;
        const char            *eol = memchr(text + pos, '\n', len - pos);

        line.data                  = text + pos;
        line.len                   = eol == NULL ? len - pos : (size_t)(eol - line.data);
        pos += eol == NULL ? line.len : line.len + 1;
        ps.line++;

        line = config_file_trim(line);
        if (line.len == 0 || config_file_starts_with(line, COMMENT_PREFIX, COMMENT_PREFIX_LEN)) {
            continue;
        }
        if (config_file_starts_with(line, HASH_COMMENT, HASH_COMMENT_LEN)) {
            continue;
        }
        if (memchr(line.data, '\0', line.len) != NULL) {
            set_pos(out_pos, ps.line);

            return ZOD_CONFIG_FILE_ERR_SYNTAX;
        }

        res = parse_line(&ps, line);
        if (res != ZOD_CONFIG_FILE_OK) {
            set_pos(out_pos, ps.line);

            return res;
        }
    }

    {
        zod_config_file_result res = finish(&ps);

        if (res != ZOD_CONFIG_FILE_OK) {
            set_pos(out_pos, ps.line);
        }

        return res;
    }
}

zod_config_file_result zod_config_file_parse(zod_config_file_kind kind, const char *text,
                                             size_t len, const zod_config_file_sink *sink,
                                             unsigned int *out_line) {
    zod_config_file_pos    pos = { 0, 0 };
    zod_config_file_result res = zod_config_file_parse_at(kind, text, len, sink, &pos);

    if (res != ZOD_CONFIG_FILE_OK && pos.line != 0 && out_line != NULL) {
        *out_line = pos.line;
    }

    return res;
}

const char *zod_config_file_result_name(zod_config_file_result res) {
    switch (res) {
        case ZOD_CONFIG_FILE_OK:
            return "ok";
        case ZOD_CONFIG_FILE_ERR_ARG:
            return "invalid argument";
        case ZOD_CONFIG_FILE_ERR_SYNTAX:
            return "syntax error";
        case ZOD_CONFIG_FILE_ERR_ABORT:
            return "aborted by sink";
        case ZOD_CONFIG_FILE_ERR_IO:
            return "io error";
        case ZOD_CONFIG_FILE_ERR_MEM:
            return "out of memory";
        case ZOD_CONFIG_FILE_ERR_POLICY:
            return "rejected by policy";
        case ZOD_CONFIG_FILE_ERR_LIMIT:
            return "limit exceeded";
    }

    return "unknown";
}
#include <limits.h>

static zod_config_file_result read_all(zod_file *file, char *buf, size_t size) {
    size_t got = 0;

    while (got < size) {
        size_t chunk = 0;

        if (zod_file_read(file, buf + got, size - got, &chunk) != ZOD_FILE_OK || chunk == 0) {
            return ZOD_CONFIG_FILE_ERR_IO;
        }
        got += chunk;
    }

    return ZOD_CONFIG_FILE_OK;
}

static zod_config_file_result parse_open(zod_config_file_kind kind, zod_file *file,
                                         const zod_config_file_sink *sink, unsigned int *out_line) {
    unsigned long long     size = 0;
    char                  *buf;
    zod_config_file_result res;

    if (zod_file_size(file, &size) != ZOD_FILE_OK) {
        return ZOD_CONFIG_FILE_ERR_IO;
    }
    if (size == 0) {
        return zod_config_file_parse(kind, NULL, 0, sink, out_line);
    }

    if (size > UINT_MAX) {
        return ZOD_CONFIG_FILE_ERR_MEM;
    }

    buf = zod_sys_alloc((unsigned int)size, ZOD_MEM_TAG_CONFIG);
    if (buf == NULL) {
        return ZOD_CONFIG_FILE_ERR_MEM;
    }

    res = read_all(file, buf, (size_t)size);
    if (res == ZOD_CONFIG_FILE_OK) {
        res = zod_config_file_parse(kind, buf, (size_t)size, sink, out_line);
    }
    zod_sys_free_sized(buf, (unsigned int)size);

    return res;
}

zod_config_file_result zod_config_file_load(zod_config_file_kind kind, const char *path,
                                            const zod_config_file_sink *sink,
                                            unsigned int               *out_line) {
    zod_file               file = { .storage = { 0 } };
    zod_config_file_result res;

    if (path == NULL || sink == NULL) {
        return ZOD_CONFIG_FILE_ERR_ARG;
    }
    if (zod_file_open(&file, path, ZOD_FILE_READ) != ZOD_FILE_OK) {
        return ZOD_CONFIG_FILE_ERR_IO;
    }

    res = parse_open(kind, &file, sink, out_line);
    zod_file_close(&file);

    return res;
}
#include <string.h>

#define STATEMENT_END ';'
#define QUOTE         '"'
#define GROUP_OPEN    '['
#define GROUP_CLOSE   ']'
#define SLASH         '/'

typedef struct cfg_cursor {
    const char  *text;
    size_t       len;
    size_t       pos;
    unsigned int line;
} cfg_cursor;

static int is_comment_start(const cfg_cursor *cur) {
    char ch = cur->text[cur->pos];

    if (ch == '#') {
        return 1;
    }

    return ch == SLASH && cur->pos + 1 < cur->len && cur->text[cur->pos + 1] == SLASH;
}

static void skip_blank(cfg_cursor *cur) {
    while (cur->pos < cur->len && config_file_is_space(cur->text[cur->pos])) {
        cur->line += cur->text[cur->pos] == '\n';
        cur->pos++;
    }
}

static void skip_comment(cfg_cursor *cur) {
    while (cur->pos < cur->len && cur->text[cur->pos] != '\n') {
        cur->pos++;
    }
}

static zod_config_file_result parse_group(config_file_parser *ps, cfg_cursor *cur) {
    size_t          begin = ++cur->pos;
    zod_string_view name;

    while (cur->pos < cur->len && cur->text[cur->pos] != GROUP_CLOSE &&
           cur->text[cur->pos] != '\n' && cur->text[cur->pos] != '\0') {
        cur->pos++;
    }
    if (cur->pos >= cur->len || cur->text[cur->pos] != GROUP_CLOSE) {
        return ZOD_CONFIG_FILE_ERR_SYNTAX;
    }

    name.data = cur->text + begin;
    name.len  = cur->pos - begin;
    cur->pos++;

    while (cur->pos < cur->len && (cur->text[cur->pos] == ' ' || cur->text[cur->pos] == '\t' ||
                                   cur->text[cur->pos] == '\r')) {
        cur->pos++;
    }
    if (cur->pos < cur->len && cur->text[cur->pos] != '\n' &&
        cur->text[cur->pos] != STATEMENT_END && !is_comment_start(cur)) {
        return ZOD_CONFIG_FILE_ERR_SYNTAX;
    }

    return config_file_switch_group(ps, config_file_trim(name));
}

static zod_config_file_result cfg_parse_statement(config_file_parser *ps, cfg_cursor *cur) {
    size_t          begin   = cur->pos;
    int             quoted  = 0;
    size_t          key_len = 0;
    zod_string_view statement;
    zod_string_view key;
    zod_string_view value;

    while (cur->pos < cur->len) {
        char ch = cur->text[cur->pos];

        if (ch == '\0') {
            return ZOD_CONFIG_FILE_ERR_SYNTAX;
        }
        if (ch == '\n') {
            cur->line++;
        }
        if (ch == QUOTE) {
            quoted = !quoted;
        } else if (ch == STATEMENT_END && !quoted) {
            break;
        }
        cur->pos++;
    }
    if (cur->pos >= cur->len) {
        return ZOD_CONFIG_FILE_ERR_SYNTAX;
    }

    statement.data = cur->text + begin;
    statement.len  = cur->pos - begin;
    cur->pos++;
    statement = config_file_trim(statement);

    while (key_len < statement.len && !config_file_is_space(statement.data[key_len])) {
        key_len++;
    }
    key.data   = statement.data;
    key.len    = key_len;
    value.data = statement.data + key_len;
    value.len  = statement.len - key_len;

    return config_file_emit_raw_entry(ps, key, config_file_trim(value));
}

zod_config_file_result config_file_parse_cfg(const char *text, size_t len,
                                             const zod_config_file_sink *sink,
                                             zod_config_file_pos        *out_pos) {
    config_file_parser ps  = { .kind = ZOD_CONFIG_FILE_CFG, .sink = sink, .line = 0, .depth = 0 };
    cfg_cursor         cur = { .text = text, .len = len, .pos = 0, .line = 1 };
    zod_config_file_result res = ZOD_CONFIG_FILE_OK;

    for (;;) {
        skip_blank(&cur);
        if (cur.pos >= cur.len) {
            break;
        }

        ps.line = cur.line;
        if (cur.text[cur.pos] == STATEMENT_END) {
            cur.pos++;
            continue;
        }
        if (is_comment_start(&cur)) {
            skip_comment(&cur);
            continue;
        }

        res = cur.text[cur.pos] == GROUP_OPEN ? parse_group(&ps, &cur)
                                              : cfg_parse_statement(&ps, &cur);
        if (res != ZOD_CONFIG_FILE_OK) {
            break;
        }
    }

    if (res == ZOD_CONFIG_FILE_OK && ps.depth > 0) {
        res = config_file_emit_end(&ps);
    }
    if (res != ZOD_CONFIG_FILE_OK && out_pos != NULL) {
        out_pos->line   = ps.line;
        out_pos->column = 0;
    }

    return res;
}
#include <string.h>

#define CLOSER_LEN 2u

zod_config_file_result config_file_line_ini(config_file_parser *ps, zod_string_view line) {
    zod_string_view key;
    zod_string_view value;
    const char     *eq;

    if (line.data[0] == '[') {
        if (line.data[line.len - 1] != ']') {
            return ZOD_CONFIG_FILE_ERR_SYNTAX;
        }
        key.data = line.data + 1;
        key.len  = line.len - CLOSER_LEN;

        return config_file_switch_group(ps, config_file_trim(key));
    }

    eq = memchr(line.data, '=', line.len);
    if (eq == NULL) {
        return ZOD_CONFIG_FILE_ERR_SYNTAX;
    }

    key.data   = line.data;
    key.len    = (size_t)(eq - line.data);
    value.data = eq + 1;
    value.len  = line.len - key.len - 1;

    return config_file_emit_entry(ps, config_file_trim(key),
                                  config_file_strip_comment(config_file_trim(value)));
}
#include <string.h>

#define SCF_GROUP_PREFIX ":/"
#define SCF_PREFIX_LEN   2u

zod_config_file_result config_file_line_scf(config_file_parser *ps, zod_string_view line) {
    zod_string_view name;

    if (!config_file_starts_with(line, SCF_GROUP_PREFIX, SCF_PREFIX_LEN)) {
        return config_file_entry_by_space(ps, line, CONFIG_FILE_HASH_COMMENT);
    }

    name.data = line.data + SCF_PREFIX_LEN;
    name.len  = line.len - SCF_PREFIX_LEN;

    return config_file_switch_group(ps, config_file_trim(name));
}
#ifndef ZOD_SYS_CONFIG_ZCF_LEX_H
#define ZOD_SYS_CONFIG_ZCF_LEX_H

#include <stddef.h>

typedef enum config_zcf_kind {
    CONFIG_ZCF_END,
    CONFIG_ZCF_WORD,
    CONFIG_ZCF_NUMBER,
    CONFIG_ZCF_STRING,
    CONFIG_ZCF_OPEN,
    CONFIG_ZCF_CLOSE,
    CONFIG_ZCF_SEMI,
    CONFIG_ZCF_COMMA,
    CONFIG_ZCF_NEWLINE,
    CONFIG_ZCF_ERROR,
} config_zcf_kind;

typedef enum config_zcf_error {
    CONFIG_ZCF_NO_ERROR = 0,
    CONFIG_ZCF_UNTERMINATED_STRING,
    CONFIG_ZCF_BAD_ESCAPE,
    CONFIG_ZCF_UNTERMINATED_COMMENT,
    CONFIG_ZCF_NUL_BYTE,
} config_zcf_error;

typedef struct config_zcf_token {
    config_zcf_kind  kind;
    zod_string_view  text;
    unsigned int     line;
    unsigned int     column;
    config_zcf_error error;
} config_zcf_token;

typedef struct config_zcf {
    const char      *text;
    size_t           len;
    size_t           pos;
    size_t           line_start;
    unsigned int     line;
    int              failed;
    config_zcf_token failure;
    int              has_peeked;
    config_zcf_token peeked;
} config_zcf;

ZOD_INTERNAL void config_zcf_init(config_zcf *lex, const char *text, size_t len);

ZOD_INTERNAL void config_zcf_next(config_zcf *lex, config_zcf_token *token);

ZOD_INTERNAL void config_zcf_peek(config_zcf *lex, config_zcf_token *token);

ZOD_INTERNAL int config_zcf_unescape(const config_zcf_token *token, char *out, size_t cap,
                                     size_t *out_len);

#endif

#define HEADER_WORDS 2u

typedef struct statement {
    config_zcf_token words[HEADER_WORDS];
    zod_config_value values[ZOD_CONFIG_FILE_MAX_VALUES];
    unsigned int     count;
    unsigned int     column;
    int              has_comma;
    const char      *value_begin;
    const char      *value_end;
    unsigned int     line;
} statement;

typedef struct zcf_parser {
    config_zcf          lex;
    config_file_parser  ps;
    unsigned int        last_line;
    zod_config_file_pos error_pos;
} zcf_parser;

static const char *token_begin(const config_zcf_token *token) {
    return token->kind == CONFIG_ZCF_STRING ? token->text.data - 1 : token->text.data;
}

static const char *token_end(const config_zcf_token *token) {
    return token->text.data + token->text.len + (token->kind == CONFIG_ZCF_STRING ? 1 : 0);
}

static int is_reserved(zod_string_view text) { return text.len > 0 && text.data[0] == '$'; }

static int is_name(const config_zcf_token *token) {
    return token->kind == CONFIG_ZCF_WORD || token->kind == CONFIG_ZCF_NUMBER;
}

static void take(zcf_parser *zp, config_zcf_token *token) {
    config_zcf_next(&zp->lex, token);
    if (token->kind != CONFIG_ZCF_END) {
        zp->last_line = token->line;
    }
}

static zod_config_file_result fail_at(zcf_parser *zp, unsigned int line, unsigned int column,
                                      zod_config_file_result res) {
    zp->error_pos.line   = line;
    zp->error_pos.column = column;

    return res;
}

static zod_config_value_kind value_kind(config_zcf_kind kind) {
    switch (kind) {
        case CONFIG_ZCF_NUMBER:
            return ZOD_CONFIG_VALUE_NUMBER;
        case CONFIG_ZCF_STRING:
            return ZOD_CONFIG_VALUE_STRING;
        default:
            return ZOD_CONFIG_VALUE_WORD;
    }
}

static void add_word(statement *st, const config_zcf_token *token) {
    if (st->count > 0 && st->count - 1 < ZOD_CONFIG_FILE_MAX_VALUES) {
        st->values[st->count - 1].kind = value_kind(token->kind);
        st->values[st->count - 1].text = token->text;
    }
    if (st->count < HEADER_WORDS) {
        st->words[st->count] = *token;
    }
    if (st->count == 1) {
        st->value_begin = token_begin(token);
    }
    if (st->count > 0) {
        st->value_end = token_end(token);
    }
    st->count++;
}

static void read_words(zcf_parser *zp, statement *st) {
    config_zcf_token token;

    for (;;) {
        config_zcf_peek(&zp->lex, &token);
        if (token.kind == CONFIG_ZCF_COMMA) {
            st->has_comma = 1;
        } else if (is_name(&token) || token.kind == CONFIG_ZCF_STRING) {
            add_word(st, &token);
        } else {
            return;
        }
        take(zp, &token);
    }
}

static int opens_block(zcf_parser *zp) {
    config_zcf_token token;

    config_zcf_peek(&zp->lex, &token);
    if (token.kind == CONFIG_ZCF_OPEN) {
        take(zp, &token);
        return 1;
    }
    if (token.kind != CONFIG_ZCF_NEWLINE) {
        return 0;
    }
    take(zp, &token);
    config_zcf_peek(&zp->lex, &token);
    if (token.kind != CONFIG_ZCF_OPEN) {
        return 0;
    }
    take(zp, &token);

    return 1;
}

static zod_config_file_result emit_block(zcf_parser *zp, const statement *st) {
    const config_zcf_token *name = &st->words[st->count - 1];

    if (st->has_comma || st->count > HEADER_WORDS || !is_name(&st->words[0]) || !is_name(name) ||
        is_reserved(st->words[0].text) || is_reserved(name->text)) {
        return fail_at(zp, st->line, st->column, ZOD_CONFIG_FILE_ERR_SYNTAX);
    }

    zod_string_view kind = { "", 0 };

    if (st->count == HEADER_WORDS) {
        kind = st->words[0].text;
    }

    return config_file_emit_begin_kind(&zp->ps, kind, name->text);
}

static zod_config_file_result emit_entry(zcf_parser *zp, const statement *st) {
    zod_string_view value;

    if (st->count < 2 || !is_name(&st->words[0]) || is_reserved(st->words[0].text)) {
        return fail_at(zp, st->line, st->column, ZOD_CONFIG_FILE_ERR_SYNTAX);
    }
    if (zp->ps.sink->entry_values != NULL) {
        return config_file_emit_values(&zp->ps, st->words[0].text, st->values, st->count - 1);
    }
    value.data = st->value_begin;
    value.len  = (size_t)(st->value_end - st->value_begin);

    return config_file_emit_entry(&zp->ps, st->words[0].text, value);
}

static zod_config_file_result zcf_parse_statement(zcf_parser *zp, const config_zcf_token *first) {
    statement              st = { .line = first->line };
    config_zcf_token       end;
    zod_config_file_result res;

    read_words(zp, &st);
    config_zcf_peek(&zp->lex, &end);
    if (end.kind == CONFIG_ZCF_ERROR) {
        return fail_at(zp, end.line, end.column, ZOD_CONFIG_FILE_ERR_SYNTAX);
    }
    if (opens_block(zp)) {
        res = emit_block(zp, &st);
    } else {
        res = emit_entry(zp, &st);
    }
    config_zcf_peek(&zp->lex, &end);
    if (end.kind == CONFIG_ZCF_SEMI) {
        take(zp, &end);
    }
    zp->ps.line = st.line;

    return res == ZOD_CONFIG_FILE_OK ? res : fail_at(zp, st.line, st.column, res);
}

static zod_config_file_result parse_close(zcf_parser *zp, const config_zcf_token *token) {
    if (zp->ps.depth == 0) {
        return fail_at(zp, token->line, token->column, ZOD_CONFIG_FILE_ERR_SYNTAX);
    }
    zod_config_file_result res = config_file_emit_end(&zp->ps);

    return res == ZOD_CONFIG_FILE_OK ? res : fail_at(zp, token->line, token->column, res);
}

static zod_config_file_result parse_next(zcf_parser *zp, int *done) {
    config_zcf_token token;

    config_zcf_peek(&zp->lex, &token);
    switch (token.kind) {
        case CONFIG_ZCF_NEWLINE:
        case CONFIG_ZCF_SEMI:
            take(zp, &token);
            return ZOD_CONFIG_FILE_OK;
        case CONFIG_ZCF_END:
            *done = 1;
            if (zp->ps.depth == 0) {
                return ZOD_CONFIG_FILE_OK;
            }
            return fail_at(zp, zp->last_line, 0, ZOD_CONFIG_FILE_ERR_SYNTAX);
        case CONFIG_ZCF_CLOSE:
            take(zp, &token);
            return parse_close(zp, &token);
        case CONFIG_ZCF_WORD:
        case CONFIG_ZCF_NUMBER:
        case CONFIG_ZCF_STRING:
            return zcf_parse_statement(zp, &token);
        default:
            return fail_at(zp, token.line, token.column, ZOD_CONFIG_FILE_ERR_SYNTAX);
    }
}

zod_config_file_result config_file_parse_zcf(const char *text, size_t len,
                                             const zod_config_file_sink *sink,
                                             zod_config_file_pos        *out_pos) {
    zcf_parser             zp   = { .ps = { .kind = ZOD_CONFIG_FILE_ZCF, .sink = sink } };
    zod_config_file_result res  = ZOD_CONFIG_FILE_OK;
    int                    done = 0;

    config_zcf_init(&zp.lex, text, len);
    while (!done && res == ZOD_CONFIG_FILE_OK) {
        res = parse_next(&zp, &done);
    }
    if (res != ZOD_CONFIG_FILE_OK && out_pos != NULL) {
        *out_pos = zp.error_pos;
    }

    return res;
}
#include <string.h>

#ifndef ZOD_SYS_CONFIG_WRITER_INTERNAL_H
#define ZOD_SYS_CONFIG_WRITER_INTERNAL_H

#define CONFIG_WRITER_INDENT     2u
#define CONFIG_WRITER_QUOTES_LEN 2u

typedef struct config_writer_format {
    unsigned int max_depth;
    zod_config_file_result (*check_group)(const char *kind, const char *name);
    zod_config_file_result (*check_entry)(const char *verb, const char *key, const char *value);

    size_t (*line_len)(const char *verb, const char *key, const char *value, int value_in_quotes);
    zod_config_file_result (*entry)(zod_config_writer *w, const char *verb, const char *key,
                                    const char *value, int value_in_quotes, const char *comment);
    zod_config_file_result (*end)(zod_config_writer *w, const char *comment);
} config_writer_format;

ZOD_INTERNAL extern const config_writer_format config_writer_cfg;
ZOD_INTERNAL extern const config_writer_format config_writer_zcf;
ZOD_INTERNAL extern const config_writer_format config_writer_ini;
ZOD_INTERNAL extern const config_writer_format config_writer_scf;

ZOD_INTERNAL zod_config_file_result config_writer_put(zod_config_writer *w, const char *text,
                                                      size_t len);
ZOD_INTERNAL zod_config_file_result config_writer_puts(zod_config_writer *w, const char *text);
ZOD_INTERNAL zod_config_file_result config_writer_indent(zod_config_writer *w, unsigned int depth);
ZOD_INTERNAL zod_config_file_result config_writer_comment(zod_config_writer *w, unsigned int depth,
                                                          const char *comment);
ZOD_INTERNAL int                    config_writer_has_break(const char *text);
ZOD_INTERNAL int                    config_writer_is_bare(const char *text);

ZOD_INTERNAL int                    config_writer_blank_edge(const char *text);
ZOD_INTERNAL int                    config_writer_value_is_clean(const char *value);
ZOD_INTERNAL zod_config_file_result config_writer_check_name(const char *name,
                                                             const char *forbidden);
ZOD_INTERNAL zod_config_file_result config_writer_flat_header(zod_config_writer *w,
                                                              const char        *prefix,
                                                              const char        *suffix);

#endif

#define SPACES     "                "
#define SPACES_LEN 16u

static const config_writer_format *format_of(zod_config_file_kind kind) {
    switch (kind) {
        case ZOD_CONFIG_FILE_CFG:
            return &config_writer_cfg;
        case ZOD_CONFIG_FILE_ZCF:
            return &config_writer_zcf;
        case ZOD_CONFIG_FILE_INI:
            return &config_writer_ini;
        case ZOD_CONFIG_FILE_SCF:
            return &config_writer_scf;
        default:
            return NULL;
    }
}

int config_writer_has_break(const char *text) {
    return text != NULL && strpbrk(text, "\r\n") != NULL;
}

int config_writer_blank_edge(const char *text) {
    size_t len = strlen(text);

    return len > 0 &&
           (text[0] == ' ' || text[0] == '\t' || text[len - 1] == ' ' || text[len - 1] == '\t');
}

int config_writer_value_is_clean(const char *value) {
    return value == NULL || strpbrk(value, "\"\r\n") == NULL;
}

zod_config_file_result config_writer_check_name(const char *name, const char *forbidden) {
    if (name[0] == '\0' || config_writer_blank_edge(name) || strpbrk(name, forbidden) != NULL) {
        return ZOD_CONFIG_FILE_ERR_ARG;
    }

    return ZOD_CONFIG_FILE_OK;
}

zod_config_file_result config_writer_flat_header(zod_config_writer *w, const char *prefix,
                                                 const char *suffix) {
    zod_config_writer_level *level = &w->levels[0];

    if (w->depth == 0 || level->written) {
        return w->failed;
    }
    level->written = 1;
    if (w->wrote_any) {
        config_writer_puts(w, "\n");
    }
    config_writer_comment(w, 0, level->comment);
    config_writer_puts(w, prefix);
    config_writer_puts(w, level->name);

    return config_writer_puts(w, suffix);
}

int config_writer_is_bare(const char *text) {
    if (text == NULL || text[0] == '\0' || text[0] == '$') {
        return 0;
    }

    return strpbrk(text, " \t\r\n\"{};,\\") == NULL && strstr(text, "//") == NULL &&
           strstr(text, "/*") == NULL;
}

zod_config_file_result config_writer_put(zod_config_writer *w, const char *text, size_t len) {
    zod_config_file_result res;

    if (w->failed != ZOD_CONFIG_FILE_OK || len == 0) {
        return w->failed;
    }
    res = w->write(w->output, text, len);
    if (res != ZOD_CONFIG_FILE_OK) {
        w->failed = res;
        return res;
    }
    w->wrote_any = 1;

    return ZOD_CONFIG_FILE_OK;
}

zod_config_file_result config_writer_puts(zod_config_writer *w, const char *text) {
    return config_writer_put(w, text, strlen(text));
}

zod_config_file_result config_writer_indent(zod_config_writer *w, unsigned int depth) {
    size_t left = (size_t)depth * CONFIG_WRITER_INDENT;

    while (left > 0 && w->failed == ZOD_CONFIG_FILE_OK) {
        size_t chunk = left < SPACES_LEN ? left : SPACES_LEN;

        config_writer_put(w, SPACES, chunk);
        left -= chunk;
    }

    return w->failed;
}

zod_config_file_result config_writer_comment(zod_config_writer *w, unsigned int depth,
                                             const char *comment) {
    if (comment == NULL) {
        return w->failed;
    }
    config_writer_indent(w, depth);
    config_writer_puts(w, "// ");
    config_writer_puts(w, comment);

    return config_writer_puts(w, "\n");
}

void zod_config_writer_init(zod_config_writer *w, zod_config_file_kind kind,
                            zod_config_write_fn write, void *output) {
    memset(w, 0, sizeof(*w));
    w->kind   = kind;
    w->write  = write;
    w->output = output;
}

zod_config_file_result zod_config_write_begin_group(zod_config_writer *w, const char *kind,
                                                    const char *name, const char *comment) {
    const config_writer_format *format = format_of(w->kind);
    zod_config_file_result      res;

    if (format == NULL || name == NULL || config_writer_has_break(comment)) {
        return ZOD_CONFIG_FILE_ERR_ARG;
    }
    if (w->failed != ZOD_CONFIG_FILE_OK) {
        return w->failed;
    }
    res = format->check_group(kind, name);
    if (res != ZOD_CONFIG_FILE_OK) {
        return res;
    }
    if (w->depth >= format->max_depth) {
        return ZOD_CONFIG_FILE_ERR_LIMIT;
    }

    w->levels[w->depth].kind    = kind;
    w->levels[w->depth].name    = name;
    w->levels[w->depth].comment = comment;
    w->levels[w->depth].written = 0;
    w->depth++;

    return ZOD_CONFIG_FILE_OK;
}

zod_config_file_result zod_config_write_entry(zod_config_writer *w, const char *verb,
                                              const char *key, const char *value,
                                              int value_in_quotes, const char *comment) {
    const config_writer_format *format = format_of(w->kind);
    zod_config_file_result      res;

    if (format == NULL || key == NULL || config_writer_has_break(comment)) {
        return ZOD_CONFIG_FILE_ERR_ARG;
    }
    if (w->failed != ZOD_CONFIG_FILE_OK) {
        return w->failed;
    }
    res = format->check_entry(verb, key, value);
    if (res != ZOD_CONFIG_FILE_OK) {
        return res;
    }
    if (w->max_line > 0 && format->line_len(verb, key, value, value_in_quotes) >= w->max_line) {
        return ZOD_CONFIG_FILE_ERR_LIMIT;
    }

    return format->entry(w, verb, key, value, value_in_quotes, comment);
}

void zod_config_writer_set_max_line(zod_config_writer *w, size_t max_line) {
    w->max_line = max_line;
}

zod_config_file_result zod_config_writer_status(const zod_config_writer *w) { return w->failed; }

zod_config_file_result zod_config_write_finish(zod_config_writer *w) {
    while (w->depth > 0 && w->failed == ZOD_CONFIG_FILE_OK) {
        zod_config_write_end_group(w, NULL);
    }
    w->depth = 0;

    return w->failed;
}

zod_config_file_result zod_config_write_end_group(zod_config_writer *w, const char *comment) {
    const config_writer_format *format = format_of(w->kind);
    zod_config_file_result      res;

    if (format == NULL || w->depth == 0 || config_writer_has_break(comment)) {
        return ZOD_CONFIG_FILE_ERR_ARG;
    }
    if (w->failed != ZOD_CONFIG_FILE_OK) {
        return w->failed;
    }
    res = w->levels[w->depth - 1].written ? format->end(w, comment) : ZOD_CONFIG_FILE_OK;
    w->depth--;

    return res;
}

void zod_config_buffer_init(zod_config_buffer *buffer, char *data, size_t cap) {
    buffer->data = data;
    buffer->cap  = cap;
    buffer->len  = 0;
    if (cap > 0) {
        data[0] = '\0';
    }
}

zod_config_file_result zod_config_write_to_buffer(void *output, const char *text, size_t len) {
    zod_config_buffer *buffer = (zod_config_buffer *)output;

    if (len >= buffer->cap - buffer->len) {
        return ZOD_CONFIG_FILE_ERR_IO;
    }
    memcpy(buffer->data + buffer->len, text, len);
    buffer->len += len;
    buffer->data[buffer->len] = '\0';

    return ZOD_CONFIG_FILE_OK;
}
#include <string.h>

#define CFG_MAX_DEPTH 1u

static int cfg_is_blank(char ch) { return ch == ' ' || ch == '\t'; }

static int is_word(const char *text) {
    if (text[0] == '\0' || text[0] == '[' || text[0] == '#' || strstr(text, "//") == text) {
        return 0;
    }

    return strpbrk(text, " \t\r\n;\"") == NULL;
}

static zod_config_file_result cfg_check_group(const char *kind, const char *name) {
    size_t len = strlen(name);

    (void)kind;
    if (len == 0 || cfg_is_blank(name[0]) || cfg_is_blank(name[len - 1])) {
        return ZOD_CONFIG_FILE_ERR_ARG;
    }

    return strpbrk(name, "[]\r\n") == NULL ? ZOD_CONFIG_FILE_OK : ZOD_CONFIG_FILE_ERR_ARG;
}

static zod_config_file_result cfg_check_entry(const char *verb, const char *key,
                                              const char *value) {
    if (!is_word(key) || (verb != NULL && !is_word(verb))) {
        return ZOD_CONFIG_FILE_ERR_ARG;
    }
    if (value != NULL && strpbrk(value, "\"\r\n") != NULL) {
        return ZOD_CONFIG_FILE_ERR_ARG;
    }

    return ZOD_CONFIG_FILE_OK;
}

static int cfg_has_text(const char *value) { return value != NULL && value[0] != '\0'; }

static int cfg_is_quoted(const char *value, int value_in_quotes) {
    return value_in_quotes || (cfg_has_text(value) && strpbrk(value, " \t;#") != NULL);
}

static size_t cfg_line_len(const char *verb, const char *key, const char *value,
                           int value_in_quotes) {
    size_t len = strlen(key) + (verb != NULL ? strlen(verb) + 1u : 0);

    if (!value_in_quotes && !cfg_has_text(value)) {
        return len;
    }

    return len + 1u + (cfg_has_text(value) ? strlen(value) : 0) +
           (cfg_is_quoted(value, value_in_quotes) ? CONFIG_WRITER_QUOTES_LEN : 0);
}

static zod_config_file_result write_value(zod_config_writer *w, const char *value,
                                          int value_in_quotes) {
    int quoted = cfg_is_quoted(value, value_in_quotes);

    config_writer_puts(w, " ");
    if (quoted) {
        config_writer_puts(w, "\"");
    }
    config_writer_puts(w, value);

    return quoted ? config_writer_puts(w, "\"") : w->failed;
}

static zod_config_file_result cfg_entry(zod_config_writer *w, const char *verb, const char *key,
                                        const char *value, int value_in_quotes,
                                        const char *comment) {
    config_writer_flat_header(w, "[", "]\n");
    config_writer_comment(w, 0, comment);
    if (verb != NULL) {
        config_writer_puts(w, verb);
        config_writer_puts(w, " ");
    }
    config_writer_puts(w, key);
    if (value_in_quotes || cfg_has_text(value)) {
        write_value(w, value == NULL ? "" : value, value_in_quotes);
    }

    return config_writer_puts(w, ";\n");
}

static zod_config_file_result cfg_end(zod_config_writer *w, const char *comment) {
    (void)comment;

    return w->failed;
}

const config_writer_format config_writer_cfg = { CFG_MAX_DEPTH, cfg_check_group, cfg_check_entry,
                                                 cfg_line_len,  cfg_entry,       cfg_end };
#include <string.h>

static zod_config_file_result ini_check_group(const char *kind, const char *name) {
    (void)kind;

    return config_writer_check_name(name, "[]\r\n");
}

static zod_config_file_result ini_check_entry(const char *verb, const char *key,
                                              const char *value) {
    (void)verb;
    if (config_writer_check_name(key, "=\r\n") != ZOD_CONFIG_FILE_OK || key[0] == '[' ||
        key[0] == '#' || strstr(key, "//") == key) {
        return ZOD_CONFIG_FILE_ERR_ARG;
    }

    return config_writer_value_is_clean(value) ? ZOD_CONFIG_FILE_OK : ZOD_CONFIG_FILE_ERR_ARG;
}

static int ini_has_text(const char *value) { return value != NULL && value[0] != '\0'; }

static int ini_is_quoted(const char *value, int value_in_quotes) {
    return value_in_quotes ||
           (ini_has_text(value) && (config_writer_blank_edge(value) || strchr(value, '#') != NULL));
}

static size_t ini_line_len(const char *verb, const char *key, const char *value,
                           int value_in_quotes) {
    (void)verb;

    return strlen(key) + 1u + (ini_has_text(value) ? strlen(value) : 0) +
           (ini_is_quoted(value, value_in_quotes) ? CONFIG_WRITER_QUOTES_LEN : 0);
}

static zod_config_file_result ini_entry(zod_config_writer *w, const char *verb, const char *key,
                                        const char *value, int value_in_quotes,
                                        const char *comment) {
    int has_value = ini_has_text(value);
    int quoted    = ini_is_quoted(value, value_in_quotes);

    (void)verb;
    if (w->depth == 0) {
        return ZOD_CONFIG_FILE_ERR_ARG;
    }
    config_writer_flat_header(w, "[", "]\n");
    config_writer_comment(w, 0, comment);
    config_writer_puts(w, key);
    config_writer_puts(w, "=");
    if (quoted) {
        config_writer_puts(w, "\"");
    }
    if (has_value) {
        config_writer_puts(w, value);
    }
    if (quoted) {
        config_writer_puts(w, "\"");
    }

    return config_writer_puts(w, "\n");
}

static zod_config_file_result ini_end(zod_config_writer *w, const char *comment) {
    (void)comment;

    return w->failed;
}

const config_writer_format config_writer_ini = { 1u,           ini_check_group, ini_check_entry,
                                                 ini_line_len, ini_entry,       ini_end };
#include <string.h>

#define SCF_GROUP_PREFIX ":/"

static zod_config_file_result scf_check_group(const char *kind, const char *name) {
    (void)kind;

    return config_writer_check_name(name, "\r\n");
}

static zod_config_file_result scf_check_entry(const char *verb, const char *key,
                                              const char *value) {
    (void)verb;
    if (key[0] == '\0' || strpbrk(key, " \t\r\n") != NULL || key[0] == '#' ||
        strstr(key, "//") == key || strstr(key, SCF_GROUP_PREFIX) == key) {
        return ZOD_CONFIG_FILE_ERR_ARG;
    }

    return config_writer_value_is_clean(value) ? ZOD_CONFIG_FILE_OK : ZOD_CONFIG_FILE_ERR_ARG;
}

static int scf_has_text(const char *value) { return value != NULL && value[0] != '\0'; }

static int scf_is_quoted(const char *value, int value_in_quotes) {
    return value_in_quotes || !scf_has_text(value) || config_writer_blank_edge(value) ||
           strchr(value, '#') != NULL;
}

static size_t scf_line_len(const char *verb, const char *key, const char *value,
                           int value_in_quotes) {
    (void)verb;

    return strlen(key) + 1u + (scf_has_text(value) ? strlen(value) : 0) +
           (scf_is_quoted(value, value_in_quotes) ? CONFIG_WRITER_QUOTES_LEN : 0);
}

static zod_config_file_result scf_entry(zod_config_writer *w, const char *verb, const char *key,
                                        const char *value, int value_in_quotes,
                                        const char *comment) {
    int has_value = scf_has_text(value);
    int quoted    = scf_is_quoted(value, value_in_quotes);

    (void)verb;
    if (w->depth == 0) {
        return ZOD_CONFIG_FILE_ERR_ARG;
    }
    config_writer_flat_header(w, SCF_GROUP_PREFIX, "\n");
    config_writer_comment(w, 0, comment);
    config_writer_puts(w, key);
    config_writer_puts(w, " ");
    if (quoted) {
        config_writer_puts(w, "\"");
    }
    if (has_value) {
        config_writer_puts(w, value);
    }
    if (quoted) {
        config_writer_puts(w, "\"");
    }

    return config_writer_puts(w, "\n");
}

static zod_config_file_result scf_end(zod_config_writer *w, const char *comment) {
    (void)comment;

    return w->failed;
}

const config_writer_format config_writer_scf = { 1u,           scf_check_group, scf_check_entry,
                                                 scf_line_len, scf_entry,       scf_end };
#include <string.h>

static zod_config_file_result zcf_check_group(const char *kind, const char *name) {
    if (!config_writer_is_bare(name)) {
        return ZOD_CONFIG_FILE_ERR_ARG;
    }
    if (kind != NULL && kind[0] != '\0' && !config_writer_is_bare(kind)) {
        return ZOD_CONFIG_FILE_ERR_ARG;
    }

    return ZOD_CONFIG_FILE_OK;
}

static zod_config_file_result zcf_check_entry(const char *verb, const char *key,
                                              const char *value) {
    (void)verb;
    if (!config_writer_is_bare(key)) {
        return ZOD_CONFIG_FILE_ERR_ARG;
    }

    return value == NULL || strpbrk(value, "\"\\\r\n") == NULL ? ZOD_CONFIG_FILE_OK
                                                               : ZOD_CONFIG_FILE_ERR_ARG;
}

static void write_header(zod_config_writer *w, unsigned int index) {
    zod_config_writer_level *level = &w->levels[index];

    if (index == 0 && w->wrote_any) {
        config_writer_puts(w, "\n");
    }
    config_writer_comment(w, index, level->comment);
    config_writer_indent(w, index);
    if (level->kind != NULL && level->kind[0] != '\0') {
        config_writer_puts(w, level->kind);
        config_writer_puts(w, " ");
    }
    config_writer_puts(w, level->name);
    config_writer_puts(w, " {\n");
    level->written = 1;
}

static int zcf_is_quoted(const char *value, int value_in_quotes) {
    return value_in_quotes || !config_writer_is_bare(value);
}

static size_t zcf_line_len(const char *verb, const char *key, const char *value,
                           int value_in_quotes) {
    (void)verb;

    return strlen(key) + 1u + (value != NULL ? strlen(value) : 0) +
           (zcf_is_quoted(value, value_in_quotes) ? CONFIG_WRITER_QUOTES_LEN : 0);
}

static zod_config_file_result zcf_entry(zod_config_writer *w, const char *verb, const char *key,
                                        const char *value, int value_in_quotes,
                                        const char *comment) {
    unsigned int index;

    (void)verb;
    if (w->depth == 0) {
        return ZOD_CONFIG_FILE_ERR_ARG;
    }
    for (index = 0; index < w->depth; index++) {
        if (!w->levels[index].written) {
            write_header(w, index);
        }
    }
    config_writer_comment(w, w->depth, comment);
    config_writer_indent(w, w->depth);
    config_writer_puts(w, key);
    config_writer_puts(w, " ");
    if (!zcf_is_quoted(value, value_in_quotes)) {
        config_writer_puts(w, value);
    } else {
        config_writer_puts(w, "\"");
        config_writer_puts(w, value == NULL ? "" : value);
        config_writer_puts(w, "\"");
    }

    return config_writer_puts(w, "\n");
}

static zod_config_file_result zcf_end(zod_config_writer *w, const char *comment) {
    config_writer_indent(w, w->depth - 1u);
    config_writer_puts(w, "}");
    if (comment != NULL) {
        config_writer_puts(w, " // ");
        config_writer_puts(w, comment);
    }

    return config_writer_puts(w, "\n");
}

const config_writer_format config_writer_zcf = {
    ZOD_CONFIG_WRITER_MAX_DEPTH, zcf_check_group, zcf_check_entry, zcf_line_len, zcf_entry, zcf_end
};

#include <string.h>

#define UTF8_BOM_LEN 3u

static const unsigned char UTF8_BOM[UTF8_BOM_LEN] = { 0xEF, 0xBB, 0xBF };

static int is_blank(char ch) { return ch == ' ' || ch == '\t' || ch == '\r'; }

static int is_digit(char ch) { return ch >= '0' && ch <= '9'; }

static int is_punct(char ch) { return ch == '{' || ch == '}' || ch == ';' || ch == ','; }

static int has_comment_at(const config_zcf *lex, size_t pos) {
    if (pos + 1 >= lex->len || lex->text[pos] != '/') {
        return 0;
    }

    return lex->text[pos + 1] == '/' || lex->text[pos + 1] == '*';
}

static int ends_word(const config_zcf *lex, size_t pos) {
    char ch = lex->text[pos];

    if (is_blank(ch) || ch == '\n' || ch == '\0' || ch == '"' || is_punct(ch)) {
        return 1;
    }

    return has_comment_at(lex, pos);
}

static unsigned int column_at(const config_zcf *lex, size_t pos) {
    return (unsigned int)(pos - lex->line_start) + 1u;
}

static void make_token(const config_zcf *lex, config_zcf_token *token, config_zcf_kind kind,
                       size_t start, size_t len) {
    token->kind      = kind;
    token->text.data = lex->text + start;
    token->text.len  = len;
    token->line      = lex->line;
    token->column    = column_at(lex, start);
    token->error     = CONFIG_ZCF_NO_ERROR;
}

static void lex_fail(config_zcf *lex, config_zcf_token *token, config_zcf_error error,
                     unsigned int line, unsigned int column) {
    token->kind      = CONFIG_ZCF_ERROR;
    token->text.data = lex->text + lex->pos;
    token->text.len  = 0;
    token->line      = line;
    token->column    = column;
    token->error     = error;
    lex->failed      = 1;
    lex->failure     = *token;
}

static void start_line(config_zcf *lex, size_t next_line_start) {
    lex->line++;
    lex->line_start = next_line_start;
}

static int skip_block_comment(config_zcf *lex, config_zcf_token *token) {
    unsigned int line   = lex->line;
    unsigned int column = column_at(lex, lex->pos);
    size_t       at     = lex->pos + 2u;

    for (; at < lex->len; at++) {
        char ch = lex->text[at];

        if (ch == '\0') {
            lex->pos = at;
            lex_fail(lex, token, CONFIG_ZCF_NUL_BYTE, lex->line, column_at(lex, at));
            return 0;
        }
        if (ch == '\n') {
            start_line(lex, at + 1u);
        }
        if (ch == '*' && at + 1u < lex->len && lex->text[at + 1u] == '/') {
            lex->pos = at + 2u;
            return 1;
        }
    }
    lex->pos = lex->len;
    lex_fail(lex, token, CONFIG_ZCF_UNTERMINATED_COMMENT, line, column);

    return 0;
}

static int skip_line_comment(config_zcf *lex, config_zcf_token *token) {
    for (; lex->pos < lex->len && lex->text[lex->pos] != '\n'; lex->pos++) {
        if (lex->text[lex->pos] == '\0') {
            lex_fail(lex, token, CONFIG_ZCF_NUL_BYTE, lex->line, column_at(lex, lex->pos));
            return 0;
        }
    }

    return 1;
}

static int skip_blanks(config_zcf *lex, config_zcf_token *token) {
    while (lex->pos < lex->len) {
        char ch = lex->text[lex->pos];

        if (is_blank(ch)) {
            lex->pos++;
            continue;
        }
        if (ch == '\0') {
            lex_fail(lex, token, CONFIG_ZCF_NUL_BYTE, lex->line, column_at(lex, lex->pos));
            return 0;
        }
        if (!has_comment_at(lex, lex->pos)) {
            return 1;
        }

        int closed = lex->text[lex->pos + 1u] == '/' ? skip_line_comment(lex, token)
                                                     : skip_block_comment(lex, token);
        if (!closed) {
            return 0;
        }
    }

    return 1;
}

static void scan_string(config_zcf *lex, config_zcf_token *token) {
    size_t       start  = lex->pos;
    unsigned int column = column_at(lex, start);
    size_t       at     = start + 1u;

    for (; at < lex->len && lex->text[at] != '\n'; at++) {
        char ch = lex->text[at];

        if (ch == '\0') {
            lex_fail(lex, token, CONFIG_ZCF_NUL_BYTE, lex->line, column_at(lex, at));
            return;
        }
        if (ch == '"') {
            make_token(lex, token, CONFIG_ZCF_STRING, start + 1u, at - start - 1u);
            token->column = column;
            lex->pos      = at + 1u;
            return;
        }
        if (ch != '\\') {
            continue;
        }

        char escaped = at + 1u < lex->len ? lex->text[at + 1u] : '\0';
        if (escaped != '"' && escaped != '\\' && escaped != 'n') {
            lex_fail(lex, token,
                     escaped == '\0' || escaped == '\n' ? CONFIG_ZCF_UNTERMINATED_STRING
                                                        : CONFIG_ZCF_BAD_ESCAPE,
                     lex->line, escaped == '\0' || escaped == '\n' ? column : column_at(lex, at));
            return;
        }
        at++;
    }
    lex_fail(lex, token, CONFIG_ZCF_UNTERMINATED_STRING, lex->line, column);
}

static int is_number(const char *text, size_t len) {
    size_t at     = text[0] == '-' ? 1u : 0u;
    size_t whole  = 0;
    size_t either = 0;

    for (; at < len && is_digit(text[at]); at++) {
        whole++;
    }
    either = whole;
    if (at == len) {
        return whole > 0;
    }
    if (text[at] != '.') {
        return 0;
    }
    at++;
    for (; at < len && is_digit(text[at]); at++) {
        either++;
    }

    return at == len && either > whole;
}

static void scan_word(config_zcf *lex, config_zcf_token *token) {
    size_t start = lex->pos;
    size_t at    = start;

    while (at < lex->len && !ends_word(lex, at)) {
        at++;
    }
    make_token(lex, token,
               is_number(lex->text + start, at - start) ? CONFIG_ZCF_NUMBER : CONFIG_ZCF_WORD,
               start, at - start);
    lex->pos = at;
}

static config_zcf_kind punct_kind(char ch) {
    switch (ch) {
        case '{':
            return CONFIG_ZCF_OPEN;
        case '}':
            return CONFIG_ZCF_CLOSE;
        case ';':
            return CONFIG_ZCF_SEMI;
        default:
            return CONFIG_ZCF_COMMA;
    }
}

static void scan(config_zcf *lex, config_zcf_token *token) {
    char ch;

    if (lex->failed) {
        *token = lex->failure;
        return;
    }
    if (!skip_blanks(lex, token)) {
        return;
    }
    if (lex->pos >= lex->len) {
        make_token(lex, token, CONFIG_ZCF_END, lex->len, 0);
        return;
    }

    ch = lex->text[lex->pos];
    if (ch == '\n') {
        make_token(lex, token, CONFIG_ZCF_NEWLINE, lex->pos, 1);
        lex->pos++;
        start_line(lex, lex->pos);
        return;
    }
    if (is_punct(ch)) {
        make_token(lex, token, punct_kind(ch), lex->pos, 1);
        lex->pos++;
        return;
    }
    if (ch == '"') {
        scan_string(lex, token);
        return;
    }
    scan_word(lex, token);
}

void config_zcf_init(config_zcf *lex, const char *text, size_t len) {
    memset(lex, 0, sizeof(*lex));
    lex->text = text;
    lex->len  = len;
    lex->line = 1;

    if (len >= UTF8_BOM_LEN && memcmp(text, UTF8_BOM, UTF8_BOM_LEN) == 0) {
        lex->pos        = UTF8_BOM_LEN;
        lex->line_start = UTF8_BOM_LEN;
    }
}

void config_zcf_next(config_zcf *lex, config_zcf_token *token) {
    if (lex->has_peeked) {
        lex->has_peeked = 0;
        *token          = lex->peeked;
        return;
    }
    scan(lex, token);
}

void config_zcf_peek(config_zcf *lex, config_zcf_token *token) {
    if (!lex->has_peeked) {
        scan(lex, &lex->peeked);
        lex->has_peeked = 1;
    }
    *token = lex->peeked;
}

int config_zcf_unescape(const config_zcf_token *token, char *out, size_t cap, size_t *out_len) {
    size_t used = 0;

    if (token->text.len >= cap) {
        return 0;
    }
    for (size_t at = 0; at < token->text.len; at++) {
        char ch = token->text.data[at];

        if (ch == '\\') {
            at++;
            ch = token->text.data[at] == 'n' ? '\n' : token->text.data[at];
        }
        out[used++] = ch;
    }
    out[used] = '\0';
    *out_len  = used;

    return 1;
}

#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

#define BASE_TEN 10

static zod_mem_area     *g_area;
static zod_cvar_guard_fn g_guard;
static void             *g_guard_ctx;
static zod_cvar_result   g_boot_error;
static const char       *g_boot_name;

static zod_cvar_store *store(void) { return zod_cvar_store_default(); }

static int name_valid(const char *name) {
    size_t length = 0;

    if (!name) {
        return 0;
    }

    for (; name[length]; length++) {
        char c  = name[length];
        int  ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '_';

        if (!ok || length >= ZOD_CVAR_NAME_MAX) {
            return 0;
        }
    }

    return length > 0;
}

static int finite(double value) { return value == value && value - value == 0.0; }

static zod_cvar_result parse_int(const char *text, i64 *out) {
    char *end = NULL;

    if (isspace((unsigned char)text[0])) {
        return ZOD_CVAR_ERR_PARSE;
    }

    errno           = 0;
    long long value = strtoll(text, &end, BASE_TEN);

    if (end == text || *end != '\0') {
        return ZOD_CVAR_ERR_PARSE;
    }
    if (errno == ERANGE) {
        return ZOD_CVAR_ERR_RANGE;
    }

    *out = value;

    return ZOD_CVAR_OK;
}

static zod_cvar_result parse_float(const char *text, f64 *out) {
    char *end = NULL;

    if (isspace((unsigned char)text[0])) {
        return ZOD_CVAR_ERR_PARSE;
    }

    errno        = 0;
    double value = strtod(text, &end);

    if (end == text || *end != '\0') {
        return ZOD_CVAR_ERR_PARSE;
    }
    if (errno == ERANGE && !finite(value)) {
        return ZOD_CVAR_ERR_RANGE;
    }
    if (!finite(value)) {
        return ZOD_CVAR_ERR_PARSE;
    }

    *out = value;

    return ZOD_CVAR_OK;
}

static zod_cvar_result parse_bool(const char *text, i64 *out) {
    if (strcmp(text, "1") == 0 || strcmp(text, "true") == 0) {
        *out = 1;
        return ZOD_CVAR_OK;
    }
    if (strcmp(text, "0") == 0 || strcmp(text, "false") == 0) {
        *out = 0;
        return ZOD_CVAR_OK;
    }

    return ZOD_CVAR_ERR_PARSE;
}

static i64 float_to_int(f64 value) {
    const f64 limit = 9.2e18;

    if (value >= limit) {
        return 0x7FFFFFFFFFFFFFFFLL;
    }
    if (value <= -limit) {
        return -0x7FFFFFFFFFFFFFFFLL - 1;
    }

    return (i64)value;
}

static void cache_numbers(zod_cvar *cvar, i64 int_value, f64 float_value) {
    zod_atomic_i64_store_relaxed(&cvar->int_value, int_value);
    zod_atomic_f64_store_relaxed(&cvar->float_value, float_value);
}

static void cache_int(zod_cvar *cvar, i64 value) { cache_numbers(cvar, value, (f64)value); }

static void cache_float(zod_cvar *cvar, f64 value) {
    cache_numbers(cvar, float_to_int(value), value);
}

static void cache_text(zod_cvar *cvar, const char *text) {
    i64 int_value   = 0;
    f64 float_value = 0.0;

    if (parse_int(text, &int_value) != ZOD_CVAR_OK) {
        int_value = 0;
    }
    if (parse_float(text, &float_value) != ZOD_CVAR_OK) {
        float_value = 0.0;
    }

    cache_numbers(cvar, int_value, float_value);
}

static int has_range_int(const zod_cvar *cvar) { return cvar->u.num.min < cvar->u.num.max; }

static int has_range_float(const zod_cvar *cvar) { return cvar->u.real.min < cvar->u.real.max; }

static void fill(zod_cvar *cvar, const char *name, zod_cvar_type type, unsigned int flags,
                 const char *help, zod_cvar_origin origin) {
    memset(cvar, 0, sizeof(*cvar));

    cvar->node.name   = name;
    cvar->node.origin = origin;
    cvar->type        = type;
    cvar->help        = help;

    zod_atomic_u32_store_relaxed(&cvar->flags, flags);
    zod_atomic_u32_store_relaxed(&cvar->modified, 0);
}

static void fill_int(zod_cvar *cvar, long long def, long long min, long long max) {
    cvar->u.num.min = min;
    cvar->u.num.max = max;
    cvar->u.num.def = def;
    cache_int(cvar, def);
}

static void fill_bool(zod_cvar *cvar, int def) {
    cvar->u.num.def = def ? 1 : 0;
    cache_int(cvar, cvar->u.num.def);
}

static void fill_float(zod_cvar *cvar, double def, double min, double max) {
    cvar->u.real.min = min;
    cvar->u.real.max = max;
    cvar->u.real.def = def;
    cache_float(cvar, def);
}

static void fill_static_string(zod_cvar *cvar, const char *def) {
    cvar->u.str.def  = def ? def : "";
    cvar->u.str.text = (char *)(uintptr_t)cvar->u.str.def;
    cache_text(cvar, cvar->u.str.def);
}

static void record_boot_error(zod_cvar_result result, const char *name) {
    if (g_boot_error != ZOD_CVAR_OK) {
        return;
    }

    g_boot_error = result;
    g_boot_name  = name;
}

static void register_static(zod_cvar *cvar) {
    const char *name = cvar->node.name;

    if (!name_valid(name)) {
        record_boot_error(ZOD_CVAR_ERR_NAME, name);
        return;
    }

    zod_cvar_result result = zod_cvar_store_insert(store(), &cvar->node, NULL);

    if (result != ZOD_CVAR_OK) {
        record_boot_error(result, name);
    }
}

zod_cvar_result zod_cvar_boot_error(const char **name) {
    if (name) {
        *name = g_boot_name;
    }

    return g_boot_error;
}

void zod_cvar_init_int(zod_cvar *cvar, const char *name, long long def, unsigned int flags,
                       long long min, long long max, const char *help) {
    fill(cvar, name, ZOD_CVAR_TYPE_INT, flags, help, ZOD_CVAR_ORIGIN_STATIC);
    fill_int(cvar, def, min, max);
    register_static(cvar);
}

void zod_cvar_init_bool(zod_cvar *cvar, const char *name, int def, unsigned int flags,
                        const char *help) {
    fill(cvar, name, ZOD_CVAR_TYPE_BOOL, flags, help, ZOD_CVAR_ORIGIN_STATIC);
    fill_bool(cvar, def);
    register_static(cvar);
}

void zod_cvar_init_float(zod_cvar *cvar, const char *name, double def, unsigned int flags,
                         double min, double max, const char *help) {
    fill(cvar, name, ZOD_CVAR_TYPE_FLOAT, flags, help, ZOD_CVAR_ORIGIN_STATIC);
    fill_float(cvar, def, min, max);
    register_static(cvar);
}

void zod_cvar_init_string(zod_cvar *cvar, const char *name, const char *def, unsigned int flags,
                          const char *help) {
    fill(cvar, name, ZOD_CVAR_TYPE_STRING, flags, help, ZOD_CVAR_ORIGIN_STATIC);
    fill_static_string(cvar, def);
    register_static(cvar);
}

static zod_cvar *make_runtime(const char *name, zod_cvar_type type, unsigned int flags,
                              const char *help) {
    if (!g_area || !name_valid(name) || zod_cvar_store_find(store(), name)) {
        return NULL;
    }

    zod_cvar *cvar = zod_area_alloc_aligned(g_area, sizeof(*cvar), sizeof(void *));
    char     *copy = zod_area_alloc_aligned(g_area, strlen(name) + 1, 1);

    if (!cvar || !copy) {
        return NULL;
    }

    memcpy(copy, name, strlen(name) + 1);
    fill(cvar, copy, type, flags, help, ZOD_CVAR_ORIGIN_RUNTIME);

    return cvar;
}

static zod_cvar *publish(zod_cvar *cvar) {
    if (!cvar || zod_cvar_store_insert(store(), &cvar->node, NULL) != ZOD_CVAR_OK) {
        return NULL;
    }

    return cvar;
}

zod_cvar *zod_cvar_create_int(const char *name, long long def, unsigned int flags, long long min,
                              long long max, const char *help) {
    zod_cvar *cvar = make_runtime(name, ZOD_CVAR_TYPE_INT, flags, help);

    if (!cvar) {
        return NULL;
    }

    fill_int(cvar, def, min, max);

    return publish(cvar);
}

zod_cvar *zod_cvar_create_bool(const char *name, int def, unsigned int flags, const char *help) {
    zod_cvar *cvar = make_runtime(name, ZOD_CVAR_TYPE_BOOL, flags, help);

    if (!cvar) {
        return NULL;
    }

    fill_bool(cvar, def);

    return publish(cvar);
}

zod_cvar *zod_cvar_create_float(const char *name, double def, unsigned int flags, double min,
                                double max, const char *help) {
    zod_cvar *cvar = make_runtime(name, ZOD_CVAR_TYPE_FLOAT, flags, help);

    if (!cvar) {
        return NULL;
    }

    fill_float(cvar, def, min, max);

    return publish(cvar);
}

zod_cvar *zod_cvar_create_string(const char *name, const char *def, unsigned int flags,
                                 const char *help) {
    const char *start = def ? def : "";

    if (strlen(start) >= ZOD_CVAR_TEXT_MAX) {
        return NULL;
    }

    zod_cvar *cvar = make_runtime(name, ZOD_CVAR_TYPE_STRING, flags, help);
    char     *text = cvar ? zod_area_alloc_aligned(g_area, ZOD_CVAR_TEXT_MAX, 1) : NULL;

    if (!text) {
        return NULL;
    }

    char *def_copy = zod_area_alloc_aligned(g_area, strlen(start) + 1, 1);

    if (!def_copy) {
        return NULL;
    }

    strcpy(def_copy, start);
    strcpy(text, start);
    cvar->u.str.def      = def_copy;
    cvar->u.str.text     = text;
    cvar->u.str.text_cap = ZOD_CVAR_TEXT_MAX;
    cache_text(cvar, text);

    return publish(cvar);
}

zod_cvar *zod_cvar_find(const char *name) { return (zod_cvar *)zod_cvar_store_find(store(), name); }

typedef struct parsed {
    i64 int_value;
    f64 float_value;
} parsed;

static zod_cvar_result parse_number(const zod_cvar *cvar, const char *text, parsed *out) {
    zod_cvar_result result;

    switch (cvar->type) {
        case ZOD_CVAR_TYPE_BOOL:
            result           = parse_bool(text, &out->int_value);
            out->float_value = (f64)out->int_value;
            return result;

        case ZOD_CVAR_TYPE_FLOAT:
            result = parse_float(text, &out->float_value);
            if (result != ZOD_CVAR_OK) {
                return result;
            }
            if (has_range_float(cvar) &&
                (out->float_value < cvar->u.real.min || out->float_value > cvar->u.real.max)) {
                return ZOD_CVAR_ERR_RANGE;
            }
            out->int_value = float_to_int(out->float_value);
            return ZOD_CVAR_OK;

        case ZOD_CVAR_TYPE_INT:
        case ZOD_CVAR_TYPE_STRING:
            break;
    }

    result = parse_int(text, &out->int_value);
    if (result != ZOD_CVAR_OK) {
        return result;
    }
    if (has_range_int(cvar) &&
        (out->int_value < cvar->u.num.min || out->int_value > cvar->u.num.max)) {
        return ZOD_CVAR_ERR_RANGE;
    }
    out->float_value = (f64)out->int_value;

    return ZOD_CVAR_OK;
}

static int unchanged_number(const zod_cvar *cvar, const parsed *value) {
    if (cvar->type == ZOD_CVAR_TYPE_FLOAT) {
        return zod_atomic_f64_load_relaxed(&cvar->float_value) == value->float_value;
    }

    return zod_atomic_i64_load_relaxed(&cvar->int_value) == value->int_value;
}

static zod_cvar_result store_text(zod_cvar *cvar, const char *text) {
    if (cvar->u.str.text_cap == 0) {
        char *buffer = NULL;

        if (!g_area) {
            return ZOD_CVAR_ERR_STATE;
        }

        buffer = zod_area_alloc_aligned(g_area, ZOD_CVAR_TEXT_MAX, 1);
        if (!buffer) {
            return ZOD_CVAR_ERR_FULL;
        }

        cvar->u.str.text     = buffer;
        cvar->u.str.text_cap = ZOD_CVAR_TEXT_MAX;
    }

    strcpy(cvar->u.str.text, text);
    cache_text(cvar, text);

    return ZOD_CVAR_OK;
}

static void announce(zod_cvar *cvar) {
    zod_atomic_u32_store_release(&cvar->modified, 1);

    if (cvar->on_change) {
        cvar->on_change(cvar, cvar->on_change_ctx);
    }
}

static zod_cvar_result commit(zod_cvar *cvar, const char *text, const parsed *value,
                              unsigned int src) {
    int is_string = cvar->type == ZOD_CVAR_TYPE_STRING;

    if (g_guard && !g_guard(cvar, src, g_guard_ctx)) {
        return ZOD_CVAR_ERR_DENIED;
    }
    if (is_string && strcmp(cvar->u.str.text, text) == 0) {
        return ZOD_CVAR_OK;
    }
    if (!is_string && unchanged_number(cvar, value)) {
        return ZOD_CVAR_OK;
    }

    if (is_string) {
        zod_cvar_result result = store_text(cvar, text);

        if (result != ZOD_CVAR_OK) {
            return result;
        }
    } else {
        cache_numbers(cvar, value->int_value, value->float_value);
    }

    announce(cvar);

    return ZOD_CVAR_OK;
}

zod_cvar_result zod_cvar_set(zod_cvar *cvar, const char *text, unsigned int src) {
    parsed          value = { 0, 0.0 };
    zod_cvar_result result;

    if (!cvar || !text) {
        return ZOD_CVAR_ERR_ARG;
    }

    if (cvar->type == ZOD_CVAR_TYPE_STRING) {
        result = strlen(text) >= ZOD_CVAR_TEXT_MAX ? ZOD_CVAR_ERR_RANGE : ZOD_CVAR_OK;
    } else {
        result = parse_number(cvar, text, &value);
    }
    if (result != ZOD_CVAR_OK) {
        return result;
    }

    return commit(cvar, text, &value, src);
}

zod_cvar_result zod_cvar_reset(zod_cvar *cvar, unsigned int src) {
    parsed      value = { 0, 0.0 };
    const char *text  = NULL;

    if (!cvar) {
        return ZOD_CVAR_ERR_ARG;
    }

    switch (cvar->type) {
        case ZOD_CVAR_TYPE_INT:
        case ZOD_CVAR_TYPE_BOOL:
            value.int_value   = cvar->u.num.def;
            value.float_value = (f64)cvar->u.num.def;
            break;

        case ZOD_CVAR_TYPE_FLOAT:
            value.float_value = cvar->u.real.def;
            value.int_value   = float_to_int(cvar->u.real.def);
            break;

        case ZOD_CVAR_TYPE_STRING:
            text = cvar->u.str.def;
            break;
    }

    return commit(cvar, text, &value, src);
}

zod_cvar_result zod_cvar_set_named(const char *name, const char *text, unsigned int src) {
    if (!name || !text) {
        return ZOD_CVAR_ERR_ARG;
    }

    zod_cvar *cvar = zod_cvar_find(name);

    if (!cvar) {
        return ZOD_CVAR_ERR_UNKNOWN;
    }

    return zod_cvar_set(cvar, text, src);
}

void zod_cvar_flags_add(zod_cvar *cvar, unsigned int bits) {
    unsigned int old = zod_atomic_u32_load_relaxed(&cvar->flags);

    while (!zod_atomic_u32_cas_acquire_release(&cvar->flags, &old, old | bits)) {
    }
}

typedef struct each_ctx {
    unsigned int     mask;
    zod_cvar_each_fn fn;
    void            *ctx;
} each_ctx;

static void each_node(zod_cvar_node *node, void *ctx) {
    each_ctx *state = (each_ctx *)ctx;
    zod_cvar *cvar  = (zod_cvar *)node;

    if (state->mask == 0 || (zod_cvar_get_flags(cvar) & state->mask)) {
        state->fn(cvar, state->ctx);
    }
}

void zod_cvar_each(unsigned int flag_mask, zod_cvar_each_fn fn, void *ctx) {
    each_ctx state = { flag_mask, fn, ctx };

    if (!fn) {
        return;
    }

    zod_cvar_store_each(store(), each_node, &state);
}

void zod_cvar_clear_modified(zod_cvar *cvar) { zod_atomic_u32_store_release(&cvar->modified, 0); }

void zod_cvar_on_change(zod_cvar *cvar, zod_cvar_change_fn fn, void *ctx) {
    cvar->on_change     = fn;
    cvar->on_change_ctx = fn ? ctx : NULL;
}

void zod_cvar_guard_set(zod_cvar_guard_fn fn, void *ctx) {
    g_guard     = fn;
    g_guard_ctx = fn ? ctx : NULL;
}

zod_cvar_result zod_cvar_init(const zod_cvar_cfg *cfg) {
    if (!cfg || !cfg->area) {
        return ZOD_CVAR_ERR_ARG;
    }
    if (g_area) {
        return ZOD_CVAR_ERR_STATE;
    }

    g_area = cfg->area;

    return ZOD_CVAR_OK;
}

static void restore_static(zod_cvar_node *node, void *ctx) {
    zod_cvar *cvar = (zod_cvar *)node;

    (void)ctx;

    switch (cvar->type) {
        case ZOD_CVAR_TYPE_INT:
        case ZOD_CVAR_TYPE_BOOL:
            cache_int(cvar, cvar->u.num.def);
            break;

        case ZOD_CVAR_TYPE_FLOAT:
            cache_float(cvar, cvar->u.real.def);
            break;

        case ZOD_CVAR_TYPE_STRING:
            cvar->u.str.text     = (char *)(uintptr_t)cvar->u.str.def;
            cvar->u.str.text_cap = 0;
            cache_text(cvar, cvar->u.str.def);
            break;
    }

    zod_atomic_u32_store_release(&cvar->modified, 0);
}

void zod_cvar_shutdown(void) {
    zod_cvar_store_reset(store());
    zod_cvar_store_each(store(), restore_static, NULL);

    g_guard     = NULL;
    g_guard_ctx = NULL;
    g_area      = NULL;
}

#include <string.h>

static zod_cvar_store g_default;

zod_cvar_store *zod_cvar_store_default(void) { return &g_default; }

zod_cvar_result zod_cvar_store_insert(zod_cvar_store *store, zod_cvar_node *node,
                                      zod_cvar_node **existing) {
    if (!store || !node || !node->name) {
        return ZOD_CVAR_ERR_ARG;
    }

    zod_cvar_node **found = zod_hash_table_zod_cvar_nodes_get(&store->table, node->name);

    if (found) {
        if (existing) {
            *existing = *found;
        }

        return ZOD_CVAR_ERR_EXISTS;
    }
    if (store->table.count >= ZOD_CVAR_MAX_ENTRIES) {
        return ZOD_CVAR_ERR_FULL;
    }

    zod_hash_table_zod_cvar_nodes_put(&store->table, node->name, node);

    return ZOD_CVAR_OK;
}

zod_cvar_node *zod_cvar_store_find(const zod_cvar_store *store, const char *name) {
    if (!store || !name) {
        return NULL;
    }

    unsigned int pos = zod_hash_table_zod_cvar_nodes_find(&store->table, name);

    return pos == ZOD_HASH_NONE ? NULL : store->table.values[pos];
}

void zod_cvar_store_each(const zod_cvar_store *store, zod_cvar_node_fn fn, void *ctx) {
    if (!store || !fn) {
        return;
    }

    for (unsigned int i = 0; i < store->table.count; i++) {
        fn(store->table.values[i], ctx);
    }
}

unsigned int zod_cvar_store_count(const zod_cvar_store *store) {
    return store ? store->table.count : 0;
}

void zod_cvar_store_reset(zod_cvar_store *store) {
    if (!store) {
        return;
    }

    zod_cvar_node *kept[ZOD_CVAR_MAX_ENTRIES];
    unsigned int   kept_count = 0;

    for (unsigned int i = 0; i < store->table.count; i++) {
        if (store->table.values[i]->origin == ZOD_CVAR_ORIGIN_STATIC) {
            kept[kept_count++] = store->table.values[i];
        }
    }

    memset(store, 0, sizeof(*store));

    for (unsigned int i = 0; i < kept_count; i++) {
        zod_hash_table_zod_cvar_nodes_put(&store->table, kept[i]->name, kept[i]);
    }
}

#include <stdint.h>
#include <string.h>

#define CHAIN_END   0u
#define MIN_BUCKETS 2u
#define PERCENT     100u

unsigned int zod_hash_index_buckets(unsigned int cap) {
    unsigned int buckets = MIN_BUCKETS;

    if (cap == 0 || cap > ZOD_HASH_INDEX_MAX_CAP) {
        return 0;
    }

    while (buckets < cap) {
        buckets <<= 1;
    }

    return buckets;
}

size_t zod_hash_index_bytes(unsigned int cap) {
    unsigned int buckets = zod_hash_index_buckets(cap);

    if (buckets == 0) {
        return 0;
    }

    return ((size_t)cap + buckets) * sizeof(unsigned int);
}

zod_hash_result zod_hash_index_attach(zod_hash_index *idx, unsigned int *heads,
                                      unsigned int buckets, unsigned int *next, unsigned int cap) {
    if (!idx || !heads || !next || cap == 0 || cap > ZOD_HASH_INDEX_MAX_CAP) {
        return ZOD_HASH_ERR_ARG;
    }
    if (buckets < MIN_BUCKETS || (buckets & (buckets - 1)) != 0) {
        return ZOD_HASH_ERR_ARG;
    }

    idx->heads     = heads;
    idx->next      = next;
    idx->hash_mask = buckets - 1;
    idx->cap       = cap;
    zod_hash_index_clear(idx);

    return ZOD_HASH_OK;
}

zod_hash_result zod_hash_index_init(zod_hash_index *idx, void *mem, size_t mem_bytes,
                                    unsigned int cap) {
    size_t       need    = zod_hash_index_bytes(cap);
    unsigned int buckets = zod_hash_index_buckets(cap);

    if (!idx || !mem || need == 0 || (uintptr_t)mem % sizeof(unsigned int) != 0) {
        return ZOD_HASH_ERR_ARG;
    }
    if (mem_bytes < need) {
        return ZOD_HASH_ERR_SIZE;
    }

    unsigned int *next  = (unsigned int *)mem;
    unsigned int *heads = next + cap;

    return zod_hash_index_attach(idx, heads, buckets, next, cap);
}

void zod_hash_index_clear(zod_hash_index *idx) {
    memset(idx->heads, 0, ((size_t)idx->hash_mask + 1) * sizeof(*idx->heads));
}

void zod_hash_index_add(zod_hash_index *idx, unsigned int hash, unsigned int position) {
    unsigned int bucket = hash & idx->hash_mask;

    strict_assert(position < idx->cap);

    idx->next[position] = idx->heads[bucket];
    idx->heads[bucket]  = position + 1;
}

void zod_hash_index_remove(zod_hash_index *idx, unsigned int hash, unsigned int position) {
    unsigned int *link = &idx->heads[hash & idx->hash_mask];

    while (*link != CHAIN_END) {
        if (*link == position + 1) {
            *link               = idx->next[position];
            idx->next[position] = CHAIN_END;
            return;
        }

        link = &idx->next[*link - 1];
    }
}

void zod_hash_index_move(zod_hash_index *idx, unsigned int hash, unsigned int from,
                         unsigned int to) {
    unsigned int *link = &idx->heads[hash & idx->hash_mask];

    strict_assert(to < idx->cap);

    while (*link != CHAIN_END) {
        if (*link == from + 1) {
            *link           = to + 1;
            idx->next[to]   = idx->next[from];
            idx->next[from] = CHAIN_END;
            return;
        }

        link = &idx->next[*link - 1];
    }
}

static unsigned int chain_length(const zod_hash_index *idx, unsigned int bucket) {
    unsigned int length = 0;

    for (unsigned int slot = idx->heads[bucket]; slot != CHAIN_END; slot = idx->next[slot - 1]) {
        length++;
    }

    return length;
}

unsigned int zod_hash_index_spread(const zod_hash_index *idx) {
    unsigned int       buckets = idx->hash_mask + 1;
    unsigned long long total   = 0;
    unsigned long long error   = 0;

    for (unsigned int b = 0; b < buckets; b++) {
        total += chain_length(idx, b);
    }
    if (total <= 1) {
        return PERCENT;
    }

    unsigned long long average = total / buckets;

    for (unsigned int b = 0; b < buckets; b++) {
        unsigned long long length = chain_length(idx, b);
        unsigned long long diff   = length > average ? length - average : average - length;

        if (diff > 1) {
            error += diff - 1;
        }
    }

    unsigned long long lost = error * PERCENT / total;

    return lost >= PERCENT ? 0 : (unsigned int)(PERCENT - lost);
}
#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
    #define NOMINMAX
#endif

#include <windows.h>

#define MAX_CHUNK 0x40000000u

struct win32_file {
    HANDLE        handle;
    zod_file_mode mode;
    int           is_open;
};

typedef char file_storage_fits[sizeof(struct win32_file) <= ZOD_FILE_STORAGE_SIZE ? 1 : -1];
typedef char file_storage_aligned[sizeof(unsigned long long) >= sizeof(HANDLE) ? 1 : -1];

ZOD_STATIC_INLINE struct win32_file *file_impl(zod_file *f) {
    return (struct win32_file *)f->storage;
}

static int widen(const char *path, wchar_t *out, int cap) {
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, out, cap);

    return n > 0;
}

zod_file_result zod_file_open(zod_file *f, const char *path, zod_file_mode mode) {
    if (!f || !path) {
        return ZOD_FILE_ERR_ARG;
    }

    DWORD access;
    DWORD disposition;
    switch (mode) {
        case ZOD_FILE_READ:
            access      = GENERIC_READ;
            disposition = OPEN_EXISTING;
            break;
        case ZOD_FILE_WRITE:
            access      = GENERIC_WRITE;
            disposition = CREATE_ALWAYS;
            break;
        case ZOD_FILE_APPEND:
            access      = FILE_APPEND_DATA;
            disposition = OPEN_ALWAYS;
            break;
        default:
            return ZOD_FILE_ERR_ARG;
    }

    struct win32_file *w = file_impl(f);
    if (w->is_open) {
        return ZOD_FILE_ERR_STATE;
    }

    wchar_t wide[MAX_PATH * 2];
    if (!widen(path, wide, (int)(sizeof(wide) / sizeof(wide[0])))) {
        return ZOD_FILE_ERR_OPEN;
    }

    HANDLE h = CreateFileW(wide, access, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, disposition, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        return ZOD_FILE_ERR_OPEN;
    }

    w->handle  = h;
    w->mode    = mode;
    w->is_open = 1;

    return ZOD_FILE_OK;
}

zod_file_result zod_file_read(zod_file *f, void *buf, size_t len, size_t *out_read) {
    if (out_read) {
        *out_read = 0;
    }
    if (!f || (!buf && len)) {
        return ZOD_FILE_ERR_ARG;
    }

    struct win32_file *w = file_impl(f);
    if (!w->is_open || w->mode != ZOD_FILE_READ) {
        return ZOD_FILE_ERR_STATE;
    }

    size_t done = 0;
    while (done < len) {
        size_t want = len - done;
        DWORD  got  = 0;
        DWORD  ask  = want > MAX_CHUNK ? MAX_CHUNK : (DWORD)want;

        if (!ReadFile(w->handle, (char *)buf + done, ask, &got, NULL)) {
            return ZOD_FILE_ERR_IO;
        }
        if (got == 0) {
            break;
        }

        done += got;
    }

    if (out_read) {
        *out_read = done;
    }

    return ZOD_FILE_OK;
}

zod_file_result zod_file_write(zod_file *f, const void *buf, size_t len) {
    if (!f || (!buf && len)) {
        return ZOD_FILE_ERR_ARG;
    }

    struct win32_file *w = file_impl(f);
    if (!w->is_open || w->mode == ZOD_FILE_READ) {
        return ZOD_FILE_ERR_STATE;
    }

    size_t done = 0;
    while (done < len) {
        size_t want = len - done;
        DWORD  put  = 0;
        DWORD  ask  = want > MAX_CHUNK ? MAX_CHUNK : (DWORD)want;

        if (!WriteFile(w->handle, (const char *)buf + done, ask, &put, NULL) || put == 0) {
            return ZOD_FILE_ERR_IO;
        }

        done += put;
    }

    return ZOD_FILE_OK;
}

zod_file_result zod_file_flush(zod_file *f) {
    if (!f) {
        return ZOD_FILE_ERR_ARG;
    }

    struct win32_file *w = file_impl(f);
    if (!w->is_open) {
        return ZOD_FILE_ERR_STATE;
    }

    return FlushFileBuffers(w->handle) ? ZOD_FILE_OK : ZOD_FILE_ERR_IO;
}

zod_file_result zod_file_seek(zod_file *f, unsigned long long offset) {
    if (!f) {
        return ZOD_FILE_ERR_ARG;
    }

    struct win32_file *w = file_impl(f);
    if (!w->is_open || w->mode == ZOD_FILE_APPEND) {
        return ZOD_FILE_ERR_STATE;
    }

    LARGE_INTEGER pos;
    pos.QuadPart = (LONGLONG)offset;

    return SetFilePointerEx(w->handle, pos, NULL, FILE_BEGIN) ? ZOD_FILE_OK : ZOD_FILE_ERR_IO;
}

zod_file_result zod_file_size(zod_file *f, unsigned long long *out_size) {
    if (!f || !out_size) {
        return ZOD_FILE_ERR_ARG;
    }

    struct win32_file *w = file_impl(f);
    if (!w->is_open) {
        return ZOD_FILE_ERR_STATE;
    }

    LARGE_INTEGER size;
    if (!GetFileSizeEx(w->handle, &size)) {
        return ZOD_FILE_ERR_IO;
    }

    *out_size = (unsigned long long)size.QuadPart;

    return ZOD_FILE_OK;
}

void zod_file_close(zod_file *f) {
    if (!f) {
        return;
    }

    struct win32_file *w = file_impl(f);
    if (!w->is_open) {
        return;
    }

    CloseHandle(w->handle);
    w->handle  = INVALID_HANDLE_VALUE;
    w->is_open = 0;
}
#else

#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#define FILE_PERM 0644
#define NO_FD     (-1)

struct posix_file {
    int           fd;
    zod_file_mode mode;
    int           is_open;
};

typedef char file_storage_fits[sizeof(struct posix_file) <= ZOD_FILE_STORAGE_SIZE ? 1 : -1];

ZOD_STATIC_INLINE struct posix_file *file_impl(zod_file *f) {
    return (struct posix_file *)f->storage;
}

static int open_flags(zod_file_mode mode) {
    switch (mode) {
        case ZOD_FILE_READ:
            return O_RDONLY;
        case ZOD_FILE_WRITE:
            return O_WRONLY | O_CREAT | O_TRUNC;
        case ZOD_FILE_APPEND:
            return O_WRONLY | O_CREAT | O_APPEND;
    }

    return -1;
}

zod_file_result zod_file_open(zod_file *f, const char *path, zod_file_mode mode) {
    if (!f || !path) {
        return ZOD_FILE_ERR_ARG;
    }

    int flags = open_flags(mode);
    if (flags < 0) {
        return ZOD_FILE_ERR_ARG;
    }

    struct posix_file *p = file_impl(f);
    if (p->is_open) {
        return ZOD_FILE_ERR_STATE;
    }

    int fd;
    do {
        fd = open(path, flags | O_CLOEXEC, FILE_PERM);
    } while (fd < 0 && errno == EINTR);

    if (fd < 0) {
        return ZOD_FILE_ERR_OPEN;
    }

    p->fd      = fd;
    p->mode    = mode;
    p->is_open = 1;

    return ZOD_FILE_OK;
}

zod_file_result zod_file_read(zod_file *f, void *buf, size_t len, size_t *out_read) {
    if (out_read) {
        *out_read = 0;
    }
    if (!f || (!buf && len)) {
        return ZOD_FILE_ERR_ARG;
    }

    struct posix_file *p = file_impl(f);
    if (!p->is_open || p->mode != ZOD_FILE_READ) {
        return ZOD_FILE_ERR_STATE;
    }

    size_t done = 0;
    while (done < len) {
        ssize_t n = read(p->fd, (char *)buf + done, len - done);
        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n < 0) {
            return ZOD_FILE_ERR_IO;
        }
        if (n == 0) {
            break;
        }

        done += (size_t)n;
    }

    if (out_read) {
        *out_read = done;
    }

    return ZOD_FILE_OK;
}

zod_file_result zod_file_write(zod_file *f, const void *buf, size_t len) {
    if (!f || (!buf && len)) {
        return ZOD_FILE_ERR_ARG;
    }

    struct posix_file *p = file_impl(f);
    if (!p->is_open || p->mode == ZOD_FILE_READ) {
        return ZOD_FILE_ERR_STATE;
    }

    size_t done = 0;
    while (done < len) {
        ssize_t n = write(p->fd, (const char *)buf + done, len - done);
        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n <= 0) {
            return ZOD_FILE_ERR_IO;
        }

        done += (size_t)n;
    }

    return ZOD_FILE_OK;
}

zod_file_result zod_file_flush(zod_file *f) {
    if (!f) {
        return ZOD_FILE_ERR_ARG;
    }

    struct posix_file *p = file_impl(f);
    if (!p->is_open) {
        return ZOD_FILE_ERR_STATE;
    }

    return fsync(p->fd) == 0 ? ZOD_FILE_OK : ZOD_FILE_ERR_IO;
}

zod_file_result zod_file_seek(zod_file *f, unsigned long long offset) {
    if (!f) {
        return ZOD_FILE_ERR_ARG;
    }

    struct posix_file *p = file_impl(f);
    if (!p->is_open || p->mode == ZOD_FILE_APPEND) {
        return ZOD_FILE_ERR_STATE;
    }

    off_t pos = lseek(p->fd, (off_t)offset, SEEK_SET);

    return pos == (off_t)offset ? ZOD_FILE_OK : ZOD_FILE_ERR_IO;
}

zod_file_result zod_file_size(zod_file *f, unsigned long long *out_size) {
    if (!f || !out_size) {
        return ZOD_FILE_ERR_ARG;
    }

    struct posix_file *p = file_impl(f);
    if (!p->is_open) {
        return ZOD_FILE_ERR_STATE;
    }

    struct stat st;
    if (fstat(p->fd, &st) != 0) {
        return ZOD_FILE_ERR_IO;
    }

    *out_size = (unsigned long long)st.st_size;

    return ZOD_FILE_OK;
}

void zod_file_close(zod_file *f) {
    if (!f) {
        return;
    }

    struct posix_file *p = file_impl(f);
    if (!p->is_open) {
        return;
    }

    close(p->fd);
    p->fd      = NO_FD;
    p->is_open = 0;
}
#endif

#include <string.h>

#define BITS_PER_BYTE 8u
#define MAX_VALUE_LEN 8u

typedef char float_is_4[sizeof(float) == 4 ? 1 : -1];
typedef char double_is_8[sizeof(double) == 8 ? 1 : -1];

static zod_file_result read_exact(zod_file *f, void *buf, size_t len) {
    size_t          got    = 0;
    zod_file_result result = zod_file_read(f, buf, len, &got);

    if (result != ZOD_FILE_OK) {
        return result;
    }

    return got == len ? ZOD_FILE_OK : ZOD_FILE_EOF;
}

static zod_file_result read_le(zod_file *f, u64 *out, size_t size) {
    unsigned char bytes[MAX_VALUE_LEN];
    u64           value = 0;

    if (!out) {
        return ZOD_FILE_ERR_ARG;
    }

    zod_file_result result = read_exact(f, bytes, size);
    if (result != ZOD_FILE_OK) {
        return result;
    }

    for (size_t i = 0; i < size; i++) {
        value |= (u64)bytes[i] << (i * BITS_PER_BYTE);
    }

    *out = value;

    return ZOD_FILE_OK;
}

zod_file_result zod_file_read_u8(zod_file *f, u8 *out) {
    u64             value;
    zod_file_result result = out ? read_le(f, &value, sizeof(u8)) : ZOD_FILE_ERR_ARG;

    if (result == ZOD_FILE_OK) {
        *out = (u8)value;
    }

    return result;
}

zod_file_result zod_file_read_u16(zod_file *f, u16 *out) {
    u64             value;
    zod_file_result result = out ? read_le(f, &value, sizeof(u16)) : ZOD_FILE_ERR_ARG;

    if (result == ZOD_FILE_OK) {
        *out = (u16)value;
    }

    return result;
}

zod_file_result zod_file_read_u32(zod_file *f, u32 *out) {
    u64             value;
    zod_file_result result = out ? read_le(f, &value, sizeof(u32)) : ZOD_FILE_ERR_ARG;

    if (result == ZOD_FILE_OK) {
        *out = (u32)value;
    }

    return result;
}

zod_file_result zod_file_read_u64(zod_file *f, u64 *out) { return read_le(f, out, sizeof(u64)); }

zod_file_result zod_file_read_i8(zod_file *f, i8 *out) {
    if (!out) {
        return ZOD_FILE_ERR_ARG;
    }

    u8              value;
    zod_file_result result = zod_file_read_u8(f, &value);

    if (result == ZOD_FILE_OK) {
        *out = (i8)value;
    }

    return result;
}

zod_file_result zod_file_read_i16(zod_file *f, i16 *out) {
    if (!out) {
        return ZOD_FILE_ERR_ARG;
    }

    u16             value;
    zod_file_result result = zod_file_read_u16(f, &value);

    if (result == ZOD_FILE_OK) {
        *out = (i16)value;
    }

    return result;
}

zod_file_result zod_file_read_i32(zod_file *f, i32 *out) {
    if (!out) {
        return ZOD_FILE_ERR_ARG;
    }

    u32             value;
    zod_file_result result = zod_file_read_u32(f, &value);

    if (result == ZOD_FILE_OK) {
        *out = (i32)value;
    }

    return result;
}

zod_file_result zod_file_read_i64(zod_file *f, i64 *out) {
    if (!out) {
        return ZOD_FILE_ERR_ARG;
    }

    u64             value;
    zod_file_result result = zod_file_read_u64(f, &value);

    if (result == ZOD_FILE_OK) {
        *out = (i64)value;
    }

    return result;
}

zod_file_result zod_file_read_f32(zod_file *f, float *out) {
    if (!out) {
        return ZOD_FILE_ERR_ARG;
    }

    u32             bits;
    zod_file_result result = zod_file_read_u32(f, &bits);

    if (result == ZOD_FILE_OK) {
        memcpy(out, &bits, sizeof(*out));
    }

    return result;
}

zod_file_result zod_file_read_f64(zod_file *f, double *out) {
    if (!out) {
        return ZOD_FILE_ERR_ARG;
    }

    u64             bits;
    zod_file_result result = zod_file_read_u64(f, &bits);

    if (result == ZOD_FILE_OK) {
        memcpy(out, &bits, sizeof(*out));
    }

    return result;
}

zod_file_result zod_file_read_bool(zod_file *f, bool *out) {
    if (!out) {
        return ZOD_FILE_ERR_ARG;
    }

    u8              value;
    zod_file_result result = zod_file_read_u8(f, &value);

    if (result == ZOD_FILE_OK) {
        *out = value != 0;
    }

    return result;
}

zod_file_result zod_file_read_string(zod_file *f, char *buf, size_t cap, size_t len) {
    if (!buf || len >= cap) {
        return ZOD_FILE_ERR_ARG;
    }

    zod_file_result result = read_exact(f, buf, len);
    if (result != ZOD_FILE_OK) {
        return result;
    }

    buf[len] = '\0';

    return ZOD_FILE_OK;
}

#include <string.h>

#define BITS_PER_BYTE 8u
#define MAX_VALUE_LEN 8u

typedef char float_is_4[sizeof(float) == 4 ? 1 : -1];
typedef char double_is_8[sizeof(double) == 8 ? 1 : -1];

static zod_file_result write_le(zod_file *f, u64 value, size_t size) {
    unsigned char bytes[MAX_VALUE_LEN];

    for (size_t i = 0; i < size; i++) {
        bytes[i] = (unsigned char)(value >> (i * BITS_PER_BYTE));
    }

    return zod_file_write(f, bytes, size);
}

zod_file_result zod_file_write_u8(zod_file *f, u8 value) { return write_le(f, value, sizeof(u8)); }

zod_file_result zod_file_write_u16(zod_file *f, u16 value) {
    return write_le(f, value, sizeof(u16));
}

zod_file_result zod_file_write_u32(zod_file *f, u32 value) {
    return write_le(f, value, sizeof(u32));
}

zod_file_result zod_file_write_u64(zod_file *f, u64 value) {
    return write_le(f, value, sizeof(u64));
}

zod_file_result zod_file_write_i8(zod_file *f, i8 value) { return zod_file_write_u8(f, (u8)value); }

zod_file_result zod_file_write_i16(zod_file *f, i16 value) {
    return zod_file_write_u16(f, (u16)value);
}

zod_file_result zod_file_write_i32(zod_file *f, i32 value) {
    return zod_file_write_u32(f, (u32)value);
}

zod_file_result zod_file_write_i64(zod_file *f, i64 value) {
    return zod_file_write_u64(f, (u64)value);
}

zod_file_result zod_file_write_f32(zod_file *f, float value) {
    u32 bits;

    memcpy(&bits, &value, sizeof(bits));

    return zod_file_write_u32(f, bits);
}

zod_file_result zod_file_write_f64(zod_file *f, double value) {
    u64 bits;

    memcpy(&bits, &value, sizeof(bits));

    return zod_file_write_u64(f, bits);
}

zod_file_result zod_file_write_bool(zod_file *f, bool value) {
    return zod_file_write_u8(f, (u8)value);
}

zod_file_result zod_file_write_string(zod_file *f, const char *str, size_t max_len) {
    if (!str) {
        return ZOD_FILE_ERR_ARG;
    }

    const char *end = (const char *)memchr(str, '\0', max_len);
    if (!end) {
        return ZOD_FILE_ERR_ARG;
    }

    return zod_file_write(f, str, (size_t)(end - str));
}

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define TRUNCATION_MARK     "..."
#define TRUNCATION_MARK_LEN 3u
#define NO_CATEGORY         "log"

typedef struct sink_slot {
    zod_log_sink_fn fn;
    void           *ctx;
} sink_slot;

static const char *const LEVEL_NAMES[] = { "debug", "info", "warn", "error", "off" };

static zod_atomic_u32 g_level          = { ZOD_LOG_LEVEL_DEBUG };
static zod_atomic_u32 g_console        = { ZOD_LOG_CONSOLE_ON };
static sink_slot      g_sinks[ZOD_LOG_MAX_SINKS];
static unsigned int   g_sink_count;

void zod_log_set_level(zod_log_level level) {
    zod_atomic_u32_store_relaxed(&g_level, (unsigned int)level);
}

zod_log_level zod_log_get_level(void) {
    return (zod_log_level)zod_atomic_u32_load_relaxed(&g_level);
}

void zod_log_set_console(zod_log_console console) {
    zod_atomic_u32_store_relaxed(&g_console, (unsigned int)console);
}

const char *zod_log_level_name(zod_log_level level) {
    if ((unsigned int)level > ZOD_LOG_LEVEL_OFF) {
        return "off";
    }

    return LEVEL_NAMES[level];
}

zod_log_result zod_log_level_parse(const char *text, zod_log_level *out_level) {
    if (!text || !out_level) {
        return ZOD_LOG_ERR_ARG;
    }

    for (unsigned int i = 0; i <= ZOD_LOG_LEVEL_OFF; i++) {
        if (strcmp(text, LEVEL_NAMES[i]) != 0) {
            continue;
        }

        *out_level = (zod_log_level)i;

        return ZOD_LOG_OK;
    }

    return ZOD_LOG_ERR_ARG;
}

int zod_log_enabled(zod_log_level level) {
    return level < ZOD_LOG_LEVEL_OFF && level >= zod_log_get_level();
}

static unsigned int find_sink(zod_log_sink_fn fn, void *ctx) {
    for (unsigned int i = 0; i < g_sink_count; i++) {
        if (g_sinks[i].fn == fn && g_sinks[i].ctx == ctx) {
            return i;
        }
    }

    return ZOD_LOG_MAX_SINKS;
}

zod_log_result zod_log_sink_add(zod_log_sink_fn fn, void *ctx) {
    if (!fn) {
        return ZOD_LOG_ERR_ARG;
    }
    if (find_sink(fn, ctx) != ZOD_LOG_MAX_SINKS) {
        return ZOD_LOG_ERR_EXISTS;
    }
    if (g_sink_count >= ZOD_LOG_MAX_SINKS) {
        return ZOD_LOG_ERR_FULL;
    }

    g_sinks[g_sink_count].fn  = fn;
    g_sinks[g_sink_count].ctx = ctx;
    g_sink_count++;

    return ZOD_LOG_OK;
}

void zod_log_sink_remove(zod_log_sink_fn fn, void *ctx) {
    unsigned int pos = find_sink(fn, ctx);

    if (pos == ZOD_LOG_MAX_SINKS) {
        return;
    }

    g_sink_count--;
    g_sinks[pos] = g_sinks[g_sink_count];
}

static void file_sink(void *ctx, zod_log_level level, const char *line, size_t len) {
    zod_log_file *log_file = (zod_log_file *)ctx;

    (void)level;
    zod_file_write(&log_file->file, line, len);
}

zod_log_result zod_log_file_open(zod_log_file *log_file, const char *path, zod_file_mode mode) {
    if (!log_file || !path) {
        return ZOD_LOG_ERR_ARG;
    }
    memset(log_file, 0, sizeof(*log_file));

    if (zod_file_open(&log_file->file, path, mode) != ZOD_FILE_OK) {
        return ZOD_LOG_ERR_IO;
    }

    zod_log_result result = zod_log_sink_add(file_sink, log_file);

    if (result != ZOD_LOG_OK) {
        zod_file_close(&log_file->file);
    }

    return result;
}

void zod_log_file_close(zod_log_file *log_file) {
    if (!log_file) {
        return;
    }

    zod_log_sink_remove(file_sink, log_file);
    zod_file_close(&log_file->file);
}

static const char *file_name_of(const char *path) {
    const char *slash     = strrchr(path, '/');
    const char *backslash = strrchr(path, '\\');
    const char *last      = slash > backslash ? slash : backslash;

    return last ? last + 1 : path;
}

static size_t format_line(char *buf, size_t cap, zod_log_level level, const char *category,
                          const char *file, int line, const char *fmt, va_list args) {
    const char *name = zod_log_level_name(level);
    const char *cat  = category ? category : NO_CATEGORY;
    int head = file ? snprintf(buf, cap, "[%s] %s (%s:%d): ", name, cat, file_name_of(file), line)
                    : snprintf(buf, cap, "[%s] %s: ", name, cat);
    size_t room = cap - (size_t)head - 1;
    int    body = vsnprintf(buf + head, room, fmt, args);
    size_t used = (size_t)head;

    if (body < 0) {
        body = 0;
    }
    if ((size_t)body < room) {
        used += (size_t)body;
    } else {
        used += room - 1;
        memcpy(buf + used - TRUNCATION_MARK_LEN, TRUNCATION_MARK, TRUNCATION_MARK_LEN);
    }

    buf[used++] = '\n';
    buf[used]   = '\0';

    return used;
}

void zod_log_write(zod_log_level level, const char *category, const char *file, int line,
                   const char *fmt, ...) {
    char    text[ZOD_LOG_LINE_MAX];
    va_list args;

    if (!zod_log_enabled(level)) {
        return;
    }

    va_start(args, fmt);
    size_t len = format_line(text, sizeof text, level, category, file, line, fmt, args);
    va_end(args);

    if (zod_atomic_u32_load_relaxed(&g_console) == ZOD_LOG_CONSOLE_ON) {
        zod_sys_print("%s", text);
    }

    for (unsigned int i = 0; i < g_sink_count; i++) {
        g_sinks[i].fn(g_sinks[i].ctx, level, text, len);
    }
}
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#endif

#ifndef ZOD_SYS_MEM_ALLOCATOR_INTERNAL_H
#define ZOD_SYS_MEM_ALLOCATOR_INTERNAL_H

ZOD_INTERNAL void *sys_mem_internal_default_alloc(void *context, const unsigned int size,
                                                  const unsigned int align_hint);
ZOD_INTERNAL void *sys_mem_internal_default_realloc(void *context, void *src_pointer,
                                                    const unsigned int old_size,
                                                    const unsigned int new_size,
                                                    const unsigned int align);
ZOD_INTERNAL void  sys_mem_internal_default_free(void *context, void *src_pointer);

#endif

void *sys_mem_internal_default_alloc(void *context, const unsigned int size,
                                     const unsigned int align_hint) {
    (void)(context);
    mem_assert(size > 0);

    unsigned int align = align_hint < sizeof(void *) ? (unsigned int)sizeof(void *) : align_hint;
    mem_assert((align & (align - 1)) == 0);

#if !defined(_WIN32)
    if (align <= ZOD_DEFAULT_ALIGN) {
        return malloc(size);
    }
#endif

#if defined(_WIN32)
    return _aligned_malloc(size, align);
#elif defined(__STDC_VERSION__) && __STDC_VERSION__ >= ZOD_C11 && !defined(__APPLE__)
    size_t rem = size % align;

    return aligned_alloc(align, rem == 0 ? size : size + (align - rem));
#else
    void *ptr = NULL;
    if (posix_memalign(&ptr, align, size) != 0) {
        return NULL;
    }

    return ptr;
#endif
}

void sys_mem_internal_default_free(void *context, void *src_pointer) {
    (void)(context);

#if defined(_WIN32)
    _aligned_free(src_pointer);
#else
    free(src_pointer);
#endif
}

void *sys_mem_internal_default_realloc(void *context, void *src_pointer,
                                       const unsigned int old_size, const unsigned int new_size,
                                       const unsigned int align) {
    (void)(old_size);
    if (!src_pointer) {
        return sys_mem_internal_default_alloc(context, new_size, align);
    }

#if defined(_WIN32)
    unsigned int msvc_align = align < sizeof(void *) ? (unsigned int)sizeof(void *) : align;

    return _aligned_realloc(src_pointer, new_size, msvc_align);
#else

    if (align <= ZOD_DEFAULT_ALIGN) {
        return realloc(src_pointer, new_size);
    }

    void *dst_pointer = sys_mem_internal_default_alloc(context, new_size, align);
    if (!dst_pointer) {
        return NULL;
    }

    memcpy(dst_pointer, src_pointer, old_size < new_size ? old_size : new_size);
    sys_mem_internal_default_free(context, src_pointer);

    return dst_pointer;
#endif
}

#ifndef ZOD_SYS_MEM_HOOKS_INTERNAL_H
#define ZOD_SYS_MEM_HOOKS_INTERNAL_H

#if ZOD_MEM_HOOKS
ZOD_INTERNAL const zod_mem_hooks *sys_mem_internal_hook_at(unsigned int index);

    #define MEM_HOOK(_member_, ...)                                                               \
        do {                                                                                      \
            for (unsigned int hook_index = 0; hook_index < ZOD_MEM_HOOK_MAX_SINK; hook_index++) { \
                const zod_mem_hooks *_hook = sys_mem_internal_hook_at(hook_index);                \
                if (_hook && _hook->_member_) {                                                   \
                    _hook->_member_(__VA_ARGS__);                                                 \
                }                                                                                 \
            }                                                                                     \
        } while (0)
#else
    #define MEM_HOOK(_member_, ...) ((void)0)
#endif

#endif
#ifndef ZOD_SYS_MEM_POLICY_RESOLVER_H
#define ZOD_SYS_MEM_POLICY_RESOLVER_H

typedef enum {
    SYS_MEM_INTERNAL_POLICY_OK,
    SYS_MEM_INTERNAL_POLICY_ERR_SIZE_ZERO,
    SYS_MEM_INTERNAL_POLICY_ERR_SIZE_EACH,
} sys_mem_internal_policy_result;

ZOD_STATIC_INLINE unsigned int sys_mem_internal_policy_max_each(const zod_mem_policy *policy) {
    unsigned int configured = policy->config.max_each;

    return configured != 0 && configured < ZOD_MAX_ALLOC_SIZE_EACH ? configured
                                                                   : ZOD_MAX_ALLOC_SIZE_EACH;
}

ZOD_STATIC_INLINE sys_mem_internal_policy_result
sys_mem_internal_policy_apply(const zod_mem_policy *policy, unsigned int size) {
    if (size == 0) {
        return SYS_MEM_INTERNAL_POLICY_ERR_SIZE_ZERO;
    }

    if (size > sys_mem_internal_policy_max_each(policy)) {
        return SYS_MEM_INTERNAL_POLICY_ERR_SIZE_EACH;
    }

    return SYS_MEM_INTERNAL_POLICY_OK;
}

ZOD_STATIC_INLINE unsigned int sys_mem_internal_policy_align(const zod_mem_policy *policy,
                                                             unsigned int          requested) {
    if (requested != ZOD_ALIGN_POLICY) {
        return requested;
    }

    return policy->config.align != 0 ? policy->config.align : (unsigned int)ZOD_DEFAULT_ALIGN;
}

#endif

ZOD_STATIC_VAR void *context_of(const zod_mem_policy *policy) { return (void *)policy; }

ZOD_STATIC_VAR int policy_violated(const zod_mem_policy *policy, unsigned int size,
                                   const char *file, int line) {
    (void)(file);
    (void)(line);

    switch (sys_mem_internal_policy_apply(policy, size)) {
        case SYS_MEM_INTERNAL_POLICY_OK:
            return 0;
        case SYS_MEM_INTERNAL_POLICY_ERR_SIZE_ZERO:
            MEM_HOOK(on_refuse, policy, ZOD_MEM_REFUSE_SIZE_ZERO, size, file, line);
            return 1;
        case SYS_MEM_INTERNAL_POLICY_ERR_SIZE_EACH:
            MEM_HOOK(on_refuse, policy, ZOD_MEM_REFUSE_SIZE_EACH, size, file, line);
            return 1;
    }

    return 1;
}

ZOD_STATIC_INLINE void *alloc_aligned(const zod_mem_policy *policy, unsigned int size,
                                      unsigned int align, zod_mem_tag tag, const char *file,
                                      int line) {
    (void)(tag);

    mem_assert(policy);
    mem_assert(tag < NUM_MEM_TAG);

    unsigned int resolved_align = sys_mem_internal_policy_align(policy, align);

    MEM_HOOK(on_before_alloc, policy, size, resolved_align, tag, file, line);

    if (policy_violated(policy, size, file, line)) {
        return NULL;
    }

    void *ptr = policy->allocator.alloc(context_of(policy), size, resolved_align);
    if (!ptr) {
        MEM_HOOK(on_refuse, policy, ZOD_MEM_REFUSE_ALLOC_FAILED, size, file, line);
        return NULL;
    }

    MEM_HOOK(on_alloc, policy, ptr, size, resolved_align, tag, file, line);
    MEM_HOOK(on_after_alloc, policy, ptr, size, tag, file, line);

    return ptr;
}

void *zod_mem_alloc_aligned_at(const zod_mem_policy *policy, unsigned int size, unsigned int align,
                               zod_mem_tag tag, const char *file, int line) {
    return alloc_aligned(policy, size, align, tag, file, line);
}

void *zod_mem_alloc_at(const zod_mem_policy *policy, unsigned int size, zod_mem_tag tag,
                       const char *file, int line) {
    return alloc_aligned(policy, size, ZOD_ALIGN_POLICY, tag, file, line);
}

ZOD_STATIC_INLINE void *realloc_aligned(const zod_mem_policy *policy, void *ptr,
                                        unsigned int old_size, unsigned int new_size,
                                        unsigned int align, zod_mem_tag tag, const char *file,
                                        int line) {
    mem_assert(policy);
    mem_assert(tag < NUM_MEM_TAG);

    if (!ptr) {
        return alloc_aligned(policy, new_size, align, tag, file, line);
    }

    MEM_HOOK(on_before_realloc, policy, ptr, new_size, tag, file, line);

    if (policy_violated(policy, new_size, file, line)) {
        return NULL;
    }

    void *dst = policy->allocator.realloc(context_of(policy), ptr, old_size, new_size,
                                          sys_mem_internal_policy_align(policy, align));
    if (!dst) {
        MEM_HOOK(on_refuse, policy, ZOD_MEM_REFUSE_ALLOC_FAILED, new_size, file, line);
        return NULL;
    }

    MEM_HOOK(on_realloc, policy, ptr, dst, old_size, new_size, tag, file, line);
    MEM_HOOK(on_after_realloc, policy, dst, new_size, tag, file, line);

    return dst;
}

void *zod_mem_realloc_aligned_at(const zod_mem_policy *policy, void *ptr, unsigned int old_size,
                                 unsigned int new_size, unsigned int align, zod_mem_tag tag,
                                 const char *file, int line) {
    return realloc_aligned(policy, ptr, old_size, new_size, align, tag, file, line);
}

void *zod_mem_realloc_at(const zod_mem_policy *policy, void *ptr, unsigned int old_size,
                         unsigned int new_size, zod_mem_tag tag, const char *file, int line) {
    return realloc_aligned(policy, ptr, old_size, new_size, ZOD_ALIGN_POLICY, tag, file, line);
}

void zod_mem_free_at(const zod_mem_policy *policy, void *ptr, const char *file, int line) {
    (void)(file);
    (void)(line);

    mem_assert(policy);

    if (!ptr) {
        return;
    }

    strict_assert(policy->allocator.free && "allocator cannot free without a size");

    MEM_HOOK(on_before_free, policy, ptr, 0, file, line);
    MEM_HOOK(on_free, policy, ptr, 0, file, line);
    policy->allocator.free(context_of(policy), ptr);
    MEM_HOOK(on_after_free, policy, ptr, 0, file, line);
}

void zod_mem_free_sized_at(const zod_mem_policy *policy, void *ptr, unsigned int size,
                           const char *file, int line) {
    (void)(file);
    (void)(line);

    if (!ptr) {
        return;
    }

    MEM_HOOK(on_before_free, policy, ptr, size, file, line);
    MEM_HOOK(on_free, policy, ptr, size, file, line);

    if (policy->allocator.free_sized) {
        policy->allocator.free_sized(context_of(policy), ptr, size);
    } else {
        policy->allocator.free(context_of(policy), ptr);
    }

    MEM_HOOK(on_after_free, policy, ptr, size, file, line);
}

void *zod_mem_move_at(const void *src_pointer, void *dst_pointer, const size_t size,
                      const char *file, int line) {
    (void)(file);
    (void)(line);

    if (size == 0) {
        return dst_pointer;
    }

    strict_assert(src_pointer);
    strict_assert(dst_pointer);

    return memmove(dst_pointer, src_pointer, size);
}

void *zod_mem_copy_at(const void *src_pointer, void *dst_pointer, const size_t size,
                      const char *file, int line) {
    (void)(file);
    (void)(line);

    if (size == 0) {
        return dst_pointer;
    }

    strict_assert(src_pointer);
    strict_assert(dst_pointer);

    return memcpy(dst_pointer, src_pointer, size);
}

#define ZOD_AREA_POISON 0xCD

static size_t align_up(size_t value, size_t align) { return (value + align - 1) & ~(align - 1); }
static size_t header_size(void) { return align_up(sizeof(zod_mem_area), ZOD_DEFAULT_ALIGN); }

static void *area_alloc(void *context, unsigned int size, unsigned int align) {
    strict_assert(context);

    mem_assert(size > 0);
    mem_assert(align != 0 && (align & (align - 1)) == 0);

    zod_mem_area *area    = (zod_mem_area *)context;
    size_t        current = (size_t)(area->data + area->offset);
    unsigned int  pad     = (unsigned int)(align_up(current, align) - current);
    unsigned int  left    = area->capacity - area->offset;

    if (pad > left || size > left - pad) {
        return NULL;
    }

    area->last = area->data + area->offset + pad;
    area->offset += pad + size;

    return area->last;
}

static void *area_realloc(void *context, void *src_pointer, unsigned int old_size,
                          unsigned int new_size, unsigned int align) {
    strict_assert(context);
    strict_assert(src_pointer);

    zod_mem_area *area = (zod_mem_area *)context;
    if (src_pointer == area->last) {
        unsigned int start = (unsigned int)((unsigned char *)src_pointer - area->data);
        if (new_size > area->capacity - start) {
            return NULL;
        }
        area->offset = start + new_size;
        return src_pointer;
    }
    if (new_size <= old_size) {
        return src_pointer;
    }
    void *dst = area_alloc(context, new_size, align);
    if (!dst) {
        return NULL;
    }
    memcpy(dst, src_pointer, old_size);
    return dst;
}

static void area_free(void *context, void *ptr) {
    (void)(context);
    (void)(ptr);
}

static void area_free_sized(void *context, void *ptr, unsigned int size) {
    (void)(size);

    area_free(context, ptr);
}

static zod_mem_policy area_policy_default_create(void) {
    zod_mem_policy policy = {
        .allocator = {
            .alloc = area_alloc,
            .realloc = area_realloc,
            .free = area_free,
            .free_sized = area_free_sized,
        },
    };

    return policy;
}

zod_mem_area *zod_mem_area_create(unsigned int capacity) {
    return zod_mem_area_create_with_tag(capacity, ZOD_MEM_TAG_AREA);
}

zod_mem_area *zod_mem_area_create_with_tag(unsigned int capacity, zod_mem_tag tag) {
    size_t head = header_size();
    if (capacity == 0 || capacity > UINT_MAX - head || tag >= NUM_MEM_TAG) {
        return NULL;
    }

    zod_mem_area *area = zod_sys_alloc((unsigned int)(head + capacity), tag);
    if (!area) {
        return NULL;
    }

    area->policy = area_policy_default_create();
    zod_mem_policy_register(&area->policy, ZOD_POLICY_KIND_AREA, SYS_MEM_AREA_POLICY_NAME);
    area->capacity = capacity;
    area->offset   = 0;
    area->data     = (unsigned char *)area + head;
    area->last     = NULL;

    MEM_HOOK(on_area_create, &area->policy, area->data, capacity);

    return area;
}

void zod_mem_area_destroy(zod_mem_area *area) {
    if (!area) {
        return;
    }
    MEM_HOOK(on_area_destroy, &area->policy, area->offset, area->capacity);
    zod_sys_free_sized(area, (unsigned int)(header_size() + area->capacity));
}

void zod_mem_area_reset(zod_mem_area *area) {
    strict_assert(area);
    MEM_HOOK(on_area_reset, &area->policy, area->offset, area->capacity);
#if ZOD_MEM_POISON
    memset(area->data, ZOD_AREA_POISON, area->capacity);
#endif
    area->offset = 0;
    area->last   = NULL;
}

const zod_mem_policy zod_mem_default_policy = {
    .config = {
        .max_each = ZOD_MAX_ALLOC_SIZE_EACH,
        .align = ZOD_DEFAULT_ALIGN,
    },
    .allocator = {
        .alloc = sys_mem_internal_default_alloc,
        .realloc = sys_mem_internal_default_realloc,
        .free = sys_mem_internal_default_free,
    },
};

void *zod_mem_pt_alloc_slow(unsigned int size, unsigned int align) {
    return sys_mem_internal_default_alloc(NULL, size, align);
}

void *zod_mem_pt_realloc_slow(void *ptr, unsigned int old_size, unsigned int new_size,
                              unsigned int align) {
    return sys_mem_internal_default_realloc(NULL, ptr, old_size, new_size, align);
}

void zod_mem_pt_free_slow(void *ptr) { sys_mem_internal_default_free(NULL, ptr); }

#if ZOD_MEM_HOOKS

ZOD_STATIC_VAR zod_atomic_ptr g_registry[ZOD_MEM_HOOK_MAX_SINK];

ZOD_STATIC_VAR int slot_of(const zod_mem_hooks *hooks) {
    for (int i = 0; i < ZOD_MEM_HOOK_MAX_SINK; i++) {
        if (zod_atomic_ptr_load_acquire(&g_registry[i]) == hooks) {
            return i;
        }
    }

    return -1;
}

bool zod_mem_hooks_add(const zod_mem_hooks *hooks) {
    if (!hooks || slot_of(hooks) >= 0) {
        return false;
    }

    for (int i = 0; i < ZOD_MEM_HOOK_MAX_SINK; i++) {
        void *expected = NULL;

        if (zod_atomic_ptr_cas_acquire_release(&g_registry[i], &expected, (void *)hooks)) {
            return true;
        }
    }

    return false;
}

void zod_mem_hooks_remove(const zod_mem_hooks *hooks) {
    if (!hooks) {
        return;
    }

    int slot = slot_of(hooks);
    if (slot >= 0) {
        void *expected = (void *)hooks;

        zod_atomic_ptr_cas_acquire_release(&g_registry[slot], &expected, NULL);
    }
}

const zod_mem_hooks *sys_mem_internal_hook_at(unsigned int index) {
    return zod_atomic_ptr_load_acquire(&g_registry[index]);
}

#endif

#define ZOD_AREA_POISON 0xCD

typedef enum chunk_role { CHUNK_ROLE_CURRENT, CHUNK_ROLE_SIDE } chunk_role;

struct zod_mem_chunk {
    zod_mem_chunk *next;
    unsigned int   capacity;
    unsigned int   offset;
};

static size_t linked_align_up(size_t value, size_t align) {
    return (value + align - 1) & ~(align - 1);
}
static size_t chunk_head(void) { return linked_align_up(sizeof(zod_mem_chunk), ZOD_DEFAULT_ALIGN); }

static unsigned char *chunk_data(zod_mem_chunk *chunk) {
    return (unsigned char *)chunk + chunk_head();
}

static zod_mem_chunk *chunk_new(unsigned int capacity) {
    size_t head = chunk_head();
    if (capacity > UINT_MAX - head) {
        return NULL;
    }

    zod_mem_chunk *chunk = zod_sys_alloc((unsigned int)(head + capacity), ZOD_MEM_TAG_AREA);
    if (!chunk) {
        return NULL;
    }

    chunk->next     = NULL;
    chunk->capacity = capacity;
    chunk->offset   = 0;

    return chunk;
}

static void chunk_free(zod_mem_chunk *chunk) {
    zod_sys_free_sized(chunk, (unsigned int)(chunk_head() + chunk->capacity));
}

static void *chunk_bump(zod_mem_chunk *chunk, unsigned int size, unsigned int align) {
    size_t       current = (size_t)(chunk_data(chunk) + chunk->offset);
    unsigned int pad     = (unsigned int)(linked_align_up(current, align) - current);
    unsigned int left    = chunk->capacity - chunk->offset;

    if (pad > left || size > left - pad) {
        return NULL;
    }

    void *ptr = chunk_data(chunk) + chunk->offset + pad;
    chunk->offset += pad + size;

    return ptr;
}

static unsigned int used_bytes(const zod_mem_linked_area *area) {
    unsigned int used = 0;

    for (const zod_mem_chunk *chunk = area->first; chunk; chunk = chunk->next) {
        used += chunk->offset;
    }

    return used;
}

static zod_mem_chunk *chunk_add(zod_mem_linked_area *area, unsigned int capacity, chunk_role role) {
    if (area->chunks >= ZOD_MEM_LINKED_AREA_MAX_CHUNKS ||
        capacity > area->max_total - area->total) {
        return NULL;
    }

    zod_mem_chunk *chunk = chunk_new(capacity);
    if (!chunk) {
        return NULL;
    }

    chunk->next         = area->current->next;
    area->current->next = chunk;
    area->total += capacity;
    area->chunks++;

    if (role == CHUNK_ROLE_CURRENT) {
        area->current = chunk;
    }

    return chunk;
}

static void *linked_area_alloc(void *context, unsigned int size, unsigned int align) {
    strict_assert(context);

    mem_assert(size > 0);
    mem_assert(align != 0 && (align & (align - 1)) == 0);

    zod_mem_linked_area *area = (zod_mem_linked_area *)context;

    void *ptr                 = chunk_bump(area->current, size, align);
    if (ptr) {
        area->last       = ptr;
        area->last_chunk = area->current;
        return ptr;
    }

    size_t need = (size_t)size + align - 1;
    if (need > UINT_MAX) {
        return NULL;
    }

    int            oversize = need > area->chunk_size;
    unsigned int   capacity = oversize ? (unsigned int)need : area->chunk_size;
    chunk_role     role     = oversize ? CHUNK_ROLE_SIDE : CHUNK_ROLE_CURRENT;
    zod_mem_chunk *chunk    = chunk_add(area, capacity, role);
    if (!chunk) {
        return NULL;
    }

    ptr              = chunk_bump(chunk, size, align);
    area->last       = ptr;
    area->last_chunk = chunk;

    return ptr;
}

static void *linked_area_realloc(void *context, void *src_pointer, unsigned int old_size,
                                 unsigned int new_size, unsigned int align) {
    strict_assert(context);
    strict_assert(src_pointer);

    zod_mem_linked_area *area = (zod_mem_linked_area *)context;

    if (src_pointer == area->last) {
        zod_mem_chunk *chunk = area->last_chunk;
        unsigned int   start = (unsigned int)((unsigned char *)src_pointer - chunk_data(chunk));

        if (new_size <= chunk->capacity - start) {
            chunk->offset = start + new_size;
            return src_pointer;
        }
    }
    if (new_size <= old_size) {
        return src_pointer;
    }

    void *dst = linked_area_alloc(context, new_size, align);
    if (!dst) {
        return NULL;
    }
    memcpy(dst, src_pointer, old_size);

    return dst;
}

static void linked_area_free(void *context, void *ptr) {
    (void)(context);
    (void)(ptr);
}

static void linked_area_free_sized(void *context, void *ptr, unsigned int size) {
    (void)(size);

    linked_area_free(context, ptr);
}

static zod_mem_policy linked_area_policy_default_create(void) {
    zod_mem_policy policy = {
        .allocator = {
            .alloc = linked_area_alloc,
            .realloc = linked_area_realloc,
            .free = linked_area_free,
            .free_sized = linked_area_free_sized,
        },
    };

    return policy;
}

zod_mem_linked_area *zod_mem_linked_area_create(unsigned int chunk_size, unsigned int max_total) {
    if (chunk_size == 0 || max_total < chunk_size) {
        return NULL;
    }

    zod_mem_linked_area *area = zod_sys_alloc(sizeof(*area), ZOD_MEM_TAG_AREA);
    if (!area) {
        return NULL;
    }

    zod_mem_chunk *first = chunk_new(chunk_size);
    if (!first) {
        zod_sys_free_sized(area, sizeof(*area));
        return NULL;
    }

    area->policy = linked_area_policy_default_create();
    zod_mem_policy_register(&area->policy, ZOD_POLICY_KIND_AREA, SYS_MEM_AREA_POLICY_NAME);
    area->chunk_size = chunk_size;
    area->max_total  = max_total;
    area->total      = chunk_size;
    area->chunks     = 1;
    area->first      = first;
    area->current    = first;
    area->last_chunk = first;
    area->last       = NULL;

    MEM_HOOK(on_area_create, &area->policy, chunk_data(first), max_total);

    return area;
}

void zod_mem_linked_area_destroy(zod_mem_linked_area *area) {
    if (!area) {
        return;
    }

    unsigned int used = used_bytes(area);
    (void)used;
    MEM_HOOK(on_area_destroy, &area->policy, used, area->max_total);

    zod_mem_chunk *chunk = area->first;
    while (chunk) {
        zod_mem_chunk *next = chunk->next;

        chunk_free(chunk);
        chunk = next;
    }
    zod_sys_free_sized(area, sizeof(*area));
}

void zod_mem_linked_area_reset(zod_mem_linked_area *area) {
    strict_assert(area);

    unsigned int used = used_bytes(area);
    (void)used;
    MEM_HOOK(on_area_reset, &area->policy, used, area->max_total);

    zod_mem_chunk *chunk = area->first->next;
    while (chunk) {
        zod_mem_chunk *next = chunk->next;

        chunk_free(chunk);
        chunk = next;
    }

#if ZOD_MEM_POISON
    memset(chunk_data(area->first), ZOD_AREA_POISON, area->first->capacity);
#endif
    area->first->next   = NULL;
    area->first->offset = 0;
    area->current       = area->first;
    area->last_chunk    = area->first;
    area->last          = NULL;
    area->total         = area->first->capacity;
    area->chunks        = 1;
}

#include <string.h>

typedef struct policy_slot {
    zod_atomic_u32 ready;
    unsigned char  kind;
    char           name[ZOD_POLICY_NAME_MAX];
} policy_slot;

static policy_slot    g_policy_slots[ZOD_POLICY_MAX_USER];
static zod_atomic_u32 g_policy_next_id = { ZOD_POLICY_FIRST_USER };

static void policy_slot_set(policy_slot *slot, zod_policy_kind kind, const char *name) {
    size_t length = name ? strlen(name) : 0;

    if (length > ZOD_POLICY_NAME_MAX - 1u) {
        length = ZOD_POLICY_NAME_MAX - 1u;
    }

    slot->kind = (unsigned char)kind;
    if (length > 0) {
        memcpy(slot->name, name, length);
    }
    slot->name[length] = '\0';
    zod_atomic_u32_store_release(&slot->ready, 1);
}

unsigned int zod_mem_policy_register(zod_mem_policy *policy, zod_policy_kind kind,
                                     const char *name) {
    unsigned int id   = zod_atomic_u32_fetch_add_relaxed(&g_policy_next_id, 1);
    unsigned int slot = id - ZOD_POLICY_FIRST_USER;

    policy->id        = id;
    if (slot < ZOD_POLICY_MAX_USER) {
        policy_slot_set(&g_policy_slots[slot], kind, name);
    }

    return id;
}

bool sys_mem_internal_policy_info(unsigned int id, zod_policy_kind *kind,
                                  char name[ZOD_POLICY_NAME_MAX]) {
    const policy_slot *slot;

    if (id == ZOD_POLICY_GENERAL) {
        *kind = ZOD_POLICY_KIND_GENERAL;
        memcpy(name, "general", sizeof("general"));

        return true;
    }
    if (id < ZOD_POLICY_FIRST_USER || id - ZOD_POLICY_FIRST_USER >= ZOD_POLICY_MAX_USER) {
        return false;
    }

    slot = &g_policy_slots[id - ZOD_POLICY_FIRST_USER];
    if (!zod_atomic_u32_load_acquire(&slot->ready)) {
        return false;
    }

    *kind = (zod_policy_kind)slot->kind;
    memcpy(name, slot->name, ZOD_POLICY_NAME_MAX);

    return true;
}
#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
    #define NOMINMAX
#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <mstcpip.h>

#include <limits.h>
#include <string.h>

#ifndef SIO_UDP_CONNRESET
    #define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)
#endif

#define NS_PER_US          1000ULL
#define US_PER_SEC         1000000ULL
#define WAIT_FOREVER       (~0ULL)
#define KEEPALIVE_PROBE_MS 1000UL

typedef enum wait_kind {
    WAIT_READABLE,
    WAIT_WRITABLE,
    WAIT_CONNECTED,
} wait_kind;

typedef struct net_state {
    zod_net_policy     policy;
    SOCKET             handle;
    unsigned int       is_open;
    unsigned int       connecting;
    unsigned long long connect_deadline_ns;
} net_state;

typedef char net_state_must_fit[sizeof(net_state) <= ZOD_NET_SOCKET_STORAGE_SIZE ? 1 : -1];
typedef char
    net_address_must_fit[sizeof(struct sockaddr_in) <= ZOD_NET_ADDRESS_STORAGE_SIZE ? 1 : -1];

static INIT_ONCE g_winsock_once = INIT_ONCE_STATIC_INIT;

static BOOL CALLBACK start_winsock(PINIT_ONCE once, PVOID parameter, PVOID *context) {
    WSADATA data;

    (void)once;
    (void)parameter;
    (void)context;
    return WSAStartup(MAKEWORD(2, 2), &data) == 0;
}

static int winsock_ready(void) {
    return InitOnceExecuteOnce(&g_winsock_once, start_winsock, NULL, NULL) != 0;
}

static net_state *state_of(zod_net_socket *handle) { return (net_state *)(void *)handle->storage; }

static const net_state *state_of_const(const zod_net_socket *handle) {
    return (const net_state *)(const void *)handle->storage;
}

static int is_open(const net_state *state) { return state->is_open != 0; }

static int is_connected(const net_state *state) { return is_open(state) && !state->connecting; }

static unsigned long long deadline_after(unsigned long long timeout_ns) {
    unsigned long long now = zod_time_ticks_ns();

    if (timeout_ns == WAIT_FOREVER || timeout_ns > WAIT_FOREVER - now) {
        return WAIT_FOREVER;
    }

    return now + timeout_ns;
}

static unsigned long long remaining_ns(unsigned long long deadline_ns) {
    unsigned long long now;

    if (deadline_ns == WAIT_FOREVER) {
        return WAIT_FOREVER;
    }

    now = zod_time_ticks_ns();
    return now >= deadline_ns ? 0 : deadline_ns - now;
}

static int is_type(const net_state *state, zod_net_protocol type) {
    return state->policy.type == type;
}

static struct sockaddr_in *sockaddr_of(zod_net_address *address) {
    return (struct sockaddr_in *)(void *)address->storage;
}

static const struct sockaddr_in *sockaddr_of_const(const zod_net_address *address) {
    return (const struct sockaddr_in *)(const void *)address->storage;
}

static zod_net_result wait_socket(SOCKET handle, wait_kind kind, unsigned long long timeout_ns) {
    fd_set          ready;
    fd_set          failed;
    struct timeval  limit;
    struct timeval *limit_ptr = NULL;
    int             count;

    FD_ZERO(&ready);
    FD_ZERO(&failed);
    FD_SET(handle, &ready);
    FD_SET(handle, &failed);

    if (timeout_ns != WAIT_FOREVER) {
        unsigned long long total_us = (timeout_ns + NS_PER_US - 1) / NS_PER_US;
        unsigned long long seconds  = total_us / US_PER_SEC;

        limit.tv_sec  = seconds > (unsigned long long)LONG_MAX ? LONG_MAX : (long)seconds;
        limit.tv_usec = (long)(total_us % US_PER_SEC);
        limit_ptr     = &limit;
    }

    if (kind == WAIT_READABLE) {
        count = select(0, &ready, NULL, NULL, limit_ptr);
    } else if (kind == WAIT_WRITABLE) {
        count = select(0, NULL, &ready, NULL, limit_ptr);
    } else {
        count = select(0, NULL, &ready, &failed, limit_ptr);
    }

    if (count > 0) {
        return ZOD_NET_OK;
    }
    return count == 0 ? ZOD_NET_AGAIN : ZOD_NET_ERR_IO;
}

static zod_net_result map_io_error(int error) {
    if (error == WSAEWOULDBLOCK || error == WSAEINTR) {
        return ZOD_NET_AGAIN;
    }
    if (error == WSAECONNRESET || error == WSAECONNABORTED || error == WSAESHUTDOWN ||
        error == WSAENOTCONN) {
        return ZOD_NET_CLOSED;
    }
    return ZOD_NET_ERR_IO;
}

static int set_option_int(SOCKET handle, int level, int name, int value) {
    return setsockopt(handle, level, name, (const char *)&value, (int)sizeof(value));
}

static int make_nonblocking(SOCKET handle) {
    u_long enable = 1;

    if (ioctlsocket(handle, FIONBIO, &enable) != 0) {
        return -1;
    }
    return SetHandleInformation((HANDLE)handle, HANDLE_FLAG_INHERIT, 0) ? 0 : -1;
}

static int apply_buffers(SOCKET handle, const zod_net_policy *policy) {
    if (policy->recv_buffer_bytes != 0 &&
        set_option_int(handle, SOL_SOCKET, SO_RCVBUF, (int)policy->recv_buffer_bytes) != 0) {
        return -1;
    }
    if (policy->send_buffer_bytes != 0 &&
        set_option_int(handle, SOL_SOCKET, SO_SNDBUF, (int)policy->send_buffer_bytes) != 0) {
        return -1;
    }
    return 0;
}

static int apply_keepalive(SOCKET handle, unsigned long long idle_ns) {
    struct tcp_keepalive settings;
    unsigned long long   idle_ms;
    DWORD                returned = 0;

    if (idle_ns == 0) {
        return 0;
    }

    idle_ms                    = (idle_ns + ZOD_NS_PER_MS - 1) / ZOD_NS_PER_MS;

    settings.onoff             = 1;
    settings.keepalivetime     = idle_ms > ULONG_MAX ? ULONG_MAX : (ULONG)idle_ms;
    settings.keepaliveinterval = KEEPALIVE_PROBE_MS;

    return WSAIoctl(handle, SIO_KEEPALIVE_VALS, &settings, (DWORD)sizeof(settings), NULL, 0,
                    &returned, NULL, NULL) == 0
               ? 0
               : -1;
}

static int apply_tcp_options(SOCKET handle, const zod_net_policy *policy) {
    if (set_option_int(handle, IPPROTO_TCP, TCP_NODELAY, (int)policy->protocol.tcp.nodelay) != 0) {
        return -1;
    }
    return apply_keepalive(handle, policy->protocol.tcp.keepalive_idle_ns);
}

static int policy_is_valid(const zod_net_policy *policy, zod_net_protocol type) {
    if (policy == NULL || policy->type != type) {
        return 0;
    }
    if (type == ZOD_NET_TCP) {
        return policy->protocol.tcp.overflow != ZOD_NET_SEND_WAIT ||
               policy->protocol.tcp.send_timeout_ns > 0;
    }
    return policy->protocol.udp.max_payload > 0;
}

static zod_net_result check_open(zod_net_socket *handle, const zod_net_policy *policy,
                                 zod_net_protocol type) {
    if (handle == NULL || !policy_is_valid(policy, type)) {
        return ZOD_NET_ERR_ARG;
    }
    return is_open(state_of(handle)) ? ZOD_NET_ERR_STATE : ZOD_NET_OK;
}

static void store_open(zod_net_socket *handle, SOCKET native, const zod_net_policy *policy) {
    net_state *state = state_of(handle);

    memset(state, 0, sizeof(*state));
    state->policy  = *policy;
    state->handle  = native;
    state->is_open = 1;
}

static SOCKET open_native(int socket_type, const zod_net_policy *policy) {
    SOCKET native = socket(AF_INET, socket_type, 0);

    if (native == INVALID_SOCKET) {
        return INVALID_SOCKET;
    }

    if (make_nonblocking(native) != 0 || apply_buffers(native, policy) != 0) {
        closesocket(native);
        return INVALID_SOCKET;
    }

    return native;
}

static void fail_close(SOCKET native) {
    int saved = WSAGetLastError();

    closesocket(native);
    WSASetLastError(saved);
}

zod_net_result zod_net_address_make(zod_net_address *address, const char *host,
                                    unsigned short port) {
    struct sockaddr_in *target;
    struct addrinfo     hints;
    struct addrinfo    *found = NULL;

    if (address == NULL || host == NULL) {
        return ZOD_NET_ERR_ARG;
    }
    if (!winsock_ready()) {
        return ZOD_NET_ERR_IO;
    }

    memset(address, 0, sizeof(*address));
    target             = sockaddr_of(address);
    target->sin_family = AF_INET;
    target->sin_port   = htons(port);

    if (inet_pton(AF_INET, host, &target->sin_addr) == 1) {
        return ZOD_NET_OK;
    }

    memset(&hints, 0, sizeof(hints));
    hints.ai_family   = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    if (getaddrinfo(host, NULL, &hints, &found) != 0 || found == NULL) {
        return ZOD_NET_ERR_ADDRESS;
    }

    target->sin_addr = ((const struct sockaddr_in *)(const void *)found->ai_addr)->sin_addr;
    freeaddrinfo(found);
    return ZOD_NET_OK;
}

zod_net_result zod_net_connect_begin(zod_net_socket *handle, const zod_net_policy *policy,
                                     const zod_net_address *address) {
    zod_net_result result = check_open(handle, policy, ZOD_NET_TCP);
    SOCKET         native;

    if (result != ZOD_NET_OK) {
        return result;
    }
    if (address == NULL) {
        return ZOD_NET_ERR_ARG;
    }
    if (!winsock_ready()) {
        return ZOD_NET_ERR_IO;
    }

    native = open_native(SOCK_STREAM, policy);
    if (native == INVALID_SOCKET || apply_tcp_options(native, policy) != 0) {
        if (native != INVALID_SOCKET) {
            fail_close(native);
        }
        return ZOD_NET_ERR_IO;
    }

    if (connect(native, (const struct sockaddr *)(const void *)sockaddr_of_const(address),
                (int)sizeof(struct sockaddr_in)) == 0) {
        store_open(handle, native, policy);
        return ZOD_NET_OK;
    }
    if (WSAGetLastError() != WSAEWOULDBLOCK) {
        fail_close(native);
        return ZOD_NET_ERR_CONNECT;
    }

    store_open(handle, native, policy);
    state_of(handle)->connecting = 1;
    state_of(handle)->connect_deadline_ns =
        policy->protocol.tcp.connect_timeout_ns == 0
            ? WAIT_FOREVER
            : deadline_after(policy->protocol.tcp.connect_timeout_ns);

    return ZOD_NET_AGAIN;
}

static zod_net_result connect_failed(zod_net_socket *handle) {
    zod_net_close(handle);
    return ZOD_NET_ERR_CONNECT;
}

zod_net_result zod_net_connect_poll(zod_net_socket *handle) {
    net_state     *state;
    zod_net_result waited;
    int            error     = 0;
    int            error_len = (int)sizeof(error);

    if (handle == NULL) {
        return ZOD_NET_ERR_ARG;
    }

    state = state_of(handle);
    if (!is_open(state)) {
        return ZOD_NET_ERR_STATE;
    }
    if (!state->connecting) {
        return ZOD_NET_OK;
    }

    waited = wait_socket(state->handle, WAIT_CONNECTED, 0);
    if (waited == ZOD_NET_AGAIN) {
        return remaining_ns(state->connect_deadline_ns) == 0 ? connect_failed(handle)
                                                             : ZOD_NET_AGAIN;
    }
    if (waited != ZOD_NET_OK) {
        return connect_failed(handle);
    }

    if (getsockopt(state->handle, SOL_SOCKET, SO_ERROR, (char *)&error, &error_len) != 0 ||
        error != 0) {
        return connect_failed(handle);
    }

    state->connecting = 0;
    return ZOD_NET_OK;
}

zod_net_result zod_net_connect(zod_net_socket *handle, const zod_net_policy *policy,
                               const char *host, unsigned short port) {
    zod_net_address address;
    zod_net_result  result = check_open(handle, policy, ZOD_NET_TCP);

    if (result != ZOD_NET_OK) {
        return result;
    }

    result = zod_net_address_make(&address, host, port);
    if (result != ZOD_NET_OK) {
        return result;
    }

    result = zod_net_connect_begin(handle, policy, &address);
    while (result == ZOD_NET_AGAIN) {
        wait_socket(state_of(handle)->handle, WAIT_CONNECTED,
                    remaining_ns(state_of(handle)->connect_deadline_ns));
        result = zod_net_connect_poll(handle);
    }

    return result;
}

zod_net_state zod_net_state_of(const zod_net_socket *handle) {
    const net_state *state;

    if (handle == NULL) {
        return ZOD_NET_STATE_CLOSED;
    }

    state = state_of_const(handle);
    if (!is_open(state)) {
        return ZOD_NET_STATE_CLOSED;
    }

    return state->connecting ? ZOD_NET_STATE_CONNECTING : ZOD_NET_STATE_OPEN;
}

zod_net_result zod_net_listen(zod_net_socket *server, const zod_net_policy *policy,
                              unsigned short port) {
    struct sockaddr_in local;
    zod_net_result     result = check_open(server, policy, ZOD_NET_TCP);
    SOCKET             native;
    int                backlog;

    if (result != ZOD_NET_OK) {
        return result;
    }
    if (!winsock_ready()) {
        return ZOD_NET_ERR_IO;
    }

    native = open_native(SOCK_STREAM, policy);
    if (native == INVALID_SOCKET ||
        set_option_int(native, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, 1) != 0 ||
        apply_tcp_options(native, policy) != 0) {
        if (native != INVALID_SOCKET) {
            fail_close(native);
        }
        return ZOD_NET_ERR_IO;
    }

    memset(&local, 0, sizeof(local));
    local.sin_family      = AF_INET;
    local.sin_addr.s_addr = htonl(INADDR_ANY);
    local.sin_port        = htons(port);

    backlog = policy->protocol.tcp.backlog == 0 ? SOMAXCONN : (int)policy->protocol.tcp.backlog;

    if (bind(native, (const struct sockaddr *)(const void *)&local, (int)sizeof(local)) != 0) {
        fail_close(native);
        return ZOD_NET_ERR_BIND;
    }
    if (listen(native, backlog) != 0) {
        fail_close(native);
        return ZOD_NET_ERR_IO;
    }

    store_open(server, native, policy);
    return ZOD_NET_OK;
}

zod_net_result zod_net_policy_of(const zod_net_socket *handle, zod_net_policy *out_policy) {
    if (handle == NULL || out_policy == NULL) {
        return ZOD_NET_ERR_ARG;
    }
    if (!is_open(state_of_const(handle))) {
        return ZOD_NET_ERR_STATE;
    }

    *out_policy = state_of_const(handle)->policy;
    return ZOD_NET_OK;
}

zod_net_result zod_net_port(const zod_net_socket *handle, unsigned short *out_port) {
    struct sockaddr_in local;
    int                length = (int)sizeof(local);

    if (handle == NULL || out_port == NULL) {
        return ZOD_NET_ERR_ARG;
    }
    if (!is_open(state_of_const(handle))) {
        return ZOD_NET_ERR_STATE;
    }

    if (getsockname(state_of_const(handle)->handle, (struct sockaddr *)(void *)&local, &length) !=
        0) {
        return ZOD_NET_ERR_IO;
    }

    *out_port = ntohs(local.sin_port);
    return ZOD_NET_OK;
}

zod_net_result zod_net_accept(zod_net_socket *server, zod_net_socket *out_client,
                              unsigned long long timeout_ns) {
    const net_state *server_state;
    zod_net_policy   policy;
    zod_net_result   result;
    SOCKET           native;

    if (server == NULL || out_client == NULL) {
        return ZOD_NET_ERR_ARG;
    }

    server_state = state_of_const(server);
    if (!is_open(server_state)) {
        return ZOD_NET_ERR_STATE;
    }
    if (!is_type(server_state, ZOD_NET_TCP)) {
        return ZOD_NET_ERR_ARG;
    }

    result = wait_socket(server_state->handle, WAIT_READABLE, timeout_ns);
    if (result != ZOD_NET_OK) {
        return result;
    }

    native = accept(server_state->handle, NULL, NULL);
    if (native == INVALID_SOCKET) {
        return map_io_error(WSAGetLastError());
    }

    policy = server_state->policy;
    if (make_nonblocking(native) != 0 || apply_tcp_options(native, &policy) != 0) {
        fail_close(native);
        return ZOD_NET_ERR_IO;
    }

    store_open(out_client, native, &policy);
    return ZOD_NET_OK;
}

static int clamp_length(size_t length) { return length > (size_t)INT_MAX ? INT_MAX : (int)length; }

zod_net_result zod_net_send(zod_net_socket *handle, const void *buffer, size_t length,
                            size_t *out_count) {
    const net_state *state;
    int              sent;

    if (out_count != NULL) {
        *out_count = 0;
    }
    if (handle == NULL || (buffer == NULL && length > 0)) {
        return ZOD_NET_ERR_ARG;
    }

    state = state_of_const(handle);
    if (!is_connected(state)) {
        return ZOD_NET_ERR_STATE;
    }
    if (!is_type(state, ZOD_NET_TCP)) {
        return ZOD_NET_ERR_ARG;
    }
    if (length == 0) {
        return ZOD_NET_OK;
    }

    sent = send(state->handle, (const char *)buffer, clamp_length(length), 0);

    if (sent == SOCKET_ERROR && WSAGetLastError() == WSAEWOULDBLOCK &&
        state->policy.protocol.tcp.overflow == ZOD_NET_SEND_WAIT) {
        zod_net_result waited =
            wait_socket(state->handle, WAIT_WRITABLE, state->policy.protocol.tcp.send_timeout_ns);

        if (waited != ZOD_NET_OK) {
            return waited;
        }
        sent = send(state->handle, (const char *)buffer, clamp_length(length), 0);
    }

    if (sent == SOCKET_ERROR) {
        return map_io_error(WSAGetLastError());
    }

    if (out_count != NULL) {
        *out_count = (size_t)sent;
    }
    return ZOD_NET_OK;
}

zod_net_result zod_net_recv(zod_net_socket *handle, void *buffer, size_t capacity,
                            size_t *out_count) {
    const net_state *state;
    zod_net_result   waited;
    int              received;

    if (out_count != NULL) {
        *out_count = 0;
    }
    if (handle == NULL || buffer == NULL || capacity == 0) {
        return ZOD_NET_ERR_ARG;
    }

    state = state_of_const(handle);
    if (!is_connected(state)) {
        return ZOD_NET_ERR_STATE;
    }
    if (!is_type(state, ZOD_NET_TCP)) {
        return ZOD_NET_ERR_ARG;
    }

    waited = wait_socket(state->handle, WAIT_READABLE, state->policy.recv_timeout_ns);
    if (waited != ZOD_NET_OK) {
        return waited;
    }

    received = recv(state->handle, (char *)buffer, clamp_length(capacity), 0);
    if (received == 0) {
        return ZOD_NET_CLOSED;
    }
    if (received == SOCKET_ERROR) {
        return map_io_error(WSAGetLastError());
    }

    if (out_count != NULL) {
        *out_count = (size_t)received;
    }
    return ZOD_NET_OK;
}

zod_net_result zod_net_udp_open(zod_net_socket *handle, const zod_net_policy *policy,
                                unsigned short port) {
    struct sockaddr_in local;
    zod_net_result     result = check_open(handle, policy, ZOD_NET_UDP);
    SOCKET             native;
    BOOL               report_reset = FALSE;
    DWORD              returned     = 0;

    if (result != ZOD_NET_OK) {
        return result;
    }
    if (!winsock_ready()) {
        return ZOD_NET_ERR_IO;
    }

    native = open_native(SOCK_DGRAM, policy);
    if (native == INVALID_SOCKET || (policy->protocol.udp.broadcast != 0 &&
                                     set_option_int(native, SOL_SOCKET, SO_BROADCAST, 1) != 0)) {
        if (native != INVALID_SOCKET) {
            fail_close(native);
        }
        return ZOD_NET_ERR_IO;
    }

    WSAIoctl(native, SIO_UDP_CONNRESET, &report_reset, (DWORD)sizeof(report_reset), NULL, 0,
             &returned, NULL, NULL);

    memset(&local, 0, sizeof(local));
    local.sin_family      = AF_INET;
    local.sin_addr.s_addr = htonl(INADDR_ANY);
    local.sin_port        = htons(port);

    if (bind(native, (const struct sockaddr *)(const void *)&local, (int)sizeof(local)) != 0) {
        fail_close(native);
        return ZOD_NET_ERR_BIND;
    }

    store_open(handle, native, policy);
    return ZOD_NET_OK;
}

zod_net_result zod_net_sendto(zod_net_socket *handle, const zod_net_address *to, const void *buffer,
                              size_t length) {
    const net_state *state;
    int              sent;

    if (handle == NULL || to == NULL || (buffer == NULL && length > 0)) {
        return ZOD_NET_ERR_ARG;
    }

    state = state_of_const(handle);
    if (!is_open(state)) {
        return ZOD_NET_ERR_STATE;
    }
    if (!is_type(state, ZOD_NET_UDP)) {
        return ZOD_NET_ERR_ARG;
    }
    if (length > state->policy.protocol.udp.max_payload) {
        return ZOD_NET_ERR_ARG;
    }

    sent = sendto(state->handle, (const char *)buffer, (int)length, 0,
                  (const struct sockaddr *)(const void *)sockaddr_of_const(to),
                  (int)sizeof(struct sockaddr_in));

    return sent == SOCKET_ERROR ? map_io_error(WSAGetLastError()) : ZOD_NET_OK;
}

zod_net_result zod_net_recvfrom(zod_net_socket *handle, void *buffer, size_t capacity,
                                size_t *out_count, zod_net_address *out_from) {
    const net_state   *state;
    struct sockaddr_in from;
    int                from_length = (int)sizeof(from);
    zod_net_result     waited;
    zod_net_result     result = ZOD_NET_OK;
    int                received;

    if (out_count != NULL) {
        *out_count = 0;
    }
    if (handle == NULL || buffer == NULL || capacity == 0) {
        return ZOD_NET_ERR_ARG;
    }

    state = state_of_const(handle);
    if (!is_open(state)) {
        return ZOD_NET_ERR_STATE;
    }
    if (!is_type(state, ZOD_NET_UDP)) {
        return ZOD_NET_ERR_ARG;
    }

    waited = wait_socket(state->handle, WAIT_READABLE, state->policy.recv_timeout_ns);
    if (waited != ZOD_NET_OK) {
        return waited;
    }

    memset(&from, 0, sizeof(from));
    received = recvfrom(state->handle, (char *)buffer, clamp_length(capacity), 0,
                        (struct sockaddr *)(void *)&from, &from_length);

    if (received == SOCKET_ERROR && WSAGetLastError() == WSAEMSGSIZE) {
        received = clamp_length(capacity);
        result   = ZOD_NET_ERR_TRUNC;
    }
    if (received == SOCKET_ERROR) {
        return map_io_error(WSAGetLastError());
    }

    if (out_count != NULL) {
        *out_count = (size_t)received;
    }
    if (out_from != NULL) {
        memset(out_from, 0, sizeof(*out_from));
        *sockaddr_of(out_from) = from;
    }

    return result;
}

void zod_net_close(zod_net_socket *handle) {
    net_state *state;

    if (handle == NULL) {
        return;
    }

    state = state_of(handle);
    if (is_open(state)) {
        closesocket(state->handle);
    }

    memset(state, 0, sizeof(*state));
}
#else

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#ifndef MSG_NOSIGNAL
    #define MSG_NOSIGNAL 0
#endif

#define NS_PER_SEC       1000000000ULL
#define WAIT_FOREVER     (~0ULL)
#define FD_NONE_PLUS_ONE 0

typedef struct net_state {
    zod_net_policy     policy;
    int                fd_plus_one;
    int                connecting;
    unsigned long long connect_deadline_ns;
} net_state;

typedef char net_state_must_fit[sizeof(net_state) <= ZOD_NET_SOCKET_STORAGE_SIZE ? 1 : -1];
typedef char
    net_address_must_fit[sizeof(struct sockaddr_in) <= ZOD_NET_ADDRESS_STORAGE_SIZE ? 1 : -1];

static net_state *state_of(zod_net_socket *handle) { return (net_state *)(void *)handle->storage; }

static const net_state *state_of_const(const zod_net_socket *handle) {
    return (const net_state *)(const void *)handle->storage;
}

static int is_type(const net_state *state, zod_net_protocol type) {
    return state->policy.type == type;
}

static int is_open(const net_state *state) { return state->fd_plus_one != FD_NONE_PLUS_ONE; }

static int is_connected(const net_state *state) { return is_open(state) && !state->connecting; }

static int fd_of(const net_state *state) { return state->fd_plus_one - 1; }

static struct sockaddr_in *sockaddr_of(zod_net_address *address) {
    return (struct sockaddr_in *)(void *)address->storage;
}

static const struct sockaddr_in *sockaddr_of_const(const zod_net_address *address) {
    return (const struct sockaddr_in *)(const void *)address->storage;
}

static int ns_to_poll_ms(unsigned long long timeout_ns) {
    unsigned long long ms;

    if (timeout_ns == WAIT_FOREVER) {
        return -1;
    }

    ms = (timeout_ns + ZOD_NS_PER_MS - 1) / ZOD_NS_PER_MS;
    return ms > (unsigned long long)INT_MAX ? INT_MAX : (int)ms;
}

static unsigned long long deadline_after(unsigned long long timeout_ns) {
    unsigned long long now = zod_time_ticks_ns();

    if (timeout_ns == WAIT_FOREVER || timeout_ns > WAIT_FOREVER - now) {
        return WAIT_FOREVER;
    }

    return now + timeout_ns;
}

static unsigned long long remaining_ns(unsigned long long deadline_ns) {
    unsigned long long now;

    if (deadline_ns == WAIT_FOREVER) {
        return WAIT_FOREVER;
    }

    now = zod_time_ticks_ns();
    return now >= deadline_ns ? 0 : deadline_ns - now;
}

static zod_net_result wait_fd(int fd, short events, unsigned long long timeout_ns) {
    unsigned long long deadline_ns = deadline_after(timeout_ns);
    struct pollfd      poll_fd;

    poll_fd.fd     = fd;
    poll_fd.events = events;

    for (;;) {
        int ready;

        poll_fd.revents = 0;
        ready           = poll(&poll_fd, 1, ns_to_poll_ms(remaining_ns(deadline_ns)));

        if (ready > 0) {
            return ZOD_NET_OK;
        }
        if (ready == 0) {
            return ZOD_NET_AGAIN;
        }
        if (errno != EINTR) {
            return ZOD_NET_ERR_IO;
        }
    }
}

static zod_net_result map_io_errno(int error) {
    if (error == EAGAIN || error == EWOULDBLOCK || error == EINTR) {
        return ZOD_NET_AGAIN;
    }
    if (error == EPIPE || error == ECONNRESET || error == ENOTCONN) {
        return ZOD_NET_CLOSED;
    }
    return ZOD_NET_ERR_IO;
}

static int set_option_int(int fd, int level, int name, int value) {
    return setsockopt(fd, level, name, &value, (socklen_t)sizeof(value));
}

static int make_nonblocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);

    if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) {
        return -1;
    }

    flags = fcntl(fd, F_GETFD, 0);
    if (flags < 0 || fcntl(fd, F_SETFD, flags | FD_CLOEXEC) < 0) {
        return -1;
    }

    return 0;
}

static int apply_buffers(int fd, const zod_net_policy *policy) {
    if (policy->recv_buffer_bytes != 0 &&
        set_option_int(fd, SOL_SOCKET, SO_RCVBUF, (int)policy->recv_buffer_bytes) < 0) {
        return -1;
    }
    if (policy->send_buffer_bytes != 0 &&
        set_option_int(fd, SOL_SOCKET, SO_SNDBUF, (int)policy->send_buffer_bytes) < 0) {
        return -1;
    }
    return 0;
}

static int apply_keepalive(int fd, unsigned long long idle_ns) {
    unsigned long long idle_sec;

    if (idle_ns == 0) {
        return 0;
    }
    if (set_option_int(fd, SOL_SOCKET, SO_KEEPALIVE, 1) < 0) {
        return -1;
    }

    idle_sec = (idle_ns + NS_PER_SEC - 1) / NS_PER_SEC;
    if (idle_sec > (unsigned long long)INT_MAX) {
        idle_sec = INT_MAX;
    }

#if defined(TCP_KEEPIDLE)
    return set_option_int(fd, IPPROTO_TCP, TCP_KEEPIDLE, (int)idle_sec);
#elif defined(TCP_KEEPALIVE)
    return set_option_int(fd, IPPROTO_TCP, TCP_KEEPALIVE, (int)idle_sec);
#else
    return 0;
#endif
}

static int apply_tcp_options(int fd, const zod_net_policy *policy) {
    if (set_option_int(fd, IPPROTO_TCP, TCP_NODELAY, (int)policy->protocol.tcp.nodelay) < 0) {
        return -1;
    }
    return apply_keepalive(fd, policy->protocol.tcp.keepalive_idle_ns);
}

static int suppress_sigpipe(int fd) {
#ifdef SO_NOSIGPIPE
    return set_option_int(fd, SOL_SOCKET, SO_NOSIGPIPE, 1);
#else
    (void)fd;
    return 0;
#endif
}

static int policy_is_valid(const zod_net_policy *policy, zod_net_protocol type) {
    if (policy == NULL || policy->type != type) {
        return 0;
    }
    if (type == ZOD_NET_TCP) {
        return policy->protocol.tcp.overflow != ZOD_NET_SEND_WAIT ||
               policy->protocol.tcp.send_timeout_ns > 0;
    }
    return policy->protocol.udp.max_payload > 0;
}

static zod_net_result check_open(zod_net_socket *handle, const zod_net_policy *policy,
                                 zod_net_protocol type) {
    if (handle == NULL || !policy_is_valid(policy, type)) {
        return ZOD_NET_ERR_ARG;
    }
    return is_open(state_of(handle)) ? ZOD_NET_ERR_STATE : ZOD_NET_OK;
}

static void store_open(zod_net_socket *handle, int fd, const zod_net_policy *policy) {
    net_state *state = state_of(handle);

    memset(state, 0, sizeof(*state));
    state->policy      = *policy;
    state->fd_plus_one = fd + 1;
}

static int open_fd(int socket_type, const zod_net_policy *policy) {
    int fd = socket(AF_INET, socket_type, 0);

    if (fd < 0) {
        return -1;
    }

    if (make_nonblocking(fd) < 0 || suppress_sigpipe(fd) < 0 || apply_buffers(fd, policy) < 0) {
        close(fd);
        return -1;
    }

    return fd;
}

static void fail_close(int fd) {
    int saved = errno;

    close(fd);
    errno = saved;
}

zod_net_result zod_net_address_make(zod_net_address *address, const char *host,
                                    unsigned short port) {
    struct sockaddr_in *target;
    struct addrinfo     hints;
    struct addrinfo    *found = NULL;

    if (address == NULL || host == NULL) {
        return ZOD_NET_ERR_ARG;
    }

    memset(address, 0, sizeof(*address));
    target             = sockaddr_of(address);
    target->sin_family = AF_INET;
    target->sin_port   = htons(port);

    if (inet_pton(AF_INET, host, &target->sin_addr) == 1) {
        return ZOD_NET_OK;
    }

    memset(&hints, 0, sizeof(hints));
    hints.ai_family   = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    if (getaddrinfo(host, NULL, &hints, &found) != 0 || found == NULL) {
        return ZOD_NET_ERR_ADDRESS;
    }

    target->sin_addr = ((const struct sockaddr_in *)(const void *)found->ai_addr)->sin_addr;
    freeaddrinfo(found);
    return ZOD_NET_OK;
}

zod_net_result zod_net_connect_begin(zod_net_socket *handle, const zod_net_policy *policy,
                                     const zod_net_address *address) {
    zod_net_result result = check_open(handle, policy, ZOD_NET_TCP);
    int            fd;

    if (result != ZOD_NET_OK) {
        return result;
    }
    if (address == NULL) {
        return ZOD_NET_ERR_ARG;
    }

    fd = open_fd(SOCK_STREAM, policy);
    if (fd < 0 || apply_tcp_options(fd, policy) < 0) {
        if (fd >= 0) {
            fail_close(fd);
        }
        return ZOD_NET_ERR_IO;
    }

    if (connect(fd, (const struct sockaddr *)(const void *)sockaddr_of_const(address),
                (socklen_t)sizeof(struct sockaddr_in)) == 0) {
        store_open(handle, fd, policy);
        return ZOD_NET_OK;
    }
    if (errno != EINPROGRESS) {
        fail_close(fd);
        return ZOD_NET_ERR_CONNECT;
    }

    store_open(handle, fd, policy);
    state_of(handle)->connecting = 1;
    state_of(handle)->connect_deadline_ns =
        policy->protocol.tcp.connect_timeout_ns == 0
            ? WAIT_FOREVER
            : deadline_after(policy->protocol.tcp.connect_timeout_ns);

    return ZOD_NET_AGAIN;
}

static zod_net_result connect_failed(zod_net_socket *handle) {
    zod_net_close(handle);
    return ZOD_NET_ERR_CONNECT;
}

zod_net_result zod_net_connect_poll(zod_net_socket *handle) {
    net_state     *state;
    zod_net_result waited;
    int            error     = 0;
    socklen_t      error_len = (socklen_t)sizeof(error);

    if (handle == NULL) {
        return ZOD_NET_ERR_ARG;
    }

    state = state_of(handle);
    if (!is_open(state)) {
        return ZOD_NET_ERR_STATE;
    }
    if (!state->connecting) {
        return ZOD_NET_OK;
    }

    waited = wait_fd(fd_of(state), POLLOUT, 0);
    if (waited == ZOD_NET_AGAIN) {
        return remaining_ns(state->connect_deadline_ns) == 0 ? connect_failed(handle)
                                                             : ZOD_NET_AGAIN;
    }
    if (waited != ZOD_NET_OK) {
        return connect_failed(handle);
    }

    if (getsockopt(fd_of(state), SOL_SOCKET, SO_ERROR, &error, &error_len) < 0 || error != 0) {
        return connect_failed(handle);
    }

    state->connecting = 0;
    return ZOD_NET_OK;
}

zod_net_result zod_net_connect(zod_net_socket *handle, const zod_net_policy *policy,
                               const char *host, unsigned short port) {
    zod_net_address address;
    zod_net_result  result = check_open(handle, policy, ZOD_NET_TCP);

    if (result != ZOD_NET_OK) {
        return result;
    }

    result = zod_net_address_make(&address, host, port);
    if (result != ZOD_NET_OK) {
        return result;
    }

    result = zod_net_connect_begin(handle, policy, &address);
    while (result == ZOD_NET_AGAIN) {
        wait_fd(fd_of(state_of(handle)), POLLOUT,
                remaining_ns(state_of(handle)->connect_deadline_ns));
        result = zod_net_connect_poll(handle);
    }

    return result;
}

zod_net_state zod_net_state_of(const zod_net_socket *handle) {
    const net_state *state;

    if (handle == NULL) {
        return ZOD_NET_STATE_CLOSED;
    }

    state = state_of_const(handle);
    if (!is_open(state)) {
        return ZOD_NET_STATE_CLOSED;
    }

    return state->connecting ? ZOD_NET_STATE_CONNECTING : ZOD_NET_STATE_OPEN;
}

zod_net_result zod_net_listen(zod_net_socket *server, const zod_net_policy *policy,
                              unsigned short port) {
    struct sockaddr_in local;
    zod_net_result     result = check_open(server, policy, ZOD_NET_TCP);
    int                fd;
    int                backlog;

    if (result != ZOD_NET_OK) {
        return result;
    }

    fd = open_fd(SOCK_STREAM, policy);
    if (fd < 0 || set_option_int(fd, SOL_SOCKET, SO_REUSEADDR, 1) < 0 ||
        apply_tcp_options(fd, policy) < 0) {
        if (fd >= 0) {
            fail_close(fd);
        }
        return ZOD_NET_ERR_IO;
    }

    memset(&local, 0, sizeof(local));
    local.sin_family      = AF_INET;
    local.sin_addr.s_addr = htonl(INADDR_ANY);
    local.sin_port        = htons(port);

    backlog = policy->protocol.tcp.backlog == 0 ? SOMAXCONN : (int)policy->protocol.tcp.backlog;

    if (bind(fd, (const struct sockaddr *)(const void *)&local, (socklen_t)sizeof(local)) < 0) {
        fail_close(fd);
        return ZOD_NET_ERR_BIND;
    }
    if (listen(fd, backlog) < 0) {
        fail_close(fd);
        return ZOD_NET_ERR_IO;
    }

    store_open(server, fd, policy);
    return ZOD_NET_OK;
}

zod_net_result zod_net_policy_of(const zod_net_socket *handle, zod_net_policy *out_policy) {
    if (handle == NULL || out_policy == NULL) {
        return ZOD_NET_ERR_ARG;
    }
    if (!is_open(state_of_const(handle))) {
        return ZOD_NET_ERR_STATE;
    }

    *out_policy = state_of_const(handle)->policy;
    return ZOD_NET_OK;
}

zod_net_result zod_net_port(const zod_net_socket *handle, unsigned short *out_port) {
    struct sockaddr_in local;
    socklen_t          length = (socklen_t)sizeof(local);

    if (handle == NULL || out_port == NULL) {
        return ZOD_NET_ERR_ARG;
    }
    if (!is_open(state_of_const(handle))) {
        return ZOD_NET_ERR_STATE;
    }

    if (getsockname(fd_of(state_of_const(handle)), (struct sockaddr *)(void *)&local, &length) <
        0) {
        return ZOD_NET_ERR_IO;
    }

    *out_port = ntohs(local.sin_port);
    return ZOD_NET_OK;
}

zod_net_result zod_net_accept(zod_net_socket *server, zod_net_socket *out_client,
                              unsigned long long timeout_ns) {
    const net_state *server_state;
    zod_net_policy   policy;
    zod_net_result   result;
    int              fd;

    if (server == NULL || out_client == NULL) {
        return ZOD_NET_ERR_ARG;
    }

    server_state = state_of_const(server);
    if (!is_open(server_state)) {
        return ZOD_NET_ERR_STATE;
    }
    if (!is_type(server_state, ZOD_NET_TCP)) {
        return ZOD_NET_ERR_ARG;
    }

    result = wait_fd(fd_of(server_state), POLLIN, timeout_ns);
    if (result != ZOD_NET_OK) {
        return result;
    }

    fd = accept(fd_of(server_state), NULL, NULL);
    if (fd < 0) {
        return errno == ECONNABORTED ? ZOD_NET_AGAIN : map_io_errno(errno);
    }

    policy = server_state->policy;
    if (make_nonblocking(fd) < 0 || suppress_sigpipe(fd) < 0 ||
        apply_tcp_options(fd, &policy) < 0) {
        fail_close(fd);
        return ZOD_NET_ERR_IO;
    }

    store_open(out_client, fd, &policy);
    return ZOD_NET_OK;
}

zod_net_result zod_net_send(zod_net_socket *handle, const void *buffer, size_t length,
                            size_t *out_count) {
    const net_state *state;
    ssize_t          sent;

    if (out_count != NULL) {
        *out_count = 0;
    }
    if (handle == NULL || (buffer == NULL && length > 0)) {
        return ZOD_NET_ERR_ARG;
    }

    state = state_of_const(handle);
    if (!is_connected(state)) {
        return ZOD_NET_ERR_STATE;
    }
    if (!is_type(state, ZOD_NET_TCP)) {
        return ZOD_NET_ERR_ARG;
    }
    if (length == 0) {
        return ZOD_NET_OK;
    }

    sent = send(fd_of(state), buffer, length, MSG_NOSIGNAL);

    if (sent < 0 && errno == EAGAIN && state->policy.protocol.tcp.overflow == ZOD_NET_SEND_WAIT) {
        zod_net_result waited =
            wait_fd(fd_of(state), POLLOUT, state->policy.protocol.tcp.send_timeout_ns);

        if (waited != ZOD_NET_OK) {
            return waited;
        }
        sent = send(fd_of(state), buffer, length, MSG_NOSIGNAL);
    }

    if (sent < 0) {
        return map_io_errno(errno);
    }

    if (out_count != NULL) {
        *out_count = (size_t)sent;
    }
    return ZOD_NET_OK;
}

zod_net_result zod_net_recv(zod_net_socket *handle, void *buffer, size_t capacity,
                            size_t *out_count) {
    const net_state *state;
    zod_net_result   waited;
    ssize_t          received;

    if (out_count != NULL) {
        *out_count = 0;
    }
    if (handle == NULL || buffer == NULL || capacity == 0) {
        return ZOD_NET_ERR_ARG;
    }

    state = state_of_const(handle);
    if (!is_connected(state)) {
        return ZOD_NET_ERR_STATE;
    }
    if (!is_type(state, ZOD_NET_TCP)) {
        return ZOD_NET_ERR_ARG;
    }

    waited = wait_fd(fd_of(state), POLLIN, state->policy.recv_timeout_ns);
    if (waited != ZOD_NET_OK) {
        return waited;
    }

    received = recv(fd_of(state), buffer, capacity, 0);
    if (received == 0) {
        return ZOD_NET_CLOSED;
    }
    if (received < 0) {
        return map_io_errno(errno);
    }

    if (out_count != NULL) {
        *out_count = (size_t)received;
    }
    return ZOD_NET_OK;
}

zod_net_result zod_net_udp_open(zod_net_socket *handle, const zod_net_policy *policy,
                                unsigned short port) {
    struct sockaddr_in local;
    zod_net_result     result = check_open(handle, policy, ZOD_NET_UDP);
    int                fd;

    if (result != ZOD_NET_OK) {
        return result;
    }

    fd = open_fd(SOCK_DGRAM, policy);
    if (fd < 0 || (policy->protocol.udp.broadcast != 0 &&
                   set_option_int(fd, SOL_SOCKET, SO_BROADCAST, 1) < 0)) {
        if (fd >= 0) {
            fail_close(fd);
        }
        return ZOD_NET_ERR_IO;
    }

    memset(&local, 0, sizeof(local));
    local.sin_family      = AF_INET;
    local.sin_addr.s_addr = htonl(INADDR_ANY);
    local.sin_port        = htons(port);

    if (bind(fd, (const struct sockaddr *)(const void *)&local, (socklen_t)sizeof(local)) < 0) {
        fail_close(fd);
        return ZOD_NET_ERR_BIND;
    }

    store_open(handle, fd, policy);
    return ZOD_NET_OK;
}

zod_net_result zod_net_sendto(zod_net_socket *handle, const zod_net_address *to, const void *buffer,
                              size_t length) {
    const net_state *state;
    ssize_t          sent;

    if (handle == NULL || to == NULL || (buffer == NULL && length > 0)) {
        return ZOD_NET_ERR_ARG;
    }

    state = state_of_const(handle);
    if (!is_open(state)) {
        return ZOD_NET_ERR_STATE;
    }
    if (!is_type(state, ZOD_NET_UDP)) {
        return ZOD_NET_ERR_ARG;
    }
    if (length > state->policy.protocol.udp.max_payload) {
        return ZOD_NET_ERR_ARG;
    }

    sent = sendto(fd_of(state), buffer, length, MSG_NOSIGNAL,
                  (const struct sockaddr *)(const void *)sockaddr_of_const(to),
                  (socklen_t)sizeof(struct sockaddr_in));

    return sent < 0 ? map_io_errno(errno) : ZOD_NET_OK;
}

zod_net_result zod_net_recvfrom(zod_net_socket *handle, void *buffer, size_t capacity,
                                size_t *out_count, zod_net_address *out_from) {
    const net_state   *state;
    struct sockaddr_in from;
    struct msghdr      message;
    struct iovec       vector;
    zod_net_result     waited;
    ssize_t            received;

    if (out_count != NULL) {
        *out_count = 0;
    }
    if (handle == NULL || buffer == NULL || capacity == 0) {
        return ZOD_NET_ERR_ARG;
    }

    state = state_of_const(handle);
    if (!is_open(state)) {
        return ZOD_NET_ERR_STATE;
    }
    if (!is_type(state, ZOD_NET_UDP)) {
        return ZOD_NET_ERR_ARG;
    }

    waited = wait_fd(fd_of(state), POLLIN, state->policy.recv_timeout_ns);
    if (waited != ZOD_NET_OK) {
        return waited;
    }

    memset(&from, 0, sizeof(from));
    memset(&message, 0, sizeof(message));
    vector.iov_base     = buffer;
    vector.iov_len      = capacity;
    message.msg_name    = &from;
    message.msg_namelen = (socklen_t)sizeof(from);
    message.msg_iov     = &vector;
    message.msg_iovlen  = 1;

    received            = recvmsg(fd_of(state), &message, 0);
    if (received < 0) {
        return map_io_errno(errno);
    }

    if (out_count != NULL) {
        *out_count = (size_t)received;
    }
    if (out_from != NULL) {
        memset(out_from, 0, sizeof(*out_from));
        *sockaddr_of(out_from) = from;
    }

    return (message.msg_flags & MSG_TRUNC) != 0 ? ZOD_NET_ERR_TRUNC : ZOD_NET_OK;
}

void zod_net_close(zod_net_socket *handle) {
    net_state *state;

    if (handle == NULL) {
        return;
    }

    state = state_of(handle);
    if (is_open(state)) {
        close(fd_of(state));
    }

    memset(state, 0, sizeof(*state));
}
#endif

ZOD_STATIC_VAR int stderr_sink(const char *fmt, va_list args) {
    return vfprintf(stderr, fmt, args);
}

ZOD_STATIC_VAR zod_sys_sink_fn g_sink = stderr_sink;

void zod_sys_set_sink(zod_sys_sink_fn sink) { g_sink = sink ? sink : stderr_sink; }

int zod_sys_vprint(const char *fmt, va_list args) { return g_sink(fmt, args); }

int zod_sys_print(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    int written = zod_sys_vprint(fmt, args);
    va_end(args);

    return written;
}

int zod_sys_print_with_location(const char *file_name, const int line, const char *fmt, ...) {
    int written = zod_sys_print("%s:%d ", file_name, line);

    va_list args;
    va_start(args, fmt);
    written += zod_sys_vprint(fmt, args);
    va_end(args);

    return written;
}
#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
    #define NOMINMAX
#endif

#include <windows.h>

#define FILETIME_UNIX_EPOCH_OFFSET 116444736000000000ull
#define FILETIME_UNIT_NS           100ull

static unsigned long long counter_frequency;

static unsigned long long read_counter_frequency(void) {
    LARGE_INTEGER frequency;

    if (counter_frequency == 0) {
        BOOL ok = QueryPerformanceFrequency(&frequency);

        strict_assert(ok);
        (void)ok;
        counter_frequency = (unsigned long long)frequency.QuadPart;
    }

    return counter_frequency;
}

zod_time_ns zod_time_ticks_ns(void) {
    LARGE_INTEGER      counter;
    unsigned long long frequency = read_counter_frequency();
    unsigned long long ticks;
    BOOL               ok = QueryPerformanceCounter(&counter);

    strict_assert(ok);
    (void)ok;
    ticks = (unsigned long long)counter.QuadPart;

    return (ticks / frequency) * ZOD_NS_PER_SEC + (ticks % frequency) * ZOD_NS_PER_SEC / frequency;
}

zod_time_ns zod_time_utc_ns(void) {
    FILETIME       file_time;
    ULARGE_INTEGER units;

    GetSystemTimePreciseAsFileTime(&file_time);
    units.LowPart  = file_time.dwLowDateTime;
    units.HighPart = file_time.dwHighDateTime;

    return (units.QuadPart - FILETIME_UNIX_EPOCH_OFFSET) * FILETIME_UNIT_NS;
}
#else

#include <time.h>

static zod_time_ns read_clock(clockid_t id) {
    struct timespec ts;
    int             rc = clock_gettime(id, &ts);

    strict_assert(rc == 0);
    (void)rc;

    return (zod_time_ns)ts.tv_sec * ZOD_NS_PER_SEC + (zod_time_ns)ts.tv_nsec;
}

zod_time_ns zod_time_ticks_ns(void) { return read_clock(CLOCK_MONOTONIC); }

zod_time_ns zod_time_utc_ns(void) { return read_clock(CLOCK_REALTIME); }
#endif
