#!/bin/bash

PWD=`pwd`
DATE=$(date +%Y-%m-%d)
BUILD=$PWD/build/archrefcompare
SOURCE=$PWD/src/archrefcompare
INSTALL=$PWD/release/archrefcompare
LOG=$BUILD/log

GCCPATH=/opt/gnu/bin
PATH=$GCCPATH:/usr/local/bin:/usr/bin:/bin

ARCH=$(uname -m)
if [ "$ARCH" = "i686" ]; then 
  echo "Cannot build QEMU-Archrefcompare on 32-bit system"
  exit 1
fi

echo ""
echo "Removing $BUILD"
echo "         $LOG"
rm -rf $BUILD $LOG

mkdir -p $BUILD $LOG

echo " "
echo "======================="
echo " "
echo "  Building Archrefcompare"
echo " "
echo "  SOURCE=$SOURCE"
echo "  INSTALL=$INSTALL"
echo "  LOG=$LOG"
echo " "
echo -n "  "
date
echo " "
echo "  Configuring Archrefcompare"
cd $BUILD
$SOURCE/configure --prefix=$INSTALL 	\
		  --disable-curl 	\
		  --disable-bluez	\
		  --disable-vnc-tls 	\
		  --enable-debug	\
		  --target-list="ubicom32-softmmu ubicom32el-softmmu" \
			> $LOG/configure.log 2>&1 
rc=$?
if [ $rc -ne 0 ]; then echo "rc = $rc"; exit; fi

echo "  Building Archrefcompare"
make V=1 CFLAGS=-g > $LOG/build.log 2>&1
rc=$?
if [ $rc -ne 0 ]; then echo "rc = $rc"; exit; fi

echo "  Installing Archrefcompare"
make V=1 CFLAGS=-g install > $LOG/install.log 2>&1
rc=$?
if [ $rc -ne 0 ]; then echo "rc = $rc"; exit; fi

echo " "
echo "  Archrefcompare build completed"
echo -n "  "
date
echo " "
echo "======================="
