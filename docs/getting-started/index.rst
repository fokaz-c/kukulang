Getting Started
===============

Dependencies
------------

``kukuc`` uses no third-party libraries. These tools are needed:

.. list-table::
   :widths: 30 70
   :header-rows: 1

   * - Dependency
     - Needed for
   * - A POSIX system
     - Building ``kukuc``. Only Linux has been tested.
   * - A C11 compiler, such as ``gcc`` or ``clang``
     - Building ``kukuc``, and compiling the C it generates
   * - ``cmake`` 3.25 or later
     - The build presets and tests
   * - ``ninja``
     - The generator the presets use
   * - AddressSanitizer library
     - Debug builds. It usually comes with the compiler.
   * - UndefinedBehaviorSanitizer library
     - Optional. The ``memory_*`` tests are skipped without it.
   * - ``sh``
     - The ``bounded_memory`` test
   * - ``sphinx-build``, Graphviz (``dot``) and ``python3``
     - Optional, only for ``scripts/docs.sh``

A compiled Kuku program needs only a C11 compiler and the ``runtime/`` files.

.. toctree::
   :maxdepth: 2

   your-first-program
