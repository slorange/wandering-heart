.nds
.thumb
.include "armips/include/scriptmacros.s"
.include "armips/include/soundeffects.s"
.include "armips/include/vars.s"

// The offers themselves start at MSG_OFFER in src/field/route29_runner.c.
MSG_ACCEPTED equ 51
MSG_DECLINED equ 52
MSG_WON equ 53
MSG_BEATEN equ 54

// One script for each line of dialogue. The script number is stored with the
// trainer, so the line belongs to them. Keep the order in step with the SCRIPT_
// ranges in src/field/route29_runner.c and SCRIPTS in patch_route29_runner.py.
// Trainers with as many Badges as the player offer a battle instead. The
// living_trainer command also turns them to the player, because faceplayer
// assumes that the player looks straight at them.
.macro talk,file,message
.create file, 0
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
.close
.endmacro

// Trainers in a battle keep their eyes on it. Those who would battle the player
// say that they are busy.
.macro battle,file,message,busyMessage
.create file, 0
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
.close
.endmacro

// Runners, by ID
talk "build/route29_line_10.bin", 19
talk "build/route29_line_11.bin", 24
talk "build/route29_line_12.bin", 21
talk "build/route29_line_13.bin", 20
talk "build/route29_line_14.bin", 22
talk "build/route29_line_15.bin", 34

// Searching the grass
talk "build/route29_line_16.bin", 25
talk "build/route29_line_17.bin", 26
talk "build/route29_line_18.bin", 27
talk "build/route29_line_19.bin", 23

// The same four people battling a wild Pokemon
battle "build/route29_line_20.bin", 31, 55
battle "build/route29_line_21.bin", 32, 56
battle "build/route29_line_22.bin", 33, 55
battle "build/route29_line_23.bin", 28, 56

// Battling each other
battle "build/route29_line_24.bin", 29, 57
battle "build/route29_line_25.bin", 30, 58
battle "build/route29_line_26.bin", 35, 57
battle "build/route29_line_27.bin", 36, 58

// Headbutting a tree
talk "build/route29_line_28.bin", 37
talk "build/route29_line_29.bin", 38
talk "build/route29_line_30.bin", 39
talk "build/route29_line_31.bin", 40

// The same four people battling what fell out
battle "build/route29_line_32.bin", 41, 56
battle "build/route29_line_33.bin", 42, 55
battle "build/route29_line_34.bin", 43, 56
battle "build/route29_line_35.bin", 44, 55
