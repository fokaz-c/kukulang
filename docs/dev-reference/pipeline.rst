How the Compiler Works
======================

.. graphviz::

   digraph pipeline {
       rankdir=TB;
       node [shape=box, fontname="sans-serif", fontsize=10];
       edge [fontname="sans-serif", fontsize=9];

       src [label=".kuku file"];
       lexer [label="lexer.c"];
       parser [label="parser.c"];
       sema [label="sema.c"];
       cg [label="codegen_c.c"];
       c [label="C file"];
       cc [label="C compiler"];
       rt [label="runtime.c"];
       exe [label="executable"];

       { rank=same; src; lexer; parser; sema; }
       { rank=same; cg; c; cc; exe; }

       src -> lexer;
       lexer -> parser [label="tokens"];
       parser -> sema [label="AST"];
       sema -> cg [label="typed AST"];
       cg -> c;
       c -> cc;
       rt -> cc;
       cc -> exe;
   }

Lexer
-----

``lexer_next()`` returns one token per call. It first skips blanks and ``--`` comments, then reads punctuation, a literal, or a word that ``match_keyword()`` classifies.

- A line ends at LF, CRLF or a lone CR. Token line numbers matter: the parser uses them for ``give_back`` and ``otherwise if``.
- ``'s'`` is a char literal. ``'s`` on its own is the possessive.
- Escapes are resolved here, so a literal token holds the bytes it stands for. ``text_literal()`` in the backend quotes them again for C.
- Bad input becomes ``TOK_UNKNOWN``, and the parser reports it.
- ``token.val`` is heap allocated. Free it with ``token_free()``.

Parser
------

A hand-written recursive descent parser holding two tokens, ``current`` and ``peek``. ``parse_statement()`` picks a function from the first token.

.. graphviz::

   digraph calls {
       node [shape=box, fontname="sans-serif", fontsize=10];

       parse_program -> parse_statement;
       parse_statement -> "parse_var_decl\nparse_print\nparse_input";
       parse_statement -> "parse_if\nparse_loop\nparse_define";
       parse_statement -> "parse_task_call";
       "parse_if\nparse_loop\nparse_define" -> parse_body;
       parse_body -> parse_statement;
       "parse_var_decl\nparse_print\nparse_input" -> parse_expr;
       parse_expr -> parse_binary;
       parse_binary -> parse_primary;
       parse_task_call -> parse_argument;
       parse_argument -> parse_primary;
   }

Expressions use precedence climbing. ``precedence()`` ranks the binary operators, and ``parse_binary()`` loops while the next one binds tightly enough, which makes them left associative.

- A task argument is a single value. An operator right after the arguments is an error.
- ``parse_program()`` reports every syntax error, then returns ``NULL``. ``main`` stops there, so sema and the backend never see a broken tree.
- Recursion is limited to ``MAX_NESTING`` levels.

Error recovery
~~~~~~~~~~~~~~

After an error the parser sets ``panic``. While it is set nothing more is reported or consumed, and missing pieces become placeholder nodes. ``synchronize()`` then skips the rest of the line and clears it.

One mistake should give one message:

- A broken ``if``, ``as_long_as`` or ``define Task`` header still parses the body and takes its ``end``.
- A misspelled keyword on a line with ``then``, ``repeat`` or ``returning`` is treated as a block opener too.
- Lines that cannot start a statement (``plus ...``, ``as int``) are skipped with the bad line.
- The end of the file is reported once, however many blocks are open.

These are guesses about what was meant, so a later message can still be a result of an earlier mistake.

The AST
-------

One ``AstNode`` struct with a ``type`` tag and a union. See ``ast.h``. Two fields are easy to miss:

- ``ktype`` is filled in by sema on every expression.
- ``declares`` is set by sema when a ``set`` or ``input`` creates the variable.

The program node keeps its statements in ``task_def.body``. This line:

.. code-block:: text

   set x to 2 plus 3 times 4 as int

parses to:

.. graphviz::

   digraph ast {
       node [shape=box, fontname="sans-serif", fontsize=10];

       decl [label="VAR_DECL x : int"];
       plus [label="BIN_OP plus"];
       two [label="INT 2"];
       times [label="BIN_OP times"];
       three [label="INT 3"];
       four [label="INT 4"];

       decl -> plus;
       plus -> two;
       plus -> times;
       times -> three;
       times -> four;
   }

Semantic analysis
-----------------

``sema_check()`` walks the tree once and returns the number of errors.

- Variables live in a stack. A block records the depth and pops back to it at ``end``.
- ``find_def()`` searches the top level for tasks and structs, so they can be used before they are defined.
- A task body starts with an empty stack plus its parameters.
- A call to a built-in task is checked against ``builtins.c``. Its names are reserved.
- ``T_ERROR`` marks an expression that already failed, so one mistake gives one message.

The C backend
-------------

``codegen_c()`` writes, in order: a prelude of arithmetic helpers, struct types, task prototypes, task bodies, then ``main()`` with the top-level statements.

``value()`` emits the code for an expression and returns the number of the temporary holding the result. One operation per statement gives left to right evaluation, which C does not promise.

.. code-block:: c

   long long tmp1 = 2LL;
   long long tmp2 = 3LL;
   long long tmp3 = 4LL;
   long long tmp4 = kuku_mul(tmp2, tmp3);
   long long tmp5 = kuku_add(tmp1, tmp4);
   long long k_x = tmp5;

Kuku names are prefixed so they cannot collide with C: ``k_`` variables, ``f_`` fields, ``t_`` tasks and ``s_`` structs.

- ``and`` and ``or`` become an ``if``, so the right side is skipped when it cannot matter.
- ``otherwise if`` chains are written flat with a ``goto``, to avoid deep nesting.
- Integer ``+ - *`` wrap. Division and modulo by zero stop the program.
- ``plus`` on text calls ``kuku_text_concat()``. A built-in task calls its runtime function.
- Text is reference counted, so a compiled program frees it while it runs. See :doc:`extending`.

Errors and exit codes
---------------------

.. list-table::
   :widths: 60 40
   :header-rows: 1

   * - Situation
     - Exit status
   * - Wrong arguments, or ``-o`` names the input
     - 2
   * - Unreadable file, syntax error, type error, write failure
     - 1
   * - Runtime error in a compiled program
     - 1
