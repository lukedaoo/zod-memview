# zod-memview

A set of tools to view and track your memory, built on top of zod-corelib, my custom library.

Tools:

- `zlog-viewer`: memory log (`.zlog`) to text
- `example-server`: receives logs over TCP, prints them live
- `example-client`: tracks its own allocations, sends a batch to the server every few seconds

## Motivation

zod-corelib memtrack records every allocation, reallocation and free as a compact binary log. 
That keeps recording cheap, but you can't read the file. 
`zlog-viewer` shows where memory goes (file, thread, tag, allocator), one line per record, so you can search and compare logs with `rg` and `diff`.

## Dependencies

- `gcc` or `clang` (C99), and `pthread` (`ws2_32` on Windows). Windows and macOS are untested.
- zod-corelib, vendored as one amalgam in `thirdparty/zod-corelib/`. Update it with `misc/scripts/vendor-corelib.sh` (needs `python3`, `git`, `tar`).

## Build

```sh
cc -o nob build.c
./nob          # builds into build/
./nob test     # runs tests/
```

## zlog-viewer

```sh
./build/zlog-viewer <log.zlog>                 # to the console
./build/zlog-viewer <log.zlog> --out <file>    # to a text file
```

`misc/dummy/example.zlog` is a sample log. Its dump:

![zlog-viewer output](misc/assets/out.png)

Exit code: 0 dumped (also an empty or cut log), 1 bad arguments or file error, 2 damaged log.

## example-server

Listens for programs that send their memtrack log over TCP and prints each client's messages as text, live.

```sh
./build/example-server                      # reads server.config.zcf
./build/example-server --config <file>
```

`server.config.zcf` (a missing file means the defaults):

```
server {
    port 7792          // 0 picks a free port
    max_clients 3      // 1 to 8
}
```

The server listens on every interface. Stop it with Ctrl-C.

Three clients, `interval_ms 2000`, `max_events 8`:

![example-server with three clients](misc/assets/example-server.gif)

To try it, send the sample log from another terminal:

```sh
python3 -c "import socket; s=socket.create_connection(('127.0.0.1',7792)); s.sendall(open('misc/dummy/example.zlog','rb').read()); s.close()"
```

Output is the `zlog-viewer` text, with a `# client N` line whenever the client changes (`CONNECTED`, `CLOSED`, `CUT`, `DAMAGED`, `REFUSED`).

## example-client

Tracks its own allocations and sends them to `example-server`. It uses corelib only, and is built with memtrack on.

```sh
./build/example-client                               # reads client.config.zcf
./build/example-client --config <file> --name <name>
```

![example-client output](misc/assets/example-client.png)

`client.config.zcf`:

```
client {
    host 127.0.0.1
    port 7792
    interval_ms 5000     // events are sent once per interval
    max_events 1024      // per thread per interval, a power of two. The rest is dropped
    min_size 0           // ignore allocations below this many bytes
    sample_every 1       // keep 1 block in N
    run_seconds 0        // 0 = until Ctrl-C
}
```

- Start `example-server` first. Without it the client prints `cannot connect` and exits 1.
- `--name` is the thread name on the client's event lines (`t=<name>`), so you can tell clients apart.
- Nothing is sent between intervals. At each `interval_ms` everything waiting goes out, in batches of up to 8 events.
- At most `max_events` events per thread per interval. The rest are dropped, and the server prints a `DROP` line with the count.
- A slow server never blocks the client. A full socket drops the batch and counts it.
- Stops on Ctrl-C or after `run_seconds`, then sends the last events. The server sees `CLOSED`.

Memtrack is one per process, so three clients are three processes:

```sh
./build/example-server &
for n in a b c; do ./build/example-client --name $n & done
```

## Layout

| Path | What |
| --- | --- |
| `memview/` | The container: the functions the tools call (`memview_dump`, `memview_server_start`), and `memview_config` which reads a ZCF config file (used by the server and the client). |
| `tools/` | Programs: `zlog-viewer`, `example-server`, `example-client`. |
| `lib/` | Header-only libraries: `zlog_text.h` turns messages into text. |
| `server/` | `tcp_server`: one thread per client, each message goes to a callback. |
| `app/` | The app (later). |
| `misc/` | `assets/`, `dummy/` (sample logs), `scripts/`. |
| `tests/` | Tests, run with `./nob test`. |
| `server.config.zcf`, `client.config.zcf` | Config for `example-server` and `example-client`. |

## AI usage

AI is used to speed up the work. The architecture, the design and a amount of the code are by me (LD).

## License

MIT. See [LICENSE](LICENSE).
