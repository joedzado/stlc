CONTAINER_SRC ?= $(HOME)/src/container
FTLC ?= ftlc
FTLC_CACHE ?= 1
FTLC_BIND ?= $(HOME)/ftlc-objc/build/ftlc-bind
SWIFTC ?= swiftc
BUILD ?= build

RELEASE_VERSION ?= 1.0.0-4-gc8b4fd7
GIT_COMMIT ?= c8b4fd7

CV_DIR := $(CONTAINER_SRC)/Sources/ContainerVersion
CVER_DIR := $(CONTAINER_SRC)/Sources/CVersion

DEFINES := -DGIT_COMMIT='"$(GIT_COMMIT)"' -DRELEASE_VERSION='"$(RELEASE_VERSION)"'

.PHONY: all test clean

all: $(BUILD)/container-version

$(BUILD):
	mkdir -p $(BUILD)/module-cache

$(BUILD)/libcontainerversion.dylib: $(CV_DIR)/ReleaseVersion.swift $(CV_DIR)/Bundle+AppBundle.swift $(CV_DIR)/CommandLine+Executable.swift swift_shim.swift SystemPackageShim.swift $(CVER_DIR)/Version.c | $(BUILD)
	printf 'module CVersion {\n  header "%s/include/Version.h"\n  export *\n}\n' "$(CVER_DIR)" > $(BUILD)/module.modulemap
	clang -O2 -c $(DEFINES) -I$(CVER_DIR)/include $(CVER_DIR)/Version.c -o $(BUILD)/Version_swift.o
	$(SWIFTC) -O -emit-module -emit-library -parse-as-library -module-name SystemPackage \
		-module-cache-path $(BUILD)/module-cache \
		-emit-module-path $(BUILD)/SystemPackage.swiftmodule \
		-Xlinker -install_name -Xlinker @executable_path/libSystemPackage.dylib \
		SystemPackageShim.swift -o $(BUILD)/libSystemPackage.dylib
	$(SWIFTC) -O -emit-library -parse-as-library -module-name ContainerVersion \
		-module-cache-path $(BUILD)/module-cache \
		-Xcc -I$(CVER_DIR)/include -I$(BUILD) -L$(BUILD) -lSystemPackage \
		-Xlinker -install_name -Xlinker @executable_path/libcontainerversion.dylib \
		$(CV_DIR)/ReleaseVersion.swift $(CV_DIR)/Bundle+AppBundle.swift $(CV_DIR)/CommandLine+Executable.swift swift_shim.swift \
		$(BUILD)/Version_swift.o \
		-o $@

$(BUILD)/container-version: host.cpp $(CVER_DIR)/Version.c $(BUILD)/libcontainerversion.dylib
	FTLC_CACHE=$(FTLC_CACHE) $(FTLC) -Os -I../../include -I$(CVER_DIR)/include $(DEFINES) host.cpp $(CVER_DIR)/Version.c -o $@
	$(FTLC_BIND) $@

test: all
	codesign -v --strict $(BUILD)/container-version
	$(BUILD)/container-version
	@echo "--- vs real container binary ---"
	$(CONTAINER_SRC)/bin/container --version

clean:
	rm -rf $(BUILD)
