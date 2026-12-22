// From letilav0/VISE core/include/vise/dx12_imgui_overlay.hpp, pinned SDK revision. MIT; see LICENSE.
#pragma once
#include <vise.h>
#include <cstddef>
namespace tft {
struct GameDrawBridge {
    uint32_t size = sizeof(GameDrawBridge);
    void* ctx = nullptr;

    int (VISE_CALL* begin_window)(void* ctx, const char* title,
                                  float x, float y, float w, float h,
                                  uint32_t flags) = nullptr;
    void (VISE_CALL* end_window)(void* ctx) = nullptr;
    void (VISE_CALL* text)(void* ctx, const char* text) = nullptr;
    int (VISE_CALL* button)(void* ctx, const char* label) = nullptr;
    int (VISE_CALL* checkbox)(void* ctx, const char* label, int* in_out_checked) = nullptr;
    int (VISE_CALL* slider_float)(void* ctx, const char* label,
                                  float* in_out_val, float min_v, float max_v) = nullptr;
    int (VISE_CALL* slider_int)(void* ctx, const char* label,
                                int* in_out_val, int min_v, int max_v) = nullptr;
    void (VISE_CALL* separator)(void* ctx) = nullptr;
    void (VISE_CALL* same_line)(void* ctx) = nullptr;
    void (VISE_CALL* push_style_color)(void* ctx, uint32_t target,
                                       float r, float g, float b, float a) = nullptr;
    void (VISE_CALL* pop_style_color)(void* ctx, int count) = nullptr;
    void (VISE_CALL* draw_rect)(void* ctx, float x, float y, float w, float h,
                                float r, float g, float b, float a, float rounding) = nullptr;
    void (VISE_CALL* draw_text)(void* ctx, float x, float y, const char* text,
                                float r, float g, float b, float a) = nullptr;
    void (VISE_CALL* draw_line)(void* ctx, float x1, float y1, float x2, float y2,
                                float r, float g, float b, float a, float thickness) = nullptr;
    int (VISE_CALL* draw_image)(void* ctx, const char* path,
                                float x, float y, float w, float h,
                                float r, float g, float b, float a) = nullptr;
    uint32_t (VISE_CALL* load_font)(void* ctx, const char* path, float size_px) = nullptr;
    int (VISE_CALL* push_font)(void* ctx, uint32_t font_id) = nullptr;
    void (VISE_CALL* pop_font)(void* ctx) = nullptr;
    void (VISE_CALL* measure_text)(void* ctx, const char* text, uint32_t font_id,
                                   float* out_w, float* out_h) = nullptr;
    void (VISE_CALL* draw_text_ex)(void* ctx, float x, float y, const char* text,
                                   float r, float g, float b, float a,
                                   uint32_t font_id) = nullptr;

    // Appended for live streaming RGBA8 canvases and clipped phone/HUD layout.
    // Callers with older bridges must check size >= offsetof(field) + sizeof(field).
    uint32_t (VISE_CALL* create_canvas)(void* ctx, uint32_t width, uint32_t height) = nullptr;
    int (VISE_CALL* update_canvas)(void* ctx, uint32_t canvas_id,
                                   const uint8_t* rgba, std::size_t byte_len,
                                   uint32_t stride_bytes) = nullptr;
    int (VISE_CALL* draw_canvas)(void* ctx, uint32_t canvas_id,
                                 float x, float y, float w, float h,
                                 float r, float g, float b, float a) = nullptr;
    void (VISE_CALL* destroy_canvas)(void* ctx, uint32_t canvas_id) = nullptr;
    void (VISE_CALL* get_viewport_size)(void* ctx, float* out_w, float* out_h) = nullptr;
    void (VISE_CALL* push_clip_rect)(void* ctx, float x, float y, float w, float h) = nullptr;
    void (VISE_CALL* pop_clip_rect)(void* ctx) = nullptr;
    void (VISE_CALL* draw_rect_outline)(void* ctx, float x, float y, float w, float h,
                                        float r, float g, float b, float a,
                                        float rounding, float thickness) = nullptr;

    // One UV rectangle of the static game atlas. The host uploads that picture
    // once; this does not stream the RGBA buffer. Check size before calling.
    int (VISE_CALL* draw_game_atlas)(void* ctx,
                                     float x, float y, float w, float h,
                                     float u0, float v0, float u1, float v1,
                                     float r, float g, float b, float a) = nullptr;

    // Appended. Same pixels as vise_draw_api_v1::draw_rect_gradient /
    // draw_text_px / measure_text_px. Callers check size before use.
    void (VISE_CALL* draw_rect_gradient)(void* ctx,
                                         float x, float y, float w, float h,
                                         float r0, float g0, float b0, float a0,
                                         float r1, float g1, float b1, float a1,
                                         int32_t direction) = nullptr;
    void (VISE_CALL* draw_text_px)(void* ctx,
                                   float x, float y, const char* text,
                                   float size_px, int32_t weight,
                                   float r, float g, float b, float a,
                                   int32_t align) = nullptr;
    void (VISE_CALL* measure_text_px)(void* ctx, const char* text,
                                      float size_px, int32_t weight,
                                      float* out_w, float* out_h) = nullptr;
};
}
