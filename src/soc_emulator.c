#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define FLAG_C (1 << 0)
#define FLAG_Z (1 << 1)
#define FLAG_I (1 << 2)
#define FLAG_D (1 << 3)
#define FLAG_B (1 << 4)
#define FLAG_U (1 << 5)
#define FLAG_V (1 << 6)
#define FLAG_N (1 << 7)

typedef struct {
    uint8_t a;
    uint8_t x;
    uint8_t y;
    uint16_t pc;
    uint8_t s;
    uint8_t p;
    uint8_t index;
} CPU;

typedef struct {
    CPU cpus[5];
    uint8_t global_shared_ram[16384];  // 0x8000 - 0xBFFF
    uint8_t vram[8192];                // 0xC000 - 0xDFFF
    uint8_t spacetime_buffer[256];     // 0xE000 - 0xE0FF
    uint8_t private_ram[5][2048];      // 0x0000 - 0x07FF
    uint8_t private_code[5][2048];     // 0x0800 - 0x0FFF
    uint8_t simulation_ram[16384];     // 0x1000 - 0x4FFF
    uint8_t matrix_double_buffer[8192]; // 0x5000 - 0x6FFF
    uint8_t page_select[5];
} SoC;

// Memory mapping
uint8_t read_mem(SoC* soc, int core_idx, uint16_t addr) {
    if (addr <= 0x07FF) {
        if (addr == 0x07FF) {
            return soc->page_select[core_idx];
        }
        if (addr <= 0x00FF) {
            uint16_t mapped_addr = (soc->page_select[core_idx] * 256) + addr;
            return soc->private_ram[core_idx][mapped_addr];
        }
        return soc->private_ram[core_idx][addr];
    } else if (addr >= 0x0800 && addr <= 0x0FFF) {
        return soc->private_code[core_idx][addr - 0x0800];
    } else if (addr >= 0x1000 && addr <= 0x4FFF) {
        return soc->simulation_ram[addr - 0x1000];
    } else if (addr >= 0x5000 && addr <= 0x6FFF) {
        return soc->matrix_double_buffer[addr - 0x5000];
    } else if (addr >= 0x8000 && addr <= 0xBFFF) {
        return soc->global_shared_ram[addr - 0x8000];
    } else if (addr >= 0xC000 && addr <= 0xDFFF) {
        return soc->vram[addr - 0xC000];
    } else if (addr >= 0xE000 && addr <= 0xE0FF) {
        return soc->spacetime_buffer[addr - 0xE000];
    }
    return 0;
}

void write_mem(SoC* soc, int core_idx, uint16_t addr, uint8_t val) {
    if (addr <= 0x07FF) {
        if (addr == 0x07FF) {
            soc->page_select[core_idx] = val & 0x07;
            return;
        }
        if (addr <= 0x00FF) {
            uint16_t mapped_addr = (soc->page_select[core_idx] * 256) + addr;
            soc->private_ram[core_idx][mapped_addr] = val;
            return;
        }
        soc->private_ram[core_idx][addr] = val;
    } else if (addr >= 0x0800 && addr <= 0x0FFF) {
        soc->private_code[core_idx][addr - 0x0800] = val;
    } else if (addr >= 0x1000 && addr <= 0x4FFF) {
        soc->simulation_ram[addr - 0x1000] = val;
    } else if (addr >= 0x5000 && addr <= 0x6FFF) {
        soc->matrix_double_buffer[addr - 0x5000] = val;
    } else if (addr >= 0x8000 && addr <= 0xBFFF) {
        soc->global_shared_ram[addr - 0x8000] = val;
    } else if (addr >= 0xC000 && addr <= 0xDFFF) {
        soc->vram[addr - 0xC000] = val;
    } else if (addr >= 0xE000 && addr <= 0xE0FF) {
        soc->spacetime_buffer[addr - 0xE000] = val;
    }
}

void set_flag(CPU* cpu, uint8_t flag, int cond) {
    if (cond) {
        cpu->p |= flag;
    } else {
        cpu->p &= ~flag;
    }
}

