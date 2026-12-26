Developer Reference
===================

How the ``kukuc`` compiler is put together, for people changing it.

.. toctree::
   :maxdepth: 2

   layout
   pipeline
   extending

Build and test
--------------

Needs ``cmake`` 3.25+, ``ninja`` and a C11 compiler. The docs also need ``sphinx-build`` and Graphviz (``dot``).

.. code-block:: bash

   cmake --workflow --preset debug     # configure, build, test
   cmake --workflow --preset release
   scripts/docs.sh                     # build these docs and serve them

Debug builds compile ``kukuc`` with AddressSanitizer. The unit tests are built without it.
