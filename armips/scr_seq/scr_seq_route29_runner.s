.nds
.thumb
.include "armips/include/scriptmacros.s"
.include "armips/include/soundeffects.s"
.include "armips/include/vars.s"

.create "build/route29_runner.bin", 0
    play_se SEQ_SE_DP_SELECT
    lockall
    faceplayer
    compare VAR_SPECIAL_LAST_TALKED, 14
    goto_if_eq _grass
    compare VAR_SPECIAL_LAST_TALKED, 15
    goto_if_eq _race
    compare VAR_SPECIAL_LAST_TALKED, 16
    goto_if_eq _gate
    compare VAR_SPECIAL_LAST_TALKED, 17
    goto_if_eq _trees
    compare VAR_SPECIAL_LAST_TALKED, 18
    goto_if_eq _laps
    npc_msg 19
    goto _done
_grass:
    npc_msg 20
    goto _done
_race:
    npc_msg 21
    goto _done
_gate:
    npc_msg 22
    goto _done
_trees:
    npc_msg 23
    goto _done
_laps:
    npc_msg 24
_done:
    wait_button_or_walk_away
    closemsg
    releaseall
    end
.close
