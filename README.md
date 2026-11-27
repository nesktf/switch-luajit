## LuaJIT for the Nintendo Switch

Some patches for compiling luajit with the JIT recompiler enabled for Nintendo Switch homebrew.

## Benchmarks

I've added a simple benchmark utility for comparing the speed of Lua5.1 and LuaJIT.

```bash
cd lua_benchmark/
make # luajit version
USE_LUA51=1 make # lua51 version
```

You can expect to have an average speedup of around ~10x with the JIT recompiler on compared to
just using regular Lua

| Benchmark | Lua 5.1 (ms) | LuaJIT JIT OFF (ms) | LuaJIT JIT ON (ms) | JIT ON vs Lua 5.1 | JIT ON vs JIT OFF |
| --- | ---: | ---: | ---: | ---: | ---: |
| Sum loop (10M) | 392.21 | 465.75 | 48.95 | 8.01x | 9.51x |
| Sieve (100k x10) | 474.46 | 177.87 | 31.66 | 14.99x | 5.62x |
| Fib(30) | 552.44 | 263.35 | 51.16 | 10.80x | 5.15x |
| Mandelbrot (64x64) | 38.75 | 21.81 | 2.89 | 13.39x | 7.54x |
| MatMul (64x64) | 58.13 | 21.55 | 3.52 | 16.53x | 6.13x |
| TOTAL | 1516.00 | 950.33 | 138.18 | 10.97x | 6.88x |
