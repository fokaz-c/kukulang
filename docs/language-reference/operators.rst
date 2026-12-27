Operators
=========

KukuLang uses English words for its binary operators: there is no ``+``, ``-`` or ``==`` between two values. The only symbols in expressions are the negation sign ``-`` and parentheses.

Arithmetic Operators
--------------------

.. list-table::
   :widths: 30 30 40
   :header-rows: 1

   * - Operator
     - Meaning
     - Example
   * - ``plus``
     - Addition
     - ``set total to a plus b as int``
   * - ``minus``
     - Subtraction
     - ``set diff to a minus b as int``
   * - ``times``
     - Multiplication
     - ``set area to width times height as int``
   * - ``divided_by``
     - Division
     - ``set half to total divided_by 2 as int``
   * - ``modulo``
     - Remainder of a division (``int`` only)
     - ``set rest to total modulo 2 as int``

``plus`` also joins two ``text`` values into a new one. To join text with another type, convert it with ``to_text``::

    set line to "score: " plus run to_text with score as text

Otherwise, both sides of an arithmetic operator must have the same type, either ``int`` or ``float``. ``modulo`` accepts only ``int``. Integer arithmetic wraps around on overflow.

Dividing an ``int`` by zero stops the program with ``kuku runtime error: division by zero`` and exit status 1. ``modulo`` by zero does the same with ``kuku runtime error: modulo by zero``.

Negation
--------

Put ``-`` in front of an ``int`` or ``float`` to negate it::

    set a to -5 as int
    set b to -a as int
    set c to -(a plus b) as int

``--`` always starts a comment, so write ``-(-a)`` to negate twice.

Comparison Operators
--------------------

A comparison produces a ``bool``. Both sides must have the same type. ``is`` and ``is_not`` work on every type except structs; ``is_greater_than`` and ``is_less_than`` work on ``int``, ``float`` and ``char``.

.. list-table::
   :widths: 30 70
   :header-rows: 1

   * - Operator
     - Meaning
   * - ``is``
     - Equal to
   * - ``is_not``
     - Not equal to
   * - ``is_greater_than``
     - Greater than
   * - ``is_less_than``
     - Less than

Example::

    if score is_greater_than 50 then
        print with "passed"
    end

Logical Operators
-----------------

.. list-table::
   :widths: 20 80
   :header-rows: 1

   * - Operator
     - Meaning
   * - ``and``
     - Both conditions must be true
   * - ``or``
     - At least one condition must be true
   * - ``not``
     - Inverts a boolean value

Example::

    if score is_greater_than 0 and score is_less_than 100 then
        print with "valid score"
    end

``and``, ``or`` and ``not`` work on ``bool`` values. ``and`` and ``or`` evaluate the right side only when it can change the result.

Precedence
----------

From loosest to tightest:

#. ``or``
#. ``and``
#. ``not``
#. ``is``, ``is_not``, ``is_greater_than``, ``is_less_than``
#. ``plus``, ``minus``
#. ``times``, ``divided_by``, ``modulo``
#. negation (``-``)

Binary operators on the same level group from left to right. ``not a is b`` means ``not (a is b)``.

Parentheses
-----------

Use parentheses to change the grouping::

    set n to (2 plus 3) times 4 as int

Each argument of a task call is a single value: a literal, a variable, a field, a call, or a negated value. Anything longer needs parentheses, and so does a call with arguments that is used with an operator::

    run countdown with (n minus 1)
    set r to (run add with 1, 2) plus 3 as int

Writing ``run countdown with n minus 1`` is a compile-time error.

A call inside an argument list takes the values that follow it, so parentheses show where its arguments end::

    run pair with (run say with 2), 4
