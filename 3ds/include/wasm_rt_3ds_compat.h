/* Nintendo 3DS (newlib) compatibility shims for WABT wasm2c runtime */
#pragma once
#include <setjmp.h>

#ifdef __3DS__
#ifndef WASM_RT_USE_MMAP
#define WASM_RT_USE_MMAP 0
#endif
#ifndef WASM_RT_USE_SEGUE
#define WASM_RT_USE_SEGUE 0
#endif
#ifndef WASM_RT_USE_STACK_DEPTH_COUNT
#define WASM_RT_USE_STACK_DEPTH_COUNT 1
#endif
#ifndef WASM_RT_INSTALL_SIGNAL_HANDLER
#define WASM_RT_INSTALL_SIGNAL_HANDLER 0
#endif
#ifndef sigjmp_buf
#define sigjmp_buf jmp_buf
#endif
#ifndef sigsetjmp
#define sigsetjmp(buf, savesigs) setjmp(buf)
#endif
#ifndef siglongjmp
#define siglongjmp(buf, val) longjmp(buf, val)
#endif
#endif
