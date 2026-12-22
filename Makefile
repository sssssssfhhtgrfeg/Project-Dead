# RDR2 Offline Sandbox v1.32 — GoldHEN .prx build
# CI builds this on Linux with the OpenOrbis PS4 toolchain + GoldHEN Plugins SDK.
# OO_PS4_TOOLCHAIN must point at the toolchain with libGoldHEN_Hook.a, crtprx.o and
# the GoldHEN headers installed under it (see Dockerfile / workflows).
TARGET     := rdr2_offline_sandbox_132.prx
TOOLCHAIN  := $(OO_PS4_TOOLCHAIN)
PROJDIR    := src
INTDIR     := build
LOCAL_NAME := rdr2_offline_sandbox_132

LIBS    := -lSceLibcInternal -lkernel -lSceSysmodule -lGoldHEN_Hook
CPPFILES := $(wildcard $(PROJDIR)/*.cpp)
OBJS     := $(patsubst $(PROJDIR)/%.cpp,$(INTDIR)/%.o,$(CPPFILES))

CXXFLAGS := --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -c -O2 -std=c++17 \
            -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit \
            -Wall -Wextra -Wno-unused-parameter \
            -isysroot $(TOOLCHAIN) -isystem $(TOOLCHAIN)/include \
            -isystem $(TOOLCHAIN)/include/c++/v1 -I$(PROJDIR)
LDFLAGS  := -m elf_x86_64 -pie --script $(TOOLCHAIN)/link.x -e _init --eh-frame-hdr \
            -L$(TOOLCHAIN)/lib $(LIBS)
CRTPRX   := $(TOOLCHAIN)/lib/crtprx.o
HOST_CXX ?= c++
DOCKER_IMAGE ?= rdr2-sandbox-build

UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S),Linux)
  CXX  := clang++
  LD   := ld.lld
  CDIR := linux
endif
ifeq ($(UNAME_S),Darwin)
  CXX  := /opt/homebrew/opt/llvm/bin/clang++
  LD   := /opt/homebrew/opt/llvm/bin/ld.lld
  CDIR := macos
endif

all: $(TARGET)

$(INTDIR):
	@mkdir -p $(INTDIR)

$(INTDIR)/%.o: $(PROJDIR)/%.cpp | $(INTDIR)
	$(CXX) $(CXXFLAGS) -o $@ $<

$(TARGET): $(OBJS)
	$(LD) $(OBJS) $(CRTPRX) -o $(INTDIR)/$(LOCAL_NAME).elf $(LDFLAGS)
	$(TOOLCHAIN)/bin/$(CDIR)/create-fself -in=$(INTDIR)/$(LOCAL_NAME).elf \
		-out=$(INTDIR)/$(LOCAL_NAME).oelf --lib=$(TARGET) --paid 0x3800000000000011

clean:
	rm -rf $(INTDIR) $(TARGET)

# Host unit tests (no PS4 / no toolchain needed).
HOST_TEST_FLAGS := -std=c++17 -O1 -Wall -Wextra -Werror -I$(PROJDIR)

test: | $(INTDIR)
	$(HOST_CXX) $(HOST_TEST_FLAGS) -DCONFIG_PATH='"$(INTDIR)/test_config.ini"' \
		tests/test_config.cpp $(PROJDIR)/config.cpp -o $(INTDIR)/test_config
	./$(INTDIR)/test_config
	$(HOST_CXX) $(HOST_TEST_FLAGS) tests/test_core.cpp \
		$(filter-out $(PROJDIR)/main.cpp,$(CPPFILES)) -o $(INTDIR)/test_core -lm
	./$(INTDIR)/test_core

docker:
	docker build --platform linux/amd64 -t $(DOCKER_IMAGE) .
	docker run --rm --platform linux/amd64 --network none \
		--user "$(shell id -u):$(shell id -g)" \
		--mount 'type=bind,src=$(CURDIR),dst=/workspace' $(DOCKER_IMAGE)

.PHONY: all clean test docker
