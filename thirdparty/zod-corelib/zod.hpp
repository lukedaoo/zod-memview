#include "zod.h"

#ifndef ZOD_CPP_SYS_MEMTRACK_STREAM_HPP
#define ZOD_CPP_SYS_MEMTRACK_STREAM_HPP

#include <stddef.h>

#ifndef ZOD_CPP_SYS_BYTES_HPP
#define ZOD_CPP_SYS_BYTES_HPP

#include <stddef.h>

namespace zod {
namespace io {

class BytesWriter {
private:
    zod_bytes_writer m_writer;
public:
    BytesWriter(void *buffer, size_t cap) ZOD_NOEXCEPT
        : m_writer(zod_bytes_writer_of(buffer, cap)) {}

    BytesWriter &put(u64 value, size_t size) ZOD_NOEXCEPT {
        ::zod_bytes_put(&this->m_writer, value, size);

        return *this;
    }

    BytesWriter &put_u8(u8 value) ZOD_NOEXCEPT {
        ::zod_bytes_put_u8(&this->m_writer, value);

        return *this;
    }

    BytesWriter &put_u16(u16 value) ZOD_NOEXCEPT {
        ::zod_bytes_put_u16(&this->m_writer, value);

        return *this;
    }

    BytesWriter &put_u32(u32 value) ZOD_NOEXCEPT {
        ::zod_bytes_put_u32(&this->m_writer, value);

        return *this;
    }

    BytesWriter &put_u64(u64 value) ZOD_NOEXCEPT {
        ::zod_bytes_put_u64(&this->m_writer, value);

        return *this;
    }

    BytesWriter &put_bytes(const void *src, size_t len) ZOD_NOEXCEPT {
        ::zod_bytes_put_bytes(&this->m_writer, src, len);

        return *this;
    }

    size_t               len() const ZOD_NOEXCEPT { return this->m_writer.len; }
    size_t               cap() const ZOD_NOEXCEPT { return this->m_writer.cap; }
    bool                 overflow() const ZOD_NOEXCEPT { return this->m_writer.overflow != 0; }
    const unsigned char *data() const ZOD_NOEXCEPT { return this->m_writer.p; }

    zod_bytes_writer       &c_ref() ZOD_NOEXCEPT { return this->m_writer; }
    const zod_bytes_writer &c_ref() const ZOD_NOEXCEPT { return this->m_writer; }
};

class BytesReader {
private:
    zod_bytes_reader m_reader;
public:
    BytesReader(const void *buffer, size_t len) ZOD_NOEXCEPT
        : m_reader(zod_bytes_reader_of(buffer, len)) {}

    u64 get(size_t size) ZOD_NOEXCEPT { return ::zod_bytes_get(&this->m_reader, size); }
    u8  get_u8() ZOD_NOEXCEPT { return ::zod_bytes_get_u8(&this->m_reader); }
    u16 get_u16() ZOD_NOEXCEPT { return ::zod_bytes_get_u16(&this->m_reader); }
    u32 get_u32() ZOD_NOEXCEPT { return ::zod_bytes_get_u32(&this->m_reader); }
    u64 get_u64() ZOD_NOEXCEPT { return ::zod_bytes_get_u64(&this->m_reader); }

    void get_bytes(void *dst, size_t len) ZOD_NOEXCEPT {
        ::zod_bytes_get_bytes(&this->m_reader, dst, len);
    }

    size_t pos() const ZOD_NOEXCEPT { return this->m_reader.pos; }
    size_t len() const ZOD_NOEXCEPT { return this->m_reader.len; }
    size_t remaining() const ZOD_NOEXCEPT { return this->m_reader.len - this->m_reader.pos; }
    bool   underflow() const ZOD_NOEXCEPT { return this->m_reader.underflow != 0; }

    zod_bytes_reader       &c_ref() ZOD_NOEXCEPT { return this->m_reader; }
    const zod_bytes_reader &c_ref() const ZOD_NOEXCEPT { return this->m_reader; }
};

}
}

#endif
#ifndef ZOD_CPP_SYS_FILE_HPP
#define ZOD_CPP_SYS_FILE_HPP

#include <stddef.h>

namespace zod {
namespace io {

enum class FileMode {
    Read   = ZOD_FILE_READ,
    Write  = ZOD_FILE_WRITE,
    Append = ZOD_FILE_APPEND,
};

enum class FileResult {
    OK       = ZOD_FILE_OK,
    ErrArg   = ZOD_FILE_ERR_ARG,
    ErrState = ZOD_FILE_ERR_STATE,
    ErrOpen  = ZOD_FILE_ERR_OPEN,
    ErrIo    = ZOD_FILE_ERR_IO,
    Eof      = ZOD_FILE_EOF,
};

class File {
private:
    zod_file m_file;
    bool     m_open;

    static FileResult wrap(zod_file_result result) ZOD_NOEXCEPT {
        return static_cast<FileResult>(result);
    }

    void take(File &other) ZOD_NOEXCEPT {
        this->m_file = other.m_file;
        this->m_open = other.m_open;

        other.m_file = zod_file();
        other.m_open = false;
    }
public:
    File() ZOD_NOEXCEPT : m_file(), m_open(false) {}

    ~File() ZOD_NOEXCEPT { this->close(); }

    File(const File &)            = delete;
    File &operator=(const File &) = delete;

    File(File &&other) ZOD_NOEXCEPT : m_file(), m_open(false) { this->take(other); }

    File &operator=(File &&other) ZOD_NOEXCEPT {
        if (this == &other) {
            return *this;
        }

        this->close();
        this->take(other);

        return *this;
    }

    FileResult open(const char *path, FileMode mode) ZOD_NOEXCEPT {
        FileResult result =
            wrap(::zod_file_open(&this->m_file, path, static_cast<zod_file_mode>(mode)));
        this->m_open = this->m_open || result == FileResult::OK;

        return result;
    }

    bool is_open() const ZOD_NOEXCEPT { return this->m_open; }

    FileResult read(void *buf, size_t len, size_t *out_read = 0) ZOD_NOEXCEPT {
        return wrap(::zod_file_read(&this->m_file, buf, len, out_read));
    }

    FileResult write(const void *buf, size_t len) ZOD_NOEXCEPT {
        return wrap(::zod_file_write(&this->m_file, buf, len));
    }

    FileResult flush() ZOD_NOEXCEPT { return wrap(::zod_file_flush(&this->m_file)); }

    FileResult seek(unsigned long long offset) ZOD_NOEXCEPT {
        return wrap(::zod_file_seek(&this->m_file, offset));
    }

    FileResult size(unsigned long long *out_size) ZOD_NOEXCEPT {
        return wrap(::zod_file_size(&this->m_file, out_size));
    }

    FileResult write_u8(u8 value) ZOD_NOEXCEPT {
        return wrap(::zod_file_write_u8(&this->m_file, value));
    }

    FileResult write_u16(u16 value) ZOD_NOEXCEPT {
        return wrap(::zod_file_write_u16(&this->m_file, value));
    }

    FileResult write_u32(u32 value) ZOD_NOEXCEPT {
        return wrap(::zod_file_write_u32(&this->m_file, value));
    }

    FileResult write_u64(u64 value) ZOD_NOEXCEPT {
        return wrap(::zod_file_write_u64(&this->m_file, value));
    }

    FileResult write_i8(i8 value) ZOD_NOEXCEPT {
        return wrap(::zod_file_write_i8(&this->m_file, value));
    }

    FileResult write_i16(i16 value) ZOD_NOEXCEPT {
        return wrap(::zod_file_write_i16(&this->m_file, value));
    }

    FileResult write_i32(i32 value) ZOD_NOEXCEPT {
        return wrap(::zod_file_write_i32(&this->m_file, value));
    }

    FileResult write_i64(i64 value) ZOD_NOEXCEPT {
        return wrap(::zod_file_write_i64(&this->m_file, value));
    }

    FileResult write_f32(float value) ZOD_NOEXCEPT {
        return wrap(::zod_file_write_f32(&this->m_file, value));
    }

    FileResult write_f64(double value) ZOD_NOEXCEPT {
        return wrap(::zod_file_write_f64(&this->m_file, value));
    }

    FileResult write_bool(bool value) ZOD_NOEXCEPT {
        return wrap(::zod_file_write_bool(&this->m_file, value));
    }

    FileResult write_string(const char *str, size_t max_len) ZOD_NOEXCEPT {
        return wrap(::zod_file_write_string(&this->m_file, str, max_len));
    }

    FileResult read_u8(u8 *out) ZOD_NOEXCEPT {
        return wrap(::zod_file_read_u8(&this->m_file, out));
    }

    FileResult read_u16(u16 *out) ZOD_NOEXCEPT {
        return wrap(::zod_file_read_u16(&this->m_file, out));
    }

    FileResult read_u32(u32 *out) ZOD_NOEXCEPT {
        return wrap(::zod_file_read_u32(&this->m_file, out));
    }

    FileResult read_u64(u64 *out) ZOD_NOEXCEPT {
        return wrap(::zod_file_read_u64(&this->m_file, out));
    }

    FileResult read_i8(i8 *out) ZOD_NOEXCEPT {
        return wrap(::zod_file_read_i8(&this->m_file, out));
    }

    FileResult read_i16(i16 *out) ZOD_NOEXCEPT {
        return wrap(::zod_file_read_i16(&this->m_file, out));
    }

    FileResult read_i32(i32 *out) ZOD_NOEXCEPT {
        return wrap(::zod_file_read_i32(&this->m_file, out));
    }

    FileResult read_i64(i64 *out) ZOD_NOEXCEPT {
        return wrap(::zod_file_read_i64(&this->m_file, out));
    }

    FileResult read_f32(float *out) ZOD_NOEXCEPT {
        return wrap(::zod_file_read_f32(&this->m_file, out));
    }

    FileResult read_f64(double *out) ZOD_NOEXCEPT {
        return wrap(::zod_file_read_f64(&this->m_file, out));
    }

    FileResult read_bool(bool *out) ZOD_NOEXCEPT {
        return wrap(::zod_file_read_bool(&this->m_file, out));
    }

    FileResult read_string(char *buf, size_t cap, size_t len) ZOD_NOEXCEPT {
        return wrap(::zod_file_read_string(&this->m_file, buf, cap, len));
    }

    zod_file       &c_ref() ZOD_NOEXCEPT { return this->m_file; }
    const zod_file &c_ref() const ZOD_NOEXCEPT { return this->m_file; }

    void close() ZOD_NOEXCEPT {
        ::zod_file_close(&this->m_file);
        this->m_open = false;
    }
};

}
}

#endif
#ifndef ZOD_CPP_SYS_NET_HPP
#define ZOD_CPP_SYS_NET_HPP

#include <stddef.h>

namespace zod {
namespace net {

enum class Result {
    OK         = ZOD_NET_OK,
    ErrArg     = ZOD_NET_ERR_ARG,
    ErrState   = ZOD_NET_ERR_STATE,
    ErrAddress = ZOD_NET_ERR_ADDRESS,
    ErrConnect = ZOD_NET_ERR_CONNECT,
    ErrBind    = ZOD_NET_ERR_BIND,
    ErrIo      = ZOD_NET_ERR_IO,
    ErrTrunc   = ZOD_NET_ERR_TRUNC,
    Again      = ZOD_NET_AGAIN,
    Closed     = ZOD_NET_CLOSED,
};

enum class Protocol {
    Tcp = ZOD_NET_TCP,
    Udp = ZOD_NET_UDP,
};

enum class Overflow {
    SendPartial = ZOD_NET_SEND_PARTIAL,
    SendWait    = ZOD_NET_SEND_WAIT,
};

static inline Result wrap(zod_net_result result) ZOD_NOEXCEPT {
    return static_cast<Result>(result);
}

class Policy {
private:
    zod_net_policy m_policy;

    explicit Policy(const zod_net_policy &policy) ZOD_NOEXCEPT : m_policy(policy) {}
public:
    static Policy tcp_live() ZOD_NOEXCEPT { return Policy(zod_net_policy_tcp_live()); }
    static Policy tcp_bulk() ZOD_NOEXCEPT { return Policy(zod_net_policy_tcp_bulk()); }
    static Policy tcp_viewer() ZOD_NOEXCEPT { return Policy(zod_net_policy_tcp_viewer()); }
    static Policy tcp_server() ZOD_NOEXCEPT { return Policy(zod_net_policy_tcp_server()); }
    static Policy udp_live() ZOD_NOEXCEPT { return Policy(zod_net_policy_udp_live()); }
    static Policy udp_poll() ZOD_NOEXCEPT { return Policy(zod_net_policy_udp_poll()); }
    static Policy udp_broadcast() ZOD_NOEXCEPT { return Policy(zod_net_policy_udp_broadcast()); }

    Protocol protocol() const ZOD_NOEXCEPT { return static_cast<Protocol>(this->m_policy.type); }

    Policy &recv_timeout_ns(unsigned long long value) ZOD_NOEXCEPT {
        this->m_policy.recv_timeout_ns = value;
        return *this;
    }

    Policy &recv_buffer_bytes(unsigned int value) ZOD_NOEXCEPT {
        this->m_policy.recv_buffer_bytes = value;
        return *this;
    }

    Policy &send_buffer_bytes(unsigned int value) ZOD_NOEXCEPT {
        this->m_policy.send_buffer_bytes = value;
        return *this;
    }

    Policy &overflow(Overflow value) ZOD_NOEXCEPT {
        strict_assert(this->m_policy.type == ZOD_NET_TCP);
        this->m_policy.protocol.tcp.overflow = static_cast<zod_net_overflow>(value);
        return *this;
    }

    Policy &connect_timeout_ns(unsigned long long value) ZOD_NOEXCEPT {
        strict_assert(this->m_policy.type == ZOD_NET_TCP);
        this->m_policy.protocol.tcp.connect_timeout_ns = value;
        return *this;
    }

    Policy &send_timeout_ns(unsigned long long value) ZOD_NOEXCEPT {
        strict_assert(this->m_policy.type == ZOD_NET_TCP);
        this->m_policy.protocol.tcp.send_timeout_ns = value;
        return *this;
    }

    Policy &keepalive_idle_ns(unsigned long long value) ZOD_NOEXCEPT {
        strict_assert(this->m_policy.type == ZOD_NET_TCP);
        this->m_policy.protocol.tcp.keepalive_idle_ns = value;
        return *this;
    }

    Policy &nodelay(bool value) ZOD_NOEXCEPT {
        strict_assert(this->m_policy.type == ZOD_NET_TCP);
        this->m_policy.protocol.tcp.nodelay = value ? 1u : 0u;
        return *this;
    }

    Policy &backlog(unsigned int value) ZOD_NOEXCEPT {
        strict_assert(this->m_policy.type == ZOD_NET_TCP);
        this->m_policy.protocol.tcp.backlog = value;
        return *this;
    }

    Policy &broadcast(bool value) ZOD_NOEXCEPT {
        strict_assert(this->m_policy.type == ZOD_NET_UDP);
        this->m_policy.protocol.udp.broadcast = value ? 1u : 0u;
        return *this;
    }

    Policy &max_payload(unsigned int value) ZOD_NOEXCEPT {
        strict_assert(this->m_policy.type == ZOD_NET_UDP);
        this->m_policy.protocol.udp.max_payload = value;
        return *this;
    }

    const zod_net_policy &c_ref() const ZOD_NOEXCEPT { return this->m_policy; }
};

enum class State {
    Closed     = ZOD_NET_STATE_CLOSED,
    Connecting = ZOD_NET_STATE_CONNECTING,
    Open       = ZOD_NET_STATE_OPEN,
};

class Address {
private:
    zod_net_address m_address;
public:
    Address() ZOD_NOEXCEPT : m_address() {}

    Result make(const char *host, unsigned short port) ZOD_NOEXCEPT {
        return wrap(::zod_net_address_make(&this->m_address, host, port));
    }

    zod_net_address       &c_ref() ZOD_NOEXCEPT { return this->m_address; }
    const zod_net_address &c_ref() const ZOD_NOEXCEPT { return this->m_address; }
};

namespace detail {

class Handle {
protected:
    zod_net_socket m_socket;
    bool           m_open;

    Handle() ZOD_NOEXCEPT : m_socket(), m_open(false) {}

    ~Handle() ZOD_NOEXCEPT { this->close(); }

    Handle(const Handle &)            = delete;
    Handle &operator=(const Handle &) = delete;

    void take(Handle &other) ZOD_NOEXCEPT {
        this->m_socket = other.m_socket;
        this->m_open   = other.m_open;

        other.m_socket = zod_net_socket();
        other.m_open   = false;
    }

    void mark(Result result) ZOD_NOEXCEPT { this->m_open = this->m_open || result == Result::OK; }

    void move_from(Handle &other) ZOD_NOEXCEPT {
        if (this == &other) {
            return;
        }

        this->close();
        this->take(other);
    }
public:
    bool is_open() const ZOD_NOEXCEPT { return this->m_open; }

    State state() const ZOD_NOEXCEPT {
        return static_cast<State>(::zod_net_state_of(&this->m_socket));
    }

    void close() ZOD_NOEXCEPT {
        ::zod_net_close(&this->m_socket);
        this->m_open = false;
    }

    zod_net_socket       &c_ref() ZOD_NOEXCEPT { return this->m_socket; }
    const zod_net_socket &c_ref() const ZOD_NOEXCEPT { return this->m_socket; }
};

}

class TcpListener;

class TcpStream : public detail::Handle {
    friend class TcpListener;
public:
    TcpStream() ZOD_NOEXCEPT {}

    TcpStream(TcpStream &&other) ZOD_NOEXCEPT { this->take(other); }

    TcpStream &operator=(TcpStream &&other) ZOD_NOEXCEPT {
        this->move_from(other);
        return *this;
    }

    Result connect(const Policy &policy, const char *host, unsigned short port) ZOD_NOEXCEPT {
        Result result = wrap(::zod_net_connect(&this->m_socket, &policy.c_ref(), host, port));

        this->mark(result);
        return result;
    }

    Result connect_begin(const Policy &policy, const Address &address) ZOD_NOEXCEPT {
        Result result =
            wrap(::zod_net_connect_begin(&this->m_socket, &policy.c_ref(), &address.c_ref()));

        this->m_open = this->m_open || result == Result::OK || result == Result::Again;
        return result;
    }

