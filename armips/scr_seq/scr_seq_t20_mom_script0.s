.nds
.thumb

.include "armips/include/scriptmacros.s"
.include "armips/include/flags.s"
.include "armips/include/soundeffects.s"
.include "armips/include/vars.s"

.equ ITEM_COIN_CASE, 444
.equ ITEM_BIKE, 450
.equ ITEM_FASHION_CASE, 435
.equ ITEM_VS_RECORDER, 465
.equ ITEM_SS_TICKET, 456
.equ ITEM_PASS, 480
.equ ITEM_BERRY_POTS, 470
.equ ITEM_CHERI_BERRY, 149
.equ ITEM_CHESTO_BERRY, 150
.equ ITEM_PECHA_BERRY, 151
.equ ITEM_RAWST_BERRY, 152
.equ ITEM_ASPEAR_BERRY, 153
.equ ITEM_LEPPA_BERRY, 154
.equ ITEM_ORAN_BERRY, 155
.equ ITEM_PERSIM_BERRY, 156
.equ ITEM_POKE_BALL, 4
.equ ITEM_RARE_CANDY, 50
.equ ITEM_ESCAPE_ROPE, 78
.equ ITEM_REPEL, 79
.equ ITEM_HM01, 420
.equ ITEM_HM02, 421
.equ ITEM_HM03, 422
.equ ITEM_HM04, 423
.equ ITEM_HM05, 424
.equ ITEM_HM06, 425
.equ ITEM_HM07, 426
.equ ITEM_HM08, 427
.equ ITEM_TM005, 332
.equ ITEM_TM070, 397

.equ MSG_MOM_GREET_M, 0
.equ MSG_MOM_GREET_F, 1
.equ MSG_ECOLOGY_GENERATING, 69

.equ SPECIES_CHIKORITA, 152
.equ SPECIES_CYNDAQUIL, 155
.equ SPECIES_TOTODILE, 158
.equ SPECIES_BULBASAUR, 1
.equ SPECIES_CHARMANDER, 4
.equ SPECIES_SQUIRTLE, 7
.equ SPECIES_TREECKO, 252
.equ SPECIES_TORCHIC, 255
.equ SPECIES_MUDKIP, 258
.equ SPECIES_TURTWIG, 387
.equ SPECIES_CHIMCHAR, 390
.equ SPECIES_PIPLUP, 393

.equ OBJ_MOM, 0

.create "build/t20_mom_script0.bin", 0
    scrcmd_609
    lockall
    compare VAR_SCENE_PLAYERS_HOUSE_1F, 0
    goto_if_ne _already_done
    setvar VAR_SCENE_PLAYERS_HOUSE_1F, 1
    apply_movement obj_player, _mv_player_down
    apply_movement OBJ_MOM, _mv_mom_spot
    wait_movement
    goto_if_set FLAG_GOT_STARTER, _mom_begin
    touchscreen_menu_hide
    // Oak stored grass + 4 * fire + 16 * water. Leave the grass index in 0x4030.
    setvar VAR_TEMP_x4006, 0
    setvar VAR_TEMP_x4007, 0
_decode_water:
    compare VAR_PLAYER_STARTER, 16
    goto_if_lt _decode_fire
    subvar VAR_PLAYER_STARTER, 16
    addvar VAR_TEMP_x4007, 1
    goto _decode_water
_decode_fire:
    compare VAR_PLAYER_STARTER, 4
    goto_if_lt _give_oak_choices
    subvar VAR_PLAYER_STARTER, 4
    addvar VAR_TEMP_x4006, 1
    goto _decode_fire
_give_oak_choices:
    copyvar VAR_SPECIAL_RESULT, VAR_PLAYER_STARTER
    call _give_grass
    copyvar VAR_SPECIAL_RESULT, VAR_TEMP_x4006
    call _give_fire
    copyvar VAR_SPECIAL_RESULT, VAR_TEMP_x4007
    call _give_water
    call _starter_done
