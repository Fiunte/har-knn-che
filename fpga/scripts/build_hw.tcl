# Batch Vivado build: Zynq PS7 + one HLS kNN kernel -> bitstream + XSA + reports.
# Same design as fpga/README.md section 2: GP0 -> s_axi_CTRL_BUS, FCLK_CLK0 100 MHz, and the m_axi ports of the
# kernel to HP0, HP1, ... in name order (knn_v1: gmem0 -> HP0, gmem1 -> HP1; knn_v0: gmem -> HP0).
# Usage: vivado -mode batch -source build_hw.tcl -tclargs <hls_ip_dir> <out_dir> [jobs] [kernel]   (kernel default knn_v1)

set ip_repo [file normalize [lindex $argv 0]]
set out     [file normalize [lindex $argv 1]]
set jobs    [expr {[llength $argv] > 2 ? [lindex $argv 2] : 4}]
set kernel  [expr {[llength $argv] > 3 ? [lindex $argv 3] : "knn_v1"}]
set fclk    [expr {[llength $argv] > 4 ? [lindex $argv 4] : 100}]   ;# PL clock in MHz (FCLK_CLK0 from the IO PLL; e.g. 111.111 = 1000/9)
set kcell   ${kernel}_0
set proj    zed_knn
file mkdir $out

create_project $proj $out/$proj -part xc7z020clg484-1 -force
set_property board_part em.avnet.com:zed:part0:1.4 [current_project]
set_property ip_repo_paths $ip_repo [current_project]
update_ip_catalog

# --- Block design ---
create_bd_design design_1
set ps [create_bd_cell -type ip -vlnv xilinx.com:ip:processing_system7 processing_system7_0]
apply_bd_automation -rule xilinx.com:bd_rule:processing_system7 \
    -config {make_external "FIXED_IO, DDR" apply_board_preset "1" Master "Disable" Slave "Disable"} $ps
set_property CONFIG.PCW_FPGA0_PERIPHERAL_FREQMHZ $fclk $ps
puts "FCLK_CLK0 requested $fclk MHz, actual [get_property CONFIG.PCW_ACT_FPGA0_PERIPHERAL_FREQMHZ $ps] MHz"
create_bd_cell -type ip -vlnv xilinx.com:hls:${kernel}:1.0 $kcell
set masters [lsort [get_bd_intf_pins -of_objects [get_bd_cells $kcell] -filter {MODE == Master}]]
for {set i 0} {$i < [llength $masters]} {incr i} {
    set_property CONFIG.PCW_USE_S_AXI_HP$i {1} $ps
}

proc axi_auto {master slave target} {
    apply_bd_automation -rule xilinx.com:bd_rule:axi4 -config [list \
        Clk_master {Auto} Clk_slave {Auto} Clk_xbar {Auto} \
        Master $master Slave $slave ddr_seg {Auto} intc_ip {New AXI Interconnect} master_apm {0}] \
        [get_bd_intf_pins $target]
}
axi_auto /processing_system7_0/M_AXI_GP0 /$kcell/s_axi_CTRL_BUS $kcell/s_axi_CTRL_BUS
for {set i 0} {$i < [llength $masters]} {incr i} {
    set m [lindex $masters $i]
    puts "CONNECT: $m -> S_AXI_HP$i"
    axi_auto $m /processing_system7_0/S_AXI_HP$i processing_system7_0/S_AXI_HP$i
}

assign_bd_address
validate_bd_design
save_bd_design
# (the block design picture needs the GUI: see export_bd.tcl)
foreach seg [get_bd_addr_segs -of_objects [get_bd_addr_spaces -of_objects [get_bd_cells *]]] {
    puts "ADDR: $seg offset=[get_property OFFSET $seg] range=[get_property RANGE $seg]"
}

# --- Synthesis, implementation, bitstream ---
set wrapper [make_wrapper -files [get_files design_1.bd] -top]
add_files -norecurse $wrapper
set_property top design_1_wrapper [current_fileset]
launch_runs impl_1 -to_step write_bitstream -jobs $jobs
wait_on_run impl_1
if {[get_property PROGRESS [get_runs impl_1]] ne "100%"} {
    puts "BUILD_FAILED: impl_1 status = [get_property STATUS [get_runs impl_1]]"
    exit 1
}

# --- Reports + XSA ---
open_run impl_1
report_utilization                -file $out/utilization.rpt
report_utilization -hierarchical  -file $out/utilization_hier.rpt
report_timing_summary             -file $out/timing_summary.rpt
report_power                      -file $out/power.rpt
set wns [get_property SLACK [get_timing_paths -max_paths 1 -nworst 1 -setup]]
puts "WNS_NS: $wns"
puts "FMAX_MHZ: [format %.1f [expr {1000.0 / (1000.0 / $fclk - $wns)}]]"
write_hw_platform -fixed -include_bit -force $out/zed_knn_platform.xsa
puts "BUILD_OK"
