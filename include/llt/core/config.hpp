#pragma once
// Build-target switches.
// LLT_HAS_THREADS is 0 for single-threaded WebAssembly (wasm32-wasi without
// threads), where <thread> is unavailable. The cooperative pipeline mode still works.
#if defined(__wasi__) && !defined(_REENTRANT)
#define LLT_HAS_THREADS 0
#else
#define LLT_HAS_THREADS 1
#endif