_mom_begin:
    lockall
    callstd std_play_mom_music
    wait 30, VAR_SPECIAL_RESULT
    apply_movement OBJ_MOM, _mv_mom_approach
    wait_movement
    buffer_players_name 0
    gender_msgbox MSG_MOM_GREET_M, MSG_MOM_GREET_F
    closemsg
    // Menu / UI unlocks first (touch screen, Pokédex, Pokégear — no item prompts)
    setflag FLAG_GOT_BAG
    play_fanfare SEQ_SE_PL_KIRAKIRA
    wait_fanfare
    setflag FLAG_GOT_TRAINER_CARD
    play_fanfare SEQ_SE_PL_KIRAKIRA
    wait_fanfare
    setflag FLAG_GOT_SAVE_BUTTON
    play_fanfare SEQ_SE_PL_KIRAKIRA
    wait_fanfare
    setflag FLAG_GOT_OPTIONS_BUTTON
    play_fanfare SEQ_SE_PL_KIRAKIRA
    wait_fanfare
    give_running_shoes
    setflag FLAG_GOT_POKEDEX
    GivePokedex
    // Oak's National Dex upgrade (not a story flag): sets Pokedex + PlayerProfile nat-dex bits
    nat_dex_flag_action 1, VAR_SPECIAL_RESULT
    setflag FLAG_GOT_POKEGEAR
    setflag FLAG_UNK_09A
    play_fanfare SEQ_ME_ITEM
    wait_fanfare
    UpgradePokegear 1
    register_pokegear_card 2
    setflag FLAG_GOT_RADIO_CARD
    setflag FLAG_UNK_318
    play_fanfare SEQ_ME_POKEGEAR_REGIST
    wait_fanfare
    register_gear_number PHONE_CONTACT_MOTHER
    register_gear_number PHONE_CONTACT_PROF__ELM
    register_gear_number PHONE_CONTACT_PROF__OAK
    // Key items last (each uses std_give_item_verbose — waits for A)
    giveitem_no_check ITEM_SS_TICKET, 1
    giveitem_no_check ITEM_PASS, 1
    giveitem_no_check ITEM_BERRY_POTS, 1
    giveitem_no_check ITEM_BIKE, 1
    giveitem_no_check ITEM_COIN_CASE, 1
    giveitem_no_check ITEM_ESCAPE_ROPE, 1
    giveitem_no_check ITEM_REPEL, 1
    giveitem ITEM_FASHION_CASE, 1, VAR_SPECIAL_RESULT
    setflag FLAG_HIDE_GOLDENROD_UNDERGROUND_FRIEND
    setvar VAR_UNK_40F8, 1
    hasitem ITEM_VS_RECORDER, 1, VAR_SPECIAL_RESULT
    compare VAR_SPECIAL_RESULT, 0
    goto_if_ne _vs_recorder_granted
    giveitem ITEM_VS_RECORDER, 1, VAR_SPECIAL_RESULT
_vs_recorder_granted:
    setvar VAR_UNK_4132, 1
    // Basic berries (Cheri–Persim): silent — no per-item received text
    giveitem ITEM_CHERI_BERRY, 5, VAR_SPECIAL_RESULT
    giveitem ITEM_CHESTO_BERRY, 5, VAR_SPECIAL_RESULT
    giveitem ITEM_PECHA_BERRY, 5, VAR_SPECIAL_RESULT
    giveitem ITEM_RAWST_BERRY, 5, VAR_SPECIAL_RESULT
    giveitem ITEM_ASPEAR_BERRY, 5, VAR_SPECIAL_RESULT
    giveitem ITEM_LEPPA_BERRY, 5, VAR_SPECIAL_RESULT
    giveitem ITEM_ORAN_BERRY, 5, VAR_SPECIAL_RESULT
    giveitem ITEM_PERSIM_BERRY, 5, VAR_SPECIAL_RESULT
    setflag FLAG_UNLOCKED_WEST_KANTO
    setflag FLAG_UNK_265
    setflag FLAG_HIDE_ROUTE_19_WORKMEN_CLOSED
    setflag FLAG_HIDE_ROUTE_19_WORKMEN_OPEN
    setflag FLAG_MAPTEMP_010
    setflag FLAG_MAPTEMP_011
    setflag FLAG_MAPTEMP_012
    setflag FLAG_MAPTEMP_013
    setflag FLAG_MAPTEMP_014
    setflag FLAG_HIDE_ROUTE_36_SUDOWOODO
.if OPENWORLD_STORY_SKIP_AND_STARTING_ITEMS == 1
.include "armips/include/openworld_story_skip_flags.inc"
.endif
.if OPENWORLD_STORY_FLAG_SWEEP == 1
    setvar VAR_TEMP_x4000, OPENWORLD_STORY_FLAG_SWEEP_START
_story_flag_sweep:
    setflagvar VAR_TEMP_x4000
    addvar VAR_TEMP_x4000, 1
    compare VAR_TEMP_x4000, OPENWORLD_STORY_FLAG_SWEEP_END + 1
    goto_if_lt _story_flag_sweep
.endif
    giveitem_no_check ITEM_POKE_BALL, 5
