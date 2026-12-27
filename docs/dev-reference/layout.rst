Code Layout
===========

.. code-block:: text

   kukulang/
   ├── src/                  the compiler (builds the kukuc binary)
   │   ├── main.c            command line, file handling, AST dump
   │   ├── lexer.[ch]        source text to tokens
   │   ├── parser.[ch]       tokens to AST, and ast_free()
   │   ├── ast.h             node and type definitions
   │   ├── sema.[ch]         type and scope checking
   │   ├── builtins.[ch]     the table of built-in tasks
   │   ├── codegen.h         backend interface
   │   └── codegen_c.c       AST to C11
   ├── runtime/              linked into every compiled Kuku program
   │   └── runtime.[ch]      print, input, text, conversions
   ├── tests/
   │   ├── test.h            the CHECK macros
   │   ├── test_*.c          unit tests: lexer, parser, sema, runtime
   │   ├── programs/         .kuku programs and their .expected output
   │   ├── run_program.cmake compile, run and compare one program
   │   ├── bounded.cmake     a long loop in a small address space
   │   └── driver_checks.cmake  command line behaviour
   ├── examples/             sample programs, also used as tests
   ├── docs/                 this site
   ├── scripts/docs.sh       build and serve the docs
   ├── CMakeLists.txt        targets and test registration
   └── CMakePresets.json     debug and release workflows

What depends on what
--------------------

.. graphviz::

   digraph modules {
       rankdir=LR;
       node [shape=box, fontname="sans-serif", fontsize=10];

       main -> lexer;
       main -> parser;
       main -> sema;
       main -> codegen_c;
       parser -> lexer;
       parser -> "ast.h";
       sema -> "ast.h";
       sema -> builtins;
       codegen_c -> builtins;
       codegen_c -> "ast.h";
       "generated .c" -> "runtime.h";
       codegen_c -> "generated .c" [style=dashed, label="writes"];
   }

The compiler and the runtime share no code. ``kukuc`` never links ``runtime.c``; the C it writes does.

Build targets
-------------

.. list-table::
   :widths: 25 75
   :header-rows: 1

   * - Target
     - Contents
   * - ``kukuc``
     - ``src/*.c``
   * - ``kukuruntime``
     - ``runtime/runtime.c``, as a static library used by ``test_runtime``
   * - ``test_lexer``, ``test_parser``, ``test_sema``
     - the test file plus ``lexer.c``, ``parser.c``, ``sema.c`` and ``builtins.c``
   * - ``memory_*`` tests
     - the same programs under AddressSanitizer and UBSan, failing on leaks; only where the C compiler has them
   * - ``program_*`` tests
     - run ``kukuc``, compile the output with ``runtime.c``, run it, compare
