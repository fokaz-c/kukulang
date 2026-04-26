# KukuLang

A C rewrite of [KukuLang](https://github.com/kuchuk-borom-debbarma/KukuLang-v2) that compiles to LLVM IR.
Adds strong typing and mandatory type annotations to the original natural English syntax.

```
set name to "Alice" as text
set score to 100 as int
print with name
```

## Requirements

- `clang` 14+
- `llvm` tools
- `cmake` 3.20+

## Build

```bash
mkdir build && cd build
cmake ..
cmake --build .
```

## Usage

```bash
./kukuc hello.kuku -o hello.ll
clang hello.ll runtime/runtime.c -o hello
./hello
```

## Docs

Generate and view docs locally:

```bash
cd docs
sphinx-build -b html . _build/html
cd _build/html
python -m http.server 8080
```

Then open `http://localhost:8080` in your browser.
