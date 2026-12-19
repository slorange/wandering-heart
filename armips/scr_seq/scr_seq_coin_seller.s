.nds
.thumb
.include "armips/include/scriptmacros.s"
.include "armips/include/soundeffects.s"
.include "armips/include/vars.s"

.macro sell_coins,first_msg
    play_se SEQ_SE_DP_SELECT
    lockall
    faceplayer
    hasitem 444, 1, VAR_SPECIAL_RESULT // Coin Case
    compare VAR_SPECIAL_RESULT, 0
    goto_if_eq @@case
@@main:
    npc_msg first_msg+10
    touchscreen_menu_hide
    menu_init 1, 1, 0, 1, VAR_SPECIAL_RESULT
    menu_item_add first_msg+11, 255, 0
    menu_item_add first_msg+12, 255, 1
    menu_item_add first_msg+3, 255, 2
    menu_exec
    touchscreen_menu_show
    closemsg
    compare VAR_SPECIAL_RESULT, 0
    goto_if_eq @@buy
    compare VAR_SPECIAL_RESULT, 1
    goto_if_eq @@sell
    npc_msg first_msg+9
    goto @@finish
@@buy:
    npc_msg first_msg
    touchscreen_menu_hide
    menu_init 1, 1, 0, 1, VAR_SPECIAL_RESULT
    menu_item_add first_msg+1, 255, 0
    menu_item_add first_msg+2, 255, 1
    menu_item_add first_msg+3, 255, 2
    menu_exec
    touchscreen_menu_show
    closemsg
    compare VAR_SPECIAL_RESULT, 0
    goto_if_eq @@small
    compare VAR_SPECIAL_RESULT, 1
    goto_if_eq @@large
    goto @@main
@@small:
    RunNewCommand 44, 50
    compare VAR_SPECIAL_RESULT, 0
    goto_if_eq @@money
    compare VAR_SPECIAL_RESULT, 2
    goto_if_eq @@full
    play_se SEQ_SE_DP_REGI
    npc_msg first_msg+7
    goto @@finish
@@large:
    RunNewCommand 44, 500
    compare VAR_SPECIAL_RESULT, 0
    goto_if_eq @@money
    compare VAR_SPECIAL_RESULT, 2
    goto_if_eq @@full
    play_se SEQ_SE_DP_REGI
    npc_msg first_msg+8
    goto @@finish
@@sell:
    npc_msg first_msg+13
    touchscreen_menu_hide
    menu_init 1, 1, 0, 1, VAR_SPECIAL_RESULT
    menu_item_add first_msg+14, 255, 0
    menu_item_add first_msg+15, 255, 1
    menu_item_add first_msg+3, 255, 2
    menu_exec
    touchscreen_menu_show
    closemsg
    compare VAR_SPECIAL_RESULT, 0
    goto_if_eq @@sellSmall
    compare VAR_SPECIAL_RESULT, 1
    goto_if_eq @@sellLarge
    goto @@main
@@sellSmall:
    RunNewCommand 43, 50
    compare VAR_SPECIAL_RESULT, 0
    goto_if_eq @@notEnough
    compare VAR_SPECIAL_RESULT, 2
    goto_if_eq @@wallet
    play_se SEQ_SE_DP_REGI
    npc_msg first_msg+16
    goto @@finish
@@sellLarge:
    RunNewCommand 43, 500
    compare VAR_SPECIAL_RESULT, 0
    goto_if_eq @@notEnough
    compare VAR_SPECIAL_RESULT, 2
    goto_if_eq @@wallet
    play_se SEQ_SE_DP_REGI
    npc_msg first_msg+17
    goto @@finish
@@notEnough:
    npc_msg first_msg+18
    goto @@finish
@@wallet:
    npc_msg first_msg+19
    goto @@finish
@@case:
    npc_msg first_msg+4
    goto @@finish
@@money:
    npc_msg first_msg+5
    goto @@finish
@@full:
    npc_msg first_msg+6
@@finish:
    wait_button_or_walk_away
    closemsg
    releaseall
    end
.endmacro

.create "build/coin_seller_910.bin", 0
goldenrod:
    sell_coins 41
.close
.create "build/coin_seller_806.bin", 0
celadon:
    sell_coins 15
.close
