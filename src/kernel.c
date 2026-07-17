// src/kernel.c
#include <autoconf.h>
#if CONFIG_KEYBOARD_SUPPORT
#include "keyboard_map.h"
#endif

typedef unsigned char uint8_t;

/* VGA 显示参数 */
#define LINES 25
#define COLUMNS_IN_LINE 80
#define BYTES_FOR_EACH_ELEMENT 2
#define SCREENSIZE BYTES_FOR_EACH_ELEMENT * COLUMNS_IN_LINE * LINES

/* I/O 端口 */
#define KEYBOARD_DATA_PORT 0x60
#define KEYBOARD_STATUS_PORT 0x64

/* IDT 参数 */
#define IDT_SIZE 256
#define INTERRUPT_GATE 0x8e
#define KERNEL_CODE_SEGMENT_OFFSET 0x08

/* 按键扫描码 */
#define ENTER_KEY_CODE 0x1C
#define BACKSPACE_KEY_CODE 0x0E
#define CAPS_LOCK_CODE 0x3A
#define NUM_LOCK_CODE 0x45
#define LEFT_SHIFT_CODE 0x2A
#define RIGHT_SHIFT_CODE 0x36

/* 外部函数声明 */
extern unsigned char keyboard_map[128];
extern void keyboard_handler(void);
extern char read_port(unsigned short port);
extern void write_port(unsigned short port, unsigned char data);
extern void load_idt(unsigned long *idt_ptr);

/* 屏幕状态 */
unsigned int current_loc = 0;
char *vidptr = (char*)0xb8000;

#define CRT_INDEX_PORT 0x3D4
#define CRT_DATA_PORT 0x3D5
#define CRT_CURSOR_HIGH 0x0E
#define CRT_CURSOR_LOW 0x0F

/* 获取当前光标位置（从 0 开始的索引） */
unsigned int get_cursor_position(void)
{
    unsigned int pos = 0;
    
    /* 读取高字节 */
    write_port(CRT_INDEX_PORT, CRT_CURSOR_HIGH);
    pos = read_port(CRT_DATA_PORT) << 8;
    
    /* 读取低字节 */
    write_port(CRT_INDEX_PORT, CRT_CURSOR_LOW);
    pos |= read_port(CRT_DATA_PORT);
    
    return pos;
}

/* 设置光标位置（通过索引） */
void set_cursor_position(unsigned int position)
{
    /* 写入高字节 */
    write_port(CRT_INDEX_PORT, CRT_CURSOR_HIGH);
    write_port(CRT_DATA_PORT, (position >> 8) & 0xFF);
    
    /* 写入低字节 */
    write_port(CRT_INDEX_PORT, CRT_CURSOR_LOW);
    write_port(CRT_DATA_PORT, position & 0xFF);
}

/* 设置光标位置（通过行列） */
void set_cursor(int row, int col)
{
    unsigned int position = row * COLUMNS_IN_LINE + col;
    set_cursor_position(position);
}

/* 隐藏光标 */
void hide_cursor(void)
{
    /* 将光标移出屏幕范围 (VGA 最大位置是 25*80=2000) */
    set_cursor_position(2001);
}

/* 键盘状态 */
#if CONFIG_KEYBOARD_SUPPORT
static unsigned char shift_pressed = 0;
static unsigned char caps_lock_on = 0;
#if CONFIG_KEYBOARD_NUM_LOCK
static unsigned char num_lock_on = 0;
#endif
/* IDT 条目结构 */
struct IDT_entry {
    unsigned short int offset_lowerbits;
    unsigned short int selector;
    unsigned char zero;
    unsigned char type_attr;
    unsigned short int offset_higherbits;
};

struct IDT_entry IDT[IDT_SIZE];

/* 初始化 IDT */
void idt_init(void)
{
    unsigned long keyboard_address;
    unsigned long idt_address;
    unsigned long idt_ptr[2];

    /* 填充键盘中断的 IDT 条目 */
    keyboard_address = (unsigned long)keyboard_handler;
    IDT[0x21].offset_lowerbits = keyboard_address & 0xffff;
    IDT[0x21].selector = KERNEL_CODE_SEGMENT_OFFSET;
    IDT[0x21].zero = 0;
    IDT[0x21].type_attr = INTERRUPT_GATE;
    IDT[0x21].offset_higherbits = (keyboard_address & 0xffff0000) >> 16;

    /* 初始化 PIC */
    write_port(0x20, 0x11);
    write_port(0xA0, 0x11);

    write_port(0x21, 0x20);
    write_port(0xA1, 0x28);

    write_port(0x21, 0x00);
    write_port(0xA1, 0x00);

    write_port(0x21, 0x01);
    write_port(0xA1, 0x01);

    /* 屏蔽所有中断 */
    write_port(0x21, 0xff);
    write_port(0xA1, 0xff);

    /* 填充 IDT 描述符 */
    idt_address = (unsigned long)IDT;
    idt_ptr[0] = (sizeof(struct IDT_entry) * IDT_SIZE) + ((idt_address & 0xffff) << 16);
    idt_ptr[1] = idt_address >> 16;

    load_idt(idt_ptr);
}

/* 初始化键盘 */
void kb_init(void)
{
    /* 0xFD = 11111101 - 只启用 IRQ1 (键盘) */
    write_port(0x21, 0xFD);
}
#endif

/* 清屏 */
void clear_screen(void)
{
    unsigned int i = 0;
    while (i < SCREENSIZE) {
        vidptr[i++] = ' ';
        vidptr[i++] = 0x07;
    }
    current_loc = 0;
}

