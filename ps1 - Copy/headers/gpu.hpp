#ifndef GPU_HPP
#define GPU_HPP

#include <cstdint>
#include <vector>

using u8  = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;

struct Color {
    u8 r;
    u8 g;
    u8 b;
    u8 a;
};

enum GPUMODE{
    command,
    transfer
};

enum GPUcmd{
    wait,
    take
};

struct Vramcopy{
    u16 vram_x;
    u16 vram_y;
    u16 width;
    u16 height;
    u16 current_row;
    u16 current_col;
};

class Gpu {
public:
    Gpu();
    Vramcopy vramcopy;
    void gp0_write(u32 word);
    u32 gp0_read();
    void render_vram(std::vector<Color>& output_frame_buffer);
    void draw_1x1_rectangle(u32 cmd , u32 xy);

    inline uint16_t get_vram_pixel(uint16_t x, uint16_t y) const {
        if (x >= 1024 || y >= 512) return 0;
        size_t addr = 2 * (y * 1024 + x);
        return vram[addr] | (vram[addr + 1] << 8);
    }

    inline void put_vram_pixel(uint16_t x, uint16_t y, uint16_t color) {
        if (x >= 1024 || y >= 512) return;
        size_t addr = 2 * (y * 1024 + x);
        vram[addr]     = color & 0xFF;
        vram[addr + 1] = (color >> 8) & 0xFF;
    }


    void draw_line(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color);
    void draw_polygon(uint32_t* params, uint8_t cmd) ;
    uint16_t pack_bgr555(uint8_t r, uint8_t g, uint8_t b) {
        return (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10);
    }

private:
    std::vector<u8> vram;
    GPUMODE mode;
    GPUcmd cmdMode;
    u32 gp0_parameters[16];
    int idx;
    int expected_params;
};

#endif // GPU_HPP