    Result connect_poll() ZOD_NOEXCEPT {
        Result result = wrap(::zod_net_connect_poll(&this->m_socket));

        this->m_open  = this->m_open && result != Result::ErrConnect && result != Result::ErrState;
        return result;
    }

    Result send(const void *buffer, size_t length, size_t *out_count = 0) ZOD_NOEXCEPT {
        return wrap(::zod_net_send(&this->m_socket, buffer, length, out_count));
    }

    Result recv(void *buffer, size_t capacity, size_t *out_count = 0) ZOD_NOEXCEPT {
        return wrap(::zod_net_recv(&this->m_socket, buffer, capacity, out_count));
    }
};

class TcpListener : public detail::Handle {
public:
    TcpListener() ZOD_NOEXCEPT {}

    TcpListener(TcpListener &&other) ZOD_NOEXCEPT { this->take(other); }

    TcpListener &operator=(TcpListener &&other) ZOD_NOEXCEPT {
        this->move_from(other);
        return *this;
    }

    Result listen(const Policy &policy, unsigned short port) ZOD_NOEXCEPT {
        Result result = wrap(::zod_net_listen(&this->m_socket, &policy.c_ref(), port));

        this->mark(result);
        return result;
    }

    Result port(unsigned short *out_port) const ZOD_NOEXCEPT {
        return wrap(::zod_net_port(&this->m_socket, out_port));
    }

    Result accept(TcpStream *out_client, unsigned long long timeout_ns) ZOD_NOEXCEPT {
        Result result;

        if (out_client == 0) {
            return Result::ErrArg;
        }

        out_client->close();
        result = wrap(::zod_net_accept(&this->m_socket, &out_client->m_socket, timeout_ns));
        out_client->mark(result);

        return result;
    }
};

class UdpSocket : public detail::Handle {
public:
    UdpSocket() ZOD_NOEXCEPT {}

    UdpSocket(UdpSocket &&other) ZOD_NOEXCEPT { this->take(other); }

    UdpSocket &operator=(UdpSocket &&other) ZOD_NOEXCEPT {
        this->move_from(other);
        return *this;
    }

    Result open(const Policy &policy, unsigned short port) ZOD_NOEXCEPT {
        Result result = wrap(::zod_net_udp_open(&this->m_socket, &policy.c_ref(), port));

        this->mark(result);
        return result;
    }

    Result port(unsigned short *out_port) const ZOD_NOEXCEPT {
        return wrap(::zod_net_port(&this->m_socket, out_port));
    }

    Result send_to(const Address &to, const void *buffer, size_t length) ZOD_NOEXCEPT {
        return wrap(::zod_net_sendto(&this->m_socket, &to.c_ref(), buffer, length));
    }

    Result recv_from(void *buffer, size_t capacity, size_t *out_count = 0,
                     Address *out_from = 0) ZOD_NOEXCEPT {
        return wrap(::zod_net_recvfrom(&this->m_socket, buffer, capacity, out_count,
                                       out_from == 0 ? 0 : &out_from->c_ref()));
    }
};

}
}

#endif

namespace zod {
namespace memtrack {

enum class MemTrackResult {
    Ok        = ZOD_MEMTRACK_OK,
    Again     = ZOD_MEMTRACK_AGAIN,
    End       = ZOD_MEMTRACK_END,
    ErrState  = ZOD_MEMTRACK_ERR_STATE,
    ErrMode   = ZOD_MEMTRACK_ERR_MODE,
    ErrSys    = ZOD_MEMTRACK_ERR_SYS,
    ErrTrunc  = ZOD_MEMTRACK_ERR_TRUNC,
    ErrFormat = ZOD_MEMTRACK_ERR_FORMAT,
    ErrIo     = ZOD_MEMTRACK_ERR_IO,
    ErrArg    = ZOD_MEMTRACK_ERR_ARG,
    ErrSink   = ZOD_MEMTRACK_ERR_SINK,
    ErrSpace  = ZOD_MEMTRACK_ERR_SPACE
};

enum class MemTrackMsgType {
    Hello    = ZOD_MEMTRACK_MSG_HELLO,
    FileName = ZOD_MEMTRACK_MSG_FILE_NAME,
    Tag      = ZOD_MEMTRACK_MSG_TAG,
    Thread   = ZOD_MEMTRACK_MSG_THREAD,
    Event    = ZOD_MEMTRACK_MSG_EVENT,
    Drop     = ZOD_MEMTRACK_MSG_DROP
};

enum class Overflow {
    Drop  = ZOD_MEMTRACK_OVERFLOW_DROP,
    Block = ZOD_MEMTRACK_OVERFLOW_BLOCK,
    Fail  = ZOD_MEMTRACK_OVERFLOW_FAIL
};

enum class EventFormat { Wide = ZOD_MEMTRACK_FORMAT_WIDE, Packed = ZOD_MEMTRACK_FORMAT_PACKED };

namespace internal_base {

inline MemTrackResult wrap(zod_memtrack_result result) ZOD_NOEXCEPT {
    return static_cast<MemTrackResult>(result);
}

}

template <size_t _size_>
class Buffer {
private:
    unsigned char m_bytes[_size_];
public:
    Buffer() ZOD_NOEXCEPT {}

    unsigned char *data() ZOD_NOEXCEPT { return this->m_bytes; }
    size_t         size() const ZOD_NOEXCEPT { return _size_; }
};

template <u32 _max_events_>
using Scratch       = Buffer<ZOD_MEMTRACK_SCRATCH_SIZE(_max_events_)>;

using BatchScratch  = Scratch<ZOD_MEMTRACK_BATCH_EVENTS>;
using StreamScratch = Scratch<ZOD_MEMTRACK_STREAM_EVENTS>;
using ReaderStorage = Buffer<ZOD_MEMTRACK_READER_BUF_SIZE>;

enum class SocketKind { Tcp = ZOD_MEMTRACK_SOCKET_TCP, Udp = ZOD_MEMTRACK_SOCKET_UDP };

class Socket {
private:
    zod_memtrack_socket m_state;
public:
    Socket() ZOD_NOEXCEPT : m_state() {}

    MemTrackResult init(SocketKind kind, zod::net::detail::Handle &socket, void *staging,
                        size_t staging_capacity, const zod::net::Address *peer = 0) ZOD_NOEXCEPT {
        zod_memtrack_socket_cfg cfg;

        cfg.kind             = static_cast<zod_memtrack_socket_kind>(kind);
        cfg.socket           = &socket.c_ref();
        cfg.peer             = peer == 0 ? 0 : &peer->c_ref();
        cfg.staging          = staging;
        cfg.staging_capacity = staging_capacity;

        return internal_base::wrap(::zod_memtrack_socket_init(&this->m_state, &cfg));
    }

    template <size_t _size_>
    MemTrackResult init(SocketKind kind, zod::net::detail::Handle &socket, Buffer<_size_> &staging,
                        const zod::net::Address *peer = 0) ZOD_NOEXCEPT {
        return this->init(kind, socket, staging.data(), staging.size(), peer);
    }

    size_t max_write() const ZOD_NOEXCEPT {
        return ::zod_memtrack_socket_max_write(&this->m_state);
    }

    size_t pending() const ZOD_NOEXCEPT { return ::zod_memtrack_socket_pending(&this->m_state); }

    zod_memtrack_socket       &c_ref() ZOD_NOEXCEPT { return this->m_state; }
    const zod_memtrack_socket &c_ref() const ZOD_NOEXCEPT { return this->m_state; }
};

class Sink {
public:
    Sink() = delete;
    static zod_memtrack_transport_sink ram(zod_bytes_writer &log_writer) ZOD_NOEXCEPT {
        return ::zod_memtrack_sink_to_ram(&log_writer);
    }

    static zod_memtrack_transport_sink ram(zod::io::BytesWriter &log_writer) ZOD_NOEXCEPT {
        return ::zod_memtrack_sink_to_ram(&log_writer.c_ref());
    }

    static zod_memtrack_transport_sink file(zod_file &log_file) ZOD_NOEXCEPT {
        return ::zod_memtrack_sink_to_file(&log_file);
    }

    static zod_memtrack_transport_sink file(zod::io::File &log_file) ZOD_NOEXCEPT {
        return ::zod_memtrack_sink_to_file(&log_file.c_ref());
    }

    static zod_memtrack_transport_sink socket(zod_memtrack_socket &state) ZOD_NOEXCEPT {
        return ::zod_memtrack_sink_to_socket(&state);
    }

    static zod_memtrack_transport_sink socket(Socket &state) ZOD_NOEXCEPT {
        return ::zod_memtrack_sink_to_socket(&state.c_ref());
    }
};

class Source {
public:
    Source() = delete;
    static zod_memtrack_transport_source ram(zod_bytes_reader &log_reader) ZOD_NOEXCEPT {
        return ::zod_memtrack_source_from_ram(&log_reader);
    }

    static zod_memtrack_transport_source ram(zod::io::BytesReader &log_reader) ZOD_NOEXCEPT {
        return ::zod_memtrack_source_from_ram(&log_reader.c_ref());
    }

    static zod_memtrack_transport_source file(zod_file &log_file) ZOD_NOEXCEPT {
        return ::zod_memtrack_source_from_file(&log_file);
    }

    static zod_memtrack_transport_source file(zod::io::File &log_file) ZOD_NOEXCEPT {
        return ::zod_memtrack_source_from_file(&log_file.c_ref());
    }

    static zod_memtrack_transport_source socket(zod_memtrack_socket &state) ZOD_NOEXCEPT {
        return ::zod_memtrack_source_from_socket(&state);
    }

    static zod_memtrack_transport_source socket(Socket &state) ZOD_NOEXCEPT {
        return ::zod_memtrack_source_from_socket(&state.c_ref());
    }
};

class Tee {
private:
    zod_memtrack_tee            m_tee;
    zod_memtrack_transport_sink m_inputs[ZOD_MEMTRACK_TEE_MAX];
    unsigned int                m_count;
public:
    Tee() ZOD_NOEXCEPT : m_tee(), m_inputs(), m_count(0) {}

    bool add(const zod_memtrack_transport_sink &sink) ZOD_NOEXCEPT {
        if (this->m_count == ZOD_MEMTRACK_TEE_MAX) {
            return false;
        }

        this->m_inputs[this->m_count++] = sink;

        return true;
    }

    zod_memtrack_transport_sink sink() ZOD_NOEXCEPT {
        return ::zod_memtrack_sink_tee(&this->m_tee, this->m_inputs, this->m_count);
    }
};

class Policy {
private:
    zod_memtrack_writer_policy m_policy;
public:
    explicit Policy(const zod_memtrack_writer_policy &policy) ZOD_NOEXCEPT : m_policy(policy) {}

    static Policy batch(const zod_memtrack_transport_sink &sink) ZOD_NOEXCEPT {
        return Policy(::zod_memtrack_writer_batch(sink));
    }

    static Policy stream(const zod_memtrack_transport_sink &sink) ZOD_NOEXCEPT {
        return Policy(::zod_memtrack_writer_stream(sink));
    }

    Policy &max_events(u32 value) ZOD_NOEXCEPT {
        this->m_policy.flush.max_events = value;

        return *this;
    }

    Policy &max_bytes(u32 value) ZOD_NOEXCEPT {
        this->m_policy.flush.max_bytes = value;

        return *this;
    }

    Policy &max_latency_ns(u64 value) ZOD_NOEXCEPT {
        this->m_policy.flush.max_latency_ns = value;

        return *this;
    }

    Policy &overflow(Overflow value) ZOD_NOEXCEPT {
        this->m_policy.overflow = static_cast<zod_memtrack_overflow>(value);

        return *this;
    }

    Policy &max_block_ns(u64 value) ZOD_NOEXCEPT {
        this->m_policy.max_block_ns = value;

        return *this;
    }

    Policy &event_format(EventFormat value) ZOD_NOEXCEPT {
        this->m_policy.event_format = static_cast<zod_memtrack_event_format>(value);

        return *this;
    }

    Policy &sink(const zod_memtrack_transport_sink &value) ZOD_NOEXCEPT {
        this->m_policy.sink = value;

        return *this;
    }

    const zod_memtrack_writer_policy &c_ref() const ZOD_NOEXCEPT { return this->m_policy; }
};

class Writer {
private:
    zod_memtrack_writer m_writer;
public:
    Writer() ZOD_NOEXCEPT : m_writer() {}

    MemTrackResult init(const Policy &policy, void *scratch, size_t scratch_cap) ZOD_NOEXCEPT {
        return internal_base::wrap(
            ::zod_memtrack_writer_init(&this->m_writer, &policy.c_ref(), scratch, scratch_cap));
    }

    template <size_t _size_>
    MemTrackResult init(const Policy &policy, Buffer<_size_> &scratch) ZOD_NOEXCEPT {
        return this->init(policy, scratch.data(), scratch.size());
    }

    MemTrackResult write_hello(u64 ticks_base, u64 utc_base_ns) ZOD_NOEXCEPT {
        return internal_base::wrap(
            ::zod_memtrack_write_hello(&this->m_writer, ticks_base, utc_base_ns));
    }

    MemTrackResult write_file_name(u32 id, const char *text) ZOD_NOEXCEPT {
        return internal_base::wrap(::zod_memtrack_write_file_name(&this->m_writer, id, text));
    }

    MemTrackResult write_tag(u8 id, const char *text) ZOD_NOEXCEPT {
        return internal_base::wrap(::zod_memtrack_write_tag(&this->m_writer, id, text));
    }

    MemTrackResult write_thread(u32 index, const char *text) ZOD_NOEXCEPT {
        return internal_base::wrap(::zod_memtrack_write_thread(&this->m_writer, index, text));
    }

    MemTrackResult write_drop(u32 thread, u64 count, u64 time_ns) ZOD_NOEXCEPT {
        return internal_base::wrap(
            ::zod_memtrack_write_drop(&this->m_writer, thread, count, time_ns));
    }

    MemTrackResult write_events(const zod_mem_event *events, u32 count) ZOD_NOEXCEPT {
        return internal_base::wrap(::zod_memtrack_write_events(&this->m_writer, events, count));
    }

    MemTrackResult tick(u64 now_ns) ZOD_NOEXCEPT {
        return internal_base::wrap(::zod_memtrack_tick(&this->m_writer, now_ns));
    }

    MemTrackResult flush() ZOD_NOEXCEPT {
        return internal_base::wrap(::zod_memtrack_flush(&this->m_writer));
    }

    MemTrackResult error() const ZOD_NOEXCEPT {
        return internal_base::wrap(::zod_memtrack_writer_error(&this->m_writer));
    }

    u64 lost() const ZOD_NOEXCEPT { return ::zod_memtrack_writer_lost(&this->m_writer); }
};

class Reader {
private:
    zod_memtrack_reader m_reader;
public:
    Reader() ZOD_NOEXCEPT : m_reader() {}

    MemTrackResult init(const zod_memtrack_transport_source &source, void *storage,
                        size_t storage_cap) ZOD_NOEXCEPT {
        return internal_base::wrap(
            ::zod_memtrack_reader_init(&this->m_reader, &source, storage, storage_cap));
    }

    template <size_t _size_>
    MemTrackResult init(const zod_memtrack_transport_source &source,
                        Buffer<_size_>                      &storage) ZOD_NOEXCEPT {
        return this->init(source, storage.data(), storage.size());
    }

    MemTrackResult read_next(MemTrackMsgType &type, zod_memtrack_msg &message) ZOD_NOEXCEPT {
        zod_memtrack_msg_type c_type = ZOD_MEMTRACK_MSG_INVALID;
        zod_memtrack_result   result = ::zod_memtrack_next(&this->m_reader, &c_type, &message);

        if (result == ZOD_MEMTRACK_OK) {
            type = static_cast<MemTrackMsgType>(c_type);
        }

        return internal_base::wrap(result);
    }

    static MemTrackResult event_at(const zod_memtrack_rbatch &batch, u32 index,
                                   zod_mem_event &out) ZOD_NOEXCEPT {
        return internal_base::wrap(::zod_memtrack_event_at(&batch, index, &out));
    }

    static MemTrackResult events_begin(zod_memtrack_event_iter   &iter,
                                       const zod_memtrack_rbatch &batch) ZOD_NOEXCEPT {
        return internal_base::wrap(::zod_memtrack_events_begin(&iter, &batch));
    }

    static MemTrackResult events_next(zod_memtrack_event_iter &iter,
                                      zod_mem_event           &out) ZOD_NOEXCEPT {
        return internal_base::wrap(::zod_memtrack_events_next(&iter, &out));
    }
};

inline const zod_memtrack_hello &hello_of(MemTrackMsgType         type,
                                          const zod_memtrack_msg &message) ZOD_NOEXCEPT {
    strict_assert(type == MemTrackMsgType::Hello);

    return message.hello;
}

inline const zod_memtrack_text &text_of(MemTrackMsgType         type,
                                        const zod_memtrack_msg &message) ZOD_NOEXCEPT {
    strict_assert(type == MemTrackMsgType::FileName || type == MemTrackMsgType::Tag ||
                  type == MemTrackMsgType::Thread);

    return message.text;
}

inline const zod_memtrack_rbatch &events_of(MemTrackMsgType         type,
                                            const zod_memtrack_msg &message) ZOD_NOEXCEPT {
    strict_assert(type == MemTrackMsgType::Event);

    return message.rbatch;
}

inline const zod_memtrack_drop &drop_of(MemTrackMsgType         type,
                                        const zod_memtrack_msg &message) ZOD_NOEXCEPT {
    strict_assert(type == MemTrackMsgType::Drop);

    return message.drop;
}

}
}

#endif
#ifndef ZOD_CPP_SYS_MEMTRACK_HPP
#define ZOD_CPP_SYS_MEMTRACK_HPP

namespace zod {
namespace memtrack {

enum class TargetState {
    Closed = ZOD_MEMTRACK_TARGET_CLOSED,
    Open   = ZOD_MEMTRACK_TARGET_OPEN,
    Failed = ZOD_MEMTRACK_TARGET_FAILED,
};

class MemTrackConfig {
private:
    zod_memtrack_cfg m_cfg;
public:
    MemTrackConfig() ZOD_NOEXCEPT : m_cfg() {}

