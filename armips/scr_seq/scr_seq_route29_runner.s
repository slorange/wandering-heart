.nds
.thumb
.include "armips/include/scriptmacros.s"
.include "armips/include/soundeffects.s"

.create "build/route29_runner.bin", 0
    play_se SEQ_SE_DP_SELECT
    lockall
    faceplayer
    npc_msg 19
    wait_button_or_walk_away
    closemsg
    releaseall
    end
.close
