// ps2.c
#include "ps2.h"
#include "io.h"
#include "printk.h"
#include "stdlib.h"

#define PS2_DATA_PORT 0x60
#define PS2_STATUS_PORT 0x64
#define PS2_COMMAND_PORT 0x64

#define PS2_STATUS_OUTPUT_FULL 0x01
#define PS2_STATUS_INPUT_FULL 0x02

#define PS2_CMD_DISABLE_KB 0xAD
#define PS2_CMD_ENABLE_KB 0xAE
#define PS2_CMD_DISABLE_MOUSE 0xA7
#define PS2_CMD_ENABLE_MOUSE 0xA8
#define PS2_CMD_READ_CONFIG 0x20
#define PS2_CMD_WRITE_CONFIG 0x60

// 等待数据
static int ps2_wait_read(void) {
  for (int i = 0; i < 10000; i++) {
    if (inb(PS2_STATUS_PORT) & PS2_STATUS_OUTPUT_FULL) {
      return 1;
    }
    io_wait();
  }
  return 0;
}

// 等待写就绪
static int ps2_wait_write(void) {
  for (int i = 0; i < 10000; i++) {
    if (!(inb(PS2_STATUS_PORT) & PS2_STATUS_INPUT_FULL)) {
      return 1;
    }
    io_wait();
  }
  return 0;
}

// 读取数据
static uint8_t ps2_read_data(void) {
  if (!ps2_wait_read()) {
    return 0;
  }
  return inb(PS2_DATA_PORT);
}

// 写入数据
static void ps2_write_data(uint8_t data) {
  if (!ps2_wait_write()) {
    return;
  }
  outb(PS2_DATA_PORT, data);
}

// 发送命令
static void ps2_write_command(uint8_t cmd) {
  if (!ps2_wait_write()) {
    return;
  }
  outb(PS2_COMMAND_PORT, cmd);
}

// 禁用鼠标（消除第二个设备的问题）
static void ps2_disable_mouse(void) {
  printk_level(LOGLEVEL_DEBUG, "Disabling PS/2 mouse...\n");

  // 1. 禁用第二端口
  ps2_write_command(PS2_CMD_DISABLE_MOUSE);
  io_wait();

  // 2. 读取配置
  ps2_write_command(PS2_CMD_READ_CONFIG);
  uint8_t config = ps2_read_data();

  // 3. 清除第二端口中断位
  config &= ~0x20; // Disable second port interrupt
  config &= ~0x40; // Disable second port translation

  // 4. 写回配置
  ps2_write_command(PS2_CMD_WRITE_CONFIG);
  ps2_write_data(config);
  io_wait();

  // 5. 发送禁用命令到鼠标
  ps2_write_command(0xD4); // Write to second port
  ps2_write_data(0xF5);    // Disable mouse
  ps2_read_data();         // 读取 ACK

  printk_level(LOGLEVEL_DEBUG, "PS/2 mouse disabled\n");
}

// 确保 PS/2 控制器启用 Set 2 → Set 1 转换
void ps2_enable_translation(void) {
  // 1. 读取配置
  printk_level(LOGLEVEL_DEBUG, "Enabling PS/2 Keyboard Set Translation...\n");
  ps2_write_command(PS2_CMD_READ_CONFIG);
  uint8_t config = ps2_read_data();

  // 2. 设置 bit 6 (Translation)
  config |= 0x40;

  // 3. 写回配置
  ps2_write_command(PS2_CMD_WRITE_CONFIG);
  ps2_write_data(config);
  io_wait();
  printk_level(LOGLEVEL_DEBUG, "PS/2 Keyboard Set Translation Enabled\n");
}

// 初始化 PS/2（只保留键盘）
int ps2_init(void) {
  printk_level(LOGLEVEL_DEBUG, "Initializing PS/2 controller...\n");

  // 1. 禁用键盘
  ps2_write_command(PS2_CMD_DISABLE_KB);
  io_wait();

  // 2. 禁用鼠标
  ps2_disable_mouse();

  // 3. 清空缓冲区
  while (inb(PS2_STATUS_PORT) & PS2_STATUS_OUTPUT_FULL) {
    inb(PS2_DATA_PORT);
    io_wait();
  }

  // 4. 启用键盘
  ps2_write_command(PS2_CMD_ENABLE_KB);
  io_wait();

  // 5. 重置键盘
  printk_level(LOGLEVEL_DEBUG, "Resetting keyboard...\n");
  ps2_write_data(0xFF); // Reset
  ps2_read_data();      // ACK
  ps2_read_data();      // BAT (0xAA)
  printk_level(LOGLEVEL_DEBUG, "Keyboard reset OK\n");

  ps2_enable_translation();

  // 6. 启用扫描
  ps2_write_data(0xF4); // Enable scanning
  ps2_read_data();      // ACK

  printk_level(LOGLEVEL_DEBUG, "PS/2 keyboard ready\n");
  return 0;
}