    MemTrackConfig &ring_events(unsigned int value) ZOD_NOEXCEPT {
        this->m_cfg.ring_events = value;

        return *this;
    }

    MemTrackConfig &min_size(unsigned int value) ZOD_NOEXCEPT {
        this->m_cfg.min_size = value;

        return *this;
    }

    MemTrackConfig &sample_every(unsigned int value) ZOD_NOEXCEPT {
        this->m_cfg.sample_every = value;

        return *this;
    }

    const zod_memtrack_cfg &c_ref() const ZOD_NOEXCEPT { return this->m_cfg; }
};

class Target {
private:
    zod_memtrack_target m_target;
public:
    Target() ZOD_NOEXCEPT : m_target() {}

    ~Target() { ::zod_memtrack_target_close(&this->m_target); }

    Target(const Target &)            = delete;
    Target &operator=(const Target &) = delete;

    MemTrackResult open(const Policy &policy, void *scratch, size_t scratch_cap) ZOD_NOEXCEPT {
        zod_memtrack_target_cfg cfg = zod_memtrack_target_cfg();

        cfg.policy                  = &policy.c_ref();
        cfg.scratch                 = scratch;
        cfg.scratch_cap             = scratch_cap;

        return static_cast<MemTrackResult>(::zod_memtrack_target_open(&this->m_target, &cfg));
    }

    template <size_t _size_>
    MemTrackResult open(const Policy &policy, Buffer<_size_> &scratch) ZOD_NOEXCEPT {
        return this->open(policy, scratch.data(), scratch.size());
    }

    MemTrackResult close() ZOD_NOEXCEPT {
        return static_cast<MemTrackResult>(::zod_memtrack_target_close(&this->m_target));
    }

    TargetState state() const ZOD_NOEXCEPT {
        return static_cast<TargetState>(::zod_memtrack_target_state_of(&this->m_target));
    }

    MemTrackResult error() const ZOD_NOEXCEPT {
        return static_cast<MemTrackResult>(::zod_memtrack_target_error(&this->m_target));
    }

    zod_memtrack_target       &c_ref() ZOD_NOEXCEPT { return this->m_target; }
    const zod_memtrack_target &c_ref() const ZOD_NOEXCEPT { return this->m_target; }
};

class MemTrack {
private:
    template <typename _callable_>
    static void call(void *ctx, const zod_mem_event *event) {
        (*static_cast<_callable_ *>(ctx))(*event);
    }
public:
    MemTrack() = delete;
    static MemTrackResult start() ZOD_NOEXCEPT {
        return static_cast<MemTrackResult>(::zod_memtrack_start(0));
    }

    static MemTrackResult start(const MemTrackConfig &config) ZOD_NOEXCEPT {
        return static_cast<MemTrackResult>(::zod_memtrack_start(&config.c_ref()));
    }

    static MemTrackResult start(const zod_memtrack_cfg &cfg) ZOD_NOEXCEPT {
        return static_cast<MemTrackResult>(::zod_memtrack_start(&cfg));
    }

    static MemTrackResult stop() ZOD_NOEXCEPT {
        return static_cast<MemTrackResult>(::zod_memtrack_stop());
    }

    static MemTrackResult pump(unsigned long long now_ns) ZOD_NOEXCEPT {
        return static_cast<MemTrackResult>(::zod_memtrack_pump(now_ns));
    }

    template <typename _callable_>
    static unsigned int drain(_callable_ &callback) {
        return ::zod_memtrack_drain(&MemTrack::call<_callable_>, &callback);
    }

    static zod_memtrack_stats stats() ZOD_NOEXCEPT { return ::zod_memtrack_stats_get(); }
};
}
}

#endif
#ifndef ZOD_CPP_SYS_MEMTRACK_BUILDER_HPP
#define ZOD_CPP_SYS_MEMTRACK_BUILDER_HPP

namespace zod {
namespace memtrack {

enum class Mode { Frame = ZOD_MEMTRACK_MODE_FRAME, Live = ZOD_MEMTRACK_MODE_LIVE };

enum class Resolve { Names = ZOD_MEMTRACK_RESOLVE_NAMES, Numeric = ZOD_MEMTRACK_RESOLVE_NUMERIC };

enum class OutputState {
    Closed     = ZOD_MEMTRACK_OUTPUT_CLOSED,
    Connecting = ZOD_MEMTRACK_OUTPUT_CONNECTING,
    Open       = ZOD_MEMTRACK_OUTPUT_OPEN,
    Failed     = ZOD_MEMTRACK_OUTPUT_FAILED,
};

namespace internal_builder {

template <typename _derived_, typename _target_>
class Common {
protected:
    _target_ m_target;

    Common() ZOD_NOEXCEPT : m_target() {}

    Common(const Common &)            = delete;
    Common &operator=(const Common &) = delete;

    _derived_ &self() ZOD_NOEXCEPT { return static_cast<_derived_ &>(*this); }
public:
    _derived_ &mode(Mode value) ZOD_NOEXCEPT {
        this->m_target.out.mode = static_cast<zod_memtrack_mode>(value);

        return this->self();
    }

    _derived_ &format(EventFormat value) ZOD_NOEXCEPT {
        this->m_target.out.format = static_cast<zod_memtrack_event_format>(value);

        return this->self();
    }

    _derived_ &overflow(Overflow value) ZOD_NOEXCEPT {
        this->m_target.out.overflow = static_cast<zod_memtrack_overflow>(value);

        return this->self();
    }

    _derived_ &max_block_ns(unsigned long long value) ZOD_NOEXCEPT {
        this->m_target.out.max_block_ns = value;

        return this->self();
    }

    _target_       &c_ref() ZOD_NOEXCEPT { return this->m_target; }
    const _target_ &c_ref() const ZOD_NOEXCEPT { return this->m_target; }
};

}

class FileTarget : public internal_builder::Common<FileTarget, zod_memtrack_file_target> {
public:
    explicit FileTarget(const char *path) ZOD_NOEXCEPT {
        ::zod_memtrack_builder_file(&this->m_target, path);
    }

    ~FileTarget() { this->close(); }

    FileTarget &append() ZOD_NOEXCEPT {
        this->m_target.file_mode = ZOD_FILE_APPEND;

        return *this;
    }

    MemTrackResult open() ZOD_NOEXCEPT {
        return static_cast<MemTrackResult>(::zod_memtrack_file_open(&this->m_target));
    }

    MemTrackResult close() ZOD_NOEXCEPT {
        return static_cast<MemTrackResult>(::zod_memtrack_file_close(&this->m_target));
    }

    OutputState state() const ZOD_NOEXCEPT {
        return static_cast<OutputState>(::zod_memtrack_file_state(&this->m_target));
    }
};

class RamTarget : public internal_builder::Common<RamTarget, zod_memtrack_ram_target> {
public:
    RamTarget(void *buffer, size_t capacity) ZOD_NOEXCEPT {
        ::zod_memtrack_builder_ram(&this->m_target, buffer, capacity);
    }

    ~RamTarget() { this->close(); }

    MemTrackResult open() ZOD_NOEXCEPT {
        return static_cast<MemTrackResult>(::zod_memtrack_ram_open(&this->m_target));
    }

    MemTrackResult close() ZOD_NOEXCEPT {
        return static_cast<MemTrackResult>(::zod_memtrack_ram_close(&this->m_target));
    }

    OutputState state() const ZOD_NOEXCEPT {
        return static_cast<OutputState>(::zod_memtrack_ram_state(&this->m_target));
    }

    size_t size() const ZOD_NOEXCEPT { return ::zod_memtrack_ram_size(&this->m_target); }
};

class SocketTarget : public internal_builder::Common<SocketTarget, zod_memtrack_net_target> {
public:
    SocketTarget(const char *host, unsigned short port) ZOD_NOEXCEPT {
        ::zod_memtrack_builder_net(&this->m_target, host, port);
    }

    ~SocketTarget() { this->close(); }

    SocketTarget &host(const char *value, unsigned short port) ZOD_NOEXCEPT {
        this->m_target.host = value;
        this->m_target.port = port;

        return *this;
    }

    SocketTarget &resolve(Resolve value) ZOD_NOEXCEPT {
        this->m_target.resolve = static_cast<zod_memtrack_resolve>(value);

        return *this;
    }

    SocketTarget &connect_timeout_ns(unsigned long long value) ZOD_NOEXCEPT {
        this->m_target.connect_timeout_ns = value;

        return *this;
    }

    MemTrackResult open() ZOD_NOEXCEPT {
        return static_cast<MemTrackResult>(::zod_memtrack_net_open(&this->m_target));
    }

    MemTrackResult poll() ZOD_NOEXCEPT {
        return static_cast<MemTrackResult>(::zod_memtrack_net_poll(&this->m_target));
    }

    MemTrackResult close() ZOD_NOEXCEPT {
        return static_cast<MemTrackResult>(::zod_memtrack_net_close(&this->m_target));
    }

    OutputState state() const ZOD_NOEXCEPT {
        return static_cast<OutputState>(::zod_memtrack_net_state(&this->m_target));
    }
};

}
}

#endif
#ifndef ZOD_CPP_SYS_ARG_HPP
#define ZOD_CPP_SYS_ARG_HPP

namespace zod {
namespace arg {

enum class Result {
    Ok        = ZOD_ARG_OK,
    ErrArg    = ZOD_ARG_ERR_ARG,
    ErrSyntax = ZOD_ARG_ERR_SYNTAX,
    ErrLimit  = ZOD_ARG_ERR_LIMIT,
    ErrSize   = ZOD_ARG_ERR_SIZE,
};

class Args {
private:
    zod_arg m_arg = zod_arg();
public:
    Args() ZOD_NOEXCEPT { ::zod_arg_clear(&m_arg); }

    Args(const Args &)            = delete;
    Args &operator=(const Args &) = delete;

    const zod_arg *c_type() const ZOD_NOEXCEPT { return &m_arg; }
    zod_arg       *c_type() ZOD_NOEXCEPT { return &m_arg; }

    void clear() ZOD_NOEXCEPT { ::zod_arg_clear(&m_arg); }

    Result parse_from_line(char *line) ZOD_NOEXCEPT {
        return static_cast<Result>(::zod_arg_parse_from_line(&m_arg, line));
    }

    Result parse_from_argv(int argc, const char *const *argv) ZOD_NOEXCEPT {
        return static_cast<Result>(::zod_arg_parse_from_argv(&m_arg, argc, argv));
    }

    Result rest(unsigned first, char *out, size_t cap) const ZOD_NOEXCEPT {
        return static_cast<Result>(::zod_arg_rest(&m_arg, first, out, cap));
    }

    unsigned count() const ZOD_NOEXCEPT { return ::zod_arg_count(&m_arg); }

    const char *at(unsigned index) const ZOD_NOEXCEPT { return ::zod_arg_at(&m_arg, index); }
    const char *operator[](unsigned index) const ZOD_NOEXCEPT { return at(index); }

    const char *const *begin() const ZOD_NOEXCEPT { return m_arg.tokens; }
    const char *const *end() const ZOD_NOEXCEPT { return m_arg.tokens + m_arg.count; }
};

}
}

#endif
#ifndef ZOD_CPP_SYS_CMD_HPP
#define ZOD_CPP_SYS_CMD_HPP

namespace zod {
namespace cmd {

enum class Result {
    Ok         = ZOD_CMD_OK,
    ErrArg     = ZOD_CMD_ERR_ARG,
    ErrName    = ZOD_CMD_ERR_NAME,
    ErrExists  = ZOD_CMD_ERR_EXISTS,
    ErrFull    = ZOD_CMD_ERR_FULL,
    ErrLong    = ZOD_CMD_ERR_LONG,
    ErrSyntax  = ZOD_CMD_ERR_SYNTAX,
    ErrLimit   = ZOD_CMD_ERR_LIMIT,
    ErrUnknown = ZOD_CMD_ERR_UNKNOWN
};

class CommandArgs {
private:
    zod_cmd_args m_args;
public:
    CommandArgs() ZOD_NOEXCEPT : m_args() { ::zod_arg_clear(&this->m_args.tokens); }

    CommandArgs(const CommandArgs &)            = delete;
    CommandArgs &operator=(const CommandArgs &) = delete;

    Result parse(const char *text) ZOD_NOEXCEPT {
        return static_cast<Result>(::zod_cmd_args_parse(&this->m_args, text));
    }

    Result parse_argv(int argc, const char *const *argv) ZOD_NOEXCEPT {
        return static_cast<Result>(::zod_cmd_args_parse_argv(&this->m_args, argc, argv));
    }

    Result rest(unsigned first, char *out, size_t cap) const ZOD_NOEXCEPT {
        return static_cast<Result>(::zod_cmd_args_rest(&this->m_args, first, out, cap));
    }

    unsigned    count() const ZOD_NOEXCEPT { return ::zod_cmd_args_count(&this->m_args); }
    const char *at(unsigned index) const ZOD_NOEXCEPT {
        return ::zod_cmd_args_at(&this->m_args, index);
    }
    const char *operator[](unsigned index) const ZOD_NOEXCEPT { return this->at(index); }

    zod_cmd_args       *c_type() ZOD_NOEXCEPT { return &this->m_args; }
    const zod_cmd_args *c_type() const ZOD_NOEXCEPT { return &this->m_args; }
};

static_assert(sizeof(CommandArgs) == sizeof(zod_cmd_args), "Command::call casts between them");

class Command {
private:
    zod_cmd m_cmd;
public:
    Command(const char *name, const char *description, const char *help) ZOD_NOEXCEPT : m_cmd() {
        ::zod_cmd_init(&this->m_cmd, name, description, help, &Command::call, this);
    }

    Command(const Command &)            = delete;
    Command &operator=(const Command &) = delete;

    virtual ~Command() {}

    virtual void execute(const CommandArgs &args) = 0;

    const char *name() const ZOD_NOEXCEPT { return this->m_cmd.node.name; }
    const char *description() const ZOD_NOEXCEPT { return this->m_cmd.description; }
    const char *help() const ZOD_NOEXCEPT { return this->m_cmd.help; }

    const zod_cmd &c_ref() const ZOD_NOEXCEPT { return this->m_cmd; }
private:
    static void call(const zod_cmd_args *args, void *ctx) {
        static_cast<Command *>(ctx)->execute(*reinterpret_cast<const CommandArgs *>(args));
    }
};

class Registry {
public:
    Registry() = delete;

    static Result boot_error(const char **name = 0) ZOD_NOEXCEPT {
        return static_cast<Result>(::zod_cmd_boot_error(name));
    }

    static const zod_cmd *find(const char *name) ZOD_NOEXCEPT { return ::zod_cmd_find(name); }

    static unsigned count() ZOD_NOEXCEPT {
        return ::zod_cmd_store_count(::zod_cmd_store_default());
    }

    static Result run(const CommandArgs &line) ZOD_NOEXCEPT {
        return static_cast<Result>(::zod_cmd_run(line.c_type()));
    }

    template <typename _callable_>
    static void each(_callable_ &fn) {
        ::zod_cmd_each(&Registry::call<_callable_>, &fn);
    }

    static void reset() ZOD_NOEXCEPT { ::zod_cmd_store_reset(::zod_cmd_store_default()); }
private:
    template <typename _callable_>
    static void call(zod_cmd *cmd, void *ctx) {
        (*static_cast<_callable_ *>(ctx))(*cmd);
    }
};

}
}

#define ZOD_CMD(_ident_, _description_, _help_)                                         \
    namespace {                                                                         \
    class _ident_##_cmd_class : public ::zod::cmd::Command {                            \
    public:                                                                             \
        _ident_##_cmd_class() : ::zod::cmd::Command(#_ident_, _description_, _help_) {} \
        void execute(const ::zod::cmd::CommandArgs &args) override;                     \
    };                                                                                  \
    _ident_##_cmd_class _ident_##_cmd_instance;                                         \
    }                                                                                   \
    void _ident_##_cmd_class::execute(ZOD_CMD_UNUSED_ const ::zod::cmd::CommandArgs &args)

#endif
#ifndef ZOD_SYS_COLLECTION_HPP
#define ZOD_SYS_COLLECTION_HPP

#ifndef ZOD_CPP_SYS_DYNAMIC_ARRAY_HPP
#define ZOD_CPP_SYS_DYNAMIC_ARRAY_HPP

#include <type_traits>

namespace zod {
namespace collection {

enum class CopyPolicy {
    Keep,
    Take,
};

template <typename _type_, size_t _capacity_ = 32>
class DynamicArray {
    static_assert(std::is_trivially_copyable<_type_>::value,
                  "DynamicArray stores raw bytes: _type_ must be trivially copyable");
    static_assert(_capacity_ <= ZOD_DYNAMIC_ARRAY_MAX_CAP,
                  "_capacity_ exceeds ZOD_DYNAMIC_ARRAY_MAX_CAP, define a larger one");
private:
    ZOD_DYNAMIC_ARRAY_DEF(internal, _type_);
    zod_dynamic_array_internal m_array;

    void reset_keep_policy() ZOD_NOEXCEPT;
    bool reserve_initial(size_t min_cap) ZOD_NOEXCEPT;
    void adopt(DynamicArray &source) ZOD_NOEXCEPT;
public:
    explicit DynamicArray(const zod_mem_policy *policy = nullptr) ZOD_NOEXCEPT;
    ~DynamicArray() ZOD_NOEXCEPT;

    DynamicArray(const DynamicArray &)            = delete;
    DynamicArray &operator=(const DynamicArray &) = delete;

    DynamicArray(DynamicArray &&other) ZOD_NOEXCEPT;
    DynamicArray &operator=(DynamicArray &&other) ZOD_NOEXCEPT;

    const zod_dynamic_array_internal *c_type() const ZOD_NOEXCEPT;

    size_t capacity() const ZOD_NOEXCEPT;
    size_t mem_allocated() const ZOD_NOEXCEPT;
    size_t mem_used() const ZOD_NOEXCEPT;
    size_t num() const ZOD_NOEXCEPT;
    bool   empty() const ZOD_NOEXCEPT;
    void   clear() ZOD_NOEXCEPT;

    bool reserve(size_t min_cap) ZOD_NOEXCEPT;
    bool shrink() ZOD_NOEXCEPT;

