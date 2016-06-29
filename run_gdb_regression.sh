#!/bin/bash


echo ""
echo "Run GDB Regression Test for Ubicom32"
echo ""
date
echo ""

ROOTDIR=`pwd`
DATE=$(date +%Y-%m-%d)
SRCDIR=$ROOTDIR/src
BLDDIR=$ROOTDIR/build
GDB=$BLDDIR/ubicom32-elf/gdb
RELDIR=$ROOTDIR/release
QEMUDIR=$ROOTDIR/release/qemu/bin
PATH=$RELDIR/bin:$QEMUDIR/bin:$PATH
RESULTSDIR=$ROOTDIR/results
RESULTS=$RESULTSDIR/gdb/$DATE

export DEJAGNULIBS=$SRCDIR/dejagnu

echo "Creating results directory $RESULTS"
rm -rf $RESULTS
mkdir -p $RESULTS

cd $GDB
make check RUNTESTFLAGS="-v -v -target_board=ubicom32-elf-gdb -directory=gdb.base" 2>&1 | \
   tee $RESULTS/runtest.log

cp testsuite/gdb.sum $RESULTS
cp testsuite/gdb.log $RESULTS