// ============ 键盘中断环形缓冲（IRQ1 生产，shell/轮询消费） ============
#define PS2_BUFFER_SIZE 128
static volatile uint8_t ps2_keybuf[PS2_BUFFER_SIZE];
static volatile unsigned int ps2_head = 0;
static volatile unsigned int ps2_tail = 0;

// 由 irq_dispatch(IRQ1) 在中断上下文调用
void ps2_irq_put_scancode(uint8_t scancode) {
  unsigned int next = (ps2_head + 1) % PS2_BUFFER_SIZE;
  if (next == ps2_tail) {
    return; // 缓冲区满：丢弃，不阻塞中断上下文
  }
  ps2_keybuf[ps2_head] = scancode;
  ps2_head = next;
}

static int ps2_buffer_has_key(void) {
  return ps2_head != ps2_tail;
}

static uint8_t ps2_buffer_read(void) {
  if (ps2_head == ps2_tail) {
    return 0;
  }
  uint8_t scancode = ps2_keybuf[ps2_tail];
  ps2_tail = (ps2_tail + 1) % PS2_BUFFER_SIZE;
  return scancode;
}

// 使能控制器第一端口中断（config bit0），IRQ1 才会送到 PIC
void ps2_enable_keyboard_irq(void) {
  ps2_write_command(PS2_CMD_READ_CONFIG);
  uint8_t config = ps2_read_data();
  config |= 0x01;  // First port interrupt enable
  config &= ~0x10; // 确保第一端口时钟未被禁止
  ps2_write_command(PS2_CMD_WRITE_CONFIG);
  ps2_write_data(config);
  io_wait();
  printk_level(LOGLEVEL_DEBUG, "PS/2 keyboard IRQ enabled\n");
}

// 读键优先取中断缓冲；无中断（或缓冲已空）时退回原来的端口轮询兜底
uint8_t ps2_poll_read(void) {
  if (ps2_buffer_has_key()) {
    return ps2_buffer_read();
  }
  if (!(inb(PS2_STATUS_PORT) & PS2_STATUS_OUTPUT_FULL)) {
    return 0;
  }
  return inb(PS2_DATA_PORT);
}

int ps2_poll_has_key(void) {
  if (ps2_buffer_has_key()) {
    return 1;
  }
  return (inb(PS2_STATUS_PORT) & PS2_STATUS_OUTPUT_FULL);
}

static char keymap_normal[128] = {
    0,    0,   '1', '2', '3',  '4', '5', '6', '7',  '8', /* 9 */
    '9',  '0', '-', '=', '\b',                           /* Backspace */
    '\t',                                                /* Tab */
    'q',  'w', 'e', 'r',                                 /* 19 */
    't',  'y', 'u', 'i', 'o',  'p', '[', ']', '\n',      /* Enter key */
    0,                                                   /* 29 - Control */
    'a',  's', 'd', 'f', 'g',  'h', 'j', 'k', 'l',  ';', /* 39 */
    '\'', '`', 0,                                        /* Left shift */
    '\\', 'z', 'x', 'c', 'v',  'b', 'n',                 /* 49 */
    'm',  ',', '.', '/', 0,                              /* Right shift */
    '*',  0,                                             /* Alt */
    ' ',                                                 /* Space bar */
    0,                                                   /* Caps lock */
    0,                                                   /* 59 - F1 key ... > */
    0,    0,   0,   0,   0,    0,   0,   0,   0,         /* < ... F10 */
    0,                                                   /* 69 - Num lock*/
    0,                                                   /* Scroll Lock */
    0,                                                   /* Home key */
    0,                                                   /* Up Arrow */
    0,                                                   /* Page Up */
    '-',  0,                                             /* Left Arrow */
    0,    0,                                             /* Right Arrow */
    '+',  0,                                             /* 79 - End key*/
    0,                                                   /* Down Arrow */
    0,                                                   /* Page Down */
    0,                                                   /* Insert Key */
    0,                                                   /* Delete Key */
    0,    0,   0,   0,                                   /* F11 Key */
    0,                                                   /* F12 Key */
    0,                                                   /* All other keys are undefined */
};