    bool push(const _type_ &value) ZOD_NOEXCEPT;
    bool pop(_type_ *out_val) ZOD_NOEXCEPT;
    bool append(const _type_ &value) ZOD_NOEXCEPT;

    template <size_t _other_cap_>
    bool append(const DynamicArray<_type_, _other_cap_> &other) ZOD_NOEXCEPT;

    template <size_t _other_cap_>
    bool copy_from(const DynamicArray<_type_, _other_cap_> &other,
                   CopyPolicy                               policy = CopyPolicy::Keep) ZOD_NOEXCEPT;

    bool insert(size_t idx, const _type_ &value) ZOD_NOEXCEPT;
    bool remove(size_t idx) ZOD_NOEXCEPT;

    _type_       &at(size_t idx);
    const _type_ &at(size_t idx) const;
    _type_       &operator[](size_t idx);
    const _type_ &operator[](size_t idx) const;

    _type_       &front();
    const _type_ &front() const;
    _type_       &back();
    const _type_ &back() const;

    _type_       *data() ZOD_NOEXCEPT;
    const _type_ *data() const ZOD_NOEXCEPT;
    _type_       *begin() ZOD_NOEXCEPT;
    const _type_ *begin() const ZOD_NOEXCEPT;
    _type_       *end() ZOD_NOEXCEPT;
    const _type_ *end() const ZOD_NOEXCEPT;
};

#define ZOD_DYNAMIC_ARRAY_TPL template <typename _type_, usize _capacity_>
#define ZOD_DYNAMIC_ARRAY_CLS DynamicArray<_type_, _capacity_>

ZOD_DYNAMIC_ARRAY_TPL
ZOD_DYNAMIC_ARRAY_CLS::DynamicArray(const zod_mem_policy *policy) ZOD_NOEXCEPT {
    zod_dynamic_array_init_with(&this->m_array, policy);
}

ZOD_DYNAMIC_ARRAY_TPL
ZOD_DYNAMIC_ARRAY_CLS::~DynamicArray() ZOD_NOEXCEPT { zod_dynamic_array_destroy(&this->m_array); }

ZOD_DYNAMIC_ARRAY_TPL
void ZOD_DYNAMIC_ARRAY_CLS::reset_keep_policy() ZOD_NOEXCEPT {
    zod_dynamic_array_init_with(&this->m_array, this->m_array.policy);
}

ZOD_DYNAMIC_ARRAY_TPL
bool ZOD_DYNAMIC_ARRAY_CLS::reserve_initial(size_t min_cap) ZOD_NOEXCEPT {
    if (this->m_array.cap != 0) {
        return true;
    }

    size_t wanted = min_cap > _capacity_ ? min_cap : _capacity_;
    return zod_dynamic_array_reserve(&this->m_array, wanted) == ZOD_ARRAY_OK;
}

ZOD_DYNAMIC_ARRAY_TPL
ZOD_DYNAMIC_ARRAY_CLS::DynamicArray(DynamicArray &&other) ZOD_NOEXCEPT : m_array(other.m_array) {
    other.reset_keep_policy();
}

ZOD_DYNAMIC_ARRAY_TPL
ZOD_DYNAMIC_ARRAY_CLS &ZOD_DYNAMIC_ARRAY_CLS::operator=(DynamicArray &&other) ZOD_NOEXCEPT {
    if (this == &other) {
        return *this;
    }

    if (this->m_array.policy != other.m_array.policy) {
        zod_sys_print(
            "warning: move assignment switches the array to the allocation policy of "
            "the source\n");
    }

    this->adopt(other);
    return *this;
}

ZOD_DYNAMIC_ARRAY_TPL
void ZOD_DYNAMIC_ARRAY_CLS::adopt(DynamicArray &source) ZOD_NOEXCEPT {
    zod_dynamic_array_destroy(&this->m_array);
    this->m_array = source.m_array;
    source.reset_keep_policy();
}

ZOD_DYNAMIC_ARRAY_TPL
auto ZOD_DYNAMIC_ARRAY_CLS::c_type() const ZOD_NOEXCEPT -> const zod_dynamic_array_internal * {
    return &this->m_array;
}

ZOD_DYNAMIC_ARRAY_TPL
size_t ZOD_DYNAMIC_ARRAY_CLS::capacity() const ZOD_NOEXCEPT {
    return zod_dynamic_array_capacity(&this->m_array);
}

ZOD_DYNAMIC_ARRAY_TPL
size_t ZOD_DYNAMIC_ARRAY_CLS::mem_allocated() const ZOD_NOEXCEPT {
    return zod_dynamic_array_mem_allocated(&this->m_array);
}

ZOD_DYNAMIC_ARRAY_TPL
size_t ZOD_DYNAMIC_ARRAY_CLS::mem_used() const ZOD_NOEXCEPT {
    return zod_dynamic_array_mem_used(&this->m_array);
}

ZOD_DYNAMIC_ARRAY_TPL
size_t ZOD_DYNAMIC_ARRAY_CLS::num() const ZOD_NOEXCEPT {
    return zod_dynamic_array_num(&this->m_array);
}

ZOD_DYNAMIC_ARRAY_TPL
bool ZOD_DYNAMIC_ARRAY_CLS::empty() const ZOD_NOEXCEPT {
    return zod_dynamic_array_empty(&this->m_array);
}

ZOD_DYNAMIC_ARRAY_TPL
void ZOD_DYNAMIC_ARRAY_CLS::clear() ZOD_NOEXCEPT { zod_dynamic_array_clear(&this->m_array); }

ZOD_DYNAMIC_ARRAY_TPL
bool ZOD_DYNAMIC_ARRAY_CLS::reserve(size_t min_cap) ZOD_NOEXCEPT {
    return zod_dynamic_array_reserve(&this->m_array, min_cap) == ZOD_ARRAY_OK;
}

ZOD_DYNAMIC_ARRAY_TPL
bool ZOD_DYNAMIC_ARRAY_CLS::shrink() ZOD_NOEXCEPT {
    return zod_dynamic_array_shrink(&this->m_array) == ZOD_ARRAY_OK;
}

ZOD_DYNAMIC_ARRAY_TPL
bool ZOD_DYNAMIC_ARRAY_CLS::push(const _type_ &value) ZOD_NOEXCEPT {
    if (!this->reserve_initial(1)) {
        return false;
    }

    return zod_dynamic_array_push(&this->m_array, value) == ZOD_ARRAY_OK;
}

ZOD_DYNAMIC_ARRAY_TPL
bool ZOD_DYNAMIC_ARRAY_CLS::pop(_type_ *out_val) ZOD_NOEXCEPT {
    return zod_dynamic_array_pop(&this->m_array, out_val) == ZOD_ARRAY_OK;
}

ZOD_DYNAMIC_ARRAY_TPL
bool ZOD_DYNAMIC_ARRAY_CLS::append(const _type_ &value) ZOD_NOEXCEPT {
    if (!this->reserve_initial(1)) {
        return false;
    }

    return zod_dynamic_array_append(&this->m_array, value) == ZOD_ARRAY_OK;
}

ZOD_DYNAMIC_ARRAY_TPL
template <size_t _other_cap_>
bool ZOD_DYNAMIC_ARRAY_CLS::append(const DynamicArray<_type_, _other_cap_> &other) ZOD_NOEXCEPT {
    if (!this->reserve_initial(this->m_array.num + other.num())) {
        return false;
    }

    return zod_dynamic_array_append_another(&this->m_array, other.c_type()) == ZOD_ARRAY_OK;
}

ZOD_DYNAMIC_ARRAY_TPL
template <size_t _other_cap_>
bool ZOD_DYNAMIC_ARRAY_CLS::copy_from(const DynamicArray<_type_, _other_cap_> &other,
                                      CopyPolicy policy) ZOD_NOEXCEPT {
    const auto *source = other.c_type();

    if (static_cast<const void *>(source) == static_cast<const void *>(&this->m_array)) {
        return true;
    }

    bool same_policy = this->m_array.policy == source->policy;

    if (policy == CopyPolicy::Take && !same_policy) {

        DynamicArray built(source->policy);

        if (!built.copy_from(other)) {
            return false;
        }

        this->adopt(built);
        return true;
    }

    if (source->num == 0) {
        zod_dynamic_array_clear(&this->m_array);
        return true;
    }

    if (!this->reserve_initial(source->num) ||
        zod_dynamic_array_reserve(&this->m_array, source->num) != ZOD_ARRAY_OK) {
        return false;
    }

    zod_dynamic_array_clear(&this->m_array);
    return zod_dynamic_array_append_another(&this->m_array, source) == ZOD_ARRAY_OK;
}

ZOD_DYNAMIC_ARRAY_TPL
bool ZOD_DYNAMIC_ARRAY_CLS::insert(size_t idx, const _type_ &value) ZOD_NOEXCEPT {
    if (idx > this->m_array.num || !this->reserve_initial(1)) {
        return false;
    }

    return zod_dynamic_array_insert(&this->m_array, idx, value) == ZOD_ARRAY_OK;
}

ZOD_DYNAMIC_ARRAY_TPL
bool ZOD_DYNAMIC_ARRAY_CLS::remove(size_t idx) ZOD_NOEXCEPT {
    return zod_dynamic_array_remove(&this->m_array, idx) == ZOD_ARRAY_OK;
}

ZOD_DYNAMIC_ARRAY_TPL
_type_ &ZOD_DYNAMIC_ARRAY_CLS::at(size_t idx) { return zod_dynamic_array_at(&this->m_array, idx); }

ZOD_DYNAMIC_ARRAY_TPL
const _type_ &ZOD_DYNAMIC_ARRAY_CLS::at(size_t idx) const {
    return zod_dynamic_array_at(&this->m_array, idx);
}

ZOD_DYNAMIC_ARRAY_TPL
_type_ &ZOD_DYNAMIC_ARRAY_CLS::operator[](size_t idx) { return this->at(idx); }

ZOD_DYNAMIC_ARRAY_TPL
const _type_ &ZOD_DYNAMIC_ARRAY_CLS::operator[](size_t idx) const { return this->at(idx); }

ZOD_DYNAMIC_ARRAY_TPL
_type_ &ZOD_DYNAMIC_ARRAY_CLS::front() { return this->at(0); }

ZOD_DYNAMIC_ARRAY_TPL
const _type_ &ZOD_DYNAMIC_ARRAY_CLS::front() const { return this->at(0); }

ZOD_DYNAMIC_ARRAY_TPL
_type_ &ZOD_DYNAMIC_ARRAY_CLS::back() { return this->at(this->m_array.num - 1); }

ZOD_DYNAMIC_ARRAY_TPL
const _type_ &ZOD_DYNAMIC_ARRAY_CLS::back() const { return this->at(this->m_array.num - 1); }

ZOD_DYNAMIC_ARRAY_TPL
_type_ *ZOD_DYNAMIC_ARRAY_CLS::data() ZOD_NOEXCEPT { return this->m_array.data; }

ZOD_DYNAMIC_ARRAY_TPL
const _type_ *ZOD_DYNAMIC_ARRAY_CLS::data() const ZOD_NOEXCEPT { return this->m_array.data; }

ZOD_DYNAMIC_ARRAY_TPL
_type_ *ZOD_DYNAMIC_ARRAY_CLS::begin() ZOD_NOEXCEPT { return this->m_array.data; }

ZOD_DYNAMIC_ARRAY_TPL
const _type_ *ZOD_DYNAMIC_ARRAY_CLS::begin() const ZOD_NOEXCEPT { return this->m_array.data; }

ZOD_DYNAMIC_ARRAY_TPL
_type_ *ZOD_DYNAMIC_ARRAY_CLS::end() ZOD_NOEXCEPT { return this->m_array.data + this->m_array.num; }

ZOD_DYNAMIC_ARRAY_TPL
const _type_ *ZOD_DYNAMIC_ARRAY_CLS::end() const ZOD_NOEXCEPT {
    return this->m_array.data + this->m_array.num;
}

#undef ZOD_DYNAMIC_ARRAY_TPL
#undef ZOD_DYNAMIC_ARRAY_CLS
}
}

#endif
#ifndef ZOD_CPP_SYS_COLLECTION_HASH_TABLE_HPP
#define ZOD_CPP_SYS_COLLECTION_HASH_TABLE_HPP

#include <cstddef>

#ifndef ZOD_CPP_SYS_HASH_HPP
#define ZOD_CPP_SYS_HASH_HPP

#include <cstddef>
#include <cstring>
#include <string>
#include <type_traits>

namespace zod {
namespace hash {

enum class Func {
    Fnv1a32 = ZOD_HASH_FNV1A_32,
};

ZOD_INLINE u32 bytes(Func func, const void *data, size_t len) ZOD_NOEXCEPT {
    return ::zod_hash_bytes(static_cast<zod_hash_func>(func), data, len);
}

ZOD_INLINE u32 str(Func func, const char *text) ZOD_NOEXCEPT {
    return ::zod_hash_str(static_cast<zod_hash_func>(func), text);
}

ZOD_INLINE u32 str(Func func, const std::string &text) ZOD_NOEXCEPT {
    return bytes(func, text.data(), text.size());
}

ZOD_INLINE u32 str_nocase(const char *text) ZOD_NOEXCEPT { return ::zod_hash_str_nocase(text); }

ZOD_INLINE u32 str_nocase(const std::string &text) ZOD_NOEXCEPT {
    return ::zod_hash_str_nocase(text.c_str());
}

ZOD_INLINE u32 u64(::u64 value) ZOD_NOEXCEPT { return ::zod_hash_u64(value); }

template <Func _func_ = Func::Fnv1a32>
struct StrHasher {
    size_t operator()(const std::string &text) const ZOD_NOEXCEPT { return str(_func_, text); }
    size_t operator()(const char *text) const ZOD_NOEXCEPT { return str(_func_, text); }
};

template <typename _key_, typename _enable_ = void>
struct KeyHash;

template <typename _key_>
struct KeyHash<_key_, typename std::enable_if<std::is_integral<_key_>::value ||
                                              std::is_enum<_key_>::value>::type> {
    u32 operator()(_key_ key) const ZOD_NOEXCEPT { return ::zod_hash_u64(static_cast<::u64>(key)); }
};

template <>
struct KeyHash<const char *, void> {
    u32 operator()(const char *key) const ZOD_NOEXCEPT { return str(Func::Fnv1a32, key); }
};

template <>
struct KeyHash<std::string, void> {
    u32 operator()(const std::string &key) const ZOD_NOEXCEPT { return str(Func::Fnv1a32, key); }
};

template <typename _key_>
struct KeyEqual {
    bool operator()(const _key_ &left, const _key_ &right) const { return left == right; }
};

template <>
struct KeyEqual<const char *> {
    bool operator()(const char *left, const char *right) const ZOD_NOEXCEPT {
        return std::strcmp(left, right) == 0;
    }
};

}
}

#endif

namespace zod {
namespace collection {

enum class PutResult {
    Added,
    Replaced,
    Full,
};

template <typename _key_, typename _value_, unsigned _capacity_,
          typename _hash_ = hash::KeyHash<_key_>, typename _equal_ = hash::KeyEqual<_key_>>
class HashTable {
    static_assert(_capacity_ > 0 && _capacity_ <= ZOD_HASH_INDEX_MAX_CAP, "capacity out of range");
private:
    static u32 hash_fn(const _key_ &key) { return static_cast<u32>(_hash_()(key)); }
    static int eq_fn(const _key_ &left, const _key_ &right) {
        return _equal_()(left, right) ? 1 : 0;
    }

    ZOD_HASH_TABLE_DEF(internal, _key_, _value_, _capacity_, hash_fn, eq_fn);
    zod_hash_table_internal m_table = zod_hash_table_internal();
public:
    HashTable() = default;

    static constexpr unsigned npos() { return ZOD_HASH_NONE; }

    const zod_hash_table_internal *c_type() const ZOD_NOEXCEPT { return &m_table; }

    constexpr size_t capacity() const { return _capacity_; }
    constexpr size_t mem_allocated() const { return sizeof(zod_hash_table_internal); }
    size_t           mem_used() const ZOD_NOEXCEPT { return zod_hash_table_mem_used(&m_table); }
    size_t           count() const ZOD_NOEXCEPT { return zod_hash_table_count(&m_table); }
    bool             empty() const ZOD_NOEXCEPT { return count() == 0; }
    bool             full() const ZOD_NOEXCEPT { return count() == _capacity_; }

    void clear() ZOD_NOEXCEPT { zod_hash_table_clear(&m_table); }

    unsigned int find(const _key_ &key) const {
        return zod_hash_table_internal_find(&m_table, key);
    }

    _value_ *get(const _key_ &key) { return zod_hash_table_internal_get(&m_table, key); }

    const _value_ *get(const _key_ &key) const {
        unsigned pos = find(key);

        return pos == npos() ? nullptr : &m_table.values[pos];
    }

    PutResult put(const _key_ &key, const _value_ &value) {
        switch (zod_hash_table_internal_put(&m_table, key, value)) {
            case ZOD_HASH_TABLE_ADDED:
                return PutResult::Added;
            case ZOD_HASH_TABLE_REPLACED:
                return PutResult::Replaced;
            default:
                return PutResult::Full;
        }
    }

    bool remove(const _key_ &key) {
        return zod_hash_table_internal_remove(&m_table, key) == ZOD_HASH_TABLE_REMOVED;
    }

    const _key_   &key_at(size_t pos) const { return m_table.keys[pos]; }
    _value_       &value_at(size_t pos) { return m_table.values[pos]; }
    const _value_ &value_at(size_t pos) const { return m_table.values[pos]; }
};

}
}

#endif
#ifndef ZOD_CPP_SYS_RING_BUFFER_HPP
#define ZOD_CPP_SYS_RING_BUFFER_HPP

#include <type_traits>

namespace zod {
namespace collection {

template <typename _type_, size_t _capacity_>
class RingBuffer {
    static_assert(std::is_trivially_copyable<_type_>::value,
                  "RingBuffer stores raw bytes: _type_ must be trivially copyable");
    static_assert(_capacity_ <= ZOD_RING_BUFFER_MAX_CAP,
                  "_capacity_ exceeds ZOD_DYNAMIC_ARRAY_MAX_CAP, define a larger one");
private:
    ZOD_RING_BUFFER_DEF(internal, _type_, _capacity_);
    zod_ring_buffer_internal m_data;
public:
    RingBuffer() ZOD_NOEXCEPT;
    ~RingBuffer() ZOD_NOEXCEPT;

