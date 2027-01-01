# Runs PC mods, and is started by our loader: see README.md here. VIMODLOADER=0 builds the menu without it.

VIMODLOADER_FILES := vimodloader/build.sh vimodloader/openleonida.patch $(wildcard vimodloader/fixes/*.patch)
VIMODLOADER_WORK  := build/vimodloader

# Built again only for another version or other changes.
$(VIMODLOADER_WORK)/version: FORCE
	@mkdir -p $(dir $@)
	@{ git -C vimodloader/source rev-parse HEAD; cat $(VIMODLOADER_FILES) | cksum; echo $(MENU_ID); } > $@.new
	@cmp -s $@.new $@ && rm $@.new || mv $@.new $@

$(VIMODLOADER_WORK)/vimodloader.elf: $(VIMODLOADER_WORK)/version
	$(call say,BUILD VIModLoader)
	$(Q)sh vimodloader/build.sh $(VIMODLOADER_WORK) $@ /data/$(MENU_ID)

$(COMPANION): $(VIMODLOADER_WORK)/vimodloader.elf
	@mkdir -p $(dir $@)
	$(Q)cp $< $@
