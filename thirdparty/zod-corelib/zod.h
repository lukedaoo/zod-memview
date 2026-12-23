#ifndef ZOD_MEMTRACK_CAPTURE_TARGET_H
#define ZOD_MEMTRACK_CAPTURE_TARGET_H

#include <stddef.h>

#ifndef ZOD_MEMTRACK_FORMAT_PROTOCOL_H
#define ZOD_MEMTRACK_FORMAT_PROTOCOL_H

#include <stddef.h>

#ifndef ZOD_SYS_MEM_EVENT_H
#define ZOD_SYS_MEM_EVENT_H

#include <stdint.h>

#ifndef ZOD_SYS_INLINE_H
#define ZOD_SYS_INLINE_H

#ifndef ZOD_SYS_LANG_H
#define ZOD_SYS_LANG_H

#if defined(__clang__)
    #pragma clang diagnostic ignored "-Wformat-security"
    #pragma clang diagnostic ignored "-Wformat-nonliteral"
#elif defined(__GNUC__)
    #pragma GCC diagnostic ignored "-Wformat-security"
    #pragma GCC diagnostic ignored "-Wformat-nonliteral"
#endif

#define ZOD_C99   199901L
#define ZOD_C11   201112L
#define ZOD_C17   201710L
#define ZOD_C23   202311L

#define ZOD_CPP11 201103L
#define ZOD_CPP14 201402L
#define ZOD_CPP17 201703L
#define ZOD_CPP20 202002L
#define ZOD_CPP23 202302L

#ifdef __cplusplus
    #if defined(_MSVC_LANG)
        #define ZOD_CPP_VERSION _MSVC_LANG
    #else
        #define ZOD_CPP_VERSION __cplusplus
    #endif
    #define ZOD_C_VERSION 0L
#else
    #define ZOD_CPP_VERSION 0L
    #if defined(__STDC_VERSION__)
        #define ZOD_C_VERSION __STDC_VERSION__
    #else
        #define ZOD_C_VERSION 0L
    #endif
#endif

#if defined(__cplusplus) && ZOD_CPP_VERSION >= ZOD_CPP11
    #define ZOD_NOEXCEPT noexcept
#else
    #define ZOD_NOEXCEPT
#endif

#if !defined(__cplusplus) && ZOD_C_VERSION < ZOD_C99
    #error "zod requires C99 or newer"
#endif

#endif

#if defined(_MSC_VER)
    #define ZOD_STATIC_INLINE static __forceinline
#else
    #define ZOD_STATIC_INLINE static inline
#endif

#ifdef __cplusplus
    #define ZOD_INLINE inline
#else
    #define ZOD_INLINE ZOD_STATIC_INLINE
#endif

#endif
#ifndef ZOD_SYS_TYPES_H
#define ZOD_SYS_TYPES_H

#ifndef ZOD_SYS_INCLUDES_H
#define ZOD_SYS_INCLUDES_H

#include <limits.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
    #include <malloc.h>
#endif

#ifndef __cplusplus
    #include <stdbool.h>
#endif

#endif

typedef unsigned char      byte;
typedef unsigned short     word;
typedef unsigned int       dword;

typedef signed char        i8;
typedef signed short       i16;
typedef signed int         i32;
typedef signed long long   i64;

typedef i8                 int8;
typedef i16                int16;
typedef i32                int32;
typedef i64                int64;

typedef byte               u8;
typedef word               u16;
typedef dword              u32;
typedef unsigned long long u64;

typedef u8                 uint8;
typedef u16                uint16;
typedef u32                uint32;
typedef u64                uint64;

typedef u8                 _1byte;
typedef u16                _2byte;
typedef u32                _4byte;
typedef u64                _8byte;

typedef size_t             usize;

typedef float              f32;
typedef f32                float32;
typedef f32                real32;

typedef double             f64;
typedef f64                float64;
typedef f64                real64;

#ifndef ZOD_SYS_ASSERT_H
#define ZOD_SYS_ASSERT_H

#define ZOD_CONCAT_IMPL(a, b) a##b
#define ZOD_CONCAT(a, b)      ZOD_CONCAT_IMPL(a, b)

#define assert_sizeof(type, size) \
    typedef char ZOD_CONCAT(zod_static_assert_, __LINE__)[(sizeof(type) == (size)) ? 1 : -1]

static inline void assert_failed(const char *file, int line, const char *expr) {
    fprintf(stderr, "ASSERTION FAILED: %s, file %s, line %d\n", expr, file, line);
    abort();
}

