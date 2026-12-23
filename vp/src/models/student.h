#pragma once

#include <systemc>
#include <tlm>
#include <tlm_utils/simple_target_socket.h>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "models/ctrl_regs.h"

// five 4 KiB APB windows (0 IMT, 1 TUM, 2 DTU, 3 KTH, 4 analog) 
SC_MODULE(StudentArea) {
    tlm_utils::simple_target_socket<StudentArea> socket{"socket"};

    // set in main: RST_CTRL and SSn_CTRL say which subsystems are awake
    const CtrlRegs* ctrl = nullptr;

    SC_CTOR(StudentArea) {
        socket.register_b_transport(this, &StudentArea::b_transport);
    }

    void b_transport(tlm::tlm_generic_payload& trans, sc_core::sc_time& delay) {
        uint32_t addr = static_cast<uint32_t>(trans.get_address());
        uint32_t window = addr >> 12;
        uint32_t off = addr & 0xFFF;

        bool write = (trans.get_command() == tlm::TLM_WRITE_COMMAND);
        uint32_t value = 0;
        if (write) std::memcpy(&value, trans.get_data_ptr(), 4);

        delay += sc_core::sc_time(10, sc_core::SC_NS);

        if (window >= NUM_WINDOWS) {
            trans.set_response_status(tlm::TLM_GENERIC_ERROR_RESPONSE);
            return;
        }

        // tie-off subsystems: PREADY is always 0
        if (window == 0 || window == 1 || window == 3) {
            hang(NAMES[window]);
            trans.set_response_status(tlm::TLM_OK_RESPONSE);
            return;
        }

        // interconnect network/subsystem in reset or clock off: nobody answers
        if (!awake(window)) {
            hang(NAMES[window]);
            trans.set_response_status(tlm::TLM_OK_RESPONSE);
            return;
        }

        // the two real subsystems
        bool ok = false;
        switch (window) {
            case 2: 
                ok = dtu(off, write, value, trans.get_byte_enable_ptr()); 
                break;
            case 4:
                ok = analog(off, write, value); 
                break;
            default: break;
        }

        // read data back and status 
        if (ok && !write) std::memcpy(trans.get_data_ptr(), &value, 4);
        trans.set_response_status(ok ? tlm::TLM_OK_RESPONSE
                                     : tlm::TLM_GENERIC_ERROR_RESPONSE);
    }

private:
    static constexpr uint32_t NUM_WINDOWS = 5;
    static constexpr const char* NAMES[NUM_WINDOWS] = {"IMT", "TUM", "DTU", "KTH", "analog"};

    // DTU, Leros not modelled
    std::array<uint32_t, 256> dtu_imem_{}; // 0x000-0x3FF
    std::array<uint32_t, 4> ibex_to_leros_{}; // 0x800-0x80F, written by Ibex
    std::array<uint32_t, 4> leros_to_ibex_{}; // 0x800-0x80F, read by Ibex (always 0)
    uint32_t dtu_sys_ctrl_ = 0; // 0xC00, 3 bits

    bool awake(uint32_t ss) const {
        const uint32_t rst = ctrl->peek(0x04); // RST_CTRL
        const uint32_t clk = ctrl->peek(0x0C + 4 * ss); // SSn_CTRL
        const bool icn_out_of_reset = (rst & 1u) != 0;
        const bool ss_out_of_reset = ((rst >> (ss + 1)) & 1u) != 0;
        const bool clock_on = (clk & 1u) != 0;

        return icn_out_of_reset && ss_out_of_reset && clock_on;
    }

    void hang(const char* who) {
        std::fprintf(stderr, "[Student] %s: the RTL waits for PREADY forever here\n", who);

        sc_core::sc_stop();
    }

    // src/rtl/analog_status_array.sv: status_0..3 tied to 0..3 in analog_wrapper_0.v
    bool analog(uint32_t off, bool write, uint32_t& value) {
        if (write) return false;
        if (off == 0x0 || off == 0x4 || off == 0x8 || off == 0xC) {
            value = off / 4;
            return true;
        }
        return false;
    }

    // ApbMux: 0x000-0x3FF memory, 0x800-0x80F RegBlock, 0xC00 SystemControl, rest error
    bool dtu(uint32_t off, bool write, uint32_t& value, const unsigned char* be) {
        if (off < 0x400) {
            uint32_t& word = dtu_imem_[off / 4];
            if (write) {
                // PSTRB: only the enabled bytes change
                uint32_t mask = 0;
                for (unsigned i = 0; i < 4; ++i) {
                    if (be == nullptr || be[i]) mask |= 0xFFu << (8 * i);
                }
                word = (word & ~mask) | (value & mask);
            } else {
                value = word;
            }
            return true;
        }
        if (off >= 0x800 && off < 0x810) {
            const uint32_t i = (off >> 2) & 0x3;
            if (write) ibex_to_leros_[i] = value;
            else value = leros_to_ibex_[i];
            return true;
        }
        if (off == 0xC00) {
            if (write) dtu_sys_ctrl_ = value & 0x7;
            else value = dtu_sys_ctrl_;
            return true;
        }
        return false;
    }
};
