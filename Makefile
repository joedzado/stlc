FTLC ?= ftlc
FTLC_CACHE ?= 1
FTLCFLAGS ?= -O3 -Iinclude -Wall
FTLC_BIND ?= $(BUILD)/ftlc-bind
SWIFTC ?= swiftc
SWIFTFLAGS ?= -O -module-cache-path $(BUILD)/module-cache
BUILD ?= build

.PHONY: all swift2ftlc objc2ftlc ftlc-bind gen-sdk-fw stlc container test test-objc test-mixed bench clean

all: $(BUILD)/swift2ftlc $(BUILD)/objc2ftlc $(BUILD)/ftlc-bind $(BUILD)/gen_sdk_fw $(BUILD)/stlc

CONTAINER_SRC ?= $(HOME)/src/container
CONTAINER_REL ?= 1.0.0-4-gc8b4fd7
CONTAINER_SHA ?= c8b4fd7

$(BUILD)/CVersion.o: $(CONTAINER_SRC)/Sources/CVersion/Version.c | $(BUILD)
	FTLC_CACHE=$(FTLC_CACHE) $(FTLC) -Os \
		-DRELEASE_VERSION="\"$(CONTAINER_REL)\"" \
		-DGIT_COMMIT="\"$(CONTAINER_SHA)\"" \
		-I$(CONTAINER_SRC)/Sources/CVersion/include \
		-c $< -o $@

