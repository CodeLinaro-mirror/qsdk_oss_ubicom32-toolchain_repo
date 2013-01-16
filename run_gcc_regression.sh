#!/bin/bash


echo ""
echo "Run GCC Regression Test for Ubicom32"
echo ""
date
echo ""

# Source common variables and functions
. ./common.sh

# Source config for the build
. ./config.build

OPT=${1:-execute.exp}

TODAY=`date "+%Y_%m_%d"`
RESULTS=$RESULTSDIR/$TODAY
GCC=$RELDIR/bin/ubicom32-elf-gcc
DEJADIR=$SRCDIR/dejagnu
TARGET_BOARD=ubicom32-qemu
QEMU=/store/Ubicom/Qualcomm/qemu-dev/release/bin/qemu-system-ubicom32
QEMU=/store/Ubicom/Qualcomm/qemu-dev/release/bin/qemu-system-ubicom32el
MAPFILE=/store/Ubicom/Qualcomm/qemu-dev/src/target-ubicom32/mapfile
LDSCRIPT=/store/Ubicom/Qualcomm/qualcomm-toolchain-dev/src/dejagnu/dejagnu.d/ubicom32-qemu.ld

ARCH=ubicom32v5
ARCH=ubicom32v6
ENDIAN=-mlittle-endian
ENDIAN=-mbig-endian
ENDIAN=

echo "Removing test directory $TESTDIR"
rm -rf $TESTDIR
mkdir -p $TESTDIR

echo "Creating results directory $RESULTS"
rm -rf $RESULTS
mkdir -p $RESULTS

pushd $TESTDIR

# Set up test parameters
cat > target_config.exp <<EOF
set target_config_cflags  "-march=$ARCH $ENDIAN -msemihosting"
set target_config_ldflags "-T$LDSCRIPT"
set target_config_sim     "$QEMU -nographic -monitor null -serial null -semihosting -readconfig $MAPFILE -kernel"
set tool_timeout 60
EOF

cat > site.exp<<EOF
set rootme ""
set srcdir "$ROOTDIR"
set host_triplet x86_64-unknown-linux-gnu
set build_triplet x86_64-unknown-linux-gnu
set target_triplet ubicom32-unknown-elf
set target_alias ubicom32-elf
set libiconv ""
set CFLAGS ""
set CXXFLAGS ""
set TESTING_IN_BUILD_TREE 1
set HAVE_LIBSTDCXX_V3 1
set tmpdir "$TESTDIR"
set srcdir "$SRCDIR/gcc/gcc/testsuite"
if ![info exists boards_dir] {
    set boards_dir "$DEJADIR/baseboards"
}
lappend boards_dir "$DEJADIR/baseboards"
EOF

touch $RESULTS/gcc.start

runtest --tool gcc --tool_exec $GCC --target_board=$TARGET_BOARD -v -v \
	$OPT 2>&1 | tee runtest.log

touch $RESULTS/gcc.stop

cp gcc.sum $RESULTS
cp gcc.log $RESULTS

popd
