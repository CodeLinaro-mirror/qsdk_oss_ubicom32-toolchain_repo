#!/bin/bash 

######################################################################
#  Build script for ubicom32 toolchain (-elf target)
#
######################################################################

echo 
echo "Building Ubicom32 Libraries"
date
echo 

# Source common variables and functions
. common.sh

# Source config for the build
. config.build

######################################################################
#
# main script starts here
#

mkdir -p $BLDDIR
mkdir -p $RELDIR

Status "Configuration Parameters"
Info "Sources from  = $SRCDIR"
Info "Build using   = $BLDDIR"
Info "Release to    = $RELDIR"

[ -z $SET_DATE ] || \
Info "Date	= $SET_DATE"

export LD_LIBRARY_PATH="$RELDIR/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
PATH=$RELDIR/bin:$PATH

# set elf target!!
set_target elf

#export AR_FOR_BUILD=$TARGET-ar
#export RANLIB_FOR_BUILD=$TARGET-ranlib
#export AS_FOR_BUILD=$TARGET-as
#export CC_FOR_BUILD=$TARGET-gcc


######################################################################

    Status "Build Runtime Libraries"
    
    configure_and_build newlib/newlib $SRCDIR/newlib/configure \
        --prefix=$RELDIR \
        --host=$TARGET \
	--build=x86_64-unknown-linux-gnu \
        --target=$TARGET \
	--with-cross-host=x86_64-unknown-linux-gnu \
	--with-newlib \
	--enable-multilib \
	build_alias=x86_64-unknown-linux-gnu \
	host_alias=ubicom32-elf \
	target_alias=ubicom32-elf \
	CC=ubicom32-elf-gcc 

    configure_and_build newlib/libgloss $SRCDIR/libgloss/configure \
        --prefix=$RELDIR \
        --host=$TARGET \
	--build=x86_64-unknown-linux-gnu \
        --target=$TARGET \
	--with-cross-host=x86_64-unknown-linux-gnu \
	--with-newlib \
	--enable-multilib \
	build_alias=x86_64-unknown-linux-gnu \
	host_alias=ubicom32-elf \
	target_alias=ubicom32-elf \
	CC=ubicom32-elf-gcc 

######################################################################
echo 
Status "BUILD COMPLETE"
date