#define strict_assert(x)                           \
    do {                                           \
        if (!(x)) {                                \
            assert_failed(__FILE__, __LINE__, #x); \
        }                                          \
    } while (0)

#if defined(_DEBUG)
    #define zassert(x) strict_assert(x)
#else
    #define zassert(x) ((void)0)
#endif

#ifdef assert
    #undef assert
#endif
#define assert(x) zassert(x)

#endif

assert_sizeof(bool, 1);
assert_sizeof(char, 1);
assert_sizeof(short, 2);
assert_sizeof(int, 4);
assert_sizeof(long long, 8);

assert_sizeof(byte, 1);
assert_sizeof(word, 2);
assert_sizeof(dword, 4);

assert_sizeof(i8, 1);
assert_sizeof(i16, 2);
assert_sizeof(i32, 4);
assert_sizeof(i64, 8);

assert_sizeof(u8, 1);
assert_sizeof(u16, 2);
assert_sizeof(u32, 4);
assert_sizeof(u64, 8);

assert_sizeof(_1byte, 1);
assert_sizeof(_2byte, 2);
assert_sizeof(_4byte, 4);
assert_sizeof(_8byte, 8);

assert_sizeof(usize, sizeof(void *));

assert_sizeof(f32, 4);
assert_sizeof(f64, 8);

#ifndef BIT
    #define BIT(num) (1ULL << (num))
#endif

#ifndef NUMBITS
    #define NUMBITS(_type_) (sizeof(_type_) * 8)
#endif

#endif

#define ZOD_MEM_EVENT_SIZE 64

typedef enum zod_mem_event_op {
    ZOD_MEM_EVENT_INVALID = 0,
    ZOD_MEM_EVENT_ALLOC,
    ZOD_MEM_EVENT_REALLOC,
    ZOD_MEM_EVENT_FREE,
    ZOD_MEM_EVENT_REFUSE,
    ZOD_MEM_EVENT_AREA_CREATE,
    ZOD_MEM_EVENT_AREA_RESET,
    ZOD_MEM_EVENT_AREA_DESTROY,
} zod_mem_event_op;

typedef struct zod_mem_event {
    _8byte time_ns;
    _8byte ptr;
    _8byte old_ptr;
    _8byte policy;
    _8byte file;
    _4byte size;
    _4byte old_size;
    _4byte line;
    _2byte align;
    _1byte op;
    _1byte tag;
    _1byte reason;
    _1byte pad_[3];
    _4byte thread;
} zod_mem_event;

ZOD_STATIC_INLINE _8byte zod_mem_event_token(const void *p) { return (_8byte)(uintptr_t)p; }

ZOD_STATIC_INLINE int zod_mem_event_valid(const zod_mem_event *e) {
    return e->op >= ZOD_MEM_EVENT_ALLOC && e->op <= ZOD_MEM_EVENT_AREA_DESTROY;
}

#endif

#define ZOD_MEMTRACK_MAGIC            "ZLOG"
#define ZOD_MEMTRACK_DROP_ALL_THREADS 0xFFFFFFFFu

enum {

    ZOD_MEMTRACK_VERSION           = 0x0100,
    ZOD_MEMTRACK_HEADER_SIZE       = 6,
    ZOD_MEMTRACK_HELLO_SIZE        = 24,
    ZOD_MEMTRACK_EVENT_SIZE        = 64,
    ZOD_MEMTRACK_MAX_PAYLOAD       = 64 * 1024,
    ZOD_MEMTRACK_MAX_TEXT          = 255,
    ZOD_MEMTRACK_LITTLE            = 1,

    ZOD_MEMTRACK_FILE_NAME_ID_SIZE = 4,
    ZOD_MEMTRACK_TAG_ID_SIZE       = 1,
    ZOD_MEMTRACK_THREAD_ID_SIZE    = 4,
    ZOD_MEMTRACK_TAG_ID_MAX        = 0xFF,
    ZOD_MEMTRACK_POLICY_HEAD_SIZE  = 5,
    ZOD_MEMTRACK_DROP_SIZE         = 20,
    ZOD_MEMTRACK_COUNT_SIZE        = 4,
    ZOD_MEMTRACK_PAD_SIZE          = 3,
    ZOD_MEMTRACK_MAGIC_SIZE        = 4,
    ZOD_MEMTRACK_EVENT_OFFSET      = ZOD_MEMTRACK_HEADER_SIZE + ZOD_MEMTRACK_COUNT_SIZE,
    ZOD_MEMTRACK_MAX_BATCH         = (ZOD_MEMTRACK_MAX_PAYLOAD - ZOD_MEMTRACK_COUNT_SIZE) /
        ZOD_MEMTRACK_EVENT_SIZE,

    ZOD_MEMTRACK_PACKED_BASE_SIZE = 8,
    ZOD_MEMTRACK_PACKED_HEAD_SIZE = ZOD_MEMTRACK_COUNT_SIZE + ZOD_MEMTRACK_PACKED_BASE_SIZE,
    ZOD_MEMTRACK_PACKED_EVENT_MIN = 8,
    ZOD_MEMTRACK_PACKED_EVENT_MAX = 74,
    ZOD_MEMTRACK_PACKED_MAX_OP    = 15,
};

typedef char
    zod_memtrack_event_size_matches[ZOD_MEMTRACK_EVENT_SIZE == ZOD_MEM_EVENT_SIZE ? 1 : -1];

typedef enum zod_memtrack_result {
    ZOD_MEMTRACK_OK = 0,
    ZOD_MEMTRACK_AGAIN,
    ZOD_MEMTRACK_END,
    ZOD_MEMTRACK_ERR_STATE,
    ZOD_MEMTRACK_ERR_MODE,
    ZOD_MEMTRACK_ERR_SYS,
    ZOD_MEMTRACK_ERR_TRUNC,
    ZOD_MEMTRACK_ERR_FORMAT,
    ZOD_MEMTRACK_ERR_IO,
    ZOD_MEMTRACK_ERR_ARG,
    ZOD_MEMTRACK_ERR_SINK,
    ZOD_MEMTRACK_ERR_SPACE,
} zod_memtrack_result;

typedef enum zod_memtrack_msg_type {
    ZOD_MEMTRACK_MSG_INVALID = 0,
    ZOD_MEMTRACK_MSG_HELLO,
    ZOD_MEMTRACK_MSG_FILE_NAME,
    ZOD_MEMTRACK_MSG_TAG,
    ZOD_MEMTRACK_MSG_THREAD,
    ZOD_MEMTRACK_MSG_EVENT,
    ZOD_MEMTRACK_MSG_DROP,
    ZOD_MEMTRACK_MSG_SNAPSHOT,
    ZOD_MEMTRACK_MSG_EVENT_PACKED =
        8,
    ZOD_MEMTRACK_MSG_POLICY = 9,
} zod_memtrack_msg_type;

typedef struct zod_memtrack_header {
    _1byte type;
    _1byte flags;
    _4byte length;
} zod_memtrack_header;

typedef struct zod_memtrack_hello {
    _2byte version;
    _1byte byte_order;
    _1byte event_size;
    _8byte ticks_base;
    _8byte utc_base_ns;
} zod_memtrack_hello;

typedef struct zod_memtrack_text {
    _4byte      id;
    const char *text;
    size_t      length;
} zod_memtrack_text;

typedef struct zod_memtrack_policy_text {
    _4byte      id;
    _1byte      kind;
    const char *text;
    size_t      length;
} zod_memtrack_policy_text;

typedef struct zod_memtrack_drop {
    _4byte thread;
    _8byte count;
    _8byte time_ns;
} zod_memtrack_drop;

typedef struct zod_memtrack_wbatch {
    const zod_mem_event *events;
    _4byte               count;
} zod_memtrack_wbatch;

typedef struct zod_memtrack_rbatch {
    const void *body;
    size_t      body_len;
    _4byte      count;
    _1byte      packed;
} zod_memtrack_rbatch;

typedef struct zod_memtrack_event_iter {
    const unsigned char *body;
    size_t               body_len;
    size_t               pos;
    _4byte               remaining;
    _1byte               packed;
    _8byte               time_ns;
    _8byte               policy;
    _4byte               thread;
} zod_memtrack_event_iter;

typedef struct zod_memtrack_packed_state {
    _8byte time_ns;
    _8byte policy;
    _4byte thread;
} zod_memtrack_packed_state;

typedef union zod_memtrack_msg {
    zod_memtrack_hello       hello;
    zod_memtrack_text        text;
    zod_memtrack_wbatch      wbatch;
    zod_memtrack_rbatch      rbatch;
    zod_memtrack_drop        drop;
    zod_memtrack_policy_text policy;
} zod_memtrack_msg;

#endif
#ifndef ZOD_MEMTRACK_WRITER_H
#define ZOD_MEMTRACK_WRITER_H

#include <stddef.h>

#ifndef ZOD_MEMTRACK_TRANSPORT_H
#define ZOD_MEMTRACK_TRANSPORT_H

#include <stddef.h>

typedef struct zod_memtrack_transport_sink {
    zod_memtrack_result (*write)(void *ctx, const void *bytes, size_t len);
    zod_memtrack_result (*flush)(void *ctx);
    void (*wait)(void *ctx);
    void *ctx;
} zod_memtrack_transport_sink;

typedef struct zod_memtrack_transport_source {
    zod_memtrack_result (*read)(void *ctx, void *buf, size_t want, size_t *got);
    void *ctx;
} zod_memtrack_transport_source;

#endif
#ifndef ZOD_SYS_VISIBILITY_H
#define ZOD_SYS_VISIBILITY_H

#if defined(_WIN32) || defined(__CYGWIN__)
    #if defined(ZOD_LIB_STATIC)
        #define ZOD_API
    #elif defined(BUILDING_ZOD_LIB)
        #define ZOD_API __declspec(dllexport)
    #else
        #define ZOD_API __declspec(dllimport)
    #endif
#elif (defined(__GNUC__) || defined(__clang__)) && !defined(_WIN32)
    #define ZOD_API __attribute__((visibility("default")))
#else
    #define ZOD_API
#endif

#if (defined(__GNUC__) || defined(__clang__)) && !defined(_WIN32)
    #define ZOD_INTERNAL __attribute__((visibility("hidden")))
#else
    #define ZOD_INTERNAL
#endif

#define ZOD_API_VAR    ZOD_API extern
#define ZOD_STATIC_VAR static

#ifdef __cplusplus
    #define ZOD_EXTERN_C_BEGIN extern "C" {
    #define ZOD_EXTERN_C_END   }
#else
    #define ZOD_EXTERN_C_BEGIN
    #define ZOD_EXTERN_C_END
#endif

#endif

#define ZOD_MEMTRACK_NEVER ((u64)~0ull)

#define ZOD_MEMTRACK_SCRATCH_SIZE(_max_events_) \
    (ZOD_MEMTRACK_HEADER_SIZE + 4u + (size_t)(_max_events_) * ZOD_MEMTRACK_EVENT_SIZE)

#define ZOD_MEMTRACK_PACKED_SCRATCH_SIZE(_max_events_)          \
    (ZOD_MEMTRACK_HEADER_SIZE + ZOD_MEMTRACK_PACKED_HEAD_SIZE + \
     (size_t)(_max_events_) * ZOD_MEMTRACK_PACKED_EVENT_MAX)

typedef struct zod_memtrack_flush_rule {
    u32 max_events;
    u32 max_bytes;
    u64 max_latency_ns;
} zod_memtrack_flush_rule;

typedef enum zod_memtrack_overflow {
    ZOD_MEMTRACK_OVERFLOW_DROP,
    ZOD_MEMTRACK_OVERFLOW_BLOCK,

    ZOD_MEMTRACK_OVERFLOW_FAIL,
} zod_memtrack_overflow;

typedef enum zod_memtrack_event_format {
    ZOD_MEMTRACK_FORMAT_WIDE,
    ZOD_MEMTRACK_FORMAT_PACKED,

} zod_memtrack_event_format;

typedef struct zod_memtrack_writer_policy {
    zod_memtrack_flush_rule   flush;
    zod_memtrack_overflow     overflow;
    zod_memtrack_event_format event_format;
    u64 max_block_ns;
    zod_memtrack_transport_sink sink;
} zod_memtrack_writer_policy;

typedef struct zod_memtrack_writer {
    const zod_memtrack_writer_policy *policy;
    unsigned char                    *scratch;
    size_t                            scratch_cap;
    u32                               pending_events;
    size_t                            pending_bytes;
    zod_memtrack_packed_state         packed_state;
    u64                               oldest_pending_ns;
    u64                               lost_events;
    u64                               lost_first_ns;
    zod_memtrack_result               error;
} zod_memtrack_writer;

ZOD_EXTERN_C_BEGIN

ZOD_API zod_memtrack_result zod_memtrack_writer_init(zod_memtrack_writer              *writer,
                                                     const zod_memtrack_writer_policy *policy,
                                                     void *scratch, size_t scratch_cap);

ZOD_API zod_memtrack_result zod_memtrack_write_hello(zod_memtrack_writer *writer, u64 ticks_base,
                                                     u64 utc_base_ns);
ZOD_API zod_memtrack_result zod_memtrack_write_file_name(zod_memtrack_writer *writer, u32 id,
                                                         const char *text);
ZOD_API zod_memtrack_result zod_memtrack_write_tag(zod_memtrack_writer *writer, u8 id,
                                                   const char *text);
ZOD_API zod_memtrack_result zod_memtrack_write_thread(zod_memtrack_writer *writer, u32 index,
                                                      const char *text);
ZOD_API zod_memtrack_result zod_memtrack_write_policy(zod_memtrack_writer *writer, u32 id, u8 kind,
                                                      const char *text);
ZOD_API zod_memtrack_result zod_memtrack_write_drop(zod_memtrack_writer *writer, u32 thread,
                                                    u64 count, u64 time_ns);

ZOD_API zod_memtrack_result zod_memtrack_write_events(zod_memtrack_writer *writer,
                                                      const zod_mem_event *events, u32 count);

ZOD_API zod_memtrack_result zod_memtrack_tick(zod_memtrack_writer *writer, u64 now_ns);

ZOD_API zod_memtrack_result zod_memtrack_flush(zod_memtrack_writer *writer);

ZOD_API zod_memtrack_result zod_memtrack_writer_error(const zod_memtrack_writer *writer);

ZOD_API u64 zod_memtrack_writer_lost(const zod_memtrack_writer *writer);

ZOD_EXTERN_C_END

#endif

#ifndef ZOD_MEMTRACK_MAX_FILES
    #define ZOD_MEMTRACK_MAX_FILES 2048u
#endif

#ifndef ZOD_MEMTRACK_MAX_TARGETS
    #define ZOD_MEMTRACK_MAX_TARGETS 4u
#endif

#define ZOD_MEMTRACK_TARGET_BYTES (ZOD_MEMTRACK_MAX_FILES * 24u + 6144u)
#define ZOD_MEMTRACK_TARGET_WORDS ((ZOD_MEMTRACK_TARGET_BYTES + 7u) / 8u)

typedef struct zod_memtrack_target_cfg {
    const zod_memtrack_writer_policy *policy;
    void                             *scratch;
    size_t                            scratch_cap;

    void (*on_close)(void *ctx);
    void *on_close_ctx;
} zod_memtrack_target_cfg;

typedef enum zod_memtrack_target_state {
    ZOD_MEMTRACK_TARGET_CLOSED,
    ZOD_MEMTRACK_TARGET_OPEN,
    ZOD_MEMTRACK_TARGET_FAILED,
} zod_memtrack_target_state;

typedef struct zod_memtrack_target {
    unsigned long long storage[ZOD_MEMTRACK_TARGET_WORDS];
} zod_memtrack_target;

ZOD_EXTERN_C_BEGIN

ZOD_API zod_memtrack_result zod_memtrack_target_open(zod_memtrack_target           *target,
                                                     const zod_memtrack_target_cfg *cfg);

ZOD_API zod_memtrack_result zod_memtrack_target_close(zod_memtrack_target *target);

ZOD_API zod_memtrack_target_state zod_memtrack_target_state_of(const zod_memtrack_target *target);

ZOD_API zod_memtrack_result zod_memtrack_target_error(const zod_memtrack_target *target);

ZOD_API unsigned long long zod_memtrack_target_unnamed_files(const zod_memtrack_target *target);

ZOD_EXTERN_C_END

#endif
#ifndef ZOD_MEMTRACK_STREAM_H
#define ZOD_MEMTRACK_STREAM_H

#ifndef ZOD_MEMTRACK_READER_H
#define ZOD_MEMTRACK_READER_H

#include <stddef.h>

#ifndef ZOD_MEMTRACK_CODEC_H
#define ZOD_MEMTRACK_CODEC_H

#include <stddef.h>

ZOD_EXTERN_C_BEGIN

ZOD_API zod_memtrack_result zod_memtrack_encode_message(zod_memtrack_msg_type   type,
                                                        const zod_memtrack_msg *msg, void *out,
                                                        size_t cap, size_t *out_len);

ZOD_API zod_memtrack_result zod_memtrack_decode_message(zod_memtrack_msg_type type,
                                                        const void *body, size_t len,
                                                        zod_memtrack_msg *msg);

ZOD_API size_t zod_memtrack_encode_header(const zod_memtrack_header *header, void *out, size_t cap);

ZOD_API zod_memtrack_result zod_memtrack_decode_header(const void *bytes, size_t len,
                                                       zod_memtrack_header *header);

ZOD_EXTERN_C_END

#endif

#define ZOD_MEMTRACK_READER_BUF_SIZE (ZOD_MEMTRACK_HEADER_SIZE + ZOD_MEMTRACK_MAX_PAYLOAD)
#define ZOD_MEMTRACK_READER_BUF_MIN  (ZOD_MEMTRACK_HEADER_SIZE + ZOD_MEMTRACK_HELLO_SIZE)

typedef struct zod_memtrack_reader {
    zod_memtrack_transport_source source;
    unsigned char                *storage;
    size_t                        storage_cap;
    size_t                        start;
    size_t                        held_bytes;
    size_t                        last_len;
    bool                          hello_seen;
    zod_memtrack_result           error;
} zod_memtrack_reader;

ZOD_EXTERN_C_BEGIN

ZOD_API zod_memtrack_result zod_memtrack_reader_init(zod_memtrack_reader                 *reader,
                                                     const zod_memtrack_transport_source *source,
                                                     void *storage, size_t storage_cap);

ZOD_API zod_memtrack_result zod_memtrack_next(zod_memtrack_reader   *reader,
                                              zod_memtrack_msg_type *type, zod_memtrack_msg *msg);

ZOD_API zod_memtrack_result zod_memtrack_event_at(const zod_memtrack_rbatch *batch, _4byte index,
                                                  zod_mem_event *out);

ZOD_API zod_memtrack_result zod_memtrack_events_begin(zod_memtrack_event_iter   *iter,
                                                      const zod_memtrack_rbatch *batch);

ZOD_API zod_memtrack_result zod_memtrack_events_next(zod_memtrack_event_iter *iter,
                                                     zod_mem_event           *out);

ZOD_EXTERN_C_END

#endif
#ifndef ZOD_MEMTRACK_WRITER_PRESET_H
#define ZOD_MEMTRACK_WRITER_PRESET_H

#ifndef ZOD_MEMTRACK_BATCH_EVENTS
    #define ZOD_MEMTRACK_BATCH_EVENTS 63u
#endif
#ifndef ZOD_MEMTRACK_BATCH_BYTES
    #define ZOD_MEMTRACK_BATCH_BYTES 4096u
#endif
#define ZOD_MEMTRACK_BATCH_SCRATCH ZOD_MEMTRACK_SCRATCH_SIZE(ZOD_MEMTRACK_BATCH_EVENTS)

#ifndef ZOD_MEMTRACK_STREAM_EVENTS
    #define ZOD_MEMTRACK_STREAM_EVENTS 8u
#endif
#ifndef ZOD_MEMTRACK_STREAM_BYTES
    #define ZOD_MEMTRACK_STREAM_BYTES 512u
#endif
#ifndef ZOD_MEMTRACK_STREAM_LATENCY_NS
    #define ZOD_MEMTRACK_STREAM_LATENCY_NS (10ull * 1000ull * 1000ull)
#endif
#define ZOD_MEMTRACK_STREAM_SCRATCH ZOD_MEMTRACK_SCRATCH_SIZE(ZOD_MEMTRACK_STREAM_EVENTS)

ZOD_STATIC_INLINE zod_memtrack_writer_policy
zod_memtrack_writer_batch(zod_memtrack_transport_sink sink) {
    zod_memtrack_writer_policy policy;

    policy.flush.max_events     = ZOD_MEMTRACK_BATCH_EVENTS;
    policy.flush.max_bytes      = ZOD_MEMTRACK_BATCH_BYTES;
    policy.flush.max_latency_ns = ZOD_MEMTRACK_NEVER;
    policy.overflow             = ZOD_MEMTRACK_OVERFLOW_BLOCK;
    policy.event_format         = ZOD_MEMTRACK_FORMAT_WIDE;
    policy.max_block_ns         = ZOD_MEMTRACK_NEVER;
    policy.sink                 = sink;

    return policy;
}

ZOD_STATIC_INLINE zod_memtrack_writer_policy
zod_memtrack_writer_stream(zod_memtrack_transport_sink sink) {
    zod_memtrack_writer_policy policy;

    policy.flush.max_events     = ZOD_MEMTRACK_STREAM_EVENTS;
    policy.flush.max_bytes      = ZOD_MEMTRACK_STREAM_BYTES;
    policy.flush.max_latency_ns = ZOD_MEMTRACK_STREAM_LATENCY_NS;
    policy.overflow             = ZOD_MEMTRACK_OVERFLOW_DROP;
    policy.event_format         = ZOD_MEMTRACK_FORMAT_WIDE;
    policy.max_block_ns         = ZOD_MEMTRACK_NEVER;
    policy.sink                 = sink;

    return policy;
}

#endif
#ifndef ZOD_MEMTRACK_TRANSPORT_RAM_H
#define ZOD_MEMTRACK_TRANSPORT_RAM_H

#ifndef ZOD_SYS_BYTES_H
#define ZOD_SYS_BYTES_H

#include <stddef.h>
#include <string.h>

#define ZOD_BITS_PER_BYTE 8u

typedef struct zod_bytes_writer {
    unsigned char *p;
    size_t         cap;
    size_t         len;
    int            overflow;
} zod_bytes_writer;

typedef struct zod_bytes_reader {
    const unsigned char *p;
    size_t               len;
    size_t               pos;
    int                  underflow;
} zod_bytes_reader;

ZOD_STATIC_INLINE zod_bytes_writer zod_bytes_writer_of(void *p, size_t cap) {
    zod_bytes_writer w;

    w.p        = (unsigned char *)p;
    w.cap      = cap;
    w.len      = 0;
    w.overflow = 0;

    return w;
}

ZOD_STATIC_INLINE zod_bytes_reader zod_bytes_reader_of(const void *p, size_t len) {
    zod_bytes_reader r;

    r.p         = (const unsigned char *)p;
    r.len       = len;
    r.pos       = 0;
    r.underflow = 0;

    return r;
}

ZOD_STATIC_INLINE void zod_bytes_put(zod_bytes_writer *w, u64 value, size_t size) {
    if (w->overflow || size > w->cap - w->len) {
        w->overflow = 1;
        return;
    }

    for (size_t i = 0; i < size; i++) {
        w->p[w->len++] = (unsigned char)(value >> (i * ZOD_BITS_PER_BYTE));
    }
}

ZOD_STATIC_INLINE u64 zod_bytes_get(zod_bytes_reader *r, size_t size) {
    u64 value = 0;

    if (r->underflow || size > r->len - r->pos) {
        r->underflow = 1;
        return 0;
    }

    for (size_t i = 0; i < size; i++) {
        value |= (u64)r->p[r->pos++] << (i * ZOD_BITS_PER_BYTE);
    }

    return value;
}

ZOD_STATIC_INLINE void zod_bytes_put_bytes(zod_bytes_writer *w, const void *src, size_t n) {
    if (w->overflow || n > w->cap - w->len) {
        w->overflow = 1;
        return;
    }
    if (n == 0) {
        return;
    }

    memcpy(w->p + w->len, src, n);
    w->len += n;
}

ZOD_STATIC_INLINE void zod_bytes_get_bytes(zod_bytes_reader *r, void *dst, size_t n) {
    if (r->underflow || n > r->len - r->pos) {
        r->underflow = 1;
        return;
    }
    if (n == 0) {
        return;
    }

    memcpy(dst, r->p + r->pos, n);
    r->pos += n;
}

ZOD_STATIC_INLINE void zod_bytes_put_u8(zod_bytes_writer *w, u8 value) {
    zod_bytes_put(w, value, sizeof(u8));
}

ZOD_STATIC_INLINE void zod_bytes_put_u16(zod_bytes_writer *w, u16 value) {
    zod_bytes_put(w, value, sizeof(u16));
}

ZOD_STATIC_INLINE void zod_bytes_put_u32(zod_bytes_writer *w, u32 value) {
    zod_bytes_put(w, value, sizeof(u32));
}

ZOD_STATIC_INLINE void zod_bytes_put_u64(zod_bytes_writer *w, u64 value) {
    zod_bytes_put(w, value, sizeof(u64));
}

ZOD_STATIC_INLINE u8 zod_bytes_get_u8(zod_bytes_reader *r) {
    return (u8)zod_bytes_get(r, sizeof(u8));
}

ZOD_STATIC_INLINE u16 zod_bytes_get_u16(zod_bytes_reader *r) {
    return (u16)zod_bytes_get(r, sizeof(u16));
}

ZOD_STATIC_INLINE u32 zod_bytes_get_u32(zod_bytes_reader *r) {
    return (u32)zod_bytes_get(r, sizeof(u32));
}

ZOD_STATIC_INLINE u64 zod_bytes_get_u64(zod_bytes_reader *r) {
    return zod_bytes_get(r, sizeof(u64));
}

#endif

ZOD_EXTERN_C_BEGIN

ZOD_API zod_memtrack_transport_sink zod_memtrack_sink_to_ram(zod_bytes_writer *log_writer);

ZOD_API zod_memtrack_transport_source zod_memtrack_source_from_ram(zod_bytes_reader *log_reader);

ZOD_EXTERN_C_END

#endif
#ifndef ZOD_MEMTRACK_TRANSPORT_TEE_H
#define ZOD_MEMTRACK_TRANSPORT_TEE_H

#define ZOD_MEMTRACK_TEE_MAX 4u

typedef struct zod_memtrack_tee {
    zod_memtrack_transport_sink sinks[ZOD_MEMTRACK_TEE_MAX];
    unsigned int                count;
} zod_memtrack_tee;

ZOD_EXTERN_C_BEGIN

ZOD_API zod_memtrack_transport_sink zod_memtrack_sink_tee(zod_memtrack_tee                  *tee,
                                                          const zod_memtrack_transport_sink *sinks,
                                                          unsigned int                       count);

ZOD_EXTERN_C_END

#endif

#endif
#ifndef ZOD_MEMTRACK_TRANSPORT_FILE_H
#define ZOD_MEMTRACK_TRANSPORT_FILE_H

#ifndef ZOD_SYS_FILE_H
#define ZOD_SYS_FILE_H

#include <stddef.h>

#define ZOD_FILE_STORAGE_SIZE  16
#define ZOD_FILE_STORAGE_WORDS (ZOD_FILE_STORAGE_SIZE / 8)

typedef enum zod_file_mode {
    ZOD_FILE_READ,
    ZOD_FILE_WRITE,
    ZOD_FILE_APPEND,
} zod_file_mode;

typedef enum zod_file_result {
    ZOD_FILE_OK = 0,
    ZOD_FILE_ERR_ARG,
    ZOD_FILE_ERR_STATE,
    ZOD_FILE_ERR_OPEN,
    ZOD_FILE_ERR_IO,
    ZOD_FILE_EOF,
} zod_file_result;

typedef struct zod_file {
    unsigned long long storage[ZOD_FILE_STORAGE_WORDS];
} zod_file;

ZOD_EXTERN_C_BEGIN

ZOD_API zod_file_result zod_file_open(zod_file *f, const char *path, zod_file_mode mode);

ZOD_API zod_file_result zod_file_read(zod_file *f, void *buf, size_t len, size_t *out_read);

ZOD_API zod_file_result zod_file_write(zod_file *f, const void *buf, size_t len);

ZOD_API zod_file_result zod_file_flush(zod_file *f);

ZOD_API zod_file_result zod_file_seek(zod_file *f, unsigned long long offset);

ZOD_API zod_file_result zod_file_size(zod_file *f, unsigned long long *out_size);

ZOD_API void zod_file_close(zod_file *f);

ZOD_EXTERN_C_END

#endif

ZOD_EXTERN_C_BEGIN

ZOD_API zod_memtrack_transport_sink zod_memtrack_sink_to_file(zod_file *log_file);

ZOD_API zod_memtrack_transport_source zod_memtrack_source_from_file(zod_file *log_file);

ZOD_EXTERN_C_END

#endif
#ifndef ZOD_MEMTRACK_TRANSPORT_SOCKET_H
#define ZOD_MEMTRACK_TRANSPORT_SOCKET_H

#include <stddef.h>

#ifndef ZOD_SYS_NET_H
#define ZOD_SYS_NET_H

#include <stddef.h>

#define ZOD_NET_SOCKET_STORAGE_SIZE   128
#define ZOD_NET_ADDRESS_STORAGE_SIZE  32

#define ZOD_NET_SOCKET_STORAGE_WORDS  (ZOD_NET_SOCKET_STORAGE_SIZE / 8)
#define ZOD_NET_ADDRESS_STORAGE_WORDS (ZOD_NET_ADDRESS_STORAGE_SIZE / 8)

typedef enum zod_net_result {
    ZOD_NET_OK = 0,
    ZOD_NET_ERR_ARG,
    ZOD_NET_ERR_STATE,
    ZOD_NET_ERR_ADDRESS,
    ZOD_NET_ERR_CONNECT,
    ZOD_NET_ERR_BIND,
    ZOD_NET_ERR_IO,
    ZOD_NET_ERR_TRUNC,
    ZOD_NET_AGAIN,
    ZOD_NET_CLOSED,
} zod_net_result;

typedef enum zod_net_state {
    ZOD_NET_STATE_CLOSED,
    ZOD_NET_STATE_CONNECTING,
    ZOD_NET_STATE_OPEN,
} zod_net_state;

typedef enum zod_net_protocol {
    ZOD_NET_TCP,
    ZOD_NET_UDP,
} zod_net_protocol;

typedef enum zod_net_overflow {
    ZOD_NET_SEND_PARTIAL,
    ZOD_NET_SEND_WAIT,
} zod_net_overflow;

typedef struct zod_net_tcp_options {
    zod_net_overflow   overflow;
    unsigned long long connect_timeout_ns;
    unsigned long long send_timeout_ns;
    unsigned long long keepalive_idle_ns;
    unsigned int       nodelay;
    unsigned int       backlog;
} zod_net_tcp_options;

typedef struct zod_net_udp_options {
    unsigned int broadcast;
    unsigned int max_payload;
} zod_net_udp_options;

typedef struct zod_net_policy {
    zod_net_protocol   type;
    unsigned long long recv_timeout_ns;
    unsigned int       recv_buffer_bytes;
    unsigned int       send_buffer_bytes;
    union {
        zod_net_tcp_options tcp;
        zod_net_udp_options udp;
    } protocol;
} zod_net_policy;

typedef struct zod_net_socket {
    unsigned long long storage[ZOD_NET_SOCKET_STORAGE_WORDS];
} zod_net_socket;

typedef struct zod_net_address {
    unsigned long long storage[ZOD_NET_ADDRESS_STORAGE_WORDS];
} zod_net_address;

ZOD_EXTERN_C_BEGIN

ZOD_API zod_net_result zod_net_address_make(zod_net_address *address, const char *host,
                                            unsigned short port);

ZOD_API zod_net_result zod_net_connect(zod_net_socket *socket, const zod_net_policy *policy,
                                       const char *host, unsigned short port);

ZOD_API zod_net_result zod_net_connect_begin(zod_net_socket *socket, const zod_net_policy *policy,
                                             const zod_net_address *address);

ZOD_API zod_net_result zod_net_connect_poll(zod_net_socket *socket);

ZOD_API zod_net_state zod_net_state_of(const zod_net_socket *socket);

ZOD_API zod_net_result zod_net_listen(zod_net_socket *server, const zod_net_policy *policy,
                                      unsigned short port);

ZOD_API zod_net_result zod_net_policy_of(const zod_net_socket *socket, zod_net_policy *out_policy);

ZOD_API zod_net_result zod_net_port(const zod_net_socket *socket, unsigned short *out_port);

ZOD_API zod_net_result zod_net_accept(zod_net_socket *server, zod_net_socket *out_client,
                                      unsigned long long timeout_ns);

ZOD_API zod_net_result zod_net_send(zod_net_socket *socket, const void *buffer, size_t length,
                                    size_t *out_count);

ZOD_API zod_net_result zod_net_recv(zod_net_socket *socket, void *buffer, size_t capacity,
                                    size_t *out_count);

ZOD_API zod_net_result zod_net_udp_open(zod_net_socket *socket, const zod_net_policy *policy,
                                        unsigned short port);

ZOD_API zod_net_result zod_net_sendto(zod_net_socket *socket, const zod_net_address *to,
                                      const void *buffer, size_t length);

ZOD_API zod_net_result zod_net_recvfrom(zod_net_socket *socket, void *buffer, size_t capacity,
                                        size_t *out_count, zod_net_address *out_from);

ZOD_API void zod_net_close(zod_net_socket *socket);

ZOD_EXTERN_C_END

#endif

typedef enum zod_memtrack_socket_kind {
    ZOD_MEMTRACK_SOCKET_TCP,
    ZOD_MEMTRACK_SOCKET_UDP,
} zod_memtrack_socket_kind;

typedef struct zod_memtrack_socket_cfg {
    zod_memtrack_socket_kind kind;
    zod_net_socket          *socket;
    const zod_net_address   *peer;
    void                    *staging;
    size_t                   staging_capacity;
} zod_memtrack_socket_cfg;

typedef struct zod_memtrack_socket {
    zod_memtrack_socket_kind kind;
    zod_net_socket          *socket;
    const zod_net_address   *peer;
    unsigned char           *staging;
    size_t                   staging_capacity;
    size_t                   max_write;
    size_t                   staging_start;
    size_t                   staging_end;
} zod_memtrack_socket;

ZOD_EXTERN_C_BEGIN

ZOD_API zod_memtrack_result zod_memtrack_socket_init(zod_memtrack_socket           *state,
                                                     const zod_memtrack_socket_cfg *cfg);

ZOD_API zod_memtrack_transport_sink zod_memtrack_sink_to_socket(zod_memtrack_socket *state);

ZOD_API zod_memtrack_transport_source zod_memtrack_source_from_socket(zod_memtrack_socket *state);

ZOD_API size_t zod_memtrack_socket_max_write(const zod_memtrack_socket *state);

ZOD_API size_t zod_memtrack_socket_pending(const zod_memtrack_socket *state);

ZOD_EXTERN_C_END

#endif
#ifndef ZOD_MEMTRACK_H
#define ZOD_MEMTRACK_H

#include <stddef.h>

#define ZOD_MEMTRACK_RING_EVENTS 1024u
#define ZOD_MEMTRACK_MAX_THREADS 64u

typedef struct zod_memtrack_cfg {
    unsigned int ring_events;
    unsigned int min_size;
    unsigned int sample_every;
} zod_memtrack_cfg;

typedef struct zod_memtrack_stats {
    unsigned long long events;
    unsigned long long dropped;
    unsigned long long
                 unnamed_files;
    unsigned int threads;
    unsigned int ring_events;
} zod_memtrack_stats;

typedef void (*zod_memtrack_consume_fn)(void *ctx, const zod_mem_event *event);

ZOD_EXTERN_C_BEGIN

ZOD_API zod_memtrack_result zod_memtrack_start(const zod_memtrack_cfg *cfg);

ZOD_API zod_memtrack_result zod_memtrack_stop(void);

ZOD_API zod_memtrack_result zod_memtrack_pump(unsigned long long now_ns);

ZOD_API unsigned int zod_memtrack_drain(zod_memtrack_consume_fn fn, void *ctx);

ZOD_API zod_memtrack_stats zod_memtrack_stats_get(void);

ZOD_API void zod_memtrack_thread_name(const char *name);

ZOD_EXTERN_C_END

#endif
#ifndef ZOD_MEMTRACK_BUILDER_H
#define ZOD_MEMTRACK_BUILDER_H

#include <stddef.h>

#define ZOD_MEMTRACK_BUILDER_SCRATCH ZOD_MEMTRACK_PACKED_SCRATCH_SIZE(ZOD_MEMTRACK_BATCH_EVENTS)

typedef enum zod_memtrack_mode {
    ZOD_MEMTRACK_MODE_FRAME,
    ZOD_MEMTRACK_MODE_LIVE,
} zod_memtrack_mode;

typedef enum zod_memtrack_resolve {
    ZOD_MEMTRACK_RESOLVE_NAMES,
    ZOD_MEMTRACK_RESOLVE_NUMERIC,
} zod_memtrack_resolve;

typedef enum zod_memtrack_output_state {
    ZOD_MEMTRACK_OUTPUT_CLOSED,
    ZOD_MEMTRACK_OUTPUT_CONNECTING,
    ZOD_MEMTRACK_OUTPUT_OPEN,
    ZOD_MEMTRACK_OUTPUT_FAILED,
} zod_memtrack_output_state;

typedef struct zod_memtrack_out_cfg {
    zod_memtrack_mode         mode;
    zod_memtrack_event_format format;
    zod_memtrack_overflow     overflow;
    unsigned long long        max_block_ns;
} zod_memtrack_out_cfg;

typedef struct zod_memtrack_file_target {
    zod_memtrack_out_cfg out;
    const char          *path;
    zod_file_mode        file_mode;

    zod_memtrack_target        target;
    zod_memtrack_writer_policy policy;
    zod_file                   file;
    unsigned char              scratch[ZOD_MEMTRACK_BUILDER_SCRATCH];
} zod_memtrack_file_target;

typedef struct zod_memtrack_ram_target {
    zod_memtrack_out_cfg out;
    void                *buffer;
    size_t               capacity;

    zod_memtrack_target        target;
    zod_memtrack_writer_policy policy;
    zod_bytes_writer           written;
    unsigned char              scratch[ZOD_MEMTRACK_BUILDER_SCRATCH];
} zod_memtrack_ram_target;

typedef struct zod_memtrack_net_target {
    zod_memtrack_out_cfg out;
    const char          *host;
    zod_memtrack_resolve resolve;
    unsigned short       port;
    unsigned long long   connect_timeout_ns;

    zod_memtrack_target        target;
    zod_memtrack_writer_policy policy;
    zod_net_socket             socket;
    zod_memtrack_socket        transport;
    unsigned char              staging[ZOD_MEMTRACK_BUILDER_SCRATCH];
    unsigned char              scratch[ZOD_MEMTRACK_BUILDER_SCRATCH];
} zod_memtrack_net_target;

ZOD_EXTERN_C_BEGIN

ZOD_API zod_memtrack_result zod_memtrack_builder_file(zod_memtrack_file_target *target,
                                                      const char               *path);
ZOD_API zod_memtrack_result zod_memtrack_builder_ram(zod_memtrack_ram_target *target, void *buffer,
                                                     size_t capacity);
ZOD_API zod_memtrack_result zod_memtrack_builder_net(zod_memtrack_net_target *target,
                                                     const char *host, unsigned short port);

ZOD_API zod_memtrack_result       zod_memtrack_file_open(zod_memtrack_file_target *target);
ZOD_API zod_memtrack_result       zod_memtrack_file_close(zod_memtrack_file_target *target);
ZOD_API zod_memtrack_output_state zod_memtrack_file_state(const zod_memtrack_file_target *target);

ZOD_API zod_memtrack_result       zod_memtrack_ram_open(zod_memtrack_ram_target *target);
ZOD_API zod_memtrack_result       zod_memtrack_ram_close(zod_memtrack_ram_target *target);
ZOD_API zod_memtrack_output_state zod_memtrack_ram_state(const zod_memtrack_ram_target *target);

ZOD_API size_t zod_memtrack_ram_size(const zod_memtrack_ram_target *target);

ZOD_API zod_memtrack_result zod_memtrack_net_open(zod_memtrack_net_target *target);

ZOD_API zod_memtrack_result zod_memtrack_net_poll(zod_memtrack_net_target *target);

ZOD_API zod_memtrack_result       zod_memtrack_net_close(zod_memtrack_net_target *target);
ZOD_API zod_memtrack_output_state zod_memtrack_net_state(const zod_memtrack_net_target *target);

ZOD_EXTERN_C_END

#endif
#ifndef ZOD_SYS_ARG_H
#define ZOD_SYS_ARG_H

#include <stddef.h>

#ifndef ZOD_ARG_MAX_COUNT
    #define ZOD_ARG_MAX_COUNT 64u
#endif

typedef enum zod_arg_result {
    ZOD_ARG_OK = 0,
    ZOD_ARG_ERR_ARG,
    ZOD_ARG_ERR_SYNTAX,
    ZOD_ARG_ERR_LIMIT,
    ZOD_ARG_ERR_SIZE
} zod_arg_result;

typedef struct zod_arg {
    unsigned int count;
    const char  *tokens[ZOD_ARG_MAX_COUNT];
} zod_arg;

ZOD_EXTERN_C_BEGIN

ZOD_API void zod_arg_clear(zod_arg *arg);

ZOD_API zod_arg_result zod_arg_parse_from_line(zod_arg *arg, char *line);

ZOD_API zod_arg_result zod_arg_parse_from_argv(zod_arg *arg, int argc, const char *const *argv);

ZOD_API zod_arg_result zod_arg_rest(const zod_arg *arg, unsigned int first, char *out, size_t cap);

ZOD_API unsigned int zod_arg_count(const zod_arg *arg);

ZOD_API const char *zod_arg_at(const zod_arg *arg, unsigned int index);

ZOD_EXTERN_C_END

#endif
#ifndef ZOD_SYS_CMD_H
#define ZOD_SYS_CMD_H

#ifndef ZOD_SYS_CMD_STORE_H
#define ZOD_SYS_CMD_STORE_H

#ifndef ZOD_SYS_COLLECTION_HASH_TABLE_H
#define ZOD_SYS_COLLECTION_HASH_TABLE_H

#include <stdint.h>

#ifndef ZOD_SYS_HASH_H
#define ZOD_SYS_HASH_H

#include <stddef.h>

#ifndef ZOD_SYS_HASH_FNV_H
#define ZOD_SYS_HASH_FNV_H

#include <stddef.h>

#define ZOD_HASH_FNV_OFFSET 2166136261u
#define ZOD_HASH_FNV_PRIME  16777619u
#define ZOD_HASH_CASE_BIT   0x20u

ZOD_STATIC_INLINE unsigned int zod_hash_fnv1a_bytes(const void *data, size_t len) {
    const unsigned char *bytes = (const unsigned char *)data;
    unsigned int         hash  = ZOD_HASH_FNV_OFFSET;

    for (size_t i = 0; i < len; i++) {
        hash ^= bytes[i];
        hash *= ZOD_HASH_FNV_PRIME;
    }

    return hash;
}

ZOD_STATIC_INLINE unsigned int zod_hash_fnv1a_str(const char *text) {
    unsigned int hash = ZOD_HASH_FNV_OFFSET;

    for (; *text; text++) {
        hash ^= (unsigned char)*text;
        hash *= ZOD_HASH_FNV_PRIME;
    }

    return hash;
}

ZOD_STATIC_INLINE unsigned int zod_hash_fnv1a_str_nocase(const char *text) {
    unsigned int hash = ZOD_HASH_FNV_OFFSET;

    for (; *text; text++) {
        unsigned char c = (unsigned char)*text;

        if (c >= 'A' && c <= 'Z') {
            c |= ZOD_HASH_CASE_BIT;
        }

        hash ^= c;
        hash *= ZOD_HASH_FNV_PRIME;
    }

    return hash;
}

#endif

#define ZOD_HASH_GOLDEN_64 0x9E3779B97F4A7C15ull
#define ZOD_HASH_U64_SHIFT 32

typedef enum zod_hash_func {
    ZOD_HASH_FNV1A_32 = 0,
    ZOD_HASH_FUNC_COUNT,
} zod_hash_func;

ZOD_STATIC_INLINE unsigned int zod_hash_bytes(zod_hash_func func, const void *data, size_t len) {
    switch (func) {
        case ZOD_HASH_FNV1A_32:
        case ZOD_HASH_FUNC_COUNT:
            break;
    }

    return zod_hash_fnv1a_bytes(data, len);
}

ZOD_STATIC_INLINE unsigned int zod_hash_str(zod_hash_func func, const char *text) {
    switch (func) {
        case ZOD_HASH_FNV1A_32:
        case ZOD_HASH_FUNC_COUNT:
            break;
    }

    return zod_hash_fnv1a_str(text);
}

ZOD_STATIC_INLINE unsigned int zod_hash_str_nocase(const char *text) {
    return zod_hash_fnv1a_str_nocase(text);
}

ZOD_STATIC_INLINE unsigned int zod_hash_u64(unsigned long long value) {
    return (unsigned int)((value * ZOD_HASH_GOLDEN_64) >> ZOD_HASH_U64_SHIFT);
}

#endif
#ifndef ZOD_SYS_HASH_INDEX_H
#define ZOD_SYS_HASH_INDEX_H

#include <stddef.h>

#define ZOD_HASH_NONE                   0xFFFFFFFFu
#define ZOD_HASH_INDEX_MAX_CAP          (1u << 30)

#define ZOD_HASH_INDEX_BYTES_MAX(_cap_) ((size_t)(_cap_) * 3 * sizeof(unsigned int))

typedef enum zod_hash_result {
    ZOD_HASH_OK = 0,
    ZOD_HASH_ERR_ARG,
    ZOD_HASH_ERR_SIZE,
} zod_hash_result;

typedef struct zod_hash_index {
    unsigned int *heads;
    unsigned int *next;
    unsigned int  hash_mask;
    unsigned int  cap;
} zod_hash_index;

ZOD_EXTERN_C_BEGIN

ZOD_API unsigned int zod_hash_index_buckets(unsigned int cap);

ZOD_API size_t zod_hash_index_bytes(unsigned int cap);

ZOD_API zod_hash_result zod_hash_index_init(zod_hash_index *idx, void *mem, size_t mem_bytes,
                                            unsigned int cap);

ZOD_API zod_hash_result zod_hash_index_attach(zod_hash_index *idx, unsigned int *heads,
                                              unsigned int buckets, unsigned int *next,
                                              unsigned int cap);

ZOD_API void zod_hash_index_clear(zod_hash_index *idx);

ZOD_API void zod_hash_index_add(zod_hash_index *idx, unsigned int hash, unsigned int position);

ZOD_API void zod_hash_index_remove(zod_hash_index *idx, unsigned int hash, unsigned int position);

ZOD_API void zod_hash_index_move(zod_hash_index *idx, unsigned int hash, unsigned int from,
                                 unsigned int to);

ZOD_API unsigned int zod_hash_index_spread(const zod_hash_index *idx);

ZOD_EXTERN_C_END

ZOD_STATIC_INLINE unsigned int zod_hash_index_first(const zod_hash_index *idx, unsigned int hash) {
    unsigned int slot = idx->heads[hash & idx->hash_mask];

    return slot == 0 ? ZOD_HASH_NONE : slot - 1;
}

ZOD_STATIC_INLINE unsigned int zod_hash_index_next(const zod_hash_index *idx,
                                                   unsigned int          position) {
    unsigned int slot = idx->next[position];

    return slot == 0 ? ZOD_HASH_NONE : slot - 1;
}

#endif

#define ZOD_HASH_TABLE_FILL_1_(_v_) ((_v_) | ((_v_) >> 1))
#define ZOD_HASH_TABLE_FILL_2_(_v_) \
    (ZOD_HASH_TABLE_FILL_1_(_v_) | (ZOD_HASH_TABLE_FILL_1_(_v_) >> 2))
#define ZOD_HASH_TABLE_FILL_3_(_v_) \
    (ZOD_HASH_TABLE_FILL_2_(_v_) | (ZOD_HASH_TABLE_FILL_2_(_v_) >> 4))
#define ZOD_HASH_TABLE_FILL_4_(_v_) \
    (ZOD_HASH_TABLE_FILL_3_(_v_) | (ZOD_HASH_TABLE_FILL_3_(_v_) >> 8))
#define ZOD_HASH_TABLE_FILL_5_(_v_) \
    (ZOD_HASH_TABLE_FILL_4_(_v_) | (ZOD_HASH_TABLE_FILL_4_(_v_) >> 16))

#define ZOD_HASH_TABLE_BUCKETS_(_cap_) \
    (ZOD_HASH_TABLE_FILL_5_((unsigned int)(_cap_) - 1u) + 1u + ((unsigned int)(_cap_) == 1u))

#if defined(__GNUC__) || defined(__clang__)
    #define ZOD_HASH_TABLE_FN_ __attribute__((unused)) ZOD_STATIC_INLINE
#else
    #define ZOD_HASH_TABLE_FN_ ZOD_STATIC_INLINE
#endif

typedef enum zod_hash_table_result {
    ZOD_HASH_TABLE_ADDED,
    ZOD_HASH_TABLE_REPLACED,
    ZOD_HASH_TABLE_FULL,
    ZOD_HASH_TABLE_REMOVED,
    ZOD_HASH_TABLE_MISSING,
} zod_hash_table_result;

#define zod_hash_table_count(_table_)         ((_table_)->count)
#define zod_hash_table_capacity(_table_)      (sizeof((_table_)->keys) / sizeof((_table_)->keys[0]))

#define zod_hash_table_mem_allocated(_table_) (sizeof(*(_table_)))

#define zod_hash_table_mem_used(_table_)                                             \
    (sizeof((_table_)->heads) + sizeof((_table_)->count) +                           \
     (_table_)->count * (sizeof((_table_)->keys[0]) + sizeof((_table_)->values[0]) + \
                         sizeof((_table_)->hashes[0]) + sizeof((_table_)->next[0])))

#define zod_hash_table_clear(_table_)                          \
    do {                                                       \
        memset((_table_)->heads, 0, sizeof((_table_)->heads)); \
        (_table_)->count = 0;                                  \
    } while (0)

ZOD_STATIC_INLINE int zod_hash_table_str_eq(const char *left, const char *right) {
    return strcmp(left, right) == 0;
}

ZOD_STATIC_INLINE u32 zod_hash_table_u32_hash(u32 key) { return zod_hash_u64(key); }

ZOD_STATIC_INLINE int zod_hash_table_u32_eq(u32 left, u32 right) { return left == right; }

ZOD_STATIC_INLINE void zod_hash_table_view_(zod_hash_index *view, const unsigned int *heads,
                                            const unsigned int *next, unsigned int buckets,
                                            unsigned int cap) {
    view->heads     = (unsigned int *)(uintptr_t)heads;
    view->next      = (unsigned int *)(uintptr_t)next;
    view->hash_mask = buckets - 1u;
    view->cap       = cap;
}

#define ZOD_HASH_TABLE_DEF(_name_, _key_t_, _value_t_, _capacity_, _hash_fn_, _eq_fn_)            \
    typedef struct {                                                                              \
        _key_t_      keys[_capacity_];                                                            \
        _value_t_    values[_capacity_];                                                          \
        unsigned int hashes[_capacity_];                                                          \
        unsigned int next[_capacity_];                                                            \
        unsigned int heads[ZOD_HASH_TABLE_BUCKETS_(_capacity_)];                                  \
        unsigned int count;                                                                       \
    } zod_hash_table_##_name_;                                                                    \
                                                                                                  \
    ZOD_HASH_TABLE_FN_ unsigned int zod_hash_table_##_name_##_locate_(                            \
        const zod_hash_table_##_name_ *table, _key_t_ key, unsigned int hash) {                   \
        zod_hash_index index;                                                                     \
                                                                                                  \
        zod_hash_table_view_(&index, table->heads, table->next,                                   \
                             ZOD_HASH_TABLE_BUCKETS_(_capacity_), _capacity_);                    \
                                                                                                  \
        for (unsigned int i = zod_hash_index_first(&index, hash); i != ZOD_HASH_NONE;             \
             i              = zod_hash_index_next(&index, i)) {                                   \
            if (table->hashes[i] == hash && _eq_fn_(table->keys[i], key)) {                       \
                return i;                                                                         \
            }                                                                                     \
        }                                                                                         \
                                                                                                  \
        return ZOD_HASH_NONE;                                                                     \
    }                                                                                             \
                                                                                                  \
    ZOD_HASH_TABLE_FN_ unsigned int zod_hash_table_##_name_##_find(                               \
        const zod_hash_table_##_name_ *table, _key_t_ key) {                                      \
        return zod_hash_table_##_name_##_locate_(table, key, _hash_fn_(key));                     \
    }                                                                                             \
                                                                                                  \
    ZOD_HASH_TABLE_FN_ _value_t_ *zod_hash_table_##_name_##_get(zod_hash_table_##_name_ *table,   \
                                                                _key_t_                  key) {   \
        unsigned int pos = zod_hash_table_##_name_##_find(table, key);                            \
                                                                                                  \
        return pos == ZOD_HASH_NONE ? NULL : &table->values[pos];                                 \
    }                                                                                             \
                                                                                                  \
    ZOD_HASH_TABLE_FN_ zod_hash_table_result zod_hash_table_##_name_##_put(                       \
        zod_hash_table_##_name_ *table, _key_t_ key, _value_t_ value) {                           \
        unsigned int   hash = _hash_fn_(key);                                                     \
        unsigned int   pos  = zod_hash_table_##_name_##_locate_(table, key, hash);                \
        zod_hash_index index;                                                                     \
                                                                                                  \
        if (pos != ZOD_HASH_NONE) {                                                               \
            table->values[pos] = value;                                                           \
            return ZOD_HASH_TABLE_REPLACED;                                                       \
        }                                                                                         \
        if (table->count >= (_capacity_)) {                                                       \
            return ZOD_HASH_TABLE_FULL;                                                           \
        }                                                                                         \
                                                                                                  \
        pos                = table->count++;                                                      \
        table->keys[pos]   = key;                                                                 \
        table->values[pos] = value;                                                               \
        table->hashes[pos] = hash;                                                                \
                                                                                                  \
        zod_hash_table_view_(&index, table->heads, table->next,                                   \
                             ZOD_HASH_TABLE_BUCKETS_(_capacity_), _capacity_);                    \
        zod_hash_index_add(&index, hash, pos);                                                    \
                                                                                                  \
        return ZOD_HASH_TABLE_ADDED;                                                              \
    }                                                                                             \
                                                                                                  \
    ZOD_HASH_TABLE_FN_ zod_hash_table_result zod_hash_table_##_name_##_remove(                    \
        zod_hash_table_##_name_ *table, _key_t_ key) {                                            \
        unsigned int   hole = zod_hash_table_##_name_##_find(table, key);                         \
        unsigned int   last;                                                                      \
        zod_hash_index index;                                                                     \
                                                                                                  \
        if (hole == ZOD_HASH_NONE) {                                                              \
            return ZOD_HASH_TABLE_MISSING;                                                        \
        }                                                                                         \
                                                                                                  \
        last = --table->count;                                                                    \
        zod_hash_table_view_(&index, table->heads, table->next,                                   \
                             ZOD_HASH_TABLE_BUCKETS_(_capacity_), _capacity_);                    \
        zod_hash_index_remove(&index, table->hashes[hole], hole);                                 \
                                                                                                  \
        if (hole != last) {                                                                       \
            zod_hash_index_move(&index, table->hashes[last], last, hole);                         \
            table->keys[hole]   = table->keys[last];                                              \
            table->values[hole] = table->values[last];                                            \
            table->hashes[hole] = table->hashes[last];                                            \
        }                                                                                         \
                                                                                                  \
        return ZOD_HASH_TABLE_REMOVED;                                                            \
    }                                                                                             \
                                                                                                  \
    typedef char zod_hash_table_##_name_##_def_[1]

