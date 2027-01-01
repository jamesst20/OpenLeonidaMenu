# Builds the menu in menu/ on top of the base. Sources and tests are found by themselves: every .cpp
# file under menu/ is part of the menu, except those in menu/tests/.

.DEFAULT_GOAL := payload

# A build with TRACE tells programs that listen to the HTTP API what the menu changes in the game: base/docs/TRACE.md.
# It has a folder of its own, so that nothing of it gets into a usual build.
ifneq ($(filter-out 0 1 2,$(TRACE)),)
$(error TRACE is 1 or 2, or 0 for a usual build)
endif
TRACE_LEVEL := $(filter 1 2,$(TRACE))

BUILD     := build$(addprefix /trace-,$(TRACE_LEVEL))
GENERATED := $(BUILD)/generated
PAYLOAD   := $(BUILD)/$(MENU_ID).elf

# The version, and the commit that it was built from.
COMMIT       = $(or $(shell git rev-parse --short HEAD 2>/dev/null),unknown)$(if $(shell git status --porcelain 2>/dev/null),-changed)
RELEASE_FILE = $(BUILD)/release/$(MENU_NAME)Menu-v$(shell cat menu/VERSION)-$(COMMIT).elf

PY       ?= python3
CXX_CORE ?= clang++
CXX_TEST ?= $(firstword $(wildcard /opt/homebrew/opt/llvm/bin/clang++) clang++)
LD_CORE  ?= ld.lld
OBJCOPY  ?= llvm-objcopy
NM       ?= llvm-nm
TIDY     ?= clang-tidy
FORMAT   ?= clang-format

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

.PHONY: payload debug release image test test-base test-menu test-docs texts texts-check check format format-check tidy \
        lint number-types deploy natives native-shapes pointers clean help

help:
	@echo 'make                build the payload with debug information, $(PAYLOAD) (needs PS5_PAYLOAD_SDK)'
	@echo 'make release        build it to give away: no debug information, named after version and commit'
	@echo 'make deploy         send it to the console: PS5_HOST=<address>'
	@echo 'make TRACE=1        build one that tells what it changes in the game, in build/trace-1/: base/docs/TRACE.md'
	@echo 'make image          build only the part that runs inside the game'
	@echo 'make test           run all tests; test-base, test-menu and test-docs run a part'
	@echo 'make texts          bring menu/languages/english.toml up to date, and tell what the other languages lack'
	@echo '                    with MISSING=<language>, write what that one lacks, to paste into its file'
	@echo 'make check          everything that must pass: image, tests, formatting, linters'
	@echo 'make number-types   find calls that take another function on the console than in the tests'
	@echo 'make format         format the C++ and Python sources'
	@echo 'make natives        find the known natives in a game version: EBOOT=<eboot.bin>'
	@echo 'make native-shapes  list the arguments of every native: EBOOT=<eboot.bin>'
	@echo 'make pointers       write down how to recognize a game version: EBOOT=<eboot.bin> GAME=<01.003.001>'

# --- Generated headers ---------------------------------------------------------------------------