    RingBuffer(const RingBuffer &)            = delete;
    RingBuffer &operator=(const RingBuffer &) = delete;

    RingBuffer(RingBuffer &&)                 = delete;
    RingBuffer &operator=(RingBuffer &&)      = delete;

    const zod_ring_buffer_internal *c_type() const ZOD_NOEXCEPT;

    size_t capacity() const ZOD_NOEXCEPT;
    size_t mem_allocated() const ZOD_NOEXCEPT;
    size_t mem_used() const ZOD_NOEXCEPT;
    size_t num() const ZOD_NOEXCEPT;
    bool   empty() const ZOD_NOEXCEPT;
    void   clear() ZOD_NOEXCEPT;

    bool push(const _type_ &value) ZOD_NOEXCEPT;
    bool pop(_type_ *out_val) ZOD_NOEXCEPT;
};
#define ZOD_RING_BUFFER_TPL     template <typename _type_, usize _capacity_>
#define ZOD_RING_BUFFER_TPL_CLS RingBuffer<_type_, _capacity_>

ZOD_RING_BUFFER_TPL
ZOD_RING_BUFFER_TPL_CLS::RingBuffer() ZOD_NOEXCEPT { zod_ring_buffer_init(&this->m_data); }

ZOD_RING_BUFFER_TPL
ZOD_RING_BUFFER_TPL_CLS::~RingBuffer() ZOD_NOEXCEPT { zod_ring_buffer_clear(&this->m_data); }

ZOD_RING_BUFFER_TPL
size_t ZOD_RING_BUFFER_TPL_CLS::capacity() const ZOD_NOEXCEPT {
    return zod_ring_buffer_capacity(&this->m_data);
}

ZOD_RING_BUFFER_TPL
size_t ZOD_RING_BUFFER_TPL_CLS::mem_allocated() const ZOD_NOEXCEPT {
    return zod_ring_buffer_mem_allocated(&this->m_data);
}

ZOD_RING_BUFFER_TPL
size_t ZOD_RING_BUFFER_TPL_CLS::mem_used() const ZOD_NOEXCEPT {
    return zod_ring_buffer_mem_used(&this->m_data);
}

ZOD_RING_BUFFER_TPL
size_t ZOD_RING_BUFFER_TPL_CLS::num() const ZOD_NOEXCEPT {
    return zod_ring_buffer_num(&this->m_data);
}

ZOD_RING_BUFFER_TPL
bool ZOD_RING_BUFFER_TPL_CLS::empty() const ZOD_NOEXCEPT {
    return zod_ring_buffer_empty(&this->m_data);
}

ZOD_RING_BUFFER_TPL
void ZOD_RING_BUFFER_TPL_CLS::clear() ZOD_NOEXCEPT { zod_ring_buffer_clear(&this->m_data); }

ZOD_RING_BUFFER_TPL
bool ZOD_RING_BUFFER_TPL_CLS::push(const _type_ &value) ZOD_NOEXCEPT {
    return zod_ring_buffer_push(&this->m_data, value) == ZOD_ARRAY_OK;
}

ZOD_RING_BUFFER_TPL
bool ZOD_RING_BUFFER_TPL_CLS::pop(_type_ *out_val) ZOD_NOEXCEPT {
    return zod_ring_buffer_pop(&this->m_data, out_val) == ZOD_ARRAY_OK;
}

ZOD_RING_BUFFER_TPL
auto ZOD_RING_BUFFER_TPL_CLS::c_type() const ZOD_NOEXCEPT -> const zod_ring_buffer_internal * {
    return &this->m_data;
}

#undef ZOD_RING_BUFFER_TPL
#undef ZOD_RING_BUFFER_TPL_CLS
}
}

#endif
#ifndef ZOD_CPP_SYS_SINGLY_LINKED_LIST_HPP
#define ZOD_CPP_SYS_SINGLY_LINKED_LIST_HPP

#include <type_traits>

namespace zod {
namespace collection {

template <typename _type_>
class SinglyLinkedList {
private:
    ZOD_SINGLY_LINKED_LIST_DEF(internal, _type_);
    zod_singly_linked_list_internal m_list = zod_singly_linked_list_internal();
public:
    using Node = zod_singly_linked_list_node_internal;

    template <typename _node_>
    class IteratorT {
    private:
        _node_ *m_node;
    public:
        explicit IteratorT(_node_ *node) ZOD_NOEXCEPT : m_node(node) {}

        auto operator*() const ZOD_NOEXCEPT->decltype((m_node->data)) { return m_node->data; }

        IteratorT &operator++() ZOD_NOEXCEPT {
            m_node = m_node->next;
            return *this;
        }

        bool operator!=(const IteratorT &other) const ZOD_NOEXCEPT {
            return m_node != other.m_node;
        }
        bool operator==(const IteratorT &other) const ZOD_NOEXCEPT {
            return m_node == other.m_node;
        }
    };

    using Iterator                                        = IteratorT<Node>;
    using ConstIterator                                   = IteratorT<const Node>;

    SinglyLinkedList()                                    = default;

    SinglyLinkedList(const SinglyLinkedList &)            = delete;
    SinglyLinkedList &operator=(const SinglyLinkedList &) = delete;

    const zod_singly_linked_list_internal *c_type() const ZOD_NOEXCEPT { return &m_list; }

    size_t num() const ZOD_NOEXCEPT { return zod_singly_linked_list_num(&m_list); }
    size_t mem_used() const ZOD_NOEXCEPT { return zod_singly_linked_list_mem_used(&m_list); }
    size_t mem_allocated() const ZOD_NOEXCEPT {
        return zod_singly_linked_list_mem_allocated(&m_list);
    }
    bool empty() const ZOD_NOEXCEPT { return zod_singly_linked_list_empty(&m_list); }
    void clear() ZOD_NOEXCEPT { zod_singly_linked_list_clear(&m_list); }

    void push_front(Node &node) ZOD_NOEXCEPT { zod_singly_linked_list_push_front(&m_list, &node); }
    void push_back(Node &node) ZOD_NOEXCEPT { zod_singly_linked_list_push_back(&m_list, &node); }

    bool remove(Node &node) ZOD_NOEXCEPT {
        return zod_singly_linked_list_remove(&m_list, &node) == ZOD_SINGLY_LINKED_LIST_OK;
    }

    Node       *front() ZOD_NOEXCEPT { return m_list.head; }
    const Node *front() const ZOD_NOEXCEPT { return m_list.head; }
    Node       *back() ZOD_NOEXCEPT { return m_list.tail; }
    const Node *back() const ZOD_NOEXCEPT { return m_list.tail; }

    Node *at(size_t idx) ZOD_NOEXCEPT {
        return static_cast<Node *>(zod_singly_linked_list_at(&m_list, idx));
    }
    const Node *at(size_t idx) const ZOD_NOEXCEPT {
        return static_cast<const Node *>(zod_singly_linked_list_at(&m_list, idx));
    }

    template <typename _pred_>
    Node *find_if(_pred_ pred) {
        for (Node *node = m_list.head; node; node = node->next) {
            if (pred(node->data)) {
                return node;
            }
        }

        return nullptr;
    }

    Iterator      begin() ZOD_NOEXCEPT { return Iterator(m_list.head); }
    Iterator      end() ZOD_NOEXCEPT { return Iterator(nullptr); }
    ConstIterator begin() const ZOD_NOEXCEPT { return ConstIterator(m_list.head); }
    ConstIterator end() const ZOD_NOEXCEPT { return ConstIterator(nullptr); }
};

}
}

#endif
#ifndef ZOD_CPP_SYS_SPSC_RING_BUFFER_HPP
#define ZOD_CPP_SYS_SPSC_RING_BUFFER_HPP

#include <type_traits>

namespace zod {
namespace collection {

template <typename _type_>
class SpscRingBufferView {
    static_assert(std::is_trivially_copyable<_type_>::value,
                  "SpscRingBuffer stores raw bytes: _type_ must be trivially copyable");
private:
    ZOD_SPSC_RING_BUFFER_DEF(internal, _type_);
    zod_spsc_ring_buffer_internal m_data;
public:
    SpscRingBufferView(_type_ *storage, size_t capacity) ZOD_NOEXCEPT {
        zod_spsc_ring_buffer_init(&this->m_data, storage, capacity);
    }

    SpscRingBufferView(const SpscRingBufferView &)            = delete;
    SpscRingBufferView &operator=(const SpscRingBufferView &) = delete;

    SpscRingBufferView(SpscRingBufferView &&)                 = delete;
    SpscRingBufferView &operator=(SpscRingBufferView &&)      = delete;

    const zod_spsc_ring_buffer_internal *c_type() const ZOD_NOEXCEPT { return &this->m_data; }

    size_t capacity() const ZOD_NOEXCEPT { return zod_spsc_ring_buffer_capacity(&this->m_data); }

    size_t mem_allocated() const ZOD_NOEXCEPT { return this->capacity() * sizeof(_type_); }

    size_t num() const ZOD_NOEXCEPT { return zod_spsc_ring_buffer_num(&this->m_data); }

    bool empty() const ZOD_NOEXCEPT { return this->num() == 0; }

    bool push(const _type_ &value) ZOD_NOEXCEPT {
        return zod_spsc_ring_buffer_push(&this->m_data, value) == ZOD_ARRAY_OK;
    }

    bool pop(_type_ *out_val) ZOD_NOEXCEPT {
        return zod_spsc_ring_buffer_pop(&this->m_data, out_val) == ZOD_ARRAY_OK;
    }
};

template <typename _type_, size_t _capacity_>
class SpscRingBuffer {
    static_assert(_capacity_ > 0 && (_capacity_ & (_capacity_ - 1)) == 0,
                  "_capacity_ must be a power of two");
    static_assert(_capacity_ <= ZOD_SPSC_RING_BUFFER_MAX_CAP,
                  "_capacity_ exceeds ZOD_SPSC_RING_BUFFER_MAX_CAP, define a larger one");
private:
    _type_                     m_storage[_capacity_];
    SpscRingBufferView<_type_> m_view;
public:
    SpscRingBuffer() ZOD_NOEXCEPT : m_view(this->m_storage, _capacity_) {}

    SpscRingBuffer(const SpscRingBuffer &)            = delete;
    SpscRingBuffer &operator=(const SpscRingBuffer &) = delete;

    SpscRingBuffer(SpscRingBuffer &&)                 = delete;
    SpscRingBuffer &operator=(SpscRingBuffer &&)      = delete;

    auto c_type() const ZOD_NOEXCEPT -> decltype(this->m_view.c_type()) {
        return this->m_view.c_type();
    }

    size_t capacity() const ZOD_NOEXCEPT { return this->m_view.capacity(); }

    size_t mem_allocated() const ZOD_NOEXCEPT { return this->m_view.mem_allocated(); }

    size_t num() const ZOD_NOEXCEPT { return this->m_view.num(); }

    bool empty() const ZOD_NOEXCEPT { return this->m_view.empty(); }

    bool push(const _type_ &value) ZOD_NOEXCEPT { return this->m_view.push(value); }

    bool pop(_type_ *out_val) ZOD_NOEXCEPT { return this->m_view.pop(out_val); }
};

}
}

#endif
#ifndef ZOD_CPP_SYS_STATIC_ARRAY_HPP
#define ZOD_CPP_SYS_STATIC_ARRAY_HPP

#include <type_traits>

namespace zod {
namespace collection {

template <typename _type_, size_t _capacity_>
class StaticArray {
    static_assert(std::is_trivially_copyable<_type_>::value,
                  "StaticArray stores raw bytes: _type_ must be trivially copyable");
private:
    ZOD_STATIC_ARRAY_DEF(internal, _type_, _capacity_);
    zod_static_array_internal m_array = zod_static_array_internal();
public:
    StaticArray()                               = default;

    StaticArray(const StaticArray &)            = delete;
    StaticArray &operator=(const StaticArray &) = delete;

    StaticArray(StaticArray &&other) ZOD_NOEXCEPT;
    StaticArray &operator=(StaticArray &&other) ZOD_NOEXCEPT;

    const zod_static_array_internal *c_type() const ZOD_NOEXCEPT;

    constexpr size_t capacity() const { return _capacity_; }
    constexpr size_t mem_allocated() const { return _capacity_ * sizeof(_type_); }
    size_t           mem_used() const ZOD_NOEXCEPT;
    size_t           num() const ZOD_NOEXCEPT;
    bool             empty() const ZOD_NOEXCEPT;
    bool             full() const ZOD_NOEXCEPT;
    void             clear() ZOD_NOEXCEPT;

    bool push(const _type_ &value) ZOD_NOEXCEPT;
    bool pop(_type_ *out_val) ZOD_NOEXCEPT;
    bool append(const _type_ &value) ZOD_NOEXCEPT;

    template <size_t _other_capacity_>
    bool append(const StaticArray<_type_, _other_capacity_> &other) ZOD_NOEXCEPT;

    bool insert(size_t idx, const _type_ &value) ZOD_NOEXCEPT;
    bool remove(size_t idx) ZOD_NOEXCEPT;

    _type_       &at(size_t idx);
    const _type_ &at(size_t idx) const;
    _type_       &operator[](size_t idx);
    const _type_ &operator[](size_t idx) const;

    _type_       &front();
    const _type_ &front() const;
    _type_       &back();
    const _type_ &back() const;

    _type_       *data() ZOD_NOEXCEPT;
    const _type_ *data() const ZOD_NOEXCEPT;
    _type_       *begin() ZOD_NOEXCEPT;
    const _type_ *begin() const ZOD_NOEXCEPT;
    _type_       *end() ZOD_NOEXCEPT;
    const _type_ *end() const ZOD_NOEXCEPT;
};

#define ZOD_STATIC_ARRAY_TPL template <typename _type_, size_t _capacity_>
#define ZOD_STATIC_ARRAY_CLS StaticArray<_type_, _capacity_>

ZOD_STATIC_ARRAY_TPL
ZOD_STATIC_ARRAY_CLS::StaticArray(StaticArray &&other) ZOD_NOEXCEPT : m_array(other.m_array) {
    other.m_array.num = 0;
}

ZOD_STATIC_ARRAY_TPL
ZOD_STATIC_ARRAY_CLS &ZOD_STATIC_ARRAY_CLS::operator=(StaticArray &&other) ZOD_NOEXCEPT {
    if (this == &other) {
        return *this;
    }

    this->m_array     = other.m_array;
    other.m_array.num = 0;
    return *this;
}

ZOD_STATIC_ARRAY_TPL
size_t ZOD_STATIC_ARRAY_CLS::num() const ZOD_NOEXCEPT {
    return zod_static_array_num(&this->m_array);
}

ZOD_STATIC_ARRAY_TPL
size_t ZOD_STATIC_ARRAY_CLS::mem_used() const ZOD_NOEXCEPT {
    return zod_static_array_mem_used(&this->m_array);
}

ZOD_STATIC_ARRAY_TPL
bool ZOD_STATIC_ARRAY_CLS::empty() const ZOD_NOEXCEPT {
    return zod_static_array_empty(&this->m_array);
}

ZOD_STATIC_ARRAY_TPL
bool ZOD_STATIC_ARRAY_CLS::full() const ZOD_NOEXCEPT {
    return zod_static_array_full(&this->m_array);
}

ZOD_STATIC_ARRAY_TPL
void ZOD_STATIC_ARRAY_CLS::clear() ZOD_NOEXCEPT { zod_static_array_clear(&this->m_array); }

ZOD_STATIC_ARRAY_TPL
bool ZOD_STATIC_ARRAY_CLS::push(const _type_ &value) ZOD_NOEXCEPT {
    return zod_static_array_push(&this->m_array, value) == ZOD_ARRAY_OK;
}

ZOD_STATIC_ARRAY_TPL
bool ZOD_STATIC_ARRAY_CLS::pop(_type_ *out_val) ZOD_NOEXCEPT {
    return zod_static_array_pop(&this->m_array, out_val) == ZOD_ARRAY_OK;
}

ZOD_STATIC_ARRAY_TPL
auto ZOD_STATIC_ARRAY_CLS::c_type() const ZOD_NOEXCEPT -> const zod_static_array_internal * {
    return &this->m_array;
}

ZOD_STATIC_ARRAY_TPL
bool ZOD_STATIC_ARRAY_CLS::append(const _type_ &value) ZOD_NOEXCEPT {
    return zod_static_array_append(&this->m_array, value) == ZOD_ARRAY_OK;
}

ZOD_STATIC_ARRAY_TPL
template <size_t _other_capacity_>
bool ZOD_STATIC_ARRAY_CLS::append(const StaticArray<_type_, _other_capacity_> &other) ZOD_NOEXCEPT {
    return zod_static_array_append_another(&this->m_array, other.c_type()) == ZOD_ARRAY_OK;
}

ZOD_STATIC_ARRAY_TPL
bool ZOD_STATIC_ARRAY_CLS::insert(size_t idx, const _type_ &value) ZOD_NOEXCEPT {
    return zod_static_array_insert(&this->m_array, idx, value) == ZOD_ARRAY_OK;
}

ZOD_STATIC_ARRAY_TPL
bool ZOD_STATIC_ARRAY_CLS::remove(size_t idx) ZOD_NOEXCEPT {
    return zod_static_array_remove(&this->m_array, idx) == ZOD_ARRAY_OK;
}

ZOD_STATIC_ARRAY_TPL
_type_ &ZOD_STATIC_ARRAY_CLS::at(size_t idx) { return zod_static_array_at(&this->m_array, idx); }

ZOD_STATIC_ARRAY_TPL
const _type_ &ZOD_STATIC_ARRAY_CLS::at(size_t idx) const {
    return zod_static_array_at(&this->m_array, idx);
}

ZOD_STATIC_ARRAY_TPL
_type_ &ZOD_STATIC_ARRAY_CLS::operator[](size_t idx) { return this->at(idx); }

ZOD_STATIC_ARRAY_TPL
const _type_ &ZOD_STATIC_ARRAY_CLS::operator[](size_t idx) const { return this->at(idx); }

ZOD_STATIC_ARRAY_TPL
_type_ &ZOD_STATIC_ARRAY_CLS::front() { return this->at(0); }

ZOD_STATIC_ARRAY_TPL
const _type_ &ZOD_STATIC_ARRAY_CLS::front() const { return this->at(0); }

ZOD_STATIC_ARRAY_TPL
_type_ &ZOD_STATIC_ARRAY_CLS::back() { return this->at(this->m_array.num - 1); }

ZOD_STATIC_ARRAY_TPL
const _type_ &ZOD_STATIC_ARRAY_CLS::back() const { return this->at(this->m_array.num - 1); }

ZOD_STATIC_ARRAY_TPL
_type_ *ZOD_STATIC_ARRAY_CLS::data() ZOD_NOEXCEPT { return this->m_array.data; }

ZOD_STATIC_ARRAY_TPL
const _type_ *ZOD_STATIC_ARRAY_CLS::data() const ZOD_NOEXCEPT { return this->m_array.data; }

ZOD_STATIC_ARRAY_TPL
_type_ *ZOD_STATIC_ARRAY_CLS::begin() ZOD_NOEXCEPT { return this->m_array.data; }

ZOD_STATIC_ARRAY_TPL
const _type_ *ZOD_STATIC_ARRAY_CLS::begin() const ZOD_NOEXCEPT { return this->m_array.data; }

ZOD_STATIC_ARRAY_TPL
_type_ *ZOD_STATIC_ARRAY_CLS::end() ZOD_NOEXCEPT {
    return reinterpret_cast<_type_ *>(reinterpret_cast<byte *>(this->m_array.data) +
                                      this->m_array.num * sizeof(_type_));
}

ZOD_STATIC_ARRAY_TPL
const _type_ *ZOD_STATIC_ARRAY_CLS::end() const ZOD_NOEXCEPT {
    return reinterpret_cast<const _type_ *>(reinterpret_cast<const byte *>(this->m_array.data) +
                                            this->m_array.num * sizeof(_type_));
}

#undef ZOD_STATIC_ARRAY_TPL
#undef ZOD_STATIC_ARRAY_CLS
}
}