#endif

#ifndef ZOD_CMD_MAX_ENTRIES
    #define ZOD_CMD_MAX_ENTRIES 64u
#endif

typedef enum zod_cmd_result {
    ZOD_CMD_OK = 0,
    ZOD_CMD_ERR_ARG,
    ZOD_CMD_ERR_NAME,
    ZOD_CMD_ERR_EXISTS,
    ZOD_CMD_ERR_FULL,
    ZOD_CMD_ERR_LONG,
    ZOD_CMD_ERR_SYNTAX,
    ZOD_CMD_ERR_LIMIT,
    ZOD_CMD_ERR_UNKNOWN,
} zod_cmd_result;

typedef struct zod_cmd_node {
    const char *name;
} zod_cmd_node;

typedef void (*zod_cmd_node_fn)(zod_cmd_node *node, void *ctx);

ZOD_HASH_TABLE_DEF(zod_cmd_nodes, const char *, zod_cmd_node *, ZOD_CMD_MAX_ENTRIES,
                   zod_hash_fnv1a_str, zod_hash_table_str_eq);

typedef struct zod_cmd_store {
    zod_hash_table_zod_cmd_nodes table;
} zod_cmd_store;

ZOD_EXTERN_C_BEGIN

ZOD_API zod_cmd_store *zod_cmd_store_default(void);

ZOD_API zod_cmd_result zod_cmd_store_insert(zod_cmd_store *store, zod_cmd_node *node,
                                            zod_cmd_node **existing);

ZOD_API zod_cmd_node *zod_cmd_store_find(const zod_cmd_store *store, const char *name);

ZOD_API void zod_cmd_store_each(const zod_cmd_store *store, zod_cmd_node_fn fn, void *ctx);

ZOD_API unsigned int zod_cmd_store_count(const zod_cmd_store *store);

ZOD_API void zod_cmd_store_reset(zod_cmd_store *store);

ZOD_EXTERN_C_END

#endif

#define ZOD_CMD_NAME_MAX 31

#ifndef ZOD_CMD_LINE_MAX
    #define ZOD_CMD_LINE_MAX 256u
#endif

typedef struct zod_cmd_args {
    char    text[ZOD_CMD_LINE_MAX];
    zod_arg tokens;
} zod_cmd_args;

ZOD_STATIC_INLINE unsigned int zod_cmd_args_count(const zod_cmd_args *args) {
    return zod_arg_count(&args->tokens);
}

ZOD_STATIC_INLINE const char *zod_cmd_args_at(const zod_cmd_args *args, unsigned int index) {
    return zod_arg_at(&args->tokens, index);
}

typedef struct zod_cmd zod_cmd;

typedef void (*zod_cmd_fn)(const zod_cmd_args *args, void *ctx);

typedef void (*zod_cmd_each_fn)(zod_cmd *cmd, void *ctx);

struct zod_cmd {
    zod_cmd_node node;

    const char *description;
    const char *help;
    zod_cmd_fn  fn;
    void       *ctx;
};

typedef char zod_cmd_node_must_be_at_top[offsetof(zod_cmd, node) == 0 ? 1 : -1];

ZOD_EXTERN_C_BEGIN

ZOD_API zod_cmd_result zod_cmd_boot_error(const char **name);

ZOD_API void zod_cmd_init(zod_cmd *cmd, const char *name, const char *description, const char *help,
                          zod_cmd_fn fn, void *ctx);

ZOD_API zod_cmd *zod_cmd_find(const char *name);

ZOD_API void zod_cmd_each(zod_cmd_each_fn fn, void *ctx);

ZOD_API zod_cmd_result zod_cmd_args_parse(zod_cmd_args *args, const char *text);

ZOD_API zod_cmd_result zod_cmd_args_parse_argv(zod_cmd_args *args, int argc,
                                               const char *const *argv);

ZOD_API zod_cmd_result zod_cmd_args_rest(const zod_cmd_args *args, unsigned int first, char *out,
                                         size_t cap);

ZOD_API zod_cmd_result zod_cmd_run(const zod_cmd_args *args);

ZOD_EXTERN_C_END

#if defined(__GNUC__) || defined(__clang__)
    #define ZOD_CMD_HAS_CTOR    1
    #define ZOD_CMD_CTOR_(_fn_) __attribute__((constructor)) static void _fn_(void)
    #define ZOD_CMD_UNUSED_     __attribute__((unused))
#else
    #define ZOD_CMD_HAS_CTOR 0
    #define ZOD_CMD_UNUSED_
#endif

#if ZOD_CMD_HAS_CTOR
    #define ZOD_CMD_C(_ident_, _description_, _help_)                              \
        static void    zod_cmd_fn_##_ident_(const zod_cmd_args *args, void *ctx);  \
        static zod_cmd zod_cmd_##_ident_;                                          \
        ZOD_CMD_CTOR_(zod_cmd_ctor_##_ident_) {                                    \
            zod_cmd_init(&zod_cmd_##_ident_, #_ident_, _description_, _help_,      \
                         zod_cmd_fn_##_ident_, NULL);                              \
        }                                                                          \
        static void zod_cmd_fn_##_ident_(ZOD_CMD_UNUSED_ const zod_cmd_args *args, \
                                         ZOD_CMD_UNUSED_ void               *ctx)
#else
    #define ZOD_CMD_C(_ident_, _description_, _help_)                                 \
        static zod_cmd zod_cmd_##_ident_;                                             \
        static void    zod_cmd_fn_##_ident_(ZOD_CMD_UNUSED_ const zod_cmd_args *args, \
                                            ZOD_CMD_UNUSED_ void               *ctx)
#endif

#endif
#ifndef ZOD_SYS_COLLECTION_H
#define ZOD_SYS_COLLECTION_H

#ifndef ZOD_SYS_COLLECTION_ARRAY_COMMON_H
#define ZOD_SYS_COLLECTION_ARRAY_COMMON_H

#ifndef ZOD_SYS_MEM_H
#define ZOD_SYS_MEM_H

#ifndef ZOD_SYS_MEM_POLICY_H
#define ZOD_SYS_MEM_POLICY_H

#ifndef ZOD_SYS_MEM_TYPES_H
#define ZOD_SYS_MEM_TYPES_H

#ifndef ZOD_SYS_MEM_CONFIG_H
#define ZOD_SYS_MEM_CONFIG_H

#define ZOD_MEM_MODE_PASSTHROUGH 0
#define ZOD_MEM_MODE_MANAGED     1
#define ZOD_MEM_MODE_DEBUG       2
#define ZOD_MEM_MODE_PROFILE     3

#ifndef ZOD_MEM_MODE
    #define ZOD_MEM_MODE ZOD_MEM_MODE_MANAGED
#endif

#if ZOD_MEM_MODE == ZOD_MEM_MODE_PASSTHROUGH
    #define ZOD_MEM_PASSTHROUGH 1
#else
    #define ZOD_MEM_PASSTHROUGH 0
#endif

#ifndef ZOD_MEM_ASSERT
    #define ZOD_MEM_ASSERT \
        (ZOD_MEM_MODE == ZOD_MEM_MODE_DEBUG || ZOD_MEM_MODE == ZOD_MEM_MODE_PROFILE)
#endif
#ifndef ZOD_MEM_POISON
    #define ZOD_MEM_POISON (ZOD_MEM_MODE == ZOD_MEM_MODE_DEBUG)
#endif
#ifndef ZOD_MEM_HOOKS
    #define ZOD_MEM_HOOKS \
        (ZOD_MEM_MODE == ZOD_MEM_MODE_DEBUG || ZOD_MEM_MODE == ZOD_MEM_MODE_PROFILE)
#endif

#if ZOD_MEM_PASSTHROUGH
    #undef ZOD_MEM_ASSERT
    #undef ZOD_MEM_POISON
    #undef ZOD_MEM_HOOKS
    #define ZOD_MEM_ASSERT 0
    #define ZOD_MEM_POISON 0
    #define ZOD_MEM_HOOKS  0
#endif

#ifndef ZOD_KB
    #define ZOD_KB                      (1024u)
#endif
#ifndef ZOD_MB
    #define ZOD_MB                      (ZOD_KB * 1024u)
#endif
#ifndef ZOD_GB
    #define ZOD_GB                      (ZOD_MB * 1024ull)
#endif

#ifndef ZOD_MAX_ALLOC_SIZE_EACH
    #define ZOD_MAX_ALLOC_SIZE_EACH     (64 * ZOD_MB)
#endif
#ifndef ZOD_DEFAULT_ALIGN
    #define ZOD_DEFAULT_ALIGN           (sizeof(void *) * 2)
#endif
#ifndef ZOD_ALIGN_POLICY
    #define ZOD_ALIGN_POLICY            0u
#endif

#if ZOD_MEM_ASSERT
    #define mem_assert(x) strict_assert(x)
#else
    #define mem_assert(x) ((void)0)
#endif

#endif

typedef u8 zod_mem_tag;

#define MEM_TAG(name) ZOD_MEM_TAG_##name,
enum {

MEM_TAG(GENERAL)
MEM_TAG(AREA)
MEM_TAG(DYNAMIC_ARRAY)
MEM_TAG(STATIC_ARRAY)
MEM_TAG(CONFIG)
    NUM_MEM_TAG
};
#undef MEM_TAG

#endif
#ifndef ZOD_SYS_MACRO_H
#define ZOD_SYS_MACRO_H

#define ZOD_SRC_LOCATION __FILE__, __LINE__

#endif

typedef struct zod_mem_config {
    unsigned int max_each;
    unsigned int align;
} zod_mem_config;

typedef struct zod_mem_allocator {
    void *(*alloc)(void *context, const unsigned int size, const unsigned int align);
    void *(*realloc)(void *context, void *src_pointer, const unsigned int old_size,
                     const unsigned int new_size, const unsigned int align);
    void (*free)(void *context, void *src_pointer);
    void (*free_sized)(void *context, void *src_pointer, const unsigned int size);
} zod_mem_allocator;

#define ZOD_POLICY_GENERAL    0u
#define ZOD_POLICY_FIRST_USER 16u
#define ZOD_POLICY_NAME_MAX   32u

#ifndef ZOD_POLICY_MAX_USER
    #define ZOD_POLICY_MAX_USER 32u
#endif

typedef enum zod_policy_kind {
    ZOD_POLICY_KIND_GENERAL,
    ZOD_POLICY_KIND_AREA,
    ZOD_POLICY_KIND_USER,
} zod_policy_kind;

typedef struct zod_mem_policy {
    zod_mem_config    config;
    zod_mem_allocator allocator;
    unsigned int      id;
} zod_mem_policy;

ZOD_EXTERN_C_BEGIN

ZOD_API unsigned int zod_mem_policy_register(zod_mem_policy *policy, zod_policy_kind kind,
                                             const char *name);

ZOD_EXTERN_C_END

#endif

ZOD_EXTERN_C_BEGIN

ZOD_API void *zod_mem_alloc_at(const zod_mem_policy *policy, unsigned int size, zod_mem_tag tag,
                               const char *file, int line);
ZOD_API void *zod_mem_alloc_aligned_at(const zod_mem_policy *policy, unsigned int size,
                                       unsigned int align, zod_mem_tag tag, const char *file,
                                       int line);

ZOD_API void *zod_mem_realloc_at(const zod_mem_policy *policy, void *ptr, unsigned int old_size,
                                 unsigned int new_size, zod_mem_tag tag, const char *file,
                                 int line);
ZOD_API void *zod_mem_realloc_aligned_at(const zod_mem_policy *policy, void *ptr,
                                         unsigned int old_size, unsigned int new_size,
                                         unsigned int align, zod_mem_tag tag, const char *file,
                                         int line);
ZOD_API void  zod_mem_free_at(const zod_mem_policy *policy, void *ptr, const char *file, int line);
ZOD_API void  zod_mem_free_sized_at(const zod_mem_policy *policy, void *ptr, unsigned int size,
                                    const char *file, int line);

ZOD_API void *zod_mem_move_at(const void *src_pointer, void *dst_pointer, const size_t size,
                              const char *file, int line);

ZOD_API void *zod_mem_copy_at(const void *src_pointer, void *dst_pointer, const size_t size,
                              const char *file, int line);

ZOD_EXTERN_C_END

#define zod_mem_alloc(policy, size, tag) zod_mem_alloc_at(policy, size, tag, ZOD_SRC_LOCATION)
#define zod_mem_alloc_aligned(policy, size, align, tag) \
    zod_mem_alloc_aligned_at(policy, size, align, tag, ZOD_SRC_LOCATION)
#define zod_mem_realloc_aligned(policy, ptr, old_size, new_size, align, tag) \
    zod_mem_realloc_aligned_at(policy, ptr, old_size, new_size, align, tag, ZOD_SRC_LOCATION)
#define zod_mem_realloc(policy, ptr, old_size, new_size, tag) \
    zod_mem_realloc_at(policy, ptr, old_size, new_size, tag, ZOD_SRC_LOCATION)
