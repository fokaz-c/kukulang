Your First Program
==================

Create a file called ``hello.kuku``::

    set message to "Hello, World!" as text
    print with message

Compile and run it::

    ./kukuc hello.kuku -o hello.c
    cc hello.c runtime/runtime.c -Iruntime -o hello
    ./hello

``kukuc`` translates the program to C, and your C compiler builds the executable. ``-Iruntime`` tells it where to find ``runtime.h``.

You should see::

    Hello, World!

What's happening here?

- ``set message to "Hello, World!" as text`` — declares a variable named ``message`` of type ``text`` with the value ``"Hello, World!"``.
- ``print with message`` — prints the value of ``message`` to the console.

Every variable in KukuLang requires an explicit type annotation using ``as``. This is intentional — it helps you understand exactly what kind of data you are working with.
