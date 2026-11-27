#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <switch.h>

#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
#ifdef USE_LUAJIT
#include <luajit.h>
#endif

static double ticks_to_ms(u64 ticks)
{
    return (double)armTicksToNs(ticks) / 1e6;
}

typedef struct {
    const char *name;
    const char *code;
} TestCase;

static const TestCase k_jit_tests[] = {
    {
        "Root trace (hot loop)",
        "local s = 0\n"
        "for i = 1, 100000 do s = s + i end\n"
        "assert(s == 5000050000, 'got ' .. tostring(s))\n"
    },
    {
        "Side trace & exit patching",
        "local a, b = 0, 0\n"
        "for i = 1, 20000 do\n"
        "  if i > 10000 then b = b + 1 else a = a + 1 end\n"
        "end\n"
        "assert(a == 10000 and b == 10000, 'got ' .. a .. ',' .. b)\n"
    },
    {
        "Cross-trace calls (fib)",
        "local function fib(n)\n"
        "  if n < 2 then return n end\n"
        "  return fib(n - 1) + fib(n - 2)\n"
        "end\n"
        "local r = fib(20)\n"
        "assert(r == 6765, 'got ' .. tostring(r))\n"
    },
    {
        "On-trace error unwind (pcall)",
        "local ok, err = pcall(function()\n"
        "  local s = 0\n"
        "  for i = 1, 5000 do\n"
        "    s = s + i\n"
        "    if i == 4000 then error('boom') end\n"
        "  end\n"
        "end)\n"
        "assert(not ok and tostring(err):find('boom'), 'unwind failed')\n"
    },
    {
        "Table alloc & GC on trace",
        "local sum = 0\n"
        "for i = 1, 10000 do\n"
        "  local t = {x = i, y = i * 2}\n"
        "  sum = sum + t.x + t.y\n"
        "end\n"
        "assert(sum == 150015000, 'got ' .. tostring(sum))\n"
    }
#ifdef USE_LUAJIT
    ,
    {
        "FFI callbacks (C -> Lua)",
        "local ffi = require('ffi')\n"
        "local cb = ffi.cast('int(*)(int, int)', function(a, b)\n"
        "  return a * 10 + b\n"
        "end)\n"
        "local sum = 0\n"
        "for i = 1, 500 do\n"
        "  sum = sum + cb(i, 3)\n"
        "end\n"
        "cb:free()\n"
        "assert(sum == 1254000, 'got ' .. tostring(sum))\n"
    }
#endif
};

static const TestCase k_benchmarks[] = {
    {
        "Sum loop (10M)",
        "local s = 0\n"
        "for i = 1, 10000000 do s = s + i end\n"
        "return s\n"
    },
    {
        "Sieve (100k x10)",
        "local count = 0\n"
        "for iter = 1, 10 do\n"
        "  local n = 100000\n"
        "  local flags = {}\n"
        "  for i = 2, n do flags[i] = true end\n"
        "  count = 0\n"
        "  for i = 2, n do\n"
        "    if flags[i] then\n"
        "      count = count + 1\n"
        "      for k = i + i, n, i do flags[k] = false end\n"
        "    end\n"
        "  end\n"
        "end\n"
        "assert(count == 9592)\n"
    },
    {
        "Fib(30)",
        "local function fib(n)\n"
        "  if n < 2 then return n end\n"
        "  return fib(n - 1) + fib(n - 2)\n"
        "end\n"
        "assert(fib(30) == 832040)\n"
    },
    {
        "Mandelbrot (64x64)",
        "local size = 64\n"
        "local sum = 0\n"
        "for y = 0, size - 1 do\n"
        "  local ci = 2.0 * y / size - 1.0\n"
        "  for x = 0, size - 1 do\n"
        "    local cr = 2.0 * x / size - 1.5\n"
        "    local zr, zi = 0.0, 0.0\n"
        "    local escaped = false\n"
        "    for _ = 1, 50 do\n"
        "      local tr = zr * zr - zi * zi + cr\n"
        "      local ti = 2.0 * zr * zi + ci\n"
        "      zr, zi = tr, ti\n"
        "      if zr * zr + zi * zi > 4.0 then escaped = true; break end\n"
        "    end\n"
        "    if not escaped then sum = sum + 1 end\n"
        "  end\n"
        "end\n"
        "return sum\n"
    },
    {
        "MatMul (64x64)",
        "local n = 64\n"
        "local a, b, c = {}, {}, {}\n"
        "for i = 1, n do\n"
        "  a[i], b[i], c[i] = {}, {}, {}\n"
        "  for j = 1, n do\n"
        "    a[i][j] = (i + j) * 0.5\n"
        "    b[i][j] = (i - j) * 0.25\n"
        "    c[i][j] = 0.0\n"
        "  end\n"
        "end\n"
        "for i = 1, n do\n"
        "  local ci, ai = c[i], a[i]\n"
        "  for k = 1, n do\n"
        "    local aik, bk = ai[k], b[k]\n"
        "    for j = 1, n do\n"
        "      ci[j] = ci[j] + aik * bk[j]\n"
        "    end\n"
        "  end\n"
        "end\n"
        "return c[n][n]\n"
    }
};

