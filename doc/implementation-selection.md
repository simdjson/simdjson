CPU Architecture-Specific Implementations
=========================================

* [Overview](#overview)
* [Runtime CPU Detection](#runtime-cpu-detection)
* [Inspecting the Detected Implementation](#inspecting-the-detected-implementation)
* [Querying Available Implementations](#querying-available-implementations)
* [Manually Selecting the Implementation](#manually-selecting-the-implementation)
* [Checking that an Implementation can Run on your System](#checking-that-an-implementation-can-run-on-your-system)

Overview
--------



The simdjson library takes advantage of SIMD instruction sets such as NEON, SSE and AVX to achieve
much of its speed. Because these instruction sets work differently, simdjson has to compile a
different version of the JSON parser for different CPU architectures, often with different
algorithms to take better advantage of a given CPU!

The current implementations are:
* icelake: AVX-512F, AVX-512_VBMI, AVX-512_VBMI2, AVX-512_DQ, AVX-512512_CD, AVX-512_BW, AVX-512_VL (2019 Intel Ice Lake, Intel Rocket Lake, Intel Sapphire Rapids, AMD Zen 4)
* haswell: AVX2 (2013 Intel Haswell or later, all AMD Zen processors)
* westmere: SSE4.2 (2010 Westmere or later).
* arm64: 64-bit ARMv8-A NEON
* ppc64: 64-bit POWER8 and POWER9 with VSX and ALTIVEC extensions. Both big endian and little endian are implemented, depending on the compiler you are using. The library is tested on recent, little-endian, POWER systems.
* lasx: Loongson Advanced SIMD EXtension (LASX),  a 256-bit vector expansion for the LoongArch architecture.
* lsx: Loongson SIMD EXtension (LSX),  a 128-bit vector expansion for the LoongArch architecture.
* fallback: A generic implementation that runs on any 64-bit processor.

In many cases, you don't know where your compiled binary is going to run, so simdjson automatically
compiles *all* the implementations into the executable. On Intel, it will include 4 implementations
(icelake, haswell, westmere and fallback), on 64-bit ARM it will include just one since running dispatching is  unnecessary, and on PPC
it will include 2 (ppc64 and fallback).

If you know more about where you're going to run and want to save the space, you can disable any of
these implementations at compile time with `-DSIMDJSON_IMPLEMENTATION_X=0` (where X is ICELAKE, HASWELL,
WESTMERE, ARM64, PPC64, LSX, LASX and FALLBACK).

The simdjson library automatically sets header flags for each implementation as it compiles; there
is no need to set architecture-specific flags yourself (e.g., `-mavx2`, `/AVX2`  or
`-march=haswell`), and it may even break runtime dispatch and your binaries will fail to run on
older processors. _Note:_ for POWER9 processors make sure you compile it with `-mcpu=power9` and `-mtune=power9` to
get maximum performance.

### x86-64 microarchitecture levels

The [x86-64 microarchitecture levels](https://en.wikipedia.org/wiki/X86-64#Microarchitecture_levels)
are baselines that compilers can target with `-march=x86-64-v2`, `-march=x86-64-v3` or
`-march=x86-64-v4`, and that some Linux distributions build their packages for. Roughly,
x86-64-v2 adds SSE4.2, x86-64-v3 adds AVX2 and x86-64-v4 adds AVX-512.

None of these levels includes PCLMULQDQ (carry-less multiplication), which the `westmere`,
`haswell` and `icelake` kernels require. Stage 1 is dispatched at runtime and is not affected, but
much of the On-Demand code is inlined into your program and uses the *builtin* kernel, which is
selected at compile time from your compiler flags. With GCC and clang, a build for any of these
levels therefore gets the `fallback` builtin kernel.

If every processor your program runs on supports PCLMULQDQ, you can add `-mpclmul`: the builtin
kernel becomes `westmere` with x86-64-v2 and `haswell` with x86-64-v3 or x86-64-v4 (`icelake` with
x86-64-v4 if you also add `-mavx512vbmi2`).

**Warning:** do not add `-mpclmul` unless you control every machine your program runs on. A
processor can support everything in a level and still lack PCLMULQDQ. This happens in particular
in virtual machines: for example, the Proxmox VE CPU types `x86-64-v2`, `x86-64-v2-AES`,
`x86-64-v3` and `x86-64-v4` do not expose PCLMULQDQ to the guest. If simdjson itself is built
with `-mpclmul`, the `fallback` kernel is not compiled, so on such a processor no kernel is
supported and parsing fails with `UNSUPPORTED_ARCHITECTURE`. In particular, do not add `-mpclmul`
to software that you distribute, such as a package for a Linux distribution.

Note that `simdjson::builtin_implementation()` is compiled into the simdjson library. If you build
the library and your application with different flags, it reports the builtin kernel of the
library, not the one inlined into your code. To check the latter, test the macro in a file of your
application, e.g., `#if SIMDJSON_BUILTIN_IMPLEMENTATION_IS(haswell)`.

### LoongArch: LSX and LASX

On Loongson processors, simdjson uses the LSX kernel (128-bit) by default, even when the processor
supports LASX (256-bit): LASX runtime dispatching is deliberately disabled. On a Loongson 3A6000,
our LASX kernel is slower than our LSX kernel, by about 5% overall and 14% in stage 1, with both
GCC 15 and LLVM. Wider registers do not help because the parser is limited by moving bitmasks from
vector registers to general-purpose registers. With LASX, each bitmask needs a cross-lane
permutation and a slower vector-to-general-purpose-register move.

If you want to try the LASX kernel, for example on a different Loongson processor, you can enable
LASX runtime dispatching by defining `SIMDJSON_DISABLE_LASX_RUNTIME_DISPATCH` to `0` (e.g.,
`-DSIMDJSON_DISABLE_LASX_RUNTIME_DISPATCH=0`) when building simdjson. It requires GCC 15 or better,
or LLVM. You can then compare the two kernels at runtime with the `SIMDJSON_FORCE_IMPLEMENTATION`
environment variable (`lsx` or `lasx`). If you compile with `-mlasx` (or `-march=la464` or similar),
simdjson only builds the LASX kernel and uses it, regardless of this macro.

### Mixing compiler flags

Some code in the simdjson headers, such as the string escaping used by the builder and by the
DOM serializer (`minify`, `to_string`, `prettify`), is selected at compile time from the
instruction sets that your compiler flags enable (e.g., `-mavx2`, `/arch:AVX2`, `-march=native`,
or the LoongArch, RISC-V vector and POWER8 equivalents). If you compile some files that include
simdjson with such flags and others without them, the linker may keep the version compiled with
the wider instruction set for the whole program. Your program must then only run on processors
that support those instructions. Building your application with `-march=native` against a
simdjson library built with default flags is fine, since the application already requires your
processor. What is not supported is compiling only some files with, say, `-mavx2`, and choosing at
runtime whether to call them so that the program still runs on older processors.

Runtime CPU Detection
---------------------

When you first use simdjson, it will detect the CPU you're running on, and swap over to the fastest
implementation for it. This is a small, one-time cost and for many people will be paid the first
time they call `parse()` or `load()`.

Inspecting the Detected Implementation
--------------------------------------

You can check what implementation is running with `active_implementation`:

```cpp
cout << "simdjson v" << SIMDJSON_VERSION << endl;
cout << "Detected the best implementation for your machine: " << simdjson::get_active_implementation()->name();
cout << "(" << simdjson::get_active_implementation()->description() << ")" << endl;
```

Implementation detection will happen in this case when you first call `name()`.

Querying Available Implementations
----------------------------------

You can list all available implementations, regardless of which one was selected:

```cpp
for (auto implementation : simdjson::get_available_implementations()) {
  cout << implementation->name() << ": " << implementation->description() << endl;
}
```

And look them up by name:

```cpp
cout << simdjson::get_available_implementations()["fallback"]->description() << endl;
```
When an implementation is not available, the bracket call `simdjson::get_available_implementations()[name]`
will return the null pointer.

The available implementations have been compiled but may not necessarily be run safely on your system
see [Checking that an Implementation can Run on your System](#checking-that-an-implementation-can-run-on-your-system).



Manually Selecting the Implementation
-------------------------------------

If you're trying to do performance tests or see how different implementations of simdjson run, you
can select the CPU architecture yourself:

```cpp
// Use the fallback implementation, even though my machine is fast enough for anything
simdjson::get_active_implementation() = simdjson::get_available_implementations()["fallback"];
```

You are responsible for ensuring that the requirements of the selected implementation match your current system.
Furthermore, you should check that the implementation is available before setting it to `simdjson::get_active_implementation()`
by comparing it with the null pointer.

```cpp
auto my_implementation = simdjson::get_available_implementations()["haswell"];
if (! my_implementation) { exit(1); }
if (! my_implementation->supported_by_runtime_system()) { exit(1); }
simdjson::get_active_implementation() = my_implementation;
```

Checking that an Implementation can Run on your System
-------------------------------------

You should call `supported_by_runtime_system()` to compare the processor's features with the need of the implementation.

```cpp
for (auto implementation : simdjson::get_available_implementations()) {
  if (implementation->supported_by_runtime_system()) {
    cout << implementation->name() << ": " << implementation->description() << endl;
  }
}
```

The call to `supported_by_runtime_system()` may be relatively expensive. Do not call  `supported_by_runtime_system()` each
time you parse a JSON input (for example). It is meant to be called a handful of times at most in the life of a program.
