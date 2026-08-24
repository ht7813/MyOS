// gop.c
#include "gop_text.h"
#include "font.h"  // 你的字体数组

void gop_put_char(KernelBootInfo* info, unsigned int x, unsigned int y,
                  char c, unsigned int fg_color, unsigned int bg_color) {
    // 安全检查
    if (!info || !info->fb.base || c < 0 || c > 127) return;

    // 获取字体数据（每个字符 16 字节）
    const unsigned char *font_data = &font8x16_basic[c * 16];

    unsigned int pitch = info->fb.pitch;
    unsigned int bpp = info->fb.bpp / 8;

    // 遍历 16 行
    for (int row = 0; row < 16; row++) {
        unsigned char line = font_data[row];
        // 遍历 8 列（从 MSB 到 LSB）
        for (int col = 0; col < 8; col++) {
            // 判断该位是否为 1
            if (line & (0x80 >> col)) {
                gop_put_pixel(info, x + col, y + row, fg_color);
            } else {
                gop_put_pixel(info, x + col, y + row, bg_color);
            }
        }
    }
                  }

                  void gop_print(KernelBootInfo* info, unsigned int x, unsigned int y,
                                 const char *str, unsigned int fg_color, unsigned int bg_color) {
                      unsigned int cursor_x = x;
                      unsigned int cursor_y = y;
                      unsigned int char_width = 8;
                      unsigned int char_height = 16;

                      while (*str) {
                          if (*str == '\n') {
                              cursor_y += char_height;
                              cursor_x = x;
                          } else if (*str == '\r') {
                              cursor_x = x;
                          } else if (*str == '\t') {
                              cursor_x += char_width * 4;
                          } else {
                              gop_put_char(info, cursor_x, cursor_y, *str, fg_color, bg_color);
                              cursor_x += char_width;

                              // 换行
                              if (cursor_x + char_width > info->fb.width) {
                                  cursor_x = x;
                                  cursor_y += char_height;
                              }
                          }
                          str++;
                      }
                                 }
