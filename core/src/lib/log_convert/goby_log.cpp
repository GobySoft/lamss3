// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

#include "goby_log.h"

#include <chrono>
#include <limits>
#include <stdexcept>

#include <boost/crc.hpp>

namespace lamss::core::log_convert::goby_log
{
namespace
{
const std::string magic{"GBY3"};
constexpr std::uint16_t scheme_group_index{0xFFFF};
constexpr std::uint16_t scheme_type_index{0xFFFE};
constexpr int fixed_bytes{2 + 2 + 2 + 4}; // scheme, group, type, crc
constexpr int timestamp_bytes{8};

template <typename U> U from_net(const std::string& s, std::size_t pos = 0)
{
    U u{0};
    for (std::size_t i = 0; i < sizeof(U); ++i)
        u = static_cast<U>((u << 8) | static_cast<unsigned char>(s[pos + i]));
    return u;
}

template <typename U> std::string to_net(U u)
{
    std::string s(sizeof(U), '\0');
    for (std::size_t i = 0; i < sizeof(U); ++i)
        s[i] = static_cast<char>((u >> (8 * (sizeof(U) - 1 - i))) & 0xFF);
    return s;
}

std::uint64_t to_micros(goby::time::SystemClock::time_point t)
{
    return std::chrono::duration_cast<std::chrono::microseconds>(t.time_since_epoch()).count();
}
} // namespace

Reader::Reader(const std::string& path) : path_(path), in_(path, std::ios::binary)
{
    if (!in_)
        throw std::runtime_error(path + ": cannot open");
    std::string version(4, '\0');
    if (!in_.read(&version[0], 4))
        throw std::runtime_error(path + ": too short for a .goby log");
    if (version == magic)
        throw std::runtime_error(path + ": .goby log version 1 is not supported");
    version_ = static_cast<int>(from_net<std::uint32_t>(version));
    if (version_ < 2 || version_ > 0xFF)
        throw std::runtime_error(path + ": not a .goby log (version " + std::to_string(version_) +
                                 ")");
}

std::optional<Record> Reader::next()
{
    for (;;)
    {
        const std::uint64_t offset = in_.tellg();
        std::string header(magic.size() + 4, '\0');
        in_.read(&header[0], header.size());
        if (in_.gcount() == 0)
            return std::nullopt;
        auto where = [&]() { return path_ + " at byte " + std::to_string(offset); };
        if (static_cast<std::size_t>(in_.gcount()) != header.size())
            throw std::runtime_error(where() + ": truncated entry");
        if (header.compare(0, magic.size(), magic) != 0)
            throw std::runtime_error(where() + ": no entry starts here");

        const auto size = from_net<std::uint32_t>(header, magic.size());
        const int fixed = fixed_bytes + (version_ >= 3 ? timestamp_bytes : 0);
        if (size < static_cast<std::uint32_t>(fixed))
            throw std::runtime_error(where() + ": entry size " + std::to_string(size) +
                                     " is too small");
        std::string body(size, '\0');
        in_.read(&body[0], size);
        if (static_cast<std::uint32_t>(in_.gcount()) != size)
            throw std::runtime_error(where() + ": truncated entry");

        boost::crc_32_type crc;
        crc.process_bytes(header.data(), header.size());
        crc.process_bytes(body.data(), size - 4);
        if (crc.checksum() != from_net<std::uint32_t>(body, size - 4))
            throw std::runtime_error(where() + ": bad CRC");

        Record r;
        r.offset = offset;
        const auto scheme = from_net<std::uint16_t>(body, 0);
        const auto group_index = from_net<std::uint16_t>(body, 2);
        const auto type_index = from_net<std::uint16_t>(body, 4);
        std::size_t pos = 6;
        if (version_ >= 3)
        {
            r.time = goby::time::SystemClock::time_point(
                std::chrono::microseconds(from_net<std::uint64_t>(body, pos)));
            pos += timestamp_bytes;
        }
        std::string data = body.substr(pos, size - pos - 4);

        if (scheme == scheme_group_index || scheme == scheme_type_index)
        {
            if (data.size() < 2)
                throw std::runtime_error(where() + ": malformed index entry");
            const int indexed_scheme = from_net<std::uint16_t>(data, 0);
            if (scheme == scheme_group_index)
                groups_[indexed_scheme][group_index] = data.substr(2);
            else
                types_[indexed_scheme][type_index] = data.substr(2);
            continue;
        }

        r.scheme = scheme;
        auto lookup = [&](auto& table, std::uint16_t i, const char* what)
        {
            auto it = table[scheme].find(i);
            if (it == table[scheme].end())
                throw std::runtime_error(where() + ": no " + what + " for index " +
                                         std::to_string(i));
            return it->second;
        };
        r.group = lookup(groups_, group_index, "group");
        r.type = lookup(types_, type_index, "type");
        r.data = std::move(data);
        return r;
    }
}

Writer::Writer(const std::string& path) : path_(path), out_(path, std::ios::binary | std::ios::trunc)
{
    if (!out_)
        throw std::runtime_error(path + ": cannot write");
    const auto version = to_net<std::uint32_t>(current_version);
    out_.write(version.data(), version.size());
}

std::uint16_t Writer::index(std::map<int, std::map<std::string, std::uint16_t>>& table,
                            std::uint16_t& next, bool is_group, int scheme, const std::string& name,
                            goby::time::SystemClock::time_point time)
{
    auto it = table[scheme].find(name);
    if (it != table[scheme].end())
        return it->second;
    if (next == std::numeric_limits<std::uint16_t>::max())
        throw std::runtime_error(path_ + ": too many distinct groups or types for one log");
    const auto i = next++;
    table[scheme][name] = i;
    write_record(is_group ? scheme_group_index : scheme_type_index, is_group ? i : 0,
                 is_group ? 0 : i, time, to_net<std::uint16_t>(scheme) + name);
    return i;
}

void Writer::write(int scheme, const std::string& group, const std::string& type,
                   goby::time::SystemClock::time_point time, const std::string& data)
{
    if (scheme < 0 || scheme >= scheme_type_index)
        throw std::runtime_error("scheme " + std::to_string(scheme) +
                                 " cannot be written to a .goby log");
    const auto g = index(groups_, next_group_, true, scheme, group, time);
    const auto t = index(types_, next_type_, false, scheme, type, time);
    write_record(scheme, g, t, time, data);
}

void Writer::write_record(std::uint16_t scheme, std::uint16_t group_index,
                          std::uint16_t type_index, goby::time::SystemClock::time_point time,
                          const std::string& data)
{
    const std::uint32_t size = fixed_bytes + timestamp_bytes + data.size();
    std::string header = magic + to_net(size) + to_net(scheme) + to_net(group_index) +
                         to_net(type_index) + to_net<std::uint64_t>(to_micros(time));
    boost::crc_32_type crc;
    crc.process_bytes(header.data(), header.size());
    crc.process_bytes(data.data(), data.size());
    const auto checksum = to_net<std::uint32_t>(crc.checksum());
    out_.write(header.data(), header.size());
    out_.write(data.data(), data.size());
    out_.write(checksum.data(), checksum.size());
    if (!out_)
        throw std::runtime_error(path_ + ": write failed");
}

void Writer::close()
{
    out_.close();
    if (out_.fail())
        throw std::runtime_error(path_ + ": write failed");
}

} // namespace lamss::core::log_convert::goby_log
