#ifndef DOA3_D3D8_POST_GLOW_H
#define DOA3_D3D8_POST_GLOW_H
#ifdef __cplusplus
extern "C" {
#endif
/* DOA2 Ultimate's stage glow over the guest frame (d3d8_post_glow.c):
 * threshold = the bright pass's c0, gain = 2 x TFACTOR (MODULATE2X). */
void d3d8_post_glow(float threshold, float gain);
/* once a finished guest frame: releases the targets when the frame had no glow */
void d3d8_post_glow_frame_end(void);
void d3d8_post_glow_shutdown(void);
#ifdef __cplusplus
}
#endif
#endif
