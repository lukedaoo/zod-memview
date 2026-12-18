# zod-memview

A set of tools to view and track your memory, built on top of [zod-corelib](../zod-corelib).

Today it has one tool: `zlog-viewer`, which prints a memory log (`.zlog`) as text.

## Motivation

zod-corelib memtrack records every allocation, reallocation and free as a compact binary log. That keeps the cost of recording low, but you can't read the file.

zod-memview turns the log into something you can look at:

- See where memory goes: which file, thread, tag and allocator (policy, such as an area) made each call.
- Search and compare logs with ordinary tools (`rg`, `diff`), since each record is one text line.
- Check what the recorder wrote, and spot a damaged or cut log.

It is the first step toward live tracking tools. The viewer reads the same log format they will use.

## Dependencies

- A C99 compiler: `gcc` or `clang`. `build.c` picks one by macro.
- `pthread` (Linux, macOS). `ws2_32` on Windows. Windows and macOS are untested.
- zod-corelib, vendored as one amalgam in `thirdparty/zod-corelib/` (`zod.c`, `zod.h`).

To update the vendored copy you also need `python3`, `git` and `tar`:

```sh
scripts/vendor-corelib.sh                 # committed HEAD of ../zod-corelib
scripts/vendor-corelib.sh --worktree      # include uncommitted corelib files
scripts/vendor-corelib.sh --ref v1.2      # another ref
```

`thirdparty/zod-corelib/VERSION` records which revision is vendored.

## Build

No build tool. Compile `build.c` once, then run it:

```sh
cc -o nob build.c
./nob          # builds into build/
./nob test     # builds and runs tests/zlog_dump_test.c
```

## zlog-viewer

Reads a `.zlog` and prints one line per record.

```sh
./build/zlog-viewer <log.zlog>                 # to the console
./build/zlog-viewer <log.zlog> --out <file>    # to a text file
./build/zlog-viewer --help
```

`--out` must not be the input file.

### Output

```
HELLO   version=0x0100 byte_order=little event_size=64 utc=2026-12-18T01:45:07.225868880Z
FILE    id=1 "memtrack_minimal_client.c"
THREAD  id=0 "memtrack_minima"
TAG     id=0 "GENERAL"
POLICY  id=0 kind=general "general"
BATCH   events=8 packed
  +0.000021891 t=memtrack_minima ALLOC   ptr=0x55a57e82f010 size=32 align=16 memtrack_minimal_client.c:44 tag=GENERAL policy=general
DROP    thread=all count=12 time=+0.004000000
```

- The log names things the first time they are used, so `FILE`, `THREAD`, `TAG` and `POLICY`
  lines appear in the middle of the dump, always before the first event that uses them.
- Event time is seconds since the start of the log.
- An id that no message named prints as `file#N`, `#N` (thread, tag, policy).
- `FILE` is the base name of the source file, without its directory.
- Policy `kind` is `general` (default heap), `area` or `user`.

### Exit codes

| Code | Meaning                                                                                           |
| ---- | ------------------------------------------------------------------------------------------------- |
| 0    | Dumped. Also for an empty log and for a log cut inside a message (`# truncated: ...` is printed). |
| 1    | Bad arguments, cannot open the input, cannot write the output, or read error.                     |
| 2    | Damaged log (`ERROR   damaged log at message N: ...`).                                            |

## Try it

`dummy/example.zlog` is an example mem log files.

```sh
./build/zlog-viewer dummy/example.zlog | less
```

To record a new one, run the corelib examples `memtrack_minimal_server <port>` and then
`memtrack_minimal_client 127.0.0.1 <port>`. The client writes `memtrack_minimal.zlog`.

## Layout

| Path                        | What                                                          |
| --------------------------- | ------------------------------------------------------------- |
| `zlog-viewer.c`             | The viewer. One file: prototypes, `main`, then the functions. |
| `build.c`                   | The build program.                                            |
| `tests/`                    | Tests for the viewer.                                         |
| `scripts/vendor-corelib.sh` | Updates `thirdparty/zod-corelib/`.                            |
| `dummy/`                    | Sample logs.                                                  |

## AI usage

AI is used to speed up the work. The architecture, the design and a significant amount of the code are by me (LD), by hand.

## License

MIT. See [LICENSE](LICENSE). The vendored zod-corelib in `thirdparty/zod-corelib/` is MIT too, with its own `LICENSE`.