int get_flag(CPU* cpu, uint8_t flag) {
    return (cpu->p & flag) != 0;
}

void set_zn(CPU* cpu, uint8_t val) {
    set_flag(cpu, FLAG_Z, val == 0);
    set_flag(cpu, FLAG_N, val & 0x80);
}

void op_adc(CPU* cpu, SoC* soc, uint8_t val) {
    int carry = get_flag(cpu, FLAG_C);
    int sum = cpu->a + val + carry;
    set_flag(cpu, FLAG_C, sum > 0xFF);
    set_flag(cpu, FLAG_V, (~(cpu->a ^ val) & (cpu->a ^ sum) & 0x80) != 0);
    cpu->a = sum & 0xFF;
    set_zn(cpu, cpu->a);
}

void op_sbc(CPU* cpu, SoC* soc, uint8_t val) {
    op_adc(cpu, soc, ~val);
}

uint16_t get_addr(SoC* soc, int core, CPU* cpu, int mode) {
    uint16_t addr = 0;
    uint8_t low, high;
    switch (mode) {
        case 0: // Zero Page
            addr = read_mem(soc, core, cpu->pc++);
            break;
        case 1: // Zero Page, X
            addr = (read_mem(soc, core, cpu->pc++) + cpu->x) & 0xFF;
            break;
        case 2: // Zero Page, Y
            addr = (read_mem(soc, core, cpu->pc++) + cpu->y) & 0xFF;
            break;
        case 3: // Absolute
            low = read_mem(soc, core, cpu->pc++);
            high = read_mem(soc, core, cpu->pc++);
            addr = low | (high << 8);
            break;
        case 4: // Absolute, X
            low = read_mem(soc, core, cpu->pc++);
            high = read_mem(soc, core, cpu->pc++);
            addr = (low | (high << 8)) + cpu->x;
            break;
        case 5: // Absolute, Y
            low = read_mem(soc, core, cpu->pc++);
            high = read_mem(soc, core, cpu->pc++);
            addr = (low | (high << 8)) + cpu->y;
            break;
        case 6: // Indirect
            low = read_mem(soc, core, cpu->pc++);
            high = read_mem(soc, core, cpu->pc++);
            uint16_t ind = low | (high << 8);
            if ((ind & 0xFF) == 0xFF) {
                addr = read_mem(soc, core, ind) | (read_mem(soc, core, ind & 0xFF00) << 8);
            } else {
                addr = read_mem(soc, core, ind) | (read_mem(soc, core, ind + 1) << 8);
            }
            break;
        case 7: // Indirect, Y
            {
                uint8_t zp = read_mem(soc, core, cpu->pc++);
                low = read_mem(soc, core, zp);
                high = read_mem(soc, core, (zp + 1) & 0xFF);
                addr = (low | (high << 8)) + cpu->y;
            }
            break;
    }
    return addr;
}

void branch(CPU* cpu, SoC* soc, int core, int cond) {
    int8_t offset = (int8_t)read_mem(soc, core, cpu->pc++);
    if (cond) {
        cpu->pc += offset;
    }
}

