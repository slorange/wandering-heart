# pokegra handled in data/graphics/pokegra.mk

# NARC_FILES handles prereqs for move_narc
# MSGDATA_COMPILETIME_DEPENDENCIES handles prereqs for msgdata

BABYMONS_TARGET := $(FILESYS)/poketool/personal/pms.narc
BABYMONS_DEPENDENCIES := data/BabyMons.c
BABYMONS_OBJS := $(patsubst data/%.c,build/%.o,$(BABYMONS_DEPENDENCIES))
BABYMONS_BIN := $(patsubst data/%.c,build/%.bin,$(BABYMONS_DEPENDENCIES))

$(BABYMONS_BIN): $(BABYMONS_DEPENDENCIES)
	$(CC) $(CFLAGS) -c $< -o $(BABYMONS_OBJS)
	$(OBJCOPY) -O binary $(BABYMONS_OBJS) $@

NARC_FILES += $(BABYMONS_BIN)

MSGDATA_DIR := $(BUILD)/text
MSGDATA_NARC := $(BUILD_NARC)/msg_data.narc
MSGDATA_TARGET := $(FILESYS)/a/0/2/7
MSGDATA_DEPENDENCIES_DIR := data/text
MSGDATA_DEPENDENCIES := $(wildcard $(MSGDATA_DEPENDENCIES_DIR)/*)
MSGDATA_COMPILETIME_DEPENDENCIES_DIR := $(BUILD)/rawtext
#MSGDATA_COMPILETIME_DEPENDENCIES := $(wildcard $(MSGDATA_COMPILETIME_DEPENDENCIES_DIR)/*.txt)
CHARMAP := charmap.txt


$(BUILD)/rawtext/%.txt: $(BUILD_NARC)/a011.narc $(BUILD_NARC)/a055.narc $(BUILD_NARC)/personal.narc $(BUILD_NARC)/trainer_text_map.narc scripts/build/msg_cat.py
	$(PYTHON) scripts/build/msg_cat.py $(BUILD)/rawtext

# actual msgdata rule at bottom to allow MSGDATA_COMPILETIME_DEPENDENCIES to be fully defined
NARC_FILES += $(MSGDATA_NARC)
REQUIRED_DIRECTORIES += $(MSGDATA_DIR) $(MSGDATA_COMPILETIME_DEPENDENCIES_DIR)


BATTLEHUD_DIR := $(BUILD)/a007
BATTLEHUD_NARC := $(BUILD_NARC)/a007.narc
BATTLEHUD_TARGET := $(FILESYS)/a/0/0/7
BATTLEHUD_DEPENDENCIES_DIR := rawdata/battle_sprite
BATTLEHUD_DEPENDENCIES := $(wildcard $(BATTLEHUD_DEPENDENCIES_DIR)/*)

$(BATTLEHUD_NARC): $(BATTLEHUD_DEPENDENCIES)
	$(NARCHIVE) extract $(BATTLEHUD_TARGET) -o $(BATTLEHUD_DIR) -nf
	for file in $(BATTLEHUD_DEPENDENCIES_DIR)/*.png; do \
		BITDEPTH=8; \
		if [ "$$(basename $$file)" = "7_362.png" ]; then BITDEPTH=4; fi; \
		$(GFX) $$file $(BATTLEHUD_DEPENDENCIES_DIR)/$$(basename $$file .png).NCGR -bitdepth $$BITDEPTH; \
		$(GFX) $(BATTLEHUD_DEPENDENCIES_DIR)/$$(basename $$file .png).NCGR $(BATTLEHUD_DEPENDENCIES_DIR)/$$(basename $$file .png).NCGR.lz; \
		$(GFX) $$file $(BATTLEHUD_DEPENDENCIES_DIR)/$$(basename $$file .png).NCLR -bitdepth $$BITDEPTH; \
		mv $(BATTLEHUD_DEPENDENCIES_DIR)/$$(basename $$file .png).NCGR.lz $(BATTLEHUD_DIR)/$$(basename $$file .png); \
		export FILENAME_TEMP=$$(basename $$file); \
		mv $(BATTLEHUD_DEPENDENCIES_DIR)/$$(basename $$file .png).NCLR $(BATTLEHUD_DIR)/7_$$(($$(basename $${FILENAME_TEMP#*_} .png)+1)); \
	done
	for file in $(BATTLEHUD_DEPENDENCIES_DIR)/*.pal; do \
		$(GFX) $$file $(BATTLEHUD_DEPENDENCIES_DIR)/$$(basename $$file .pal).NCLR; \
		mv $(BATTLEHUD_DEPENDENCIES_DIR)/$$(basename $$file .pal).NCLR $(BATTLEHUD_DIR)/$$(basename $$file .pal); \
	done
	for file in $(BATTLEHUD_DEPENDENCIES_DIR)/*.NSCR; do \
		cp $$file $(BATTLEHUD_DIR)/$$(basename $$file .NSCR); \
	done
	rm $(BATTLEHUD_DEPENDENCIES_DIR)/*.NCGR
	$(NARCHIVE) create $@ $(BATTLEHUD_DIR) -nf

NARC_FILES += $(BATTLEHUD_NARC)


MOVEDATA_DIR := $(BUILD)/a011
MOVEDATA_NARC := $(BUILD_NARC)/a011.narc
MOVEDATA_TARGET := $(FILESYS)/a/0/1/1
MOVEDATA_BUILD := $(BUILD)/moves
MOVEDATA_DEPENDENCIES := data/Moves.c include/move_data.h include/config.h $(MOVEDATAGEN)
MOVEDATA_NAMES_DIR := $(BUILD)/rawtext/750 $(BUILD)/rawtext/751 $(BUILD)/rawtext/003 $(BUILD)/rawtext/749

$(MOVEDATA_NARC): $(MOVEDATA_DEPENDENCIES)
	mkdir -p $(MOVEDATA_BUILD)
	mkdir -p $(BUILD_NARC)
	rm -rf $(MOVEDATA_DIR)
	mkdir -p $(MOVEDATA_DIR)
	rm -rf $(BUILD)/rawtext/750 $(BUILD)/rawtext/751 $(BUILD)/rawtext/003 $(BUILD)/rawtext/749
	mkdir -p $(MOVEDATA_NAMES_DIR)
	$(MOVEDATAGEN) $(MOVEDATA_DIR) $(BUILD)/rawtext
	$(NARCHIVE) create $@ $(MOVEDATA_DIR) -nf

NARC_FILES += $(MOVEDATA_NARC)
REQUIRED_DIRECTORIES += $(MOVEDATA_DIR) $(MOVEDATA_NAMES_DIR) $(MOVEDATA_BUILD)
MSGDATA_COMPILETIME_DEPENDENCIES += $(BUILD)/rawtext/750.txt $(BUILD)/rawtext/751.txt $(BUILD)/rawtext/003.txt $(BUILD)/rawtext/749.txt

MOVEPARTICLES_DIR := $(BUILD)/a029
MOVEPARTICLES_NARC := $(BUILD_NARC)/a029.narc
MOVEPARTICLES_TARGET := $(FILESYS)/a/0/2/9
MOVEPARTICLES_DEPENDENCIES_DIR := rawdata/move_spa
MOVEPARTICLES_DEPENDENCIES := $(wildcard $(MOVEPARTICLES_DEPENDENCIES_DIR)/*)

$(MOVEPARTICLES_NARC): $(MOVEPARTICLES_DEPENDENCIES)
	$(NARCHIVE) extract $(MOVEPARTICLES_TARGET) -o $(MOVEPARTICLES_DIR) -nf
	cp -r $(MOVEPARTICLES_DEPENDENCIES_DIR)/. $(MOVEPARTICLES_DIR)
	$(NARCHIVE) create $@ $(MOVEPARTICLES_DIR) -nf

NARC_FILES += $(MOVEPARTICLES_NARC)


OPENDEMO_DIR := $(BUILD)/a262
OPENDEMO_NARC := $(BUILD_NARC)/a262.narc
OPENDEMO_TARGET := $(FILESYS)/a/2/6/2
OPENDEMO_DEPENDENCIES_DIR := rawdata/op_demo
OPENDEMO_DEPENDENCIES := $(wildcard $(OPENDEMO_DEPENDENCIES_DIR)/*)

$(OPENDEMO_NARC): $(OPENDEMO_DEPENDENCIES)
	$(NARCHIVE) extract $(OPENDEMO_TARGET) -o $(OPENDEMO_DIR) -nf
	cp -r $(OPENDEMO_DEPENDENCIES_DIR)/. $(OPENDEMO_DIR)
	$(NARCHIVE) create $@ $(OPENDEMO_DIR) -nf

NARC_FILES += $(OPENDEMO_NARC)


MONDATA_DIR := $(BUILD)/a002
MONDATA_NARC := $(BUILD_NARC)/personal.narc
MONDATA_TARGET := $(FILESYS)/a/0/0/2
MONDATA_DEPENDENCIES := data/Species.c include/species_data.h include/config.h $(SPECIESDATAGEN)
MONDATA_NAMES_DIR := $(BUILD)/rawtext/237 $(BUILD)/rawtext/238 $(BUILD)/rawtext/817
MONDATA_DESCRIPTIONS_DIR := $(BUILD)/rawtext/803
MONDATA_CLASSIFICATIONS_DIR := $(BUILD)/rawtext/816 $(BUILD)/rawtext/823
MONDATA_HEIGHTS_DIR := $(BUILD)/rawtext/814 $(BUILD)/rawtext/815
MONDATA_WEIGHTS_DIR := $(BUILD)/rawtext/812 $(BUILD)/rawtext/813

$(MONDATA_NARC): $(MONDATA_DEPENDENCIES)
	mkdir -p $(BUILD_NARC)
	rm -rf $(MONDATA_DIR)
	mkdir -p $(MONDATA_DIR)
	rm -rf $(MONDATA_NAMES_DIR) $(MONDATA_DESCRIPTIONS_DIR) $(MONDATA_CLASSIFICATIONS_DIR) $(MONDATA_HEIGHTS_DIR) $(MONDATA_WEIGHTS_DIR)
	mkdir -p $(MONDATA_NAMES_DIR) $(MONDATA_DESCRIPTIONS_DIR) $(MONDATA_CLASSIFICATIONS_DIR) $(MONDATA_HEIGHTS_DIR) $(MONDATA_WEIGHTS_DIR)
	$(SPECIESDATAGEN) $(MONDATA_DIR) $(BUILD)/rawtext
	$(NARCHIVE) create $@ $(MONDATA_DIR) -nf

NARC_FILES += $(MONDATA_NARC)
REQUIRED_DIRECTORIES += $(MONDATA_DIR) $(MONDATA_NAMES_DIR) $(MONDATA_DESCRIPTIONS_DIR) $(MONDATA_CLASSIFICATIONS_DIR) $(MONDATA_HEIGHTS_DIR) $(MONDATA_WEIGHTS_DIR)
MSGDATA_COMPILETIME_DEPENDENCIES += $(BUILD)/rawtext/237.txt $(BUILD)/rawtext/238.txt $(BUILD)/rawtext/803.txt $(BUILD)/rawtext/812.txt $(BUILD)/rawtext/813.txt $(BUILD)/rawtext/814.txt $(BUILD)/rawtext/815.txt $(BUILD)/rawtext/816.txt $(BUILD)/rawtext/817.txt $(BUILD)/rawtext/823.txt


SPRITEOFFSETS_DIR := $(BUILD)/a180
SPRITEOFFSETS_NARC := $(BUILD_NARC)/spriteoffsets.narc
SPRITEOFFSETS_TARGET := $(FILESYS)/a/1/8/0
SPRITEOFFSETS_DEPENDENCIES := data/SpriteOffsets.c
SPRITEOFFSETS_OBJS := $(patsubst data/%.c,build/%.o,$(SPRITEOFFSETS_DEPENDENCIES))

$(SPRITEOFFSETS_NARC): $(SPRITEOFFSETS_DEPENDENCIES)
	$(CC) $(CFLAGS) -c $(SPRITEOFFSETS_DEPENDENCIES) -o $(SPRITEOFFSETS_OBJS)
	$(O2NARC) $(SPRITEOFFSETS_OBJS) $@ -n

NARC_FILES += $(SPRITEOFFSETS_NARC)


HEIGHT_DIR := $(BUILD)/a005
HEIGHT_NARC := $(BUILD_NARC)/heighttable.narc
HEIGHT_TARGET := $(FILESYS)/a/0/0/5
HEIGHT_DEPENDENCIES := data/HeightTable.c
HEIGHT_OBJS := $(patsubst data/%.c,build/%.o,$(HEIGHT_DEPENDENCIES))

$(HEIGHT_NARC): $(HEIGHT_DEPENDENCIES)
	$(CC) $(CFLAGS) -c $(HEIGHT_DEPENDENCIES) -o $(HEIGHT_OBJS)
	$(O2NARC) $(HEIGHT_OBJS) $@ -n

NARC_FILES += $(HEIGHT_NARC)
REQUIRED_DIRECTORIES += $(HEIGHT_DIR)


DEXAREA_DIR := $(BUILD)/a133
DEXAREA_NARC := $(BUILD_NARC)/dexareas.narc
DEXAREA_TARGET := $(FILESYS)/a/1/3/3
DEXAREA_DEPENDENCIES := data/PokedexArea.c include/pokedex_archive_data.h include/constants/pokedex.h $(POKEDEXDATAGEN)

$(DEXAREA_NARC): $(DEXAREA_DEPENDENCIES)
	mkdir -p $(BUILD_NARC)
	rm -rf $(DEXAREA_DIR)
	mkdir -p $(DEXAREA_DIR)
	$(POKEDEXDATAGEN) a133 $(DEXAREA_DIR)
	$(NARCHIVE) create $@ $(DEXAREA_DIR) -nf

NARC_FILES += $(DEXAREA_NARC)
REQUIRED_DIRECTORIES += $(DEXAREA_DIR)


DEXSORT_DIR := $(BUILD)/a214
DEXSORT_NARC := $(BUILD_NARC)/a214.narc
DEXSORT_TARGET := $(FILESYS)/a/2/1/4
DEXSORT_DEPENDENCIES := data/PokedexSort.c include/pokedex_archive_data.h $(POKEDEXDATAGEN) $(SPECIESDATAGEN) data/Species.c include/species_data.h

$(DEXSORT_NARC): $(DEXSORT_DEPENDENCIES)
	mkdir -p $(BUILD_NARC)
	rm -rf $(DEXSORT_DIR)
	mkdir -p $(DEXSORT_DIR)
	$(POKEDEXDATAGEN) a214 $(DEXSORT_DIR)
	$(SPECIESDATAGEN) --pokedex-sort $(DEXSORT_DIR)
	$(NARCHIVE) create $@ $(DEXSORT_DIR) -nf

NARC_FILES += $(DEXSORT_NARC)
REQUIRED_DIRECTORIES += $(DEXSORT_DIR)


EVOS_DIR := $(BUILD)/a034
EVOS_NARC := $(BUILD_NARC)/a034.narc
EVOS_TARGET := $(FILESYS)/a/0/3/4
EVOS_DEPENDENCIES := data/Evolutions.c
EVOS_OBJS := $(patsubst data/%.c,$(BUILD)/%.o,$(EVOS_DEPENDENCIES))
LEVEL_UP_EVO_TABLES_C := src/field/level_up_evo_tables.c
LEVEL_UP_EVO_TABLES_H := include/constants/generated/level_up_evo_tables.h
LEVEL_UP_EVO_TABLES_SCRIPT := scripts/build/gen_level_up_evo_tables.py

$(LEVEL_UP_EVO_TABLES_C) $(LEVEL_UP_EVO_TABLES_H): $(EVOS_DEPENDENCIES) $(LEVEL_UP_EVO_TABLES_SCRIPT) include/constants/species.h
	$(PYTHON) $(LEVEL_UP_EVO_TABLES_SCRIPT)

SYNTHETIC_EVO_EDGES_C := src/field/synthetic_evo_edges_data.c
SYNTHETIC_EVO_EDGES_H := include/constants/generated/synthetic_evo_edges.h
SYNTHETIC_EVO_EDGES_SCRIPT := scripts/build/gen_synthetic_evo_edges.py
SYNTHETIC_EVO_EDGES_TSV := data/synthetic_evolution_thresholds.tsv

$(SYNTHETIC_EVO_EDGES_C) $(SYNTHETIC_EVO_EDGES_H): $(SYNTHETIC_EVO_EDGES_TSV) data/encounter_babies.txt $(SYNTHETIC_EVO_EDGES_SCRIPT) include/constants/species.h
	$(PYTHON) $(SYNTHETIC_EVO_EDGES_SCRIPT)

WILD_LEVEL_CAPS_C := src/field/wild_level_caps_data.c
WILD_LEVEL_CAPS_H := include/constants/generated/wild_level_caps.h
WILD_LEVEL_CAPS_SCRIPT := scripts/build/gen_wild_level_caps.py
WILD_LEVEL_CAPS_INPUTS := scripts/dev/Route\ Levels/location_distances.txt scripts/dev/Route\ Levels/starting_cities.txt scripts/dev/Route\ Levels/encounter_area_graph.tsv scripts/dev/Route\ Levels/cap_postprocess.tsv scripts/dev/Route\ Levels/calculate_location_distances.py include/constants/encounter_tables.h

$(WILD_LEVEL_CAPS_C) $(WILD_LEVEL_CAPS_H): $(WILD_LEVEL_CAPS_INPUTS) $(WILD_LEVEL_CAPS_SCRIPT)
	$(PYTHON) $(WILD_LEVEL_CAPS_SCRIPT)

LIVING_TRAINER_PLACES_BIN := $(BUILD)/living_trainer_places.bin
LIVING_TRAINER_PLACES_TARGET := $(BUILD)/a028/9_20
LIVING_TRAINER_SPOTS_SCRIPT := scripts/build/gen_living_trainer_spots.py

$(LIVING_TRAINER_PLACES_BIN): $(LIVING_TRAINER_SPOTS_SCRIPT) scripts/build/patch_apricorn_trees.py scripts/build/route29_vanilla_npcs.py data/Headbutt.c include/living_trainers.h | $(VENV_ACTIVATE)
	$(PYTHON) $(LIVING_TRAINER_SPOTS_SCRIPT)

NARC_FILES += $(LIVING_TRAINER_PLACES_BIN)

WILD_SPECIES_HELD_C := src/field/wild_species_held_items.c
WILD_SPECIES_HELD_H := include/constants/generated/wild_species_held_items.h
WILD_SPECIES_HELD_SCRIPT := scripts/build/gen_wild_species_held_items.py

$(WILD_SPECIES_HELD_C) $(WILD_SPECIES_HELD_H): data/Species.c $(WILD_SPECIES_HELD_SCRIPT)
	$(PYTHON) $(WILD_SPECIES_HELD_SCRIPT)

$(EVOS_NARC): $(EVOS_DEPENDENCIES) $(LEVEL_UP_EVO_TABLES_C)
	$(CC) $(CFLAGS) -c $(EVOS_DEPENDENCIES) -o $(EVOS_OBJS)
	$(O2NARC) $(EVOS_OBJS) $@ -n

NARC_FILES += $(EVOS_NARC)
REQUIRED_DIRECTORIES += $(EVOS_DIR)


REGIONALDEX_DIR := $(BUILD)/a138
REGIONALDEX_NARC := $(BUILD_NARC)/a138.narc
REGIONALDEX_TARGET := $(FILESYS)/a/1/3/8
REGIONALDEX_DEPENDENCIES := data/RegionalDex.c
REGIONALDEX_OBJS := $(patsubst data/%.c,build/%.o,$(REGIONALDEX_DEPENDENCIES))
REGIONALDEX_BIN := $(REGIONALDEX_DIR)/pokezukan.bin

$(REGIONALDEX_NARC): $(REGIONALDEX_DEPENDENCIES)
	$(CC) $(CFLAGS) -c $(REGIONALDEX_DEPENDENCIES) -o $(REGIONALDEX_OBJS)
	$(OBJCOPY) -O binary $(REGIONALDEX_OBJS) $(REGIONALDEX_BIN)
	$(NARCHIVE) create $@ $(REGIONALDEX_DIR) -nf

NARC_FILES += $(REGIONALDEX_NARC)
REQUIRED_DIRECTORIES += $(REGIONALDEX_DIR)


TRAINERDATA_DIR := $(BUILD)/a055
TRAINERDATA_DIR_2 := $(BUILD)/a056
TRAINERDATA_NARC := $(BUILD_NARC)/a055.narc
TRAINERDATA_NARC_2 := $(BUILD_NARC)/a056.narc
TRAINERDATA_TARGET := $(FILESYS)/a/0/5/5
TRAINERDATA_TARGET_2 := $(FILESYS)/a/0/5/6
TRAINERDATA_DEPENDENCIES := $(BUILD)/trainers/.generated
TRAINERDATA_TRAINER_NAMES_DIR := $(BUILD)/rawtext/729

$(TRAINERDATA_NARC): $(TRAINERDATA_DEPENDENCIES)
	$(NARCHIVE) create $@ $(TRAINERDATA_DIR) -nf
	$(NARCHIVE) create $(TRAINERDATA_NARC_2) $(TRAINERDATA_DIR_2) -nf

NARC_FILES += $(TRAINERDATA_NARC)
REQUIRED_DIRECTORIES += $(TRAINERDATA_DIR) $(TRAINERDATA_DIR_2) $(TRAINERDATA_TRAINER_NAMES_DIR)
MSGDATA_COMPILETIME_DEPENDENCIES += $(BUILD)/rawtext/729.txt


TRAINERTEXT_DIR := $(BUILD)/trainer_text_map
TRAINERTEXT_DIR_2 := $(BUILD)/trainer_text_offsets
TRAINERTEXT_NARC := $(BUILD_NARC)/trainer_text_map.narc
TRAINERTEXT_NARC_2 := $(BUILD_NARC)/trainer_text_offsets.narc
TRAINERTEXT_TARGET := $(FILESYS)/a/0/5/7
TRAINERTEXT_TARGET_2 := $(FILESYS)/a/1/3/1
TRAINERTEXT_DEPENDENCIES := $(BUILD)/trainers/.generated

$(TRAINERTEXT_NARC): $(TRAINERTEXT_DEPENDENCIES)
	$(NARCHIVE) create $(TRAINERTEXT_NARC) $(TRAINERTEXT_DIR)
	$(NARCHIVE) create $(TRAINERTEXT_NARC_2) $(TRAINERTEXT_DIR_2)

NARC_FILES += $(TRAINERTEXT_NARC)
REQUIRED_DIRECTORIES += $(TRAINERTEXT_DIR) $(TRAINERTEXT_DIR_2) $(BUILD)/rawtext/728
MSGDATA_COMPILETIME_DEPENDENCIES += $(BUILD)/rawtext/728.txt

$(BUILD)/trainers/.generated: data/Trainers.c include/trainer_data.h include/constants/trainerclass.h include/constants/pokemon.h $(TRAINERDATAGEN)
	mkdir -p $(BUILD)/trainers
	mkdir -p $(BUILD_NARC)
	rm -rf $(TRAINERDATA_DIR) $(TRAINERDATA_DIR_2) $(TRAINERTEXT_DIR) $(TRAINERTEXT_DIR_2) $(BUILD)/rawtext/728 $(BUILD)/rawtext/729
	mkdir -p $(TRAINERDATA_DIR) $(TRAINERDATA_DIR_2) $(TRAINERTEXT_DIR) $(TRAINERTEXT_DIR_2) $(BUILD)/rawtext/728 $(BUILD)/rawtext/729
	$(TRAINERDATAGEN) $(TRAINERDATA_DIR) $(TRAINERDATA_DIR_2) $(TRAINERTEXT_DIR) $(TRAINERTEXT_DIR_2) $(BUILD)/rawtext
	touch $@

#FOOTPRINTS_DIR := $(BUILD)/a069
FOOTPRINTS_NARC := $(BUILD_NARC)/a069.narc
FOOTPRINTS_TARGET := $(FILESYS)/a/0/6/9
FOOTPRINTS_DEPENDENCIES_DIR := rawdata/footprints
FOOTPRINTS_DEPENDENCIES := $(wildcard $(FOOTPRINTS_DEPENDENCIES_DIR)/*)

$(FOOTPRINTS_NARC): $(FOOTPRINTS_DEPENDENCIES)
	$(NARCHIVE) create $@ $(FOOTPRINTS_DEPENDENCIES_DIR) -nf

NARC_FILES += $(FOOTPRINTS_NARC)


MOVE_ANIM_SCRIPT_OUTPUT_DIR := $(BUILD)/move
REQUIRED_DIRECTORIES += $(MOVE_ANIM_SCRIPT_OUTPUT_DIR)


MOVEANIM_DIR := $(MOVE_ANIM_SCRIPT_OUTPUT_DIR)/move_anim
MOVEANIM_NARC := $(BUILD_NARC)/a010.narc
MOVEANIM_TARGET := $(FILESYS)/a/0/1/0
MOVEANIM_DEPENDENCIES_DIR := armips/move/move_anim

MOVEANIM_SRCS := $(wildcard $(MOVEANIM_DEPENDENCIES_DIR)/*.s)
MOVEANIM_OBJS := $(patsubst $(MOVEANIM_DEPENDENCIES_DIR)/%.s,$(MOVEANIM_DIR)/0_%,$(MOVEANIM_SRCS))

$(MOVEANIM_DIR)/0_258: armips/include/config.s

$(MOVEANIM_DIR)/0_%:$(MOVEANIM_DEPENDENCIES_DIR)/%.s
	$(ARMIPS) $<

$(MOVEANIM_NARC): $(MOVEANIM_OBJS)
	$(NARCHIVE) create $@ $(MOVEANIM_DIR) -nf

NARC_FILES += $(MOVEANIM_NARC)
REQUIRED_DIRECTORIES += $(MOVEANIM_DIR)


MOVESUBANIM_DIR := $(MOVE_ANIM_SCRIPT_OUTPUT_DIR)/move_sub_anim
MOVESUBANIM_NARC := $(BUILD_NARC)/a061.narc
MOVESUBANIM_TARGET := $(FILESYS)/a/0/6/1
MOVESUBANIM_DEPENDENCIES_DIR := armips/move/move_sub_anim

MOVESUBANIM_SRCS := $(wildcard $(MOVESUBANIM_DEPENDENCIES_DIR)/*.s)
MOVESUBANIM_OBJS := $(patsubst $(MOVESUBANIM_DEPENDENCIES_DIR)/%.s,$(MOVESUBANIM_DIR)/1_%,$(MOVESUBANIM_SRCS))

$(MOVESUBANIM_DIR)/1_%:$(MOVESUBANIM_DEPENDENCIES_DIR)/%.s
	$(ARMIPS) $<

$(MOVESUBANIM_NARC): $(MOVESUBANIM_OBJS)
	$(NARCHIVE) create $@ $(MOVESUBANIM_DIR) -nf

NARC_FILES += $(MOVESUBANIM_NARC)
REQUIRED_DIRECTORIES += $(MOVESUBANIM_DIR)

clean_anim_scripts:
	rm -rf $(MOVE_ANIM_SCRIPT_OUTPUT_DIR) $(MOVEANIM_NARC) $(MOVESUBANIM_NARC)

MOVE_SEQ_DIR := $(MOVE_ANIM_SCRIPT_OUTPUT_DIR)/battle_move_seq
MOVE_SEQ_OBJ_DIR := $(MOVE_ANIM_SCRIPT_OUTPUT_DIR)/objects/battle_move_seq
MOVE_SEQ_NARC := $(BUILD_NARC)/a000.narc
MOVE_SEQ_TARGET := $(FILESYS)/a/0/0/0
MOVE_SEQ_DEPENDENCIES_DIR := data/battle_scripts/moves
MOVE_SEQ_CUSTOM_DIR := $(MOVE_SEQ_DEPENDENCIES_DIR)/custom

MOVE_SEQ_SRCS := $(wildcard $(MOVE_SEQ_DEPENDENCIES_DIR)/*.s)
MOVE_SEQ_CUSTOM_SRCS := $(wildcard $(MOVE_SEQ_CUSTOM_DIR)/*.s)
MOVE_SEQ_OBJS := $(patsubst $(MOVE_SEQ_DEPENDENCIES_DIR)/%.s,$(MOVE_SEQ_DIR)/0_%,$(MOVE_SEQ_SRCS))
MOVE_SEQ_OBJS += $(patsubst $(MOVE_SEQ_CUSTOM_DIR)/%.s,$(MOVE_SEQ_DIR)/1_%,$(MOVE_SEQ_CUSTOM_SRCS))

$(MOVE_SEQ_DIR)/0_%:$(MOVE_SEQ_DEPENDENCIES_DIR)/%.s
	$(AS) $(ASFLAGS) -c $< -o $(patsubst $(MOVE_SEQ_DEPENDENCIES_DIR)/%.s,$(MOVE_SEQ_OBJ_DIR)/0_%.o,$<)
	$(LD) -T $(C_SUBDIR)/linker.ld -o $(patsubst $(MOVE_SEQ_DEPENDENCIES_DIR)/%.s,$(MOVE_SEQ_OBJ_DIR)/0_%_linked.o,$<) $(patsubst $(MOVE_SEQ_DEPENDENCIES_DIR)/%.s,$(MOVE_SEQ_OBJ_DIR)/0_%.o,$<)
	$(OBJCOPY) -O binary $(patsubst $(MOVE_SEQ_DEPENDENCIES_DIR)/%.s,$(MOVE_SEQ_OBJ_DIR)/0_%_linked.o,$<) $@

$(MOVE_SEQ_DIR)/1_%:$(MOVE_SEQ_CUSTOM_DIR)/%.s
	$(AS) $(ASFLAGS) -c $< -o $(patsubst $(MOVE_SEQ_CUSTOM_DIR)/%.s,$(MOVE_SEQ_OBJ_DIR)/1_%.o,$<)
	$(LD) -T $(C_SUBDIR)/linker.ld -o $(patsubst $(MOVE_SEQ_CUSTOM_DIR)/%.s,$(MOVE_SEQ_OBJ_DIR)/1_%_linked.o,$<) $(patsubst $(MOVE_SEQ_CUSTOM_DIR)/%.s,$(MOVE_SEQ_OBJ_DIR)/1_%.o,$<)
	$(OBJCOPY) -O binary $(patsubst $(MOVE_SEQ_CUSTOM_DIR)/%.s,$(MOVE_SEQ_OBJ_DIR)/1_%_linked.o,$<) $@

$(MOVE_SEQ_NARC): $(MOVE_SEQ_OBJS)
	$(NARCHIVE) create $@ $(MOVE_SEQ_DIR) -nf

$(OUTPUT):$(LINK)

NARC_FILES += $(MOVE_SEQ_NARC)
REQUIRED_DIRECTORIES += $(MOVE_SEQ_DIR) $(MOVE_SEQ_OBJ_DIR)


BATTLE_EFF_DIR := $(MOVE_ANIM_SCRIPT_OUTPUT_DIR)/battle_eff_seq
BATTLE_EFF_OBJ_DIR := $(MOVE_ANIM_SCRIPT_OUTPUT_DIR)/objects/battle_eff_seq
BATTLE_EFF_NARC := $(BUILD_NARC)/a030.narc
BATTLE_EFF_TARGET := $(FILESYS)/a/0/3/0
BATTLE_EFF_DEPENDENCIES_DIR := data/battle_scripts/effects
BATTLE_EFF_CUSTOM_DIR := $(BATTLE_EFF_DEPENDENCIES_DIR)/custom

BATTLE_EFF_SRCS := $(wildcard $(BATTLE_EFF_DEPENDENCIES_DIR)/*.s)
BATTLE_EFF_CUSTOM_SRCS := $(wildcard $(BATTLE_EFF_CUSTOM_DIR)/*.s)
BATTLE_EFF_OBJS := $(patsubst $(BATTLE_EFF_DEPENDENCIES_DIR)/%.s,$(BATTLE_EFF_DIR)/0_%,$(BATTLE_EFF_SRCS))
BATTLE_EFF_OBJS += $(patsubst $(BATTLE_EFF_CUSTOM_DIR)/%.s,$(BATTLE_EFF_DIR)/1_%,$(BATTLE_EFF_CUSTOM_SRCS))

$(BATTLE_EFF_DIR)/0_%:$(BATTLE_EFF_DEPENDENCIES_DIR)/%.s
	$(AS) $(ASFLAGS) -c $< -o $(patsubst $(BATTLE_EFF_DEPENDENCIES_DIR)/%.s,$(BATTLE_EFF_OBJ_DIR)/0_%.o,$<)
	$(LD) -T $(C_SUBDIR)/linker.ld -o $(patsubst $(BATTLE_EFF_DEPENDENCIES_DIR)/%.s,$(BATTLE_EFF_OBJ_DIR)/0_%_linked.o,$<) $(patsubst $(BATTLE_EFF_DEPENDENCIES_DIR)/%.s,$(BATTLE_EFF_OBJ_DIR)/0_%.o,$<)
	$(OBJCOPY) -O binary $(patsubst $(BATTLE_EFF_DEPENDENCIES_DIR)/%.s,$(BATTLE_EFF_OBJ_DIR)/0_%_linked.o,$<) $@

$(BATTLE_EFF_DIR)/1_%:$(BATTLE_EFF_CUSTOM_DIR)/%.s
	$(AS) $(ASFLAGS) -c $< -o $(patsubst $(BATTLE_EFF_CUSTOM_DIR)/%.s,$(BATTLE_EFF_OBJ_DIR)/1_%.o,$<)
	$(LD) -T $(C_SUBDIR)/linker.ld -o $(patsubst $(BATTLE_EFF_CUSTOM_DIR)/%.s,$(BATTLE_EFF_OBJ_DIR)/1_%_linked.o,$<) $(patsubst $(BATTLE_EFF_CUSTOM_DIR)/%.s,$(BATTLE_EFF_OBJ_DIR)/1_%.o,$<)
	$(OBJCOPY) -O binary $(patsubst $(BATTLE_EFF_CUSTOM_DIR)/%.s,$(BATTLE_EFF_OBJ_DIR)/1_%_linked.o,$<) $@

$(BATTLE_EFF_NARC): $(BATTLE_EFF_OBJS)
	$(NARCHIVE) create $@ $(BATTLE_EFF_DIR) -nf

NARC_FILES += $(BATTLE_EFF_NARC)
REQUIRED_DIRECTORIES += $(BATTLE_EFF_DIR) $(BATTLE_EFF_OBJ_DIR)


BATTLE_SUB_DIR := $(MOVE_ANIM_SCRIPT_OUTPUT_DIR)/battle_sub_seq
BATTLE_SUB_OBJ_DIR := $(MOVE_ANIM_SCRIPT_OUTPUT_DIR)/objects/battle_sub_seq
BATTLE_SUB_NARC := $(BUILD_NARC)/a001.narc
BATTLE_SUB_TARGET := $(FILESYS)/a/0/0/1
BATTLE_SUB_DEPENDENCIES_DIR := data/battle_scripts/subscripts
BATTLE_SUB_CUSTOM_DIR := $(BATTLE_SUB_DEPENDENCIES_DIR)/custom

BATTLE_SUB_SRCS := $(wildcard $(BATTLE_SUB_DEPENDENCIES_DIR)/*.s)
BATTLE_SUB_CUSTOM_SRCS += $(wildcard $(BATTLE_SUB_CUSTOM_DIR)/*.s)
BATTLE_SUB_OBJS := $(patsubst $(BATTLE_SUB_DEPENDENCIES_DIR)/%.s,$(BATTLE_SUB_DIR)/1_%,$(BATTLE_SUB_SRCS))
BATTLE_SUB_OBJS += $(patsubst $(BATTLE_SUB_CUSTOM_DIR)/%.s,$(BATTLE_SUB_DIR)/2_%,$(BATTLE_SUB_CUSTOM_SRCS))

$(BATTLE_SUB_DIR)/1_subscript_0252_SNOW_WARNING: include/config.h

$(BATTLE_SUB_DIR)/1_%:$(BATTLE_SUB_DEPENDENCIES_DIR)/%.s
	$(AS) $(ASFLAGS) -c $< -o $(patsubst $(BATTLE_SUB_DEPENDENCIES_DIR)/%.s,$(BATTLE_SUB_OBJ_DIR)/1_%.o,$<)
	$(LD) -T $(C_SUBDIR)/linker.ld -o $(patsubst $(BATTLE_SUB_DEPENDENCIES_DIR)/%.s,$(BATTLE_SUB_OBJ_DIR)/1_%_linked.o,$<) $(patsubst $(BATTLE_SUB_DEPENDENCIES_DIR)/%.s,$(BATTLE_SUB_OBJ_DIR)/1_%.o,$<)
	$(OBJCOPY) -O binary $(patsubst $(BATTLE_SUB_DEPENDENCIES_DIR)/%.s,$(BATTLE_SUB_OBJ_DIR)/1_%_linked.o,$<) $@

$(BATTLE_SUB_DIR)/2_%:$(BATTLE_SUB_CUSTOM_DIR)/%.s
	$(AS) $(ASFLAGS) -c $< -o $(patsubst $(BATTLE_SUB_CUSTOM_DIR)/%.s,$(BATTLE_SUB_OBJ_DIR)/2_%.o,$<)
	$(LD) -T $(C_SUBDIR)/linker.ld -o $(patsubst $(BATTLE_SUB_CUSTOM_DIR)/%.s,$(BATTLE_SUB_OBJ_DIR)/2_%_linked.o,$<) $(patsubst $(BATTLE_SUB_CUSTOM_DIR)/%.s,$(BATTLE_SUB_OBJ_DIR)/2_%.o,$<)
	$(OBJCOPY) -O binary $(patsubst $(BATTLE_SUB_CUSTOM_DIR)/%.s,$(BATTLE_SUB_OBJ_DIR)/2_%_linked.o,$<) $@

$(BATTLE_SUB_NARC): $(BATTLE_SUB_OBJS)
	$(NARCHIVE) create $@ $(BATTLE_SUB_DIR) -nf

NARC_FILES += $(BATTLE_SUB_NARC)
REQUIRED_DIRECTORIES += $(BATTLE_SUB_DIR) $(BATTLE_SUB_OBJ_DIR)

clean_battle_scripts:
	rm -rf $(MOVE_ANIM_SCRIPT_OUTPUT_DIR) $(MOVE_SEQ_NARC) $(BATTLE_SUB_NARC) $(BATTLE_EFF_NARC)

BAGGFX_DIR := $(BUILD)/a015
BAGGFX_NARC := $(BUILD_NARC)/a015.narc
BAGGFX_TARGET := $(FILESYS)/a/0/1/5
BAGGFX_DEPENDENCIES_DIR := data/graphics/bag

BAGGFX_SRCS := $(wildcard $(BAGGFX_DEPENDENCIES_DIR)/*.png)
BAGGFX_OBJS := $(patsubst $(BAGGFX_DEPENDENCIES_DIR)/%.png,$(BAGGFX_DIR)/5_%.NCGR,$(BAGGFX_SRCS))

$(BAGGFX_DIR)/5_%.NCGR:$(BAGGFX_DEPENDENCIES_DIR)/%.png
	$(GFX) $< $@ -clobbersize -version101 -bitdepth 4

$(BAGGFX_NARC): $(BAGGFX_OBJS) $(BAGGFX_PALS)
	$(NARCHIVE) extract $(BAGGFX_TARGET) -o $(BAGGFX_DIR) -nf
	for n in $$(seq 95 $$(expr $$(ls $(BAGGFX_DIR) | wc -l) - 1)); do rm -f $(BAGGFX_DIR)/5_$$n; done
	$(NARCHIVE) create $@ $(BAGGFX_DIR) -nf

NARC_FILES += $(BAGGFX_NARC)
REQUIRED_DIRECTORIES += $(BAGGFX_DIR)

OVERWORLDS_DIR := $(BUILD)/pokemonow
OVERWORLDS_NARC := $(BUILD_NARC)/pokemonow.narc
OVERWORLDS_TARGET := $(FILESYS)/a/0/8/1
OVERWORLDS_DEPENDENCIES_DIR := data/graphics/overworlds

OVERWORLDS_SRCS := $(wildcard $(OVERWORLDS_DEPENDENCIES_DIR)/*.png) $(wildcard $(OVERWORLDS_DEPENDENCIES_DIR)/*.bin) $(wildcard $(OVERWORLDS_DEPENDENCIES_DIR)/*.json) $(wildcard $(OVERWORLDS_DEPENDENCIES_DIR)/*.pal)
OVERWORLDS_OBJS := $(patsubst $(OVERWORLDS_DEPENDENCIES_DIR)/%.png,$(OVERWORLDS_DIR)/1_%.btx0,$(OVERWORLDS_SRCS)) $(patsubst $(OVERWORLDS_DEPENDENCIES_DIR)/%.bin,$(OVERWORLDS_DIR)/1_%.bin,$(OVERWORLDS_SRCS))

OVERWORLDS_CUSTOM_SRCS := $(wildcard $(OVERWORLDS_DEPENDENCIES_DIR)/custom/*.png) $(wildcard $(OVERWORLDS_DEPENDENCIES_DIR)/custom/*.json) $(wildcard $(OVERWORLDS_DEPENDENCIES_DIR)/custom/*.pal)
OVERWORLDS_CUSTOM_OBJS := $(patsubst $(OVERWORLDS_DEPENDENCIES_DIR)/custom/%.png,$(OVERWORLDS_DIR)/2_%.btx0,$(OVERWORLDS_CUSTOM_SRCS))

# Props with fixed NARC indices appended after the follower files.
OVERWORLDS_APPEND_DIR := $(OVERWORLDS_DEPENDENCIES_DIR)/appended
OVERWORLDS_APPEND_SRCS := $(wildcard $(OVERWORLDS_APPEND_DIR)/*.png) $(wildcard $(OVERWORLDS_APPEND_DIR)/*.json) $(wildcard $(OVERWORLDS_APPEND_DIR)/*.pal)
OVERWORLDS_APPEND_OBJS := $(patsubst $(OVERWORLDS_APPEND_DIR)/%.png,$(OVERWORLDS_DIR)/4_%.btx0,$(filter %.png,$(OVERWORLDS_APPEND_SRCS)))

# add your own overworld sources here
ALL_OVERWORLDS_SRCS += $(OVERWORLDS_SRCS) $(OVERWORLDS_CUSTOM_SRCS) $(OVERWORLDS_APPEND_SRCS)
ALL_OVERWORLDS_OBJS += $(OVERWORLDS_OBJS) $(OVERWORLDS_CUSTOM_OBJS) $(OVERWORLDS_APPEND_OBJS)

$(OVERWORLDS_DIR)/1_%.btx0:$(OVERWORLDS_DEPENDENCIES_DIR)/%.png $(OVERWORLDS_DEPENDENCIES_DIR)/%.json $(OVERWORLDS_DEPENDENCIES_DIR)/%*.pal
	$(BTX) $< $@

$(OVERWORLDS_DIR)/1_%.bin:$(OVERWORLDS_DEPENDENCIES_DIR)/%.bin
	cp -f $< $@

$(OVERWORLDS_DIR)/2_%.btx0:$(OVERWORLDS_DEPENDENCIES_DIR)/custom/%.png $(OVERWORLDS_DEPENDENCIES_DIR)/custom/%.json $(OVERWORLDS_DEPENDENCIES_DIR)/custom/%*.pal
	$(BTX) $< $@

# and then followers are 3_

$(OVERWORLDS_DIR)/4_%.btx0:$(OVERWORLDS_APPEND_DIR)/%.png $(OVERWORLDS_APPEND_DIR)/%.json $(OVERWORLDS_APPEND_DIR)/%*.pal
	$(BTX) $< $@

$(OVERWORLDS_NARC): $(ALL_OVERWORLDS_SRCS) $(ALL_OVERWORLDS_OBJS)
	@find $(OVERWORLDS_DIR) -mindepth 1 -maxdepth 1 -printf '%f\n' | LC_ALL=C sort | \
	    awk -F '[_.]' '/^4_/ && $$2 != NR - 1 { print "Overworld index mismatch: " $$0 " sorts at " NR - 1; exit 1 }'
	$(NARCHIVE) create $@ $(OVERWORLDS_DIR) -nf

NARC_FILES += $(OVERWORLDS_NARC)
REQUIRED_DIRECTORIES += $(OVERWORLDS_DIR)


DEXGFX_DIR := $(BUILD)/dexgfx
DEXGFX_NARC := $(BUILD_NARC)/dexgfx.narc
DEXGFX_TARGET := $(FILESYS)/a/0/6/8
DEXGFX_DEPENDENCIES_DIR := rawdata/dex_gfx
DEXGFX_DEPENDENCIES := $(wildcard $(DEXGFX_DEPENDENCIES_DIR)/*)

$(DEXGFX_NARC): $(DEXGFX_DEPENDENCIES)
	$(NARCHIVE) extract $(DEXGFX_TARGET) -o $(DEXGFX_DIR) -nf
	cp -r $(DEXGFX_DEPENDENCIES_DIR)/. $(DEXGFX_DIR)
	$(NARCHIVE) create $@ $(DEXGFX_DIR) -nf

NARC_FILES += $(DEXGFX_NARC)


BATTLEGFX_DIR := $(BUILD)/battlegfx
BATTLEGFX_NARC := $(BUILD_NARC)/battlegfx.narc
BATTLEGFX_TARGET := $(FILESYS)/a/0/0/8
BATTLEGFX_DEPENDENCIES_DIR := rawdata/battle_gfx
BATTLEWEATHERGFX_DEPENDENCIES_DIR := rawdata/weather_icons
BATTLEGFX_DEPENDENCIES := $(wildcard $(BATTLEGFX_DEPENDENCIES_DIR)/*) $(wildcard $(BATTLEWEATHERGFX_DEPENDENCIES_DIR)/*)
DREAM_BALL_GFX_DIR := rawdata/dream_ball
DREAM_BALL_GFX := $(addprefix $(DREAM_BALL_GFX_DIR)/dream_ball.,ncgr nclr ncer nanr)
DREAM_BALL_GFX_STAGER := scripts/build/stage_dream_ball_graphics.py

ITEM_STYLE_DEPENDENCIES := $(wildcard $(BATTLEWEATHERGFX_DEPENDENCIES_DIR)/*_hud.png)

# terrain art are only 8bpp pngs and are compressed
TERRAIN_DEPENDENCIES := $(wildcard $(BATTLEWEATHERGFX_DEPENDENCIES_DIR)/*_terrain.png)
BATTLEGFX_NOITEM_DEPENDENCIES := $(filter-out $(wildcard $(BATTLEGFX_DEPENDENCIES_DIR)/*),$(filter-out $(ITEM_STYLE_DEPENDENCIES) $(TERRAIN_DEPENDENCIES),$(BATTLEGFX_DEPENDENCIES)))

$(BATTLEGFX_NARC): $(BATTLEGFX_DEPENDENCIES) $(DREAM_BALL_GFX) $(DREAM_BALL_GFX_STAGER) $(BASE)/arm9.bin
	$(NARCHIVE) extract $(BATTLEGFX_TARGET) -o $(BATTLEGFX_DIR) -nf
	find $(BATTLEGFX_DIR) -maxdepth 1 -type f -name '8_*' \
	| awk -F'[/_-]' '{n=$$NF; sub(/[^0-9].*/,"",n); if (n >= 346) print $$0}' \
	| xargs -r rm -f
	cp -r $(BATTLEGFX_DEPENDENCIES_DIR)/. $(BATTLEGFX_DIR)
	for file in $(ITEM_STYLE_DEPENDENCIES); do $(GFX) $$file $(BATTLEGFX_DIR)/$$(basename $$file .png)-00.NCGR -clobbersize -version101 -bitdepth 4; $(GFX) $$file $(BATTLEGFX_DIR)/$$(basename $$file .png)-01.NCLR -ir -bitdepth 4; done
	for file in $(BATTLEGFX_NOITEM_DEPENDENCIES); do $(GFX) $$file $(BATTLEGFX_DIR)/$$(basename $$file .png)-00.NCGR; $(GFX) $$file $(BATTLEGFX_DIR)/$$(basename $$file .png)-01.NCLR -bitdepth 8 -nopad -comp 10; done

