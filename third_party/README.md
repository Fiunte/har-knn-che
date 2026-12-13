# Third-party code

| Folder | What | Source | License |
|---|---|---|---|
| `hls_ap_types/` | AMD/Xilinx `ap_int.h` / `ap_fixed.h` simulation headers (arbitrary-precision types used in Vitis HLS). Used to compile the HLS kernels' testbenches with plain g++ on machines without Vitis (laptop, desktop). On micro-03 the HLS flow uses the headers shipped with Vitis 2025.1 (`$XILINX_HLS/include`) instead. | https://github.com/Xilinx/HLS_arbitrary_Precision_Types (commit 200a9ae, 2019) | Apache-2.0 (`hls_ap_types/LICENSE.TXT`) |