void step_cpu(SoC* soc, int core) {
    CPU* cpu = &soc->cpus[core];
    uint8_t opcode = read_mem(soc, core, cpu->pc++);
    uint16_t addr;
    uint8_t val;
    uint8_t low, high;
    
    switch (opcode) {
        // LDA
        case 0xA9: // LDA Immediate
            cpu->a = read_mem(soc, core, cpu->pc++);
            set_zn(cpu, cpu->a);
            break;
        case 0xA5: // LDA Zero Page
            cpu->a = read_mem(soc, core, get_addr(soc, core, cpu, 0));
            set_zn(cpu, cpu->a);
            break;
        case 0xB5: // LDA Zero Page, X
            cpu->a = read_mem(soc, core, get_addr(soc, core, cpu, 1));
            set_zn(cpu, cpu->a);
            break;
        case 0xAD: // LDA Absolute
            cpu->a = read_mem(soc, core, get_addr(soc, core, cpu, 3));
            set_zn(cpu, cpu->a);
            break;
        case 0xBD: // LDA Absolute, X
            cpu->a = read_mem(soc, core, get_addr(soc, core, cpu, 4));
            set_zn(cpu, cpu->a);
            break;
        case 0xB9: // LDA Absolute, Y
            cpu->a = read_mem(soc, core, get_addr(soc, core, cpu, 5));
            set_zn(cpu, cpu->a);
            break;
        case 0xB1: // LDA Indirect, Y
            cpu->a = read_mem(soc, core, get_addr(soc, core, cpu, 7));
            set_zn(cpu, cpu->a);
            break;
            
        // LDX
        case 0xA2: // LDX Immediate
            cpu->x = read_mem(soc, core, cpu->pc++);
            set_zn(cpu, cpu->x);
            break;
        case 0xA6: // LDX Zero Page
            cpu->x = read_mem(soc, core, get_addr(soc, core, cpu, 0));
            set_zn(cpu, cpu->x);
            break;
        case 0xB6: // LDX Zero Page, Y
            cpu->x = read_mem(soc, core, get_addr(soc, core, cpu, 2));
            set_zn(cpu, cpu->x);
            break;
        case 0xAE: // LDX Absolute
            cpu->x = read_mem(soc, core, get_addr(soc, core, cpu, 3));
            set_zn(cpu, cpu->x);
            break;
        case 0xBE: // LDX Absolute, Y
            cpu->x = read_mem(soc, core, get_addr(soc, core, cpu, 5));
            set_zn(cpu, cpu->x);
            break;
            
        // LDY
        case 0xA0: // LDY Immediate
            cpu->y = read_mem(soc, core, cpu->pc++);
            set_zn(cpu, cpu->y);
            break;
        case 0xA4: // LDY Zero Page
            cpu->y = read_mem(soc, core, get_addr(soc, core, cpu, 0));
            set_zn(cpu, cpu->y);
            break;
        case 0xB4: // LDY Zero Page, X
            cpu->y = read_mem(soc, core, get_addr(soc, core, cpu, 1));
            set_zn(cpu, cpu->y);
            break;
        case 0xAC: // LDY Absolute
            cpu->y = read_mem(soc, core, get_addr(soc, core, cpu, 3));
            set_zn(cpu, cpu->y);
            break;
        case 0xBC: // LDY Absolute, X
            cpu->y = read_mem(soc, core, get_addr(soc, core, cpu, 4));
            set_zn(cpu, cpu->y);
            break;
            
        // STA
        case 0x85: // STA Zero Page
            write_mem(soc, core, get_addr(soc, core, cpu, 0), cpu->a);
            break;
        case 0x95: // STA Zero Page, X
            write_mem(soc, core, get_addr(soc, core, cpu, 1), cpu->a);
            break;
        case 0x8D: // STA Absolute
            write_mem(soc, core, get_addr(soc, core, cpu, 3), cpu->a);
            break;
        case 0x9D: // STA Absolute, X
            write_mem(soc, core, get_addr(soc, core, cpu, 4), cpu->a);
            break;
        case 0x99: // STA Absolute, Y
            write_mem(soc, core, get_addr(soc, core, cpu, 5), cpu->a);
            break;
        case 0x91: // STA Indirect, Y
            write_mem(soc, core, get_addr(soc, core, cpu, 7), cpu->a);
            break;
            
        // STX
        case 0x86: // STX Zero Page
            write_mem(soc, core, get_addr(soc, core, cpu, 0), cpu->x);
            break;
        case 0x96: // STX Zero Page, Y
            write_mem(soc, core, get_addr(soc, core, cpu, 2), cpu->x);
            break;
        case 0x8E: // STX Absolute
            write_mem(soc, core, get_addr(soc, core, cpu, 3), cpu->x);
            break;
            
        // STY
        case 0x84: // STY Zero Page
            write_mem(soc, core, get_addr(soc, core, cpu, 0), cpu->y);
            break;
        case 0x94: // STY Zero Page, X
            write_mem(soc, core, get_addr(soc, core, cpu, 1), cpu->y);
            break;
        case 0x8C: // STY Absolute
            write_mem(soc, core, get_addr(soc, core, cpu, 3), cpu->y);
            break;
            
        // ADC
        case 0x69: // ADC Immediate
            op_adc(cpu, soc, read_mem(soc, core, cpu->pc++));
            break;
        case 0x65: // ADC Zero Page
            op_adc(cpu, soc, read_mem(soc, core, get_addr(soc, core, cpu, 0)));
            break;
        case 0x6D: // ADC Absolute
            op_adc(cpu, soc, read_mem(soc, core, get_addr(soc, core, cpu, 3)));
            break;
            
        // SBC
        case 0xE9: // SBC Immediate
            op_sbc(cpu, soc, read_mem(soc, core, cpu->pc++));
            break;
        case 0xE5: // SBC Zero Page
            op_sbc(cpu, soc, read_mem(soc, core, get_addr(soc, core, cpu, 0)));
            break;
        case 0xED: // SBC Absolute
            op_sbc(cpu, soc, read_mem(soc, core, get_addr(soc, core, cpu, 3)));
            break;
            
        // CLC/SEC
        case 0x18: // CLC
            set_flag(cpu, FLAG_C, 0);
            break;
        case 0x38: // SEC
            set_flag(cpu, FLAG_C, 1);
            break;
            
        // LSR
        case 0x4A: // LSR Accumulator
            set_flag(cpu, FLAG_C, cpu->a & 0x01);
            cpu->a >>= 1;
            set_zn(cpu, cpu->a);
            break;
        case 0x46: // LSR Zero Page
            addr = get_addr(soc, core, cpu, 0);
            val = read_mem(soc, core, addr);
            set_flag(cpu, FLAG_C, val & 0x01);
            val >>= 1;
            write_mem(soc, core, addr, val);
            set_zn(cpu, val);
            break;
            
        // ROR
        case 0x6A: // ROR Accumulator
            {
                int next_carry = cpu->a & 0x01;
                cpu->a = (cpu->a >> 1) | (get_flag(cpu, FLAG_C) ? 0x80 : 0x00);
                set_flag(cpu, FLAG_C, next_carry);
                set_zn(cpu, cpu->a);
            }
            break;
        case 0x66: // ROR Zero Page
            {
                addr = get_addr(soc, core, cpu, 0);
                val = read_mem(soc, core, addr);
                int next_carry = val & 0x01;
                val = (val >> 1) | (get_flag(cpu, FLAG_C) ? 0x80 : 0x00);
                write_mem(soc, core, addr, val);
                set_flag(cpu, FLAG_C, next_carry);
                set_zn(cpu, val);
            }
            break;
            
        // ASL
        case 0x0A: // ASL Accumulator
            set_flag(cpu, FLAG_C, cpu->a & 0x80);
            cpu->a <<= 1;
            set_zn(cpu, cpu->a);
            break;
            
        // ORA
        case 0x09: // ORA Immediate
            cpu->a |= read_mem(soc, core, cpu->pc++);
            set_zn(cpu, cpu->a);
            break;
        case 0x05: // ORA Zero Page
            cpu->a |= read_mem(soc, core, get_addr(soc, core, cpu, 0));
            set_zn(cpu, cpu->a);
            break;
            
        // EOR
        case 0x49: // EOR Immediate
            cpu->a ^= read_mem(soc, core, cpu->pc++);
            set_zn(cpu, cpu->a);
            break;
        case 0x45: // EOR Zero Page
            cpu->a ^= read_mem(soc, core, get_addr(soc, core, cpu, 0));
            set_zn(cpu, cpu->a);
            break;
            
        // AND
        case 0x29: // AND Immediate
            cpu->a &= read_mem(soc, core, cpu->pc++);
            set_zn(cpu, cpu->a);
            break;
        case 0x25: // AND Zero Page
            cpu->a &= read_mem(soc, core, get_addr(soc, core, cpu, 0));
            set_zn(cpu, cpu->a);
            break;
            
        // DEX/DEY/INX/INY
        case 0xCA: // DEX
            cpu->x--;
            set_zn(cpu, cpu->x);
            break;
        case 0x88: // DEY
            cpu->y--;
            set_zn(cpu, cpu->y);
            break;
        case 0xE8: // INX
            cpu->x++;
            set_zn(cpu, cpu->x);
            break;
        case 0xC8: // INY
            cpu->y++;
            set_zn(cpu, cpu->y);
            break;
            
        // CMP
        case 0xC9: // CMP Immediate
            val = read_mem(soc, core, cpu->pc++);
            set_flag(cpu, FLAG_C, cpu->a >= val);
            set_zn(cpu, (cpu->a - val) & 0xFF);
            break;
        case 0xC5: // CMP Zero Page
            val = read_mem(soc, core, get_addr(soc, core, cpu, 0));
            set_flag(cpu, FLAG_C, cpu->a >= val);
            set_zn(cpu, (cpu->a - val) & 0xFF);
            break;
            
        // Branches
        case 0x10: // BPL
            branch(cpu, soc, core, !get_flag(cpu, FLAG_N));
            break;
        case 0x30: // BMI
            branch(cpu, soc, core, get_flag(cpu, FLAG_N));
            break;
        case 0x50: // BVC
            branch(cpu, soc, core, !get_flag(cpu, FLAG_V));
            break;
        case 0x70: // BVS
            branch(cpu, soc, core, get_flag(cpu, FLAG_V));
            break;
        case 0x90: // BCC
            branch(cpu, soc, core, !get_flag(cpu, FLAG_C));
            break;
        case 0xB0: // BCS
            branch(cpu, soc, core, get_flag(cpu, FLAG_C));
            break;
        case 0xD0: // BNE
            branch(cpu, soc, core, !get_flag(cpu, FLAG_Z));
            break;
        case 0xF0: // BEQ
            branch(cpu, soc, core, get_flag(cpu, FLAG_Z));
            break;
            
        // JMP
        case 0x4C: // JMP Absolute
            low = read_mem(soc, core, cpu->pc++);
            high = read_mem(soc, core, cpu->pc++);
            cpu->pc = low | (high << 8);
            break;
        case 0x6C: // JMP Indirect
            cpu->pc = get_addr(soc, core, cpu, 6);
            break;
            
        // JSR/RTS
        case 0x20: // JSR
            {
                uint16_t target = read_mem(soc, core, cpu->pc) | (read_mem(soc, core, cpu->pc + 1) << 8);
                cpu->pc += 2;
                uint16_t return_addr = cpu->pc - 1;
                write_mem(soc, core, 0x0100 + cpu->s--, (return_addr >> 8) & 0xFF);
                write_mem(soc, core, 0x0100 + cpu->s--, return_addr & 0xFF);
                cpu->pc = target;
            }
            break;
        case 0x60: // RTS
            {
                uint8_t low_byte = read_mem(soc, core, 0x0100 + ++cpu->s);
                uint8_t high_byte = read_mem(soc, core, 0x0100 + ++cpu->s);
                uint16_t return_addr = low_byte | (high_byte << 8);
                cpu->pc = return_addr + 1;
            }
            break;
            
        // TXA/TAX/TYA/TAY
        case 0x8A: // TXA
            cpu->a = cpu->x;
            set_zn(cpu, cpu->a);
            break;
        case 0xAA: // TAX
            cpu->x = cpu->a;
            set_zn(cpu, cpu->x);
            break;
        case 0x98: // TYA
            cpu->a = cpu->y;
            set_zn(cpu, cpu->a);
            break;
        case 0xA8: // TAY
            cpu->y = cpu->a;
            set_zn(cpu, cpu->y);
            break;
            
        // PHA/PLA/PHP/PLP
        case 0x48: // PHA
            write_mem(soc, core, 0x0100 + cpu->s--, cpu->a);
            break;
        case 0x68: // PLA
            cpu->a = read_mem(soc, core, 0x0100 + ++cpu->s);
            set_zn(cpu, cpu->a);
            break;
        case 0x08: // PHP
            write_mem(soc, core, 0x0100 + cpu->s--, cpu->p | FLAG_B);
            break;
        case 0x28: // PLP
            cpu->p = (read_mem(soc, core, 0x0100 + ++cpu->s) & ~FLAG_B) | FLAG_U;
            break;
            
        // INC/DEC
        case 0xE6: // INC Zero Page
            addr = get_addr(soc, core, cpu, 0);
            val = read_mem(soc, core, addr) + 1;
            write_mem(soc, core, addr, val);
            set_zn(cpu, val);
            break;
        case 0xEE: // INC Absolute
            addr = get_addr(soc, core, cpu, 3);
            val = read_mem(soc, core, addr) + 1;
            write_mem(soc, core, addr, val);
            set_zn(cpu, val);
            break;
        case 0xC6: // DEC Zero Page
            addr = get_addr(soc, core, cpu, 0);
            val = read_mem(soc, core, addr) - 1;
            write_mem(soc, core, addr, val);
            set_zn(cpu, val);
            break;
        case 0xCE: // DEC Absolute
            addr = get_addr(soc, core, cpu, 3);
            val = read_mem(soc, core, addr) - 1;
            write_mem(soc, core, addr, val);
            set_zn(cpu, val);
            break;
            
        // NOP/BRK
        case 0xEA: // NOP
            break;
        case 0x00: // BRK
            cpu->p |= FLAG_B;
            break;
    }
}

