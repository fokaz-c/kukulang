# KukuLang

A C rewrite of [KukuLang](https://github.com/kuchuk-borom-debbarma/KukuLang-v2) that compiles to C.
Adds strong typing and mandatory type annotations to the original natural English syntax.

```
set name to "Alice" as text
set score to 100 as int
print with name
```

## Requirements

- A C11 compiler, such as `gcc` or `clang`
- `cmake` 3.25+
- `ninja`
- A POSIX system; only Linux has been tested
- AddressSanitizer, for debug builds (usually comes with the compiler)

`kukuc` uses no third-party libraries. The docs have the
[full dependency list](docs/getting-started/dependencies.rst).

## Build

Each workflow configures,
builds and runs the tests:

```bash
cmake --workflow --preset debug     # output in build/debug
cmake --workflow --preset release   # output in build/release
```

## Usage

```bash
./build/release/kukuc examples/hello-world.kuku -o hello.c
cc hello.c runtime/runtime.c -Iruntime -o hello
./hello
```

`kukuc` refuses `-o` when it names the input file, including through a link.
It cannot protect against shell redirection: `kukuc a.kuku > a.kuku` empties
the source before `kukuc` starts.

`cmake --install` puts `runtime.h` and `runtime.c` in
`<prefix>/share/kukuc/runtime`; use that directory in place of `runtime/`.

## Docs

Build the docs and serve them on http://127.0.0.1:8080:

```bash
scripts/docs.sh               # --port N to change the port, --build-only to skip serving
```

Needs `sphinx-build` and Graphviz (`dot`). The developer reference covers the
code layout and how the compiler works.
