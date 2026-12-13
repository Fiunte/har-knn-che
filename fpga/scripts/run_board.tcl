# Program the ZedBoard and start a bare-metal ELF on Cortex-A9 #0 over JTAG (what "Run" does in the Vitis GUI).
# Usage: xsdb run_board.tcl <bitstream.bit> <ps7_init.tcl> <app.elf> [<core1.elf>]
# With <core1.elf> (two-core runs, main_core1.c): both ELFs are downloaded, CPU0 starts first and CPU1
# 3 s later, so CPU0 has finished its boot (L2, SCU, global timer) and cleared the mailbox before CPU1 starts.
set bit  [lindex $argv 0]
set init [lindex $argv 1]
set elf  [lindex $argv 2]
set elf1 [lindex $argv 3]

connect
targets -set -nocase -filter {name =~ "APU*"}
rst -system
after 3000

targets -set -nocase -filter {name =~ "xc7z020*"}
fpga -file $bit
puts "FPGA programmed: $bit"

targets -set -nocase -filter {name =~ "APU*"}
source $init
ps7_init
ps7_post_config
puts "PS7 initialised (clocks, DDR, MIO, level shifters)"

configparams force-mem-access 1
if {$elf1 eq "pen"} {
    # one-program two-core runs (build_app.py DUAL=2): after rst -system under JTAG, CPU1 is not in the boot ROM's
    # wait loop. Put the same loop in OCM (wfe; r1 = [0xFFFFFFF0]; if r1 == 0 repeat; bx r1), clear the start
    # address, and park CPU1 there; CPU0's smp_wake.c writes the address and sends SEV.
    targets -set -nocase -filter {name =~ "*A9*#1"}
    catch {stop}
    mwr 0xFFFFFFF0 0
    mwr 0xFFFFFF00 {0xE320F002 0xE3E0000F 0xE5901000 0xE3510000 0x0AFFFFFA 0xE12FFF11}
    rwr cpsr 0x1D3
    rwr pc 0xFFFFFF00
    con
    puts "CPU1 parked in the OCM wait loop: [mrd -value 0xFFFFFF00 6]"
    set elf1 ""
} elseif {$elf1 ne ""} {
    targets -set -nocase -filter {name =~ "*A9*#1"}
    rst -processor
    dow $elf1
    puts "ELF downloaded to CPU1: $elf1"
}
targets -set -nocase -filter {name =~ "*A9*#0"}
rst -processor
dow $elf
configparams force-mem-access 0
puts "ELF downloaded: $elf"
con
puts "RUNNING"
if {$elf1 ne ""} {
    after 3000
    targets -set -nocase -filter {name =~ "*A9*#1"}
    con
    puts "CPU1 RUNNING"
}
