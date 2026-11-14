/* SPDX-License-Identifier: AGPL-3.0-only */
/* Copyright (C) 2026 freewinner contributors */

/* VUI timing in the H.264 SPS. Native G3s carry it so a player can derive the
 * frame rate; without it a decoder may default to a nominal rate and repeat
 * frames. The encoder must emit 2 * fps * 1000 ticks and omit timing when the
 * fields are half-set. */

#include <stdio.h>
#include <string.h>

#include "freecodec/h264_headers.h"

static int fails;

#define checkf(c, ...) do { \
    if (!(c)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); fails++; } \
} while (0)

typedef struct {
    const unsigned char *p;
    int nbits;
    int pos;
} br;

static unsigned br_u(br *b, int n)
{
    unsigned v = 0;
    int i;

    for (i = 0; i < n; i++) {
        v = (v << 1) | ((b->p[b->pos >> 3] >> (7 - (b->pos & 7))) & 1u);
        b->pos++;
    }
    return v;
}

static unsigned br_ue(br *b)
{
    int z = 0;

    while (b->pos < b->nbits && br_u(b, 1) == 0u)
        z++;
    return (1u << z) - 1u + (z ? br_u(b, z) : 0u);
}

/* Strip the start code, NAL header and emulation-prevention bytes. */
static int rbsp(const unsigned char *sps, int len, unsigned char *out)
{
    int zeros = 0, n = 0, i;

    for (i = 5; i < len; i++) {
        if (zeros >= 2 && sps[i] == 3u) {
            zeros = 0;
            continue;
        }
        out[n++] = sps[i];
        zeros = (sps[i] == 0u) ? zeros + 1 : 0;
    }
    return n;
}

static int build(unsigned char *b, int cap, int vui, unsigned nut, unsigned ts)
{
    freecodec_h264_seq_cfg s;

    memset(&s, 0, sizeof(s));
    s.profile_idc = 100u;
    s.level_idc = 32u;
    s.log2_max_frame_num = 4u;
    s.pic_order_cnt_type = 0u;
    s.log2_max_pic_order_cnt_lsb = 4u;
    s.num_ref_frames = 1u;
    s.pic_width_in_mbs = 40u;
    s.pic_height_in_map_units = 23u;
    s.frame_mbs_only_flag = 1u;
    s.direct_8x8_inference_flag = 1u;
    s.vui_flag = (unsigned)vui;
    s.vui_aspect_ratio_idc = 1u;
    s.vui_num_units_in_tick = nut;
    s.vui_time_scale = ts;
    return freecodec_h264_build_sps(&s, b, cap);
}

static void parse_vui(const unsigned char *sps, int len, int *vui, int *timing,
                      unsigned *nut, unsigned *ts, unsigned *fixed)
{
    unsigned char rb[256];
    int n = rbsp(sps, len, rb);
    br b;
    unsigned profile, cf;

    b.p = rb;
    b.nbits = n * 8;
    b.pos = 0;

    profile = br_u(&b, 8);
    br_u(&b, 8);                 /* constraint flags */
    br_u(&b, 8);                 /* level_idc */
    br_ue(&b);                   /* seq_parameter_set_id */
    if (profile == 100u) {
        cf = br_ue(&b);          /* chroma_format_idc */
        if (cf == 3u)
            br_u(&b, 1);
        br_ue(&b);               /* bit_depth_luma_minus8 */
        br_ue(&b);               /* bit_depth_chroma_minus8 */
        br_u(&b, 1);             /* qpprime_y_zero_transform_bypass */
        checkf(br_u(&b, 1) == 0u, "test SPS has no scaling matrix");
    }
    br_ue(&b);                   /* log2_max_frame_num_minus4 */
    if (br_ue(&b) == 0u)         /* pic_order_cnt_type */
        br_ue(&b);               /* log2_max_pic_order_cnt_lsb_minus4 */
    br_ue(&b);                   /* max_num_ref_frames */
    br_u(&b, 1);                 /* gaps_in_frame_num_allowed */
    br_ue(&b);                   /* pic_width_in_mbs_minus1 */
    br_ue(&b);                   /* pic_height_in_map_units_minus1 */
    if (br_u(&b, 1) == 0u)       /* frame_mbs_only_flag */
        br_u(&b, 1);
    br_u(&b, 1);                 /* direct_8x8_inference */
    if (br_u(&b, 1)) {           /* frame_cropping_flag */
        int i;
        for (i = 0; i < 4; i++)
            br_ue(&b);
    }

    *vui = (int)br_u(&b, 1);
    *timing = 0;
    *nut = *ts = *fixed = 0;
    if (!*vui)
        return;
    if (br_u(&b, 1))             /* aspect_ratio_info_present_flag */
        br_u(&b, 8);             /* aspect_ratio_idc */
    br_u(&b, 1);                 /* overscan_info_present_flag */
    br_u(&b, 1);                 /* video_signal_type_present_flag */
    br_u(&b, 1);                 /* chroma_loc_info_present_flag */
    *timing = (int)br_u(&b, 1);
    if (*timing) {
        *nut = br_u(&b, 32);
        *ts = br_u(&b, 32);
        *fixed = br_u(&b, 1);
    }
}

int main(void)
{
    unsigned char plain[256], vui[256], half[256];
    int n0, n1, n2;
    int has_vui, timing;
    unsigned nut, ts, fixed;

    n0 = build(plain, sizeof(plain), 0, 0, 0);
    n1 = build(vui, sizeof(vui), 1, 1000u, 40000u);
    n2 = build(half, sizeof(half), 1, 0u, 40000u);
    checkf(n0 > 0 && n1 > n0 && n2 > 0, "SPS sizes %d %d %d", n0, n1, n2);

    parse_vui(plain, n0, &has_vui, &timing, &nut, &ts, &fixed);
    checkf(has_vui == 0, "no VUI unless requested");
    checkf(n2 == n0, "half-set timing emits no timing: %d vs %d", n2, n0);

    parse_vui(vui, n1, &has_vui, &timing, &nut, &ts, &fixed);
    checkf(has_vui == 1 && timing == 1, "VUI timing present");
    checkf(nut == 1000u && ts == 40000u, "20 fps timing %u/%u", nut, ts);
    checkf(fixed == 1u, "fixed_frame_rate_flag");
    checkf(ts != 0 && nut != 0 && ts / (2u * nut) == 20u, "derived fps is 20");

    printf(fails ? "test_vui: FAIL\n" : "test_vui: PASS\n");
    return fails ? 1 : 0;
}
