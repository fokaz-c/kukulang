project = "KukuLang"
author = "fokaz-c"
copyright = "2026, fokaz"
release = "1.0"

extensions = ["sphinx.ext.graphviz"]
graphviz_output_format = "svg"
# "::" blocks hold Kuku code or output, which must not be colored as Python
highlight_language = "text"
exclude_patterns = ["_build"]

html_theme = "sphinx_rtd_theme"
