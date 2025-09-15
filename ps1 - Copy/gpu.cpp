#include "headers/gpu.hpp"
#include <cstring>
#include <iostream>
#include <cmath>
#include <thread>
#include <chrono>
#include <string.h>
#include <algorithm> 

static size_t get_gp0_command_length(uint8_t cmd) {
    static const uint8_t CommandSizeTable[256] = {
        //0  1   2   3   4   5   6   7   8   9   A   B   C   D   E   F
         1,  1,  3,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1, //0
         1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1, //1
         4,  4,  4,  4,  7,  7,  7,  7,  5,  5,  5,  5,  9,  9,  9,  9, //2
         6,  6,  6,  6,  9,  9,  9,  9,  8,  8,  8,  8, 12, 12, 12, 12, //3
         3,  3,  3,  3,  3,  3,  3,  3, 16, 16, 16, 16, 16, 16, 16, 16, //4
         4,  4,  4,  4,  4,  4,  4,  4, 16, 16, 16, 16, 16, 16, 16, 16, //5
         3,  3,  3,  1,  4,  4,  4,  4,  2,  1,  2,  1,  3,  3,  3,  3, //6
         2,  1,  2,  1,  3,  3,  3,  3,  2,  1,  2,  2,  3,  3,  3,  3, //7
         4,  4,  4,  4,  4,  4,  4,  4,  4,  4,  4,  4,  4,  4,  4,  4, //8
         4,  4,  4,  4,  4,  4,  4,  4,  4,  4,  4,  4,  4,  4,  4,  4, //9
         3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3, //A
         3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3, //B
         3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3, //C
         3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3, //D
         1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1, //E
         1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1  //F
    };
    return CommandSizeTable[cmd];
}


Gpu::Gpu()
    : vram(1024 * 512 * 2, 0),
      idx(0),
      expected_params(0),
      mode(GPUMODE::command),
      cmdMode(GPUcmd::take)
{
    memset(gp0_parameters, 0, sizeof(gp0_parameters));
}


void Gpu::gp0_write(uint32_t word) {
    if (mode == GPUMODE::command) {

        if (idx == 0) {
            uint8_t cmd = (word >> 24) & 0xFF;
            expected_params = get_gp0_command_length(cmd);
            //printf("GP0: %x \n",cmd);
            if (expected_params == 0) expected_params = 1;
        }

        gp0_parameters[idx++] = word;
        if (idx < expected_params) {
            return;
        }
        uint8_t cmd = (gp0_parameters[0] >> 24) & 0xFF;

        switch (cmd) {
            case 0x01: 
                memset(gp0_parameters, 0, sizeof(gp0_parameters));
                break;

            default:
                if (cmd >= 0xA0 && cmd <= 0xBF) {
                    uint16_t vram_x = gp0_parameters[1] & 0x3FF;
                    uint16_t vram_y = (gp0_parameters[1] >> 16) & 0x1FF;
                    uint16_t width  = gp0_parameters[2] & 0x3FF;
                    uint16_t height = (gp0_parameters[2] >> 16) & 0x1FF;
                    if (width == 0) width = 1024;
                    if (height == 0) height = 512;

                    vramcopy.vram_x = vram_x;
                    vramcopy.vram_y = vram_y;
                    vramcopy.width  = width;
                    vramcopy.height = height;
                    vramcopy.current_col = 0;
                    vramcopy.current_row = 0;
                    printf("x,y (%d, %d)",vram_x,vram_y);
                    printf("w,h (%d, %d)",height,width);

                    mode = GPUMODE::transfer;
                    
                }
                break;
        }

        if (mode == GPUMODE::command) {
            idx = 0;
            expected_params = 0;
            memset(gp0_parameters, 0, sizeof(gp0_parameters));
        }

    } else if (mode == GPUMODE::transfer) {
        for (int i = 0; i < 2; ++i) {
            uint16_t halfword = (word >> (16 * i)) & 0xFFFF;
            size_t vram_row = (vramcopy.vram_y + vramcopy.current_row) & 0x1FF;
            size_t vram_col = (vramcopy.vram_x + vramcopy.current_col) & 0x3FF;
            put_vram_pixel((uint16_t)vram_col, (uint16_t)vram_row, halfword);
            vramcopy.current_col++;
            if (vramcopy.current_col == vramcopy.width) {
                vramcopy.current_col = 0;
                vramcopy.current_row++;
                if (vramcopy.current_row == vramcopy.height) {
                    mode = GPUMODE::command;
                    vramcopy = {0,0,0,0,0,0};
                    idx = 0;
                    expected_params = 0;
                    memset(gp0_parameters, 0, sizeof(gp0_parameters));
                    return;
                }
            }
        }
    }
}



struct Vertex {
    int x, y;
};
void sort_polygon_vertices(Vertex* verts, int num_vertices) {
    float cx = 0.0f, cy = 0.0f;
    for (int i = 0; i < num_vertices; ++i) {
        cx += verts[i].x; cy += verts[i].y;
    }
    cx /= num_vertices; cy /= num_vertices;

    std::sort(verts, verts + num_vertices, [cx, cy](const Vertex& a, const Vertex& b) {
        float aa = atan2(a.y - cy, a.x - cx);
        float bb = atan2(b.y - cy, b.x - cx);
        return aa < bb;
    });
}

