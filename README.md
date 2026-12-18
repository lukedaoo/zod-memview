# zod-memview

A set of tools to view and track your memory, built on top of zod-corelib, my custom library.

Today it has two tools: `zlog-viewer` prints a memory log (`.zlog`) as text, and `example-server` receives logs from running programs over TCP and prints them.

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
    max_clients 3      // 1 to 3
}
```

The server listens on every interface. Stop it with Ctrl-C.

To try it, send the sample log from another terminal:

```sh
python3 -c "import socket; s=socket.create_connection(('127.0.0.1',7792)); s.sendall(open('misc/dummy/example.zlog','rb').read()); s.close()"
```

Output is the `zlog-viewer` text, with a `# client N` line whenever the client changes (`CONNECTED`, `CLOSED`, `CUT`, `DAMAGED`, `REFUSED`).

## Layout

| Path | What |
| --- | --- |
| `memview.h`, `memview_dump.c`, `memview_server.c` | The container: the functions the tools call (`memview_dump`, `memview_server_start`). |
| `tools/` | Programs built on `memview`: `zlog-viewer`, `example-server`. |
| `lib/` | Header-only libraries: `zlog_text.h` turns messages into text. |
| `server/` | `tcp_server`: one thread per client, each message goes to a callback. |
| `app/` | The app (later). |
| `misc/` | `assets/`, `dummy/` (sample logs), `scripts/`. |
| `tests/` | Tests, run with `./nob test`. |
| `server.config.zcf` | Config for `example-server`. |

## AI usage

AI is used to speed up the work. The architecture, the design and a significant amount of the code are by me (LD), by hand.

## License

MIT. See [LICENSE](LICENSE).
