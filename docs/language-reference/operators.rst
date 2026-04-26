Operators
=========

KukuLang uses English words for all operators. There are no symbols like ``+``, ``-``, or ``==``.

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

Comparison Operators
--------------------

Used in ``if`` and ``as_long_as`` conditions.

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
