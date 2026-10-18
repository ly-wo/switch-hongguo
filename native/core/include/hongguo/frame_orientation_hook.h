#pragma once

#ifdef __cplusplus
extern "C" {
#endif

struct NVGcontext;

void hongguo_frame_orientation_begin(struct NVGcontext* vg);
void hongguo_frame_orientation_end(struct NVGcontext* vg);
void hongguo_frame_orientation_map_touch(float* x, float* y);
void hongguo_frame_orientation_remap_navigation(bool* up, bool* right, bool* down, bool* left);
void hongguo_frame_orientation_remap_analog(float* axis_x, float* axis_y);
void hongguo_frame_orientation_apply_content_size(void);
void hongguo_frame_orientation_override_content_size(int physical_width, int physical_height);
int hongguo_frame_orientation_is_portrait_ui(void);
int hongguo_frame_orientation_current_mode(void);

#ifdef __cplusplus
}
#endif
