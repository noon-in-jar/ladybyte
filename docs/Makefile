.PHONY: html clean
html:
	doxygen Doxyfile
	sphinx-build -E -W -b html . _build/html

clean:
	$(RM) -r _build
