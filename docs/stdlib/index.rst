Standard Library
================

Built-in tasks are called with ``run``, like your own tasks, and need no import.

Type Conversion
---------------

.. list-table::
   :widths: 20 30 15 35
   :header-rows: 1

   * - Task
     - Accepts
     - Returns
     - Example
   * - ``to_int``
     - ``float``, ``text``
     - ``int``
     - ``set n to run to_int with "42" as int``
   * - ``to_float``
     - ``int``, ``text``
     - ``float``
     - ``set x to run to_float with n as float``
   * - ``to_text``
     - ``int``, ``float``, ``bool``, ``char``
     - ``text``
     - ``set s to run to_text with n as text``

These three names are reserved: defining a task with one of them is a compile-time error.

``to_int`` drops the fraction of a ``float``, so ``3.9`` gives ``3`` and ``-3.9`` gives ``-3``. ``to_text`` writes a value the way ``print`` does. Text is read by the same rules as ``input``: surrounding whitespace is allowed, and ``inf`` and ``nan`` are not numbers.

A conversion that cannot succeed stops the program with exit status 1 and one of these messages:

.. code-block:: text

   kuku runtime error: invalid int text: "twelve"
   kuku runtime error: invalid float text: "abc"
   kuku runtime error: float to int out of range

As with any call, an argument longer than one value needs parentheses, and so does a call used on the left of an operator::

    set a to run to_text with (n plus 1) as text
    set b to (run to_text with n) plus " points" as text

.. note::

   Math functions and more text manipulation are planned.
