# Builds the menu in menu/ on top of the base. Sources and tests are found by themselves: every .cpp
# file under menu/ is part of the menu, except those in menu/tests/.

.DEFAULT_GOAL := payload

BUILD     := build
GENERATED := $(BUILD)/generated
PAYLOAD   := $(BUILD)/$(MENU_ID).elf

# The version, and the commit that it was built from.
COMMIT       = $(or $(shell git rev-parse --short HEAD 2>/dev/null),unknown)$(if $(shell git status --porcelain 2>/dev/null),-changed)
RELEASE_FILE = $(BUILD)/release/$(MENU_NAME)Menu-v$(shell cat menu/VERSION)-$(COMMIT).elf

PY       ?= python3
CXX_CORE ?= clang++
CXX_TEST ?= c++
LD_CORE  ?= ld.lld
OBJCOPY  ?= llvm-objcopy
NM       ?= llvm-nm
TIDY     ?= clang-tidy

# One short line per step. V=1 shows the full commands.
ifeq ($(V),1)
say = @:
else
Q   := @
say = @echo '  $(1)'
endif

find = $(shell find $(1) -name '$(2)' 2>/dev/null | sort)

CORE_SRC      := $(wildcard base/core/src/*.cpp)
MENU_SRC      := $(filter-out menu/tests/%,$(call find,menu,*.cpp))
HEADERS       := $(call find,base menu,*.hpp)
IDS_HDR       := $(GENERATED)/ol_ids.hpp
VERSION_HDR   := $(GENERATED)/ol_version.hpp
BUILD_HDR     := $(GENERATED)/ol_build.hpp
GENERATED_HDR := $(IDS_HDR) $(VERSION_HDR) $(BUILD_HDR)

# Menu code sees the public headers only.
PUBLIC_INC  := -Ibase/include -I$(GENERATED) -iquote menu -iquote menu/pages
PRIVATE_INC := -Ibase/core/include
# The long lists of the menu have the game's names in them, which are hashed while compiling.
LANGUAGE    := -std=c++20 -fconstexpr-steps=8000000
WARNINGS    := -Wall -Wextra -Wno-missing-field-initializers -Werror

.PHONY: payload debug release check-only write-test code-test slot-test hook-test image test test-base test-menu test-docs check format format-check tidy lint deploy natives \
        native-shapes clean help

help:
	@echo 'make                build the payload with debug information, $(PAYLOAD) (needs PS5_PAYLOAD_SDK)'
	@echo 'make release        build it to give away: no debug information, named after version and commit'
	@echo 'make deploy         send it to the console: PS5_HOST=<address>'
	@echo 'make image          build only the part that runs inside the game'
	@echo 'make test           run all tests; test-base, test-menu and test-docs run a part'
	@echo 'make check          everything that must pass: image, tests, formatting, linters'
	@echo 'make format         format the C++ and Python sources'
	@echo 'make natives        find the known natives in a game version: EBOOT=<eboot.bin>'
	@echo 'make native-shapes  list the arguments of every native: EBOOT=<eboot.bin>'

# --- Generated headers ---------------------------------------------------------------------------

$(IDS_HDR): $(wildcard base/offsets/*.json menu/offsets/*.json) base/offsets menu/offsets \
            base/tools/gen_offsets.py
	$(call say,GEN   offsets)
	$(Q)$(PY) base/tools/gen_offsets.py --base base/offsets --menu menu/offsets --out $(GENERATED)

$(VERSION_HDR): base/VERSION menu/VERSION menu/config.mk base/tools/gen_version.py
	$(call say,GEN   version)
	$(Q)$(PY) base/tools/gen_version.py --base base/VERSION --menu menu/VERSION \
	    --name '$(MENU_NAME)' --id '$(MENU_ID)' --out $@

# Apart from the version, as few files should build again after a commit.
$(BUILD_HDR): base/tools/gen_build.py FORCE
	$(Q)$(PY) base/tools/gen_build.py --commit '$(COMMIT)' --out $@

# --- The part that runs inside the game ----------------------------------------------------------

CORE_FLAGS := --target=x86_64-unknown-none-elf -ffreestanding -nostdinc++ -fno-builtin -fno-math-errno \
               -fno-stack-protector -fno-jump-tables -fno-exceptions -fno-rtti -fno-threadsafe-statics -Wglobal-constructors \
               -fPIE -fvisibility=hidden -ffunction-sections -fdata-sections -Os \
               $(LANGUAGE) $(WARNINGS) $(PUBLIC_INC)

# A file with the list of sources, so that removing one builds again: $(call source_list,file,list).
define source_list
$(1): FORCE
	@mkdir -p $$(dir $$@)
	@echo '$(2)' | cmp -s - $$@ || echo '$(2)' > $$@
endef

.PHONY: FORCE
FORCE:

OBJ := $(patsubst %.cpp,$(BUILD)/core/%.o,$(CORE_SRC) $(MENU_SRC))

$(BUILD)/core/base/%.o: base/%.cpp | $(GENERATED_HDR)
	@mkdir -p $(dir $@)
	$(call say,CXX   $<)
	$(Q)$(CXX_CORE) $(CORE_FLAGS) $(PRIVATE_INC) -MMD -MP -c $< -o $@

$(BUILD)/core/menu/%.o: menu/%.cpp | $(GENERATED_HDR)
	@mkdir -p $(dir $@)
	$(call say,CXX   $<)
	$(Q)$(CXX_CORE) $(CORE_FLAGS) -MMD -MP -c $< -o $@

$(eval $(call source_list,$(BUILD)/core.sources,$(OBJ)))

$(BUILD)/core.elf: $(OBJ) base/core/core.ld $(BUILD)/core.sources
	$(call say,LD    $@)
	$(Q)$(LD_CORE) -pie --no-dynamic-linker -z notext --pack-dyn-relocs=relr --build-id=none \
	    --gc-sections -T base/core/core.ld -o $@ $(OBJ)

$(BUILD)/core.img: $(BUILD)/core.elf
	$(Q)$(OBJCOPY) -O binary $< $@

$(BUILD)/core.sym: $(BUILD)/core.elf
	$(Q)$(NM) $< > $@

image: $(BUILD)/core.img

# --- The payload ---------------------------------------------------------------------------------

$(GENERATED)/core_image.hpp: $(BUILD)/core.img $(BUILD)/core.sym base/tools/embed_core.py
	$(Q)$(PY) base/tools/embed_core.py --image $(BUILD)/core.img --symbols $(BUILD)/core.sym --out $@

$(GENERATED)/ui_images.hpp: menu/assets/header.png menu/assets/footer.png base/tools/embed_images.py
	$(call say,GEN   images)
	$(Q)$(PY) base/tools/embed_images.py --header menu/assets/header.png \
	    --footer menu/assets/footer.png --out $@

PAYLOAD_PARTS := $(GENERATED_HDR) $(GENERATED)/core_image.hpp $(GENERATED)/ui_images.hpp

payload: $(PAYLOAD_PARTS)
	+@$(MAKE) --no-print-directory -f base/loader/Makefile OUT=$(PAYLOAD) GENERATED=$(GENERATED)

debug: payload

release: $(PAYLOAD_PARTS)
	@mkdir -p $(BUILD)/release
	+@$(MAKE) --no-print-directory -f base/loader/Makefile OUT=$(RELEASE_FILE) GENERATED=$(GENERATED) RELEASE=1

# Only looks at the game and writes a log. Send it before the menu on a new firmware or game version.
check-only: $(PAYLOAD_PARTS)
	@mkdir -p $(BUILD)/release
	+@$(MAKE) --no-print-directory -f base/loader/Makefile OUT=$(BUILD)/release/$(MENU_NAME)-check.elf GENERATED=$(GENERATED) \
	    RELEASE=1 CHECK_ONLY=1

write-test: $(PAYLOAD_PARTS)
	@mkdir -p $(BUILD)/release
	+@$(MAKE) --no-print-directory -f base/loader/Makefile OUT=$(BUILD)/release/$(MENU_NAME)-test1b-write.elf \
	    GENERATED=$(GENERATED) RELEASE=1 CHECK_ONLY=1 WRITE_TEST=1

code-test: $(PAYLOAD_PARTS)
	@mkdir -p $(BUILD)/release
	+@$(MAKE) --no-print-directory -f base/loader/Makefile OUT=$(BUILD)/release/$(MENU_NAME)-test2-code.elf \
	    GENERATED=$(GENERATED) RELEASE=1 CHECK_ONLY=1 CODE_TEST=1

slot-test: $(PAYLOAD_PARTS)
	@mkdir -p $(BUILD)/release
	+@$(MAKE) --no-print-directory -f base/loader/Makefile OUT=$(BUILD)/release/$(MENU_NAME)-test3b-slot.elf \
	    GENERATED=$(GENERATED) RELEASE=1 CHECK_ONLY=1 SLOT_TEST=1

hook-test: $(PAYLOAD_PARTS)
	@mkdir -p $(BUILD)/release
	+@$(MAKE) --no-print-directory -f base/loader/Makefile OUT=$(BUILD)/release/$(MENU_NAME)-test4-hook.elf \
	    GENERATED=$(GENERATED) RELEASE=1 CHECK_ONLY=1 HOOK_TEST=1

deploy: payload
	+@$(MAKE) --no-print-directory -f base/loader/Makefile deploy OUT=$(PAYLOAD) \
	    GENERATED=$(GENERATED)

# --- Tests ---------------------------------------------------------------------------------------
# They run on the computer, against a fake game (base/tests/support). mem.cpp would clash with the C
# library there. The base is tested with a small menu of its own, never with the pages in menu/.

TEST_FLAGS := $(LANGUAGE) $(WARNINGS) -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all \
               $(PUBLIC_INC) $(PRIVATE_INC) -Ibase/tests/support
TEST_CORE   := $(filter-out %/mem.cpp,$(CORE_SRC))
SUPPORT     := $(filter-out %/menu.cpp,$(wildcard base/tests/support/*.cpp))

define TEST_BINARY
$(call source_list,$(BUILD)/tests/$(1).sources,$(2))

$(BUILD)/tests/$(1): $(2) $(HEADERS) $(IDS_HDR) $(VERSION_HDR) $(BUILD)/tests/$(1).sources | $(BUILD_HDR)
	@mkdir -p $$(dir $$@)
	$$(call say,TEST  $(1))
	$$(Q)$(CXX_TEST) $(TEST_FLAGS) $(3) $(2) -o $$@
endef

$(eval $(call TEST_BINARY,base,$(TEST_CORE) $(SUPPORT) base/tests/support/menu.cpp \
    $(wildcard base/tests/core/*.cpp),))
$(eval $(call TEST_BINARY,menu,$(TEST_CORE) $(SUPPORT) $(MENU_SRC) \
    $(call find,menu/tests,*.cpp),))
$(eval $(call TEST_BINARY,loader,$(addprefix base/loader/src/,verify.cpp stub.cpp builds.cpp relocations.cpp song.cpp \
    mp3_decoder.cpp flac_decoder.cpp vorbis_decoder.cpp music_player.cpp code_hooks.cpp) base/core/src/text.cpp \
    base/tests/support/main.cpp $(wildcard base/tests/loader/*.cpp),-Ibase/loader/include -isystem base/third_party))

test-base: $(BUILD)/tests/base $(BUILD)/tests/loader
	$(BUILD)/tests/base
	$(BUILD)/tests/loader
	$(PY) -m unittest discover -s base/tests/tools

test-menu: $(BUILD)/tests/menu
	$(BUILD)/tests/menu

# The examples in the documentation have to compile.
DOCS := base/docs/API.md $(wildcard base/docs/api/*.md)

$(BUILD)/docs/examples.cpp: $(DOCS) base/tools/doc_examples.py
	@mkdir -p $(dir $@)
	$(Q)$(PY) base/tools/doc_examples.py $(DOCS) --out $@

test-docs: $(BUILD)/docs/examples.cpp $(GENERATED_HDR)
	$(call say,TEST  docs)
	$(Q)$(CXX_CORE) $(CORE_FLAGS) -Wno-unused -fsyntax-only $<

test: test-base test-menu test-docs

# --- Checks --------------------------------------------------------------------------------------

CXX_FILES := $(call find,base menu,*.[ch]pp)

check: image test format-check tidy lint

format:
	$(Q)clang-format -i $(CXX_FILES)
	ruff format base/tools base/tests

format-check:
	$(Q)clang-format --dry-run --Werror $(CXX_FILES)

tidy: $(GENERATED_HDR)
	$(call say,TIDY  base menu)
	$(Q)echo $(CORE_SRC) $(MENU_SRC) | xargs -n 4 -P 8 \
	    sh -c '$(TIDY) --quiet --warnings-as-errors="*" "$$@" -- $(CORE_FLAGS) $(PRIVATE_INC)' tidy

lint:
	ruff check base/tools base/tests
	ruff format --check base/tools base/tests

# --- Research on a game version ------------------------------------------------------------------

VENV := $(BUILD)/venv

$(VENV)/.installed: base/tools/requirements.txt
	$(PY) -m venv $(VENV)
	$(VENV)/bin/pip install -q -r $<
	touch $@

natives:
	@test -f "$(EBOOT)" || { echo 'set EBOOT=<eboot.bin>'; exit 1; }
	$(PY) base/tools/natives.py "$(EBOOT)" --offsets base/offsets menu/offsets

native-shapes: $(VENV)/.installed
	@test -f "$(EBOOT)" || { echo 'set EBOOT=<eboot.bin>'; exit 1; }
	$(VENV)/bin/python base/tools/native_shapes.py "$(EBOOT)" $(BUILD)/native_shapes.json

clean:
	rm -rf $(BUILD)

-include $(OBJ:.o=.d)