static char keymap_shift[128] = {
    0,    0,   '!', '@', '#',  '$', '%', '^', '&',  '*', /* 9 */
    '(',  ')', '_', '+', '\b',                           /* Backspace */
    '\t',                                                /* Tab */
    'Q',  'W', 'E', 'R',                                 /* 19 */
    'T',  'Y', 'U', 'I', 'O',  'P', '{', '}', '\n',      /* Enter key */
    0,                                                   /* 29 - Control */
    'A',  'S', 'D', 'F', 'G',  'H', 'J', 'K', 'L',  ':', /* 39 */
    '"',  '~', 0,                                        /* Left shift */
    '|',  'Z', 'X', 'C', 'V',  'B', 'N',                 /* 49 */
    'M',  '<', '>', '?', 0,                              /* Right shift */
    '*',  0,                                             /* Alt */
    ' ',                                                 /* Space bar */
    0,                                                   /* Caps lock */
    0,                                                   /* 59 - F1 key ... > */
    0,    0,   0,   0,   0,    0,   0,   0,   0,         /* < ... F10 */
    0,                                                   /* 69 - Num lock*/
    0,                                                   /* Scroll Lock */
    0,                                                   /* Home key */
    0,                                                   /* Up Arrow */
    0,                                                   /* Page Up */
    '-',  0,                                             /* Left Arrow */
    0,    0,                                             /* Right Arrow */
    '+',  0,                                             /* 79 - End key*/
    0,                                                   /* Down Arrow */
    0,                                                   /* Page Down */
    0,                                                   /* Insert Key */
    0,                                                   /* Delete Key */
    0,    0,   0,   0,                                   /* F11 Key */
    0,                                                   /* F12 Key */
    0,                                                   /* All other keys are undefined */
};

// 键盘状态
static struct {
  int shift_pressed;  // Shift 键按下
  int caps_lock_on;   // Caps Lock 状态
  int num_lock_on;    // Num Lock 状态
  int scroll_lock_on; // Scroll Lock 状态
  int alt_pressed;    // Alt 键按下
  int ctrl_pressed;   // Ctrl 键按下
  int extended;       // 扩展键 (0xE0)
} kb_state = {0};

// 特殊键处理
static void handle_special_key(uint8_t scancode) {
  switch (scancode) {
  case 0x2A:
  case 0x36: // Left/Right Shift
    kb_state.shift_pressed = 1;
    break;
  case 0xAA:
  case 0xB6: // Left/Right Shift release
    kb_state.shift_pressed = 0;
    break;
  case 0x1D: // Left Ctrl
    kb_state.ctrl_pressed = 1;
    break;
  case 0x9D: // Left Ctrl release
    kb_state.ctrl_pressed = 0;
    break;
  case 0x38: // Left Alt
    kb_state.alt_pressed = 1;
    break;
  case 0xB8: // Left Alt release
    kb_state.alt_pressed = 0;
    break;
  case 0x3A: // Caps Lock
    kb_state.caps_lock_on = !kb_state.caps_lock_on;
    break;
  case 0x45: // Num Lock
    kb_state.num_lock_on = !kb_state.num_lock_on;
    break;
  case 0x46: // Scroll Lock
    kb_state.scroll_lock_on = !kb_state.scroll_lock_on;
    break;
  case 0xE0: // Extended key prefix
    kb_state.extended = 1;
    break;
  default:
    kb_state.extended = 0;
    break;
  }
}
static int is_letter(uint8_t scancode);
// 扫描码转 ASCII
char ps2_scancode_to_ascii(uint8_t scancode) {
  // 释放键 (0x80 位)
  if (scancode & 0x80) {
    handle_special_key(scancode);
    return 0;
  }

  // 处理扩展键
  if (kb_state.extended) {
    kb_state.extended = 0;
    // 扩展键处理（方向键、Home、End 等）
    return 0;
  }

  // 处理特殊键
  handle_special_key(scancode);

  // 获取字符
  const char *map = (kb_state.shift_pressed || (kb_state.caps_lock_on && is_letter(scancode)))
                        ? keymap_shift
                        : keymap_normal;

  char c = map[scancode];

  // Caps Lock 反转字母大小写
  if (kb_state.caps_lock_on && c >= 'a' && c <= 'z') {
    c -= 32; // 小写转大写
  }

  return c;
}

// 检查是否字母
static int is_letter(uint8_t scancode) {
  return (scancode >= 0x10 && scancode <= 0x1A) || // q-p
         (scancode >= 0x1E && scancode <= 0x26) || // a-l
         (scancode >= 0x2C && scancode <= 0x32);   // z-m
}