#define zod_mem_free(policy, ptr) zod_mem_free_at(policy, ptr, ZOD_SRC_LOCATION)
#define zod_mem_free_sized(policy, ptr, size) \
    zod_mem_free_sized_at(policy, ptr, size, ZOD_SRC_LOCATION)

#define zod_mem_move(src, dst, size) zod_mem_move_at(src, dst, size, ZOD_SRC_LOCATION)
#define zod_mem_copy(src, dst, size) zod_mem_copy_at(src, dst, size, ZOD_SRC_LOCATION)
#endif
#ifndef ZOD_SYS_MEM_DEFAULT_H
#define ZOD_SYS_MEM_DEFAULT_H

ZOD_EXTERN_C_BEGIN

ZOD_API_VAR const zod_mem_policy zod_mem_default_policy;

ZOD_EXTERN_C_END

ZOD_STATIC_INLINE const zod_mem_policy *zod_mem_default_policy_get(void) {
    return &zod_mem_default_policy;
}

#if ZOD_MEM_PASSTHROUGH
#ifndef ZOD_SYS_MEM_PASSTHROUGH_H
#define ZOD_SYS_MEM_PASSTHROUGH_H

ZOD_EXTERN_C_BEGIN

ZOD_API void *zod_mem_pt_alloc_slow(unsigned int size, unsigned int align);
ZOD_API void *zod_mem_pt_realloc_slow(void *ptr, unsigned int old_size, unsigned int new_size,
                                      unsigned int align);
ZOD_API void  zod_mem_pt_free_slow(void *ptr);

ZOD_EXTERN_C_END

#if defined(_WIN32)
    #define ZOD_PT_NEEDS_SLOW(align) 1
#else
    #define ZOD_PT_NEEDS_SLOW(align) ((align) > ZOD_DEFAULT_ALIGN)
#endif

ZOD_STATIC_INLINE void *zod_mem_pt_alloc(unsigned int size, unsigned int align) {
    if (ZOD_PT_NEEDS_SLOW(align)) {
        return zod_mem_pt_alloc_slow(size, align);
    }

    return malloc(size);
}

ZOD_STATIC_INLINE void *zod_mem_pt_realloc(void *ptr, unsigned int old_size, unsigned int new_size,
                                           unsigned int align) {
    if (ZOD_PT_NEEDS_SLOW(align)) {
        return zod_mem_pt_realloc_slow(ptr, old_size, new_size, align);
    }

    return realloc(ptr, new_size);
}

ZOD_STATIC_INLINE void zod_mem_pt_free(void *ptr) {
#if defined(_WIN32)
    zod_mem_pt_free_slow(ptr);
#else
    free(ptr);
#endif
}

#endif

    #define zod_sys_alloc(size, tag) ((void)(tag), zod_mem_pt_alloc(size, ZOD_ALIGN_POLICY))
    #define zod_sys_alloc_aligned(size, align, tag) ((void)(tag), zod_mem_pt_alloc(size, align))
    #define zod_sys_realloc_aligned(ptr, old_size, new_size, align, tag) \
        ((void)(tag), zod_mem_pt_realloc(ptr, old_size, new_size, align))
    #define zod_sys_realloc(ptr, old_size, new_size, tag) \
        ((void)(tag), zod_mem_pt_realloc(ptr, old_size, new_size, ZOD_ALIGN_POLICY))
    #define zod_sys_free(ptr)             zod_mem_pt_free(ptr)
    #define zod_sys_free_sized(ptr, size) ((void)(size), zod_mem_pt_free(ptr))

    #define zod_sys_alloc_at(size, tag, file, line) \
        ((void)(file), (void)(line), zod_sys_alloc(size, tag))
    #define zod_sys_realloc_at(ptr, old_size, new_size, tag, file, line) \
        ((void)(file), (void)(line), zod_sys_realloc(ptr, old_size, new_size, tag))
    #define zod_sys_free_sized_at(ptr, size, file, line) \
        ((void)(file), (void)(line), zod_sys_free_sized(ptr, size))
#else
    #define zod_sys_alloc(size, tag) zod_mem_alloc(&zod_mem_default_policy, size, tag)
    #define zod_sys_alloc_aligned(size, align, tag) \
        zod_mem_alloc_aligned(&zod_mem_default_policy, size, align, tag)
    #define zod_sys_realloc_aligned(ptr, old_size, new_size, align, tag) \
        zod_mem_realloc_aligned(&zod_mem_default_policy, ptr, old_size, new_size, align, tag)
    #define zod_sys_realloc(ptr, old_size, new_size, tag) \
        zod_mem_realloc(&zod_mem_default_policy, ptr, old_size, new_size, tag)
    #define zod_sys_free(ptr)             zod_mem_free(&zod_mem_default_policy, ptr)
    #define zod_sys_free_sized(ptr, size) zod_mem_free_sized(&zod_mem_default_policy, ptr, size)

    #define zod_sys_alloc_at(size, tag, file, line) \
        zod_mem_alloc_at(&zod_mem_default_policy, size, tag, file, line)
    #define zod_sys_realloc_at(ptr, old_size, new_size, tag, file, line) \
        zod_mem_realloc_at(&zod_mem_default_policy, ptr, old_size, new_size, tag, file, line)
    #define zod_sys_free_sized_at(ptr, size, file, line) \
        zod_mem_free_sized_at(&zod_mem_default_policy, ptr, size, file, line)
#endif

#endif

typedef enum {
    ZOD_ARRAY_OK,
    ZOD_ARRAY_FULL,
    ZOD_ARRAY_NOMEM,
    ZOD_ARRAY_EMPTY,
    ZOD_ARRAY_RANGE,
} zod_array_status;

ZOD_STATIC_INLINE int zod_array_idx_ok_(size_t idx, size_t limit) { return idx < limit; }

#if (defined(__GNUC__) || defined(__clang__)) && !defined(__cplusplus)
    #define ZOD_ARRAY_SAME_TYPE_(_a_, _b_)                                          \
        ((void)sizeof(char[__builtin_types_compatible_p(__typeof__((_a_)->data[0]), \
                                                        __typeof__((_b_)->data[0])) \
                               ? 1                                                  \
                               : -1]))
#else
    #define ZOD_ARRAY_SAME_TYPE_(_a_, _b_) ((void)(&(_a_)->data[0] == &(_b_)->data[0]))
#endif

ZOD_STATIC_INLINE void zod_array_shift_right_(void *data, size_t num, size_t elem_size, size_t idx,
                                              const char *file, int line) {
    char *bytes = (char *)data;

    zod_mem_move_at(bytes + idx * elem_size, bytes + (idx + 1) * elem_size, (num - idx) * elem_size,
                    file, line);
}

ZOD_STATIC_INLINE void zod_array_shift_left_(void *data, size_t num, size_t elem_size, size_t idx,
                                             const char *file, int line) {
    char *bytes = (char *)data;

    zod_mem_move_at(bytes + idx * elem_size, bytes + (idx - 1) * elem_size, (num - idx) * elem_size,
                    file, line);
}

ZOD_STATIC_INLINE void *zod_array_heap_new_(size_t size, zod_mem_tag tag, const char *file,
                                            int line) {
    void *block = zod_sys_alloc_at((unsigned int)size, tag, file, line);

    if (block) {
        memset(block, 0, size);
    }

    return block;
}

ZOD_STATIC_INLINE void zod_array_append_items_(void *dst, size_t dst_num, const void *src,
                                               size_t src_num, size_t elem_size, const char *file,
                                               int line) {
    zod_mem_copy_at(src, (char *)dst + dst_num * elem_size, src_num * elem_size, file, line);
}

#define ZOD_ARRAY_INSERT_(_array_, _idx_, _value_) (                             \
    zod_array_shift_right_((_array_)->data, (_array_)->num,                         \
                        sizeof((_array_)->data[0]), (size_t)(_idx_), ZOD_SRC_LOCATION),            \
    (_array_)->data[(size_t)(_idx_)] = (_value_),                                \
    (_array_)->num++,                                                            \
    ZOD_ARRAY_OK                                                                 \
)

#define ZOD_ARRAY_REMOVE_(_array_, _idx_) (                                      \
    zod_array_shift_left_((_array_)->data, (_array_)->num,                       \
                          sizeof((_array_)->data[0]), (size_t)(_idx_) + 1, ZOD_SRC_LOCATION),      \
    (_array_)->num--,                                                            \
    ZOD_ARRAY_OK                                                                 \
)

#define ZOD_ARRAY_APPEND_(_dst_, _src_) (                                        \
    zod_array_append_items_((_dst_)->data, (_dst_)->num, (_src_)->data,             \
                         (_src_)->num, sizeof((_dst_)->data[0]), ZOD_SRC_LOCATION),                \
    (_dst_)->num += (_src_)->num,                                                \
    ZOD_ARRAY_OK                                                                 \
)

#define ZOD_ARRAY_POP_(_array_, _out_val_) (                                     \
    *(_out_val_) = (_array_)->data[--(_array_)->num],                            \
    ZOD_ARRAY_OK                                                                 \
)

#endif
#ifndef ZOD_SYS_COLLECTION_DYNAMIC_ARRAY_H
#define ZOD_SYS_COLLECTION_DYNAMIC_ARRAY_H

#ifndef ZOD_SYS_PRINT_H
#define ZOD_SYS_PRINT_H

#if defined(__GNUC__) || defined(__clang__)
    #define ZOD_PRINTF_FMT(fmt, args) __attribute__((format(printf, fmt, args)))
#else
    #define ZOD_PRINTF_FMT(fmt, args)
#endif

ZOD_EXTERN_C_BEGIN

typedef int (*zod_sys_sink_fn)(const char *fmt, va_list args);

ZOD_API int zod_sys_print(const char *fmt, ...) ZOD_PRINTF_FMT(1, 2);
ZOD_API int zod_sys_vprint(const char *fmt, va_list args);
ZOD_API int zod_sys_print_with_location(const char *file_name, const int line, const char *fmt, ...)
    ZOD_PRINTF_FMT(3, 4);
ZOD_API void zod_sys_set_sink(zod_sys_sink_fn sink);

ZOD_EXTERN_C_END

#define zod_sys_println(fmt, ...) zod_sys_print(fmt "\n", ##__VA_ARGS__)

#endif

#ifndef ZOD_DYNAMIC_ARRAY_GROW_FACTOR
    #define ZOD_DYNAMIC_ARRAY_GROW_FACTOR 2
#endif

#ifndef ZOD_DYNAMIC_ARRAY_MAX_CAP
    #define ZOD_DYNAMIC_ARRAY_MAX_CAP 2048
#endif

#define ZOD_DYNAMIC_ARRAY_DEF(_name_, _type_)                                                     \
    typedef struct {                                                                              \
        _type_               *data;                                                               \
        size_t                cap;                                                                \
        size_t                num;                                                                \
        const zod_mem_policy *policy;   \
    } zod_dynamic_array_##_name_

ZOD_STATIC_INLINE void *zod_dynamic_array_alloc_(const zod_mem_policy *policy, size_t size,
                                                 const char *file, int line) {
    if (!policy) {
        return zod_sys_alloc_at((unsigned int)size, ZOD_MEM_TAG_DYNAMIC_ARRAY, file, line);
    }

    return zod_mem_alloc_at(policy, (unsigned int)size, ZOD_MEM_TAG_DYNAMIC_ARRAY, file, line);
}

ZOD_STATIC_INLINE void *zod_dynamic_array_realloc_(const zod_mem_policy *policy, void *ptr,
                                                   size_t old_size, size_t new_size,
                                                   const char *file, int line) {
    if (!policy) {
        return zod_sys_realloc_at(ptr, (unsigned int)old_size, (unsigned int)new_size,
                                  ZOD_MEM_TAG_DYNAMIC_ARRAY, file, line);
    }

    return zod_mem_realloc_at(policy, ptr, (unsigned int)old_size, (unsigned int)new_size,
                              ZOD_MEM_TAG_DYNAMIC_ARRAY, file, line);
}

ZOD_STATIC_INLINE void zod_dynamic_array_free(const zod_mem_policy *policy, void *ptr, size_t size,
                                              const char *file, int line) {
    if (!policy) {
        zod_sys_free_sized_at(ptr, (unsigned int)size, file, line);
        return;
    }

    zod_mem_free_sized_at(policy, ptr, (unsigned int)size, file, line);
}

ZOD_STATIC_INLINE zod_array_status zod_dynamic_array_grow(const zod_mem_policy *policy,
                                                          void *data_slot, size_t *cap,
                                                          size_t elem_size, size_t min_cap,
                                                          const char *file, int line) {
    size_t new_cap = *cap ? *cap * ZOD_DYNAMIC_ARRAY_GROW_FACTOR : 1;
    void  *data    = NULL;
    void  *grown   = NULL;

    strict_assert(min_cap <= ZOD_DYNAMIC_ARRAY_MAX_CAP);

    if (new_cap < min_cap) {
        new_cap = min_cap;
    }

    if (new_cap > ZOD_DYNAMIC_ARRAY_MAX_CAP) {
        zod_sys_print(
            "warning: dynamic array growth clamped to ZOD_DYNAMIC_ARRAY_MAX_CAP (%llu), "
            "define a larger one to grow further\n",
            (unsigned long long)ZOD_DYNAMIC_ARRAY_MAX_CAP);
        new_cap = ZOD_DYNAMIC_ARRAY_MAX_CAP;
    }

    if (new_cap > UINT_MAX / elem_size) {
        return ZOD_ARRAY_NOMEM;
    }

    memcpy(&data, data_slot, sizeof(data));

    if (data) {
        grown = zod_dynamic_array_realloc_(policy, data, *cap * elem_size, new_cap * elem_size,
                                           file, line);
    } else {
        grown = zod_dynamic_array_alloc_(policy, new_cap * elem_size, file, line);
    }

    if (!grown) {
        return ZOD_ARRAY_NOMEM;
    }

    memcpy(data_slot, &grown, sizeof(grown));
    *cap = new_cap;
    return ZOD_ARRAY_OK;
}

ZOD_STATIC_INLINE zod_array_status zod_dynamic_array_trim(const zod_mem_policy *policy,
                                                          void *data_slot, size_t *cap, size_t num,
                                                          size_t elem_size, const char *file,
                                                          int line) {
    void *data   = NULL;
    void *shrunk = NULL;

    memcpy(&data, data_slot, sizeof(data));

    if (!data || num == *cap) {
        return ZOD_ARRAY_OK;
    }

    if (num > 0) {
        shrunk =
            zod_dynamic_array_realloc_(policy, data, *cap * elem_size, num * elem_size, file, line);
        if (!shrunk) {
            return ZOD_ARRAY_NOMEM;
        }
    } else {
        zod_dynamic_array_free(policy, data, *cap * elem_size, file, line);
    }

    memcpy(data_slot, &shrunk, sizeof(shrunk));
    *cap = num;
    return ZOD_ARRAY_OK;
}

#define zod_dynamic_array_capacity(_array_)      ((_array_)->cap)
#define zod_dynamic_array_mem_allocated(_array_) ((_array_)->cap * sizeof((_array_)->data[0]))
#define zod_dynamic_array_num(_array_)           ((_array_)->num)
#define zod_dynamic_array_mem_used(_array_)      ((_array_)->num * sizeof((_array_)->data[0]))
#define zod_dynamic_array_empty(_array_)         ((_array_)->num == 0)
#define zod_dynamic_array_full(_array_)          ((_array_)->num >= (_array_)->cap)
#define zod_dynamic_array_size_of_item(_array_)  (sizeof((_array_)->data[0]))

#define zod_dynamic_array_init_with(_array_, _policy_) \
    do {                                               \
        (_array_)->data   = NULL;                      \
        (_array_)->cap    = 0;                         \
        (_array_)->num    = 0;                         \
        (_array_)->policy = (_policy_);                \
    } while (0)

#define zod_dynamic_array_init(_array_) zod_dynamic_array_init_with(_array_, NULL)

#define zod_dynamic_array_destroy(_array_)                                                      \
    do {                                                                                        \
        if ((_array_)->data) {                                                                  \
            zod_dynamic_array_free((_array_)->policy, (_array_)->data,                          \
                                   zod_dynamic_array_mem_allocated(_array_), ZOD_SRC_LOCATION); \
        }                                                                                       \
        (_array_)->data = NULL;                                                                 \
        (_array_)->cap  = 0;                                                                    \
        (_array_)->num  = 0;                                                                    \
    } while (0)

ZOD_STATIC_INLINE void *zod_dynamic_array_new_(size_t size, size_t policy_offset,
                                               const zod_mem_policy *policy, const char *file,
                                               int line) {
    void *block = zod_dynamic_array_alloc_(policy, size, file, line);

    if (!block) {
        return NULL;
    }

    memset(block, 0, size);
    memcpy((char *)block + policy_offset, &policy, sizeof(policy));
    return block;
}

#define zod_dynamic_array_heap_new_with(_type_, _policy_)                                   \
    ((_type_ *)zod_dynamic_array_new_(sizeof(_type_), offsetof(_type_, policy), (_policy_), \
                                      ZOD_SRC_LOCATION))

#define zod_dynamic_array_heap_new(_type_) zod_dynamic_array_heap_new_with(_type_, NULL)

#define zod_dynamic_array_heap_delete(_array_ptr_)                                   \
    do {                                                                             \
        if (*(_array_ptr_)) {                                                        \
            const zod_mem_policy *policy_ = (*(_array_ptr_))->policy;                \
            zod_dynamic_array_destroy(*(_array_ptr_));                               \
            zod_dynamic_array_free(policy_, *(_array_ptr_), sizeof(**(_array_ptr_)), \
                                   ZOD_SRC_LOCATION);                                \
            *(_array_ptr_) = NULL;                                                   \
        }                                                                            \
    } while (0)

#define zod_dynamic_array_reserve(_array_, _min_cap_)                                   \
    ((size_t)(_min_cap_) <= (_array_)->cap                                              \
         ? ZOD_ARRAY_OK                                                                 \
         : zod_dynamic_array_grow((_array_)->policy, &(_array_)->data, &(_array_)->cap, \
                                  sizeof((_array_)->data[0]), (size_t)(_min_cap_),      \
                                  ZOD_SRC_LOCATION))

#define zod_dynamic_array_shrink(_array_)                                                         \
    (zod_dynamic_array_trim((_array_)->policy, &(_array_)->data, &(_array_)->cap, (_array_)->num, \
                            sizeof((_array_)->data[0]), ZOD_SRC_LOCATION))

#define zod_dynamic_array_push(_array_, _value_)                            \
    (zod_dynamic_array_reserve(_array_, (_array_)->num + 1) != ZOD_ARRAY_OK \
         ? ZOD_ARRAY_NOMEM                                                  \
         : ((_array_)->data[(_array_)->num++] = (_value_), ZOD_ARRAY_OK))

#define zod_dynamic_array_append(_array_, _value_) zod_dynamic_array_push(_array_, _value_)

#define zod_dynamic_array_append_another(_dst_, _src_)                             \
    (ZOD_ARRAY_SAME_TYPE_(_dst_, _src_),                                           \
     zod_dynamic_array_reserve(_dst_, (_dst_)->num + (_src_)->num) != ZOD_ARRAY_OK \
         ? ZOD_ARRAY_NOMEM                                                         \
         : ZOD_ARRAY_APPEND_(_dst_, _src_))

#define zod_dynamic_array_pop(_array_, _out_val_) \
    (zod_dynamic_array_empty(_array_) ? ZOD_ARRAY_EMPTY : ZOD_ARRAY_POP_(_array_, _out_val_))

#define zod_dynamic_array_insert(_array_, _idx_, _value_)                     \
    (!zod_array_idx_ok_((_idx_), (_array_)->num + 1) ? ZOD_ARRAY_RANGE        \
     : zod_dynamic_array_reserve(_array_, (_array_)->num + 1) != ZOD_ARRAY_OK \
         ? ZOD_ARRAY_NOMEM                                                    \
         : ZOD_ARRAY_INSERT_(_array_, _idx_, _value_))

#define zod_dynamic_array_remove(_array_, _idx_)                   \
    (!zod_array_idx_ok_((_idx_), (_array_)->num) ? ZOD_ARRAY_RANGE \
                                                 : ZOD_ARRAY_REMOVE_(_array_, _idx_))

#define zod_dynamic_array_clear(_array_) \
    do {                                 \
        (_array_)->num = 0;              \
    } while (0)

