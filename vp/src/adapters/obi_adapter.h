#pragma once

#include <systemc>
#include <tlm>
#include <tlm_utils/simple_initiator_socket.h>
#include <deque>
#include <array>
#include <cstdint>
#include <cstdio>

SC_MODULE(ObiAdapter) {
    // clock and OBI signals (same types as the Verilator ports)
    sc_core::sc_in<bool> clk{"clk"};
    sc_core::sc_in<bool> req{"req"};
    sc_core::sc_in<bool> we{"we"};
    sc_core::sc_in<uint32_t> addr{"addr"};
    sc_core::sc_in<uint32_t> be{"be"};
    sc_core::sc_in<uint32_t> wdata{"wdata"};

    sc_core::sc_out<bool> gnt{"gnt"};
    sc_core::sc_out<bool> rvalid{"rvalid"};
    sc_core::sc_out<bool> err{"err"};
    sc_core::sc_out<uint32_t> rdata{"rdata"};

    // socket towards the router
    tlm_utils::simple_initiator_socket<ObiAdapter> socket{"ObiInitiator"};

    struct PendingResp {
        uint64_t due_cycle;
        uint32_t rdata;
        bool err;
    };

    ObiAdapter(sc_core::sc_module_name name, char port_id, bool enable_log = false)
        : sc_module(name)
        , port_id_(port_id)
        , enable_log_(enable_log) {
        SC_METHOD(posedge_process);
        sensitive << clk.pos();
        dont_initialize();
    }

    static uint64_t delay_to_cycles(const sc_core::sc_time& d) {
        if (d <= sc_core::SC_ZERO_TIME) {
            return 1;
        }
        const sc_core::sc_time period(10, sc_core::SC_NS);
        const auto d_val = d.value();
        const auto p_val = period.value();
        uint64_t cycles = static_cast<uint64_t>((d_val + p_val - 1) / p_val);
        return (cycles == 0) ? 1 : cycles;
    }

private:
    char port_id_; // 'I' or 'D'
    bool enable_log_;
    std::deque<PendingResp> fifo_; 

    // reusable buffers per TLM payload to avoid allocations at every cycle
    std::array<unsigned char, 4> data_buf_{};
    std::array<unsigned char, 4> be_buf_{};
    tlm::tlm_generic_payload trans_;

    void posedge_process() {
        // 1. current cycle from the time: same numbering as EndOfTest
        const uint64_t cycle = sc_core::sc_time_stamp().value()
                             / sc_core::sc_time(10, sc_core::SC_NS).value();

        bool req_v = req.read();
        bool gnt_v = gnt.read();

        // 2. request accepted 
        if (req_v && gnt_v) {
            bool we_v = we.read();
            uint32_t addr_v = addr.read();
            uint8_t be_v = static_cast<uint8_t>(be.read());
            uint32_t wdata_v = wdata.read();

            if ((addr_v & 0x3u) != 0) {
                SC_REPORT_WARNING("OBI", "Unaligned 4-byte address access");
            }

            // build the TLM payload
            tlm::tlm_command cmd = we_v ? tlm::TLM_WRITE_COMMAND : tlm::TLM_READ_COMMAND;

            for (unsigned int i = 0; i < 4; ++i) {
                be_buf_[i] = ((be_v >> i) & 0x1u) ? 0xFFu : 0x00u;
                data_buf_[i] = we_v ? static_cast<unsigned char>((wdata_v >> (8u * i)) & 0xFFu) : 0x00u;
            }

            trans_.set_command(cmd);
            trans_.set_address(static_cast<uint64_t>(addr_v));
            trans_.set_data_ptr(data_buf_.data());
            trans_.set_data_length(4);
            trans_.set_streaming_width(4);
            trans_.set_byte_enable_ptr(be_buf_.data());
            trans_.set_byte_enable_length(4);
            trans_.set_response_status(tlm::TLM_INCOMPLETE_RESPONSE);

            // 3. call b_transport with zero delay
            sc_core::sc_time delay = sc_core::SC_ZERO_TIME;
            socket->b_transport(trans_, delay);

            // 4. return: outcome, read data, latency in cycles and enqueue
            bool resp_err = (trans_.get_response_status() != tlm::TLM_OK_RESPONSE);
            uint32_t read_word = static_cast<uint32_t>(data_buf_[0])
                               | (static_cast<uint32_t>(data_buf_[1]) << 8)
                               | (static_cast<uint32_t>(data_buf_[2]) << 16)
                               | (static_cast<uint32_t>(data_buf_[3]) << 24);

            uint64_t lat_cycles = delay_to_cycles(delay);
            uint64_t due = cycle + lat_cycles - 1;

            fifo_.push_back(PendingResp{due, resp_err ? 0u : read_word, resp_err});

            if (enable_log_) {
                uint32_t logged_data = we_v ? wdata_v : read_word;
                std::printf("[OBI %c] cyc=%llu %c addr=0x%08x data=0x%08x err=%d due=%llu\n",
                            port_id_,
                            static_cast<unsigned long long>(cycle),
                            we_v ? 'W' : 'R',
                            addr_v,
                            logged_data,
                            resp_err ? 1 : 0,
                            static_cast<unsigned long long>(due));
            }
        }

        // 5. answer: if the FIFO's head is due in this cycle emit rvalid=1
        if (!fifo_.empty() && fifo_.front().due_cycle <= cycle) {
            PendingResp resp = fifo_.front();
            fifo_.pop_front();

            rvalid.write(true);
            rdata.write(resp.rdata);
            err.write(resp.err);
        } else {
            rvalid.write(false);
            rdata.write(0);
            err.write(false);
        }

        // grant in the same cycle as request
        gnt.write(true);
    }
};
