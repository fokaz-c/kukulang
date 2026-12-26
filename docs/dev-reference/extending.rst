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

The standard library
--------------------

.. note::

   **Planned. None of this exists yet.** This is the intended design, so that current changes leave room for it.

The idea is built-in tasks, called like user tasks, with no new syntax:

.. code-block:: text

   set roll to run random with 10 as int

.. graphviz::

   digraph stdlib {
       rankdir=LR;
       node [shape=box, fontname="sans-serif", fontsize=10];

       call [label="run random with 10"];
       table [label="table of built-ins\n(new, planned)", style=dashed];
       sema [label="sema.c\nchecks the call"];
       cg [label="codegen_c.c\nemits the C call"];
       lib [label="runtime\nC function", style=dashed];

       call -> sema -> cg -> lib;
       table -> sema [style=dashed];
       table -> cg [style=dashed];
   }

What has to change:

1. **One table of built-ins** giving each name, parameter types, return type and C function. Sema and the backend should both read it.
2. **Sema.** ``check_call()`` looks only for user tasks through ``find_def()``. It needs to check the table too.
3. **Backend.** ``call()`` always writes ``t_<name>``. A built-in needs its C name.
4. **Runtime.** Add the C functions. A new ``.c`` file must also be added to the ``kukuruntime`` library and the ``install`` rule in ``CMakeLists.txt``, to the compile command in ``tests/run_program.cmake`` and ``tests/driver_checks.cmake``, and to the command in ``README.md``.
5. **Docs** in :doc:`../stdlib/index`, plus tests.

Still to be decided:

- What happens when a user task has the same name as a built-in.
- Whether built-ins are always available or must be imported.
- Who frees text that a built-in allocates. Text from ``input`` is never freed today.
