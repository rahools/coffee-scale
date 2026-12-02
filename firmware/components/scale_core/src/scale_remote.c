#include "scale_remote.h"

scale_remote_result_t scale_remote_apply(const scale_cmd_t *c, scale_brew_t *b, scale_chain_t *ch,
                                         scale_settings_t *set, uint32_t now_ms)
{
    scale_remote_result_t r = { false };
    switch (c->op) {
    case SCALE_CMD_TARE:
        scale_chain_tare(ch);                       /* zero only; the brew state is untouched */
        break;
    case SCALE_CMD_TIMER_START:
        if (b->mode == SCALE_MODE_WEIGH) { scale_brew_set_mode(b, SCALE_MODE_POUR_OVER); scale_chain_auto_arm(ch, false); }
        if (b->state == SCALE_BREW_RUNNING) break;
        if (b->state == SCALE_BREW_IDLE) {          /* IDLE -> ARMED (tares), then ARMED -> RUNNING */
            if (scale_brew_press_a(b, now_ms, b->last_net_cg) == SCALE_ACT_TARE) {
                scale_chain_tare(ch);
                if (set->auto_start) scale_chain_auto_arm(ch, true);     /* same as button A */
            }
        }
        scale_brew_press_a(b, now_ms, b->last_net_cg);                 /* ARMED / STOPPED -> RUNNING */
        break;
    case SCALE_CMD_TIMER_STOP:
        if (b->state == SCALE_BREW_RUNNING) scale_brew_press_a(b, now_ms, b->last_net_cg);
        break;
    case SCALE_CMD_TIMER_RESET:
        scale_brew_reset(b);
        scale_chain_auto_arm(ch, false);
        break;
    case SCALE_CMD_SET_MODE:
        if (c->arg < SCALE_MODE_COUNT) { scale_brew_set_mode(b, (scale_mode_t)c->arg); scale_chain_auto_arm(ch, false); }
        break;
    case SCALE_CMD_SET_AUTO_START:
        if (set->auto_start != (c->arg != 0)) { set->auto_start = c->arg != 0; r.settings_changed = true; }
        break;
    default:
        break;
    }
    return r;
}
