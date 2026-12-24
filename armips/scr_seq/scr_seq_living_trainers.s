.nds
.thumb
.include "armips/include/scriptmacros.s"
.include "armips/include/soundeffects.s"
.include "armips/include/vars.s"

// The offers themselves start at MSG_OFFER in src/field/route29_runner.c.
MSG_ACCEPTED equ 32
MSG_DECLINED equ 33
MSG_WON equ 34
MSG_BEATEN equ 35
MSG_NAME equ 52
MSG_CANCEL equ 58
// What a trader wants starts at MSG_WANTS in src/field/route29_runner.c.
MSG_CONFIRM equ 65
MSG_NO_TRADE equ 66
MSG_NOT_WANTED equ 67
MSG_MAIL equ 68
MSG_TRADED equ 69
MSG_TRADE_DONE equ 70

// One script for each line of dialogue. The script number is stored with the
// trainer, so the line belongs to them. Keep the order in step with the SCRIPT_
// ranges in src/field/route29_runner.c, and the file and count with
// include/living_trainers.h. Every map shares these, so name no places.
// Trainers with as many Badges as the player offer a battle instead. The
// living_trainer command also turns them to the player, because faceplayer
// assumes that the player looks straight at them.
.macro talk,message
    play_se SEQ_SE_DP_SELECT
    lockall
    living_trainer LIVING_TRAINER_TALK
    compare VAR_SPECIAL_RESULT, 1
    goto_if_eq offer
    compare VAR_SPECIAL_RESULT, 2
    goto_if_eq beaten
    npc_msg message
    goto finish
offer:
    buffer_int 0, VAR_SPECIAL_x8005
    npc_msg_var VAR_SPECIAL_x8006
    yesno VAR_SPECIAL_RESULT
    compare VAR_SPECIAL_RESULT, 1
    goto_if_eq declined
    encounter_music VAR_SPECIAL_x8004
    npc_msg MSG_ACCEPTED
    wait_button
    closemsg
    living_trainer LIVING_TRAINER_BATTLE
    trainer_battle VAR_SPECIAL_x8004, 0, 0, 0
    check_battle_won VAR_SPECIAL_RESULT
    compare VAR_SPECIAL_RESULT, 0
    goto_if_eq lost
    lockall
    living_trainer LIVING_TRAINER_BEATEN
    npc_msg MSG_WON
    goto finish
declined:
    npc_msg MSG_DECLINED
    goto finish
beaten:
    npc_msg MSG_BEATEN
finish:
    wait_button_or_walk_away
    closemsg
    releaseall
    end
lost:
    white_out
    releaseall
    end
.endmacro

// Trainers in a battle keep their eyes on it. Those who would battle the player
// say that they are busy.
.macro battle,message,busyMessage
    play_se SEQ_SE_DP_SELECT
    lockall
    living_trainer LIVING_TRAINER_TALK
    compare VAR_SPECIAL_RESULT, 1
    goto_if_eq busy
    npc_msg message
    goto finish
busy:
    npc_msg busyMessage
finish:
    wait_button_or_walk_away
    closemsg
    releaseall
    end
.endmacro

// The rest is the same for all traders.
.macro trade,message
    setvar VAR_SPECIAL_x8006, message
    goto trade_talk
.endmacro

.macro trade_option,number
    menu_item_add MSG_NAME + number, 255, number
    compare VAR_SPECIAL_x8008, number + 1
    goto_if_eq trade_options_done
.endmacro

.create "build/a012/2_965", 0

scrdef line_0
scrdef line_1
scrdef line_2
scrdef line_3
scrdef line_4
scrdef line_5
scrdef line_6
scrdef line_7
scrdef line_8
scrdef line_9
scrdef line_10
scrdef line_11
scrdef line_12
scrdef line_13
scrdef line_14
scrdef line_15
scrdef line_16
scrdef line_17
scrdef line_18
scrdef line_19
scrdef line_20
scrdef line_21
scrdef line_22
scrdef line_23
scrdef line_24
scrdef line_25
scrdef line_26
scrdef line_27
scrdef line_28
scrdef line_29
scrdef line_30
scrdef line_31
scrdef line_32
scrdef line_33
scrdef line_34
scrdef line_35
scrdef line_36
scrdef line_37
scrdef_end

// Runners, by ID
line_0:
talk 0
line_1:
talk 5
line_2:
talk 2
line_3:
talk 1
line_4:
talk 3
line_5:
talk 15

