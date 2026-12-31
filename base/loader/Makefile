# The loader is built with the PS5 payload SDK, which sets its own compiler. Run it through the
# rules in base/build.mk, which prepare the generated headers.

PS5_PAYLOAD_SDK ?= /opt/ps5-payload-sdk
PS5_HOST ?= ps5
PS5_PORT ?= 9021

ifeq ($(wildcard $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk),)
    $(error set PS5_PAYLOAD_SDK to a ps5-payload-sdk checkout (looked in $(PS5_PAYLOAD_SDK)))
endif
include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk

SRC      := $(wildcard base/loader/src/*.cpp) base/core/src/text.cpp base/core/src/translation.cpp
CXXFLAGS := -std=c++20 -fno-exceptions -fno-rtti -Wall -Wextra -Wno-missing-field-initializers -Werror -O2 \
            -Ibase/loader/include -Ibase/core/include -Ibase/include -I$(GENERATED) -isystem base/third_party

# A release has neither debug information nor the folders of whoever built it.
ifeq ($(RELEASE),1)
CXXFLAGS += "-ffile-prefix-map=$(CURDIR)/="
LINKFLAGS := -Wl,--strip-debug
else
CXXFLAGS += -g
endif

# Loads as into a game that hides its code, to try that way on a console that shows it.
ifeq ($(HIDE_CODE),1)
CXXFLAGS += -DOL_HIDE_CODE
endif

# Passes on what the core changed in the game: base/docs/TRACE.md.
TRACE_ON := $(filter-out 0,$(TRACE))
ifneq ($(TRACE_ON),)
CXXFLAGS += -DOL_TRACE=$(TRACE_ON)
endif

# One folder of objects for each output, as the flags differ.
OBJ_DIR := $(dir $(GENERATED))objects/$(notdir $(basename $(OUT)))$(if $(filter 1,$(HIDE_CODE)),-hidden)$(if $(TRACE_ON),-trace)
OBJ     := $(patsubst %.cpp,$(OBJ_DIR)/%.o,$(SRC))
HEADERS := $(wildcard base/third_party/*/* base/loader/include/ol_loader/*.hpp base/core/include/core/*.hpp \
           base/include/ol/*.hpp $(GENERATED)/*.hpp)

.PHONY: all deploy

all: $(OUT)

$(OBJ_DIR)/%.o: %.cpp $(HEADERS) base/loader/Makefile
	@mkdir -p $(dir $@)
	@$(CXX) $(CXXFLAGS) -c -o $@ $<

$(OUT): $(OBJ)
	@echo '  LINK  $@'
	@$(CXX) $(CXXFLAGS) $(LINKFLAGS) -o $@ $(OBJ)

deploy: $(OUT)
	$(PS5_DEPLOY) -h $(PS5_HOST) -p $(PS5_PORT) $(OUT)
