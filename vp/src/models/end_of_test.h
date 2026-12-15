#pragma once

#include <systemc>
#include <tlm>
#include <tlm_utils/simple_target_socket.h>
#include <cstdint>
#include <cstdio>

SC_MODULE(EndOfTest) {
    tlm_utils::simple_target_socket<EndOfTest> socket{"EOT"};

    SC_CTOR(EndOfTest) {
        socket.register_b_transport(this, &EndOfTest::b_transport);
    }

    int get_exit_code() const {
        return exit_code_;
    }

    bool triggered() const {
        return triggered_;
    }

    void b_transport(tlm::tlm_generic_payload& trans, sc_core::sc_time& delay) {
        tlm::tlm_command cmd = trans.get_command();
        uint64_t adr = trans.get_address();
        unsigned char* data = trans.get_data_ptr();
        unsigned int len = trans.get_data_length();
        unsigned char* byte_enable = trans.get_byte_enable_ptr();
        unsigned int be_len = trans.get_byte_enable_length();

        // full-word access: no byte enables, or all of them set
        bool full_word = true;
        if (byte_enable != nullptr) {
            for (unsigned int i = 0; i < be_len; i++) {
                if (byte_enable[i] != TLM_BYTE_ENABLED) full_word = false;
            }
        }

        if (cmd != tlm::TLM_WRITE_COMMAND ||
            adr != 0 || // the router already subtracted the base
            len != sizeof(uint32_t) ||
            data == nullptr ||
            !full_word) {
            trans.set_response_status(tlm::TLM_GENERIC_ERROR_RESPONSE);
            SC_REPORT_WARNING("EndOfTest", "Invalid access on EndOfTest target");
            sc_core::sc_stop();
            return;
        }

        // read the word 
        uint32_t word = static_cast<uint32_t>(data[0])
                      | (static_cast<uint32_t>(data[1]) << 8)
                      | (static_cast<uint32_t>(data[2]) << 16)
                      | (static_cast<uint32_t>(data[3]) << 24);

        // check bit 31 (mask 0x80000000)
        constexpr uint32_t END_BIT_MASK = 0x80000000u;
        // bits 30-0
        constexpr uint32_t EXIT_CODE_MASK = 0x7FFFFFFFu;

        if ((word & END_BIT_MASK) == 0) {
            trans.set_response_status(tlm::TLM_GENERIC_ERROR_RESPONSE);
            SC_REPORT_WARNING("EndOfTest", "Write to EndOfTest without bit 31 set");
            sc_core::sc_stop();
            return;
        }

        exit_code_ = static_cast<int>(word & EXIT_CODE_MASK);
        triggered_ = true;

        sc_core::sc_time now = sc_core::sc_time_stamp() + delay;
        uint64_t cycle = static_cast<uint64_t>(now / sc_core::sc_time(10, sc_core::SC_NS));

        std::printf("[EndOfTest] Exit code: %d (0x%x) | Time: %s | Cycle: %llu\n",
                    exit_code_,
                    static_cast<unsigned int>(word & EXIT_CODE_MASK),
                    now.to_string().c_str(),
                    static_cast<unsigned long long>(cycle));

        delay += sc_core::sc_time(10, sc_core::SC_NS);
        trans.set_response_status(tlm::TLM_OK_RESPONSE);
        sc_core::sc_stop();
    }

private:
    int exit_code_ = 1;
    bool triggered_ = false;
};