$(BUILD)/container: src/container_main.cpp $(BUILD)/CVersion.o $(BUILD)/swift2ftlc $(BUILD)/ftlc-bind | $(BUILD)
	mkdir -p $(BUILD)/mods
	./$(BUILD)/swift2ftlc --batch-dir $(CONTAINER_SRC)/Sources --out-dir $(BUILD)/mods
	rm -f $(BUILD)/mods/ContainerXPC.hpp
	./$(BUILD)/swift2ftlc -o $(BUILD)/mods/ContainerAPIClient.hpp $(CONTAINER_SRC)/Sources/Services/ContainerAPIService/Client/Flags.swift $(CONTAINER_SRC)/Sources/Services/ContainerAPIService/Client/RequestScheme.swift $(CONTAINER_SRC)/Sources/Services/ContainerAPIService/Client/ImageLoadResult.swift $(CONTAINER_SRC)/Sources/Services/ContainerAPIService/Client/DiskUsage.swift $(CONTAINER_SRC)/Sources/Services/ContainerAPIService/Client/ClientDiskUsage.swift $(CONTAINER_SRC)/Sources/Services/ContainerAPIService/Client/ClientKernel.swift $(CONTAINER_SRC)/Sources/Services/ContainerAPIService/Client/ClientVolume.swift $(CONTAINER_SRC)/Sources/Services/ContainerAPIService/Client/ClientHealthCheck.swift $(CONTAINER_SRC)/Sources/Services/ContainerAPIService/Client/SystemHealth.swift $(CONTAINER_SRC)/Sources/Services/ContainerAPIService/Client/ProcessIO.swift $(CONTAINER_SRC)/Sources/Services/ContainerAPIService/Client/ClientProcess.swift $(CONTAINER_SRC)/Sources/Services/ContainerAPIService/Client/ClientImage.swift $(CONTAINER_SRC)/Sources/Services/ContainerAPIService/Client/ContainerClient.swift $(CONTAINER_SRC)/Sources/Services/MachineAPIService/Client/*.swift
	FTLC_CACHE=$(FTLC_CACHE) $(FTLC) -Os \
		-Iinclude -I$(BUILD)/mods \
		-I$(CONTAINER_SRC)/Sources/CVersion/include \
		src/container_main.cpp $(BUILD)/CVersion.o -o $@
	$(FTLC_BIND) $@ --entitlements $(CONTAINER_SRC)/signing/container-runtime-linux.entitlements

container: $(BUILD)/container

$(BUILD)/ftlc-bind: src/ftlc_bind.cpp include/ftlc_bind.hpp | $(BUILD)
	FTLC_CACHE=$(FTLC_CACHE) $(FTLC) $(FTLCFLAGS) $< -o $@

ftlc-bind: $(BUILD)/ftlc-bind

SWIFT2FTLC_OBJS := $(BUILD)/lexer.o $(BUILD)/parser.o $(BUILD)/codegen.o $(BUILD)/objc_bridge.o $(BUILD)/swift2ftlc.o

$(BUILD)/%.o: src/%.cpp src/ast.hpp src/lexer.hpp src/parser.hpp src/codegen.hpp src/objc_bridge.hpp | $(BUILD)
	FTLC_CACHE=$(FTLC_CACHE) $(FTLC) $(FTLCFLAGS) -c $< -o $@

$(BUILD)/swift2ftlc: $(SWIFT2FTLC_OBJS)
	FTLC_CACHE=$(FTLC_CACHE) $(FTLC) $(FTLCFLAGS) $(SWIFT2FTLC_OBJS) -o $@

swift2ftlc: $(BUILD)/swift2ftlc

$(BUILD)/objc2ftlc: src/objc2ftlc.cpp | $(BUILD)
	FTLC_CACHE=$(FTLC_CACHE) $(FTLC) $(FTLCFLAGS) $< -o $@

objc2ftlc: $(BUILD)/objc2ftlc

$(BUILD)/gen_sdk_fw: src/gen_sdk_fw.cpp | $(BUILD)
	FTLC_CACHE=$(FTLC_CACHE) $(FTLC) $(FTLCFLAGS) $< -o $@

gen-sdk-fw: $(BUILD)/gen_sdk_fw

$(BUILD)/stlc: src/stlc_driver.cpp | $(BUILD)
	FTLC_CACHE=$(FTLC_CACHE) $(FTLC) $(FTLCFLAGS) $< -o $@

stlc: $(BUILD)/stlc

$(BUILD)/hello_objc: examples/objc/hello_objc.cpp include/ftlc_objc.hpp include/ftlc_bind.hpp $(BUILD)/ftlc-bind | $(BUILD)
	FTLC_CACHE=$(FTLC_CACHE) $(FTLC) $(FTLCFLAGS) $< -o $@
	$(FTLC_BIND) $@

$(BUILD)/hello_m: examples/objc/hello.m $(BUILD)/objc2ftlc $(BUILD)/ftlc-bind include/ftlc_objc.hpp include/ftlc_bind.hpp | $(BUILD)
	$(BUILD)/objc2ftlc -o $(BUILD)/hello_m.cpp $<
	FTLC_CACHE=$(FTLC_CACHE) $(FTLC) $(FTLCFLAGS) $(BUILD)/hello_m.cpp -o $@
	$(FTLC_BIND) $@

$(BUILD)/mkfont: examples/objc/mkfont.cpp include/ftlc_bind.hpp $(BUILD)/ftlc-bind | $(BUILD)
	FTLC_CACHE=$(FTLC_CACHE) $(FTLC) $(FTLCFLAGS) $< -o $@
	$(FTLC_BIND) $@

test-objc: $(BUILD)/hello_objc $(BUILD)/hello_m $(BUILD)/mkfont
	codesign -v --strict $(BUILD)/hello_objc
	codesign -v --strict $(BUILD)/hello_m
	codesign -v --strict $(BUILD)/mkfont
	$(BUILD)/hello_objc
	$(BUILD)/hello_m

$(BUILD)/mixed_demo: examples/mixed/App.swift examples/mixed/ObjCGreeter.h examples/mixed/ObjCGreeter.m examples/mixed/main.cpp $(BUILD)/swift2ftlc $(BUILD)/objc2ftlc $(BUILD)/ftlc-bind include/ftlc_bridge.hpp include/ftlc_objc.hpp include/swift_rt.hpp | $(BUILD)
	mkdir -p $(BUILD)/mixed
	./$(BUILD)/swift2ftlc --bridging-header examples/mixed/ObjCGreeter.h --emit-objc-header $(BUILD)/mixed/Mixed-Swift.h -o $(BUILD)/mixed/MixedApp.hpp examples/mixed/App.swift
	./$(BUILD)/objc2ftlc -I examples/mixed -I $(BUILD)/mixed -o $(BUILD)/mixed/ObjCGreeter.cpp examples/mixed/ObjCGreeter.m
	FTLC_CACHE=$(FTLC_CACHE) $(FTLC) -std=c++23 -Os -DSWIFTRT_PURE_STDLIB -Iinclude -I$(BUILD)/mixed -c examples/mixed/main.cpp -o $(BUILD)/mixed/main.o
	FTLC_CACHE=$(FTLC_CACHE) $(FTLC) -std=c++23 -Os -Iinclude -I$(BUILD)/mixed -c $(BUILD)/mixed/ObjCGreeter.cpp -o $(BUILD)/mixed/ObjCGreeter.o
	FTLC_CACHE=$(FTLC_CACHE) $(FTLC) -std=c++23 -Os $(BUILD)/mixed/main.o $(BUILD)/mixed/ObjCGreeter.o -o $@
	$(FTLC_BIND) $@

test-mixed: $(BUILD)/mixed_demo
	codesign -v --strict $(BUILD)/mixed_demo
	$(BUILD)/mixed_demo

$(BUILD)/libswiftbridge.dylib: swift/bridge.swift include/swift_bridge.h | $(BUILD)
	$(SWIFTC) $(SWIFTFLAGS) -emit-library \
		-import-objc-header include/swift_bridge.h \
		-Xlinker -install_name -Xlinker @executable_path/libswiftbridge.dylib \
		swift/bridge.swift -o $@

$(BUILD)/host: src/host.cpp include/ftlc_bind.hpp include/swift_bridge.h $(BUILD)/libswiftbridge.dylib | $(BUILD)
	FTLC_CACHE=$(FTLC_CACHE) $(FTLC) $(FTLCFLAGS) $< -o $@
	$(FTLC_BIND) $@

$(BUILD)/standalone: bench/standalone.swift | $(BUILD)
	$(SWIFTC) $(SWIFTFLAGS) $< -o $@

$(BUILD):
	mkdir -p $(BUILD)

test: all
	codesign -v --strict $(BUILD)/host
	$(BUILD)/host

bench: all $(BUILD)/standalone
	hyperfine --warmup 3 \
		-n 'ftlc-host (dylib)' '$(BUILD)/host' \
		-n 'swiftc standalone' '$(BUILD)/standalone'

clean:
	rm -rf $(BUILD)
