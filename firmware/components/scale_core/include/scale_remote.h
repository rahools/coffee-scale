#pragma once
/* Applies a command that arrived over BLE (or any remote) to the scale state, with the same effects as the
 * buttons: tare, timer start/stop/reset, mode and auto-start. Pure logic, host-tested. */
#include <stdbool.h>
#include <stdint.h>
#include "scale_proto.h"
#include "scale_brew.h"
#include "scale_chain.h"
#include "scale_menu.h"

typedef struct { bool settings_changed; } scale_remote_result_t;

/* now_ms: the same clock as scale_brew_push. */
scale_remote_result_t scale_remote_apply(const scale_cmd_t *c, scale_brew_t *b, scale_chain_t *ch,
                                         scale_settings_t *set, uint32_t now_ms);
