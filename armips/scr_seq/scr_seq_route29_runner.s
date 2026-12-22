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
    goto_if_eq _laps
    compare VAR_SPECIAL_LAST_TALKED, 15
    goto_if_eq _race
    compare VAR_SPECIAL_LAST_TALKED, 16
    goto_if_eq _shortcut
    compare VAR_SPECIAL_LAST_TALKED, 17
    goto_if_eq _wrongturn
    compare VAR_SPECIAL_LAST_TALKED, 18
    goto_if_eq _pace
    compare VAR_SPECIAL_LAST_TALKED, 19
    goto_if_eq _rare
    compare VAR_SPECIAL_LAST_TALKED, 20
    goto_if_eq _soaked
    compare VAR_SPECIAL_LAST_TALKED, 21
    goto_if_eq _rustle
    compare VAR_SPECIAL_LAST_TALKED, 22
    goto_if_eq _apricorns
    npc_msg 19
    goto _done
_race:
    npc_msg 21
    goto _done
_shortcut:
    npc_msg 20
    goto _done
_wrongturn:
    npc_msg 22
    goto _done
_pace:
    npc_msg 34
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
_apricorns:
    npc_msg 23
_done:
    wait_button_or_walk_away
    closemsg
    releaseall
    end
.close

// Trainers in a battle keep their eyes on it.
.create "build/route29_battle.bin", 0
    play_se SEQ_SE_DP_SELECT
    lockall
    compare VAR_SPECIAL_LAST_TALKED, 19
    goto_if_eq _knewit
    compare VAR_SPECIAL_LAST_TALKED, 20
    goto_if_eq _finally
    compare VAR_SPECIAL_LAST_TALKED, 21
    goto_if_eq _notme
    compare VAR_SPECIAL_LAST_TALKED, 23
    goto_if_eq _onemore
    compare VAR_SPECIAL_LAST_TALKED, 24
    goto_if_eq _winning
    npc_msg 28
    goto _battledone
_knewit:
    npc_msg 31
    goto _battledone
_finally:
    npc_msg 32
    goto _battledone
_notme:
    npc_msg 33
    goto _battledone
_onemore:
    npc_msg 29
    goto _battledone
_winning:
    npc_msg 30
_battledone:
    wait_button_or_walk_away
    closemsg
    releaseall
    end
.close
