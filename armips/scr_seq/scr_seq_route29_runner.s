.nds
.thumb
.include "armips/include/scriptmacros.s"
.include "armips/include/soundeffects.s"
.include "armips/include/vars.s"

// One script for each line of dialogue. The script number is stored with the
// trainer, so the line belongs to them. Keep the order in step with the SCRIPT_
// ranges in src/field/route29_runner.c and SCRIPTS in patch_route29_runner.py.
.macro talk,file,message
.create file, 0
    play_se SEQ_SE_DP_SELECT
    lockall
    faceplayer
    npc_msg message
    wait_button_or_walk_away
    closemsg
    releaseall
    end
.close
.endmacro

// Trainers in a battle keep their eyes on it.
.macro battle,file,message
.create file, 0
    play_se SEQ_SE_DP_SELECT
    lockall
    npc_msg message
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
battle "build/route29_line_20.bin", 31
battle "build/route29_line_21.bin", 32
battle "build/route29_line_22.bin", 33
battle "build/route29_line_23.bin", 28

// Battling each other
battle "build/route29_line_24.bin", 29
battle "build/route29_line_25.bin", 30
battle "build/route29_line_26.bin", 35
battle "build/route29_line_27.bin", 36

// Headbutting a tree
talk "build/route29_line_28.bin", 37
talk "build/route29_line_29.bin", 38
talk "build/route29_line_30.bin", 39
talk "build/route29_line_31.bin", 40

// The same four people battling what fell out
battle "build/route29_line_32.bin", 41
battle "build/route29_line_33.bin", 42
battle "build/route29_line_34.bin", 43
battle "build/route29_line_35.bin", 44
