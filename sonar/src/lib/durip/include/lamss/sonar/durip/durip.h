// Copyright 2011-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef LAMSS_SONAR_DURIP_DURIP_H
#define LAMSS_SONAR_DURIP_DURIP_H

#include <sys/time.h>

#include <iomanip>
#include <iostream>
#include <list>
#include <queue>

#include <boost/shared_array.hpp>
#include <boost/signals2.hpp>
#include <boost/thread/mutex.hpp>
#include <boost/thread/thread.hpp>

extern "C"
{
#include "dm7820_library.h"
}

#include "lamss/sonar/durip.pb.h"

namespace lamss
{
namespace sonar
{
namespace durip
{

struct L1Buffer
{
    timeval time;
    boost::shared_array<uint16_t> data;
};

class DM7820DuripController
{
  public:
    // process main memory buffers and write to files
    // checks buffer overflows on DMA board
    static void do_work();

    // overwrite configuration with new object
    static const DuripDriverConfig& set_cfg(const DuripDriverConfig& cfg);

    // merge new object with old configuration (dually set values are overwritten with the new value)
    static const DuripDriverConfig& merge_cfg(const DuripDriverConfig& cfg);

    static void start() { get(); }
    static void stop() { inst_.reset(); }

    static DM7820DuripController* reset();
    static DM7820DuripController* get();

    static unsigned l1_buffers_size() { return l1_buffers_.size(); }
    static DM7820_Board_Descriptor* board() { return board_; }
    static boost::mutex& l1_buffers_mutex() { return l1_buffers_mutex_; }

    // runs in a separate thread to handle interrupts on DMA read complete
    // do not call manually
    static void ISR(int status);

    // runs in a separate thread to copy data off DM7820
    // do not call manually
    static void flush_l0_buffer_to_l1();

    // frame number, aco file name
    static boost::signals2::signal<void(unsigned, const std::string&)> signal_new_file;
    static boost::signals2::signal<void(const NASSample&)> signal_nas_data;

  private:
    DM7820DuripController();
    ~DM7820DuripController();
    DM7820DuripController(const DM7820DuripController&);
    DM7820DuripController& operator=(const DM7820DuripController&);

    static void process_cfg();

    // checks for non-zero error code and throw exception if so
    static void check(DM7820_Error error);

    static L1Buffer* add_l1_buffer();

    static bool find_sync();

    static void subtract_microseconds(timeval* tv, int ms);

    static void
    write_file(const std::string& aco_file_name, const std::string& nas_file_name,
               std::deque<L1Buffer>::const_iterator start_iterator, // which buffer to start on
               int start_offset, // byte offset from start of buffer pointed to by start_iterator
               int number_samples);

  private:
    static timeval cfg_time_set_;

    // so we can use shared_ptr to hold the singleton

#if BOOST_VERSION >= 107000
    template <typename T> friend void boost::checked_delete(T*) BOOST_NOEXCEPT;
#else
    template <typename T> friend void boost::checked_delete(T*);
#endif

    static boost::shared_ptr<DM7820DuripController> inst_;

    static DM7820_Board_Descriptor* board_;

    static std::deque<L1Buffer> l1_buffers_;
    static int l1_buffer_offset_; // word (uint16_t) offset within the current buffer
    static boost::mutex l1_buffers_mutex_;
    static int interrupts_;
    static bool l0_copy_ready_;
    static bool active_;
    static bool cfg_processed_;

    static boost::thread l0_to_l1_dump_;

    unsigned long minor_number_;
};

bool operator>(timeval a, timeval b);

} // namespace durip
} // namespace sonar
} // namespace lamss

#endif