.if OPENWORLD_TESTING_GRANTS == 1
    giveitem ITEM_RARE_CANDY, 100, VAR_SPECIAL_RESULT
    giveitem ITEM_HM01, 1, VAR_SPECIAL_RESULT
    giveitem ITEM_HM02, 1, VAR_SPECIAL_RESULT
    giveitem ITEM_HM03, 1, VAR_SPECIAL_RESULT
    giveitem ITEM_HM04, 1, VAR_SPECIAL_RESULT
    giveitem ITEM_HM05, 1, VAR_SPECIAL_RESULT
    giveitem ITEM_HM06, 1, VAR_SPECIAL_RESULT
    giveitem ITEM_HM07, 1, VAR_SPECIAL_RESULT
    giveitem ITEM_HM08, 1, VAR_SPECIAL_RESULT
    giveitem ITEM_TM070, 5, VAR_SPECIAL_RESULT
    giveitem ITEM_TM005, 5, VAR_SPECIAL_RESULT
.endif
.if IMPLEMENT_ECOLOGY_GENERATION == 1
    npc_msg MSG_ECOLOGY_GENERATING
    RunNewCommand NEW_COMMAND_ECOLOGY_GENERATE, 0
.endif
    closemsg
    apply_movement OBJ_MOM, _mv_mom_return
    wait_movement
    callstd std_fade_end_mom_music
_already_done:
    releaseall
    end

.align 4

_mv_player_down:
    step 0x003E, 1
    step 0x0021, 1
    step_end

_mv_mom_spot:
    step 0x0020, 1
    step_end

_mv_mom_approach:
    step WalkUpFast, 2
    step WalkLeftFast, 3
    step WalkUpFast, 1
    step_end

_mv_mom_return:
    step 0x0021, 1
    step WalkDownFast, 3
    step WalkRightFast, 3
    step 0x0020, 1
    step_end

_give_grass:
    compare VAR_SPECIAL_RESULT, 0
    goto_if_eq _give_bulbasaur
    compare VAR_SPECIAL_RESULT, 1
    goto_if_eq _give_chikorita
    compare VAR_SPECIAL_RESULT, 2
    goto_if_eq _give_treecko
    give_mon SPECIES_TURTWIG, 5, 0, 0, 0, VAR_SPECIAL_RESULT
    return

_give_fire:
    compare VAR_SPECIAL_RESULT, 0
    goto_if_eq _give_charmander
    compare VAR_SPECIAL_RESULT, 1
    goto_if_eq _give_cyndaquil
    compare VAR_SPECIAL_RESULT, 2
    goto_if_eq _give_torchic
    give_mon SPECIES_CHIMCHAR, 5, 0, 0, 0, VAR_SPECIAL_RESULT
    return

_give_water:
    compare VAR_SPECIAL_RESULT, 0
    goto_if_eq _give_squirtle
    compare VAR_SPECIAL_RESULT, 1
    goto_if_eq _give_totodile
    compare VAR_SPECIAL_RESULT, 2
    goto_if_eq _give_mudkip
    give_mon SPECIES_PIPLUP, 5, 0, 0, 0, VAR_SPECIAL_RESULT
    return

_give_chikorita:
    give_mon SPECIES_CHIKORITA, 5, 0, 0, 0, VAR_SPECIAL_RESULT
    return
_give_bulbasaur:
    give_mon SPECIES_BULBASAUR, 5, 0, 0, 0, VAR_SPECIAL_RESULT
    return
_give_treecko:
    give_mon SPECIES_TREECKO, 5, 0, 0, 0, VAR_SPECIAL_RESULT
    return
_give_cyndaquil:
    give_mon SPECIES_CYNDAQUIL, 5, 0, 0, 0, VAR_SPECIAL_RESULT
    return
_give_charmander:
    give_mon SPECIES_CHARMANDER, 5, 0, 0, 0, VAR_SPECIAL_RESULT
    return
_give_torchic:
    give_mon SPECIES_TORCHIC, 5, 0, 0, 0, VAR_SPECIAL_RESULT
    return
_give_totodile:
    give_mon SPECIES_TOTODILE, 5, 0, 0, 0, VAR_SPECIAL_RESULT
    return
_give_squirtle:
    give_mon SPECIES_SQUIRTLE, 5, 0, 0, 0, VAR_SPECIAL_RESULT
    return
_give_mudkip:
    give_mon SPECIES_MUDKIP, 5, 0, 0, 0, VAR_SPECIAL_RESULT
    return

_starter_done:
    setflag FLAG_GOT_STARTER
    get_partymon_species 0, VAR_TEMP_x4001
    set_starter_choice VAR_TEMP_x4001
    touchscreen_menu_show
    return

.close
