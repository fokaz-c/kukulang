Control Flow
============

Conditionals
------------

Use ``if`` / ``otherwise`` / ``end`` for branching::

    if score is_greater_than 50 then
        print with "passed"
    otherwise
        print with "failed"
    end

The ``otherwise`` block is optional::

    if is_done is true then
        print with "all done"
    end

The condition must be a ``bool``. A variable declared inside a block is not visible after it.

Chaining Conditions
~~~~~~~~~~~~~~~~~~~

Write ``otherwise if`` on one line to test another condition. The whole chain has a single ``end``::

    if score is_greater_than 80 then
        print with "great"
    otherwise if score is_greater_than 50 then
        print with "passed"
    otherwise
        print with "failed"
    end

If ``if`` is on a later line than ``otherwise``, it starts a nested block that needs its own ``end``::

    if is_done then
        print with "all done"
    otherwise
        if score is 0 then
            print with "not started"
        end
    end

Loops
-----

Use ``as_long_as`` to repeat a block while a condition holds::

    set count to 0 as int

    as_long_as count is_not 10 repeat
        print with count
        set count to count plus 1 as int
    end

The loop checks the condition before each iteration. If the condition is false from the start, the block never runs.

Early Return from Tasks
-----------------------

Use ``give_back`` to return a value from a task::

    define Task square with n(int) returning int
        give_back n times n
    end

A task with a return type must reach a ``give_back`` on every path, otherwise the compiler rejects it.

For tasks that return ``nothing``, simply reach the ``end`` or use ``give_back`` with no value. The value has to start on the same line as ``give_back``; anything on a later line is a separate statement::

    define Task greet returning nothing
        print with "hello"
        give_back
    end