$(IDS_HDR): $(wildcard base/offsets/*.json base/offsets/pointers/*.json menu/offsets/*.json) \
            base/offsets base/offsets/pointers menu/offsets \
            base/tools/gen_offsets.py
	$(call say,GEN   offsets)
	$(Q)$(PY) base/tools/gen_offsets.py --base base/offsets --menu menu/offsets --out $(GENERATED)

$(VERSION_HDR): base/VERSION menu/VERSION menu/config.mk base/tools/gen_version.py
	$(call say,GEN   version)
	$(Q)$(PY) base/tools/gen_version.py --base base/VERSION --menu menu/VERSION \
	    --name '$(MENU_NAME)' --id '$(MENU_ID)' --update-url '$(UPDATE_URL)' --out $@

# Apart from the version, as few files should build again after a commit.
$(BUILD_HDR): base/tools/gen_build.py FORCE
	$(Q)$(PY) base/tools/gen_build.py --commit '$(COMMIT)$(if $(TRACE_LEVEL),-trace)' --out $@

# --- Themes --------------------------------------------------------------------------------------
# The folders in menu/themes/ are read by the code that reads those of players, in a tool that runs on the computer.
# Their names may have spaces, which make cannot handle, so it looks at the checksums of all files.

GEN_THEMES     := $(BUILD)/tools/gen_themes
THEMES_SRC     := $(GENERATED)/themes.cpp
THEME_PICTURES := $(GENERATED)/headers
THEME_SUMS     := $(GENERATED)/themes.sums
THEME_READER   := $(addprefix base/loader/src/,theme_folder.cpp theme_text.cpp toml.cpp files.cpp png_reader.cpp \
                  inflate.cpp picture_fit.cpp picture.cpp block_decoder.cpp) base/core/src/text.cpp

$(GEN_THEMES): base/tools/gen_themes.cpp $(THEME_READER) $(HEADERS) | $(GENERATED_HDR)
	@mkdir -p $(dir $@)
	$(call say,TOOL  $@)
	$(Q)$(CXX_TEST) $(LANGUAGE) $(WARNINGS) -O2 $(PUBLIC_INC) $(PRIVATE_INC) -Ibase/loader/include $(filter %.cpp,$^) -o $@

$(THEME_SUMS): FORCE
	@mkdir -p $(dir $@)
	@find menu/themes -type f ! -name '.*' | sort | tr '\n' '\0' | xargs -0 cksum > $@.new
	@cmp -s $@.new $@ && rm $@.new || mv $@.new $@

$(THEMES_SRC): $(THEME_SUMS) $(GEN_THEMES) menu/config.mk
	$(call say,GEN   themes)
	$(Q)$(GEN_THEMES) menu/themes '$(DEFAULT_THEME)' $@ $(THEME_PICTURES) \
	    $(GENERATED)/default_theme.hpp

# --- Languages -----------------------------------------------------------------------------------
# The same for the files in menu/languages/. A line in one that cannot be read stops the build, a missing one never does.

GEN_LANGUAGES   := $(BUILD)/tools/gen_languages
LANGUAGES_HDR   := $(GENERATED)/built_in_languages.hpp
LANGUAGE_SUMS   := $(GENERATED)/languages.sums
LANGUAGE_READER := $(addprefix base/loader/src/,language_text.cpp toml.cpp files.cpp) \
                   $(addprefix base/core/src/,text.cpp translation.cpp)

$(GEN_LANGUAGES): base/tools/gen_languages.cpp $(LANGUAGE_READER) $(HEADERS) | $(GENERATED_HDR)
	@mkdir -p $(dir $@)
	$(call say,TOOL  $@)
	$(Q)$(CXX_TEST) $(LANGUAGE) $(WARNINGS) -O2 $(PUBLIC_INC) $(PRIVATE_INC) -Ibase/loader/include $(filter %.cpp,$^) \
	    -o $@

$(LANGUAGE_SUMS): FORCE
	@mkdir -p $(dir $@)
	@cksum menu/languages/*.toml > $@.new 2>/dev/null || true
	@cmp -s $@.new $@ && rm $@.new || mv $@.new $@

$(LANGUAGES_HDR): $(LANGUAGE_SUMS) $(GEN_LANGUAGES)
	$(call say,GEN   languages)
	$(Q)$(GEN_LANGUAGES) menu/languages $@

# --- The part that runs inside the game ----------------------------------------------------------

CORE_FLAGS := --target=x86_64-unknown-none-elf -ffreestanding -nostdinc++ -fno-builtin -fno-math-errno \
               -fno-stack-protector -fno-jump-tables -fno-exceptions -fno-rtti -fno-threadsafe-statics -Wglobal-constructors \
               -fPIE -fvisibility=hidden -ffunction-sections -fdata-sections -Os \
               $(LANGUAGE) $(WARNINGS) $(PUBLIC_INC)

ifneq ($(TRACE_LEVEL),)
ifneq ($(filter release,$(MAKECMDGOALS)),)
$(error A build with TRACE is not for a release: it is slower and tells the network what the player does. Leave TRACE out)
endif
CORE_FLAGS += -DOL_TRACE=$(TRACE_LEVEL)
endif

# A file with the list of sources, so that removing one builds again: $(call source_list,file,list).
define source_list
$(1): FORCE
	@mkdir -p $$(dir $$@)
	@echo '$(2)' | cmp -s - $$@ || echo '$(2)' > $$@
endef

.PHONY: FORCE
FORCE:

OBJ := $(patsubst %.cpp,$(BUILD)/core/%.o,$(CORE_SRC) $(MENU_SRC)) $(BUILD)/core/themes.o

# Other flags build every object again, also in a folder that BUILD names: a core that keeps records for TRACE must never
# be left in a build whose loader has no room for them.
$(eval $(call source_list,$(BUILD)/core.flags,$(CXX_CORE) $(CORE_FLAGS)))
$(OBJ): $(BUILD)/core.flags

$(BUILD)/core/themes.o: $(THEMES_SRC)
	@mkdir -p $(dir $@)
	$(call say,CXX   $<)
	$(Q)$(CXX_CORE) $(CORE_FLAGS) -MMD -MP -c $< -o $@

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

# --- The companion -------------------------------------------------------------------------------
# Another program that a menu brings along: base/docs/api/companion.md. In menu/config.mk, COMPANION_RULES names a file with
# the rule that builds $(COMPANION).

COMPANION := $(BUILD)/companion/companion.elf

ifneq ($(COMPANION_RULES),)
include $(COMPANION_RULES)
COMPANION_FILE := $(GENERATED)/companion.bin

$(COMPANION_FILE): $(COMPANION) base/tools/pack_companion.py
	@mkdir -p $(dir $@)
	$(call say,PACK  $<)
	$(Q)$(PY) base/tools/pack_companion.py $< $@
endif

# --- The payload ---------------------------------------------------------------------------------

$(GENERATED)/core_image.hpp: $(BUILD)/core.img $(BUILD)/core.sym base/tools/embed_core.py
	$(Q)$(PY) base/tools/embed_core.py --image $(BUILD)/core.img --symbols $(BUILD)/core.sym --out $@

$(GENERATED)/ui_images.hpp: $(THEMES_SRC) base/tools/embed_images.py
	$(call say,GEN   images)
	$(Q)$(PY) base/tools/embed_images.py $(THEME_PICTURES) --out $@

PAYLOAD_PARTS := $(GENERATED_HDR) $(GENERATED)/core_image.hpp $(GENERATED)/ui_images.hpp $(LANGUAGES_HDR) \
                 $(COMPANION_FILE)
LOADER_MAKE    = $(MAKE) --no-print-directory -f base/loader/Makefile GENERATED=$(GENERATED) COMPANION=$(COMPANION_FILE)

payload: $(PAYLOAD_PARTS)
	+@$(LOADER_MAKE) OUT=$(PAYLOAD)

debug: payload

release: $(PAYLOAD_PARTS)
	@mkdir -p $(BUILD)/release
	+@$(LOADER_MAKE) OUT=$(RELEASE_FILE) RELEASE=1

deploy: payload
	+@$(LOADER_MAKE) deploy OUT=$(PAYLOAD)

# --- Tests ---------------------------------------------------------------------------------------
# They run on the computer, against a fake game (base/tests/support). mem.cpp would clash with the C
# library there. The fakes take other pointer types than the functions of the game, which clang's "function" check
# would refuse. The base is tested with a small menu of its own, never with the pages in menu/.

TEST_FLAGS := $(LANGUAGE) $(WARNINGS) -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all \
               -fno-sanitize=function -DOL_TRACE=2 \
               $(PUBLIC_INC) $(PRIVATE_INC) -Ibase/tests/support
TEST_CORE   := $(filter-out %/mem.cpp,$(CORE_SRC))
SUPPORT     := $(filter-out %/menu.cpp,$(wildcard base/tests/support/*.cpp))

define TEST_BINARY
$(call source_list,$(BUILD)/tests/$(1).sources,$(2))

$(BUILD)/tests/objects/$(1)/%.o: %.cpp base/build.mk | $(GENERATED_HDR)
	@mkdir -p $$(dir $$@)
	$$(Q)$(CXX_TEST) $(TEST_FLAGS) $(3) -MMD -MP -c $$< -o $$@

$(BUILD)/tests/$(1): $(patsubst %.cpp,$(BUILD)/tests/objects/$(1)/%.o,$(2)) $(BUILD)/tests/$(1).sources
	$$(call say,TEST  $(1))
	$$(Q)$(CXX_TEST) $(TEST_FLAGS) $$(filter %.o,$$^) -o $$@

-include $(patsubst %.cpp,$(BUILD)/tests/objects/$(1)/%.d,$(2))
endef

$(eval $(call TEST_BINARY,base,$(TEST_CORE) $(SUPPORT) base/tests/support/menu.cpp \
    $(wildcard base/tests/core/*.cpp),))
$(eval $(call TEST_BINARY,menu,$(TEST_CORE) $(SUPPORT) $(MENU_SRC) $(THEMES_SRC) \
    $(call find,menu/tests,*.cpp),))
$(eval $(call TEST_BINARY,loader,$(addprefix base/loader/src/,verify.cpp stub.cpp builds.cpp relocations.cpp song.cpp \
    byte_stream.cpp tag_text.cpp song_tags.cpp mp3_decoder.cpp flac_decoder.cpp vorbis_decoder.cpp music_player.cpp \
    station_list.cpp record_picture.cpp jpeg_reader.cpp code_hooks.cpp page_tables.cpp \
    shared_memory.cpp http_message.cpp socket.cpp http_server.cpp menu_api.cpp external_input.cpp \
    block_decoder.cpp picture.cpp loader_lock.cpp files.cpp inflate.cpp png_reader.cpp picture_fit.cpp \
    toml.cpp theme_text.cpp theme_folder.cpp themes.cpp language_text.cpp languages.cpp update.cpp \
    companion.cpp) \
    $(addprefix base/core/src/,text.cpp translation.cpp) base/tests/support/main.cpp \
    $(wildcard base/tests/loader/*.cpp),-Ibase/loader/include -isystem base/third_party))
$(BUILD)/tests/objects/loader/base/tests/loader/test_themes.o: $(THEMES_SRC)

# With the real offsets, into a game that mostly hides its code.
$(eval $(call TEST_BINARY,hidden,$(addprefix base/loader/src/,verify.cpp stub.cpp builds.cpp tables.cpp game.cpp \
    hooks.cpp code_hooks.cpp loader_lock.cpp handover.cpp) base/core/src/text.cpp base/tests/support/main.cpp $(wildcard base/tests/hidden/*.cpp),\
    -Ibase/loader/include))

test-base: $(BUILD)/tests/base $(BUILD)/tests/loader $(BUILD)/tests/hidden $(GEN_THEMES) $(GEN_LANGUAGES)
	$(BUILD)/tests/base
	$(BUILD)/tests/loader
	$(BUILD)/tests/hidden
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

# The texts of the menu, for the language files: what is on the pages, and what only the sources have.
TEXTS := $(PY) base/tools/texts.py $(BUILD)/tests/texts.txt

$(BUILD)/tests/texts.txt: $(BUILD)/tests/menu
	$(Q)$< --texts > $@

texts: $(BUILD)/tests/texts.txt
	$(Q)$(TEXTS) $(if $(MISSING),--missing $(MISSING))

texts-check: $(BUILD)/tests/texts.txt
	$(Q)$(TEXTS) --check

# --- Checks --------------------------------------------------------------------------------------

CXX_FILES := $(call find,base menu,*.[ch]pp)

check: image test texts-check format-check tidy lint number-types

format:
	$(Q)$(FORMAT) -i $(CXX_FILES)
	ruff format base/tools base/tests

format-check:
	$(Q)$(FORMAT) --dry-run --Werror $(CXX_FILES)

# With all that a build with TRACE has, as the tests are.
tidy: $(GENERATED_HDR)
	$(call say,TIDY  base menu)
	$(Q)echo $(CORE_SRC) $(MENU_SRC) | xargs -n 4 -P 8 \
	    sh -c '$(TIDY) --quiet --warnings-as-errors="*" "$$@" -- $(filter-out -DOL_TRACE=%,$(CORE_FLAGS)) -DOL_TRACE=2 $(PRIVATE_INC)' tidy

lint:
	ruff check base/tools base/tests
	ruff format --check base/tools base/tests

# The tests cannot show these, as they run with the number types of your computer.
number-types: $(GENERATED_HDR) $(THEMES_SRC)
	$(call say,CHECK number types)
	$(Q)$(PY) base/tools/number_types.py --compiler $(CXX_CORE) $(CORE_SRC) $(MENU_SRC) $(THEMES_SRC) \
	    -- $(CORE_FLAGS) $(PRIVATE_INC)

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

pointers:
	@test -f "$(EBOOT)" -a -n "$(GAME)" || { echo 'set EBOOT=<eboot.bin> GAME=<01.003.001>'; exit 1; }
	$(PY) base/tools/pointers.py "$(EBOOT)" --out base/offsets/pointers/$(GAME).json

clean:
	rm -rf $(BUILD)

-include $(OBJ:.o=.d)
