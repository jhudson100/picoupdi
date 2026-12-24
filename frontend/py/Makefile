# Copyright (c) 2026 J Hudson
# See the LICENSE file for more information.


check:
	@mypy $(wildcard *.py)

dist: clean
	python -m zipapp . -o ../../picoupdi.pyz 

clean:
	-/bin/rm -r __pycache__ .mypy_cache
