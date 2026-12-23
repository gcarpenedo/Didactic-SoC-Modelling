#pragma once

#include <systemc>
#include <tlm>
#include <tlm_utils/simple_target_socket.h>
#include <algorithm>
#include <cstdint>
#include <deque>

SC_MODULE(Spi) {
    tlm_utils::simple_target_socket<Spi> socket{"socket"};

    SC_CTOR(Spi) {
        socket.register_b_transport(this, &Spi::b_transport);
    }

    void b_transport(tlm::tlm_generic_payload& trans, sc_core::sc_time& delay) {
        tlm::tlm_command cmd = trans.get_command();
        uint64_t addr = trans.get_address();
        unsigned char* data = trans.get_data_ptr();
        unsigned int len = trans.get_data_length();

        uint32_t idx = (static_cast<uint32_t>(addr) >> 2) & 0xF;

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
    static constexpr size_t FIFO_DEPTH = 10; // number of words in each FIFO
    static constexpr uint32_t RX_WORD = 0xFFFFFFFFu;

    uint32_t div_ = 0;
    uint32_t cmd_ = 0;
    uint32_t adr_ = 0;
    uint32_t len_ = 0;
    uint32_t dum_ = 0;
    uint32_t cfg_ = 0;
    uint32_t cs_ = 0; 

    std::deque<uint32_t> tx_fifo_; 
    std::deque<uint32_t> rx_fifo_; 

    void write_reg(uint32_t index, uint32_t value) {
        switch (index) {
            case 1: 
                div_ = value & 0xFF;
                break;
            case 2: 
                cmd_ = value; 
                break; 
            case 3: 
                adr_ = value; 
                break; 
            case 4: 
                len_ = value & 0xFFFF3F3F;
                break;
            case 5: 
                dum_ = value;
                break; 
            case 9: 
                cfg_ = value & 0xDF1F1F1F;
                break; 

            case 0: { // STATUS
                if (value & (1u << 4)) {
                    tx_fifo_.clear();
                    rx_fifo_.clear(); 
                }
                cs_ = (value >> 8) & 0xF; 

                bool do_read = (value & (1u | (1u << 2))) != 0; 
                bool do_write = (value & ((1u << 1) | (1u << 3))) != 0; 
                if (do_read | do_write) transfer(do_read, do_write);

                break;
            }
            case 6: { // TXFIFO
                if (tx_fifo_.size() < FIFO_DEPTH) {
                    tx_fifo_.push_back(value); 
                }

                break; 
            }

            case 8: // RXFIFO
            case 10: // INTSTA
            default:
                break; 
        }
    }

    // not const: reading RXFIFO takes a word out
    uint32_t read_reg(uint32_t index) {
        switch (index) {
            case 1: return div_;
            case 2: return cmd_;
            case 3: return adr_;
            case 4: return (len_ & 0xFFFF3F3F);
            case 5: return dum_;
            case 9: return cfg_;

            case 0: { // STATUS
                uint32_t tx_count = static_cast<uint32_t>(tx_fifo_.size()) & 0xFFu;
                uint32_t rx_count = static_cast<uint32_t>(rx_fifo_.size()) & 0xFFu;
                uint32_t state = 1u; // IDLE
                return (tx_count << 24) | (rx_count << 16) | state;
            }
            case 8: { // RXFIFO
                if (rx_fifo_.empty()) {
                    return 0;
                }
                uint32_t word = rx_fifo_.front();
                rx_fifo_.pop_front();
                return word;
            }

            case 6: // TXFIFO
            case 10: // INTSTA
            default:
                return 0;
        }
    }

    // STATUS bit 0/2 (read) or bit 1/3 (write)
    void transfer(bool read, bool write) {
        uint32_t data_bits = (len_ >> 16) & 0xFFFF; 
        size_t words = (data_bits + 31u) / 32u; 

        if (write && words > 0) {
            // the RTL TX takes one extra word at the last bit (prefetch) and drops it
            size_t to_pop = std::min(words + 1, tx_fifo_.size());
            for (size_t i = 0; i < to_pop; ++i) {
                tx_fifo_.pop_front(); 
            }
        }

        if (read) {
            size_t space = (rx_fifo_.size() < FIFO_DEPTH) ? 
                (FIFO_DEPTH - rx_fifo_.size()) : 0u; 
            size_t to_push = std::min(words, space); 
            for (size_t i = 0; i < to_push; ++i) {
                rx_fifo_.push_back(RX_WORD); 
            }
        }
    }
};
