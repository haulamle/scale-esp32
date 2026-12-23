#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include "lvgl.h"
#include "Fonts.h"

static void check_glyph(const lv_font_t *font, uint32_t codepoint) {
    lv_font_glyph_dsc_t glyph = {0};
    /* Check the generated font itself, not its fallback or placeholder glyph. */
    if (!font->get_glyph_dsc(font, &glyph, codepoint, 0)) {
        fprintf(stderr, "Missing glyph U+%04lX\n", (unsigned long)codepoint);
        assert(0);
    }
    if (codepoint != ' ') {
        assert(glyph.box_w && glyph.box_h);
        assert(font->get_glyph_bitmap(font, codepoint));
        int top = font->line_height - font->base_line - glyph.box_h - glyph.ofs_y;
        assert(top >= 0 && top + glyph.box_h <= font->line_height);
    }
}

static void check_text_width(const lv_font_t *font, const uint_least32_t *text, unsigned max_width) {
    unsigned width = 0;
    for (unsigned i = 0; text[i]; i++) {
        lv_font_glyph_dsc_t glyph = {0};
        assert(lv_font_get_glyph_dsc(font, &glyph, text[i], text[i + 1]));
        assert(!glyph.is_placeholder);
        width += glyph.adv_w;
    }
    if (width > max_width) fprintf(stderr, "Text width %u exceeds %u\n", width, max_width);
    assert(width <= max_width);
}

int main(void) {
    const uint_least32_t *vietnamese = U"ÀÁÂÃÈÉÊÌÍÒÓÔÕÙÚÝàáâãèéêìíòóôõùúýĂăĐđĨĩŨũƠơƯư";
    const lv_font_t *fonts[] = {&qcm_font_vi_20, &qcm_font_vi_24};
    for (unsigned f = 0; f < 2; f++) {
        for (uint32_t cp = 32; cp <= 126; cp++) check_glyph(fonts[f], cp);
        for (uint32_t cp = 0x1EA0; cp <= 0x1EF9; cp++) check_glyph(fonts[f], cp);
        for (unsigned i = 0; vietnamese[i]; i++) check_glyph(fonts[f], vietnamese[i]);
        const uint32_t symbols[] = {0xF00C, 0xF00D, 0xF55A};
        for (unsigned i = 0; i < 3; i++) {
            lv_font_glyph_dsc_t glyph = {0};
            assert(lv_font_get_glyph_dsc(fonts[f], &glyph, symbols[i], 0));
            assert(!glyph.is_placeholder && glyph.resolved_font == fonts[f]->fallback);
        }
    }
    check_text_width(&qcm_font_vi_20, U"VỀ 0 (ZERO)", 208);
    check_text_width(&qcm_font_vi_20, U"HIỆU CHUẨN", 228);
    check_text_width(&qcm_font_vi_20, U"GỬI LÊN MÁY CHỦ", 228);
    check_text_width(&qcm_font_vi_20, U"1. Để trống mặt cân", 245);
    check_text_width(&qcm_font_vi_20, U"Nhập thẻ thủ công", 190);
    check_text_width(&qcm_font_vi_20, U"KHÔNG CÓ DỮ LIỆU HX711", 940);
    check_text_width(&qcm_font_vi_24, U"CÂN ĐIỆN TỬ QCM", 600);
    puts("PASS: Vietnamese glyphs, bitmaps, line bounds, symbol fallback and UI text widths.");
    return 0;
}