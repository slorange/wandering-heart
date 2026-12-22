.nds
.thumb
.include "armips/include/scriptmacros.s"
.include "armips/include/soundeffects.s"
.include "armips/include/vars.s"

.create "build/route29_runner.bin", 0
    play_se SEQ_SE_DP_SELECT
    lockall
    // Trainers in a battle keep their eyes on it.
    compare VAR_SPECIAL_LAST_TALKED, 19
    goto_if_eq _almost
    compare VAR_SPECIAL_LAST_TALKED, 20
    goto_if_eq _onemore
    compare VAR_SPECIAL_LAST_TALKED, 21
    goto_if_eq _winning
    faceplayer
    compare VAR_SPECIAL_LAST_TALKED, 14
    goto_if_eq _laps
    compare VAR_SPECIAL_LAST_TALKED, 15
    goto_if_eq _race
    compare VAR_SPECIAL_LAST_TALKED, 16
    goto_if_eq _rare
    compare VAR_SPECIAL_LAST_TALKED, 17
    goto_if_eq _soaked
    compare VAR_SPECIAL_LAST_TALKED, 18
    goto_if_eq _rustle
    npc_msg 19
    goto _done
_race:
    npc_msg 21
    goto _done
_laps:
    npc_msg 24
    goto _done
_rare:
    npc_msg 25
    goto _done
_soaked:
    npc_msg 26
    goto _done
_rustle:
    npc_msg 27
    goto _done
_almost:
    npc_msg 28
    goto _done
_onemore:
    npc_msg 29
    goto _done
_winning:
    npc_msg 30
_done:
    wait_button_or_walk_away
    closemsg
    releaseall
    end
.close
