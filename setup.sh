QEMUPATH=$(realpath ../ubi32-toolchain/install/bin)
PATH=`pwd`/release/bin:$QEMUPATH:$PATH
export LD_LIBRARY_PATH=`pwd`/release/lib