#if defined(_DEBUG)
    #define zod_dynamic_array_at(_array_, _idx_)          \
        ((_array_)->data[(size_t)(_idx_) < (_array_)->num \
                             ? (size_t)(_idx_)            \
                             : (assert_failed(__FILE__, __LINE__, #_idx_ " < num"), 0)])
#else
    #define zod_dynamic_array_at(_array_, _idx_) ((_array_)->data[(_idx_)])
#endif

#endif
#ifndef ZOD_SYS_COLLECTION_RING_BUFFER_H
#define ZOD_SYS_COLLECTION_RING_BUFFER_H

#ifndef ZOD_RING_BUFFER_MAX_CAP
    #define ZOD_RING_BUFFER_MAX_CAP 1024
#endif

#define ZOD_RING_BUFFER_DEF(_name_, _type_, _capacity_) \
    typedef struct {                                    \
        _type_ data[_capacity_];                        \
        size_t head;                                    \
        size_t tail;                                    \
        size_t num;                                     \
        size_t mask;                                    \
    } zod_ring_buffer_##_name_

ZOD_STATIC_INLINE int zod_ring_buffer_is_power_of_two_(size_t cap) {
    return cap > 0 && (cap & (cap - 1)) == 0;
}

#define ZOD_RING_BUFFER_CHECK_CAP_(_cap_)                       \
    do {                                                        \
        strict_assert(zod_ring_buffer_is_power_of_two_(_cap_)); \
        strict_assert((_cap_) <= ZOD_RING_BUFFER_MAX_CAP);      \
    } while (0)

#define zod_ring_buffer_init(_rb_)                                     \
    do {                                                               \
        size_t _cap_ = sizeof((_rb_)->data) / sizeof((_rb_)->data[0]); \
        ZOD_RING_BUFFER_CHECK_CAP_(_cap_);                             \
        (_rb_)->head = 0;                                              \
        (_rb_)->tail = 0;                                              \
        (_rb_)->num  = 0;                                              \
        (_rb_)->mask = _cap_ - 1;                                      \
    } while (0)

#define zod_ring_buffer_clear(_rb_) \
    do {                            \
        (_rb_)->head = 0;           \
        (_rb_)->tail = 0;           \
        (_rb_)->num  = 0;           \
    } while (0)

#define zod_ring_buffer_capacity(_rb_)      (sizeof((_rb_)->data) / sizeof((_rb_)->data[0]))
#define zod_ring_buffer_mem_allocated(_rb_) (sizeof((_rb_)->data))
#define zod_ring_buffer_num(_rb_)           ((_rb_)->num)
#define zod_ring_buffer_mem_used(_rb_)      ((_rb_)->num * sizeof((_rb_)->data[0]))
#define zod_ring_buffer_empty(_rb_)         ((_rb_)->num == 0)
#define zod_ring_buffer_full(_rb_)          ((_rb_)->num >= zod_ring_buffer_capacity(_rb_))
#define zod_ring_buffer_size_of_item(_rb_)  (sizeof((_rb_)->data[0]))

#define zod_ring_buffer_push(_rb_, _value_)         \
    (zod_ring_buffer_full(_rb_)                     \
         ? ZOD_ARRAY_FULL                           \
         : ((_rb_)->data[(_rb_)->tail] = (_value_), \
            (_rb_)->tail = ((_rb_)->tail + 1) & (_rb_)->mask, (_rb_)->num++, ZOD_ARRAY_OK))

#define zod_ring_buffer_pop(_rb_, _out_val_)           \
    (zod_ring_buffer_empty(_rb_)                       \
         ? ZOD_ARRAY_EMPTY                             \
         : (*(_out_val_) = (_rb_)->data[(_rb_)->head], \
            (_rb_)->head = ((_rb_)->head + 1) & (_rb_)->mask, (_rb_)->num--, ZOD_ARRAY_OK))

#define zod_ring_buffer_front(_rb_) \
    (zod_ring_buffer_empty(_rb_) ? NULL : &(_rb_)->data[(_rb_)->head])

#define zod_ring_buffer_back(_rb_)      \
    (zod_ring_buffer_empty(_rb_) ? NULL \
                                 : &(_rb_)->data[((_rb_)->tail + (_rb_)->mask) & (_rb_)->mask])

#endif
#ifndef ZOD_SYS_COLLECTION_SINGLY_LINKED_LIST_H
#define ZOD_SYS_COLLECTION_SINGLY_LINKED_LIST_H

#define ZOD_SINGLY_LINKED_LIST_DEF(_name_, _type_)                                                \
    struct zod_singly_linked_list_node_##_name_##_s {                                             \
        _type_                                           data;                                    \
        struct zod_singly_linked_list_node_##_name_##_s *next;                                    \
    };                                                                                            \
    typedef struct zod_singly_linked_list_node_##_name_##_s zod_singly_linked_list_node_##_name_; \
    typedef struct {                                                                              \
        zod_singly_linked_list_node_##_name_ *head;                                               \
        zod_singly_linked_list_node_##_name_ *tail;                                               \
        size_t                                num;                                                \
    } zod_singly_linked_list_##_name_

typedef enum {
    ZOD_SINGLY_LINKED_LIST_OK,
    ZOD_SINGLY_LINKED_LIST_NOT_FOUND,
} zod_singly_linked_list_status;

ZOD_STATIC_INLINE zod_singly_linked_list_status zod_singly_linked_list_remove_(
    void *head_slot, void *tail_slot, size_t *num, void *node, size_t next_offset) {
    unsigned char *link_slot = (unsigned char *)head_slot;
    void          *previous  = NULL;
    void          *current   = NULL;

    memcpy(&current, link_slot, sizeof(current));

    while (current) {
        unsigned char *current_next = (unsigned char *)current + next_offset;
        void          *after        = NULL;

        memcpy(&after, current_next, sizeof(after));

        if (current == node) {
            memcpy(link_slot, &after, sizeof(after));
            memset(current_next, 0, sizeof(after));
            if (!after) {
                memcpy(tail_slot, &previous, sizeof(previous));
            }
            (*num)--;

            return ZOD_SINGLY_LINKED_LIST_OK;
        }

        link_slot = current_next;
        previous  = current;
        current   = after;
    }

    return ZOD_SINGLY_LINKED_LIST_NOT_FOUND;
}

ZOD_STATIC_INLINE void *zod_singly_linked_list_at_(void *head, size_t num, size_t idx,
                                                   size_t next_offset) {
    void *current = head;

    if (idx >= num) {
        return NULL;
    }

    for (size_t i = 0; current && i < idx; i++) {
        void *after = NULL;

        memcpy(&after, (unsigned char *)current + next_offset, sizeof(after));
        current = after;
    }

    return current;
}

#define zod_singly_linked_list_empty(_list_)         ((_list_)->head == NULL)
#define zod_singly_linked_list_front(_list_)         ((_list_)->head)
#define zod_singly_linked_list_back(_list_)          ((_list_)->tail)
#define zod_singly_linked_list_num(_list_)           ((_list_)->num)
#define zod_singly_linked_list_mem_used(_list_)      ((_list_)->num * sizeof(*(_list_)->head))
#define zod_singly_linked_list_mem_allocated(_list_) zod_singly_linked_list_mem_used(_list_)
#define zod_singly_linked_list_next(_node_)          ((_node_)->next)

#define zod_singly_linked_list_at(_list_, _idx_)                               \
    zod_singly_linked_list_at_((void *)(_list_)->head, (_list_)->num, (_idx_), \
                               (size_t)((char *)&(_list_)->head->next - (char *)(_list_)->head))

#define zod_singly_linked_list_push_front(_list_, _node_) \
    do {                                                  \
        (_node_)->next = (_list_)->head;                  \
        if (!(_list_)->head) {                            \
            (_list_)->tail = (_node_);                    \
        }                                                 \
        (_list_)->head = (_node_);                        \
        (_list_)->num++;                                  \
    } while (0)

#define zod_singly_linked_list_push_back(_list_, _node_) \
    do {                                                 \
        (_node_)->next = NULL;                           \
        if ((_list_)->tail) {                            \
            (_list_)->tail->next = (_node_);             \
        } else {                                         \
            (_list_)->head = (_node_);                   \
        }                                                \
        (_list_)->tail = (_node_);                       \
        (_list_)->num++;                                 \
    } while (0)

#define zod_singly_linked_list_remove(_list_, _node_)                                \
    zod_singly_linked_list_remove_((void *)&(_list_)->head, (void *)&(_list_)->tail, \
                                   &(_list_)->num, (void *)(_node_),                 \
                                   (size_t)((char *)&(_node_)->next - (char *)(_node_)))

#define zod_singly_linked_list_clear(_list_) \
    do {                                     \
        (_list_)->head = NULL;               \
        (_list_)->tail = NULL;               \
        (_list_)->num  = 0;                  \
    } while (0)

#endif
#ifndef ZOD_SYS_COLLECTION_SPSC_RING_BUFFER_H
#define ZOD_SYS_COLLECTION_SPSC_RING_BUFFER_H

#ifndef ZOD_SYS_ATOMIC_H
#define ZOD_SYS_ATOMIC_H

#include <string.h>

#if ZOD_C_VERSION >= ZOD_C11 && !defined(__STDC_NO_ATOMICS__)
    #define ZOD_ATOMIC_HAS_C11 1
#endif

#if ZOD_CPP_VERSION >= ZOD_CPP11
    #define ZOD_ATOMIC_HAS_CPP11 1
#endif

#if !defined(ZOD_ATOMIC_NO_STD) && (defined(ZOD_ATOMIC_HAS_C11) || defined(ZOD_ATOMIC_HAS_CPP11))
    #define ZOD_ATOMIC_STD 1
    #ifdef __cplusplus
        #include <atomic>
        #define ZOD_ATOMIC_T(t) std::atomic<t>
    #else
        #include <stdatomic.h>
        #define ZOD_ATOMIC_T(t) _Atomic(t)
    #endif
#else
    #define ZOD_ATOMIC_T(t) t volatile
#endif

typedef struct zod_atomic_u32 {
    ZOD_ATOMIC_T(u32) v;
} zod_atomic_u32;

typedef struct zod_atomic_u64 {
    ZOD_ATOMIC_T(u64) v;
} zod_atomic_u64;

typedef struct zod_atomic_i32 {
    ZOD_ATOMIC_T(i32) v;
} zod_atomic_i32;

typedef struct zod_atomic_i64 {
    ZOD_ATOMIC_T(i64) v;
} zod_atomic_i64;

typedef struct zod_atomic_f32 {
    zod_atomic_u32 bits;
} zod_atomic_f32;

typedef struct zod_atomic_f64 {
    zod_atomic_u64 bits;
} zod_atomic_f64;

typedef struct zod_atomic_ptr {
    ZOD_ATOMIC_T(void *) v;
} zod_atomic_ptr;

#if defined(ZOD_ATOMIC_STD)
#ifndef ZOD_SYS_ATOMIC_STD_H
#define ZOD_SYS_ATOMIC_STD_H

#ifndef ZOD_SYS_ATOMIC_H
    #error "include zod/sys/concurrency/sys_atomic.h, not this file"
#endif

#ifdef __cplusplus
    #define ZOD_STD_(f) std::f
    #define ZOD_MO_(o)  std::memory_order_##o
#else
    #define ZOD_STD_(f) f
    #define ZOD_MO_(o)  memory_order_##o
#endif

ZOD_STATIC_INLINE void zod_atomic_u32_init(zod_atomic_u32 *a, u32 val) {
    strict_assert(((size_t)a & (sizeof(a->v) - 1)) == 0);
    a->v = val;
}

ZOD_STATIC_INLINE u32 zod_atomic_u32_load_relaxed(const zod_atomic_u32 *a) {
    return ZOD_STD_(atomic_load_explicit)(&a->v, ZOD_MO_(relaxed));
}

ZOD_STATIC_INLINE u32 zod_atomic_u32_load_acquire(const zod_atomic_u32 *a) {
    return ZOD_STD_(atomic_load_explicit)(&a->v, ZOD_MO_(acquire));
}

ZOD_STATIC_INLINE void zod_atomic_u32_store_relaxed(zod_atomic_u32 *a, u32 val) {
    ZOD_STD_(atomic_store_explicit)(&a->v, val, ZOD_MO_(relaxed));
}

ZOD_STATIC_INLINE void zod_atomic_u32_store_release(zod_atomic_u32 *a, u32 val) {
    ZOD_STD_(atomic_store_explicit)(&a->v, val, ZOD_MO_(release));
}

ZOD_STATIC_INLINE u32 zod_atomic_u32_fetch_add_relaxed(zod_atomic_u32 *a, u32 val) {
    return ZOD_STD_(atomic_fetch_add_explicit)(&a->v, val, ZOD_MO_(relaxed));
}

ZOD_STATIC_INLINE u32 zod_atomic_u32_fetch_add_acquire_release(zod_atomic_u32 *a, u32 val) {
    return ZOD_STD_(atomic_fetch_add_explicit)(&a->v, val, ZOD_MO_(acq_rel));
}

ZOD_STATIC_INLINE u32 zod_atomic_u32_fetch_sub_acquire_release(zod_atomic_u32 *a, u32 val) {
    return ZOD_STD_(atomic_fetch_sub_explicit)(&a->v, val, ZOD_MO_(acq_rel));
}

ZOD_STATIC_INLINE u32 zod_atomic_u32_exchange_acquire_release(zod_atomic_u32 *a, u32 val) {
    return ZOD_STD_(atomic_exchange_explicit)(&a->v, val, ZOD_MO_(acq_rel));
}

ZOD_STATIC_INLINE bool zod_atomic_u32_cas_acquire_release(zod_atomic_u32 *a, u32 *expected,
                                                          u32 desired) {
    return ZOD_STD_(atomic_compare_exchange_strong_explicit)(&a->v, expected, desired,
                                                             ZOD_MO_(acq_rel), ZOD_MO_(acquire));
}

ZOD_STATIC_INLINE void zod_atomic_u64_init(zod_atomic_u64 *a, u64 val) {
    strict_assert(((size_t)a & (sizeof(a->v) - 1)) == 0);
    a->v = val;
}

ZOD_STATIC_INLINE u64 zod_atomic_u64_load_relaxed(const zod_atomic_u64 *a) {
    return ZOD_STD_(atomic_load_explicit)(&a->v, ZOD_MO_(relaxed));
}

ZOD_STATIC_INLINE u64 zod_atomic_u64_load_acquire(const zod_atomic_u64 *a) {
    return ZOD_STD_(atomic_load_explicit)(&a->v, ZOD_MO_(acquire));
}

ZOD_STATIC_INLINE void zod_atomic_u64_store_relaxed(zod_atomic_u64 *a, u64 val) {
    ZOD_STD_(atomic_store_explicit)(&a->v, val, ZOD_MO_(relaxed));
}

ZOD_STATIC_INLINE void zod_atomic_u64_store_release(zod_atomic_u64 *a, u64 val) {
    ZOD_STD_(atomic_store_explicit)(&a->v, val, ZOD_MO_(release));
}

ZOD_STATIC_INLINE u64 zod_atomic_u64_fetch_add_relaxed(zod_atomic_u64 *a, u64 val) {
    return ZOD_STD_(atomic_fetch_add_explicit)(&a->v, val, ZOD_MO_(relaxed));
}

ZOD_STATIC_INLINE u64 zod_atomic_u64_fetch_add_acquire_release(zod_atomic_u64 *a, u64 val) {
    return ZOD_STD_(atomic_fetch_add_explicit)(&a->v, val, ZOD_MO_(acq_rel));
}

ZOD_STATIC_INLINE u64 zod_atomic_u64_fetch_sub_acquire_release(zod_atomic_u64 *a, u64 val) {
    return ZOD_STD_(atomic_fetch_sub_explicit)(&a->v, val, ZOD_MO_(acq_rel));
}

ZOD_STATIC_INLINE u64 zod_atomic_u64_exchange_acquire_release(zod_atomic_u64 *a, u64 val) {
    return ZOD_STD_(atomic_exchange_explicit)(&a->v, val, ZOD_MO_(acq_rel));
}

ZOD_STATIC_INLINE bool zod_atomic_u64_cas_acquire_release(zod_atomic_u64 *a, u64 *expected,
                                                          u64 desired) {
    return ZOD_STD_(atomic_compare_exchange_strong_explicit)(&a->v, expected, desired,
                                                             ZOD_MO_(acq_rel), ZOD_MO_(acquire));
}

ZOD_STATIC_INLINE void zod_atomic_i32_init(zod_atomic_i32 *a, i32 val) {
    strict_assert(((size_t)a & (sizeof(a->v) - 1)) == 0);
    a->v = val;
}

ZOD_STATIC_INLINE i32 zod_atomic_i32_load_relaxed(const zod_atomic_i32 *a) {
    return ZOD_STD_(atomic_load_explicit)(&a->v, ZOD_MO_(relaxed));
}

ZOD_STATIC_INLINE i32 zod_atomic_i32_load_acquire(const zod_atomic_i32 *a) {
    return ZOD_STD_(atomic_load_explicit)(&a->v, ZOD_MO_(acquire));
}

ZOD_STATIC_INLINE void zod_atomic_i32_store_relaxed(zod_atomic_i32 *a, i32 val) {
    ZOD_STD_(atomic_store_explicit)(&a->v, val, ZOD_MO_(relaxed));
}

ZOD_STATIC_INLINE void zod_atomic_i32_store_release(zod_atomic_i32 *a, i32 val) {
    ZOD_STD_(atomic_store_explicit)(&a->v, val, ZOD_MO_(release));
}

ZOD_STATIC_INLINE i32 zod_atomic_i32_fetch_add_relaxed(zod_atomic_i32 *a, i32 val) {
    return ZOD_STD_(atomic_fetch_add_explicit)(&a->v, val, ZOD_MO_(relaxed));
}

ZOD_STATIC_INLINE i32 zod_atomic_i32_fetch_add_acquire_release(zod_atomic_i32 *a, i32 val) {
    return ZOD_STD_(atomic_fetch_add_explicit)(&a->v, val, ZOD_MO_(acq_rel));
}

ZOD_STATIC_INLINE i32 zod_atomic_i32_fetch_sub_acquire_release(zod_atomic_i32 *a, i32 val) {
    return ZOD_STD_(atomic_fetch_sub_explicit)(&a->v, val, ZOD_MO_(acq_rel));
}

ZOD_STATIC_INLINE i32 zod_atomic_i32_exchange_acquire_release(zod_atomic_i32 *a, i32 val) {
    return ZOD_STD_(atomic_exchange_explicit)(&a->v, val, ZOD_MO_(acq_rel));
}

ZOD_STATIC_INLINE bool zod_atomic_i32_cas_acquire_release(zod_atomic_i32 *a, i32 *expected,
                                                          i32 desired) {
    return ZOD_STD_(atomic_compare_exchange_strong_explicit)(&a->v, expected, desired,
                                                             ZOD_MO_(acq_rel), ZOD_MO_(acquire));
}

ZOD_STATIC_INLINE void zod_atomic_i64_init(zod_atomic_i64 *a, i64 val) {
    strict_assert(((size_t)a & (sizeof(a->v) - 1)) == 0);
    a->v = val;
}

ZOD_STATIC_INLINE i64 zod_atomic_i64_load_relaxed(const zod_atomic_i64 *a) {
    return ZOD_STD_(atomic_load_explicit)(&a->v, ZOD_MO_(relaxed));
}

ZOD_STATIC_INLINE i64 zod_atomic_i64_load_acquire(const zod_atomic_i64 *a) {
    return ZOD_STD_(atomic_load_explicit)(&a->v, ZOD_MO_(acquire));
}

ZOD_STATIC_INLINE void zod_atomic_i64_store_relaxed(zod_atomic_i64 *a, i64 val) {
    ZOD_STD_(atomic_store_explicit)(&a->v, val, ZOD_MO_(relaxed));
}

ZOD_STATIC_INLINE void zod_atomic_i64_store_release(zod_atomic_i64 *a, i64 val) {
    ZOD_STD_(atomic_store_explicit)(&a->v, val, ZOD_MO_(release));
}

ZOD_STATIC_INLINE i64 zod_atomic_i64_fetch_add_relaxed(zod_atomic_i64 *a, i64 val) {
    return ZOD_STD_(atomic_fetch_add_explicit)(&a->v, val, ZOD_MO_(relaxed));
}

ZOD_STATIC_INLINE i64 zod_atomic_i64_fetch_add_acquire_release(zod_atomic_i64 *a, i64 val) {
    return ZOD_STD_(atomic_fetch_add_explicit)(&a->v, val, ZOD_MO_(acq_rel));
}

ZOD_STATIC_INLINE i64 zod_atomic_i64_fetch_sub_acquire_release(zod_atomic_i64 *a, i64 val) {
    return ZOD_STD_(atomic_fetch_sub_explicit)(&a->v, val, ZOD_MO_(acq_rel));
}

ZOD_STATIC_INLINE i64 zod_atomic_i64_exchange_acquire_release(zod_atomic_i64 *a, i64 val) {
    return ZOD_STD_(atomic_exchange_explicit)(&a->v, val, ZOD_MO_(acq_rel));
}

ZOD_STATIC_INLINE bool zod_atomic_i64_cas_acquire_release(zod_atomic_i64 *a, i64 *expected,
                                                          i64 desired) {
    return ZOD_STD_(atomic_compare_exchange_strong_explicit)(&a->v, expected, desired,
                                                             ZOD_MO_(acq_rel), ZOD_MO_(acquire));
}

ZOD_STATIC_INLINE void zod_atomic_ptr_init(zod_atomic_ptr *a, void *val) {
    strict_assert(((size_t)a & (sizeof(a->v) - 1)) == 0);
    a->v = val;
}

ZOD_STATIC_INLINE void *zod_atomic_ptr_load_acquire(const zod_atomic_ptr *a) {
    return ZOD_STD_(atomic_load_explicit)(&a->v, ZOD_MO_(acquire));
}

ZOD_STATIC_INLINE void zod_atomic_ptr_store_release(zod_atomic_ptr *a, void *val) {
    ZOD_STD_(atomic_store_explicit)(&a->v, val, ZOD_MO_(release));
}

ZOD_STATIC_INLINE void *zod_atomic_ptr_exchange_acquire_release(zod_atomic_ptr *a, void *val) {
    return ZOD_STD_(atomic_exchange_explicit)(&a->v, val, ZOD_MO_(acq_rel));
}

ZOD_STATIC_INLINE bool zod_atomic_ptr_cas_acquire_release(zod_atomic_ptr *a, void **expected,
                                                          void *desired) {
    return ZOD_STD_(atomic_compare_exchange_strong_explicit)(&a->v, expected, desired,
                                                             ZOD_MO_(acq_rel), ZOD_MO_(acquire));
}

#endif
#elif defined(_MSC_VER) && !defined(__clang__)
#ifndef ZOD_SYS_ATOMIC_MSVC_H
#define ZOD_SYS_ATOMIC_MSVC_H

#ifndef ZOD_SYS_ATOMIC_H
    #error "include zod/sys/concurrency/sys_atomic.h, not this file"
#endif

#include <intrin.h>

#if !defined(_M_X64) && !defined(_M_ARM64)
    #error "sys_atomic_msvc.h: 64 bit target required"
#endif

ZOD_STATIC_INLINE void zod_atomic_u32_init(zod_atomic_u32 *a, u32 val) {
    strict_assert(((size_t)a & (sizeof(a->v) - 1)) == 0);
    a->v = val;
}

ZOD_STATIC_INLINE u32 zod_atomic_u32_load_relaxed(const zod_atomic_u32 *a) {
    return (u32)_InterlockedCompareExchange((volatile long *)&a->v, 0, 0);
}

ZOD_STATIC_INLINE u32 zod_atomic_u32_load_acquire(const zod_atomic_u32 *a) {
    return zod_atomic_u32_load_relaxed(a);
}

ZOD_STATIC_INLINE void zod_atomic_u32_store_relaxed(zod_atomic_u32 *a, u32 val) {
    _InterlockedExchange((volatile long *)&a->v, (long)val);
}

ZOD_STATIC_INLINE void zod_atomic_u32_store_release(zod_atomic_u32 *a, u32 val) {
    zod_atomic_u32_store_relaxed(a, val);
}

ZOD_STATIC_INLINE u32 zod_atomic_u32_fetch_add_relaxed(zod_atomic_u32 *a, u32 val) {
    return (u32)_InterlockedExchangeAdd((volatile long *)&a->v, (long)val);
}

ZOD_STATIC_INLINE u32 zod_atomic_u32_fetch_add_acquire_release(zod_atomic_u32 *a, u32 val) {
    return zod_atomic_u32_fetch_add_relaxed(a, val);
}

ZOD_STATIC_INLINE u32 zod_atomic_u32_fetch_sub_acquire_release(zod_atomic_u32 *a, u32 val) {
    return zod_atomic_u32_fetch_add_relaxed(a, (u32)(0 - val));
}

ZOD_STATIC_INLINE u32 zod_atomic_u32_exchange_acquire_release(zod_atomic_u32 *a, u32 val) {
    return (u32)_InterlockedExchange((volatile long *)&a->v, (long)val);
}

ZOD_STATIC_INLINE bool zod_atomic_u32_cas_acquire_release(zod_atomic_u32 *a, u32 *expected,
                                                          u32 desired) {
    u32 old =
        (u32)_InterlockedCompareExchange((volatile long *)&a->v, (long)desired, (long)*expected);
    bool ok   = old == *expected;

    *expected = old;
    return ok;
}

ZOD_STATIC_INLINE void zod_atomic_u64_init(zod_atomic_u64 *a, u64 val) {
    strict_assert(((size_t)a & (sizeof(a->v) - 1)) == 0);
    a->v = val;
}

ZOD_STATIC_INLINE u64 zod_atomic_u64_load_relaxed(const zod_atomic_u64 *a) {
    return (u64)_InterlockedCompareExchange64((volatile __int64 *)&a->v, 0, 0);
}

ZOD_STATIC_INLINE u64 zod_atomic_u64_load_acquire(const zod_atomic_u64 *a) {
    return zod_atomic_u64_load_relaxed(a);
}

ZOD_STATIC_INLINE void zod_atomic_u64_store_relaxed(zod_atomic_u64 *a, u64 val) {
    _InterlockedExchange64((volatile __int64 *)&a->v, (__int64)val);
}

ZOD_STATIC_INLINE void zod_atomic_u64_store_release(zod_atomic_u64 *a, u64 val) {
    zod_atomic_u64_store_relaxed(a, val);
}

ZOD_STATIC_INLINE u64 zod_atomic_u64_fetch_add_relaxed(zod_atomic_u64 *a, u64 val) {
    return (u64)_InterlockedExchangeAdd64((volatile __int64 *)&a->v, (__int64)val);
}

ZOD_STATIC_INLINE u64 zod_atomic_u64_fetch_add_acquire_release(zod_atomic_u64 *a, u64 val) {
    return zod_atomic_u64_fetch_add_relaxed(a, val);
}

ZOD_STATIC_INLINE u64 zod_atomic_u64_fetch_sub_acquire_release(zod_atomic_u64 *a, u64 val) {
    return zod_atomic_u64_fetch_add_relaxed(a, (u64)(0 - val));
}

ZOD_STATIC_INLINE u64 zod_atomic_u64_exchange_acquire_release(zod_atomic_u64 *a, u64 val) {
    return (u64)_InterlockedExchange64((volatile __int64 *)&a->v, (__int64)val);
}

ZOD_STATIC_INLINE bool zod_atomic_u64_cas_acquire_release(zod_atomic_u64 *a, u64 *expected,
                                                          u64 desired) {
    u64  old  = (u64)_InterlockedCompareExchange64((volatile __int64 *)&a->v, (__int64)desired,
                                                   (__int64)*expected);
    bool ok   = old == *expected;

    *expected = old;
    return ok;
}

ZOD_STATIC_INLINE void zod_atomic_i32_init(zod_atomic_i32 *a, i32 val) {
    strict_assert(((size_t)a & (sizeof(a->v) - 1)) == 0);
    a->v = val;
}

ZOD_STATIC_INLINE i32 zod_atomic_i32_load_relaxed(const zod_atomic_i32 *a) {
    return (i32)_InterlockedCompareExchange((volatile long *)&a->v, 0, 0);
}

ZOD_STATIC_INLINE i32 zod_atomic_i32_load_acquire(const zod_atomic_i32 *a) {
    return zod_atomic_i32_load_relaxed(a);
}

ZOD_STATIC_INLINE void zod_atomic_i32_store_relaxed(zod_atomic_i32 *a, i32 val) {
    _InterlockedExchange((volatile long *)&a->v, (long)val);
}

ZOD_STATIC_INLINE void zod_atomic_i32_store_release(zod_atomic_i32 *a, i32 val) {
    zod_atomic_i32_store_relaxed(a, val);
}

ZOD_STATIC_INLINE i32 zod_atomic_i32_fetch_add_relaxed(zod_atomic_i32 *a, i32 val) {
    return (i32)_InterlockedExchangeAdd((volatile long *)&a->v, (long)val);
}

ZOD_STATIC_INLINE i32 zod_atomic_i32_fetch_add_acquire_release(zod_atomic_i32 *a, i32 val) {
    return zod_atomic_i32_fetch_add_relaxed(a, val);
}

ZOD_STATIC_INLINE i32 zod_atomic_i32_fetch_sub_acquire_release(zod_atomic_i32 *a, i32 val) {
    return zod_atomic_i32_fetch_add_relaxed(a, (i32)(0u - (u32)val));
}

ZOD_STATIC_INLINE i32 zod_atomic_i32_exchange_acquire_release(zod_atomic_i32 *a, i32 val) {
    return (i32)_InterlockedExchange((volatile long *)&a->v, (long)val);
}

ZOD_STATIC_INLINE bool zod_atomic_i32_cas_acquire_release(zod_atomic_i32 *a, i32 *expected,
                                                          i32 desired) {
    i32 old =
        (i32)_InterlockedCompareExchange((volatile long *)&a->v, (long)desired, (long)*expected);
    bool ok   = old == *expected;

    *expected = old;
    return ok;
}

ZOD_STATIC_INLINE void zod_atomic_i64_init(zod_atomic_i64 *a, i64 val) {
    strict_assert(((size_t)a & (sizeof(a->v) - 1)) == 0);
    a->v = val;
}

ZOD_STATIC_INLINE i64 zod_atomic_i64_load_relaxed(const zod_atomic_i64 *a) {
    return (i64)_InterlockedCompareExchange64((volatile __int64 *)&a->v, 0, 0);
}

ZOD_STATIC_INLINE i64 zod_atomic_i64_load_acquire(const zod_atomic_i64 *a) {
    return zod_atomic_i64_load_relaxed(a);
}

ZOD_STATIC_INLINE void zod_atomic_i64_store_relaxed(zod_atomic_i64 *a, i64 val) {
    _InterlockedExchange64((volatile __int64 *)&a->v, (__int64)val);
}

ZOD_STATIC_INLINE void zod_atomic_i64_store_release(zod_atomic_i64 *a, i64 val) {
    zod_atomic_i64_store_relaxed(a, val);
}

ZOD_STATIC_INLINE i64 zod_atomic_i64_fetch_add_relaxed(zod_atomic_i64 *a, i64 val) {
    return (i64)_InterlockedExchangeAdd64((volatile __int64 *)&a->v, (__int64)val);
}

ZOD_STATIC_INLINE i64 zod_atomic_i64_fetch_add_acquire_release(zod_atomic_i64 *a, i64 val) {
    return zod_atomic_i64_fetch_add_relaxed(a, val);
}

ZOD_STATIC_INLINE i64 zod_atomic_i64_fetch_sub_acquire_release(zod_atomic_i64 *a, i64 val) {
    return zod_atomic_i64_fetch_add_relaxed(a, (i64)(0ull - (u64)val));
}

ZOD_STATIC_INLINE i64 zod_atomic_i64_exchange_acquire_release(zod_atomic_i64 *a, i64 val) {
    return (i64)_InterlockedExchange64((volatile __int64 *)&a->v, (__int64)val);
}

ZOD_STATIC_INLINE bool zod_atomic_i64_cas_acquire_release(zod_atomic_i64 *a, i64 *expected,
                                                          i64 desired) {
    i64  old  = (i64)_InterlockedCompareExchange64((volatile __int64 *)&a->v, (__int64)desired,
                                                   (__int64)*expected);
    bool ok   = old == *expected;

    *expected = old;
    return ok;
}

ZOD_STATIC_INLINE void zod_atomic_ptr_init(zod_atomic_ptr *a, void *val) {
    strict_assert(((size_t)a & (sizeof(a->v) - 1)) == 0);
    a->v = val;
}

ZOD_STATIC_INLINE void *zod_atomic_ptr_load_acquire(const zod_atomic_ptr *a) {
    return _InterlockedCompareExchangePointer((void *volatile *)&a->v, NULL, NULL);
}

ZOD_STATIC_INLINE void zod_atomic_ptr_store_release(zod_atomic_ptr *a, void *val) {
    _InterlockedExchangePointer((void *volatile *)&a->v, val);
}

ZOD_STATIC_INLINE void *zod_atomic_ptr_exchange_acquire_release(zod_atomic_ptr *a, void *val) {
    return _InterlockedExchangePointer((void *volatile *)&a->v, val);
}

ZOD_STATIC_INLINE bool zod_atomic_ptr_cas_acquire_release(zod_atomic_ptr *a, void **expected,
                                                          void *desired) {
    void *old = _InterlockedCompareExchangePointer((void *volatile *)&a->v, desired, *expected);
    bool  ok  = old == *expected;

    *expected = old;
    return ok;
}

#endif
#elif defined(__GNUC__) || defined(__clang__)
#ifndef ZOD_SYS_ATOMIC_GCC_H
#define ZOD_SYS_ATOMIC_GCC_H

#ifndef ZOD_SYS_ATOMIC_H
    #error "include zod/sys/concurrency/sys_atomic.h, not this file"
#endif

ZOD_STATIC_INLINE void zod_atomic_u32_init(zod_atomic_u32 *a, u32 val) {
    strict_assert(((size_t)a & (sizeof(a->v) - 1)) == 0);
    a->v = val;
}

ZOD_STATIC_INLINE u32 zod_atomic_u32_load_relaxed(const zod_atomic_u32 *a) {
    return __atomic_load_n(&a->v, __ATOMIC_RELAXED);
}

ZOD_STATIC_INLINE u32 zod_atomic_u32_load_acquire(const zod_atomic_u32 *a) {
    return __atomic_load_n(&a->v, __ATOMIC_ACQUIRE);
}

ZOD_STATIC_INLINE void zod_atomic_u32_store_relaxed(zod_atomic_u32 *a, u32 val) {
    __atomic_store_n(&a->v, val, __ATOMIC_RELAXED);
}

ZOD_STATIC_INLINE void zod_atomic_u32_store_release(zod_atomic_u32 *a, u32 val) {
    __atomic_store_n(&a->v, val, __ATOMIC_RELEASE);
}

ZOD_STATIC_INLINE u32 zod_atomic_u32_fetch_add_relaxed(zod_atomic_u32 *a, u32 val) {
    return __atomic_fetch_add(&a->v, val, __ATOMIC_RELAXED);
}

ZOD_STATIC_INLINE u32 zod_atomic_u32_fetch_add_acquire_release(zod_atomic_u32 *a, u32 val) {
    return __atomic_fetch_add(&a->v, val, __ATOMIC_ACQ_REL);
}

ZOD_STATIC_INLINE u32 zod_atomic_u32_fetch_sub_acquire_release(zod_atomic_u32 *a, u32 val) {
    return __atomic_fetch_sub(&a->v, val, __ATOMIC_ACQ_REL);
}

ZOD_STATIC_INLINE u32 zod_atomic_u32_exchange_acquire_release(zod_atomic_u32 *a, u32 val) {
    return __atomic_exchange_n(&a->v, val, __ATOMIC_ACQ_REL);
}

ZOD_STATIC_INLINE bool zod_atomic_u32_cas_acquire_release(zod_atomic_u32 *a, u32 *expected,
                                                          u32 desired) {
    return __atomic_compare_exchange_n(&a->v, expected, desired, 0, __ATOMIC_ACQ_REL,
                                       __ATOMIC_ACQUIRE);
}

ZOD_STATIC_INLINE void zod_atomic_u64_init(zod_atomic_u64 *a, u64 val) {
    strict_assert(((size_t)a & (sizeof(a->v) - 1)) == 0);
    a->v = val;
}

ZOD_STATIC_INLINE u64 zod_atomic_u64_load_relaxed(const zod_atomic_u64 *a) {
    return __atomic_load_n(&a->v, __ATOMIC_RELAXED);
}

ZOD_STATIC_INLINE u64 zod_atomic_u64_load_acquire(const zod_atomic_u64 *a) {
    return __atomic_load_n(&a->v, __ATOMIC_ACQUIRE);
}

ZOD_STATIC_INLINE void zod_atomic_u64_store_relaxed(zod_atomic_u64 *a, u64 val) {
    __atomic_store_n(&a->v, val, __ATOMIC_RELAXED);
}

ZOD_STATIC_INLINE void zod_atomic_u64_store_release(zod_atomic_u64 *a, u64 val) {
    __atomic_store_n(&a->v, val, __ATOMIC_RELEASE);
}

ZOD_STATIC_INLINE u64 zod_atomic_u64_fetch_add_relaxed(zod_atomic_u64 *a, u64 val) {
    return __atomic_fetch_add(&a->v, val, __ATOMIC_RELAXED);
}

ZOD_STATIC_INLINE u64 zod_atomic_u64_fetch_add_acquire_release(zod_atomic_u64 *a, u64 val) {
    return __atomic_fetch_add(&a->v, val, __ATOMIC_ACQ_REL);
}

ZOD_STATIC_INLINE u64 zod_atomic_u64_fetch_sub_acquire_release(zod_atomic_u64 *a, u64 val) {
    return __atomic_fetch_sub(&a->v, val, __ATOMIC_ACQ_REL);
}

ZOD_STATIC_INLINE u64 zod_atomic_u64_exchange_acquire_release(zod_atomic_u64 *a, u64 val) {
    return __atomic_exchange_n(&a->v, val, __ATOMIC_ACQ_REL);
}

ZOD_STATIC_INLINE bool zod_atomic_u64_cas_acquire_release(zod_atomic_u64 *a, u64 *expected,
                                                          u64 desired) {
    return __atomic_compare_exchange_n(&a->v, expected, desired, 0, __ATOMIC_ACQ_REL,
                                       __ATOMIC_ACQUIRE);
}

ZOD_STATIC_INLINE void zod_atomic_i32_init(zod_atomic_i32 *a, i32 val) {
    strict_assert(((size_t)a & (sizeof(a->v) - 1)) == 0);
    a->v = val;
}

ZOD_STATIC_INLINE i32 zod_atomic_i32_load_relaxed(const zod_atomic_i32 *a) {
    return __atomic_load_n(&a->v, __ATOMIC_RELAXED);
}

ZOD_STATIC_INLINE i32 zod_atomic_i32_load_acquire(const zod_atomic_i32 *a) {
    return __atomic_load_n(&a->v, __ATOMIC_ACQUIRE);
}

ZOD_STATIC_INLINE void zod_atomic_i32_store_relaxed(zod_atomic_i32 *a, i32 val) {
    __atomic_store_n(&a->v, val, __ATOMIC_RELAXED);
}

ZOD_STATIC_INLINE void zod_atomic_i32_store_release(zod_atomic_i32 *a, i32 val) {
    __atomic_store_n(&a->v, val, __ATOMIC_RELEASE);
}

ZOD_STATIC_INLINE i32 zod_atomic_i32_fetch_add_relaxed(zod_atomic_i32 *a, i32 val) {
    return __atomic_fetch_add(&a->v, val, __ATOMIC_RELAXED);
}

ZOD_STATIC_INLINE i32 zod_atomic_i32_fetch_add_acquire_release(zod_atomic_i32 *a, i32 val) {
    return __atomic_fetch_add(&a->v, val, __ATOMIC_ACQ_REL);
}

ZOD_STATIC_INLINE i32 zod_atomic_i32_fetch_sub_acquire_release(zod_atomic_i32 *a, i32 val) {
    return __atomic_fetch_sub(&a->v, val, __ATOMIC_ACQ_REL);
}

ZOD_STATIC_INLINE i32 zod_atomic_i32_exchange_acquire_release(zod_atomic_i32 *a, i32 val) {
    return __atomic_exchange_n(&a->v, val, __ATOMIC_ACQ_REL);
}

ZOD_STATIC_INLINE bool zod_atomic_i32_cas_acquire_release(zod_atomic_i32 *a, i32 *expected,
                                                          i32 desired) {
    return __atomic_compare_exchange_n(&a->v, expected, desired, 0, __ATOMIC_ACQ_REL,
                                       __ATOMIC_ACQUIRE);
}

ZOD_STATIC_INLINE void zod_atomic_i64_init(zod_atomic_i64 *a, i64 val) {
    strict_assert(((size_t)a & (sizeof(a->v) - 1)) == 0);
    a->v = val;
}

ZOD_STATIC_INLINE i64 zod_atomic_i64_load_relaxed(const zod_atomic_i64 *a) {
    return __atomic_load_n(&a->v, __ATOMIC_RELAXED);
}

ZOD_STATIC_INLINE i64 zod_atomic_i64_load_acquire(const zod_atomic_i64 *a) {
    return __atomic_load_n(&a->v, __ATOMIC_ACQUIRE);
}

ZOD_STATIC_INLINE void zod_atomic_i64_store_relaxed(zod_atomic_i64 *a, i64 val) {
    __atomic_store_n(&a->v, val, __ATOMIC_RELAXED);
}

ZOD_STATIC_INLINE void zod_atomic_i64_store_release(zod_atomic_i64 *a, i64 val) {
    __atomic_store_n(&a->v, val, __ATOMIC_RELEASE);
}

ZOD_STATIC_INLINE i64 zod_atomic_i64_fetch_add_relaxed(zod_atomic_i64 *a, i64 val) {
    return __atomic_fetch_add(&a->v, val, __ATOMIC_RELAXED);
}

ZOD_STATIC_INLINE i64 zod_atomic_i64_fetch_add_acquire_release(zod_atomic_i64 *a, i64 val) {
    return __atomic_fetch_add(&a->v, val, __ATOMIC_ACQ_REL);
}

ZOD_STATIC_INLINE i64 zod_atomic_i64_fetch_sub_acquire_release(zod_atomic_i64 *a, i64 val) {
    return __atomic_fetch_sub(&a->v, val, __ATOMIC_ACQ_REL);
}

ZOD_STATIC_INLINE i64 zod_atomic_i64_exchange_acquire_release(zod_atomic_i64 *a, i64 val) {
    return __atomic_exchange_n(&a->v, val, __ATOMIC_ACQ_REL);
}

ZOD_STATIC_INLINE bool zod_atomic_i64_cas_acquire_release(zod_atomic_i64 *a, i64 *expected,
                                                          i64 desired) {
    return __atomic_compare_exchange_n(&a->v, expected, desired, 0, __ATOMIC_ACQ_REL,
                                       __ATOMIC_ACQUIRE);
}

ZOD_STATIC_INLINE void zod_atomic_ptr_init(zod_atomic_ptr *a, void *val) {
    strict_assert(((size_t)a & (sizeof(a->v) - 1)) == 0);
    a->v = val;
}

ZOD_STATIC_INLINE void *zod_atomic_ptr_load_acquire(const zod_atomic_ptr *a) {
    return __atomic_load_n(&a->v, __ATOMIC_ACQUIRE);
}

ZOD_STATIC_INLINE void zod_atomic_ptr_store_release(zod_atomic_ptr *a, void *val) {
    __atomic_store_n(&a->v, val, __ATOMIC_RELEASE);
}

ZOD_STATIC_INLINE void *zod_atomic_ptr_exchange_acquire_release(zod_atomic_ptr *a, void *val) {
    return __atomic_exchange_n(&a->v, val, __ATOMIC_ACQ_REL);
}

ZOD_STATIC_INLINE bool zod_atomic_ptr_cas_acquire_release(zod_atomic_ptr *a, void **expected,
                                                          void *desired) {
    return __atomic_compare_exchange_n(&a->v, expected, desired, 0, __ATOMIC_ACQ_REL,
                                       __ATOMIC_ACQUIRE);
}

#endif
#else
    #error "sys_atomic.h: unsupported compiler"
#endif

#define ZOD_ATOMIC_FLOAT_DEF(_name_, _type_, _bits_)                                             \
    ZOD_STATIC_INLINE _bits_ zod_atomic_##_name_##_to_bits(_type_ val) {                         \
        _bits_ bits;                                                                             \
        memcpy(&bits, &val, sizeof(bits));                                                       \
        return bits;                                                                             \
    }                                                                                            \
                                                                                                 \
    ZOD_STATIC_INLINE _type_ zod_atomic_##_name_##_from_bits(_bits_ bits) {                      \
        _type_ val;                                                                              \
        memcpy(&val, &bits, sizeof(val));                                                        \
        return val;                                                                              \
    }                                                                                            \
                                                                                                 \
    ZOD_STATIC_INLINE void zod_atomic_##_name_##_init(zod_atomic_##_name_ *a, _type_ val) {      \
        zod_atomic_##_bits_##_init(&a->bits, zod_atomic_##_name_##_to_bits(val));                \
    }                                                                                            \
                                                                                                 \
    ZOD_STATIC_INLINE _type_ zod_atomic_##_name_##_load_relaxed(const zod_atomic_##_name_ *a) {  \
        return zod_atomic_##_name_##_from_bits(zod_atomic_##_bits_##_load_relaxed(&a->bits));    \
    }                                                                                            \
                                                                                                 \
    ZOD_STATIC_INLINE _type_ zod_atomic_##_name_##_load_acquire(const zod_atomic_##_name_ *a) {  \
        return zod_atomic_##_name_##_from_bits(zod_atomic_##_bits_##_load_acquire(&a->bits));    \
    }                                                                                            \
                                                                                                 \
    ZOD_STATIC_INLINE void zod_atomic_##_name_##_store_relaxed(zod_atomic_##_name_ *a,           \
                                                               _type_               val) {       \
        zod_atomic_##_bits_##_store_relaxed(&a->bits, zod_atomic_##_name_##_to_bits(val));       \
    }                                                                                            \
                                                                                                 \
    ZOD_STATIC_INLINE void zod_atomic_##_name_##_store_release(zod_atomic_##_name_ *a,           \
                                                               _type_               val) {       \
        zod_atomic_##_bits_##_store_release(&a->bits, zod_atomic_##_name_##_to_bits(val));       \
    }                                                                                            \
                                                                                                 \
    ZOD_STATIC_INLINE _type_ zod_atomic_##_name_##_exchange_acquire_release(                     \
        zod_atomic_##_name_ *a, _type_ val) {                                                    \
        return zod_atomic_##_name_##_from_bits(zod_atomic_##_bits_##_exchange_acquire_release(   \
            &a->bits, zod_atomic_##_name_##_to_bits(val)));                                      \
    }                                                                                            \
                                                                                                 \
    ZOD_STATIC_INLINE bool zod_atomic_##_name_##_cas_acquire_release(                            \
        zod_atomic_##_name_ *a, _type_ *expected, _type_ desired) {                              \
        _bits_ exp = zod_atomic_##_name_##_to_bits(*expected);                                   \
                                                                                                 \
        if (zod_atomic_##_bits_##_cas_acquire_release(&a->bits, &exp,                            \
                                                      zod_atomic_##_name_##_to_bits(desired))) { \
            return true;                                                                         \
        }                                                                                        \
        *expected = zod_atomic_##_name_##_from_bits(exp);                                        \
        return false;                                                                            \
    }                                                                                            \
                                                                                                 \
    ZOD_STATIC_INLINE _type_ zod_atomic_##_name_##_fetch_add_acquire_release(                    \
        zod_atomic_##_name_ *a, _type_ val) {                                                    \
        _bits_ old = zod_atomic_##_bits_##_load_relaxed(&a->bits);                               \
                                                                                                 \
        while (!zod_atomic_##_bits_##_cas_acquire_release(                                       \
            &a->bits, &old,                                                                      \
            zod_atomic_##_name_##_to_bits(zod_atomic_##_name_##_from_bits(old) + val))) {        \
        }                                                                                        \
        return zod_atomic_##_name_##_from_bits(old);                                             \
    }                                                                                            \
                                                                                                 \
    ZOD_STATIC_INLINE _type_ zod_atomic_##_name_##_fetch_add_relaxed(zod_atomic_##_name_ *a,     \
                                                                     _type_               val) { \
        return zod_atomic_##_name_##_fetch_add_acquire_release(a, val);                          \
    }                                                                                            \
                                                                                                 \
    ZOD_STATIC_INLINE _type_ zod_atomic_##_name_##_fetch_sub_acquire_release(                    \
        zod_atomic_##_name_ *a, _type_ val) {                                                    \
        return zod_atomic_##_name_##_fetch_add_acquire_release(a, -val);                         \
    }

