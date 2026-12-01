// Copyright 2011-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: LGPL-3.0-or-later

#include <cstdio>
#include <fcntl.h>
#include <stdint.h>
#include <sys/mman.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <sys/types.h>

#include <unistd.h>

#include <sstream>
#include <stdexcept>

#include <boost/date_time.hpp>
#include <boost/filesystem.hpp>
#include <boost/format.hpp>
#include <boost/thread.hpp>

#include "lamss/sonar/durip/durip.h"

namespace lamss
{
namespace sonar
{
namespace durip
{

// sample frequency of the array (Hz)
static const int ADC_SAMPLING_FREQ = 12000;

// number of 16-bit words per DURIP sample
static const int WORDS_PER_SAMPLE = 43;

// two bytes in a 16-bit word
static const int BYTES_PER_WORD = 2;

static const int MICROSECONDS_PER_SECOND = 1000000;

// the desired "size" of each subbuffer in microseconds
static const int L0_BUFFER_MICROSEC_DURATION = 10000;

// byte size of each "sub" buffer in the DMA
static const int L0_BUFFER_SIZE = (L0_BUFFER_MICROSEC_DURATION * ADC_SAMPLING_FREQ) /
                                  MICROSECONDS_PER_SECOND * WORDS_PER_SAMPLE * BYTES_PER_WORD;
static const int L0_BUFFER_NUM = 10;

// full byte size of the DMA buffer (all L0 buffers)
static const int L0_BUFFERS_TOTAL_SIZE = (L0_BUFFER_SIZE * L0_BUFFER_NUM);

// byte size of the controller (main CPU board) buffers (we keep a queue of these)
// dump the DMA when it's half full
static const int L1_BUFFER_SIZE = L0_BUFFERS_TOTAL_SIZE / 2;

// first two words of each sample are always these sync values
static const uint16_t SYNC0 = 0xFE6B;
static const uint16_t SYNC1 = 0x2840;

enum FrameIndex
{
    INDEX_SYNC0 = 0,
    INDEX_SYNC1 = 1,
    INDEX_HYD0 = 2,
    INDEX_HYD1 = 3,
    INDEX_HYD2 = 4,
    INDEX_HYD3 = 5,
    INDEX_HYD4 = 6,
    INDEX_HYD5 = 7,
    INDEX_HYD6 = 8,
    INDEX_HYD7 = 9,
    INDEX_HYD8 = 10,
    INDEX_HYD9 = 11,
    INDEX_HYD10 = 12,
    INDEX_HYD11 = 13,
    INDEX_HYD12 = 14,
    INDEX_HYD13 = 15,
    INDEX_HYD14 = 16,
    INDEX_HYD15 = 17,
    INDEX_HYD16 = 18,
    INDEX_HYD17 = 19,
    INDEX_HYD18 = 20,
    INDEX_HYD19 = 21,
    INDEX_HYD20 = 22,
    INDEX_HYD21 = 23,
    INDEX_HYD22 = 24,
    INDEX_HYD23 = 25,
    INDEX_HYD24 = 26,
    INDEX_HYD25 = 27,
    INDEX_HYD26 = 28,
    INDEX_HYD27 = 29,
    INDEX_HYD28 = 30,
    INDEX_HYD29 = 31,
    INDEX_HYD30 = 32,
    INDEX_HYD31 = 33,
    INDEX_DEPTH_AFT = 34,
    INDEX_HEADING_FORWARD = 35,
    INDEX_TEMP_FORWARD = 36,
    INDEX_PITCH_FORWARD = 37,
    INDEX_HEADING_AFT = 38,
    INDEX_TEMP_AFT = 39,
    INDEX_PITCH_AFT = 40,
    INDEX_GAIN_CAL_STATUS = 41,
    INDEX_ERROR_STATUS = 42
};

static const int NUMBER_ARRAY_HYDROPHONE = 32;

static const int NUM_NAD_SENSORS = 7;

// microseconds lag allowed between setting the gain state and seeing it show up reported back
static const int ALLOWED_GAIN_STATE_SKEW_MICROSECONDS = 1000000;

// bootstrap on load of this library
//boost::shared_ptr<DM7820DuripController> DM7820DuripController::inst_(DM7820DuripController::get());
boost::shared_ptr<DM7820DuripController> DM7820DuripController::inst_;
DM7820_Board_Descriptor* DM7820DuripController::board_ = 0;
std::deque<L1Buffer> DM7820DuripController::l1_buffers_;
boost::mutex DM7820DuripController::l1_buffers_mutex_;
int DM7820DuripController::l1_buffer_offset_ = 0;
int DM7820DuripController::interrupts_ = 0;
boost::shared_ptr<DuripDriverConfig> cfg_;
boost::shared_ptr<DuripDriverConfig> prior_cfg_;
timeval DM7820DuripController::cfg_time_set_ = {0, 0};
bool DM7820DuripController::cfg_processed_ = false;
bool DM7820DuripController::active_ = false;
bool DM7820DuripController::l0_copy_ready_ = false;
boost::thread DM7820DuripController::l0_to_l1_dump_;
boost::signals2::signal<void(unsigned, const std::string&)> DM7820DuripController::signal_new_file;
boost::signals2::signal<void(const NASSample&)> DM7820DuripController::signal_nas_data;

const DuripDriverConfig& DM7820DuripController::set_cfg(const DuripDriverConfig& cfg)
{
    if (!cfg_)
        cfg_.reset(new DuripDriverConfig);
    if (!prior_cfg_)
        prior_cfg_.reset(new DuripDriverConfig);

    prior_cfg_->CopyFrom(*cfg_);
    cfg_->CopyFrom(cfg);
    std::cout << "New Configuration is: " << cfg_->DebugString() << std::flush;
    process_cfg();
    return *cfg_;
}

const DuripDriverConfig& DM7820DuripController::merge_cfg(const DuripDriverConfig& cfg)
{
    if (!cfg_)
        cfg_.reset(new DuripDriverConfig);
    if (!prior_cfg_)
        prior_cfg_.reset(new DuripDriverConfig);

    prior_cfg_->CopyFrom(*cfg_);
    cfg_->MergeFrom(cfg);
    std::cout << "New (merged) Configuration is: " << cfg_->DebugString() << std::flush;
    process_cfg();
    return *cfg_;
}

void DM7820DuripController::process_cfg()
{
    // convert file size to closest number of SAMPLES
    switch (cfg_->file_size_units())
    {
        case DuripDriverConfig::SAMPLES: break;
        case DuripDriverConfig::SECONDS:
            cfg_->set_file_size(ADC_SAMPLING_FREQ * cfg_->file_size());
            cfg_->set_file_size_units(DuripDriverConfig::SAMPLES);
            break;
        case DuripDriverConfig::MICROSECONDS:
            cfg_->set_file_size((ADC_SAMPLING_FREQ * cfg_->file_size()) / MICROSECONDS_PER_SECOND);
            cfg_->set_file_size_units(DuripDriverConfig::SAMPLES);
            break;
    }

    std::cout << "File size is (in samples): " << cfg_->file_size() << std::endl;

    cfg_->set_file_write_directory(
        cfg_->file_write_directory() + "/DURIP_" +
        boost::posix_time::to_iso_string(boost::posix_time::second_clock::universal_time()));

    std::cout << "Writing files to directory: " << cfg_->file_write_directory() << std::endl;

    if (!boost::filesystem::create_directory(cfg_->file_write_directory()))
        throw(std::runtime_error("Could not create directory: " + cfg_->file_write_directory()));

    if (cfg_->gain() != prior_cfg_->gain())
    {
        std::cout << "Changing gain setting to: " << cfg_->gain() << std::endl;

        // power cycle array to reset gain
        const uint32_t ARRAY_ON_MASK = 0x0100, ARRAY_OFF_MASK = 0x0000;
        check(DM7820_StdIO_Set_Output(board_, DM7820_STDIO_PORT_2, ARRAY_OFF_MASK));
        sleep(1);
        check(DM7820_StdIO_Set_Output(board_, DM7820_STDIO_PORT_2, ARRAY_ON_MASK));
        sleep(1);

        for (int i = 0; i < cfg_->gain(); ++i)
        {
            const uint32_t CFG_HIGH = 0x0300, CFG_LOW = 0x0100;
            check(DM7820_StdIO_Set_Output(board_, DM7820_STDIO_PORT_2, CFG_HIGH));
            usleep(60000); // same as in the original LabVIEW
            check(DM7820_StdIO_Set_Output(board_, DM7820_STDIO_PORT_2, CFG_LOW));
            std::cout << "sent cfg pulse: " << i << std::endl;
        }
    }

    sleep(1);

    gettimeofday(&cfg_time_set_, 0);

    cfg_processed_ = true;
}

DM7820DuripController* DM7820DuripController::get()
{
    if (!inst_)
        inst_.reset(new DM7820DuripController);

    return inst_.get();
}

DM7820DuripController* DM7820DuripController::reset()
{
    // make sure the other DM7820DuripController
    // gets deleted first
    inst_.reset();

    inst_.reset(new DM7820DuripController);
    return inst_.get();
}

void DM7820DuripController::check(DM7820_Error error)
{
    if (error)
    {
        std::stringstream ss;
        ss << "Failed with DM7820 error number: " << error;
        throw(std::runtime_error(ss.str()));
    }
}

L1Buffer* DM7820DuripController::add_l1_buffer()
{
    l1_buffers_.push_back(L1Buffer());
    L1Buffer* new_buffer = &l1_buffers_.back();
    new_buffer->data.reset(new uint16_t[L1_BUFFER_SIZE]);
    new_buffer->time.tv_sec = 0;
    new_buffer->time.tv_usec = 0;

    return new_buffer;
}

DM7820DuripController::DM7820DuripController() : minor_number_(0)
{
    std::cout << "Opening device with minor number " << minor_number_ << std::endl;
    check(DM7820_General_Open_Board(minor_number_, &board_));

    std::cout << "Resetting device ..." << std::endl;
    check(DM7820_General_Reset(board_));

    std::cout << "Disabling FIFO 1 empty interrupt ..." << std::endl;
    check(DM7820_General_Enable_Interrupt(board_, DM7820_INTERRUPT_FIFO_1_EMPTY, 0x00));

    std::cout << "Disabling FIFO 1 ..." << std::endl;
    check(DM7820_FIFO_Enable(board_, DM7820_FIFO_QUEUE_1, 0x00));

    std::cout << "Setting strobe signal 1 to input ..." << std::endl;
    check(DM7820_StdIO_Strobe_Mode(board_, DM7820_STDIO_STROBE_1, 0x00));

    std::cout << "Setting port 2 output ..." << std::endl;
    const uint32_t ARRAY_ON_CFG_MASK = 0x0300; // port 2, bits 8 & 9
    check(DM7820_StdIO_Set_IO_Mode(board_, DM7820_STDIO_PORT_2, ARRAY_ON_CFG_MASK,
                                   DM7820_STDIO_MODE_OUTPUT));

    std::cout << "Setting FIFO 1 input clock to strobe 1 ..." << std::endl;
    check(
        DM7820_FIFO_Set_Input_Clock(board_, DM7820_FIFO_QUEUE_1, DM7820_FIFO_INPUT_CLOCK_STROBE_1));

    std::cout << "Setting FIFO 1 output clock to PCI read ..." << std::endl;
    check(DM7820_FIFO_Set_Output_Clock(board_, DM7820_FIFO_QUEUE_1,
                                       DM7820_FIFO_OUTPUT_CLOCK_PCI_READ));

    std::cout << "Setting FIFO 1 data input to port 1 ..." << std::endl;
    check(DM7820_FIFO_Set_Data_Input(board_, DM7820_FIFO_QUEUE_1, DM7820_FIFO_1_DATA_INPUT_PORT_1));

    std::cout << "Setting FIFO 1 DREQ source ..." << std::endl;
    check(DM7820_FIFO_Set_DMA_Request(board_, DM7820_FIFO_QUEUE_1, DM7820_FIFO_DMA_REQUEST_READ));

    std::cout << "Configuring Port 1 ..." << std::endl;
    check(DM7820_StdIO_Set_IO_Mode(board_, DM7820_STDIO_PORT_1, 0x0000, /* should be 0xffff? */
                                   DM7820_STDIO_MODE_INPUT));

    std::cout << "Initializing DMA 1 ..." << std::endl;
    check(DM7820_FIFO_DMA_Initialize(board_, DM7820_FIFO_QUEUE_1, L0_BUFFER_NUM, L0_BUFFER_SIZE));

    std::cout << "Configuring DMA 1 ..." << std::endl;
    check(DM7820_FIFO_DMA_Configure(board_, DM7820_FIFO_QUEUE_1, DM7820_DMA_DEMAND_ON_DM7820_TO_PCI,
                                    L0_BUFFER_SIZE));

    // std::cout << "Trying to create a buffer of size: " << L0_BUFFERS_TOTAL_SIZE/2 << std::endl;
    // check(DM7820_FIFO_DMA_Create_Buffer(&temp_buf_, L0_BUFFERS_TOTAL_SIZE / 2));
    //

    // Block all signals for background threads.
    sigset_t new_mask;
    sigfillset(&new_mask);
    sigset_t old_mask;
    pthread_sigmask(SIG_BLOCK, &new_mask, &old_mask);

    std::cout << "Starting L0->L1 dump thread ..." << std::endl;
    active_ = true;
    l0_to_l1_dump_ = boost::thread(&DM7820DuripController::flush_l0_buffer_to_l1);

    std::cout << "Installing user ISR ..." << std::endl;
    check(DM7820_General_InstallISR(board_, (void*)ISR));

    std::cout << "Setting ISR priority ..." << std::endl;
    check(DM7820_General_SetISRPriority(board_, 99));

    // Restore previous signals.
    pthread_sigmask(SIG_SETMASK, &old_mask, 0);

    /* turn on array  */
    std::cout << "Turning on array." << std::endl;
    const uint32_t ARRAY_ON_MASK = 0x0100;
    check(DM7820_StdIO_Set_Output(board_, DM7820_STDIO_PORT_2, ARRAY_ON_MASK));

    std::cout << "Enabling FIFO 1 ..." << std::endl;
    check(DM7820_FIFO_Enable(board_, DM7820_FIFO_QUEUE_1, 0xFF));

    std::cout << "Enabling and Starting DMA 1 ..." << std::endl;
    check(DM7820_FIFO_DMA_Enable(board_, DM7820_FIFO_QUEUE_1, 0xFF, 0xFF));

    // check buffer overflow condition to clear it
    // (as we may be expected to overflow once initially before things get rolling)
    uint8_t buffer_overflow = 1;
    DM7820_FIFO_Get_Status(board_, DM7820_FIFO_QUEUE_1, DM7820_FIFO_STATUS_OVERFLOW,
                           &buffer_overflow);
}

DM7820DuripController::~DM7820DuripController()
{
    std::cout << "Turning off array ..." << std::endl;
    uint32_t ARRAY_OFF_MASK = 0x0000;
    check(DM7820_StdIO_Set_Output(board_, DM7820_STDIO_PORT_2, ARRAY_OFF_MASK));

    std::cout << "Waiting for L0->L1 dump thread to join ..." << std::endl;
    active_ = false;
    l0_to_l1_dump_.join();

    std::cout << "Removing user ISR ..." << std::endl;
    check(DM7820_General_RemoveISR(board_));

    // required to avoid kernel panic the next time we start due to interrupt handler getting called!!
    std::cout << "Resetting device ..." << std::endl;
    check(DM7820_General_Reset(board_));

    // call select until we timeout to make sure we catch any stray interrupts still banging around
    //    int retval = -1;
    //while(retval != 0)
    // {
    //    fd_set exception_fds;
    //    fd_set read_fds;
    //    timeval timeout;
    //    timeout.tv_sec = 0;
    //    timeout.tv_usec = 500000;

    //    retval = select((board_->file_descriptor) + 1,
    //                    &read_fds, NULL, &exception_fds, &timeout);
    //    if(retval != 0)
    //        std::cout << "select returned non-zero value " << retval << std::endl;
    // }

    std::cout << "Closing device ..." << std::endl;
    check(DM7820_General_Close_Board(board_));

    // wait for board to close...this is even in RTD's examples?!
    sleep(1);
}

void DM7820DuripController::do_work()
{
    if (!inst_)
        throw(std::runtime_error("Must start driver before calling do_work()"));

    if (!cfg_processed_)
        process_cfg();

    // check buffer overflow condition
    uint8_t buffer_overflow = 1;
    DM7820_FIFO_Get_Status(board_, DM7820_FIFO_QUEUE_1, DM7820_FIFO_STATUS_OVERFLOW,
                           &buffer_overflow);

    if (buffer_overflow != 0)
    {
        std::cerr << "WARNING: buffer overflow on RTD DM7820. Make sure we have enough CPU cycles "
                     "to copy all data off."
                  << std::endl;
        reset();
    }

    // check if we have buffered enough to write a file (-1 to buffers size because we may not start
    // at the beginning of a L1 buffer due to the synch offset)
    if (l1_buffers_size() > 0 && (l1_buffers_size() - 1) * L1_BUFFER_SIZE >=
                                     cfg_->file_size() * WORDS_PER_SAMPLE * BYTES_PER_WORD)
    {
        std::cout << "Enough to write a file. Size of buffers list: " << l1_buffers_size()
                  << ", size of L1 buffer: " << L1_BUFFER_SIZE
                  << ", offset (words): " << l1_buffer_offset_ << std::endl;

        // find the offset

        bool found_sync = find_sync();
        if (!found_sync)
        {
            std::cout << "Warning: exhausted all buffers searching for a sync value! Check that "
                         "the hardware is working properly..."
                      << std::endl;
            return;
        }

        const boost::shared_array<uint16_t>& data = l1_buffers_.begin()->data;
        std::cout << "Found sync at offset: " << l1_buffer_offset_
                  << ", next few words: " << std::hex << data[l1_buffer_offset_] << " "
                  << data[l1_buffer_offset_ + 1] << " " << data[l1_buffer_offset_ + 2] << " "
                  << data[l1_buffer_offset_ + 3] << std::dec << std::endl;

        std::stringstream aco_file_name;
        aco_file_name << cfg_->file_write_directory() << "/"
                      << boost::format(cfg_->file_name_format_acoustic()) % cfg_->file_index();

        std::stringstream nas_file_name;
        nas_file_name << cfg_->file_write_directory() << "/"
                      << boost::format(cfg_->file_name_format_non_acoustic()) % cfg_->file_index();

        std::deque<L1Buffer>::const_iterator start_iterator = l1_buffers_.begin();
        const int FILE_SIZE_BYTES = cfg_->file_size() * WORDS_PER_SAMPLE * BYTES_PER_WORD;

        write_file(aco_file_name.str(), nas_file_name.str(), start_iterator, l1_buffer_offset_,
                   cfg_->file_size());

        signal_new_file(cfg_->file_index(), aco_file_name.str());

        boost::mutex::scoped_lock lock(l1_buffers_mutex_);
        // trash these buffers!
        std::deque<L1Buffer>::iterator start = l1_buffers_.begin();
        std::deque<L1Buffer>::iterator end = start + FILE_SIZE_BYTES / L1_BUFFER_SIZE + 1;
        l1_buffers_.erase(start, end - 1);
        cfg_->set_file_index(cfg_->file_index() + 1);
    }
}

bool DM7820DuripController::find_sync()
{
    std::deque<L1Buffer>::const_iterator it_buffer = l1_buffers_.begin();
    boost::shared_array<uint16_t> data = it_buffer->data;

    bool found_sync = false;
    while (!found_sync)
    {
        for (; (l1_buffer_offset_ < L1_BUFFER_SIZE / BYTES_PER_WORD); ++l1_buffer_offset_)
        {
            if (data[l1_buffer_offset_] == SYNC0)
            {
                if (l1_buffer_offset_ + 1 < L1_BUFFER_SIZE / BYTES_PER_WORD)
                {
                    if (data[l1_buffer_offset_ + 1] == SYNC1)
                    {
                        found_sync = true;
                        break;
                    }
                }
                else
                {
                    std::cout << "Sync values split over buffer boundary. Found SYNC0, assuming "
                                 "SYNC1 is correct"
                              << std::endl;
                    found_sync = true;
                    break;
                }
            }
        }
        if (!found_sync)
        {
            boost::mutex::scoped_lock lock(l1_buffers_mutex_);
            std::cout << "Warning: searched an entire L1 buffer for sync value and did not find "
                         "one. Discarding buffer and continuing..."
                      << std::endl;
            l1_buffers_.pop_front();
            if (l1_buffers_.size() == 0)
                break;

            it_buffer = l1_buffers_.begin();
            data = it_buffer->data;
        }
    }
    return found_sync;
}

// runs in a separate thread launched by us
void DM7820DuripController::flush_l0_buffer_to_l1()
{
    while (active_)
    {
        if (l0_copy_ready_)
        {
            // grab the time
            timeval current_time;
            gettimeofday(&current_time, 0);

            // lock the l1 buffers
            boost::mutex::scoped_lock lock(l1_buffers_mutex_);
            L1Buffer* new_buffer = add_l1_buffer();
            new_buffer->time = current_time;

            // back off the time to when the L0 buffer was read off the DM7820
            int microseconds_prior = L0_BUFFER_MICROSEC_DURATION * L0_BUFFER_NUM / 2;
            subtract_microseconds(&new_buffer->time, microseconds_prior);

            // read the L0 buffers that have completed transfer into a new L1 buffer

            std::cout << current_time.tv_sec << "." << std::setw(6) << std::setfill('0')
                      << current_time.tv_usec << " DMA L0 buffer number: " << interrupts_ << " @ "
                      << new_buffer->time.tv_sec << "." << std::setw(6) << std::setfill('0')
                      << new_buffer->time.tv_usec << std::endl;

            DM7820_FIFO_DMA_Read(board_, DM7820_FIFO_QUEUE_1, new_buffer->data.get(),
                                 L0_BUFFER_NUM / 2);

            // std::cout << "Data written to file ... " << std::endl;
            l0_copy_ready_ = false;
        }

        usleep(L0_BUFFER_MICROSEC_DURATION / 2);
    }
}

// runs in a separate thread launched by the RTD driver
void DM7820DuripController::ISR(int status)
{
    /*
     * If this ISR is called that means a DMA transfer has completed.
     */

    if (status)
    {
        interrupts_++;
        if (interrupts_ % (L0_BUFFER_NUM / 2) == 0)
            l0_copy_ready_ = true;
    }
}

void DM7820DuripController::subtract_microseconds(timeval* tv, int ms)
{
    if (tv->tv_usec < ms)
    {
        // occurred in previous whole second
        tv->tv_sec -= 1;
        tv->tv_usec += MICROSECONDS_PER_SECOND - ms;
    }
    else
    {
        // occurred in this whole second
        tv->tv_usec -= ms;
    }
}

void DM7820DuripController::write_file(const std::string& aco_file_name,
                                       const std::string& nas_file_name,
                                       std::deque<L1Buffer>::const_iterator l1_iterator,
                                       int start_offset, int number_samples)
{
    // for debugging
    std::string debug_file_name = aco_file_name + ".debug";
    FILE* debug_file = nullptr;

    if (cfg_->write_debug_file())
        debug_file = fopen(debug_file_name.c_str(), "w");

    FILE* nas_file;
    nas_file = fopen(nas_file_name.c_str(), "w");

    int file_size = 2 * sizeof(uint32_t)                                        // timestamp
                    + number_samples * NUMBER_ARRAY_HYDROPHONE * sizeof(float); // data
    std::cout << "Acoustic file size is: " << file_size << std::endl;

    // create an empty file of the write size
    int fd = open(aco_file_name.c_str(), O_CREAT | O_RDWR | O_TRUNC, S_IRUSR | S_IWUSR | S_IRGRP);
    if (fd < 0 || lseek(fd, file_size - 1, SEEK_SET) < 0 || write(fd, "", 1) != 1)
        throw(std::runtime_error("Failed to create file: " + aco_file_name));

    void* mapped_file = mmap(0, file_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);

    if (mapped_file == MAP_FAILED)
    {
        std::cout << "Memory mapping failed: errno: " << errno << std::endl;
        throw(std::runtime_error("Failed to memory map file located at: " + aco_file_name));
    }

    std::cout << "Mapped file is at: " << mapped_file << std::endl;

    // I thought we might want the timestamp in the ACO file, but it's available in the NAS file
    // uint32_t* timestamp_start_location = (uint32_t*)mapped_file;
    // *timestamp_start_location = l1_iterator->time.tv_sec;
    // *(timestamp_start_location+1) = l1_iterator->time.tv_usec;
    // float* write_data_start_location = (float*)(timestamp_start_location+2);

    float* write_data_start_location = (float*)mapped_file;

    // consume the buffered data
    int read_current_offset = start_offset;
    boost::shared_array<uint16_t> data = l1_iterator->data;

    // Non-AcouStic
    NASSample nas_sample;
    int nas_decimation = (ADC_SAMPLING_FREQ / cfg_->non_acoustic_frequency());

    fprintf(nas_file, "%lf\n",
            static_cast<double>(l1_iterator->time.tv_sec) + l1_iterator->time.tv_usec / 1e6);
    fprintf(nas_file, "%ld\n", 0l /*frame_count_save??*/);
    fprintf(nas_file, "%d\n", NUM_NAD_SENSORS);
    fprintf(nas_file, "%d\n", number_samples / nas_decimation);
    fprintf(nas_file, "%lf\n", 0.0 /* avg_frame_time_incr * (double)nas_decimation_factor ?? */);
    fprintf(nas_file, "%d\n", nas_decimation);

    for (int i = 0; i < number_samples * WORDS_PER_SAMPLE; ++i, ++read_current_offset)
    {
        // check if it's time for the next buffer
        if (read_current_offset >= L1_BUFFER_SIZE / BYTES_PER_WORD)
        {
            ++l1_iterator;
            data = l1_iterator->data;
            read_current_offset = 0;
        }

        int word_in_sample = (i % WORDS_PER_SAMPLE);
        int sample = i / WORDS_PER_SAMPLE;

        bool is_nas_write = (sample % nas_decimation) == 0;

        switch (word_in_sample)
        {
            case INDEX_SYNC0:
                if (data[read_current_offset] != SYNC0)
                {
                    std::stringstream e;
                    e << "Bad synchronization value in file sample " << sample << ": expecting "
                      << std::hex << SYNC0 << ", got: " << data[read_current_offset];
                    // throw(std::runtime_error(e.str()));
                    std::cerr << e.str() << std::endl;
                }
                break;
            case INDEX_SYNC1:
                if (data[read_current_offset] != SYNC1)
                {
                    std::stringstream e;
                    e << "Bad synchronization value in file sample " << sample << ": expecting "
                      << std::hex << SYNC1 << ", got: " << data[read_current_offset];
                    //throw(std::runtime_error(e.str()));
                    std::cerr << e.str() << std::endl;
                }
                break;

            case INDEX_DEPTH_AFT:
                if (!is_nas_write)
                    break;
                nas_sample.set_depth_aft(0.10783 * data[read_current_offset] - 85.0);
                break;
            case INDEX_HEADING_FORWARD:
                if (!is_nas_write)
                    break;
                nas_sample.set_hdg_fore(data[read_current_offset] / 182.04);
                break;
            case INDEX_TEMP_FORWARD:
                if (!is_nas_write)
                    break;
                nas_sample.set_temp_fore(data[read_current_offset] / 72.82 - 273);
                break;
            case INDEX_PITCH_FORWARD:
                if (!is_nas_write)
                    break;
                nas_sample.set_pitch_fore(static_cast<int>(data[read_current_offset]) / 182.04);
                break;
            case INDEX_HEADING_AFT:
                if (!is_nas_write)
                    break;
                nas_sample.set_hdg_aft(data[read_current_offset] / 182.04);
                break;
            case INDEX_TEMP_AFT:
                if (!is_nas_write)
                    break;
                nas_sample.set_temp_aft(data[read_current_offset] / 72.82 - 273);
                break;
            case INDEX_PITCH_AFT:
                if (!is_nas_write)
                    break;
                nas_sample.set_pitch_aft(static_cast<int>(data[read_current_offset]) / 182.04);
                break;
            case INDEX_GAIN_CAL_STATUS:
            {
                unsigned reported_gain =
                    data[read_current_offset] % (DuripDriverConfig::GAIN_SETTING_MAX + 1);
                if (sample == 0)
                {
                    // check to make sure we're in the right state but only on the first sample
                    timeval current_time = l1_iterator->time;
                    subtract_microseconds(&current_time, ALLOWED_GAIN_STATE_SKEW_MICROSECONDS);

                    std::cout << current_time.tv_sec << "." << std::setw(6) << std::setfill('0')
                              << current_time.tv_usec << " Checking reported gain of "
                              << reported_gain << std::endl;

                    if (current_time > cfg_time_set_)
                    {
                        if (static_cast<unsigned>(cfg_->gain()) != reported_gain)
                        {
                            std::cout << "Warning: bad gain setting report: " << reported_gain
                                      << ", should be " << cfg_->gain() << std::endl;

                            // prior_cfg_->set_gain(static_cast<DuripDriverConfig::GainSetting>((cfg_->gain() + 1) % (DuripDriverConfig::GAIN_SETTING_MAX+1)));
                            // process_cfg();
                        }
                        else
                        {
                            std::cout << "Gain setting ok: " << reported_gain << std::endl;
                        }
                    }
                }
                if (!is_nas_write)
                    break;
                nas_sample.set_gain_status(reported_gain);
                break;
            }
            case INDEX_ERROR_STATUS:
            {
                if (!is_nas_write)
                    break;
                nas_sample.set_error_status(data[read_current_offset]);

                // tes: COPIED FROM durip_socket_receiver (SAIC)
                fprintf(nas_file, "%d\n", sample / nas_decimation + 1);
                fprintf(nas_file, "%8.4f %8.4f %8.4f 0.0\n", // Hdg1, Pitch1, Temp1, 0.0
                        nas_sample.hdg_fore(), nas_sample.pitch_fore(), nas_sample.temp_fore());
                fprintf(nas_file, "%8.4f %8.4f %8.4f %8.4f\n", // Hdg2, Pitch2, Temp2, Depth2
                        nas_sample.hdg_aft(), nas_sample.pitch_aft(), nas_sample.temp_aft(),
                        nas_sample.depth_aft());
                // tes: end COPIED FROM durip_socket_receiver (SAIC)

                double base_time =
                    static_cast<double>(l1_iterator->time.tv_sec) + l1_iterator->time.tv_usec / 1e6;

                nas_sample.set_time(base_time + sample * 1.0 / ADC_SAMPLING_FREQ);

                signal_nas_data(nas_sample);

                // I thought to output the gain status and error status to the NAS file, but
                // will defer to when we have a new HDF5 format

                // fprintf (nas_file, "%u %u\n",  // gain, error codes
                //          nas_sample.gain_status(),
                //          nas_sample.error_status());
            }
            break;

                // hydrophone
            default:
                // first hydrophone == 0
                int hydrophone = word_in_sample - INDEX_HYD0;

                // cast to signed 16 bit word (2's complement)
                // then cast to float (should preserve value)
                float micropascal_value =
                    static_cast<float>(static_cast<int16_t>(data[read_current_offset]));
                switch (cfg_->gain())
                {
                    case DuripDriverConfig::GAIN_0DB:
                    case DuripDriverConfig::GAIN_0DB_SELF_TEST: micropascal_value *= 45770.0; break;

                    case DuripDriverConfig::GAIN_6DB:
                    case DuripDriverConfig::GAIN_6DB_SELF_TEST: micropascal_value *= 22880.0; break;

                    case DuripDriverConfig::GAIN_12DB:
                    case DuripDriverConfig::GAIN_12DB_SELF_TEST:
                        micropascal_value *= 11440.0;
                        break;

                    case DuripDriverConfig::GAIN_18DB:
                    case DuripDriverConfig::GAIN_18DB_SELF_TEST: micropascal_value *= 5721.0; break;
                }

                // write it to the correct place

                *(write_data_start_location + hydrophone * number_samples + sample) =
                    micropascal_value;
                break;
        }

        // for debugging
        if (cfg_->write_debug_file())
            fwrite(&data[read_current_offset], sizeof(uint16_t), 1, debug_file);
    }

    munmap(mapped_file, file_size);
    close(fd);

    if (cfg_->write_debug_file())
        fclose(debug_file);

    fclose(nas_file);
}

bool operator>(timeval a, timeval b)
{
    return (a.tv_sec > b.tv_sec || (a.tv_sec == b.tv_sec && a.tv_usec > b.tv_usec));
}

} // namespace durip
} // namespace sonar
} // namespace lamss