// SoC Management APIs
SoC* create_soc() {
    SoC* soc = (SoC*)malloc(sizeof(SoC));
    memset(soc, 0, sizeof(SoC));
    for (int i = 0; i < 5; i++) {
        soc->cpus[i].s = 0xFF;
        soc->cpus[i].p = FLAG_U | FLAG_I;
        soc->cpus[i].pc = 0x0800;
        soc->cpus[i].index = i;
    }
    return soc;
}

void free_soc(SoC* soc) {
    free(soc);
}

void step_soc(SoC* soc) {
    for (int i = 0; i < 5; i++) {
        step_cpu(soc, i);
    }
}

uint8_t read_soc_mem(SoC* soc, int core, uint16_t addr) {
    return read_mem(soc, core, addr);
}

void write_soc_mem(SoC* soc, int core, uint16_t addr, uint8_t val) {
    write_mem(soc, core, addr, val);
}

void set_cpu_pc(SoC* soc, int core, uint16_t pc) {
    soc->cpus[core].pc = pc;
}

uint16_t get_cpu_pc(SoC* soc, int core) {
    return soc->cpus[core].pc;
}

uint8_t get_cpu_a(SoC* soc, int core) {
    return soc->cpus[core].a;
}

void set_cpu_a(SoC* soc, int core, uint8_t val) {
    soc->cpus[core].a = val;
}

uint8_t get_cpu_x(SoC* soc, int core) {
    return soc->cpus[core].x;
}

void set_cpu_x(SoC* soc, int core, uint8_t val) {
    soc->cpus[core].x = val;
}

uint8_t get_cpu_y(SoC* soc, int core) {
    return soc->cpus[core].y;
}

void set_cpu_y(SoC* soc, int core, uint8_t val) {
    soc->cpus[core].y = val;
}

uint8_t get_cpu_p(SoC* soc, int core) {
    return soc->cpus[core].p;
}

void set_cpu_p(SoC* soc, int core, uint8_t val) {
    soc->cpus[core].p = val;
}

uint8_t get_cpu_s(SoC* soc, int core) {
    return soc->cpus[core].s;
}

void set_cpu_s(SoC* soc, int core, uint8_t val) {
    soc->cpus[core].s = val;
}