ZOD_ATOMIC_FLOAT_DEF(f32, f32, u32)
ZOD_ATOMIC_FLOAT_DEF(f64, f64, u64)

#undef ZOD_ATOMIC_FLOAT_DEF

#endif

#ifndef ZOD_CACHE_LINE_SIZE
    #define ZOD_CACHE_LINE_SIZE 64
#endif

#ifndef ZOD_SPSC_RING_BUFFER_MAX_CAP
    #define ZOD_SPSC_RING_BUFFER_MAX_CAP (1u << 20)
#endif

#define ZOD_SPSC_RING_BUFFER_DEF(_name_, _type_)      \
    typedef struct {                                  \
        _type_        *data;                          \
        size_t         mask;                          \
        zod_atomic_u32 head;                          \
        unsigned char  pad_head[ZOD_CACHE_LINE_SIZE]; \
        zod_atomic_u32 tail;                          \
        unsigned char  pad_tail[ZOD_CACHE_LINE_SIZE]; \
    } zod_spsc_ring_buffer_##_name_

ZOD_STATIC_INLINE int zod_spsc_ring_buffer_pow2_(size_t n) { return n > 0 && (n & (n - 1)) == 0; }

#define zod_spsc_head_rlx_(_spsc_rb_) zod_atomic_u32_load_relaxed(&(_spsc_rb_)->head)
#define zod_spsc_head_acq_(_spsc_rb_) zod_atomic_u32_load_acquire(&(_spsc_rb_)->head)
#define zod_spsc_tail_rlx_(_spsc_rb_) zod_atomic_u32_load_relaxed(&(_spsc_rb_)->tail)
#define zod_spsc_tail_acq_(_spsc_rb_) zod_atomic_u32_load_acquire(&(_spsc_rb_)->tail)

#define zod_spsc_ring_buffer_init(_spsc_rb_, _storage_, _cap_)  \
    do {                                                        \
        strict_assert((_storage_) != NULL);                     \
        strict_assert(zod_spsc_ring_buffer_pow2_(_cap_));       \
        strict_assert((_cap_) <= ZOD_SPSC_RING_BUFFER_MAX_CAP); \
        (_spsc_rb_)->data = (_storage_);                        \
        (_spsc_rb_)->mask = (size_t)(_cap_) - 1;                \
        zod_atomic_u32_init(&(_spsc_rb_)->head, 0);             \
        zod_atomic_u32_init(&(_spsc_rb_)->tail, 0);             \
    } while (0)

#define zod_spsc_ring_buffer_capacity(_spsc_rb_) ((_spsc_rb_)->mask + 1)

#define zod_spsc_ring_buffer_num(_spsc_rb_) \
    ((unsigned int)(zod_spsc_tail_acq_(_spsc_rb_) - zod_spsc_head_acq_(_spsc_rb_)))

#define zod_spsc_ring_buffer_push(_spsc_rb_, _value_)                                            \
    ((unsigned int)(zod_spsc_tail_rlx_(_spsc_rb_) - zod_spsc_head_acq_(_spsc_rb_)) >=            \
             (unsigned int)zod_spsc_ring_buffer_capacity(_spsc_rb_)                              \
         ? ZOD_ARRAY_FULL                                                                        \
         : ((_spsc_rb_)->data[zod_spsc_tail_rlx_(_spsc_rb_) & (_spsc_rb_)->mask] = (_value_),    \
            zod_atomic_u32_store_release(&(_spsc_rb_)->tail, zod_spsc_tail_rlx_(_spsc_rb_) + 1), \
            ZOD_ARRAY_OK))

#define zod_spsc_ring_buffer_pop(_spsc_rb_, _out_)                                               \
    (zod_spsc_head_rlx_(_spsc_rb_) == zod_spsc_tail_acq_(_spsc_rb_)                              \
         ? ZOD_ARRAY_EMPTY                                                                       \
         : (*(_out_) = (_spsc_rb_)->data[zod_spsc_head_rlx_(_spsc_rb_) & (_spsc_rb_)->mask],     \
            zod_atomic_u32_store_release(&(_spsc_rb_)->head, zod_spsc_head_rlx_(_spsc_rb_) + 1), \
            ZOD_ARRAY_OK))

#endif
#ifndef ZOD_SYS_COLLECTION_STATIC_ARRAY_H
#define ZOD_SYS_COLLECTION_STATIC_ARRAY_H

