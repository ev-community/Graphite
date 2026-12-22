
// Copyright (c) 2020 Tom Hancocks
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

#include "libGraphite/rsrc/macbinary.hpp"
#include "libGraphite/encoding/macroman/macroman.hpp"

// Header of 128 bytes
// Data Fork (if it has one), padded with nulls to a multiple of 128 bytes
// Resource Fork (if it has one), padded with nulls to a multiple of 128 bytes
// Supports MacBinary II and III

const uint64_t HEADER_SIZE = 128;

auto graphite::rsrc::macbinary::check(const std::shared_ptr<graphite::data::reader> &reader) -> bool
{
    if (reader->size() < HEADER_SIZE) {
        return false;
    }
    if (reader->read_byte(0, graphite::data::reader::mode::peek) != 0) {
        return false;
    }

    auto version = reader->read_byte(122, graphite::data::reader::mode::peek);
    if (version == 0) {
        if (reader->read_long(102, graphite::data::reader::mode::peek) != 'mBIN') {
            return false;
        }
    } else if (version != 129 && version != 130) {
        return false;
    }

    // CRC-16/XMODEM over header bytes 0–123
    std::uint16_t crc = 0;
    for (int i = 0; i < 124; ++i) {
        crc ^= reader->read_byte(i, graphite::data::reader::mode::peek) << 8;
        for (int bit = 0; bit < 8; ++bit)
        {
            crc = (crc & 0x8000)
                ? static_cast<std::uint16_t>((crc << 1) ^ 0x1021)
                : static_cast<std::uint16_t>(crc << 1);
        }
    }
    std::uint16_t stored = reader->read_short(124, graphite::data::reader::mode::peek);
    if (stored != crc) {
        return false;
    }
    return true;
}

auto graphite::rsrc::macbinary::length(const std::shared_ptr<graphite::data::reader> &reader) -> uint32_t
{
    auto data_length = reader->read_long(83, graphite::data::reader::mode::peek);

    auto resource_length = reader->read_long(87, graphite::data::reader::mode::peek);

    auto second_header_length = (std::uint64_t(reader->read_byte(120, graphite::data::reader::mode::peek)) << 8) | reader->read_byte(121, graphite::data::reader::mode::peek);

    auto data_offset = HEADER_SIZE + (((second_header_length + 127) / 128) * 128);

    auto resource_offset = data_offset + (((data_length + 127) / 128) * 128);

    if ((resource_offset + resource_length) > reader->size()) {
        throw std::runtime_error("MacBinary resource extends beyond the end of the file");
    }

    // Read to resource
    reader->set_position(resource_offset);
    return resource_length;
}
