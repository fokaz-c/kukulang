Your First Program
==================

Build the compiler first. Install the :doc:`dependencies`, then run::

    git clone https://github.com/fokaz-c/kukulang.git
    cd kukulang
    cmake --workflow --preset release

The compiler is now at ``build/release/kukuc``. Stay in the ``kukulang`` directory for the next steps.

Create a file called ``hello.kuku``::

    set message to "Hello, World!" as text
    print with message

Compile and run it::

    ./build/release/kukuc hello.kuku -o hello.c
    cc hello.c runtime/runtime.c -Iruntime -o hello
    ./hello

``kukuc`` translates the program to C, and your C compiler builds the executable. ``-Iruntime`` tells it where to find ``runtime.h``.

You should see::

    Hello, World!

How it works
------------

``set message to "Hello, World!" as text`` declares a ``text`` variable named ``message``. ``print with message`` prints its value.

Every variable needs a type, written after ``as``.
