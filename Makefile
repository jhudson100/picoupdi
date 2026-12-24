all:

dist:
	$(MAKE) -C frontend/py dist
	$(MAKE) -C backend/c dist