static int run_suite(int jit_enabled)
{
    lua_State *L = luaL_newstate();
    if (!L) {
        printf("ERROR: luaL_newstate() failed\n");
        consoleUpdate(NULL);
        return 1;
    }
    luaL_openlibs(L);

#ifdef USE_LUAJIT
    luaJIT_setmode(L, 0, (jit_enabled ? LUAJIT_MODE_ON : LUAJIT_MODE_OFF) | LUAJIT_MODE_ENGINE);
    printf("=== %s (JIT: %s) ===\n", LUAJIT_VERSION, jit_enabled ? "ON" : "OFF");
#else
    (void)jit_enabled;
    printf("=== %s (Interpreter) ===\n", LUA_RELEASE);
#endif
    consoleUpdate(NULL);

    printf("\n-- Correctness Tests --\n");
    int passed = 0;
    int ntests = (int)(sizeof(k_jit_tests) / sizeof(k_jit_tests[0]));
    for (int i = 0; i < ntests; i++) {
        printf("  %-32s ", k_jit_tests[i].name);
        consoleUpdate(NULL);
        int err = luaL_dostring(L, k_jit_tests[i].code);
        if (err == 0) {
            printf("[PASS]\n");
            passed++;
        } else {
            printf("[FAIL] %s\n", lua_tostring(L, -1));
            lua_pop(L, 1);
        }
        consoleUpdate(NULL);
    }
    printf("Tests: %d/%d passed\n", passed, ntests);
#ifdef USE_LUAJIT
    if (jit_enabled) {
        if (luaL_dostring(L, "local _, a = require('jit.util').tracemc(1); return a") == 0 &&
            lua_isnumber(L, -1)) {
            uintptr_t rx = (uintptr_t)lua_tonumber(L, -1);
            uintptr_t txt = (uintptr_t)(void *)run_suite;
            ptrdiff_t dist = (ptrdiff_t)(rx - txt);
            printf("RX mcode: %p (delta from .text: %+.2f MB)\n",
                   (void *)rx, (double)dist / (1024.0 * 1024.0));
        }
        lua_settop(L, 0);
    }
#endif

    printf("\n-- Benchmarks --\n");
    double total_ms = 0.0;
    int nbenches = (int)(sizeof(k_benchmarks) / sizeof(k_benchmarks[0]));
    for (int i = 0; i < nbenches; i++) {
        printf("  %-24s ", k_benchmarks[i].name);
        consoleUpdate(NULL);
        u64 t0 = armGetSystemTick();
        int err = luaL_dostring(L, k_benchmarks[i].code);
        u64 dt = armGetSystemTick() - t0;
        if (err == 0) {
            double ms = ticks_to_ms(dt);
            total_ms += ms;
            printf("%8.2f ms\n", ms);
        } else {
            printf("ERR: %s\n", lua_tostring(L, -1));
            lua_pop(L, 1);
        }
        lua_settop(L, 0);
        consoleUpdate(NULL);
    }
    printf("  %-24s %8.2f ms\n\n", "TOTAL", total_ms);

    lua_close(L);
    consoleUpdate(NULL);
    return passed != ntests;
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    consoleInit(NULL);
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);

    int jit_enabled = 1;
    run_suite(jit_enabled);

#ifdef USE_LUAJIT
    printf("[A] Re-run  [X] Toggle JIT  [+] Exit\n");
#else
    printf("[A] Re-run  [+] Exit\n");
#endif
    consoleUpdate(NULL);

    while (appletMainLoop()) {
        padUpdate(&pad);
        u64 kDown = padGetButtonsDown(&pad);

        if (kDown & HidNpadButton_Plus)
            break;

        if (kDown & HidNpadButton_A) {
            consoleClear();
            run_suite(jit_enabled);
#ifdef USE_LUAJIT
            printf("[A] Re-run  [X] Toggle JIT  [+] Exit\n");
#else
            printf("[A] Re-run  [+] Exit\n");
#endif
            consoleUpdate(NULL);
        }

#ifdef USE_LUAJIT
        if (kDown & HidNpadButton_X) {
            jit_enabled = !jit_enabled;
            consoleClear();
            run_suite(jit_enabled);
            printf("[A] Re-run  [X] Toggle JIT  [+] Exit\n");
            consoleUpdate(NULL);
        }
#endif

        consoleUpdate(NULL);
    }

    consoleExit(NULL);
    return 0;
}
