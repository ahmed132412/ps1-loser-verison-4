#include <cstdint>
#include "headers/dma.hpp"
#include "headers/memory.hpp"

using u8  = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;

// ===== Constants
constexpr u32 RAM_START       = 0x00000000;
constexpr u32 RAM_END         = 0x001FFFFC;       
constexpr u32 DMA_END_MARKER  = 0x00FFFFFF;       
constexpr u32 MAX_CHANNELS    = 7;

// ===== DMA member functions
void DMA::set_control(u32 val) {
    control = val;
}



void DMA::run_channel(u32 channel, Memory* mem) {
    if (channel >= MAX_CHANNELS) return;

    auto& ch = channels[channel];

    if (!ch.enable) return;

    if (channel == 6) {
    u32 addr = ch.base & 0x1FFFFC;       
    u32 words = ch.block_control & 0xFFFF;
    if (words == 0) words = 0x10000;

    for (u32 i = 0; i < words; i++) {
        u32 link;
        if (i == words - 1) {
            link = 0xFFFFFF;               
        } else {
            link = (addr - 4) & 0x1FFFFC;  
        }
        mem->write_u32(addr, link);
        addr -= 4;
    }

    ch.enable  = false;
    ch.trigger = false;
    return;
}

    if (channel == 2) {
        if (ch.sync != Sync::LinkedList) {
            ch.enable  = false;
            ch.trigger = false;
            return;
        }
        u32 current_addr = ch.base & 0x1FFFFC;
        while (true) {
            u32 header = mem->read_u32(current_addr);
            u32 count = header >> 24;
            for (int i = 0 ; i < count; i++){
                uint32_t data = mem->read_u32(current_addr + 4 * (i + 1));
                mem->gpu.gp0_write(data);
            }
            int next_address = header & 0xFFFFFF;
            if ((next_address & (1 << 23)) != 0){
                break;
            }
            current_addr = next_address;
        }
        ch.enable  = false;
        ch.trigger = false;
        return;
    }
}
