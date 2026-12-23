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

.align 4
.close
