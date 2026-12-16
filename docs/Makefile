.PHONY: html api-check clean

PYTHON ?= python3
html: api-check
	sphinx-build -E -W -b html . _build/html

api-check:
	doxygen Doxyfile
	$(PYTHON) tools/check_platform_api.py

clean:
	$(RM) -r _build
