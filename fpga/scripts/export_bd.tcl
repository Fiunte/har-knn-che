# Export the block design picture without a desktop (write_bd_layout needs the GUI, so run it on a virtual display).
# Usage (in ~/CHE/fpga/vivado):
#   xvfb-run -a -s "-screen 0 1920x1080x24" vivado -mode batch -nolog -nojournal -source ../scripts/export_bd.tcl
# The PDF page is portrait with the diagram rotated: pdftoppm -r 220 + convert -rotate 90 -trim gives the report figure.
open_project zed_knn/zed_knn.xpr
open_bd_design [get_files design_1.bd]
start_gui
write_bd_layout -force -format svg -orientation landscape block_design.svg
write_bd_layout -force -format pdf -orientation landscape block_design.pdf
stop_gui
puts "BD_EXPORT_DONE"
