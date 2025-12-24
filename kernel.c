/* kernel.c - Kernel with serial output and VGA graphics */

#include <stdint.h>

#define PORT 0x3f8 /* COM1 */
#define VGA_WIDTH 320
#define VGA_HEIGHT 200
#define VGA_MEMORY 0xA0000

static inline void
outb(unsigned short port, unsigned char val)
{
  asm volatile("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline unsigned char
inb(unsigned short port)
{
  unsigned char ret;
  asm volatile("inb %1, %0" : "=a"(ret) : "Nd"(port));
  return ret;
}

static inline void
io_wait(void)
{
  outb(0x80, 0);
}

/* Serial port functions */
void
init_serial()
{
  outb(PORT + 1, 0x00);
  outb(PORT + 3, 0x80);
  outb(PORT + 0, 0x03);
  outb(PORT + 1, 0x00);
  outb(PORT + 3, 0x03);
  outb(PORT + 2, 0xC7);
  outb(PORT + 4, 0x0B);
}

int
is_transmit_empty()
{
  return inb(PORT + 5) & 0x20;
}

void
write_serial(char c)
{
  while (is_transmit_empty() == 0)
    ;
  outb(PORT, c);
}

void
write_string(const char* str)
{
  for (int i = 0; str[i] != '\0'; i++) {
    write_serial(str[i]);
  }
}

/* VGA text mode functions (fallback) */
void
write_vga_text(const char* str, int x, int y, unsigned char color)
{
  unsigned short* vga_text = (unsigned short*)0xB8000;
  int pos = y * 80 + x;
  for (int i = 0; str[i] != '\0'; i++) {
    vga_text[pos + i] = (color << 8) | str[i];
  }
}

// VGA register ports
#define VGA_AC_INDEX 0x3C0
#define VGA_AC_WRITE 0x3C0
#define VGA_AC_READ 0x3C1
#define VGA_MISC_WRITE 0x3C2
#define VGA_SEQ_INDEX 0x3C4
#define VGA_SEQ_DATA 0x3C5
#define VGA_GC_INDEX 0x3CE
#define VGA_GC_DATA 0x3CF
#define VGA_CRTC_INDEX 0x3D4
#define VGA_CRTC_DATA 0x3D5
#define VGA_INSTAT_READ 0x3DA

// Write to VGA registers
void
write_regs(uint8_t* regs)
{
  unsigned i;

  // Miscellaneous register
  outb(VGA_MISC_WRITE, *regs++);

  // Sequencer registers
  for (i = 0; i < 5; i++) {
    outb(VGA_SEQ_INDEX, i);
    outb(VGA_SEQ_DATA, *regs++);
  }

  // Unlock CRTC registers
  outb(VGA_CRTC_INDEX, 0x03);
  outb(VGA_CRTC_DATA, inb(VGA_CRTC_DATA) | 0x80);
  outb(VGA_CRTC_INDEX, 0x11);
  outb(VGA_CRTC_DATA, inb(VGA_CRTC_DATA) & ~0x80);

  // CRTC registers
  for (i = 0; i < 25; i++) {
    outb(VGA_CRTC_INDEX, i);
    outb(VGA_CRTC_DATA, *regs++);
  }

  // Graphics Controller registers
  for (i = 0; i < 9; i++) {
    outb(VGA_GC_INDEX, i);
    outb(VGA_GC_DATA, *regs++);
  }

  // Attribute Controller registers
  for (i = 0; i < 21; i++) {
    (void)inb(VGA_INSTAT_READ);
    outb(VGA_AC_INDEX, i);
    outb(VGA_AC_WRITE, *regs++);
  }

  // Lock palette and enable display
  (void)inb(VGA_INSTAT_READ);
  outb(VGA_AC_INDEX, 0x20);
}

uint8_t mode13h_regs[61] = {
  // MISC
  0x63,
  // SEQ
  0x03,
  0x01,
  0x0F,
  0x00,
  0x0E,
  // CRTC
  0x5F,
  0x4F,
  0x50,
  0x82,
  0x54,
  0x80,
  0xBF,
  0x1F,
  0x00,
  0x41,
  0x00,
  0x00,
  0x00,
  0x00,
  0x00,
  0x00,
  0x9C,
  0x0E,
  0x8F,
  0x28,
  0x40,
  0x96,
  0xB9,
  0xA3,
  0xFF,
  // GC
  0x00,
  0x00,
  0x00,
  0x00,
  0x00,
  0x40,
  0x05,
  0x0F,
  0xFF,
  // AC
  0x00,
  0x01,
  0x02,
  0x03,
  0x04,
  0x05,
  0x06,
  0x07,
  0x08,
  0x09,
  0x0A,
  0x0B,
  0x0C,
  0x0D,
  0x0E,
  0x0F,
  0x41,
  0x00,
  0x0F,
  0x00,
  0x00
};

// Main function to set VGA mode 13h
void
set_vga_mode13h(void)
{
  write_regs(mode13h_regs);
}

void
set_pixel(int x, int y, unsigned char color)
{
  if (x >= 0 && x < VGA_WIDTH && y >= 0 && y < VGA_HEIGHT) {
    unsigned char* vga = (unsigned char*)VGA_MEMORY;
    vga[y * VGA_WIDTH + x] = color;
  }
}

void
draw_rect(int x, int y, int width, int height, unsigned char color)
{
  for (int dy = 0; dy < height; dy++) {
    for (int dx = 0; dx < width; dx++) {
      set_pixel(x + dx, y + dy, color);
    }
  }
}

void
draw_line(int x0, int y0, int x1, int y1, unsigned char color)
{
  int dx = x1 - x0;
  int dy = y1 - y0;

  if (dx < 0)
    dx = -dx;
  if (dy < 0)
    dy = -dy;

  int sx = x0 < x1 ? 1 : -1;
  int sy = y0 < y1 ? 1 : -1;
  int err = dx - dy;

  while (1) {
    set_pixel(x0, y0, color);

    if (x0 == x1 && y0 == y1)
      break;

    int e2 = 2 * err;
    if (e2 > -dy) {
      err -= dy;
      x0 += sx;
    }
    if (e2 < dx) {
      err += dx;
      y0 += sy;
    }
  }
}

void
draw_circle(int cx, int cy, int radius, unsigned char color)
{
  int x = radius;
  int y = 0;
  int err = 0;

  while (x >= y) {
    set_pixel(cx + x, cy + y, color);
    set_pixel(cx + y, cy + x, color);
    set_pixel(cx - y, cy + x, color);
    set_pixel(cx - x, cy + y, color);
    set_pixel(cx - x, cy - y, color);
    set_pixel(cx - y, cy - x, color);
    set_pixel(cx + y, cy - x, color);
    set_pixel(cx + x, cy - y, color);

    y += 1;
    err += 1 + 2 * y;
    if (2 * (err - x) + 1 > 0) {
      x -= 1;
      err += 1 - 2 * x;
    }
  }
}

void
clear_screen(unsigned char color)
{
  unsigned char* vga = (unsigned char*)VGA_MEMORY;
  for (int i = 0; i < VGA_WIDTH * VGA_HEIGHT; i++) {
    vga[i] = color;
  }
}

void
kernel_main(void)
{
  init_serial();
  write_string("Hello World - Initializing VGA graphics...\n");

  /* Initialize VGA mode 13h */
  set_vga_mode13h();
  write_string("init success!\n");

  /* Clear screen to black */
  clear_screen(0);
  write_string("cleared screen\n");

  /* Draw some colorful graphics */
  draw_rect(10, 10, 50, 30, 12); /* Red rectangle */
  draw_rect(70, 10, 50, 30, 10); /* Green rectangle */
  draw_rect(130, 10, 50, 30, 9); /* Blue rectangle */

  draw_line(10, 60, 100, 120, 15); /* White line */
  draw_line(100, 60, 10, 120, 14); /* Yellow line */

  draw_circle(240, 100, 40, 13); /* Magenta circle */
  draw_circle(240, 100, 30, 11); /* Cyan circle */
  draw_circle(240, 100, 20, 14); /* Yellow circle */

  write_string("some graphics were drawn\n");

  /* Infinite loop */
  while (1) {
    asm volatile("hlt");
  }
}