// Searching the grass
line_6:
talk 6
line_7:
talk 7
line_8:
talk 8
line_9:
talk 4

// The same four people battling a wild Pokemon
line_10:
battle 12, 36
line_11:
battle 13, 37
line_12:
battle 14, 36
line_13:
battle 9, 37

// Battling each other
line_14:
battle 10, 38
line_15:
battle 11, 39
line_16:
battle 16, 38
line_17:
battle 17, 39

// Headbutting a tree
line_18:
talk 18
line_19:
talk 19
line_20:
talk 20
line_21:
talk 21

// The same four people battling what fell out
line_22:
battle 22, 37
line_23:
battle 23, 36
line_24:
battle 24, 37
line_25:
battle 25, 36

// Fishing
line_26:
talk 40
line_27:
talk 41
line_28:
talk 42
line_29:
talk 43

// The same four people battling what bit
line_30:
battle 44, 36
line_31:
battle 45, 37
line_32:
battle 46, 36
line_33:
battle 47, 37

// Offering a trade
line_34:
trade 48
line_35:
trade 49
line_36:
trade 50
line_37:
trade 51

trade_talk:
    play_se SEQ_SE_DP_SELECT
    lockall
    living_trainer LIVING_TRAINER_OFFERS
    compare VAR_SPECIAL_RESULT, 2
    goto_if_eq trade_done
    npc_msg_var VAR_SPECIAL_x8006
    call trade_names
    touchscreen_menu_hide
    menu_init 1, 1, 0, 1, VAR_SPECIAL_x8007
    trade_option 0
    trade_option 1
    trade_option 2
    trade_option 3
    trade_option 4
    trade_option 5
trade_options_done:
    menu_item_add MSG_CANCEL, 255, 6
    menu_exec
    touchscreen_menu_show
    // B gives a high number.
    compare VAR_SPECIAL_x8007, 5
    goto_if_gt trade_declined
    living_trainer LIVING_TRAINER_WANTS
    call trade_names
    buffer_species_name 6, VAR_SPECIAL_x8008, 0, 0
    npc_msg_var VAR_SPECIAL_x8006
    yesno VAR_SPECIAL_RESULT
    compare VAR_SPECIAL_RESULT, 1
    goto_if_eq trade_declined
    closemsg
    fade_screen 6, 1, 0, RGB_BLACK
    wait_fade
    party_select_ui
    get_party_selection VAR_SPECIAL_x8009
    scrcmd_150 // RestoreOverworld
    fade_screen 6, 1, 1, RGB_BLACK
    wait_fade
    lockall
    compare VAR_SPECIAL_x8009, 255
    goto_if_eq trade_declined
    living_trainer LIVING_TRAINER_CHECK
    compare VAR_SPECIAL_RESULT, 0
    goto_if_eq trade_not_wanted
    compare VAR_SPECIAL_RESULT, 2
    goto_if_eq trade_mail
    buffer_mon_species_name 7, VAR_SPECIAL_x8009
    npc_msg MSG_CONFIRM
    yesno VAR_SPECIAL_RESULT
    compare VAR_SPECIAL_RESULT, 1
    goto_if_eq trade_declined
    closemsg
    load_npc_trade 0
    living_trainer LIVING_TRAINER_EXCHANGE
    npc_trade_exec VAR_SPECIAL_x8009
    npc_trade_end
    lockall
    living_trainer LIVING_TRAINER_BEATEN
    npc_msg MSG_TRADED
    goto trade_finish
trade_done:
    npc_msg MSG_TRADE_DONE
    goto trade_finish
trade_not_wanted:
    npc_msg MSG_NOT_WANTED
    goto trade_finish
trade_mail:
    npc_msg MSG_MAIL
    goto trade_finish
trade_declined:
    npc_msg MSG_NO_TRADE
trade_finish:
    wait_button_or_walk_away
    closemsg
    releaseall
    end

trade_names:
    buffer_species_name 0, VAR_SPECIAL_x8000, 0, 0
    buffer_species_name 1, VAR_SPECIAL_x8001, 0, 0
    buffer_species_name 2, VAR_SPECIAL_x8002, 0, 0
    buffer_species_name 3, VAR_SPECIAL_x8003, 0, 0
    buffer_species_name 4, VAR_SPECIAL_x8004, 0, 0
    buffer_species_name 5, VAR_SPECIAL_x8005, 0, 0
    return

.align 4
.close
