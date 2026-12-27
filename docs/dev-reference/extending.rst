Extending the Compiler
======================

Adding a language feature
-------------------------

Work down the pipeline, adding a test at each step.

.. list-table::
   :widths: 25 75
   :header-rows: 1

   * - File
     - What to add
   * - ``lexer.[ch]``
     - the token and its keyword
   * - ``parser.c``
     - the syntax, its spelling in ``token_spelling()``, and freeing in ``ast_free()``
   * - ``ast.h``, ``main.c``
     - a new node type if needed, and its ``--ast`` printing
   * - ``sema.c``
     - type and scope rules
   * - ``codegen_c.c``
     - the C to emit
   * - ``tests/``, ``docs/``
     - unit tests, a program with expected output, the reference page

To add a program test, put the ``.kuku`` file in ``examples/`` or ``tests/programs/``, its output followed by ``exit=<status>`` in ``tests/programs/<name>.expected``, and the name in the ``foreach`` in ``CMakeLists.txt``. A ``<name>.in`` file is fed to standard input.

Adding a second backend
-----------------------

Put it beside ``codegen_c.c`` with its own function in ``codegen.h``. The program tests give the expected behaviour to match.

Built-in tasks
--------------

Built-in tasks are called like user tasks, with no new syntax. ``src/builtins.c`` holds the one table of them, giving each name, parameter type, return type and C function. A name that accepts several types has one row for each.

.. graphviz::

   digraph stdlib {
       rankdir=LR;
       node [shape=box, fontname="sans-serif", fontsize=10];

       call [label="run to_int with s"];
       table [label="builtins.c"];
       sema [label="sema.c\nchecks the call"];
       cg [label="codegen_c.c\nemits the C call"];
       lib [label="runtime.c\nC function"];

       call -> sema -> cg -> lib;
       table -> sema;
       table -> cg;
   }

To add one:

1. Add its rows to ``src/builtins.c``. Sema reserves the name and checks calls from the table. Every built-in takes one argument; one that takes more needs the table, ``check_builtin_call()`` and ``call()`` extended.
2. Add the C function to ``runtime/runtime.[ch]``. A new ``.c`` file must also be added to the ``kukuruntime`` library and the ``install`` rule in ``CMakeLists.txt``, to the compile command in ``tests/run_program.cmake`` and ``tests/driver_checks.cmake``, and to the command in ``README.md``.
3. Document it in :doc:`../stdlib/index` and add tests.

Text memory
~~~~~~~~~~~

Text in a compiled program is immutable and reference counted. The count sits just before the first character. A cycle cannot form, because text holds no references.

A runtime function that creates text must get it from ``kuku_text_alloc()`` in ``runtime.c``, which returns it with one reference for the caller. A function that takes text only reads it and releases nothing. Text literals and empty struct fields are static, declared with ``KUKU_LITERAL``, and are never counted or freed. Never pass a plain C string to ``kuku_text_retain()`` or ``kuku_text_release()``.

The generated code follows these rules:

- A text temporary, variable and struct field each own one reference.
- Storing a temporary moves its reference, and releases what was stored there before.
- Operators, ``print`` and built-in tasks borrow their operands. The temporary is released right after.
- A user task takes over its arguments' references. ``give_back`` hands one to the caller.
- Variables are released where their block ends and before ``give_back``.

A runtime error exits without releasing anything.