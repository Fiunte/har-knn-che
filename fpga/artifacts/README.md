# fpga/artifacts/: every FPGA and board result

One folder per design and tool. The version names follow the report (Parts II and III).

| Folder | Content |
|---|---|
| `hls/v0/`, `hls/v1/` | Vitis HLS synthesis reports and logs of `knn_v0` (literal port) and `knn_v1` (dataflow, float); `csim_gpp_runs.txt`: C-simulation of the testbenches with g++ |
| `hls_ladder/` | the six steps from `knn_v0` to `knn_v1` (Part II, Table 3b) |
| `hls_v2/`, `hls_v2_32/`, `hls_v2_32b/` | `knn_v2`: 16-bit Q3.13; the 32-bit Q8.24 kernel, without and with a pipelined multiplier |
| `hls_v3_<tag>/` | `knn_v3` variants. Tag `tTWqNQ[pP][lL][fF]`: training-row width TW bits, NQ queries per pass, P HP ports, L queries squared in LUTs, F = 90.9 MHz clock |
| `vivado/` | the `knn_v1` system: block design (`block_design.pdf/.svg`), utilisation, timing and power reports, `zed_knn_platform.xsa` |
| `vivado_v0/`, `vivado_v2/`, `vivado_v2_111/` (111 MHz), `vivado_v2_32*/`, `vivado_v3_<tag>/` | the same reports for every other design built |
| `ps_power/` | Vivado power estimate of the processing system alone at 111–667 MHz (the ARM-only energy baseline) |
| `runs/` | board UART logs of every run (`uart_<app>_<tag>.log`), indexed with what each run measures in `runs/README.md` |
| `build/` | build logs of the bare-metal apps (Checkpoint 2) |
| `a9/` | disassembly of the A9 inner loop (Part II, Table 7b) |