#endif

#endif
#ifndef ZOD_SYS_CONCURRENCY_HPP
#define ZOD_SYS_CONCURRENCY_HPP

#ifndef ZOD_CPP_SYS_ATOMIC_HPP
#define ZOD_CPP_SYS_ATOMIC_HPP

namespace zod {
namespace concurrency {
namespace internal_base {

template <typename _bits_>
struct Raw;

#define ZOD_ATOMIC_RAW(_name_, _bits_)                                                           \
    template <>                                                                                  \
    struct Raw<_bits_> {                                                                         \
        typedef zod_atomic_##_name_ cell;                                                        \
        static void   init(cell *a, _bits_ v) ZOD_NOEXCEPT { zod_atomic_##_name_##_init(a, v); } \
        static _bits_ load_relaxed(const cell *a) ZOD_NOEXCEPT {                                 \
            return zod_atomic_##_name_##_load_relaxed(a);                                        \
        }                                                                                        \
        static _bits_ load_acquire(const cell *a) ZOD_NOEXCEPT {                                 \
            return zod_atomic_##_name_##_load_acquire(a);                                        \
        }                                                                                        \
        static void store_relaxed(cell *a, _bits_ v) ZOD_NOEXCEPT {                              \
            zod_atomic_##_name_##_store_relaxed(a, v);                                           \
        }                                                                                        \
        static void store_release(cell *a, _bits_ v) ZOD_NOEXCEPT {                              \
            zod_atomic_##_name_##_store_release(a, v);                                           \
        }                                                                                        \
        static _bits_ add_relaxed(cell *a, _bits_ v) ZOD_NOEXCEPT {                              \
            return zod_atomic_##_name_##_fetch_add_relaxed(a, v);                                \
        }                                                                                        \
        static _bits_ add_acquire_release(cell *a, _bits_ v) ZOD_NOEXCEPT {                      \
            return zod_atomic_##_name_##_fetch_add_acquire_release(a, v);                        \
        }                                                                                        \
        static _bits_ sub_acquire_release(cell *a, _bits_ v) ZOD_NOEXCEPT {                      \
            return zod_atomic_##_name_##_fetch_sub_acquire_release(a, v);                        \
        }                                                                                        \
        static _bits_ exchange_acquire_release(cell *a, _bits_ v) ZOD_NOEXCEPT {                 \
            return zod_atomic_##_name_##_exchange_acquire_release(a, v);                         \
        }                                                                                        \
        static bool cas_acquire_release(cell *a, _bits_ *e, _bits_ d) ZOD_NOEXCEPT {             \
            return zod_atomic_##_name_##_cas_acquire_release(a, e, d);                           \
        }                                                                                        \
    }

ZOD_ATOMIC_RAW(u32, u32);
ZOD_ATOMIC_RAW(i32, i32);
ZOD_ATOMIC_RAW(u64, u64);
ZOD_ATOMIC_RAW(i64, i64);
ZOD_ATOMIC_RAW(f32, f32);
ZOD_ATOMIC_RAW(f64, f64);
#undef ZOD_ATOMIC_RAW

}

template <typename _type_>
class Atomic {
    typedef internal_base::Raw<_type_> Raw;
private:
    typename Raw::cell m_cell;
public:
    explicit Atomic(_type_ init = 0) ZOD_NOEXCEPT { Raw::init(&this->m_cell, init); }

    Atomic(const Atomic &)            = delete;
    Atomic &operator=(const Atomic &) = delete;

    Atomic(Atomic &&)                 = delete;
    Atomic &operator=(Atomic &&)      = delete;

    _type_ load_relaxed() const ZOD_NOEXCEPT { return Raw::load_relaxed(&this->m_cell); }
    _type_ load_acquire() const ZOD_NOEXCEPT { return Raw::load_acquire(&this->m_cell); }

    void store_relaxed(_type_ v) ZOD_NOEXCEPT { Raw::store_relaxed(&this->m_cell, v); }
    void store_release(_type_ v) ZOD_NOEXCEPT { Raw::store_release(&this->m_cell, v); }

    _type_ fetch_add_relaxed(_type_ v) ZOD_NOEXCEPT { return Raw::add_relaxed(&this->m_cell, v); }
    _type_ fetch_add_acquire_release(_type_ v) ZOD_NOEXCEPT {
        return Raw::add_acquire_release(&this->m_cell, v);
    }
    _type_ fetch_sub_acquire_release(_type_ v) ZOD_NOEXCEPT {
        return Raw::sub_acquire_release(&this->m_cell, v);
    }

    _type_ exchange_acquire_release(_type_ v) ZOD_NOEXCEPT {
        return Raw::exchange_acquire_release(&this->m_cell, v);
    }

    bool cas_acquire_release(_type_ *expected, _type_ desired) ZOD_NOEXCEPT {
        return Raw::cas_acquire_release(&this->m_cell, expected, desired);
    }
};

}
}

#endif
#ifndef ZOD_CPP_SYS_THREAD_HPP
#define ZOD_CPP_SYS_THREAD_HPP

#include <stddef.h>

namespace zod {
namespace concurrency {

typedef zod_thread_fn ThreadFn;

class Thread {
private:
    zod_thread     m_thread;
    zod_thread_cfg m_cfg;
    bool           m_joinable;

    template <typename _callable_>
    static int call(void *p) {
        return (*static_cast<_callable_ *>(p))();
    }

    void take(Thread &other) ZOD_NOEXCEPT {
        this->m_thread   = other.m_thread;
        this->m_joinable = other.m_joinable;
        this->m_cfg      = other.m_cfg;

        other.m_thread   = zod_thread();
        other.m_joinable = false;
    }
public:
    explicit Thread(const char *name = 0, size_t stack_size = 0) ZOD_NOEXCEPT : m_thread(),
                                                                                m_cfg(),
                                                                                m_joinable(false) {
        this->m_cfg.name       = name;
        this->m_cfg.stack_size = stack_size;
    }

    ~Thread() ZOD_NOEXCEPT { strict_assert(!this->m_joinable); }

    Thread(const Thread &)            = delete;
    Thread &operator=(const Thread &) = delete;

    Thread(Thread &&other) ZOD_NOEXCEPT : m_thread(), m_cfg(), m_joinable(false) {
        this->take(other);
    }

    Thread &operator=(Thread &&other) ZOD_NOEXCEPT {
        if (this == &other) {
            return *this;
        }
        strict_assert(!this->m_joinable);
        this->take(other);
        return *this;
    }

    bool start(ThreadFn fn, void *arg) ZOD_NOEXCEPT {
        if (this->m_joinable) {
            return false;
        }

        this->m_cfg.fn  = fn;
        this->m_cfg.arg = arg;

        if (zod_thread_create(&this->m_thread, &this->m_cfg) != ZOD_THREAD_OK) {
            return false;
        }
        this->m_joinable = true;
        return true;
    }

    template <typename _callable_>
    bool start(_callable_ &obj) ZOD_NOEXCEPT {
        return this->start(&Thread::call<_callable_>, &obj);
    }

    bool joinable() const ZOD_NOEXCEPT { return this->m_joinable; }

    bool join(int *out_code = 0) ZOD_NOEXCEPT {
        if (!this->m_joinable) {
            return false;
        }
        if (zod_thread_join(&this->m_thread, out_code) != ZOD_THREAD_OK) {
            return false;
        }
        this->m_joinable = false;
        return true;
    }

    bool detach() ZOD_NOEXCEPT {
        if (!this->m_joinable) {
            return false;
        }
        if (zod_thread_detach(&this->m_thread) != ZOD_THREAD_OK) {
            return false;
        }
        this->m_joinable = false;
        return true;
    }

    static zod_thread_id self() ZOD_NOEXCEPT { return zod_thread_self(); }
};

}
}

#endif

#endif
#ifndef ZOD_CPP_SYS_CONFIG_HPP
#define ZOD_CPP_SYS_CONFIG_HPP

#include <stddef.h>

namespace zod {
namespace config {

enum class ConfigKind {
    Ini = ZOD_CONFIG_FILE_INI,
    Scf = ZOD_CONFIG_FILE_SCF,
    Zcf = ZOD_CONFIG_FILE_ZCF,
    Cfg = ZOD_CONFIG_FILE_CFG,
};

enum class ConfigResult {
    OK        = ZOD_CONFIG_FILE_OK,
    ErrArg    = ZOD_CONFIG_FILE_ERR_ARG,
    ErrSyntax = ZOD_CONFIG_FILE_ERR_SYNTAX,
    ErrAbort  = ZOD_CONFIG_FILE_ERR_ABORT,
    ErrIo     = ZOD_CONFIG_FILE_ERR_IO,
    ErrMem    = ZOD_CONFIG_FILE_ERR_MEM,
    ErrPolicy = ZOD_CONFIG_FILE_ERR_POLICY,
    ErrLimit  = ZOD_CONFIG_FILE_ERR_LIMIT,
};

enum class EmptyValue {
    Allow  = ZOD_CONFIG_FILE_EMPTY_ALLOW,
    Reject = ZOD_CONFIG_FILE_EMPTY_REJECT,
};

struct Policy {
    const char  *m_reject;
    EmptyValue   m_empty_value;
    unsigned int m_max_entries;
    unsigned int m_max_text_len;

    Policy() ZOD_NOEXCEPT : m_reject(0),
                            m_empty_value(EmptyValue::Allow),
                            m_max_entries(0),
                            m_max_text_len(0) {}

    zod_config_file_policy c_type() const ZOD_NOEXCEPT {
        zod_config_file_policy c_policy;

        c_policy.reject       = this->m_reject;
        c_policy.empty_value  = static_cast<zod_config_file_empty>(this->m_empty_value);
        c_policy.max_entries  = this->m_max_entries;
        c_policy.max_text_len = this->m_max_text_len;
        c_policy.max_values   = 0;

        return c_policy;
    }
};

class Config {
private:
    zod_config m_cfg;
public:
    explicit Config(zod_mem_area *area) ZOD_NOEXCEPT { ::zod_config_init(&this->m_cfg, area); }

    Config(const Config &)            = delete;
    Config &operator=(const Config &) = delete;

    ConfigResult add_text(ConfigKind kind, const char *text, size_t len, const Policy *policy = 0,
                          unsigned int *out_line = 0) ZOD_NOEXCEPT {
        zod_config_file_policy c_policy = policy ? policy->c_type() : zod_config_file_policy();

        return static_cast<ConfigResult>(
            ::zod_config_add_text(&this->m_cfg, static_cast<zod_config_file_kind>(kind), text, len,
                                  policy ? &c_policy : 0, out_line));
    }

    ConfigResult add_file(ConfigKind kind, const char *path, const Policy *policy = 0,
                          unsigned int *out_line = 0) ZOD_NOEXCEPT {
        zod_config_file_policy c_policy = policy ? policy->c_type() : zod_config_file_policy();

        return static_cast<ConfigResult>(
            ::zod_config_add_file(&this->m_cfg, static_cast<zod_config_file_kind>(kind), path,
                                  policy ? &c_policy : 0, out_line));
    }

    const char *find(const char *key) const ZOD_NOEXCEPT {
        return ::zod_config_find(&this->m_cfg, key);
    }

    size_t size() const ZOD_NOEXCEPT { return zod_dynamic_array_num(&this->m_cfg.keys); }

    const zod_config *c_ref() const ZOD_NOEXCEPT { return &this->m_cfg; }
};

}
}

#endif
#ifndef ZOD_CPP_SYS_CONFIG_FILE_HPP
#define ZOD_CPP_SYS_CONFIG_FILE_HPP

#include <stddef.h>

namespace zod {
namespace config {

class ConfigFileHandler {
public:
    virtual ~ConfigFileHandler() {}

    virtual ConfigResult begin_group(zod_string_view) { return ConfigResult::OK; }

    virtual ConfigResult entry(zod_string_view, zod_string_view) { return ConfigResult::OK; }

    virtual ConfigResult end_group() { return ConfigResult::OK; }
};

namespace internal_override {

inline zod_config_file_result on_begin(void *ctx, zod_string_view name) {
    return static_cast<zod_config_file_result>(
        static_cast<ConfigFileHandler *>(ctx)->begin_group(name));
}

inline zod_config_file_result on_entry(void *ctx, zod_string_view key, zod_string_view value) {
    return static_cast<zod_config_file_result>(
        static_cast<ConfigFileHandler *>(ctx)->entry(key, value));
}

inline zod_config_file_result on_end(void *ctx) {
    return static_cast<zod_config_file_result>(static_cast<ConfigFileHandler *>(ctx)->end_group());
}

inline zod_config_file_sink make_sink(ConfigFileHandler            &handler,
                                      const zod_config_file_policy *policy) {
    zod_config_file_sink sink;

    sink.ctx              = &handler;
    sink.group_begin      = on_begin;
    sink.entry            = on_entry;
    sink.group_end        = on_end;
    sink.policy           = policy;

    sink.group_begin_kind = 0;
    sink.entry_values     = 0;

    return sink;
}

}

inline ConfigResult parse(ConfigKind kind, const char *text, size_t len, ConfigFileHandler &handler,
                          const Policy *policy = 0, unsigned int *out_line = 0) ZOD_NOEXCEPT {
    zod_config_file_policy c_policy = policy ? policy->c_type() : zod_config_file_policy();
    zod_config_file_sink   sink     = internal_override::make_sink(handler, policy ? &c_policy : 0);

    return static_cast<ConfigResult>(::zod_config_file_parse(
        static_cast<zod_config_file_kind>(kind), text, len, &sink, out_line));
}

inline ConfigResult load(ConfigKind kind, const char *path, ConfigFileHandler &handler,
                         const Policy *policy = 0, unsigned int *out_line = 0) ZOD_NOEXCEPT {
    zod_config_file_policy c_policy = policy ? policy->c_type() : zod_config_file_policy();
    zod_config_file_sink   sink     = internal_override::make_sink(handler, policy ? &c_policy : 0);

    return static_cast<ConfigResult>(
        ::zod_config_file_load(static_cast<zod_config_file_kind>(kind), path, &sink, out_line));
}

}
}

#endif
#ifndef ZOD_CPP_SYS_CONFIG_WRITER_HPP
#define ZOD_CPP_SYS_CONFIG_WRITER_HPP

#include <stddef.h>

namespace zod {
namespace config {

typedef zod_config_write_fn WriteFn;

enum class ValueQuote {
    Auto   = 0,
    Always = 1,
};

class Sink {
public:
    virtual ~Sink() {}

    virtual ConfigResult write(const char *text, size_t len) = 0;
};

namespace internal_override {

inline zod_config_file_result write_to_sink(void *output, const char *text, size_t len) {
    return static_cast<zod_config_file_result>(static_cast<Sink *>(output)->write(text, len));
}

}

class Writer {
public:
    Writer(ConfigKind kind, Sink &sink) ZOD_NOEXCEPT {
        ::zod_config_writer_init(&this->m_writer, static_cast<zod_config_file_kind>(kind),
                                 internal_override::write_to_sink, &sink);
    }

    Writer(ConfigKind kind, WriteFn write, void *output) ZOD_NOEXCEPT {
        ::zod_config_writer_init(&this->m_writer, static_cast<zod_config_file_kind>(kind), write,
                                 output);
    }

    Writer(const Writer &)            = delete;
    Writer &operator=(const Writer &) = delete;

    ConfigResult begin_group(const char *name, const char *kind = 0,
                             const char *comment = 0) ZOD_NOEXCEPT {
        return static_cast<ConfigResult>(
            ::zod_config_write_begin_group(&this->m_writer, kind, name, comment));
    }

    ConfigResult entry(const char *key, const char *value, const char *verb = 0,
                       ValueQuote quote = ValueQuote::Auto, const char *comment = 0) ZOD_NOEXCEPT {
        return static_cast<ConfigResult>(::zod_config_write_entry(
            &this->m_writer, verb, key, value, quote == ValueQuote::Always ? 1 : 0, comment));
    }

    ConfigResult end_group(const char *comment = 0) ZOD_NOEXCEPT {
        return static_cast<ConfigResult>(::zod_config_write_end_group(&this->m_writer, comment));
    }

    ConfigResult finish() ZOD_NOEXCEPT {
        return static_cast<ConfigResult>(::zod_config_write_finish(&this->m_writer));
    }

