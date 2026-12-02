/* replay: run a recorded raw trace through the firmware signal chain (scale_core) on the host.
 *
 * Input : CSV with lines "D,<seq>,<ts_us>,<raw>" (as streamed by the firmware) or "<seq>,<ts_us>,<raw>".
 *         Anything else (header, log lines) is skipped.
 * Output: CSV  ts_ms,raw,gross_cg,net_cg,shown_cg,flow_cg_s,stable,event   (event: 0 none, 1 start, 2 stop)
 *
 * usage: replay <trace.csv> --cpk <counts_per_kg> [--offset <raw>] [--tare-ms N] [--auto]
 *   --offset   raw counts at no load (default: mean of the first 1 s)
 *   --tare-ms  tare (and arm auto-start with --auto) at this time, default 1500 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "scale_units.h"
#include "scale_chain.h"

static int parse_line(const char *line, long *seq, long long *ts, long *raw)
{
    if (line[0] == 'D' && line[1] == ',') line += 2;
    return sscanf(line, "%ld,%lld,%ld", seq, ts, raw) == 3;
}

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: replay trace.csv --cpk N [--offset N] [--tare-ms N] [--auto]\n"); return 2; }
    const char *path = argv[1];
    long cpk = 0, offset = 0; int have_offset = 0; long tare_ms = 1500; int use_auto = 0;
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--cpk") && i + 1 < argc) cpk = atol(argv[++i]);
        else if (!strcmp(argv[i], "--offset") && i + 1 < argc) { offset = atol(argv[++i]); have_offset = 1; }
        else if (!strcmp(argv[i], "--tare-ms") && i + 1 < argc) tare_ms = atol(argv[++i]);
        else if (!strcmp(argv[i], "--auto")) use_auto = 1;
        else { fprintf(stderr, "unknown arg %s\n", argv[i]); return 2; }
    }
    if (cpk == 0) { fprintf(stderr, "--cpk is required (raw counts per kg)\n"); return 2; }

    FILE *f = fopen(path, "r");
    if (!f) { perror(path); return 1; }

    /* pass 1: read everything */
    size_t cap = 1 << 16, n = 0;
    long long *ts = malloc(cap * sizeof *ts);
    long *raw = malloc(cap * sizeof *raw);
    char line[256]; long seq; long long t; long r;
    while (fgets(line, sizeof line, f)) {
        if (!parse_line(line, &seq, &t, &r)) continue;
        if (n == cap) { cap *= 2; ts = realloc(ts, cap * sizeof *ts); raw = realloc(raw, cap * sizeof *raw); }
        ts[n] = t; raw[n] = r; n++;
    }
    fclose(f);
    if (n == 0) { fprintf(stderr, "no samples in %s\n", path); return 1; }

    if (!have_offset) {
        double sum = 0; size_t m = 0;
        for (size_t i = 0; i < n && (ts[i] - ts[0]) < 1000000LL; i++) { sum += raw[i]; m++; }
        offset = (long)(sum / (double)m);
    }

    scale_cal_t cal = { .offset = (int32_t)offset, .counts_per_kg = (int32_t)cpk };
    scale_chain_t chain; scale_chain_cfg_t cfg;
    scale_chain_default_cfg(&cfg);
    scale_chain_init(&chain, &cfg);

    printf("ts_ms,raw,gross_cg,net_cg,shown_cg,flow_cg_s,stable,event\n");
    int armed = 0;
    for (size_t i = 0; i < n; i++) {
        uint32_t ms = (uint32_t)((ts[i] - ts[0]) / 1000);
        if (!armed && (long)ms >= tare_ms) {
            scale_chain_tare(&chain);
            if (use_auto) scale_chain_auto_arm(&chain, true);
            armed = 1;
        }
        int32_t cg = scale_raw_to_cg(&cal, (int32_t)raw[i]);
        scale_chain_out_t o = scale_chain_push(&chain, ms, cg);
        printf("%u,%ld,%d,%d,%d,%d,%d,%d\n", ms, raw[i], o.gross_cg, o.net_cg, o.shown_cg, o.flow_cg_s,
               o.stable ? 1 : 0, (int)o.event);
    }
    free(ts); free(raw);
    return 0;
}
