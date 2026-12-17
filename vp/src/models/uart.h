#pragma once

#include <systemc>
#include <tlm>
#include <tlm_utils/simple_target_socket.h>
#include <cstdint>
#include <cstring> 
#include <cstdio>
#include <fstream>

// UART at 0x01030100 (RTL: apb_uart, 16550-style registers)
SC_MODULE(Uart) {
    tlm_utils::simple_target_socket<Uart> socket{"socket"};

    SC_CTOR(Uart) {
        socket.register_b_transport(this, &Uart::b_transport);
    }

    void b_transport(tlm::tlm_generic_payload& trans, sc_core::sc_time& delay) {
        tlm::tlm_command cmd = trans.get_command();
        uint64_t addr = trans.get_address();
        unsigned char* data = trans.get_data_ptr();
        unsigned int len = trans.get_data_length();

        // 3 lowest bits (0-7)
        uint64_t idx = (addr / 4) & 0x7ULL;

        if (cmd == tlm::TLM_WRITE_COMMAND) {
            // write_reg(index, first byte of the payload)
            write_reg(idx, data[0]);
        } else if (cmd == tlm::TLM_READ_COMMAND) {
            // read: first byte = read_reg(index), other bytes = 0
            std::memset(data, 0, len);
            data[0] = read_reg(idx); 
        }

        trans.set_response_status(tlm::TLM_OK_RESPONSE);
        delay += sc_core::sc_time(10, sc_core::SC_NS);
    }

private:
    static constexpr uint8_t LCR_DLAB  = 0x80; // registers 0 and 1 are the divisor
    static constexpr uint8_t LSR_READY = 0x60; // transmitter empty
    static constexpr uint8_t IIR_NONE  = 0x01; // no interrupt pending

    uint8_t ier_ = 0;
    uint8_t lcr_ = 0;
    uint8_t mcr_ = 0;
    uint8_t scr_ = 0;
    uint8_t dll_ = 1; // divisor, low byte
    uint8_t dlm_ = 0; // divisor, high byte

    // binary: Windows must not change the newlines
    std::ofstream log_{"uart.log", std::ios::binary};

    void write_reg(uint64_t index, uint8_t value) {
        const bool dlab = (lcr_ & LCR_DLAB) != 0;

        switch (index) {
            case 0: // divisor low byte, or character to send
                if (dlab) dll_ = value;
                else transmit(value);
                break;
            case 1: // divisor high byte, or interrupt enable (4 bits in the RTL)
                if (dlab) dlm_ = value;
                else ier_ = value & 0x0F;
                break;
            case 3: lcr_ = value; break;
            case 4: mcr_ = value; break;
            case 7: scr_ = value; break;
            default: break; // 2: FIFO commands, not modelled; 5, 6: read only
        }
    }

    uint8_t read_reg(uint64_t index) const {
        const bool dlab = (lcr_ & LCR_DLAB) != 0;

        switch (index) {
            case 0: return dlab ? dll_ : 0; // nothing is ever received
            case 1: return dlab ? dlm_ : ier_;
            case 2: return IIR_NONE;
            case 3: return lcr_;
            case 4: return mcr_;
            case 5: return LSR_READY;
            case 7: return scr_;
            default: return 0; // 6: modem status
        }
    }

    void transmit(uint8_t character) {
        std::putchar(character);
        std::fflush(stdout);
        log_.put(static_cast<char>(character));
    }
};