    void set_max_line(size_t max_line) ZOD_NOEXCEPT {
        ::zod_config_writer_set_max_line(&this->m_writer, max_line);
    }

    bool ok() const ZOD_NOEXCEPT {
        return ::zod_config_writer_status(&this->m_writer) == ZOD_CONFIG_FILE_OK;
    }
private:
    zod_config_writer m_writer;
};

class Group {
public:
    Group(Writer &writer, const char *name, const char *kind = 0,
          const char *comment = 0) ZOD_NOEXCEPT
        : m_writer(writer),
          m_result(writer.begin_group(name, kind, comment)) {}

    ~Group() {
        if (this->m_result == ConfigResult::OK) {
            this->m_writer.end_group();
        }
    }

    Group(const Group &)            = delete;
    Group &operator=(const Group &) = delete;

    ConfigResult result() const ZOD_NOEXCEPT { return this->m_result; }
private:
    Writer      &m_writer;
    ConfigResult m_result;
};

}
}

#endif
#ifndef ZOD_CPP_SYS_CVAR_HPP
#define ZOD_CPP_SYS_CVAR_HPP

namespace zod {
namespace cvar {

enum class Result {
    Ok         = ZOD_CVAR_OK,
    ErrArg     = ZOD_CVAR_ERR_ARG,
    ErrState   = ZOD_CVAR_ERR_STATE,
    ErrName    = ZOD_CVAR_ERR_NAME,
    ErrExists  = ZOD_CVAR_ERR_EXISTS,
    ErrFull    = ZOD_CVAR_ERR_FULL,
    ErrDenied  = ZOD_CVAR_ERR_DENIED,
    ErrUnknown = ZOD_CVAR_ERR_UNKNOWN,
    ErrParse   = ZOD_CVAR_ERR_PARSE,
    ErrRange   = ZOD_CVAR_ERR_RANGE
};

class Ref {
private:
    zod_cvar *m_cvar;
public:
    Ref() ZOD_NOEXCEPT : m_cvar(0) {}
    explicit Ref(zod_cvar *cvar) ZOD_NOEXCEPT : m_cvar(cvar) {}

    bool valid() const ZOD_NOEXCEPT { return this->m_cvar != 0; }

    long long   as_int() const ZOD_NOEXCEPT { return ::zod_cvar_get_int(this->m_cvar); }
    bool        as_bool() const ZOD_NOEXCEPT { return ::zod_cvar_get_bool(this->m_cvar) != 0; }
    double      as_float() const ZOD_NOEXCEPT { return ::zod_cvar_get_float(this->m_cvar); }
    const char *as_str() const ZOD_NOEXCEPT { return ::zod_cvar_get_str(this->m_cvar); }

    Result set(const char *text, unsigned int src) ZOD_NOEXCEPT {
        return static_cast<Result>(::zod_cvar_set(this->m_cvar, text, src));
    }

    Result reset(unsigned int src) ZOD_NOEXCEPT {
        return static_cast<Result>(::zod_cvar_reset(this->m_cvar, src));
    }

    unsigned int flags() const ZOD_NOEXCEPT { return ::zod_cvar_get_flags(this->m_cvar); }
    void add_flags(unsigned int bits) ZOD_NOEXCEPT { ::zod_cvar_flags_add(this->m_cvar, bits); }

    bool modified() const ZOD_NOEXCEPT { return ::zod_cvar_modified(this->m_cvar) != 0; }
    void clear_modified() ZOD_NOEXCEPT { ::zod_cvar_clear_modified(this->m_cvar); }

    zod_cvar *c_ref() const ZOD_NOEXCEPT { return this->m_cvar; }
};

class Var {
protected:
    zod_cvar m_cvar;

    Var() ZOD_NOEXCEPT : m_cvar() {}
    Var(const Var &)            = delete;
    Var &operator=(const Var &) = delete;
public:
    Ref ref() ZOD_NOEXCEPT { return Ref(&this->m_cvar); }

    Result set(const char *text, unsigned int src) ZOD_NOEXCEPT {
        return static_cast<Result>(::zod_cvar_set(&this->m_cvar, text, src));
    }

    Result reset(unsigned int src) ZOD_NOEXCEPT {
        return static_cast<Result>(::zod_cvar_reset(&this->m_cvar, src));
    }

    unsigned int flags() const ZOD_NOEXCEPT { return ::zod_cvar_get_flags(&this->m_cvar); }
    void add_flags(unsigned int bits) ZOD_NOEXCEPT { ::zod_cvar_flags_add(&this->m_cvar, bits); }

    bool modified() const ZOD_NOEXCEPT { return ::zod_cvar_modified(&this->m_cvar) != 0; }
    void clear_modified() ZOD_NOEXCEPT { ::zod_cvar_clear_modified(&this->m_cvar); }

    template <typename _callable_>
    void on_change(_callable_ &callback) ZOD_NOEXCEPT {
        ::zod_cvar_on_change(&this->m_cvar, &Var::call<_callable_>, &callback);
    }

    void clear_on_change() ZOD_NOEXCEPT { ::zod_cvar_on_change(&this->m_cvar, 0, 0); }

    zod_cvar       &c_ref() ZOD_NOEXCEPT { return this->m_cvar; }
    const zod_cvar &c_ref() const ZOD_NOEXCEPT { return this->m_cvar; }
private:
    template <typename _callable_>
    static void call(const zod_cvar *, void *ctx) {
        (*static_cast<_callable_ *>(ctx))();
    }
};

class Int : public Var {
public:
    Int(const char *name, long long def, unsigned int flags, long long min, long long max,
        const char *help) ZOD_NOEXCEPT {
        ::zod_cvar_init_int(&this->m_cvar, name, def, flags, min, max, help);
    }

    long long get() const ZOD_NOEXCEPT { return ::zod_cvar_get_int(&this->m_cvar); }
              operator long long() const ZOD_NOEXCEPT { return this->get(); }
};

class Bool : public Var {
public:
    Bool(const char *name, bool def, unsigned int flags, const char *help) ZOD_NOEXCEPT {
        ::zod_cvar_init_bool(&this->m_cvar, name, def ? 1 : 0, flags, help);
    }

    bool get() const ZOD_NOEXCEPT { return ::zod_cvar_get_bool(&this->m_cvar) != 0; }
         operator bool() const ZOD_NOEXCEPT { return this->get(); }
};

class Float : public Var {
public:
    Float(const char *name, double def, unsigned int flags, double min, double max,
          const char *help) ZOD_NOEXCEPT {
        ::zod_cvar_init_float(&this->m_cvar, name, def, flags, min, max, help);
    }

    double get() const ZOD_NOEXCEPT { return ::zod_cvar_get_float(&this->m_cvar); }
           operator double() const ZOD_NOEXCEPT { return this->get(); }
};

class String : public Var {
public:
    String(const char *name, const char *def, unsigned int flags, const char *help) ZOD_NOEXCEPT {
        ::zod_cvar_init_string(&this->m_cvar, name, def, flags, help);
    }

    const char *get() const ZOD_NOEXCEPT { return ::zod_cvar_get_str(&this->m_cvar); }
};

class Registry {
public:
    Registry() = delete;

    static Result init(zod_mem_area &area) ZOD_NOEXCEPT {
        zod_cvar_cfg cfg = { &area };
        return static_cast<Result>(::zod_cvar_init(&cfg));
    }

    static void shutdown() ZOD_NOEXCEPT { ::zod_cvar_shutdown(); }

    static Result boot_error(const char **name = 0) ZOD_NOEXCEPT {
        return static_cast<Result>(::zod_cvar_boot_error(name));
    }

    template <typename _callable_>
    static void guard(_callable_ &fn) ZOD_NOEXCEPT {
        ::zod_cvar_guard_set(&Registry::guard_call<_callable_>, &fn);
    }

    static void clear_guard() ZOD_NOEXCEPT { ::zod_cvar_guard_set(0, 0); }

    static Ref find(const char *name) ZOD_NOEXCEPT { return Ref(::zod_cvar_find(name)); }

    static Result set(const char *name, const char *text, unsigned int src) ZOD_NOEXCEPT {
        return static_cast<Result>(::zod_cvar_set_named(name, text, src));
    }

    static Ref create_int(const char *name, long long def, unsigned int flags, long long min,
                          long long max, const char *help) ZOD_NOEXCEPT {
        return Ref(::zod_cvar_create_int(name, def, flags, min, max, help));
    }

    static Ref create_float(const char *name, double def, unsigned int flags, double min,
                            double max, const char *help) ZOD_NOEXCEPT {
        return Ref(::zod_cvar_create_float(name, def, flags, min, max, help));
    }

    static Ref create_bool(const char *name, bool def, unsigned int flags,
                           const char *help) ZOD_NOEXCEPT {
        return Ref(::zod_cvar_create_bool(name, def ? 1 : 0, flags, help));
    }

    static Ref create_string(const char *name, const char *def, unsigned int flags,
                             const char *help) ZOD_NOEXCEPT {
        return Ref(::zod_cvar_create_string(name, def, flags, help));
    }

    template <typename _callable_>
    static void each(unsigned int flag_mask, _callable_ &fn) {
        ::zod_cvar_each(flag_mask, &Registry::call<_callable_>, &fn);
    }
private:
    template <typename _callable_>
    static void call(zod_cvar *cvar, void *ctx) {
        (*static_cast<_callable_ *>(ctx))(Ref(cvar));
    }

    template <typename _callable_>
    static bool guard_call(const zod_cvar *cvar, unsigned int src, void *ctx) {
        return (*static_cast<_callable_ *>(ctx))(Ref(const_cast<zod_cvar *>(cvar)), src);
    }
};

}
}

#endif
#ifndef ZOD_CPP_SYS_HASH_ALL_HPP
#define ZOD_CPP_SYS_HASH_ALL_HPP

#ifndef ZOD_CPP_SYS_HASH_INDEX_HPP
#define ZOD_CPP_SYS_HASH_INDEX_HPP

#include <cstddef>

namespace zod {
namespace hash {

enum class Result {
    Ok      = ZOD_HASH_OK,
    ErrArg  = ZOD_HASH_ERR_ARG,
    ErrSize = ZOD_HASH_ERR_SIZE,
};

class Index {
private:
    zod_hash_index m_index = zod_hash_index();
public:
    Index()                         = default;

    Index(const Index &)            = delete;
    Index &operator=(const Index &) = delete;

    static constexpr unsigned none() { return ZOD_HASH_NONE; }

    static unsigned buckets_for(unsigned cap) ZOD_NOEXCEPT { return ::zod_hash_index_buckets(cap); }
    static size_t   bytes(unsigned cap) ZOD_NOEXCEPT { return ::zod_hash_index_bytes(cap); }

    Result init(void *mem, size_t mem_bytes, unsigned cap) ZOD_NOEXCEPT {
        return static_cast<Result>(::zod_hash_index_init(&m_index, mem, mem_bytes, cap));
    }

    Result attach(unsigned *heads, unsigned buckets, unsigned *next, unsigned cap) ZOD_NOEXCEPT {
        return static_cast<Result>(::zod_hash_index_attach(&m_index, heads, buckets, next, cap));
    }

    const zod_hash_index *c_type() const ZOD_NOEXCEPT { return &m_index; }
    zod_hash_index       *c_type() ZOD_NOEXCEPT { return &m_index; }

    unsigned capacity() const ZOD_NOEXCEPT { return m_index.cap; }

    void clear() ZOD_NOEXCEPT { ::zod_hash_index_clear(&m_index); }

    void add(unsigned hash, unsigned position) ZOD_NOEXCEPT {
        ::zod_hash_index_add(&m_index, hash, position);
    }

    void remove(unsigned hash, unsigned position) ZOD_NOEXCEPT {
        ::zod_hash_index_remove(&m_index, hash, position);
    }

    void move(unsigned hash, unsigned from, unsigned to) ZOD_NOEXCEPT {
        ::zod_hash_index_move(&m_index, hash, from, to);
    }

    unsigned first(unsigned hash) const ZOD_NOEXCEPT {
        return ::zod_hash_index_first(&m_index, hash);
    }

    unsigned next(unsigned position) const ZOD_NOEXCEPT {
        return ::zod_hash_index_next(&m_index, position);
    }

    unsigned spread() const ZOD_NOEXCEPT { return ::zod_hash_index_spread(&m_index); }

    template <typename _equals_>
    unsigned find(unsigned hash, _equals_ &&equals) const {
        for (unsigned pos = first(hash); pos != none(); pos = next(pos)) {
            if (equals(pos)) {
                return pos;
            }
        }

        return none();
    }
};

namespace detail {

constexpr unsigned buckets_at_least(unsigned cap, unsigned buckets = 2) {
    return buckets >= cap ? buckets : buckets_at_least(cap, buckets << 1);
}

}

template <unsigned _capacity_>
class StaticIndex : public Index {
    static_assert(_capacity_ > 0 && _capacity_ <= ZOD_HASH_INDEX_MAX_CAP, "capacity out of range");
public:
    static constexpr unsigned buckets() { return detail::buckets_at_least(_capacity_); }

    StaticIndex() ZOD_NOEXCEPT { attach(m_heads, buckets(), m_next, _capacity_); }

    StaticIndex(const StaticIndex &)            = delete;
    StaticIndex &operator=(const StaticIndex &) = delete;
private:
    unsigned m_heads[buckets()];
    unsigned m_next[_capacity_];
};

}
}

#endif

#endif
#ifndef ZOD_CPP_SYS_LOG_HPP
#define ZOD_CPP_SYS_LOG_HPP

#include <utility>

namespace zod {
namespace log {

enum class Level {
    Debug = ZOD_LOG_LEVEL_DEBUG,
    Info  = ZOD_LOG_LEVEL_INFO,
    Warn  = ZOD_LOG_LEVEL_WARN,
    Error = ZOD_LOG_LEVEL_ERROR,
    Off   = ZOD_LOG_LEVEL_OFF,
};

enum class Result {
    Ok        = ZOD_LOG_OK,
    ErrArg    = ZOD_LOG_ERR_ARG,
    ErrFull   = ZOD_LOG_ERR_FULL,
    ErrExists = ZOD_LOG_ERR_EXISTS,
    ErrIo     = ZOD_LOG_ERR_IO,
};

enum class Console {
    On  = ZOD_LOG_CONSOLE_ON,
    Off = ZOD_LOG_CONSOLE_OFF,
};

inline void set_level(Level level) ZOD_NOEXCEPT {
    ::zod_log_set_level(static_cast<zod_log_level>(level));
}
inline Level level() ZOD_NOEXCEPT { return static_cast<Level>(::zod_log_get_level()); }

inline const char *level_name(Level level) ZOD_NOEXCEPT {
    return ::zod_log_level_name(static_cast<zod_log_level>(level));
}

inline Result parse_level(const char *text, Level &out_level) ZOD_NOEXCEPT {
    zod_log_level c_level = ZOD_LOG_LEVEL_OFF;
    Result        result  = static_cast<Result>(::zod_log_level_parse(text, &c_level));

    if (result == Result::Ok) {
        out_level = static_cast<Level>(c_level);
    }

    return result;
}

inline void set_console(Console console) ZOD_NOEXCEPT {
    ::zod_log_set_console(static_cast<zod_log_console>(console));
}

inline bool enabled(Level level) ZOD_NOEXCEPT {
    return ::zod_log_enabled(static_cast<zod_log_level>(level)) != 0;
}

struct Fmt {
    const char *text;
    const char *file;
    int         line;

    Fmt(const char *format, const char *where = __builtin_FILE(),
        int at = __builtin_LINE()) ZOD_NOEXCEPT : text(format),
                                                  file(where),
                                                  line(at) {}
};

template <class... Args>
inline void write(Level level, const char *category, Fmt fmt, Args &&...args) ZOD_NOEXCEPT {
    if (!enabled(level)) {
        return;
    }

    ::zod_log_write(static_cast<zod_log_level>(level), category, fmt.file, fmt.line, fmt.text,
                    std::forward<Args>(args)...);
}

template <class... Args>
inline void debug(const char *category, Fmt fmt, Args &&...args) ZOD_NOEXCEPT {
    write(Level::Debug, category, fmt, std::forward<Args>(args)...);
}

template <class... Args>
inline void info(const char *category, Fmt fmt, Args &&...args) ZOD_NOEXCEPT {
    write(Level::Info, category, fmt, std::forward<Args>(args)...);
}

template <class... Args>
inline void warn(const char *category, Fmt fmt, Args &&...args) ZOD_NOEXCEPT {
    write(Level::Warn, category, fmt, std::forward<Args>(args)...);
}

template <class... Args>
inline void error(const char *category, Fmt fmt, Args &&...args) ZOD_NOEXCEPT {
    write(Level::Error, category, fmt, std::forward<Args>(args)...);
}

class Sink {
private:
    zod_log_sink_fn m_fn;
    void           *m_ctx;
public:
    template <typename _callable_>
    Sink(_callable_ &callable) ZOD_NOEXCEPT : m_fn(&Sink::call<_callable_>), m_ctx(&callable) {}

    Sink(const Sink &)            = delete;
    Sink &operator=(const Sink &) = delete;

    Result add() ZOD_NOEXCEPT {
        return static_cast<Result>(::zod_log_sink_add(this->m_fn, this->m_ctx));
    }
    void remove() ZOD_NOEXCEPT { ::zod_log_sink_remove(this->m_fn, this->m_ctx); }
private:
    template <typename _callable_>
    static void call(void *ctx, zod_log_level level, const char *line, size_t len) {
        (*static_cast<_callable_ *>(ctx))(static_cast<Level>(level), line, len);
    }
};

class FileSink {
private:
    zod_log_file m_file;
    bool         m_open;
public:
    FileSink() ZOD_NOEXCEPT : m_file(), m_open(false) {}
    ~FileSink() ZOD_NOEXCEPT { this->close(); }

    FileSink(const FileSink &)            = delete;
    FileSink &operator=(const FileSink &) = delete;

    Result open(const char *path, zod_file_mode mode) ZOD_NOEXCEPT {
        if (this->m_open) {
            return Result::ErrExists;
        }

        Result result = static_cast<Result>(::zod_log_file_open(&this->m_file, path, mode));

        this->m_open  = result == Result::Ok;

        return result;
    }