#define ZOD_STATIC_ARRAY_DEF(_name_, _type_, _capacity_) \
    typedef struct {                                     \
        _type_ data[_capacity_];                         \
        size_t num;                                      \
    } zod_static_array_##_name_

#define ZOD_STATIC_ARRAY_POISON 0xCD

ZOD_STATIC_INLINE void *zod_static_array_new(size_t size, size_t data_size, const char *file,
                                             int line) {
    void *block = zod_array_heap_new_(size, ZOD_MEM_TAG_STATIC_ARRAY, file, line);

#if ZOD_MEM_POISON
    if (block) {
        memset(block, ZOD_STATIC_ARRAY_POISON, data_size);
    }
#else
    (void)data_size;
#endif

    return block;
}

#define zod_static_array_heap_new(_type_) \
    ((_type_ *)zod_static_array_new(sizeof(_type_), sizeof(((_type_ *)0)->data), ZOD_SRC_LOCATION))

#define zod_static_array_heap_delete(_array_ptr_)                        \
    do {                                                                 \
        if (*(_array_ptr_)) {                                            \
            zod_sys_free_sized(*(_array_ptr_), sizeof(**(_array_ptr_))); \
            *(_array_ptr_) = NULL;                                       \
        }                                                                \
    } while (0)

#define zod_static_array_capacity(_array_) (sizeof((_array_)->data) / sizeof((_array_)->data[0]))
#define zod_static_array_mem_allocated(_array_) (sizeof((_array_)->data))
#define zod_static_array_num(_array_)           ((_array_)->num)
#define zod_static_array_mem_used(_array_)      ((_array_)->num * sizeof((_array_)->data[0]))
#define zod_static_array_empty(_array_)         ((_array_)->num == 0)
#define zod_static_array_full(_array_) ((_array_)->num >= zod_static_array_capacity(_array_))
#define zod_static_array_size_of_item(_array_) (sizeof((_array_)->data[0]))

#define zod_static_array_push(_array_, _value_) \
    (zod_static_array_full(_array_)             \
         ? ZOD_ARRAY_FULL                       \
         : ((_array_)->data[(_array_)->num++] = (_value_), ZOD_ARRAY_OK))

#define zod_static_array_append(_array_, _value_) zod_static_array_push(_array_, _value_)

#define zod_static_array_append_another(_dst_, _src_)               \
    (ZOD_ARRAY_SAME_TYPE_(_dst_, _src_),                            \
     (_src_)->num > zod_static_array_capacity(_dst_) - (_dst_)->num \
         ? ZOD_ARRAY_FULL                                           \
         : ZOD_ARRAY_APPEND_(_dst_, _src_))

#define zod_static_array_pop(_array_, _out_val_) \
    (zod_static_array_empty(_array_) ? ZOD_ARRAY_EMPTY : ZOD_ARRAY_POP_(_array_, _out_val_))

#define zod_static_array_insert(_array_, _idx_, _value_)               \
    (!zod_array_idx_ok_((_idx_), (_array_)->num + 1) ? ZOD_ARRAY_RANGE \
     : zod_static_array_full(_array_)                ? ZOD_ARRAY_FULL  \
                                                     : ZOD_ARRAY_INSERT_(_array_, _idx_, _value_))

#define zod_static_array_remove(_array_, _idx_)                    \
    (!zod_array_idx_ok_((_idx_), (_array_)->num) ? ZOD_ARRAY_RANGE \
                                                 : ZOD_ARRAY_REMOVE_(_array_, _idx_))

#define zod_static_array_clear(_array_) \
    do {                                \
        (_array_)->num = 0;             \
    } while (0)

