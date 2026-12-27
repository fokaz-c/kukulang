Build and Test
==============

Needs ``cmake`` 3.25+, ``ninja`` and a C11 compiler. The docs also need ``sphinx-build``, Graphviz (``dot``) and ``python3``. See :doc:`../getting-started/dependencies` for the full list.

.. code-block:: bash

   # configure, build and test
   cmake --workflow --preset debug
   cmake --workflow --preset release

   # build and serve these docs
   scripts/docs.sh

Debug builds compile ``kukuc`` with AddressSanitizer. The unit tests are built without it.
