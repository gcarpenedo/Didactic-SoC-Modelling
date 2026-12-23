#pragma once

#include <systemc>
#include <tlm>
#include <tlm_utils/simple_target_socket.h>
#include <cstdint>
#include <cstring>

// GPIO at 0x01030000. Inputs: outside the chip there is only the testbench, 
// which pulls the even pins to 0 and the odd ones to 1. The RTL copies the 
// pins into PADIN only for the groups of 4 pins enabled in GPIOEN; the VP does 
// it when GPIOEN is written (the RTL 3 cycles later, through its synchronizer).
SC_MODULE(Gpio) {
    tlm_utils::simple_target_socket<Gpio> socket{"socket"};

    SC_CTOR(Gpio) {
        socket.register_b_transport(this, &Gpio::b_transport);
    }

    void b_transport(tlm::tlm_generic_payload& trans, sc_core::sc_time& delay) {
        tlm::tlm_command cmd = trans.get_command();
        uint64_t addr = trans.get_address();
        unsigned char* data = trans.get_data_ptr();
        unsigned int len = trans.get_data_length();

        uint32_t idx = (static_cast<uint32_t>(addr) >> 2) & 0x1F;

        if (data != nullptr && len >= 4) {
            if (cmd == tlm::TLM_WRITE_COMMAND) {
                uint32_t word = static_cast<uint32_t>(data[0])
                            | (static_cast<uint32_t>(data[1]) << 8)
                            | (static_cast<uint32_t>(data[2]) << 16)
                            | (static_cast<uint32_t>(data[3]) << 24);
                write_reg(idx, word);
            } else if (cmd == tlm::TLM_READ_COMMAND) {
                uint32_t val = read_reg(idx);
                for (unsigned int i = 0; i < 4; i++) {
                    data[i] = static_cast<unsigned char>((val >> (8 * i)) & 0xFF);
                }
            }
        }

        trans.set_response_status(tlm::TLM_OK_RESPONSE);
        delay += sc_core::sc_time(10, sc_core::SC_NS);
    }

private:
    static constexpr uint32_t PIN_MASK = 0xFFFF; // 16 pins: one bit each
    // PADCFG: one 4-bit field per pin, of which the RTL keeps 2 bits
    // (NBIT_PADCFG = 0 gives logic [-1:0], which is 2 bits wide)
    static constexpr uint32_t PADCFG_MASK = 0x33333333;
    // value of the pins: tri0 on the even pins, tri1 on the odd ones (tb_didactic.sv)
    static constexpr uint32_t TESTBENCH_PINS = 0xAAAA;

    uint32_t dir_ = 0;
    uint32_t en_ = 0;
    uint32_t out_ = 0;
    uint32_t inten_ = 0;
    uint32_t inttype_ = 0; // 2 bits per pin: 00 falling, 01 rising, 10 both, 11 none
    uint32_t padcfg_[2] = {}; // pins 0-7 and 8-15
    uint32_t in_ = 0; // the inputs as last sampled: what PADIN shows
    uint32_t status_ = 0; // interrupts that happened and were not read yet

    void write_reg(uint32_t index, uint32_t value) {
        switch (index) {
            case 0: // PADDIR
                dir_ = value & PIN_MASK;
                break;
            case 1: // GPIOEN
                en_ = value & PIN_MASK;
                sample_inputs();
                break;
            case 3: // PADOUT
                out_ = value & PIN_MASK;
                break;
            case 4: // PADOUTSET
                out_ |= (value & PIN_MASK);
                break;
            case 5: // PADOUTCLR
                out_ &= ~(value & PIN_MASK);
                break;
            case 6: // INTEN
                inten_ = value & PIN_MASK;
                break;
            case 7: // INTTYPE_00_15 (2 bits per pin, 16 pins: all 32 bits)
                inttype_ = value;
                break;
            case 10: // PADCFG_00_07
            case 11: // PADCFG_08_15
                padcfg_[index - 10] = value & PADCFG_MASK;
                break;
            case 2: // PADIN: only read
            case 9: // INTSTATUS: only read
            default:
                break;
        }
    }

    uint32_t read_reg(uint32_t index) {
        switch (index) {
            case 0: return dir_;
            case 1: return en_;
            case 2: return in_;
            case 3: return out_;
            case 6: return inten_;
            case 7: return inttype_;
            case 9: { // INTSTATUS: reading it clears it
                const uint32_t status = status_;
                status_ = 0;
                return status;
            }
            case 10:
            case 11: return padcfg_[index - 10];

            case 4: // PADOUTSET: reads 0
            case 5: // PADOUTCLR: reads 0
            default:
                return 0;
        }
    }

    // The input flip-flops of a group of 4 pins run if any of its 4 GPIOEN
    // bits is set. The pins never change, so the only edges are those from
    // the reset value 0 to a pin at 1: rising edges, seen once.
    void sample_inputs() {
        uint32_t running = 0;
        for (int group = 0; group < 4; group++) {
            const uint32_t pins = 0xFu << (4 * group);
            if (en_ & pins) running |= pins;
        }
        const uint32_t sampled = (in_ & ~running) | (TESTBENCH_PINS & running);
        const uint32_t rising = sampled & ~in_;
        in_ = sampled;

        // an interrupt needs INTEN, GPIOEN and INTTYPE 01 or 10 on that pin
        uint32_t on_rise = 0;
        for (int pin = 0; pin < 16; pin++) {
            const uint32_t type = (inttype_ >> (2 * pin)) & 0x3;
            if (type == 0x1 || type == 0x2) on_rise |= 1u << pin;
        }
        status_ |= rising & inten_ & en_ & on_rise;
    }
};