void Gpu::draw_polygon(uint32_t* params, uint8_t cmd) {
    int num_vertices = 4;

    uint32_t color_word = params[0];
    uint8_t r8 = (color_word & 0xFF);
    uint8_t g8 = ((color_word >> 8) & 0xFF);
    uint8_t b8 = ((color_word >> 16) & 0xFF);
    uint16_t pixel = pack_bgr555(r8, g8, b8);

    Vertex verts[4];
    for (int i = 0; i < num_vertices; ++i) {
        uint32_t word = params[i + 1];
        verts[i].x = (int)(word & 0x3FF);
        verts[i].y = (int)((word >> 16) & 0x1FF);
    }

    sort_polygon_vertices(verts, num_vertices);

    for (int i = 0; i < num_vertices; ++i) {
        int j = (i + 1) % num_vertices;
        draw_line((uint16_t)verts[i].x,(uint16_t)verts[i].y,
                  (uint16_t)verts[j].x,(uint16_t)verts[j].y, pixel);
    }

    int min_y = verts[0].y, max_y = verts[0].y;
    for (int i = 1; i < num_vertices; i++) {
        if (verts[i].y < min_y) min_y = verts[i].y;
        if (verts[i].y > max_y) max_y = verts[i].y;
    }

    for (int y = min_y; y <= max_y; y++) {
        int x_intersects[8];
        int count = 0;

        for (int i = 0; i < num_vertices; i++) {
            int j = (i + 1) % num_vertices;
            int x0 = verts[i].x, y0 = verts[i].y;
            int x1 = verts[j].x, y1 = verts[j].y;

            if (y0 == y1) continue;
            if (y >= std::min(y0, y1) && y < std::max(y0, y1)) {
                float t = (float)(y - y0) / (float)(y1 - y0);
                int x = (int)(x0 + t * (x1 - x0));
                if (count < 8) x_intersects[count++] = x;
            }
        }

        std::sort(x_intersects, x_intersects + count);
        for (int k = 0; k + 1 < count; k += 2) {
            int x0 = x_intersects[k];
            int x1 = x_intersects[k + 1];
            if (x0 > x1) std::swap(x0, x1);

            for (int x = x0; x <= x1; x++) {
                if (x >= 0 && x < 1024 && y >= 0 && y < 512) {
                    size_t addr = 2 * (1024 * y + x);
                    vram[addr]     = pixel & 0xFF;
                    vram[addr + 1] = (pixel >> 8) & 0xFF;
                }
            }
        }
    }
}

void Gpu::draw_line(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color) {
    int dx = abs((int)x1 - (int)x0);
    int dy = abs((int)y1 - (int)y0);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx - dy;

    uint8_t lsb = color & 0xFF;
    uint8_t msb = (color >> 8) & 0xFF;

    while (true) {
        if (x0 < 1024 && y0 < 512) {
            size_t addr = 2 * (1024 * y0 + x0);
            vram[addr] = lsb;
            vram[addr + 1] = msb;
        }
        if (x0 == x1 && y0 == y1) break;

        int e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx)  { err += dx; y0 += sy; }
    }
}
uint32_t Gpu::gp0_read() {
    return 0;
}

void Gpu::draw_1x1_rectangle(u32 cmd, u32 xy){
    u8 r = (cmd & 0xFF) >> 3;
    u8 b = ((cmd >> 8) & 0xFF) >> 3;
    u8 g  = ((cmd >> 16) & 0xFF) >> 3;
    u16 pixel = (r | b << 5 | g << 10);
    int x = xy & 0x3ff;
    int y = (xy >> 16) & 0x1ff;
    size_t addr = 2 * (1024 * y + x);
    vram[addr] = pixel & 0xff;
    vram[addr+1] = (pixel >> 8) & 0xff;
};

void Gpu::render_vram(std::vector<Color>& output_frame_buffer) {
    if (output_frame_buffer.size() != 1024 * 512) {
        output_frame_buffer.resize(1024 * 512);
    }

    auto convert_5bit_to_8bit = [](uint16_t color) -> uint8_t {
        return static_cast<uint8_t>(std::round(color * 255.0 / 31.0));
    };

    for (uint16_t y = 0; y < 512; ++y) {
        for (uint16_t x = 0; x < 1024; ++x) {
            size_t vram_addr = 2 * (1024 * y + x);
            uint16_t pixel = vram[vram_addr] | (vram[vram_addr + 1] << 8);

            uint8_t r = convert_5bit_to_8bit(pixel & 0x1F);
            uint8_t g = convert_5bit_to_8bit((pixel >> 5) & 0x1F);
            uint8_t b = convert_5bit_to_8bit((pixel >> 10) & 0x1F);

            output_frame_buffer[1024 * y + x] = { 255,b,g,r };
        }
    }
}
