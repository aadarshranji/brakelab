FAKE QNX headers for syntax checking on Linux ONLY.
They declare the QNX API names/signatures (from the QNX 8.0 docs, best effort)
so `gcc -fsyntax-only -D__QNX__` can catch typos in src/qnx/*.c.
They do NOT implement anything and are NEVER used by `make qnx` (qcc uses the
real SDP headers). If a real qcc build disagrees with these, the real one wins.
