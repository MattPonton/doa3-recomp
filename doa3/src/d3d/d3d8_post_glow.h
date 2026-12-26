#ifndef DOA3_D3D8_POST_GLOW_H
#define DOA3_D3D8_POST_GLOW_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* DOA2 Ultimate's stage glow over the guest frame (d3d8_post_glow.c):
 * threshold = the bright pass's c0, gain = 2 x TFACTOR (MODULATE2X). */
void d3d8_post_glow(float threshold, float gain);
/* ... with the bright pass's target at the Xbox's 1440 x 480 frame / div (3 as above) */
void d3d8_post_glow_div(float threshold, float gain, unsigned div);
/* DOA2U's glow rect (NOP markers 0xB4 left / top, 0xB5 right / bottom):
 * pixels of the 640 x 480 screen with DOA2U's 20 px margins, for the next
 * glow only (its bright pass inside, its composite 20 px in) */
void d3d8_post_glow_rect(int second, int x, int y);
/* once a finished guest frame: releases the targets when the frame had no glow */
void d3d8_post_glow_frame_end(void);
void d3d8_post_glow_shutdown(void);
/* DOA2U's visibility tests (NOP markers 0xB0 / 0xB1): a D3D11 occlusion
 * query by id (0-31); the result is the last collected pixel count, *seq
 * the number of results the id has had */
void d3d8_occlusion_begin(unsigned id);
void d3d8_occlusion_end(unsigned id);
unsigned d3d8_occlusion_result(unsigned id, unsigned *seq);
/* DOA2U's shimmer (NOP markers 0xB2 capture / 0xB3 overlay): the guest's
 * parameters for shimmer id (0-3); key: its target texture's data (the
 * host target's key); w, h: the target's size on the Xbox */
void d3d8_shimmer_set(unsigned id, uint32_t key, float su, float sv, float tu, float tv, float scale,
                      unsigned amp, unsigned nw, unsigned nh, unsigned w, unsigned h);
void d3d8_shimmer_capture(unsigned id);
struct ID3D11ShaderResourceView;
void d3d8_shimmer_overlay(unsigned id, float alpha, struct ID3D11ShaderResourceView *mask);   /* mask: NULL none */
#ifdef __cplusplus
}
#endif
#endif
