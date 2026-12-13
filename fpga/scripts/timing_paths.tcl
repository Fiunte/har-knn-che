# Worst setup paths of the routed design, excluding the reset tree (what limits the kNN datapath itself).
# Usage: vivado -mode batch -nolog -nojournal -source timing_paths.tcl -tclargs <design_1_wrapper_routed.dcp>
open_checkpoint [lindex $argv 0]
set p [get_timing_paths -setup -max_paths 1 -nworst 1 -through [get_nets -hier -filter {NAME =~ "*knn_v1_0/inst/*"}] \
           -from [filter [all_registers] "NAME !~ *rst_ps7_0_100M*"]]
puts "DATAPATH slack=[get_property SLACK $p] from=[get_property STARTPOINT_PIN $p] to=[get_property ENDPOINT_PIN $p] levels=[get_property LOGIC_LEVELS $p] delay=[get_property DATAPATH_DELAY $p]"
set c [get_timing_paths -setup -max_paths 1 -nworst 1 -through [get_cells -hier -filter {NAME =~ "*compute_stage*"}]]
puts "COMPUTE slack=[get_property SLACK $c] from=[get_property STARTPOINT_PIN $c] to=[get_property ENDPOINT_PIN $c] levels=[get_property LOGIC_LEVELS $c] delay=[get_property DATAPATH_DELAY $c]"
