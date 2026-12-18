# zod-memview

A set of tools to view and track your memory, built on top of zod-corelib, my custom library.

Today it has one tool: `zlog-viewer`, which prints a memory log (`.zlog`) as text.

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

## Layout

| Path | What |
| --- | --- |
| `memview.h`, `memview-dump.c` | The container: the functions the tools call (`memview_dump`). |
| `tools/` | Programs built on `memview`: `zlog-viewer`. |
| `lib/` | Header-only libraries: `zlog-text.h` turns messages into text. |
| `server/` | The TCP server for incoming clients (not built yet). |
| `app/` | The app (later). |
| `misc/` | `assets/`, `dummy/` (sample logs), `scripts/`. |
| `tests/` | Tests, run with `./nob test`. |

## AI usage

AI is used to speed up the work. The architecture, the design and a significant amount of the code are by me (LD), by hand.

## License

MIT. See [LICENSE](LICENSE).