#if defined(_DEBUG)
    #define zod_static_array_at(_array_, _idx_)           \
        ((_array_)->data[(size_t)(_idx_) < (_array_)->num \
                             ? (size_t)(_idx_)            \
                             : (assert_failed(__FILE__, __LINE__, #_idx_ " < num"), 0)])
#else
    #define zod_static_array_at(_array_, _idx_) ((_array_)->data[(_idx_)])
#endif

#endif

#endif
#ifndef ZOD_SYS_CONCURRENCY_H
#define ZOD_SYS_CONCURRENCY_H

#ifndef ZOD_SYS_THREAD_H
#define ZOD_SYS_THREAD_H

#include <stddef.h>

#define ZOD_THREAD_NAME_MAX      15
#define ZOD_THREAD_STORAGE_SIZE  64
#define ZOD_THREAD_STORAGE_WORDS (ZOD_THREAD_STORAGE_SIZE / 8)

typedef enum zod_thread_result {
    ZOD_THREAD_OK = 0,
    ZOD_THREAD_ERR_ARG,
    ZOD_THREAD_ERR_STATE,
    ZOD_THREAD_ERR_SYS,
} zod_thread_result;

typedef int (*zod_thread_fn)(void *arg);

typedef unsigned long long zod_thread_id;

typedef struct zod_thread_cfg {
    zod_thread_fn fn;
    void         *arg;
    const char   *name;
    size_t        stack_size;
} zod_thread_cfg;

typedef struct zod_thread {
    unsigned long long storage[ZOD_THREAD_STORAGE_WORDS];
} zod_thread;

ZOD_EXTERN_C_BEGIN

ZOD_API zod_thread_result zod_thread_create(zod_thread *t, const zod_thread_cfg *cfg);
ZOD_API zod_thread_result zod_thread_join(zod_thread *t, int *out_code);
ZOD_API zod_thread_result zod_thread_detach(zod_thread *t);
ZOD_API zod_thread_id     zod_thread_self(void);
ZOD_API void              zod_thread_yield(void);
ZOD_API void              zod_thread_sleep_ms(unsigned int ms);

ZOD_EXTERN_C_END

#endif
#ifndef ZOD_SYS_THREADLOCAL_H
#define ZOD_SYS_THREADLOCAL_H

#if defined(__cplusplus) && ZOD_CPP_VERSION >= ZOD_CPP11
    #define ZOD_THREAD_LOCAL thread_local
#elif !defined(__cplusplus) && ZOD_C_VERSION >= ZOD_C11
    #define ZOD_THREAD_LOCAL _Thread_local
#elif defined(__GNUC__) || defined(__clang__)
    #define ZOD_THREAD_LOCAL __thread
#elif defined(_MSC_VER)
    #define ZOD_THREAD_LOCAL __declspec(thread)
#else
    #error "sys_threadlocal.h: unsupported compiler"
#endif

#if defined(__GNUC__) || defined(__clang__)
    #define ZOD_THREAD_LOCAL_PLAIN __thread
#elif defined(_MSC_VER)
    #define ZOD_THREAD_LOCAL_PLAIN __declspec(thread)
#elif defined(__cplusplus)
    #define ZOD_THREAD_LOCAL_PLAIN thread_local
#else
    #define ZOD_THREAD_LOCAL_PLAIN _Thread_local
#endif

#define ZOD_THREAD_LOCAL_GUARD_DECL(_name_)                                                    \
    ZOD_EXTERN_C_BEGIN                                                                         \
    extern ZOD_THREAD_LOCAL_PLAIN unsigned char zod_guard_##_name_##_flag;                     \
    ZOD_EXTERN_C_END                                                                           \
                                                                                               \
    ZOD_STATIC_INLINE int zod_guard_##_name_##_enter(void) {                                   \
        if (zod_guard_##_name_##_flag) {                                                       \
            return 0;                                                                          \
        }                                                                                      \
        zod_guard_##_name_##_flag = 1;                                                         \
        return 1;                                                                              \
    }                                                                                          \
                                                                                               \
    ZOD_STATIC_INLINE void zod_guard_##_name_##_leave(void) { zod_guard_##_name_##_flag = 0; } \
                                                                                               \
    ZOD_STATIC_INLINE int zod_guard_##_name_##_active(void) {                                  \
        return zod_guard_##_name_##_flag != 0;                                                 \
    }

#define ZOD_THREAD_LOCAL_GUARD_DEF(_name_)                          \
    ZOD_EXTERN_C_BEGIN                                              \
    ZOD_THREAD_LOCAL_PLAIN unsigned char zod_guard_##_name_##_flag; \
    ZOD_EXTERN_C_END

#define ZOD_THREAD_LOCAL_GUARD(_name_)  \
    ZOD_THREAD_LOCAL_GUARD_DECL(_name_) \
    ZOD_THREAD_LOCAL_GUARD_DEF(_name_)

#endif

#endif
#ifndef ZOD_SYS_CONFIG_H
#define ZOD_SYS_CONFIG_H

#include <stddef.h>

#ifndef ZOD_SYS_CONFIG_FILE_H
#define ZOD_SYS_CONFIG_FILE_H

#include <stddef.h>

#ifndef ZOD_SYS_STRING_H
#define ZOD_SYS_STRING_H

#include <stddef.h>
#include <string.h>

typedef struct zod_string_view {
    const char *data;
    size_t      len;
} zod_string_view;

ZOD_STATIC_INLINE zod_string_view zod_string_view_of(const char *text) {
    zod_string_view view;

    view.data = text;
    view.len  = text == NULL ? 0 : strlen(text);

    return view;
}

ZOD_STATIC_INLINE int zod_string_view_eq(zod_string_view view, const char *text) {
    if (text == NULL || view.len != strlen(text)) {
        return 0;
    }

    return view.len == 0 || memcmp(view.data, text, view.len) == 0;
}

ZOD_STATIC_INLINE size_t zod_string_view_copy(zod_string_view view, char *dst, size_t cap) {
    size_t len;

    if (dst == NULL || cap == 0) {
        return 0;
    }

    len = view.len < cap - 1 ? view.len : cap - 1;
    if (len > 0) {
        memcpy(dst, view.data, len);
    }
    dst[len] = '\0';

    return len;
}

ZOD_STATIC_INLINE char zod_to_lower_ascii(char c) {
    return (c >= 'A' && c <= 'Z') ? (char)(c + ('a' - 'A')) : c;
}

#endif

#ifndef ZOD_CONFIG_FILE_DEFAULT_MAX_ENTRIES
    #define ZOD_CONFIG_FILE_DEFAULT_MAX_ENTRIES 256u
#endif

#ifndef ZOD_CONFIG_FILE_DEFAULT_MAX_TEXT_LEN
    #define ZOD_CONFIG_FILE_DEFAULT_MAX_TEXT_LEN 64u
#endif

#ifndef ZOD_CONFIG_FILE_MAX_VALUES
    #define ZOD_CONFIG_FILE_MAX_VALUES 16u
#endif

typedef enum zod_config_file_result {
    ZOD_CONFIG_FILE_OK = 0,
    ZOD_CONFIG_FILE_ERR_ARG,
    ZOD_CONFIG_FILE_ERR_SYNTAX,
    ZOD_CONFIG_FILE_ERR_ABORT,
    ZOD_CONFIG_FILE_ERR_IO,
    ZOD_CONFIG_FILE_ERR_MEM,
    ZOD_CONFIG_FILE_ERR_POLICY,
    ZOD_CONFIG_FILE_ERR_LIMIT
} zod_config_file_result;

typedef enum zod_config_file_kind {
    ZOD_CONFIG_FILE_INI,
    ZOD_CONFIG_FILE_SCF,
    ZOD_CONFIG_FILE_ZCF,
    ZOD_CONFIG_FILE_CFG
} zod_config_file_kind;

typedef struct zod_config_file {
    zod_config_file_kind kind;
    unsigned int         version;
} zod_config_file;

typedef enum zod_config_file_empty {
    ZOD_CONFIG_FILE_EMPTY_ALLOW,
    ZOD_CONFIG_FILE_EMPTY_REJECT
} zod_config_file_empty;

typedef struct zod_config_file_policy {
    const char           *reject;
    zod_config_file_empty empty_value;
    unsigned int          max_entries;
    unsigned int          max_text_len;
    unsigned int max_values;
} zod_config_file_policy;

typedef enum zod_config_value_kind {
    ZOD_CONFIG_VALUE_WORD,
    ZOD_CONFIG_VALUE_NUMBER,
    ZOD_CONFIG_VALUE_STRING
} zod_config_value_kind;

typedef struct zod_config_value {
    zod_config_value_kind kind;
    zod_string_view       text;
} zod_config_value;

typedef struct zod_config_file_pos {
    unsigned int line;
    unsigned int column;
} zod_config_file_pos;

typedef struct zod_config_file_sink {
    void *ctx;

    zod_config_file_result (*group_begin)(void *ctx, zod_string_view name);
    zod_config_file_result (*entry)(void *ctx, zod_string_view key, zod_string_view value);
    zod_config_file_result (*group_end)(void *ctx);

    const zod_config_file_policy *policy;

    zod_config_file_result (*group_begin_kind)(void *ctx, zod_string_view kind,
                                               zod_string_view name);
    zod_config_file_result (*entry_values)(void *ctx, zod_string_view key,
                                           const zod_config_value *values, unsigned int count);
} zod_config_file_sink;

ZOD_EXTERN_C_BEGIN

ZOD_API zod_config_file_result zod_config_file_parse(zod_config_file_kind kind, const char *text,
                                                     size_t len, const zod_config_file_sink *sink,
                                                     unsigned int *out_line);

ZOD_API zod_config_file_result zod_config_file_parse_at(zod_config_file_kind kind, const char *text,
                                                        size_t                      len,
                                                        const zod_config_file_sink *sink,
                                                        zod_config_file_pos        *out_pos);

ZOD_API const char *zod_config_file_result_name(zod_config_file_result res);

ZOD_API zod_config_file_result zod_config_file_load(zod_config_file_kind kind, const char *path,
                                                    const zod_config_file_sink *sink,
                                                    unsigned int               *out_line);

ZOD_EXTERN_C_END

#endif
#ifndef ZOD_SYS_MEM_AREA_H
#define ZOD_SYS_MEM_AREA_H

ZOD_EXTERN_C_BEGIN

typedef struct zod_mem_area {
    zod_mem_policy policy;
    unsigned int   capacity;
    unsigned int   offset;
    unsigned char *data;
    unsigned char *last;
} zod_mem_area;

typedef char zod_mem_area_policy_must_be_at_top[offsetof(zod_mem_area, policy) == 0 ? 1 : -1];

ZOD_API zod_mem_area *zod_mem_area_create(unsigned int capacity);
ZOD_API zod_mem_area *zod_mem_area_create_with_tag(unsigned int capacity, zod_mem_tag tag);
ZOD_API void          zod_mem_area_destroy(zod_mem_area *area);
ZOD_API void          zod_mem_area_reset(zod_mem_area *area);

ZOD_EXTERN_C_END

#define zod_area_alloc(area, size) zod_mem_alloc(&(area)->policy, size, ZOD_MEM_TAG_AREA)
#define zod_area_alloc_aligned(area, size, align) \
    zod_mem_alloc_aligned(&(area)->policy, size, align, ZOD_MEM_TAG_AREA)
#define zod_area_realloc(area, ptr, old_size, new_size) \
    zod_mem_realloc(&(area)->policy, ptr, old_size, new_size, ZOD_MEM_TAG_AREA)
#define zod_area_free(area, ptr) zod_mem_free(&(area)->policy, ptr)

#endif

ZOD_DYNAMIC_ARRAY_DEF(config_str, char *);

typedef struct zod_config {
    zod_dynamic_array_config_str keys;
    zod_dynamic_array_config_str values;
    zod_mem_area                *area;
} zod_config;

ZOD_EXTERN_C_BEGIN

ZOD_API void zod_config_init(zod_config *cfg, zod_mem_area *area);

ZOD_API zod_config_file_result zod_config_add_text(zod_config *cfg, zod_config_file_kind kind,
                                                   const char *text, size_t len,
                                                   const zod_config_file_policy *policy,
                                                   unsigned int                 *out_line);

ZOD_API zod_config_file_result zod_config_add_file(zod_config *cfg, zod_config_file_kind kind,
                                                   const char                   *path,
                                                   const zod_config_file_policy *policy,
                                                   unsigned int                 *out_line);

ZOD_API const char *zod_config_find(const zod_config *cfg, const char *key);

ZOD_EXTERN_C_END

#endif
#ifndef ZOD_SYS_CONFIG_WRITER_H
#define ZOD_SYS_CONFIG_WRITER_H

#include <stddef.h>

#ifndef ZOD_CONFIG_WRITER_MAX_DEPTH
    #define ZOD_CONFIG_WRITER_MAX_DEPTH 16u
#endif

typedef zod_config_file_result (*zod_config_write_fn)(void *output, const char *text, size_t len);

typedef struct zod_config_writer_level {
    const char *kind;
    const char *name;
    const char *comment;
    int         written;
} zod_config_writer_level;

typedef struct zod_config_writer {
    zod_config_write_fn     write;
    void                   *output;
    size_t                  max_line;
    zod_config_writer_level levels[ZOD_CONFIG_WRITER_MAX_DEPTH];
    zod_config_file_kind    kind;
    zod_config_file_result  failed;
    int                     wrote_any;
    unsigned int            depth;
} zod_config_writer;

typedef struct zod_config_buffer {
    char  *data;
    size_t cap;
    size_t len;
} zod_config_buffer;

ZOD_EXTERN_C_BEGIN

ZOD_API void zod_config_writer_init(zod_config_writer *w, zod_config_file_kind kind,
                                    zod_config_write_fn write, void *output);

ZOD_API zod_config_file_result zod_config_write_begin_group(zod_config_writer *w, const char *kind,
                                                            const char *name, const char *comment);

ZOD_API zod_config_file_result zod_config_write_entry(zod_config_writer *w, const char *verb,
                                                      const char *key, const char *value,
                                                      int value_in_quotes, const char *comment);

ZOD_API zod_config_file_result zod_config_write_end_group(zod_config_writer *w,
                                                          const char        *comment);

ZOD_API zod_config_file_result zod_config_write_finish(zod_config_writer *w);

ZOD_API void zod_config_writer_set_max_line(zod_config_writer *w, size_t max_line);

ZOD_API zod_config_file_result zod_config_writer_status(const zod_config_writer *w);

ZOD_API void zod_config_buffer_init(zod_config_buffer *buffer, char *data, size_t cap);
ZOD_API zod_config_file_result zod_config_write_to_buffer(void *output, const char *text,
                                                          size_t len);

ZOD_EXTERN_C_END

#endif
#ifndef ZOD_SYS_CVAR_H
#define ZOD_SYS_CVAR_H

#ifndef ZOD_SYS_CVAR_STORE_H
#define ZOD_SYS_CVAR_STORE_H

#ifndef ZOD_CVAR_MAX_ENTRIES
    #define ZOD_CVAR_MAX_ENTRIES 128u
#endif

typedef enum zod_cvar_result {
    ZOD_CVAR_OK = 0,
    ZOD_CVAR_ERR_ARG,
    ZOD_CVAR_ERR_STATE,
    ZOD_CVAR_ERR_NAME,
    ZOD_CVAR_ERR_EXISTS,
    ZOD_CVAR_ERR_FULL,
    ZOD_CVAR_ERR_DENIED,
    ZOD_CVAR_ERR_UNKNOWN,
    ZOD_CVAR_ERR_PARSE,
    ZOD_CVAR_ERR_RANGE,
} zod_cvar_result;

typedef enum zod_cvar_origin {
    ZOD_CVAR_ORIGIN_STATIC,
    ZOD_CVAR_ORIGIN_RUNTIME,
} zod_cvar_origin;

typedef struct zod_cvar_node {
    const char     *name;
    zod_cvar_origin origin;
} zod_cvar_node;

typedef void (*zod_cvar_node_fn)(zod_cvar_node *node, void *ctx);

ZOD_HASH_TABLE_DEF(zod_cvar_nodes, const char *, zod_cvar_node *, ZOD_CVAR_MAX_ENTRIES,
                   zod_hash_fnv1a_str, zod_hash_table_str_eq);

typedef struct zod_cvar_store {
    zod_hash_table_zod_cvar_nodes table;
} zod_cvar_store;

ZOD_EXTERN_C_BEGIN

ZOD_API zod_cvar_store *zod_cvar_store_default(void);

ZOD_API zod_cvar_result zod_cvar_store_insert(zod_cvar_store *store, zod_cvar_node *node,
                                              zod_cvar_node **existing);

ZOD_API zod_cvar_node *zod_cvar_store_find(const zod_cvar_store *store, const char *name);

ZOD_API void zod_cvar_store_each(const zod_cvar_store *store, zod_cvar_node_fn fn, void *ctx);

ZOD_API unsigned int zod_cvar_store_count(const zod_cvar_store *store);

ZOD_API void zod_cvar_store_reset(zod_cvar_store *store);

ZOD_EXTERN_C_END

#endif

#define ZOD_CVAR_NAME_MAX 63u

#ifndef ZOD_CVAR_TEXT_MAX
    #define ZOD_CVAR_TEXT_MAX (ZOD_CONFIG_FILE_DEFAULT_MAX_TEXT_LEN + 1u)
#endif

typedef enum zod_cvar_type {
    ZOD_CVAR_TYPE_INT,
    ZOD_CVAR_TYPE_BOOL,
    ZOD_CVAR_TYPE_FLOAT,
    ZOD_CVAR_TYPE_STRING,
} zod_cvar_type;

typedef struct zod_cvar zod_cvar;

typedef void (*zod_cvar_change_fn)(const zod_cvar *cvar, void *ctx);

typedef bool (*zod_cvar_guard_fn)(const zod_cvar *cvar, unsigned int src, void *ctx);

typedef void (*zod_cvar_each_fn)(zod_cvar *cvar, void *ctx);

struct zod_cvar {
    zod_cvar_node node;

    const char   *help;
    zod_cvar_type type;

    zod_atomic_u32 flags;
    zod_atomic_u32 modified;

    zod_atomic_i64 int_value;
    zod_atomic_f64 float_value;

    union {
        struct {
            i64 min;
            i64 max;
            i64 def;
        } num;
        struct {
            f64 min;
            f64 max;
            f64 def;
        } real;
        struct {
            const char  *def;
            char        *text;
            unsigned int text_cap;
        } str;
    } u;

    zod_cvar_change_fn on_change;
    void              *on_change_ctx;
};

typedef char zod_cvar_node_must_be_at_top[offsetof(zod_cvar, node) == 0 ? 1 : -1];

typedef struct zod_cvar_cfg {
    zod_mem_area *area;
} zod_cvar_cfg;

ZOD_EXTERN_C_BEGIN

ZOD_API zod_cvar_result zod_cvar_init(const zod_cvar_cfg *cfg);

ZOD_API void zod_cvar_shutdown(void);

ZOD_API zod_cvar_result zod_cvar_boot_error(const char **name);

ZOD_API void zod_cvar_guard_set(zod_cvar_guard_fn fn, void *ctx);

ZOD_API void zod_cvar_init_int(zod_cvar *cvar, const char *name, long long def, unsigned int flags,
                               long long min, long long max, const char *help);
ZOD_API void zod_cvar_init_bool(zod_cvar *cvar, const char *name, int def, unsigned int flags,
                                const char *help);
ZOD_API void zod_cvar_init_float(zod_cvar *cvar, const char *name, double def, unsigned int flags,
                                 double min, double max, const char *help);
ZOD_API void zod_cvar_init_string(zod_cvar *cvar, const char *name, const char *def,
                                  unsigned int flags, const char *help);

ZOD_API zod_cvar *zod_cvar_create_int(const char *name, long long def, unsigned int flags,
                                      long long min, long long max, const char *help);
ZOD_API zod_cvar *zod_cvar_create_bool(const char *name, int def, unsigned int flags,
                                       const char *help);
ZOD_API zod_cvar *zod_cvar_create_float(const char *name, double def, unsigned int flags,
                                        double min, double max, const char *help);
ZOD_API zod_cvar *zod_cvar_create_string(const char *name, const char *def, unsigned int flags,
                                         const char *help);

ZOD_API zod_cvar *zod_cvar_find(const char *name);

ZOD_API zod_cvar_result zod_cvar_set(zod_cvar *cvar, const char *text, unsigned int src);

ZOD_API zod_cvar_result zod_cvar_set_named(const char *name, const char *text, unsigned int src);

ZOD_API zod_cvar_result zod_cvar_reset(zod_cvar *cvar, unsigned int src);

ZOD_API void zod_cvar_flags_add(zod_cvar *cvar, unsigned int bits);

ZOD_API void zod_cvar_each(unsigned int flag_mask, zod_cvar_each_fn fn, void *ctx);

ZOD_API void zod_cvar_clear_modified(zod_cvar *cvar);

ZOD_API void zod_cvar_on_change(zod_cvar *cvar, zod_cvar_change_fn fn, void *ctx);

ZOD_EXTERN_C_END

ZOD_STATIC_INLINE long long zod_cvar_get_int(const zod_cvar *cvar) {
    return zod_atomic_i64_load_relaxed(&cvar->int_value);
}

ZOD_STATIC_INLINE int zod_cvar_get_bool(const zod_cvar *cvar) {
    return zod_atomic_i64_load_relaxed(&cvar->int_value) != 0;
}

ZOD_STATIC_INLINE double zod_cvar_get_float(const zod_cvar *cvar) {
    return zod_atomic_f64_load_relaxed(&cvar->float_value);
}

ZOD_STATIC_INLINE const char *zod_cvar_get_str(const zod_cvar *cvar) {
    return cvar->type == ZOD_CVAR_TYPE_STRING ? cvar->u.str.text : NULL;
}

ZOD_STATIC_INLINE unsigned int zod_cvar_get_flags(const zod_cvar *cvar) {
    return zod_atomic_u32_load_relaxed(&cvar->flags);
}

ZOD_STATIC_INLINE int zod_cvar_modified(const zod_cvar *cvar) {
    return zod_atomic_u32_load_relaxed(&cvar->modified) != 0;
}

#if defined(__GNUC__) || defined(__clang__)
    #define ZOD_CVAR_HAS_CTOR    1
    #define ZOD_CVAR_CTOR_(_fn_) __attribute__((constructor)) static void _fn_(void)
#else
    #define ZOD_CVAR_HAS_CTOR 0
#endif

#if ZOD_CVAR_HAS_CTOR
    #define ZOD_CVAR_DECLARE_(_var_, _init_call_)              \
        static zod_cvar _var_;                                 \
        ZOD_CVAR_CTOR_(zod_cvar_ctor_##_var_) { _init_call_; } \
        typedef char zod_cvar_decl_##_var_[1]
#else
    #define ZOD_CVAR_DECLARE_(_var_, _init_call_) \
        static zod_cvar _var_;                    \
        typedef char    zod_cvar_decl_##_var_[1]
#endif

#define ZOD_CVAR_INT(_var_, _name_, _def_, _flags_, _min_, _max_, _help_) \
    ZOD_CVAR_DECLARE_(_var_,                                              \
                      zod_cvar_init_int(&_var_, _name_, _def_, _flags_, _min_, _max_, _help_))

#define ZOD_CVAR_BOOL(_var_, _name_, _def_, _flags_, _help_) \
    ZOD_CVAR_DECLARE_(_var_, zod_cvar_init_bool(&_var_, _name_, _def_, _flags_, _help_))

#define ZOD_CVAR_FLOAT(_var_, _name_, _def_, _flags_, _min_, _max_, _help_) \
    ZOD_CVAR_DECLARE_(_var_,                                                \
                      zod_cvar_init_float(&_var_, _name_, _def_, _flags_, _min_, _max_, _help_))

#define ZOD_CVAR_STRING(_var_, _name_, _def_, _flags_, _help_) \
    ZOD_CVAR_DECLARE_(_var_, zod_cvar_init_string(&_var_, _name_, _def_, _flags_, _help_))

#endif
#ifndef ZOD_SYS_FILE_READER_H
#define ZOD_SYS_FILE_READER_H

#include <stddef.h>

ZOD_EXTERN_C_BEGIN

ZOD_API zod_file_result zod_file_read_u8(zod_file *f, u8 *out);
ZOD_API zod_file_result zod_file_read_u16(zod_file *f, u16 *out);
ZOD_API zod_file_result zod_file_read_u32(zod_file *f, u32 *out);
ZOD_API zod_file_result zod_file_read_u64(zod_file *f, u64 *out);

ZOD_API zod_file_result zod_file_read_i8(zod_file *f, i8 *out);
ZOD_API zod_file_result zod_file_read_i16(zod_file *f, i16 *out);
ZOD_API zod_file_result zod_file_read_i32(zod_file *f, i32 *out);
ZOD_API zod_file_result zod_file_read_i64(zod_file *f, i64 *out);

ZOD_API zod_file_result zod_file_read_f32(zod_file *f, float *out);
ZOD_API zod_file_result zod_file_read_f64(zod_file *f, double *out);

ZOD_API zod_file_result zod_file_read_bool(zod_file *f, bool *out);

ZOD_API zod_file_result zod_file_read_string(zod_file *f, char *buf, size_t cap, size_t len);

ZOD_EXTERN_C_END

#endif
#ifndef ZOD_SYS_FILE_WRITER_H
#define ZOD_SYS_FILE_WRITER_H

ZOD_EXTERN_C_BEGIN

ZOD_API zod_file_result zod_file_write_u8(zod_file *f, u8 value);
ZOD_API zod_file_result zod_file_write_u16(zod_file *f, u16 value);
ZOD_API zod_file_result zod_file_write_u32(zod_file *f, u32 value);
ZOD_API zod_file_result zod_file_write_u64(zod_file *f, u64 value);

ZOD_API zod_file_result zod_file_write_i8(zod_file *f, i8 value);
ZOD_API zod_file_result zod_file_write_i16(zod_file *f, i16 value);
ZOD_API zod_file_result zod_file_write_i32(zod_file *f, i32 value);
ZOD_API zod_file_result zod_file_write_i64(zod_file *f, i64 value);

ZOD_API zod_file_result zod_file_write_f32(zod_file *f, float value);
ZOD_API zod_file_result zod_file_write_f64(zod_file *f, double value);

ZOD_API zod_file_result zod_file_write_bool(zod_file *f, bool value);

ZOD_API zod_file_result zod_file_write_string(zod_file *f, const char *str, size_t max_len);

ZOD_EXTERN_C_END

#endif
#ifndef ZOD_SYS_LOG_H
#define ZOD_SYS_LOG_H

#include <stddef.h>

#ifndef ZOD_LOG_MIN_LEVEL
    #define ZOD_LOG_MIN_LEVEL ZOD_LOG_LEVEL_DEBUG
#endif

#ifndef ZOD_LOG_LINE_MAX
    #define ZOD_LOG_LINE_MAX 512u
#endif

#ifndef ZOD_LOG_MAX_SINKS
    #define ZOD_LOG_MAX_SINKS 4u
#endif

typedef enum zod_log_level {
    ZOD_LOG_LEVEL_DEBUG,
    ZOD_LOG_LEVEL_INFO,
    ZOD_LOG_LEVEL_WARN,
    ZOD_LOG_LEVEL_ERROR,
    ZOD_LOG_LEVEL_OFF,
} zod_log_level;

typedef enum zod_log_result {
    ZOD_LOG_OK = 0,
    ZOD_LOG_ERR_ARG,
    ZOD_LOG_ERR_FULL,
    ZOD_LOG_ERR_EXISTS,
    ZOD_LOG_ERR_IO,
} zod_log_result;

typedef enum zod_log_console {
    ZOD_LOG_CONSOLE_ON,
    ZOD_LOG_CONSOLE_OFF,
} zod_log_console;

typedef void (*zod_log_sink_fn)(void *ctx, zod_log_level level, const char *line, size_t len);

typedef struct zod_log_file {
    zod_file file;
} zod_log_file;

ZOD_EXTERN_C_BEGIN

ZOD_API void          zod_log_set_level(zod_log_level level);
ZOD_API zod_log_level zod_log_get_level(void);

ZOD_API const char    *zod_log_level_name(zod_log_level level);
ZOD_API zod_log_result zod_log_level_parse(const char *text, zod_log_level *out_level);

ZOD_API void zod_log_set_console(zod_log_console console);

ZOD_API zod_log_result zod_log_sink_add(zod_log_sink_fn fn, void *ctx);
ZOD_API void           zod_log_sink_remove(zod_log_sink_fn fn, void *ctx);

ZOD_API zod_log_result zod_log_file_open(zod_log_file *log_file, const char *path,
                                         zod_file_mode mode);
ZOD_API void           zod_log_file_close(zod_log_file *log_file);

ZOD_API int zod_log_enabled(zod_log_level level);

ZOD_API void zod_log_write(zod_log_level level, const char *category, const char *file, int line,
                           const char *fmt, ...) ZOD_PRINTF_FMT(5, 6);

ZOD_EXTERN_C_END

#define ZOD_LOG_AT(_level_, _category_, ...)                                     \
    do {                                                                         \
        if ((_level_) >= ZOD_LOG_MIN_LEVEL && zod_log_enabled(_level_)) {        \
            zod_log_write(_level_, _category_, __FILE__, __LINE__, __VA_ARGS__); \
        }                                                                        \
    } while (0)

#define ZOD_LOG_DEBUG(_category_, ...) ZOD_LOG_AT(ZOD_LOG_LEVEL_DEBUG, _category_, __VA_ARGS__)
#define ZOD_LOG_INFO(_category_, ...)  ZOD_LOG_AT(ZOD_LOG_LEVEL_INFO, _category_, __VA_ARGS__)
#define ZOD_LOG_WARN(_category_, ...)  ZOD_LOG_AT(ZOD_LOG_LEVEL_WARN, _category_, __VA_ARGS__)
#define ZOD_LOG_ERROR(_category_, ...) ZOD_LOG_AT(ZOD_LOG_LEVEL_ERROR, _category_, __VA_ARGS__)

#endif
#ifndef ZOD_SYS_MEM_ALL_H
#define ZOD_SYS_MEM_ALL_H

#ifndef ZOD_SYS_MEM_HOOKS_H
#define ZOD_SYS_MEM_HOOKS_H

typedef enum {
    ZOD_MEM_REFUSE_SIZE_ZERO,
    ZOD_MEM_REFUSE_SIZE_EACH,
    ZOD_MEM_REFUSE_ALLOC_FAILED,
} zod_mem_refuse_reason;

typedef struct zod_mem_hooks {
    void (*on_before_alloc)(const zod_mem_policy *policy, unsigned int size, unsigned int align,
                            zod_mem_tag tag, const char *file, int line);
    void (*on_alloc)(const zod_mem_policy *policy, void *ptr, unsigned int size, unsigned int align,
                     zod_mem_tag tag, const char *file, int line);
    void (*on_after_alloc)(const zod_mem_policy *policy, void *ptr, unsigned int size,
                           zod_mem_tag tag, const char *file, int line);

    void (*on_before_realloc)(const zod_mem_policy *policy, void *ptr, unsigned int size,
                              zod_mem_tag tag, const char *file, int line);
    void (*on_realloc)(const zod_mem_policy *policy, void *old_ptr, void *new_ptr,
                       unsigned int old_size, unsigned int new_size, zod_mem_tag tag,
                       const char *file, int line);

    void (*on_after_realloc)(const zod_mem_policy *policy, void *ptr, unsigned int size,
                             zod_mem_tag tag, const char *file, int line);

    void (*on_before_free)(const zod_mem_policy *policy, void *ptr, unsigned int size,
                           const char *file, int line);
    void (*on_free)(const zod_mem_policy *policy, void *ptr, unsigned int size, const char *file,
                    int line);
    void (*on_after_free)(const zod_mem_policy *policy, void *ptr, unsigned int size,
                          const char *file, int line);

    void (*on_refuse)(const zod_mem_policy *policy, zod_mem_refuse_reason reason, unsigned int size,
                      const char *file, int line);

    void (*on_area_create)(const zod_mem_policy *policy, void *data, unsigned int capacity);
    void (*on_area_reset)(const zod_mem_policy *policy, unsigned int used, unsigned int capacity);
    void (*on_area_destroy)(const zod_mem_policy *policy, unsigned int used, unsigned int capacity);
} zod_mem_hooks;

#ifndef ZOD_MEM_HOOK_MAX_SINK
    #define ZOD_MEM_HOOK_MAX_SINK 3
#endif

#if ZOD_MEM_HOOKS
ZOD_EXTERN_C_BEGIN

ZOD_API bool zod_mem_hooks_add(const zod_mem_hooks *hooks);

ZOD_API void zod_mem_hooks_remove(const zod_mem_hooks *hooks);

ZOD_EXTERN_C_END
#else
ZOD_STATIC_INLINE bool zod_mem_hooks_add(const zod_mem_hooks *hooks) {
    (void)hooks;

    return true;
}
ZOD_STATIC_INLINE void zod_mem_hooks_remove(const zod_mem_hooks *hooks) { (void)hooks; }
#endif

#endif
#ifndef ZOD_SYS_MEM_PASSTHROUGH_H
#define ZOD_SYS_MEM_PASSTHROUGH_H

ZOD_EXTERN_C_BEGIN

ZOD_API void *zod_mem_pt_alloc_slow(unsigned int size, unsigned int align);
ZOD_API void *zod_mem_pt_realloc_slow(void *ptr, unsigned int old_size, unsigned int new_size,
                                      unsigned int align);
ZOD_API void  zod_mem_pt_free_slow(void *ptr);

ZOD_EXTERN_C_END

#if defined(_WIN32)
    #define ZOD_PT_NEEDS_SLOW(align) 1
#else
    #define ZOD_PT_NEEDS_SLOW(align) ((align) > ZOD_DEFAULT_ALIGN)
#endif

ZOD_STATIC_INLINE void *zod_mem_pt_alloc(unsigned int size, unsigned int align) {
    if (ZOD_PT_NEEDS_SLOW(align)) {
        return zod_mem_pt_alloc_slow(size, align);
    }

    return malloc(size);
}

ZOD_STATIC_INLINE void *zod_mem_pt_realloc(void *ptr, unsigned int old_size, unsigned int new_size,
                                           unsigned int align) {
    if (ZOD_PT_NEEDS_SLOW(align)) {
        return zod_mem_pt_realloc_slow(ptr, old_size, new_size, align);
    }

    return realloc(ptr, new_size);
}

ZOD_STATIC_INLINE void zod_mem_pt_free(void *ptr) {
#if defined(_WIN32)
    zod_mem_pt_free_slow(ptr);
#else
    free(ptr);
#endif
}

#endif

#endif
#ifndef ZOD_SYS_MEM_LINKED_AREA_H
#define ZOD_SYS_MEM_LINKED_AREA_H

#ifndef ZOD_MEM_LINKED_AREA_MAX_CHUNKS
    #define ZOD_MEM_LINKED_AREA_MAX_CHUNKS 256u
#endif

ZOD_EXTERN_C_BEGIN

typedef struct zod_mem_chunk zod_mem_chunk;

typedef struct zod_mem_linked_area {
    zod_mem_policy policy;
    unsigned int   chunk_size;
    unsigned int   max_total;
    unsigned int   total;
    unsigned int   chunks;
    zod_mem_chunk *first;
    zod_mem_chunk *current;
    zod_mem_chunk *last_chunk;
    unsigned char *last;
} zod_mem_linked_area;

typedef char
    zod_mem_linked_area_policy_must_be_at_top[offsetof(zod_mem_linked_area, policy) == 0 ? 1 : -1];

ZOD_API zod_mem_linked_area *zod_mem_linked_area_create(unsigned int chunk_size,
                                                        unsigned int max_total);
ZOD_API void                 zod_mem_linked_area_destroy(zod_mem_linked_area *area);
ZOD_API void                 zod_mem_linked_area_reset(zod_mem_linked_area *area);

ZOD_EXTERN_C_END

#define zod_linked_area_alloc(area, size) zod_mem_alloc(&(area)->policy, size, ZOD_MEM_TAG_AREA)
#define zod_linked_area_alloc_aligned(area, size, align) \
    zod_mem_alloc_aligned(&(area)->policy, size, align, ZOD_MEM_TAG_AREA)
#define zod_linked_area_realloc(area, ptr, old_size, new_size) \
    zod_mem_realloc(&(area)->policy, ptr, old_size, new_size, ZOD_MEM_TAG_AREA)
#define zod_linked_area_free(area, ptr) zod_mem_free(&(area)->policy, ptr)

#endif
#ifndef ZOD_SYS_NET_PRESET_H
#define ZOD_SYS_NET_PRESET_H

#include <string.h>

#ifndef ZOD_NET_BACKLOG_DEFAULT
    #define ZOD_NET_BACKLOG_DEFAULT 8
#endif
#ifndef ZOD_NET_UDP_MTU_PAYLOAD
    #define ZOD_NET_UDP_MTU_PAYLOAD 1400
#endif
#ifndef ZOD_NET_BUFFER_LIVE_BYTES
    #define ZOD_NET_BUFFER_LIVE_BYTES (64u * 1024u)
#endif
#ifndef ZOD_NET_BUFFER_BULK_BYTES
    #define ZOD_NET_BUFFER_BULK_BYTES (1024u * 1024u)
#endif
#ifndef ZOD_NET_POLL_NS
    #define ZOD_NET_POLL_NS (50ULL * 1000ULL * 1000ULL)
#endif
#ifndef ZOD_NET_WAIT_NS
    #define ZOD_NET_WAIT_NS (1000ULL * 1000ULL * 1000ULL)
#endif
#ifndef ZOD_NET_CONNECT_NS
    #define ZOD_NET_CONNECT_NS (3000ULL * 1000ULL * 1000ULL)
#endif
#ifndef ZOD_NET_KEEPALIVE_NS
    #define ZOD_NET_KEEPALIVE_NS (30ULL * 1000ULL * 1000ULL * 1000ULL)
#endif

ZOD_INLINE zod_net_policy zod_net_policy_tcp_live(void) {
    zod_net_policy policy;

    memset(&policy, 0, sizeof(policy));
    policy.type                            = ZOD_NET_TCP;
    policy.send_buffer_bytes               = ZOD_NET_BUFFER_LIVE_BYTES;
    policy.protocol.tcp.overflow           = ZOD_NET_SEND_PARTIAL;
    policy.protocol.tcp.connect_timeout_ns = ZOD_NET_CONNECT_NS;
    policy.protocol.tcp.keepalive_idle_ns  = ZOD_NET_KEEPALIVE_NS;
    policy.protocol.tcp.nodelay            = 1;
    return policy;
}

ZOD_INLINE zod_net_policy zod_net_policy_tcp_bulk(void) {
    zod_net_policy policy;

    memset(&policy, 0, sizeof(policy));
    policy.type                            = ZOD_NET_TCP;
    policy.recv_timeout_ns                 = ZOD_NET_WAIT_NS;
    policy.recv_buffer_bytes               = ZOD_NET_BUFFER_BULK_BYTES;
    policy.send_buffer_bytes               = ZOD_NET_BUFFER_BULK_BYTES;
    policy.protocol.tcp.overflow           = ZOD_NET_SEND_WAIT;
    policy.protocol.tcp.connect_timeout_ns = ZOD_NET_CONNECT_NS;
    policy.protocol.tcp.send_timeout_ns    = ZOD_NET_WAIT_NS;
    return policy;
}

ZOD_INLINE zod_net_policy zod_net_policy_tcp_viewer(void) {
    zod_net_policy policy;

    memset(&policy, 0, sizeof(policy));
    policy.type                            = ZOD_NET_TCP;
    policy.recv_timeout_ns                 = ZOD_NET_POLL_NS;
    policy.recv_buffer_bytes               = ZOD_NET_BUFFER_BULK_BYTES;
    policy.protocol.tcp.overflow           = ZOD_NET_SEND_PARTIAL;
    policy.protocol.tcp.connect_timeout_ns = ZOD_NET_CONNECT_NS;
    policy.protocol.tcp.nodelay            = 1;
    return policy;
}

ZOD_INLINE zod_net_policy zod_net_policy_tcp_server(void) {
    zod_net_policy policy;

    memset(&policy, 0, sizeof(policy));
    policy.type                           = ZOD_NET_TCP;
    policy.recv_timeout_ns                = ZOD_NET_POLL_NS;
    policy.send_buffer_bytes              = ZOD_NET_BUFFER_LIVE_BYTES;
    policy.protocol.tcp.overflow          = ZOD_NET_SEND_PARTIAL;
    policy.protocol.tcp.keepalive_idle_ns = ZOD_NET_KEEPALIVE_NS;
    policy.protocol.tcp.nodelay           = 1;
    policy.protocol.tcp.backlog           = ZOD_NET_BACKLOG_DEFAULT;
    return policy;
}

ZOD_INLINE zod_net_policy zod_net_policy_udp_live(void) {
    zod_net_policy policy;

    memset(&policy, 0, sizeof(policy));
    policy.type                     = ZOD_NET_UDP;
    policy.recv_buffer_bytes        = ZOD_NET_BUFFER_BULK_BYTES;
    policy.send_buffer_bytes        = ZOD_NET_BUFFER_LIVE_BYTES;
    policy.protocol.udp.max_payload = ZOD_NET_UDP_MTU_PAYLOAD;
    return policy;
}

ZOD_INLINE zod_net_policy zod_net_policy_udp_poll(void) {
    zod_net_policy policy;

    memset(&policy, 0, sizeof(policy));
    policy.type                     = ZOD_NET_UDP;
    policy.recv_timeout_ns          = ZOD_NET_POLL_NS;
    policy.protocol.udp.max_payload = ZOD_NET_UDP_MTU_PAYLOAD;
    return policy;
}

ZOD_INLINE zod_net_policy zod_net_policy_udp_broadcast(void) {
    zod_net_policy policy;

    memset(&policy, 0, sizeof(policy));
    policy.type                     = ZOD_NET_UDP;
    policy.recv_timeout_ns          = ZOD_NET_POLL_NS;
    policy.protocol.udp.broadcast   = 1;
    policy.protocol.udp.max_payload = ZOD_NET_UDP_MTU_PAYLOAD;
    return policy;
}

#endif
#ifndef ZOD_SYS_H
#define ZOD_SYS_H

#ifndef ZOD_SYS_TIME_H
#define ZOD_SYS_TIME_H

#define ZOD_NS_PER_US           1000ull
#define ZOD_NS_PER_MS           1000000ull
#define ZOD_NS_PER_SEC          1000000000ull
#define ZOD_TIME_NS_MAX         (~0ull)

#define ZOD_TIME_US(us)         ((zod_time_ns)(us) * ZOD_NS_PER_US)
#define ZOD_TIME_MS(ms)         ((zod_time_ns)(ms) * ZOD_NS_PER_MS)
#define ZOD_TIME_SEC(sec)       ((zod_time_ns)(sec) * ZOD_NS_PER_SEC)

#define ZOD_TIME_NS_PER_SEC_F64 1000000000.0
#define ZOD_TIME_NS_LIMIT_F64   18446744073709551616.0
#define ZOD_TIME_ROUND_HALF     0.5

typedef unsigned long long zod_time_ns;

ZOD_EXTERN_C_BEGIN

ZOD_API zod_time_ns zod_time_ticks_ns(void);
ZOD_API zod_time_ns zod_time_utc_ns(void);

ZOD_EXTERN_C_END

ZOD_STATIC_INLINE zod_time_ns zod_time_now_ns(void) { return zod_time_utc_ns(); }

ZOD_STATIC_INLINE zod_time_ns zod_time_scale_up(zod_time_ns value, zod_time_ns ns_per_unit) {
    if (value > ZOD_TIME_NS_MAX / ns_per_unit) {
        return ZOD_TIME_NS_MAX;
    }
    return value * ns_per_unit;
}

ZOD_STATIC_INLINE zod_time_ns zod_time_us_to_ns(zod_time_ns us) {
    return zod_time_scale_up(us, ZOD_NS_PER_US);
}

ZOD_STATIC_INLINE zod_time_ns zod_time_ms_to_ns(zod_time_ns ms) {
    return zod_time_scale_up(ms, ZOD_NS_PER_MS);
}

ZOD_STATIC_INLINE zod_time_ns zod_time_sec_to_ns(zod_time_ns sec) {
    return zod_time_scale_up(sec, ZOD_NS_PER_SEC);
}

ZOD_STATIC_INLINE zod_time_ns zod_time_ns_to_us(zod_time_ns ns) { return ns / ZOD_NS_PER_US; }

ZOD_STATIC_INLINE zod_time_ns zod_time_ns_to_ms(zod_time_ns ns) { return ns / ZOD_NS_PER_MS; }

ZOD_STATIC_INLINE zod_time_ns zod_time_ns_to_sec(zod_time_ns ns) { return ns / ZOD_NS_PER_SEC; }

ZOD_STATIC_INLINE double zod_time_ns_to_sec_f64(zod_time_ns ns) {
    return (double)ns / ZOD_TIME_NS_PER_SEC_F64;
}

ZOD_STATIC_INLINE zod_time_ns zod_time_sec_f64_to_ns(double sec) {
    double ns;

    if (!(sec > 0.0)) {
        return 0;
    }

    ns = sec * ZOD_TIME_NS_PER_SEC_F64;
    if (ns >= ZOD_TIME_NS_LIMIT_F64) {
        return ZOD_TIME_NS_MAX;
    }
    return (zod_time_ns)(ns + ZOD_TIME_ROUND_HALF);
}

#endif

#endif