/* 换行 */
void kprint_newline(void)
{
    unsigned int line_size = BYTES_FOR_EACH_ELEMENT * COLUMNS_IN_LINE;
    current_loc = current_loc + (line_size - current_loc % (line_size));
}

/* 打印字符串 */
void kprint(const char *str)
{
    unsigned int i = 0;
    while (str[i] != '\0') {
        if (str[i] == '\n') {
            kprint_newline();
            i++;
        }
        else {
            vidptr[current_loc++] = str[i++];
            vidptr[current_loc++] = 0x07;
        }
    }
}

void kprint_color(const char *str, uint8_t color)
{
    unsigned int i = 0;
    while (str[i] != '\0') {
        if (str[i] == '\n') {
            kprint_newline();
            i++;
        }
        else {
            vidptr[current_loc++] = str[i++];
            vidptr[current_loc++] = color;
        }
    }
}

/* 清屏并设置蓝色背景（文字白色） */
void clear_screen_blue(void)
{
    unsigned int i = 0;
    /* 0x1F = 白色文字 + 蓝色背景 (0x1 = 蓝色) */
    unsigned char blue_background = 0x1F;
    
    while (i < SCREENSIZE) {
        vidptr[i++] = ' ';
        vidptr[i++] = blue_background;
    }
    current_loc = 0;
    set_cursor_position(0);
}

/* 退格 */
void kprint_backspace(void)
{
    if (current_loc >= 2) {
        current_loc -= 2;
        vidptr[current_loc] = ' ';
        vidptr[current_loc + 1] = 0x07;
    }
}
#if CONFIG_KEYBOARD_SUPPORT
/* 键盘中断处理函数 */
void keyboard_handler_main(void)
{
    unsigned char status;
    unsigned char keycode;
    unsigned char ascii;

    /* 发送 EOI 给 PIC */
    write_port(0x20, 0x20);

    status = read_port(KEYBOARD_STATUS_PORT);
    
    /* 检查缓冲区是否不为空 */
    if (status & 0x01) {
        keycode = read_port(KEYBOARD_DATA_PORT);
        
        /* 检查是否按键释放 (0x80 表示释放) */
        if (keycode & 0x80) {
            unsigned char released_key = keycode & 0x7F;
            /* 处理 Shift 释放 */
            if (released_key == LEFT_SHIFT_CODE || released_key == RIGHT_SHIFT_CODE) {
                shift_pressed = 0;
            }
            return;
        }

        /* 处理特殊键 */
        switch (keycode) {
            case LEFT_SHIFT_CODE:
            case RIGHT_SHIFT_CODE:
                shift_pressed = 1;
                return;
#if CONFIG_KEYBOARD_CAPS_LOCK
            case CAPS_LOCK_CODE:
                caps_lock_on = !caps_lock_on;
                return;
#endif
#if CONFIG_KEYBOARD_NUM_LOCK
            case NUM_LOCK_CODE:
                num_lock_on = !num_lock_on;
                return;
#endif
                
            case ENTER_KEY_CODE:
                kprint_newline();
                return;
                
            case BACKSPACE_KEY_CODE:
                kprint_backspace();
                return;
        }

        /* 获取 ASCII 字符 */
        if (keycode < sizeof(keyboard_map)) {
            ascii = keyboard_map[keycode];
            
            /* 处理大小写 */
            if (ascii >= 'a' && ascii <= 'z') {
                if (shift_pressed || caps_lock_on) {
                    ascii = ascii - 'a' + 'A';
                }
            } else if (ascii >= 'A' && ascii <= 'Z') {
                if (!shift_pressed && !caps_lock_on) {
                    ascii = ascii - 'A' + 'a';
                }
            }
            
            /* 显示字符 */
            if (ascii != 0) {
                vidptr[current_loc++] = ascii;
                vidptr[current_loc++] = 0x07;
            }
        }
    }
}
#else
void keyboard_handler_main(void) {}
#endif

/* 内核主函数 */
void kmain(void)
{
    const char *str = "MyOS Kernel with Keyboard Support";
    
    clear_screen();
    kprint(str);
    kprint_newline();
    kprint_newline();
  #if CONFIG_KEYBOARD_SUPPORT
    kprint("Type something (Enter to new line, Backspace to delete):");
    kprint_newline();
    kprint_newline();
    kprint("> ");

    idt_init();
    kb_init();
  #else
    clear_screen_blue();
    
    kprint_color("+================================================+\n", 0x04);
    kprint_color("|              KERNEL PANIC!                     |\n", 0x04);
    kprint_color("|                                                |\n", 0x04);
    kprint_color("|  Keyboard support is DISABLED in .config       |\n", 0x0E);
    kprint_color("|                                                |\n", 0x04);
    kprint_color("|  Fix: make menuconfig                          |\n", 0x0F);
    kprint_color("|   -> Device Drivers                            |\n", 0x0F);
    kprint_color("|      -> Input device support                   |\n", 0x0F);
    kprint_color("|         -> [*] Keyboard support                |\n", 0x0F);
    kprint_color("|                                                |\n", 0x04);
    kprint_color("|  Then: make clean && make                      |\n", 0x0F);
    kprint_color("|                                                |\n", 0x04);
    kprint_color("|  System halted. Have a nice day! ;)            |\n", 0x0C);
    kprint_color("+================================================+\n", 0x04);
    kprint_newline();
    hide_cursor();
    while(1) {
        __asm__ volatile("pause");
    }
  #endif
  hide_cursor();
  while(1) {
    #if CONFIG_SHOW_CURSOR
    set_cursor_position(current_loc/2);
    #else
    __asm__ volatile("pause");
    #endif
  }
}
