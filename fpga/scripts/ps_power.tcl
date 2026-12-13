# ps_power.tcl - C6: Vivado's estimate of the PS7 power (A9 cores, caches, DDR controller) for several A9 clocks,
# to estimate what slowing the CPU down while the FPGA runs would save. Only the PS7 (ZedBoard preset, as
# build_hw.tcl), synthesis only: the PS7 estimate depends on the PS configuration, not on the PL.
# Run on micro-03 from ~/CHE/fpga (Vitis settings sourced):
#   vivado -mode batch -nojournal -nolog -source scripts/ps_power.tcl -tclargs vivado_pspower
# Prints "PSPOWER <cpu MHz> <actual MHz> <PS7 W> <total W>" per clock; reports in <out>/power_<MHz>.rpt.
set out [lindex $argv 0]
file mkdir $out
foreach f {667 333 222 111} {
    create_project ps $out/ps -part xc7z020clg484-1 -force
    set_property board_part em.avnet.com:zed:part0:1.4 [current_project]
    create_bd_design design_1
    set ps [create_bd_cell -type ip -vlnv xilinx.com:ip:processing_system7 processing_system7_0]
    apply_bd_automation -rule xilinx.com:bd_rule:processing_system7 \
        -config {make_external "FIXED_IO, DDR" apply_board_preset "1" Master "Disable" Slave "Disable"} $ps
    set_property CONFIG.PCW_USE_M_AXI_GP0 {0} $ps                 ;# no PL: no GP0 clock to connect
    set_property CONFIG.PCW_APU_PERIPHERAL_FREQMHZ $f $ps
    set act [get_property CONFIG.PCW_ACT_APU_PERIPHERAL_FREQMHZ $ps]
    validate_bd_design
    save_bd_design
    set wrapper [make_wrapper -files [get_files design_1.bd] -top]
    add_files -norecurse $wrapper
    set_property top design_1_wrapper [current_fileset]
    launch_runs synth_1 -jobs 4
    wait_on_run synth_1
    open_run synth_1
    report_power -file $out/power_$f.rpt
    set p [report_power -return_string]
    regexp {\|\s*PS7\s*\|\s*([0-9.]+)} $p -> ps7
    regexp {Total On-Chip Power \(W\)\s*\|\s*([0-9.]+)} $p -> tot
    puts "PSPOWER $f $act $ps7 $tot"
    close_project
}
file delete -force $out/ps
