#
# makefile to biuld ubicom toolchain's
#
# this file is not part of gcc
#

DIR=$(shell pwd)
INSTALL ?= $(DIR)/install
BUILD := $(DIR)/build

all:
	mkdir -p $(BUILD); \
	cd $(BUILD); \
	$(DIR)/build_all -c $(DIR)/../uClibc -k $(DIR)/../linux-2.6.x $(INSTALL)

clean:
	echo Removing  $(BUILD)
	-rm -rf $(BUILD)

realclean: clean
	echo Removing  $(INSTALL)
	-rm -rf $(INSTALL)
