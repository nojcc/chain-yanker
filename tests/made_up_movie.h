// Makes Sofdec movies from computed video and sound, for the tests. Each macroblock of their pictures has a colour of
// its own, which says where it belongs.
#ifndef TESTS_MADE_UP_MOVIE_H
#define TESTS_MADE_UP_MOVIE_H

#include <algorithm>
#include <array>
#include <vector>

#include "made_up_game.h"
#include "made_up_sound.h"
#include "made_up_video.h"
#include "ps2host/mpeg.h"

// Brightness, blue and red.
inline std::array<int, 3> MovieColour(int picture, int column, int row) {
    return {32 + (picture * 37 + column * 11 + row * 53) % 192, 64 + (picture * 29 + row * 17) % 128,
            64 + (picture * 13 + column * 23) % 128};
}

// What the library makes of that: the colour of all the block's pixels.
inline uint32_t MoviePixel(int picture, int column, int row) {
    const std::array<int, 3> colour = MovieColour(picture, column, row);
    std::array<unsigned char, 256> brightness, blue, red;
    brightness.fill(static_cast<unsigned char>(colour[0]));
    blue.fill(static_cast<unsigned char>(colour[1]));
    red.fill(static_cast<unsigned char>(colour[2]));
    std::array<unsigned int, 256> pixels;
    Ps2Host::ConvertMpegPicture({16, 16, brightness.data(), blue.data(), red.data(), 1, 1}, pixels.data(), 16);
    return pixels[0];
}

// Every third picture comes ahead of the two that are shown before it, as in most movies.
inline Bytes MakeMovieVideo(int width, int height, int pictures) {
    const MadeUp::VideoFormat format = {width, height};
    MadeUp::VideoWriter writer(format);
    const auto write = [&](int number, MadeUp::PictureType type) {
        MadeUp::Picture picture;
        picture.type = type;
        picture.place = number;
        for (int row = 0; row < format.Rows(); row++) {
            for (int column = 0; column < format.Columns(); column++) {
                const std::array<int, 3> colour = MovieColour(number, column, row);
                MadeUp::Macroblock block;
                block.isIntra = true;
                for (int i = 0; i < 6; i++) {
                    block.blocks[i][0] = colour[i < 4 ? 0 : i - 3];
                }
                picture.macroblocks.push_back(block);
            }
        }
        writer.Write(picture);
    };
    write(0, MadeUp::kIntra);
    for (int last = 0; last < pictures - 1;) {
        const int next = std::min(last + 3, pictures - 1);
        write(next, MadeUp::kPredicted);
        for (int i = last + 1; i < next; i++) {
            write(i, MadeUp::kBidirectional);
        }
        last = next;
    }
    writer.End();
    return writer.bytes;
}

// Puts both into packets, in sectors of 2,048 bytes. The headers of the packets take turns with all that the format
// allows. With isUneven, the packets don't start where a sector does.
inline Bytes MakeMovie(const Bytes& video, const Bytes& sound, bool isUneven = false) {
    const std::vector<Bytes> headers = {{0x40, 0x04, 0x21, 0, 1, 0, 1},
                                        {0x60, 0x2E, 0x31, 0, 1, 0, 1, 0x11, 0, 1, 0, 1},
                                        {0x0F},
                                        {0xFF, 0xFF, 0xFF, 0x0F},
                                        {0x31, 0, 1, 0, 1, 0x11, 0, 1, 0, 1}};
    Bytes data;
    const auto add = [&data](const Bytes& bytes) { data.insert(data.end(), bytes.begin(), bytes.end()); };
    const auto addPacket = [&](int code, const Bytes& header, const unsigned char* from, size_t size) {
        const size_t length = header.size() + size;
        add({0, 0, 1, static_cast<unsigned char>(code), static_cast<unsigned char>(length >> 8),
             static_cast<unsigned char>(length)});
        add(header);
        data.insert(data.end(), from, from + size);
    };
    const auto fill = [&] {
        const size_t rest = isUneven ? 0 : (2048 - data.size() % 2048) % 2048;
        if (rest >= 7) { // a smaller packet doesn't exist, so the next one starts early
            const Bytes padding(rest - 7, 0xFF);
            addPacket(0xBE, {0x0F}, padding.data(), padding.size());
        }
    };
    const auto addPack = [&](int number) {
        add({0, 0, 1, 0xBA, 0x21, 0, 1, static_cast<unsigned char>(number * 2), 1, 0x80, 0, 1});
    };
    if (isUneven) {
        const Bytes padding(333, 0xFF);
        addPacket(0xBE, {0x0F}, padding.data(), padding.size());
    }
    addPack(0);
    addPacket(0xBB, {0x80, 0, 1, 4, 0x21, 0xFF, 0xC0, 0xC0, 4, 0xE0, 0xE0, 46}, nullptr, 0);
    fill();
    addPack(0);
    addPacket(0xBF, Pattern(300, 5), nullptr, 0);
    fill();
    size_t taken[2] = {};
    const Bytes* const streams[] = {&video, &sound};
    for (int i = 0; taken[0] < video.size() || taken[1] < sound.size(); i++) {
        // The one that's further behind. The sound is ahead by a packet.
        const auto place = [&](int which) {
            const double size = static_cast<double>(streams[which]->size());
            return size == 0 ? 2 : (static_cast<double>(taken[which]) - which * 2000) / size;
        };
        const int which = taken[0] == video.size() || (taken[1] < sound.size() && place(1) <= place(0));
        const Bytes& header = headers[static_cast<size_t>(i) % headers.size()];
        const size_t size = std::min(streams[which]->size() - taken[which], 2048 - 18 - header.size());
        addPack(i + 1);
        addPacket(which == 0 ? 0xE0 : 0xC0, header, streams[which]->data() + taken[which], size);
        taken[which] += size;
        fill();
    }
    add({0, 0, 1, 0xB9});
    data.resize((data.size() + 2047) / 2048 * 2048, 0xFF);
    return data;
}

#endif
