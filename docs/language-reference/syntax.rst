Syntax
======

Comments
--------

Comments begin with ``--`` and continue to the end of the line::

    -- this is a comment
    set score to 100 as int  -- inline comment

Variables
---------

Variables are declared with ``set``, assigned with ``to``, and annotated with ``as``::

    set score to 100 as int
    set name to "Alice" as text
    set is_done to false as bool

``set`` on an existing variable assigns a new value, which must have the variable's type.

Every ``set`` statement requires an ``as type`` annotation. There are no exceptions.

Input
-----

Read user input into a variable::

    input into age as int
    input into name as text

The ``as type`` annotation tells KukuLang how to interpret the raw input.

Print
-----

Print a value or variable to the console::

    print with score
    print with "hello world"

Structs
-------

Define a struct with named, typed fields::

    define Human with name(text), age(int)

Create an instance and access fields using possessive ``'s`` syntax::

    set user to new Human as Human
    set user's name to "Alice" as text
    set user's age to 30 as int
    print with user's name

Tasks (Functions)
-----------------

Define a task with ``define Task``::

    define Task greet returning nothing
        print with "hello"
    end

    run greet

Tasks can accept parameters and return values::

    define Task add with a(int), b(int) returning int
        give_back a plus b
    end

    set result to run add with 3, 5 as int

Call a task with ``run``. The arguments follow ``with``, separated by commas. Each one is a single value, so put parentheses around expressions such as ``(n minus 1)``. When one call is an argument of another, use parentheses to show where its arguments end::

    set total to run add with (run add with 1, 2), 3 as int

A task sees only its parameters and its own variables, not the variables at the top level. ``define`` is only allowed at the top level.

Syntax Errors
-------------

The compiler reports all the syntax errors it finds, one per line, and writes no output::

    line 1: expected 'to', got number '1'
    line 3: expected 'with', got number '2'

Type errors are checked only once the syntax is correct. Blocks and expressions can be nested 10000 levels deep.
