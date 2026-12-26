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

Generate and view docs locally:

```bash
cd docs
sphinx-build -b html . _build/html
cd _build/html
python -m http.server 8080
```

Then open `http://localhost:8080` in your browser.
