/* Prints the C encoder's output for fixed inputs; test_proto.py compares it with scale_proto.py. */
#include <stdio.h>
#include "scale_proto.h"

static void line(const char *name, const uint8_t *p, size_t n)
{
    printf("%s ", name);
    for (size_t i = 0; i < n; i++) printf("%02x", p[i]);
    printf("\n");
}

int main(void)
{
    scale_live_t l = { .seq = 200, .flags = 3, .mode = 2, .state = 2, .weight_cg = -123456, .flow_cg_s = -321, .elapsed_ms = 4000000000u, .battery_pct = 99 };
    uint8_t b[SCALE_LIVE_LEN]; scale_live_encode(&l, b); line("live", b, sizeof b);
    scale_state_t s = { .version = 1, .mode = 1, .state = 3, .battery_pct = 12, .flags = 0x0D, .battery_mv = 3333, .dose_cg = -5 };
    uint8_t sb[SCALE_STATE_LEN]; scale_state_encode(&s, sb); line("state", sb, sizeof sb);
    scale_summary_wire_t w = { .yield_cg = 3650, .dose_cg = 1800, .duration_ms = 28500, .avg_flow_cg_s = -7, .peak_flow_cg_s = 700, .ratio_x100 = 203, .n_points = 1199 };
    uint8_t wb[SCALE_SUMMARY_LEN]; scale_summary_encode(&w, wb); line("summary", wb, sizeof wb);
    const int32_t ws[] = { 0, 1004, 1005, -1005, -3, 111800, 5000000, -5000000 };
    for (unsigned i = 0; i < sizeof ws / sizeof ws[0]; i++) {
        uint8_t d[SCALE_DECENT_LEN];
        scale_decent_weight(d, ws[i], i % 2 == 0); line("decent", d, sizeof d);
    }
    return 0;
}