# pack pngs as 8bpp so it matches source
	for file in $(TERRAIN_DEPENDENCIES); do \
		$(GFX) $$file $(BATTLEGFX_DIR)/$$(basename $$file .png)-00.NCGR -bitdepth 8; \
		$(GFX) $$file $(BATTLEGFX_DIR)/$$(basename $$file .png)-01.NCLR -bitdepth 8 -nopad -comp 10; \
		$(GFX) $(BATTLEGFX_DIR)/$$(basename $$file .png)-00.NCGR $(BATTLEGFX_DIR)/$$(basename $$file .png)-00.NCGR.lz; \
		rm $(BATTLEGFX_DIR)/$$(basename $$file .png)-00.NCGR; \
	done
	$(PYTHON) $(DREAM_BALL_GFX_STAGER) $(DREAM_BALL_GFX_DIR) $(BATTLEGFX_DIR)
	$(NARCHIVE) create $@ $(BATTLEGFX_DIR) -nf

NARC_FILES += $(BATTLEGFX_NARC)


OTHERPOKE_DIR := $(BUILD)/otherpoke
OTHERPOKE_NARC := $(BUILD_NARC)/otherpoke.narc
OTHERPOKE_TARGET := $(FILESYS)/a/1/1/4
OTHERPOKE_DEPENDENCIES_DIR := rawdata/otherpoke
OTHERPOKE_DEPENDENCIES := $(wildcard $(OTHERPOKE_DEPENDENCIES_DIR)/*)

$(OTHERPOKE_NARC): $(OTHERPOKE_DEPENDENCIES)
	$(NARCHIVE) extract $(OTHERPOKE_TARGET) -o $(OTHERPOKE_DIR) -nf
	@rm -f $(OTHERPOKE_DIR)/4_212 $(OTHERPOKE_DIR)/4_213
	$(GFX) $(OTHERPOKE_DEPENDENCIES_DIR)/arceus-fairy-normal.pal $(OTHERPOKE_DIR)/4_212.NCLR -bitdepth 8 -nopad -comp 10
	$(GFX) $(OTHERPOKE_DEPENDENCIES_DIR)/arceus-fairy-shiny.pal $(OTHERPOKE_DIR)/4_213.NCLR -bitdepth 8 -nopad -comp 10
	$(NARCHIVE) create $@ $(OTHERPOKE_DIR) -nf

NARC_FILES += $(OTHERPOKE_NARC)


ENCOUNTER_DIR := $(BUILD)/a037
ENCOUNTER_NARC := $(BUILD_NARC)/encounters.narc
ENCOUNTER_TARGET := $(FILESYS)/a/0/3/7
ENCOUNTER_DEPENDENCIES := data/Encounters.c
ENCOUNTER_DATA_OBJS := $(patsubst data/%.c,$(BUILD)/%.o,$(ENCOUNTER_DEPENDENCIES))

$(ENCOUNTER_NARC): $(ENCOUNTER_DEPENDENCIES)
	$(CC) $(CFLAGS) -c $(ENCOUNTER_DEPENDENCIES) -o $(ENCOUNTER_DATA_OBJS)
	$(O2NARC) $(ENCOUNTER_DATA_OBJS) $@ -n

NARC_FILES += $(ENCOUNTER_NARC)
REQUIRED_DIRECTORIES += $(ENCOUNTER_DIR)


SAFARI_ENCOUNTER_DIR := $(BUILD)/a230
SAFARI_ENCOUNTER_NARC := $(BUILD_NARC)/safari.narc
SAFARI_ENCOUNTER_TARGET := $(FILESYS)/a/2/3/0
SAFARI_ENCOUNTER_DEPENDENCIES := data/SafariEncounters.c
SAFARI_ENCOUNTER_OBJS := $(patsubst data/%.c,$(BUILD)/%.o,$(SAFARI_ENCOUNTER_DEPENDENCIES))

$(SAFARI_ENCOUNTER_NARC): $(SAFARI_ENCOUNTER_DEPENDENCIES)
	$(CC) $(CFLAGS) -c $(SAFARI_ENCOUNTER_DEPENDENCIES) -o $(SAFARI_ENCOUNTER_OBJS)
	$(O2NARC) $(SAFARI_ENCOUNTER_OBJS) $@

NARC_FILES += $(SAFARI_ENCOUNTER_NARC)
REQUIRED_DIRECTORIES += $(SAFARI_ENCOUNTER_DIR)


SDAT_DIR := $(BUILD)/sdat
SDAT_OBJ_DIR := $(SDAT_DIR)/build
SDAT_FILES_DIR := $(SDAT_DIR)/Files
SDAT_BUILD := $(BUILD_NARC)/gs_sound_data.sdat
SDAT_TARGET := $(FILESYS)/data/sound/gs_sound_data.sdat
SDAT_DEPENDENCIES_DIR := sound/cries

SDAT_SRCS := $(wildcard $(SDAT_DEPENDENCIES_DIR)/*.wav)
SDAT_SWAR_OBJS := $(patsubst $(SDAT_DEPENDENCIES_DIR)/%.wav,$(SDAT_OBJ_DIR)/WAVARC/WAVE_ARC_PV%/00.swav,$(SDAT_SRCS))

$(SDAT_OBJ_DIR)/WAVARC/WAVE_ARC_PV%/00.swav:$(SDAT_DEPENDENCIES_DIR)/%.wav
	mkdir -p $(SDAT_OBJ_DIR)/WAVARC/WAVE_ARC_PV$$(basename "$<" .wav)
	$(NTRWAVTOOL) $< $@ 16384 --adpcm-xq $(ADPCMXQ) --temp-file-dir build/sdat/temp

# we need to unpack the sdat
# move the swav/sbnk over
# swar rebuilding is handled by sdattool
# reorder cries 387+ to be numerical order in the FileBlock.json and InfoBlock.json
$(SDAT_BUILD):$(SDAT_SWAR_OBJS)
	$(SDATTOOL) -u $(SDAT_TARGET) $(SDAT_DIR)
	cp -rf $(SDAT_OBJ_DIR)/* $(SDAT_FILES_DIR)
	@# trigger rebuild here
	rm -rf $(SDAT_FILES_DIR)/WAVARC/*.swar
	$(PYTHON) scripts/build/rebuild_json.py
	$(SDATTOOL) -b $@ $(SDAT_DIR)

NARC_FILES += $(SDAT_BUILD)
REQUIRED_DIRECTORIES += $(SDAT_DIR) $(SDAT_OBJ_DIR) $(SDAT_OBJ_DIR)/BANK build/sdat/temp

FONT_DIR := $(BUILD)/font
FONT_NARC := $(BUILD_NARC)/font.narc
FONT_TARGET := $(FILESYS)/a/0/1/6
FONT_DEPENDENCIES_DIR := rawdata/font
FONT_DEPENDENCIES := $(wildcard $(FONT_DEPENDENCIES_DIR)/*)

$(FONT_NARC): $(FONT_DEPENDENCIES)
	$(NARCHIVE) extract $(FONT_TARGET) -o $(FONT_DIR) -nf
	cp -r $(FONT_DEPENDENCIES_DIR)/. $(FONT_DIR)
	$(NARCHIVE) create $@ $(FONT_DIR) -nf

NARC_FILES += $(FONT_NARC)

TEXTBOX_DIR := $(BUILD)/textbox
TEXTBOX_NARC := $(BUILD_NARC)/textbox.narc
TEXTBOX_TARGET := $(FILESYS)/a/0/3/8
TEXTBOX_DEPENDENCIES_DIR := rawdata/textbox
TEXTBOX_DEPENDENCIES := $(wildcard $(TEXTBOX_DEPENDENCIES_DIR)/*)

$(TEXTBOX_NARC): $(TEXTBOX_DEPENDENCIES)
	$(NARCHIVE) extract $(TEXTBOX_TARGET) -o $(TEXTBOX_DIR) -nf
	cp -r $(TEXTBOX_DEPENDENCIES_DIR)/. $(TEXTBOX_DIR)
	$(NARCHIVE) create $@ $(TEXTBOX_DIR) -nf

NARC_FILES += $(TEXTBOX_NARC)


BALL_SPA_DIR := $(BUILD)/ball_spa
BALL_SPA_NARC := $(BUILD_NARC)/ball_spa.narc
BALL_SPA_TARGET := $(FILESYS)/a/0/9/5
BALL_SPA_DEPENDENCIES_DIR := rawdata/ball_spa
BALL_SPA_DEPENDENCIES := $(wildcard $(BALL_SPA_DEPENDENCIES_DIR)/*)

$(BALL_SPA_NARC): $(BALL_SPA_DEPENDENCIES)
	$(NARCHIVE) extract $(BALL_SPA_TARGET) -o $(BALL_SPA_DIR) -nf
	cp -r $(BALL_SPA_DEPENDENCIES_DIR)/. $(BALL_SPA_DIR)
	$(NARCHIVE) create $@ $(BALL_SPA_DIR) -nf

NARC_FILES += $(BALL_SPA_NARC)


PW_POKEGRA_DIR := $(BUILD)/pw_pokegra
PW_POKEGRA_ART_DIR := $(BUILD)/pw_pokegra_int
PW_POKEGRA_NARC := $(BUILD_NARC)/pw_pokegra.narc
PW_POKEGRA_TARGET := $(FILESYS)/a/2/5/6
PW_POKEGRA_DEPENDENCIES_DIR := data/graphics/pokewalker/sprites
PW_POKEGRA_DEPENDENCIES := $(wildcard $(PW_POKEGRA_DEPENDENCIES_DIR)/*)
PW_POKEGRA_OBJS := $(patsubst $(PW_POKEGRA_DEPENDENCIES_DIR)/%.png,$(PW_POKEGRA_DIR)/%.lz,$(PW_POKEGRA_DEPENDENCIES))

$(PW_POKEGRA_ART_DIR)/%.2bpp: $(PW_POKEGRA_DEPENDENCIES_DIR)/%.png
	$(ENCODEPWIMG) 0x600 $< $@

$(PW_POKEGRA_DIR)/%.lz: $(PW_POKEGRA_ART_DIR)/%.2bpp
	$(GFX) $< $@

$(PW_POKEGRA_NARC): $(PW_POKEGRA_OBJS)
	$(NARCHIVE) create $@ $(PW_POKEGRA_DIR) -nf

NARC_FILES += $(PW_POKEGRA_NARC)
REQUIRED_DIRECTORIES += $(PW_POKEGRA_DIR) $(PW_POKEGRA_ART_DIR)


PW_POKEICON_DIR := $(BUILD)/pw_pokeicon
PW_POKEICON_ART_DIR := $(BUILD)/pw_pokeicon_int
PW_POKEICON_NARC := $(BUILD_NARC)/pw_pokeicon.narc
PW_POKEICON_TARGET := $(FILESYS)/a/2/4/8
PW_POKEICON_DEPENDENCIES_DIR := data/graphics/pokewalker/icons
PW_POKEICON_DEPENDENCIES := $(wildcard $(PW_POKEICON_DEPENDENCIES_DIR)/*)
PW_POKEICON_OBJS := $(patsubst $(PW_POKEICON_DEPENDENCIES_DIR)/%.png,$(PW_POKEICON_DIR)/%.lz,$(PW_POKEICON_DEPENDENCIES))

$(PW_POKEICON_ART_DIR)/%.2bpp: $(PW_POKEICON_DEPENDENCIES_DIR)/%.png
	$(ENCODEPWIMG) 0x180 $< $@

$(PW_POKEICON_DIR)/%.lz: $(PW_POKEICON_ART_DIR)/%.2bpp
	$(GFX) $< $@

$(PW_POKEICON_NARC): $(PW_POKEICON_OBJS)
	$(NARCHIVE) create $@ $(PW_POKEICON_DIR) -nf

NARC_FILES += $(PW_POKEICON_NARC)
REQUIRED_DIRECTORIES += $(PW_POKEICON_DIR) $(PW_POKEICON_ART_DIR)


SCR_SEQ_DIR := $(BUILD)/a012
SCR_SEQ_NARC := $(BUILD_NARC)/scr_seq.narc
SCR_SEQ_TARGET := $(FILESYS)/a/0/1/2
SCR_SEQ_DEPENDENCIES_DIR := armips/scr_seq
SCR_SEQ_PATCH_ONLY := $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_t20_mom_script0.s $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_falkner_gym_slot1.s $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_falkner_gym_slot2.s $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_falkner_gym_slot3.s $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_falkner_gym_slot4.s $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_falkner_gym_slot5.s $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_morty_gym_slot1.s $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_pryce_gym_slot1.s $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_pryce_gym_hm_ext.s $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_jasmine_gym_slot0.s $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_clair_gym_slot13.s $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_brock_gym_slot0.s $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_misty_gym_slot0.s $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_surge_gym_slot23.s $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_janine_gym_slot1.s $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_blue_gym_slot0.s $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_erika_gym_slot0.s $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_sabrina_gym_slot0.s $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_blaine_gym_slot0.s $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_bugsy_gym_slot1.s $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_whitney_gym_slot0.s $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_chuck_gym_slot0.s $(SCR_SEQ_DEPENDENCIES_DIR)/kanto_waters_landings.s
SCR_SEQ_PATCH_ONLY += $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_center_unown.s $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_center_plates.s $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_center_fossils.s
SCR_SEQ_PATCH_ONLY += $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_center_research_advice.s
SCR_SEQ_PATCH_ONLY += $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_alph_roamer_notice.s
SCR_SEQ_PATCH_ONLY += $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_cave_flash.s
SCR_SEQ_PATCH_ONLY += $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_power_plant.s
SCR_SEQ_PATCH_ONLY += $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_lavender.s
SCR_SEQ_PATCH_ONLY += $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_saffron.s
SCR_SEQ_PATCH_ONLY += $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_00007_D02R0101.s
SCR_SEQ_PATCH_ONLY += $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_00181_R05R0202.s
SCR_SEQ_PATCH_ONLY += $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_daycare_egg_pickup.s
SCR_SEQ_PATCH_ONLY += $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_ev_camp.s
SCR_SEQ_PATCH_ONLY += $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_coin_seller.s
SCR_SEQ_PATCH_ONLY += $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_route29_runner.s
SCR_SEQ_DEPENDENCIES := $(filter-out $(SCR_SEQ_PATCH_ONLY),$(wildcard $(SCR_SEQ_DEPENDENCIES_DIR)/*.s))
SCR_SEQ_ALPH_NOTICE_DEPS := scripts/build/patch_alph_roamer_notice.py armips/include/unown_roamer_release.inc armips/include/flags.s
SCR_SEQ_NEW_BARK_PATCH_DEPS := scripts/build/patch_new_bark_intro.py tools/patch_scr_seq_t20_mom.py
SCR_SEQ_VIOLET_GATE_PATCH := scripts/build/patch_violet_gate_recorder.py
SCR_SEQ_VIOLET_GATE_PATCH += scripts/build/patch_violet_story.py
UNION_CAVE_PLATE_PATCH := scripts/build/patch_union_cave_plate.py
$(SCR_SEQ_NARC): $(UNION_CAVE_PLATE_PATCH) tools/patch_scr_seq_t23_azalea.py scripts/build/patch_route36_rock_smash.py
$(SCR_SEQ_NARC): scripts/build/patch_goldenrod_story.py
$(SCR_SEQ_NARC): scripts/build/patch_route34_story.py
$(SCR_SEQ_NARC): scripts/build/patch_ilex_kimono.py
$(SCR_SEQ_NARC): scripts/build/patch_ecruteak_story.py
$(SCR_SEQ_NARC): scripts/build/patch_olivine_story.py
$(SCR_SEQ_NARC): tools/patch_scr_seq_t28_rocket.py
$(SCR_SEQ_NARC): scripts/build/patch_cianwood_rewards.py tools/patch_scr_seq_t24_ferry.py
$(SCR_SEQ_NARC): scripts/build/patch_route42_story.py
$(SCR_SEQ_NARC): scripts/build/patch_lake_of_rage_story.py
$(SCR_SEQ_NARC): scripts/build/patch_blackthorn_story.py
$(SCR_SEQ_NARC): scripts/build/patch_dark_cave_reward.py
$(SCR_SEQ_NARC): scripts/build/patch_power_plant.py
$(SCR_SEQ_NARC): scripts/build/patch_vermilion_story.py
$(SCR_SEQ_NARC): scripts/build/patch_celadon_story.py
$(SCR_SEQ_NARC): scripts/build/patch_route25_prize.py
$(SCR_SEQ_NARC): tools/patch_scr_seq_gym_bugsy.py
$(SCR_SEQ_NARC): scripts/build/patch_cinnabar_story.py
$(SCR_SEQ_NARC): scripts/build/patch_lavender.py
$(SCR_SEQ_NARC): scripts/build/patch_saffron.py tools/patch_scr_seq_train.py
$(SCR_SEQ_NARC): scripts/build/patch_pallet_story.py
$(SCR_SEQ_NARC): scripts/build/patch_cherrygrove_rival.py
$(SCR_SEQ_NARC): $(wildcard tools/patch_scr_seq_*_rod_guru.py) tools/patch_scr_seq_olivine_gym_story.py scripts/build/verify_rod_guru_layouts.py
$(SCR_SEQ_NARC): tools/append_scr_seq_script.py scripts/build/patch_cerulean_story.py
$(SCR_SEQ_NARC): tools/patch_scr_seq_gym_brock.py

$(SCR_SEQ_NARC): scripts/build/patch_coin_seller.py
$(SCR_SEQ_NARC): scripts/build/patch_route29_runner.py
$(SCR_SEQ_NARC): $(SCR_SEQ_DEPENDENCIES) $(SCR_SEQ_PATCH_ONLY) $(SCR_SEQ_ALPH_NOTICE_DEPS) armips/include/gym_pokemon_hint_menu.inc $(SCR_SEQ_NEW_BARK_PATCH_DEPS) $(SCR_SEQ_VIOLET_GATE_PATCH) armips/include/openworld_story_skip_flags.inc include/config.h scripts/build/patch_bug_contest_daily.py scripts/build/patch_route30_apricorn_box.py scripts/build/patch_route30_story.py tools/append_scr_seq_script.py scripts/build/patch_shard_traders.py scripts/build/patch_field_hm_badges.py scripts/build/patch_r32_outdoor_rod_guru.py scripts/build/patch_center_relearner.py scripts/build/patch_center_apricorn.py scripts/build/patch_center_abra.py scripts/build/patch_center_rest.py scripts/build/patch_center_researchers.py
	$(PYTHON) tools/extract_scr_seq_vanilla.py $(SCR_SEQ_DIR)
	$(PYTHON) -m scripts.build.patch_pallet_story $(SCR_SEQ_DIR)
	$(PYTHON) -m scripts.build.patch_cherrygrove_rival $(SCR_SEQ_DIR)/2_850
	$(PYTHON) scripts/build/patch_bug_contest_daily.py $(SCR_SEQ_DIR)
	$(PYTHON) -m scripts.build.patch_route36_rock_smash $(SCR_SEQ_DIR)/2_243
	$(PYTHON) -m scripts.build.patch_goldenrod_story $(SCR_SEQ_DIR)
	$(PYTHON) scripts/build/patch_route30_apricorn_box.py $(SCR_SEQ_DIR)/2_227
	$(PYTHON) -m scripts.build.patch_route30_story $(SCR_SEQ_DIR)/2_227 $(SCR_SEQ_DIR)/2_229
	$(PYTHON) -m scripts.build.patch_violet_gate_recorder $(SCR_SEQ_DIR)/2_231
	$(PYTHON) -m scripts.build.patch_violet_story $(SCR_SEQ_DIR)/2_857 $(SCR_SEQ_DIR)/2_630 $(SCR_SEQ_DIR)/2_018
	$(PYTHON) -m scripts.build.patch_union_cave_plate header $(SCR_SEQ_DIR)/2_319
	for file in $(SCR_SEQ_DEPENDENCIES); do $(ARMIPS) $$file; done
	$(ARMIPS) $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_cave_flash.s
	$(ARMIPS) $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_00007_D02R0101.s
	$(ARMIPS) $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_00181_R05R0202.s
	$(PYTHON) scripts/build/patch_field_hm_badges.py $(SCR_SEQ_DIR) --cave-flash $(BUILD)/cave_flash.bin
	$(PYTHON) -m scripts.build.patch_ilex_kimono scripts $(SCR_SEQ_DIR)/2_092 $(BUILD)/ilex_kimono.bin $(BUILD)/ilex_headbutt.bin
	$(PYTHON) tools/patch_scr_seq_r32_badge.py $(SCR_SEQ_DIR)/2_232
	$(PYTHON) -m scripts.build.patch_route42_story scripts $(SCR_SEQ_DIR)
	$(PYTHON) -m scripts.build.patch_lake_of_rage_story scripts $(SCR_SEQ_DIR)/2_938
	$(PYTHON) -m scripts.build.patch_lake_of_rage_story gate-scripts $(SCR_SEQ_DIR)/2_256
	$(PYTHON) tools/patch_scr_seq_w40_ferry.py $(SCR_SEQ_DIR)/2_962
	$(PYTHON) tools/patch_scr_seq_t24_ferry.py $(SCR_SEQ_DIR)/2_875
	$(PYTHON) -m scripts.build.patch_cianwood_rewards $(SCR_SEQ_DIR)
	$(PYTHON) tools/patch_scr_seq_r31_ferry.py $(SCR_SEQ_DIR)/2_230
	$(PYTHON) tools/patch_scr_seq_r45_ferry.py $(SCR_SEQ_DIR)/2_258
	$(PYTHON) tools/patch_scr_seq_r46_ferry.py $(SCR_SEQ_DIR)/2_259
	$(PYTHON) tools/patch_scr_seq_r44_rod_guru.py $(SCR_SEQ_DIR)/2_257
	$(PYTHON) scripts/build/verify_r44_rod_guru_patch.py $(SCR_SEQ_DIR)/2_257
	$(PYTHON) tools/patch_scr_seq_t30_ferry.py $(SCR_SEQ_DIR)/2_941
	$(PYTHON) -m scripts.build.patch_blackthorn_story scripts $(SCR_SEQ_DIR)
	$(PYTHON) -m scripts.build.patch_dark_cave_reward $(SCR_SEQ_DIR)/2_108
	$(PYTHON) tools/patch_scr_seq_kanto_waters_ferry.py $(SCR_SEQ_DIR)/2_735 $(SCR_SEQ_DIR)/2_958 $(SCR_SEQ_DIR)/2_960 $(SCR_SEQ_DIR)/2_961 $(SCR_SEQ_DIR)/2_815
	$(PYTHON) tools/patch_scr_seq_r34_rod_guru.py $(SCR_SEQ_DIR)/2_237
	$(PYTHON) scripts/build/verify_r34_rod_guru_scr_seq.py $(SCR_SEQ_DIR)/2_237
	$(ARMIPS) $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_daycare_egg_pickup.s
	$(ARMIPS) $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_ev_camp.s
	$(PYTHON) -m scripts.build.patch_route34_story scripts $(SCR_SEQ_DIR)
	# Both fishing houses have one NPC and identical dialogue indices.
	cp $(SCR_SEQ_DIR)/2_200 $(SCR_SEQ_DIR)/2_918
	$(PYTHON) tools/patch_scr_seq_viridian_rod_guru.py $(SCR_SEQ_DIR)/2_741
	$(PYTHON) scripts/build/verify_viridian_rod_guru_scr_seq.py $(SCR_SEQ_DIR)/2_741
	$(PYTHON) tools/patch_scr_seq_vermilion_rod_guru.py $(SCR_SEQ_DIR)/2_776
	$(PYTHON) scripts/build/verify_vermilion_rod_guru_scr_seq.py $(SCR_SEQ_DIR)/2_776
	$(PYTHON) scripts/build/verify_r12_rod_guru_scr_seq.py $(SCR_SEQ_DIR)/2_200
	$(PYTHON) tools/patch_scr_seq_fuchsia_rod_guru.py $(SCR_SEQ_DIR)/2_807
	$(PYTHON) scripts/build/verify_fuchsia_rod_guru_scr_seq.py $(SCR_SEQ_DIR)/2_807
	$(PYTHON) scripts/build/patch_shard_traders.py $(SCR_SEQ_DIR)
	$(PYTHON) tools/patch_scr_seq_r24_rod_guru.py $(SCR_SEQ_DIR)/2_215
	$(PYTHON) scripts/build/verify_r24_rod_guru_scr_seq.py $(SCR_SEQ_DIR)/2_215
	$(PYTHON) tools/patch_scr_seq_r25_rod_guru.py $(SCR_SEQ_DIR)/2_216
	$(PYTHON) scripts/build/patch_route25_prize.py $(SCR_SEQ_DIR)/2_216
	$(PYTHON) -m scripts.build.patch_cerulean_story fan $(SCR_SEQ_DIR)/2_758
	$(PYTHON) -m scripts.build.patch_cerulean_story photo $(SCR_SEQ_DIR)/2_216
	$(PYTHON) scripts/build/verify_r25_rod_guru_scr_seq.py $(SCR_SEQ_DIR)/2_216
	$(PYTHON) scripts/build/patch_r32_outdoor_rod_guru.py scripts $(SCR_SEQ_DIR)/2_232
	$(PYTHON) scripts/build/patch_center_relearner.py scripts $(SCR_SEQ_DIR)/2_233
	$(PYTHON) scripts/build/patch_center_apricorn.py scripts $(SCR_SEQ_DIR)/2_233
	$(PYTHON) scripts/build/patch_center_abra.py scripts $(SCR_SEQ_DIR)/2_233
	$(PYTHON) scripts/build/patch_center_rest.py $(SCR_SEQ_DIR)/2_233
	$(PYTHON) scripts/build/patch_center_researchers.py scripts $(SCR_SEQ_DIR)/2_233
	$(ARMIPS) $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_alph_roamer_notice.s
	$(PYTHON) -m scripts.build.patch_alph_roamer_notice $(SCR_SEQ_DIR)/2_042
	$(PYTHON) tools/patch_scr_seq_olivine_gym_story.py $(SCR_SEQ_DIR)/2_911
	$(PYTHON) tools/patch_scr_seq_olivine_lighthouse.py $(SCR_SEQ_DIR)/2_066
	$(PYTHON) -m scripts.build.patch_olivine_story scripts $(SCR_SEQ_DIR)
	$(PYTHON) tools/patch_scr_seq_t28_rocket.py $(SCR_SEQ_DIR)/2_930
	$(PYTHON) tools/patch_scr_seq_t23_azalea.py $(SCR_SEQ_DIR)/2_866 $(SCR_SEQ_DIR)/2_874
	$(PYTHON) tools/patch_scr_seq_ss_aqua_weekday.py $(SCR_SEQ_DIR)/2_152 $(SCR_SEQ_DIR)/2_154 $(SCR_SEQ_DIR)/2_153 $(SCR_SEQ_DIR)/2_155
	$(PYTHON) -m scripts.build.patch_vermilion_story scripts $(SCR_SEQ_DIR)
	$(PYTHON) -m scripts.build.patch_celadon_story scripts $(SCR_SEQ_DIR)
	$(PYTHON) scripts/build/verify_ss_aqua_weekday_scr_seq.py $(SCR_SEQ_DIR)/2_152 $(SCR_SEQ_DIR)/2_154 $(SCR_SEQ_DIR)/2_153 $(SCR_SEQ_DIR)/2_155
	$(PYTHON) tools/patch_scr_seq_t20_mom.py $(SCR_SEQ_DIR)/2_845
	$(PYTHON) tools/patch_scr_seq_start_city.py $(SCR_SEQ_DIR)/2_845
	$(PYTHON) tools/patch_scr_seq_t20_bedroom.py $(SCR_SEQ_DIR)/2_846
	$(PYTHON) -m scripts.build.patch_new_bark_intro $(SCR_SEQ_DIR)/2_842
	$(PYTHON) tools/patch_scr_seq_train.py $(SCR_SEQ_DIR)/2_893 $(SCR_SEQ_DIR)/2_834
	$(PYTHON) tools/patch_scr_seq_r04_boost.py $(SCR_SEQ_DIR)/2_178
	$(PYTHON) tools/patch_scr_seq_gym_falkner.py $(SCR_SEQ_DIR)/2_859
	$(PYTHON) scripts/build/verify_falkner_gym_hm_patch.py $(SCR_SEQ_DIR)/2_859
	$(PYTHON) tools/patch_scr_seq_gym_morty.py $(SCR_SEQ_DIR)/2_922
	$(PYTHON) scripts/build/verify_falkner_gym_hm_patch.py $(SCR_SEQ_DIR)/2_922
	$(PYTHON) -m scripts.build.patch_ecruteak_story scripts $(SCR_SEQ_DIR)
	$(PYTHON) tools/patch_scr_seq_gym_pryce.py $(SCR_SEQ_DIR)/2_932
	$(PYTHON) scripts/build/verify_falkner_gym_hm_patch.py $(SCR_SEQ_DIR)/2_932
	$(PYTHON) tools/patch_scr_seq_gym_jasmine.py $(SCR_SEQ_DIR)/2_913
	$(PYTHON) scripts/build/verify_falkner_gym_hm_patch.py $(SCR_SEQ_DIR)/2_913
	$(PYTHON) tools/patch_scr_seq_gym_clair.py $(SCR_SEQ_DIR)/2_943
	$(PYTHON) scripts/build/verify_clair_gym_patch.py $(SCR_SEQ_DIR)/2_943
	$(PYTHON) tools/patch_scr_seq_gym_brock.py $(SCR_SEQ_DIR)/2_752
	$(PYTHON) scripts/build/verify_falkner_gym_hm_patch.py $(SCR_SEQ_DIR)/2_752
	$(PYTHON) tools/patch_scr_seq_gym_misty.py $(SCR_SEQ_DIR)/2_760
	$(PYTHON) scripts/build/verify_falkner_gym_hm_patch.py $(SCR_SEQ_DIR)/2_760
	$(PYTHON) tools/patch_scr_seq_gym_surge.py $(SCR_SEQ_DIR)/2_778
	$(ARMIPS) $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_power_plant.s
	$(PYTHON) -m scripts.build.patch_power_plant scripts $(SCR_SEQ_DIR)
	$(ARMIPS) $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_lavender.s
	$(PYTHON) -m scripts.build.patch_lavender scripts $(SCR_SEQ_DIR)
	$(PYTHON) scripts/build/verify_falkner_gym_hm_patch.py $(SCR_SEQ_DIR)/2_778
	$(PYTHON) tools/patch_scr_seq_gym_janine.py $(SCR_SEQ_DIR)/2_809
	$(PYTHON) scripts/build/verify_falkner_gym_hm_patch.py $(SCR_SEQ_DIR)/2_809
	$(PYTHON) tools/patch_scr_seq_gym_blue.py $(SCR_SEQ_DIR)/2_743
	$(PYTHON) scripts/build/verify_falkner_gym_hm_patch.py $(SCR_SEQ_DIR)/2_743
	$(PYTHON) tools/patch_scr_seq_gym_erika.py $(SCR_SEQ_DIR)/2_786
	$(PYTHON) scripts/build/verify_falkner_gym_hm_patch.py $(SCR_SEQ_DIR)/2_786
	$(PYTHON) tools/patch_scr_seq_gym_sabrina.py $(SCR_SEQ_DIR)/2_829
	$(PYTHON) scripts/build/verify_falkner_gym_hm_patch.py $(SCR_SEQ_DIR)/2_829
	$(ARMIPS) $(SCR_SEQ_DEPENDENCIES_DIR)/scr_seq_saffron.s
	$(PYTHON) -m scripts.build.patch_saffron $(SCR_SEQ_DIR)
	$(PYTHON) tools/patch_scr_seq_gym_blaine.py $(SCR_SEQ_DIR)/2_015
	$(PYTHON) -m scripts.build.patch_cinnabar_story $(SCR_SEQ_DIR)
	$(PYTHON) scripts/build/verify_falkner_gym_hm_patch.py $(SCR_SEQ_DIR)/2_015
	$(PYTHON) tools/patch_scr_seq_gym_bugsy.py $(SCR_SEQ_DIR)/2_869
	$(PYTHON) scripts/build/verify_falkner_gym_hm_patch.py $(SCR_SEQ_DIR)/2_869
	$(PYTHON) tools/patch_scr_seq_gym_whitney.py $(SCR_SEQ_DIR)/2_886
	$(PYTHON) scripts/build/verify_falkner_gym_hm_patch.py $(SCR_SEQ_DIR)/2_886
	$(PYTHON) tools/patch_scr_seq_gym_chuck.py $(SCR_SEQ_DIR)/2_877
	$(PYTHON) scripts/build/verify_falkner_gym_hm_patch.py $(SCR_SEQ_DIR)/2_877
	$(PYTHON) tools/patch_scr_seq_game_corner.py $(SCR_SEQ_DIR)/2_910 $(SCR_SEQ_DIR)/2_804
	$(PYTHON) scripts/build/verify_game_corner_patch.py $(SCR_SEQ_DIR)/2_910 $(SCR_SEQ_DIR)/2_804
	$(PYTHON) scripts/build/patch_coin_seller.py scripts $(SCR_SEQ_DIR)
	$(PYTHON) scripts/build/patch_route29_runner.py scripts $(SCR_SEQ_DIR)
	$(PYTHON) scripts/build/patch_field_pickups.py $(SCR_SEQ_DIR)
	$(PYTHON) -m scripts.build.verify_rod_guru_layouts $(SCR_SEQ_DIR)
	$(NARCHIVE) create $@ $(SCR_SEQ_DIR) -nf

# for convenience, rebuild SCR_SEQ_NARC every build so that DSPRE changes are not overwritten
.PHONY: $(SCR_SEQ_NARC)

NARC_FILES += $(SCR_SEQ_NARC)

ZONE_EVENT_DIR := $(BUILD)/a032
ZONE_EVENT_NARC := $(BUILD_NARC)/zone_event.narc
ZONE_EVENT_TARGET := $(FILESYS)/a/0/3/2
ZONE_EVENT_DEPENDENCIES_DIR := data/zone_event
ZONE_EVENT_JSONS := $(wildcard $(ZONE_EVENT_DEPENDENCIES_DIR)/*.json)
ZONE_EVENT_PATCH_SCRIPTS := $(wildcard tools/patch_zone_event*.py) scripts/dev/verify_olivine_rod_guru_zone_event.py scripts/dev/verify_start_city_patch.py scripts/dev/verify_saffron_mart_clerks.py scripts/build/patch_r32_outdoor_rod_guru.py scripts/build/patch_center_relearner.py scripts/build/patch_center_apricorn.py scripts/build/patch_center_abra.py scripts/build/patch_center_researchers.py
ZONE_EVENT_PATCH_SCRIPTS += scripts/build/patch_coin_seller.py
ZONE_EVENT_PATCH_SCRIPTS += scripts/build/patch_route29_runner.py $(LIVING_TRAINER_PLACES_BIN)
ZONE_EVENT_PATCH_SCRIPTS += scripts/build/patch_apricorn_trees.py
ZONE_EVENT_PATCH_SCRIPTS += scripts/dev/verify_r12_rod_guru_zone_event.py
ZONE_EVENT_PATCH_SCRIPTS += scripts/build/patch_route27_story.py
ZONE_EVENT_PATCH_SCRIPTS += scripts/build/patch_mt_moon_rival.py
ZONE_EVENT_PATCH_SCRIPTS += scripts/build/patch_underground_path.py
ZONE_EVENT_PATCH_SCRIPTS += $(UNION_CAVE_PLATE_PATCH)
ZONE_EVENT_PATCH_SCRIPTS += scripts/build/patch_route34_story.py tools/patch_zone_event_r32_badge.py
ZONE_EVENT_PATCH_SCRIPTS += scripts/build/patch_ilex_kimono.py
ZONE_EVENT_PATCH_SCRIPTS += scripts/build/patch_ecruteak_story.py
ZONE_EVENT_PATCH_SCRIPTS += scripts/build/patch_route39_baoba.py
ZONE_EVENT_PATCH_SCRIPTS += scripts/build/patch_cliff_edge_gate.py
ZONE_EVENT_PATCH_SCRIPTS += scripts/build/patch_route42_story.py
ZONE_EVENT_PATCH_SCRIPTS += scripts/build/patch_olivine_story.py
ZONE_EVENT_PATCH_SCRIPTS += scripts/build/patch_lake_of_rage_story.py
ZONE_EVENT_PATCH_SCRIPTS += scripts/build/patch_blackthorn_story.py
ZONE_EVENT_PATCH_SCRIPTS += scripts/build/patch_cerulean_story.py
ZONE_EVENT_PATCH_SCRIPTS += scripts/build/patch_power_plant.py
ZONE_EVENT_PATCH_SCRIPTS += scripts/build/patch_vermilion_story.py
ZONE_EVENT_PATCH_SCRIPTS += scripts/build/patch_celadon_story.py
ZONE_EVENT_PATCH_SCRIPTS += scripts/build/patch_lavender.py
ZONE_EVENT_PATCH_SCRIPTS += tools/patch_zone_event_t23_azalea.py
ZONE_EVENT_DEPENDENCIES := tools/zone_event_enc.py tools/extract_zone_event_vanilla.py include/config.h $(ZONE_EVENT_JSONS) $(wildcard $(ZONE_EVENT_DEPENDENCIES_DIR)/events/*) $(ZONE_EVENT_PATCH_SCRIPTS)

$(ZONE_EVENT_NARC): $(ZONE_EVENT_DEPENDENCIES)
	$(PYTHON) tools/extract_zone_event_vanilla.py $(ZONE_EVENT_DIR)
	for json in $(ZONE_EVENT_JSONS); do $(PYTHON) tools/zone_event_enc.py $$json $(ZONE_EVENT_DIR); done
	$(PYTHON) -m tools.patch_zone_event_route2 $(ZONE_EVENT_DIR)/2_007
	$(PYTHON) -m scripts.build.patch_route27_story $(ZONE_EVENT_DIR)
	$(PYTHON) -m scripts.build.patch_mt_moon_rival $(ZONE_EVENT_DIR)/2_104
	$(PYTHON) -m scripts.build.patch_underground_path $(ZONE_EVENT_DIR)
	$(PYTHON) -m scripts.build.patch_route42_story events $(ZONE_EVENT_DIR)
	$(PYTHON) -m scripts.build.patch_lake_of_rage_story events $(ZONE_EVENT_DIR)/2_085
	$(PYTHON) -m scripts.build.patch_lake_of_rage_story gate-events $(ZONE_EVENT_DIR)/2_231
	$(PYTHON) -m scripts.build.patch_blackthorn_story events $(ZONE_EVENT_DIR)
	$(PYTHON) -m scripts.build.patch_cerulean_story guard $(ZONE_EVENT_DIR)/2_049
	$(PYTHON) -m scripts.build.patch_power_plant events $(ZONE_EVENT_DIR)
	$(PYTHON) -m scripts.build.patch_vermilion_story events $(ZONE_EVENT_DIR)/2_300
	$(PYTHON) -m scripts.build.patch_celadon_story events $(ZONE_EVENT_DIR)
	$(PYTHON) -m scripts.build.patch_lavender events $(ZONE_EVENT_DIR)
	$(PYTHON) tools/patch_zone_event_r04_boost.py $(ZONE_EVENT_DIR)/2_009
	$(PYTHON) tools/patch_zone_event_r32_badge.py $(ZONE_EVENT_DIR)/2_033
	$(PYTHON) -m scripts.build.patch_union_cave_plate events $(ZONE_EVENT_DIR)/2_149
	$(PYTHON) tools/patch_zone_event_gym_cut_trees.py $(ZONE_EVENT_DIR)/2_051 $(ZONE_EVENT_DIR)/2_052 $(ZONE_EVENT_DIR)/2_352 $(ZONE_EVENT_DIR)/2_114
	$(PYTHON) -m scripts.build.patch_ilex_kimono events $(ZONE_EVENT_DIR)/2_114
	$(PYTHON) -m scripts.build.patch_ecruteak_story events $(ZONE_EVENT_DIR)/2_083
	$(PYTHON) -m scripts.build.patch_route39_baoba $(ZONE_EVENT_DIR)/2_040
	$(PYTHON) -m scripts.build.patch_cliff_edge_gate $(ZONE_EVENT_DIR)/2_250
	$(PYTHON) -m scripts.build.patch_olivine_story events $(ZONE_EVENT_DIR)
	$(PYTHON) tools/patch_zone_event_r35_cut_tree.py $(ZONE_EVENT_DIR)/2_036
	$(PYTHON) tools/patch_zone_event_blackthorn_gym_clair.py $(ZONE_EVENT_DIR)/2_137
	$(PYTHON) tools/patch_zone_event_t28_rocket.py $(ZONE_EVENT_DIR)
	$(PYTHON) tools/patch_zone_event_t23_azalea.py $(ZONE_EVENT_DIR)/2_071 $(ZONE_EVENT_DIR)/2_170
	$(PYTHON) tools/patch_zone_event_r44_rocket.py $(ZONE_EVENT_DIR)
	$(PYTHON) tools/patch_zone_event_r44_rod_guru.py $(ZONE_EVENT_DIR)/2_043
	$(PYTHON) tools/patch_zone_event_r44_ferry.py $(ZONE_EVENT_DIR)/2_043
	$(PYTHON) tools/patch_zone_event_r34_rod_guru.py $(ZONE_EVENT_DIR)/2_035
	$(PYTHON) -m scripts.build.patch_route34_story events $(ZONE_EVENT_DIR)
	$(PYTHON) scripts/dev/verify_r34_rod_guru_zone_event.py $(ZONE_EVENT_DIR)/2_035
	$(PYTHON) tools/patch_zone_event_t30_ferry.py $(ZONE_EVENT_DIR)/2_086
	$(PYTHON) tools/patch_zone_event_viridian_rod_guru.py $(ZONE_EVENT_DIR)/2_047
	$(PYTHON) scripts/dev/verify_viridian_rod_guru_zone_event.py $(ZONE_EVENT_DIR)/2_047
	$(PYTHON) tools/patch_zone_event_vermilion_rod_guru.py $(ZONE_EVENT_DIR)/2_051
	$(PYTHON) scripts/dev/verify_vermilion_rod_guru_zone_event.py $(ZONE_EVENT_DIR)/2_051
	$(PYTHON) scripts/dev/verify_r12_rod_guru_zone_event.py $(ZONE_EVENT_DIR)/2_485
	$(PYTHON) tools/patch_zone_event_fuchsia_rod_guru.py $(ZONE_EVENT_DIR)/2_053
	$(PYTHON) scripts/dev/verify_fuchsia_rod_guru_zone_event.py $(ZONE_EVENT_DIR)/2_053
	$(PYTHON) tools/patch_zone_event_r24_rod_guru.py $(ZONE_EVENT_DIR)/2_025
	$(PYTHON) scripts/dev/verify_r24_rod_guru_zone_event.py $(ZONE_EVENT_DIR)/2_025
	$(PYTHON) tools/patch_zone_event_r25_rod_guru.py $(ZONE_EVENT_DIR)/2_026
	$(PYTHON) scripts/dev/verify_r25_rod_guru_zone_event.py $(ZONE_EVENT_DIR)/2_026
	$(PYTHON) scripts/build/patch_r32_outdoor_rod_guru.py events $(ZONE_EVENT_DIR)
	$(PYTHON) scripts/build/patch_center_relearner.py events $(ZONE_EVENT_DIR)/2_163
	$(PYTHON) scripts/build/patch_center_apricorn.py events $(ZONE_EVENT_DIR)/2_163
	$(PYTHON) scripts/build/patch_center_abra.py events $(ZONE_EVENT_DIR)/2_163
	$(PYTHON) scripts/build/patch_coin_seller.py events $(ZONE_EVENT_DIR)
	$(PYTHON) scripts/build/patch_center_researchers.py events $(ZONE_EVENT_DIR)/2_163
	$(PYTHON) tools/patch_zone_event_olivine_gym_story.py $(ZONE_EVENT_DIR)/2_074
	$(PYTHON) scripts/dev/verify_olivine_rod_guru_zone_event.py $(ZONE_EVENT_DIR)/2_216
	$(PYTHON) tools/patch_zone_event_w40_surf_gate.py $(ZONE_EVENT_DIR)
	$(PYTHON) tools/patch_zone_event_w40_ferry.py $(ZONE_EVENT_DIR)/2_091
	$(PYTHON) tools/patch_zone_event_t24_ferry.py $(ZONE_EVENT_DIR)/2_072
	$(PYTHON) tools/patch_zone_event_r31_ferry.py $(ZONE_EVENT_DIR)/2_032
	$(PYTHON) tools/patch_zone_event_r45_ferry.py $(ZONE_EVENT_DIR)/2_044
	$(PYTHON) tools/patch_zone_event_r46_ferry.py $(ZONE_EVENT_DIR)/2_045
	$(PYTHON) tools/patch_zone_event_kanto_waters_ferry.py $(ZONE_EVENT_DIR)/2_046 $(ZONE_EVENT_DIR)/2_054 $(ZONE_EVENT_DIR)/2_088 $(ZONE_EVENT_DIR)/2_089 $(ZONE_EVENT_DIR)/2_090
	$(PYTHON) tools/patch_zone_event_cinnabar_blue.py $(ZONE_EVENT_DIR)/2_054
	$(PYTHON) scripts/dev/verify_start_city_patch.py
	$(PYTHON) scripts/dev/verify_saffron_mart_clerks.py $(ZONE_EVENT_DIR)/2_365
	$(PYTHON) scripts/build/patch_apricorn_trees.py $(ZONE_EVENT_DIR)
	$(PYTHON) scripts/build/patch_route29_runner.py events $(ZONE_EVENT_DIR)
	$(NARCHIVE) create $@ $(ZONE_EVENT_DIR) -nf

.PHONY: $(ZONE_EVENT_NARC)

NARC_FILES += $(ZONE_EVENT_NARC)

HEADBUTT_NARC := $(BUILD_NARC)/headbutt.narc
HEADBUTT_TARGET := $(FILESYS)/a/2/5/2
HEADBUTT_DEPENDENCIES := data/Headbutt.c
HEADBUTT_OBJS := $(patsubst data/%.c,build/%.o,$(HEADBUTT_DEPENDENCIES))

$(HEADBUTT_NARC): $(HEADBUTT_DEPENDENCIES)
	$(CC) $(CFLAGS) -c $(HEADBUTT_DEPENDENCIES) -o $(HEADBUTT_OBJS)
	$(O2NARC) $(HEADBUTT_OBJS) $@ -n

NARC_FILES += $(HEADBUTT_NARC)


OVERWORLD_DATA_NARC := $(BUILD_NARC)/overworld_properties.narc
OVERWORLD_DATA_TARGET := $(FILESYS)/a/1/4/1
OVERWORLD_DATA_DEPENDENCIES := data/FollowerProperties.c
OVERWORLD_DATA_OBJS :=  $(patsubst data/%.c,build/%.o,$(OVERWORLD_DATA_DEPENDENCIES))

$(OVERWORLD_DATA_NARC):$(OVERWORLD_DATA_DEPENDENCIES)
	$(CC) $(CFLAGS) -c $(OVERWORLD_DATA_DEPENDENCIES) -o $(OVERWORLD_DATA_OBJS)
	$(O2NARC) $(OVERWORLD_DATA_OBJS) $@ -n

NARC_FILES += $(OVERWORLD_DATA_NARC)


TRAINER_GFX_DIR := $(BUILD)/trainer_gfx
TRAINER_GFX_NARC := $(BUILD_NARC)/trainer_gfx.narc
TRAINER_GFX_TARGET := $(FILESYS)/a/0/5/8
TRAINER_GFX_DEPENDENCIES_DIR := data/graphics/trainer_gfx
TRAINER_GFX_DEPENDENCIES := $(TRAINER_GFX_DEPENDENCIES_DIR)/*

TRAINER_GFX_PICS := $(wildcard $(TRAINER_GFX_DEPENDENCIES_DIR)/*_enc.png)
TRAINER_GFX_NCGR := $(patsubst $(TRAINER_GFX_DEPENDENCIES_DIR)/%_enc.png,$(TRAINER_GFX_DIR)/8_%-00.NCGR,$(TRAINER_GFX_PICS))
TRAINER_GFX_PALS := $(patsubst $(TRAINER_GFX_DEPENDENCIES_DIR)/%_enc.png,$(TRAINER_GFX_DIR)/8_%-01.NCLR,$(TRAINER_GFX_PICS))
TRAINER_GFX_NCER := $(patsubst $(TRAINER_GFX_DEPENDENCIES_DIR)/%_enc.png,$(TRAINER_GFX_DIR)/8_%-02.NCER,$(TRAINER_GFX_PICS))
TRAINER_GFX_NANR := $(patsubst $(TRAINER_GFX_DEPENDENCIES_DIR)/%_enc.png,$(TRAINER_GFX_DIR)/8_%-03.NANR,$(TRAINER_GFX_PICS))
TRAINER_GFX_NCBR := $(patsubst $(TRAINER_GFX_DEPENDENCIES_DIR)/%_enc.png,$(TRAINER_GFX_DIR)/8_%-04.NCGR,$(TRAINER_GFX_PICS))
TRAINER_GFX_OBJS := $(TRAINER_GFX_NCGR) $(TRAINER_GFX_PALS) $(TRAINER_GFX_NCER) $(TRAINER_GFX_NANR) $(TRAINER_GFX_NCBR)

$(TRAINER_GFX_DIR)/8_%-00.NCGR:$(TRAINER_GFX_DEPENDENCIES_DIR)/%.png
	$(GFX) $< $@ -clobbersize -version101 -bitdepth 4 -vram -mappingtype 64

$(TRAINER_GFX_DIR)/8_%-01.NCLR:$(TRAINER_GFX_DEPENDENCIES_DIR)/%.png
	$(GFX) $< $@ -ir -bitdepth 4

$(TRAINER_GFX_DIR)/8_%-02.NCER:$(TRAINER_GFX_DEPENDENCIES_DIR)/%_cell.json
	$(GFX) $< $@

$(TRAINER_GFX_DIR)/8_%-03.NANR:$(TRAINER_GFX_DEPENDENCIES_DIR)/%_anim.json
	$(GFX) $< $@

$(TRAINER_GFX_DIR)/8_%-04.NCGR:$(TRAINER_GFX_DEPENDENCIES_DIR)/%_enc.png
	$(GFX) $< $@ -bitdepth 4 -scanned -mwidth 20

$(TRAINER_GFX_NARC): $(TRAINER_GFX_DEPENDENCIES) $(TRAINER_GFX_OBJS)
	$(NARCHIVE) create $@ $(TRAINER_GFX_DIR) -nf

NARC_FILES += $(TRAINER_GFX_NARC)
REQUIRED_DIRECTORIES += $(TRAINER_GFX_DIR)


TRAINER_GFX_BACK_DIR := $(BUILD)/trainer_back_gfx
TRAINER_GFX_BACK_NARC := $(BUILD_NARC)/trainer_back_gfx.narc
TRAINER_GFX_BACK_TARGET := $(FILESYS)/a/0/0/6
TRAINER_GFX_BACK_DEPENDENCIES_DIR := data/graphics/trainer_back_gfx
TRAINER_GFX_BACK_DEPENDENCIES := $(TRAINER_GFX_BACK_DEPENDENCIES_DIR)/*

TRAINER_GFX_BACK_PICS := $(wildcard $(TRAINER_GFX_BACK_DEPENDENCIES_DIR)/*_enc.png)
TRAINER_GFX_BACK_NCGR := $(patsubst $(TRAINER_GFX_BACK_DEPENDENCIES_DIR)/%_enc.png,$(TRAINER_GFX_BACK_DIR)/6_%-00.NCGR,$(TRAINER_GFX_BACK_PICS))
TRAINER_GFX_BACK_PALS := $(patsubst $(TRAINER_GFX_BACK_DEPENDENCIES_DIR)/%_enc.png,$(TRAINER_GFX_BACK_DIR)/6_%-01.NCLR,$(TRAINER_GFX_BACK_PICS))
TRAINER_GFX_BACK_NCER := $(patsubst $(TRAINER_GFX_BACK_DEPENDENCIES_DIR)/%_enc.png,$(TRAINER_GFX_BACK_DIR)/6_%-02.NCER,$(TRAINER_GFX_BACK_PICS))
TRAINER_GFX_BACK_NANR := $(patsubst $(TRAINER_GFX_BACK_DEPENDENCIES_DIR)/%_enc.png,$(TRAINER_GFX_BACK_DIR)/6_%-03.NANR,$(TRAINER_GFX_BACK_PICS))
TRAINER_GFX_BACK_NCBR := $(patsubst $(TRAINER_GFX_BACK_DEPENDENCIES_DIR)/%_enc.png,$(TRAINER_GFX_BACK_DIR)/6_%-04.NCGR,$(TRAINER_GFX_BACK_PICS))
TRAINER_GFX_BACK_OBJS := $(TRAINER_GFX_BACK_NCGR) $(TRAINER_GFX_BACK_PALS) $(TRAINER_GFX_BACK_NCER) $(TRAINER_GFX_BACK_NANR) $(TRAINER_GFX_BACK_NCBR)

$(TRAINER_GFX_BACK_DIR)/6_%-00.NCGR:$(TRAINER_GFX_BACK_DEPENDENCIES_DIR)/%.png
	$(GFX) $< $@ -clobbersize -version101 -bitdepth 4 -vram -mappingtype 64

$(TRAINER_GFX_BACK_DIR)/6_%-01.NCLR:$(TRAINER_GFX_BACK_DEPENDENCIES_DIR)/%.png
	$(GFX) $< $@ -ir -bitdepth 4

$(TRAINER_GFX_BACK_DIR)/6_%-02.NCER:$(TRAINER_GFX_BACK_DEPENDENCIES_DIR)/%_cell.json
	$(GFX) $< $@

$(TRAINER_GFX_BACK_DIR)/6_%-03.NANR:$(TRAINER_GFX_BACK_DEPENDENCIES_DIR)/%_anim.json
	$(GFX) $< $@

$(TRAINER_GFX_BACK_DIR)/6_%-04.NCGR:$(TRAINER_GFX_BACK_DEPENDENCIES_DIR)/%_enc.png
	$(GFX) $< $@ -bitdepth 4 -scanned -mwidth 20

$(TRAINER_GFX_BACK_NARC): $(TRAINER_GFX_BACK_DEPENDENCIES) $(TRAINER_GFX_BACK_OBJS)
	$(NARCHIVE) create $@ $(TRAINER_GFX_BACK_DIR) -nf

NARC_FILES += $(TRAINER_GFX_BACK_NARC)
REQUIRED_DIRECTORIES += $(TRAINER_GFX_BACK_DIR)


clean_trgfx:
	rm -rf $(TRAINER_GFX_DIR) $(TRAINER_GFX_NARC) $(TRAINER_GFX_BACK_DIR) $(TRAINER_GFX_BACK_NARC)


$(MSGDATA_NARC): $(MSGDATA_DEPENDENCIES) $(MSGDATA_COMPILETIME_DEPENDENCIES) scripts/build/patch_abra_map_text.py
	$(PYTHON) scripts/build/check_rod_guru_text.py
	$(NARCHIVE) extract $(MSGDATA_TARGET) -o $(MSGDATA_DIR) -nf
	for file in $(MSGDATA_DEPENDENCIES); do $(PYTHON) tools/source/dumptools/validate_text_archive.py $(CHARMAP) $$file || exit 1; done
	for file in $(filter %.txt,$^); do $(MSGENC) -e -c $(CHARMAP) $$file $(MSGDATA_DIR)/7_$$(basename $$file .txt); done
	$(PYTHON) scripts/build/patch_abra_map_text.py $(CHARMAP) $(MSGDATA_DIR)
	$(NARCHIVE) create $@ $(MSGDATA_DIR) -nf
