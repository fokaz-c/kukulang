Types
=====

KukuLang is strongly typed. Every variable must be explicitly annotated with a type using the ``as`` keyword. The compiler will reject any program where types are missing or mismatched.

Built-in Types
--------------

.. list-table::
   :widths: 20 40 40
   :header-rows: 1

   * - Type
     - Description
     - Example
   * - ``int``
     - A whole number
     - ``set score to 100 as int``
   * - ``text``
     - A sequence of characters
     - ``set name to "Alice" as text``
   * - ``bool``
     - A true or false value
     - ``set is_done to false as bool``
   * - ``char``
     - A single character
     - ``set initial to 'A' as char``
   * - ``float``
     - A decimal number
     - ``set pi to 3.14 as float``

A ``char`` literal is one character between single quotes, such as ``'A'`` or ``'s'``.

Literal Limits
--------------

An ``int`` is 64 bits, from ``-9223372036854775808`` to
``9223372036854775807``. A literal outside that range is a compile-time error.

A ``char`` is a single byte, so non-ASCII characters such as ``é`` do not fit.

Escape Sequences
----------------

Text and char literals accept these escapes:

.. list-table::
   :widths: 20 80
   :header-rows: 1

   * - Escape
     - Meaning
   * - ``\n``
     - Newline
   * - ``\t``
     - Tab
   * - ``\\``
     - Backslash
   * - ``\"``
     - Double quote
   * - ``\'``
     - Single quote

A backslash before any other character is a compile-time error. A ``"`` in a char literal and a ``'`` in a text literal need no escape.

Struct Types
------------

Structs are user-defined types. A struct name can only be used to create a variable with ``new``, as below. Task parameters, return values, struct fields and copies such as ``set other to user as Human`` cannot use it yet::

    define Human with name(text), age(int)

    set user to new Human as Human

Fields within a struct are always accessed using possessive ``'s`` syntax::

    set user's age to 25 as int

Type Mismatches
---------------

Assigning a value of the wrong type is a compile-time error::

    set score to "hello" as int   -- ERROR: expected int, got text
    set name to 42 as text        -- ERROR: expected text, got int

No Implicit Conversions
-----------------------

KukuLang never converts types automatically, so ``int`` and ``float`` values cannot be mixed. Convert explicitly with the :doc:`built-in tasks <../stdlib/index>`::

    set half to (run to_float with count) divided_by 2.0 as float
