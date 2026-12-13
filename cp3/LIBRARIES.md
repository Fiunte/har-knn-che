# CP3: fixed-point libraries for C/C++ (TODO 3.1)

What the professor asked: find libraries that implement 16-bit and 32-bit fixed-point formats in C/C++ and the operations kNN needs.

kNN needs these operations:
- conversion from float, with rounding and saturation;
- subtraction, multiplication and accumulation, with a binary point we choose;
- comparison.

There is no division or square root: the ranking uses the squared distance.

Facts come from each project's repository. Checked 2026-12-11; `_Fract` was tested with the laptop's gcc 11.4.

| Option | Language | Formats | Binary point | Rounding / overflow | Vitis HLS | ARM bare-metal | License | Verdict |
|---|---|---|---|---|---|---|---|---|
| **AMD/Xilinx `ap_fixed<W,I,Q,O>` / `ap_int<W>`** ([HLS_arbitrary_Precision_Types](https://github.com/Xilinx/HLS_arbitrary_Precision_Types)) | C++ templates, header-only | any width W, I integer bits (sign included) | any, compile time | Q: `AP_TRN` (default), `AP_RND`, `AP_RND_CONV`, … ; O: `AP_WRAP` (default), `AP_SAT`, … | **yes, native** (the HLS types) | yes (C++) | Apache-2.0 | **Chosen for the FPGA kernel** and for the C simulation of the kernel (vendored in `third_party/hls_ap_types`) |
| **fpm** ([MikeLankamp/fpm](https://github.com/MikeLankamp/fpm)) | C++11 header-only | `fixed<Base, Intermediate, F>`, e.g. `fixed<int16_t,int32_t,F>`, `fixed<int32_t,int64_t,F>`; aliases `fixed_16_16`, `fixed_24_8`, `fixed_8_24` | any, compile time | rounding (optional); overflow wraps (no saturation) | not intended for HLS | yes | MIT | Arithmetic is the same as plain integers. Not used, because the CPU code is C and fpm has no saturation |
| **libfixmath** ([PetteriAimonen/libfixmath](https://github.com/PetteriAimonen/libfixmath)) | C99 | **Q16.16 only** (`fix16_t` = int32) | fixed (16 fraction bits) | optional rounding (`FIXMATH_NO_ROUNDING`), overflow flag `fix16_overflow`, saturating `fix16_sadd` / `fix16_ssub` / `fix16_smul` | no | yes | MIT | Only one point of the 32-bit sweep (F=16) and no 16-bit type: rejected for the binary-point experiments |
| **CNL** ([johnmcfarlane/cnl](https://github.com/johnmcfarlane/cnl)) | C++20 (v1.x: C++11) | `scaled_integer<Rep, power<E>>` plus composable overflow and rounding wrappers | any | composable (saturated, rounding, …) | no | heavy for bare-metal | Boost 1.0 | Too heavy for this use (C++20 template library). Not used |
| **Arm CMSIS-DSP** `q15_t` / `q31_t` | C | Q0.15 / Q0.31 (pure fractions, range [-1, 1)) | fixed (15 / 31) | saturating vector ops; dot products with a 64-bit accumulator | no | yes (also has Neon code for Cortex-A) | Apache-2.0 | Range [-1, 1) is too small: test values reach 1.50 and -0.48 (`cp3/results/data_ranges.md`). It would need a 1/2 pre-scale, which equals our F=14 (16-bit) or F=30 (32-bit) |
| ISO/IEC TR 18037 `_Fract` / `_Accum` (GCC extension) | C | target-defined | fixed | `_Sat` types | no | ? | — | Not available on x86-64: gcc 11.4 says *"fixed-point types not supported for this target"* (tested). ARM not checked |
| **Plain integers + shifts** (own code, `knn-ver1.0a/src/knn_fx.c`) | C | int16 / int32 storage, int64 accumulation | any (compile time `-DFX_FRAC`, or run time `FX_FRAC=`) | conversion: round to nearest even + saturation; mode 0: exact products + wide accumulator; mode 1: every step in W bits, saturating | same arithmetic as `ap_int` / `ap_fixed` (checked by the testbench) | yes | ours | **Chosen for the CPU versions** (x86 and the ARM A9). No dependency, auto-vectorisable, and it gives the same results as the `ap_fixed` kernel |

Q notation in this project: **Q*I*.*F*** with *I* = W − F integer bits, **sign included**, which is the convention of `ap_fixed<W, I>`. For example, Q4.12 = `ap_fixed<16,4>`, with range [-8, 8) and resolution 2^-12.