    void close() ZOD_NOEXCEPT {
        if (!this->m_open) {
            return;
        }

        ::zod_log_file_close(&this->m_file);
        this->m_open = false;
    }

    bool is_open() const ZOD_NOEXCEPT { return this->m_open; }
};

}
}

#endif
#ifndef ZOD_CPP_SYS_MEM_HPP
#define ZOD_CPP_SYS_MEM_HPP

#include <climits>

namespace zod {
namespace mem {

namespace internal_base {

class ZOD_API MemPolicy {
private:
    const zod_mem_policy *m_policy;
    zod_mem_tag           m_tag;
public:
    constexpr MemPolicy(const zod_mem_policy *policy, const zod_mem_tag tag) ZOD_NOEXCEPT
        : m_policy(policy),
          m_tag(tag) {}

    void *alloc(const u32 size, const char *file = __builtin_FILE(),
                const int line = __builtin_LINE()) ZOD_NOEXCEPT;

    void *alloc_aligned(const u32 size, const u32 align, const char *file = __builtin_FILE(),
                        const int line = __builtin_LINE()) ZOD_NOEXCEPT;

    void *realloc(void *ptr, const u32 old_size, const u32 new_size,
                  const char *file = __builtin_FILE(),
                  const int   line = __builtin_LINE()) ZOD_NOEXCEPT;

    void free(void *ptr, const char *file = __builtin_FILE(),
              const int line = __builtin_LINE()) ZOD_NOEXCEPT;

    void free_sized(void *ptr, const u32 size, const char *file = __builtin_FILE(),
                    const int line = __builtin_LINE()) ZOD_NOEXCEPT;

    const zod_mem_policy *c_ptr() const ZOD_NOEXCEPT { return this->m_policy; }
};

class ZOD_API AreaBase {
private:
    zod_mem_area *m_area;
    zod_mem_tag   m_tag;
protected:
    AreaBase(const u32 capacity, const zod_mem_tag tag) ZOD_NOEXCEPT;
    ~AreaBase() ZOD_NOEXCEPT;
public:
    AreaBase(const AreaBase &)            = delete;
    AreaBase &operator=(const AreaBase &) = delete;

    AreaBase(AreaBase &&other) ZOD_NOEXCEPT;
    AreaBase &operator=(AreaBase &&other) ZOD_NOEXCEPT;

    explicit operator bool() const ZOD_NOEXCEPT { return this->m_area != nullptr; }

    void *alloc(const u32 size, const char *file = __builtin_FILE(),
                const int line = __builtin_LINE()) ZOD_NOEXCEPT;

    void *alloc_aligned(const u32 size, const u32 align, const char *file = __builtin_FILE(),
                        const int line = __builtin_LINE()) ZOD_NOEXCEPT;

    void *realloc(void *ptr, const u32 old_size, const u32 new_size,
                  const char *file = __builtin_FILE(),
                  const int   line = __builtin_LINE()) ZOD_NOEXCEPT;

    void reset() ZOD_NOEXCEPT;
};

}

class ZOD_API SystemHeapAllocator {
public:
    static zod_mem_allocator c_type() ZOD_NOEXCEPT;
};

template <u32 _max_each_ = 64 * ZOD_MB, typename _allocator_ = SystemHeapAllocator,
          u32 _align_ = ZOD_DEFAULT_ALIGN, zod_mem_tag _tag_ = ZOD_MEM_TAG_GENERAL>
class Heap {
private:
    internal_base::MemPolicy m_policy;

    static const zod_mem_policy *shared() ZOD_NOEXCEPT {
        static const zod_mem_policy policy = {
            .config = {
                .max_each = _max_each_,
                .align = _align_,
            },
            .allocator = _allocator_::c_type(),
            .id = ZOD_POLICY_GENERAL,
        };

        return &policy;
    }
public:
    Heap() ZOD_NOEXCEPT : m_policy(shared(), _tag_) {}

    constexpr explicit Heap(const zod_mem_policy *policy) ZOD_NOEXCEPT : m_policy(policy, _tag_) {}

    void *alloc(const u32 size, const char *file = __builtin_FILE(),
                const int line = __builtin_LINE()) ZOD_NOEXCEPT {
        return this->m_policy.alloc(size, file, line);
    }

    template <typename T>
    T *alloc(const u32 count, const char *file = __builtin_FILE(),
             const int line = __builtin_LINE()) ZOD_NOEXCEPT {
        if (count > UINT_MAX / sizeof(T)) {
            return nullptr;
        }

        return static_cast<T *>(
            this->m_policy.alloc_aligned(count * sizeof(T), alignof(T), file, line));
    }

    void *alloc_aligned(const u32 size, const u32 align, const char *file = __builtin_FILE(),
                        const int line = __builtin_LINE()) ZOD_NOEXCEPT {
        return this->m_policy.alloc_aligned(size, align, file, line);
    }

    void *realloc(void *ptr, const u32 old_size, const u32 new_size,
                  const char *file = __builtin_FILE(),
                  const int   line = __builtin_LINE()) ZOD_NOEXCEPT {
        return this->m_policy.realloc(ptr, old_size, new_size, file, line);
    }

    void free(void *ptr, const char *file = __builtin_FILE(),
              const int line = __builtin_LINE()) ZOD_NOEXCEPT {
        this->m_policy.free(ptr, file, line);
    }

    void free_sized(void *ptr, const u32 size, const char *file = __builtin_FILE(),
                    const int line = __builtin_LINE()) ZOD_NOEXCEPT {
        this->m_policy.free_sized(ptr, size, file, line);
    }

    const zod_mem_policy *c_ptr() const ZOD_NOEXCEPT { return this->m_policy.c_ptr(); }
};

#if ZOD_MEM_PASSTHROUGH

template <u32 _max_each_, u32 _align_, zod_mem_tag _tag_>
class Heap<_max_each_, SystemHeapAllocator, _align_, _tag_> {
public:
    Heap() ZOD_NOEXCEPT {}

    constexpr explicit Heap(const zod_mem_policy *) ZOD_NOEXCEPT {}

    void *alloc(const u32 size, const char * = nullptr, const int = 0) ZOD_NOEXCEPT {
        return ::zod_mem_pt_alloc(size, ZOD_ALIGN_POLICY);
    }

    template <typename T>
    T *alloc(const u32 count, const char * = nullptr, const int = 0) ZOD_NOEXCEPT {
        if (count > UINT_MAX / sizeof(T)) {
            return nullptr;
        }

        return static_cast<T *>(::zod_mem_pt_alloc(count * sizeof(T), alignof(T)));
    }

    void *alloc_aligned(const u32 size, const u32 align, const char * = nullptr,
                        const int = 0) ZOD_NOEXCEPT {
        return ::zod_mem_pt_alloc(size, align);
    }

    void *realloc(void *ptr, const u32 old_size, const u32 new_size, const char * = nullptr,
                  const int = 0) ZOD_NOEXCEPT {
        return ::zod_mem_pt_realloc(ptr, old_size, new_size, ZOD_ALIGN_POLICY);
    }

    void free(void *ptr, const char * = nullptr, const int = 0) ZOD_NOEXCEPT {
        ::zod_mem_pt_free(ptr);
    }

    void free_sized(void *ptr, const u32, const char * = nullptr, const int = 0) ZOD_NOEXCEPT {
        ::zod_mem_pt_free(ptr);
    }

    const zod_mem_policy *c_ptr() const ZOD_NOEXCEPT { return ::zod_mem_default_policy_get(); }
};
#endif

ZOD_API_VAR Heap<> SystemHeap;

template <u32 _capacity_, zod_mem_tag _tag_ = ZOD_MEM_TAG_AREA>
class Area : private internal_base::AreaBase {
public:
    Area() ZOD_NOEXCEPT : internal_base::AreaBase(_capacity_, _tag_) {}

    using internal_base::AreaBase::alloc;
    using internal_base::AreaBase::alloc_aligned;
    using internal_base::AreaBase::operator bool;
    using internal_base::AreaBase::realloc;
    using internal_base::AreaBase::reset;
};

}
}

#endif
#ifndef ZOD_CPP_SYS_MEM_HOOKS_HPP
#define ZOD_CPP_SYS_MEM_HOOKS_HPP

namespace zod {
namespace mem {

enum class MemRefuse {
    SizeZero    = ZOD_MEM_REFUSE_SIZE_ZERO,
    SizeEach    = ZOD_MEM_REFUSE_SIZE_EACH,
    AllocFailed = ZOD_MEM_REFUSE_ALLOC_FAILED,
};

template <class Derived>
class MemHooks {
public:
    static bool attach() ZOD_NOEXCEPT { return ::zod_mem_hooks_add(&c_hooks()); }

    static void detach() ZOD_NOEXCEPT { ::zod_mem_hooks_remove(&c_hooks()); }

    static void on_before_alloc(const zod_mem_policy *, unsigned int, unsigned int, zod_mem_tag,
                                const char *, int) {}
    static void on_alloc(const zod_mem_policy *, void *, unsigned int, unsigned int, zod_mem_tag,
                         const char *, int) {}
    static void on_after_alloc(const zod_mem_policy *, void *, unsigned int, zod_mem_tag,
                               const char *, int) {}

    static void on_before_realloc(const zod_mem_policy *, void *, unsigned int, zod_mem_tag,
                                  const char *, int) {}
    static void on_realloc(const zod_mem_policy *, void *, void *, unsigned int, unsigned int,
                           zod_mem_tag, const char *, int) {}
    static void on_after_realloc(const zod_mem_policy *, void *, unsigned int, zod_mem_tag,
                                 const char *, int) {}

    static void on_before_free(const zod_mem_policy *, void *, unsigned int, const char *, int) {}
    static void on_free(const zod_mem_policy *, void *, unsigned int, const char *, int) {}
    static void on_after_free(const zod_mem_policy *, void *, unsigned int, const char *, int) {}

    static void on_refuse(const zod_mem_policy *, MemRefuse, unsigned int, const char *, int) {}
private:
    static void c_before_alloc(const zod_mem_policy *policy, unsigned int size, unsigned int align,
                               zod_mem_tag tag, const char *file, int line) {
        Derived::on_before_alloc(policy, size, align, tag, file, line);
    }
    static void c_alloc(const zod_mem_policy *policy, void *ptr, unsigned int size,
                        unsigned int align, zod_mem_tag tag, const char *file, int line) {
        Derived::on_alloc(policy, ptr, size, align, tag, file, line);
    }
    static void c_after_alloc(const zod_mem_policy *policy, void *ptr, unsigned int size,
                              zod_mem_tag tag, const char *file, int line) {
        Derived::on_after_alloc(policy, ptr, size, tag, file, line);
    }

    static void c_before_realloc(const zod_mem_policy *policy, void *ptr, unsigned int size,
                                 zod_mem_tag tag, const char *file, int line) {
        Derived::on_before_realloc(policy, ptr, size, tag, file, line);
    }
    static void c_realloc(const zod_mem_policy *policy, void *old_ptr, void *new_ptr,
                          unsigned int old_size, unsigned int new_size, zod_mem_tag tag,
                          const char *file, int line) {
        Derived::on_realloc(policy, old_ptr, new_ptr, old_size, new_size, tag, file, line);
    }
    static void c_after_realloc(const zod_mem_policy *policy, void *ptr, unsigned int size,
                                zod_mem_tag tag, const char *file, int line) {
        Derived::on_after_realloc(policy, ptr, size, tag, file, line);
    }

    static void c_before_free(const zod_mem_policy *policy, void *ptr, unsigned int size,
                              const char *file, int line) {
        Derived::on_before_free(policy, ptr, size, file, line);
    }
    static void c_free(const zod_mem_policy *policy, void *ptr, unsigned int size, const char *file,
                       int line) {
        Derived::on_free(policy, ptr, size, file, line);
    }
    static void c_after_free(const zod_mem_policy *policy, void *ptr, unsigned int size,
                             const char *file, int line) {
        Derived::on_after_free(policy, ptr, size, file, line);
    }

    static void c_refuse(const zod_mem_policy *policy, zod_mem_refuse_reason reason,
                         unsigned int size, const char *file, int line) {
        Derived::on_refuse(policy, static_cast<MemRefuse>(reason), size, file, line);
    }

#define ZOD_MEM_HOOKS_SLOT(name)                       \
    if (&Derived::on_##name != &MemHooks::on_##name) { \
        hooks.on_##name = &c_##name;                   \
    }

    static zod_mem_hooks build() {
        zod_mem_hooks hooks = zod_mem_hooks();

        ZOD_MEM_HOOKS_SLOT(before_alloc)
        ZOD_MEM_HOOKS_SLOT(alloc)
        ZOD_MEM_HOOKS_SLOT(after_alloc)
        ZOD_MEM_HOOKS_SLOT(before_realloc)
        ZOD_MEM_HOOKS_SLOT(realloc)
        ZOD_MEM_HOOKS_SLOT(after_realloc)
        ZOD_MEM_HOOKS_SLOT(before_free)
        ZOD_MEM_HOOKS_SLOT(free)
        ZOD_MEM_HOOKS_SLOT(after_free)

        if (&Derived::on_refuse != &MemHooks::on_refuse) {
            hooks.on_refuse = &c_refuse;
        }

        return hooks;
    }

#undef ZOD_MEM_HOOKS_SLOT

    static const zod_mem_hooks &c_hooks() {
        static const zod_mem_hooks hooks = build();

        return hooks;
    }
};

}
}

#endif
#ifndef ZOD_CPP_SYS_PRINT_HPP
#define ZOD_CPP_SYS_PRINT_HPP

#include <cstdarg>
#include <utility>

namespace zod {

using SysSinkFn = zod_sys_sink_fn;

ZOD_INLINE void sys_set_sink(SysSinkFn sink) ZOD_NOEXCEPT { ::zod_sys_set_sink(sink); }

ZOD_INLINE int sys_vprint(const char *fmt, va_list args) ZOD_NOEXCEPT {
    return ::zod_sys_vprint(fmt, args);
}

template <class... Args>
ZOD_INLINE int sys_print(const char *fmt, Args &&...args) ZOD_NOEXCEPT {
    return ::zod_sys_print(fmt, std::forward<Args>(args)...);
}

template <class... Args>
ZOD_INLINE int sys_print_with_location(const char *file_name, const int line, const char *fmt,
                                       Args &&...args) ZOD_NOEXCEPT {
    return ::zod_sys_print_with_location(file_name, line, fmt, std::forward<Args>(args)...);
}

}

#endif
#ifndef ZOD_CPP_SYS_TIME_HPP
#define ZOD_CPP_SYS_TIME_HPP

namespace zod {

ZOD_INLINE zod_time_ns now_ns() ZOD_NOEXCEPT { return ::zod_time_now_ns(); }

ZOD_INLINE zod_time_ns ticks_ns() ZOD_NOEXCEPT { return ::zod_time_ticks_ns(); }

ZOD_INLINE zod_time_ns utc_ns() ZOD_NOEXCEPT { return ::zod_time_utc_ns(); }

}

#endif

#ifdef ZOD_MEM_KEYWORD_OVERRIDE
#ifndef ZOD_MEM_KEYWORD_OVERRIDE_DEFINE
#define ZOD_MEM_KEYWORD_OVERRIDE_DECL_ONLY
#endif
#ifndef ZOD_CPP_SYS_MEM_KEYWORD_OVERRIDE_HPP
#define ZOD_CPP_SYS_MEM_KEYWORD_OVERRIDE_HPP

#include <climits>
#include <cstddef>
#include <new>
#include <type_traits>

namespace zod {
namespace mem {
namespace internal_override {

template <typename T>
void *complete_object(T *ptr, std::true_type) {
    return dynamic_cast<void *>(ptr);
}

template <typename T>
void *complete_object(T *ptr, std::false_type) {
    return ptr;
}
}

template <typename T>
void del(T *ptr, const char *file = __builtin_FILE(), const int line = __builtin_LINE()) noexcept {
    if (!ptr) {
        return;
    }

    void *base = internal_override::complete_object(ptr, std::is_polymorphic<T>());
    ptr->~T();
#if ZOD_MEM_HOOKS
    SystemHeap.free(base, file, line);
#else
    (void)file;
    (void)line;
    ::operator delete(base);
#endif
}
}
}

#if ZOD_MEM_HOOKS

#ifndef ZOD_MEM_KEYWORD_OVERRIDE_DECL_ONLY

namespace zod {
namespace mem {
namespace internal_override {

inline void *must_alloc(const std::size_t size, const char *file, const int line) {
    if (size > UINT_MAX) {
        throw std::bad_alloc();
    }

    const u32 bytes = size ? static_cast<u32>(size) : 1u;
    void     *ptr   = SystemHeap.alloc(bytes, file, line);
    if (!ptr) {
        throw std::bad_alloc();
    }

    return ptr;
}
}
}
}

void *operator new(std::size_t size) {
    return zod::mem::internal_override::must_alloc(size, __builtin_FILE(), __builtin_LINE());
}

void *operator new[](std::size_t size) {
    return zod::mem::internal_override::must_alloc(size, __builtin_FILE(), __builtin_LINE());
}

void *operator new(std::size_t size, const char *file, int line) {
    return zod::mem::internal_override::must_alloc(size, file, line);
}

void *operator new[](std::size_t size, const char *file, int line) {
    return zod::mem::internal_override::must_alloc(size, file, line);
}

void operator delete(void *ptr) noexcept { zod::mem::SystemHeap.free(ptr); }
void operator delete(void *ptr, std::size_t) noexcept { zod::mem::SystemHeap.free(ptr); }
void operator delete[](void *ptr) noexcept { zod::mem::SystemHeap.free(ptr); }
void operator delete[](void *ptr, std::size_t) noexcept { zod::mem::SystemHeap.free(ptr); }

void operator delete(void *ptr, const char *file, int line) noexcept {
    zod::mem::SystemHeap.free(ptr, file, line);
}
void operator delete[](void *ptr, const char *file, int line) noexcept {
    zod::mem::SystemHeap.free(ptr, file, line);
}

#else

void *operator new(std::size_t size, const char *file, int line);
void *operator new[](std::size_t size, const char *file, int line);
void  operator delete(void *ptr, const char *file, int line) noexcept;
void  operator delete[](void *ptr, const char *file, int line) noexcept;

#endif

#define new new (__FILE__, __LINE__)

#endif

#endif
#endif
