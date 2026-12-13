#!/bin/bash
# build_petalinux.sh - PetaLinux for the ZedBoard from our XSA, booted over JTAG (no SD card), on micro-03.
#   Linux gets the first 448 MB (bootargs mem=448M); 0x1C000000-0x1FFFFFFF stay free for the FPGA buffers of
#   knn_linux.c. The prebuilt programs linux/knn_linux_v1 and/or knn_linux_v2 (build_linux_app.sh) are put in
#   /usr/bin; root login with password root (serial console only, lab board).
# Usage (from ~/CHE/fpga, after check_linux.sh):  XSA=vivado/zed_knn_platform.xsa linux/build_petalinux.sh
# First build: about 1-2 h and tens of GB (disk is the risk on micro-03: check df first). Re-runs are incremental.
set -e
FPGA=~/CHE/fpga
XSA=$(readlink -f ${XSA:-$FPGA/vivado/zed_knn_platform.xsa})
[ -f "$XSA" ] || { echo "no XSA at $XSA"; exit 1; }
PL=${PETALINUX_SETTINGS:-$(find /home/cadmgr/xilinx /opt /tools 2>/dev/null -maxdepth 4 -name settings.sh -path '*etalinux*' | head -1)}
[ -f "$PL" ] || { echo "PetaLinux not found (set PETALINUX_SETTINGS=.../settings.sh)"; exit 1; }
source "$PL" >/dev/null
cd $FPGA/linux
if [ ! -d plnx ]; then   # 2024+ syntax first, then the older one
    petalinux-create project --template zynq --name plnx || petalinux-create -t project --template zynq --name plnx
fi
cd plnx
petalinux-config --get-hw-description "$XSA" --silentconfig

# Kconfig edits (y/n/string), then let petalinux-config resolve the rest
setk() { local f=$1 k=$2 v=$3; sed -i "/^$k=/d;/^# $k is not set/d" $f
         if [ "$v" = n ]; then echo "# $k is not set" >> $f; else echo "$k=$v" >> $f; fi; }
C=project-spec/configs/config
setk $C CONFIG_SUBSYSTEM_BOOTARGS_AUTO n
setk $C CONFIG_SUBSYSTEM_USER_CMDLINE '"console=ttyPS0,115200 earlycon root=/dev/ram0 rw mem=448M"'
setk $C CONFIG_ADD_EXTRA_USERS '"root:root;petalinux:petalinux;"'
petalinux-config --silentconfig

# recipe that installs the prebuilt static programs
R=project-spec/meta-user/recipes-apps/knnlinux
mkdir -p $R/files
BINS=""
for b in knn_linux_v1 knn_linux_v2; do [ -f $FPGA/linux/$b ] && { cp $FPGA/linux/$b $R/files/; BINS="$BINS $b"; }; done
[ -n "$BINS" ] || echo "WARNING: no linux/knn_linux_v* yet (build_linux_app.sh); the image will not contain them"
cat > $R/knnlinux.bb <<BB
SUMMARY = "kNN HAR programs for the CHE project (prebuilt, static)"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://\${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"
SRC_URI = "$(for b in $BINS; do printf 'file://%s ' $b; done)"
S = "\${@d.getVar('UNPACKDIR') or d.getVar('WORKDIR')}"
INSANE_SKIP:\${PN} = "ldflags already-stripped arch file-rdeps staticdev textrel"
do_install() {
    install -d \${D}\${bindir}
    for f in $BINS; do install -m 0755 \${S}/\$f \${D}\${bindir}/; done
}
FILES:\${PN} = "\${bindir}/*"
BB
U=project-spec/meta-user/conf/user-rootfsconfig
grep -q '^CONFIG_knnlinux$' $U 2>/dev/null || echo 'CONFIG_knnlinux' >> $U
setk project-spec/configs/rootfs_config CONFIG_knnlinux y
petalinux-config -c rootfs --silentconfig

petalinux-build
petalinux-package boot --fsbl --fpga --u-boot --force 2>/dev/null \
    || petalinux-package --boot --fsbl --fpga --u-boot --force || true   # BOOT.BIN only matters for an SD card
ls -l images/linux/ | grep -E 'zImage|image.ub|system.dtb|rootfs.cpio|u-boot|fsbl|system.bit|BOOT'
