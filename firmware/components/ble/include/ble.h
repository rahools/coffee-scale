#pragma once
/* BLE peripheral (NimBLE): the scale's own service, a Decent-Scale-compatible service and the Battery Service.
 * Protocol: docs/protocol.md. Written before the board was on the bench: expect a bug-fix pass.
 *
 * Threading: the NimBLE host runs in its own task. Writes land in a queue (ble_poll_cmd); the publish calls
 * may be made from any task and never block on the radio. */
#include <stdbool.h>
#include "esp_err.h"
#include "scale_proto.h"

#ifndef BLE_DEVICE_NAME
#define BLE_DEVICE_NAME "Decent Scale"   /* what Beanconqueror and other Decent apps look for; see docs/protocol.md */
#endif
#ifndef BLE_DECENT_COMPAT
#define BLE_DECENT_COMPAT 1              /* 0 removes the FFF0 service (it needs no pairing, like the real scale) */
#endif

esp_err_t ble_start(void);
void ble_stop(void);                     /* stop advertising, drop links: call before deep sleep */
int  ble_client_count(void);             /* connected centrals */

/* Latest values. shown_cg feeds the Decent stream (rounded, zero-snapped); l->weight_cg feeds the custom one.
 * active = timer running or weight moving: raises the custom live rate from 1 Hz to 10 Hz. */
void ble_publish_live(const scale_live_t *l, int32_t shown_cg, bool active);
void ble_publish_state(const scale_state_t *s);                 /* notifies only when it changed */
void ble_publish_summary(const scale_summary_wire_t *w);        /* a brew just stopped */
void ble_publish_battery(uint8_t pct);

bool ble_poll_cmd(scale_cmd_t *out);                            /* non-blocking; commands from any client */
