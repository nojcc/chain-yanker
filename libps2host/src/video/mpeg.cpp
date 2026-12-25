#include "ps2host/mpeg.h"

#include <algorithm>
#include <cstring>
#include <memory>
#include <optional>
#include <vector>

#include <SDL3/SDL.h>

// The decoder is Ittiam's libmpeg2.
extern "C" {
#include <iv_datatypedef.h>
#include <iv.h>
#include <ivd.h>
#include <impeg2d.h>
}

namespace Ps2Host {
namespace {

// What a part of the stream is, from the byte after 00 00 01.
constexpr int kFirstSlice = 0x01, kLastSlice = 0xAF; // a row of a picture, or a part of one
constexpr int kSequenceHeader = 0xB3;

struct Rate {
    int rate;
    int period;
};
constexpr Rate kRates[] = {{24000, 1001}, {24, 1}, {25, 1}, {30000, 1001}, {30, 1}, {50, 1}, {60000, 1001}, {60, 1}};

struct FreeMemory {
    void operator()(void* memory) const {
        SDL_aligned_free(memory);
    }
};

// Every call has a struct for what it's told and one for its answer, which both start with their size.
template <typename Input, typename Output> bool Call(iv_obj_t* decoder, Input* input, Output* output) {
    const UWORD32 inputSize = sizeof(Input), outputSize = sizeof(Output);
    std::memcpy(input, &inputSize, sizeof(inputSize));
    std::memcpy(output, &outputSize, sizeof(outputSize));
    return impeg2d_api_function(decoder, input, output) == IV_SUCCESS;
}

// Decodes pictures of one size.
class Decoder {
  public:
    const int width, height;

    Decoder(int newWidth, int newHeight)
        : width(newWidth), height(newHeight), pixels(static_cast<size_t>(width) * height * 3 / 2) {
    }

    // Returns false if the size isn't supported.
    bool Open() {
        iv_num_mem_rec_ip_t countInput = {};
        iv_num_mem_rec_op_t countOutput = {};
        countInput.e_cmd = IV_CMD_GET_NUM_MEM_REC;
        if (width % 2 != 0 || height % 2 != 0 || !Call(nullptr, &countInput, &countOutput)) {
            return false;
        }
        std::vector<iv_mem_rec_t> records(countOutput.u4_num_mem_rec);
        for (iv_mem_rec_t& record : records) {
            record.u4_size = sizeof(record);
        }

        impeg2d_fill_mem_rec_ip_t sizeInput = {};
        impeg2d_fill_mem_rec_op_t sizeOutput = {};
        sizeInput.s_ivd_fill_mem_rec_ip_t.e_cmd = IV_CMD_FILL_NUM_MEM_REC;
        sizeInput.s_ivd_fill_mem_rec_ip_t.pv_mem_rec_location = records.data();
        sizeInput.s_ivd_fill_mem_rec_ip_t.u4_max_frm_wd = static_cast<UWORD32>(width);
        sizeInput.s_ivd_fill_mem_rec_ip_t.u4_max_frm_ht = static_cast<UWORD32>(height);
        sizeInput.e_output_format = IV_YUV_420P;
        if (!Call(nullptr, &sizeInput, &sizeOutput)) {
            return false;
        }
        records.resize(sizeOutput.s_ivd_fill_mem_rec_op_t.u4_num_mem_rec_filled);
        for (iv_mem_rec_t& record : records) {
            record.pv_base = SDL_aligned_alloc(record.u4_mem_alignment, record.u4_mem_size);
            memory.emplace_back(record.pv_base);
            if (!record.pv_base) {
                return false;
            }
            std::memset(record.pv_base, 0, record.u4_mem_size);
        }

        impeg2d_init_ip_t startInput = {};
        impeg2d_init_op_t startOutput = {};
        startInput.s_ivd_init_ip_t.e_cmd = static_cast<IVD_API_COMMAND_TYPE_T>(IV_CMD_INIT);
        startInput.s_ivd_init_ip_t.pv_mem_rec_location = records.data();
        startInput.s_ivd_init_ip_t.u4_num_mem_rec = static_cast<UWORD32>(records.size());
        startInput.s_ivd_init_ip_t.u4_frm_max_wd = static_cast<UWORD32>(width);
        startInput.s_ivd_init_ip_t.u4_frm_max_ht = static_cast<UWORD32>(height);
        startInput.s_ivd_init_ip_t.e_output_format = IV_YUV_420P;
        decoder = static_cast<iv_obj_t*>(records[0].pv_base);
        decoder->pv_fxns = reinterpret_cast<void*>(impeg2d_api_function);
        decoder->u4_size = sizeof(*decoder);
        if (!Call(decoder, &startInput, &startOutput)) {
            return false;
        }

        ivd_ctl_set_config_ip_t modeInput = {};
        ivd_ctl_set_config_op_t modeOutput = {};
        modeInput.e_cmd = IVD_CMD_VIDEO_CTL;
        modeInput.e_sub_cmd = IVD_CMD_CTL_SETPARAMS;
        modeInput.e_vid_dec_mode = IVD_DECODE_FRAME;
        modeInput.e_frm_out_mode = IVD_DISPLAY_FRAME_OUT;
        modeInput.e_frm_skip_mode = IVD_SKIP_NONE;
        return Call(decoder, &modeInput, &modeOutput);
    }

    // Decodes the data of one picture. Returns whether there's a picture to show, which can be an earlier one.
    bool Decode(const unsigned char* data, std::size_t size) {
        impeg2d_video_decode_ip_t input = {};
        impeg2d_video_decode_op_t output = {};
        ivd_video_decode_ip_t& in = input.s_ivd_video_decode_ip_t;
        in.e_cmd = IVD_CMD_VIDEO_DECODE;
        in.pv_stream_buffer = const_cast<unsigned char*>(data);
        in.u4_num_Bytes = static_cast<UWORD32>(size);
        in.s_out_buffer.u4_num_bufs = 3;
        for (int i = 0; i < 3; i++) {
            in.s_out_buffer.pu1_bufs[i] = GetPlane(i);
            in.s_out_buffer.u4_min_out_buf_size[i] = static_cast<UWORD32>(width * height / (i == 0 ? 1 : 4));
        }
        if (!Call(decoder, &input, &output) && size > 0 && !isDamageLogged) {
            isDamageLogged = true;
            SDL_LogWarn(SDL_LOG_CATEGORY_VIDEO, "A part of a video can't be decoded (error 0x%X)",
                        output.s_ivd_video_decode_op_t.u4_error_code);
        }
        return output.s_ivd_video_decode_op_t.u4_output_present != 0;
    }

    // After this, Decode gives the pictures that are left, one for each call without data.
    void StartLast() {
        ivd_ctl_flush_ip_t input = {};
        ivd_ctl_flush_op_t output = {};
        input.e_cmd = IVD_CMD_VIDEO_CTL;
        input.e_sub_cmd = IVD_CMD_CTL_FLUSH;
        Call(decoder, &input, &output);
    }

    unsigned char* GetPlane(int plane) {
        const std::size_t size = static_cast<std::size_t>(width) * height;
        return pixels.data() + (plane == 0 ? 0 : size + (plane - 1) * size / 4);
    }

  private:
    std::vector<std::unique_ptr<void, FreeMemory>> memory;
    iv_obj_t* decoder = nullptr; // in the memory
    std::vector<unsigned char> pixels;
    bool isDamageLogged = false;
};

} // namespace

struct MpegVideo {
    std::vector<unsigned char> data;
    std::size_t start = 0; // of what hasn't been decoded
    bool hasEnded = false;

    // The next picture's data, as far as it has been looked at. Offsets count from its start.
    std::size_t searched = 0;
    bool hasSlices = false;
    std::optional<std::size_t> header;

    std::unique_ptr<Decoder> decoder;
    bool isLast = false; // whether the decoder only has pictures left that it has decoded
    Rate rate = {};

    // Finds the size of the next picture's data, with the headers before it. Returns 0 if the end isn't here yet.
    std::size_t FindEnd() {
        const unsigned char* bytes = data.data() + start;
        const std::size_t size = data.size() - start;
        for (; searched + 4 <= size; searched++) {
            if (bytes[searched] != 0 || bytes[searched + 1] != 0 || bytes[searched + 2] != 1) {
                continue;
            }
            const int code = bytes[searched + 3];
            const bool isSlice = code >= kFirstSlice && code <= kLastSlice;
            if (hasSlices && !isSlice) {
                return searched;
            }
            hasSlices = hasSlices || isSlice;
            if (code == kSequenceHeader) {
                header = searched;
            }
        }
        return hasEnded && hasSlices ? size : 0;
    }

    void Skip(std::size_t size) {
        start += size;
        searched = 0;
        hasSlices = false;
        header.reset();
    }
};

MpegVideo* OpenMpegVideo() {
    return new MpegVideo;
}

void CloseMpegVideo(MpegVideo* video) {
    delete video;
}

void AddMpegData(MpegVideo* video, const void* data, std::size_t size) {
    video->data.erase(video->data.begin(), video->data.begin() + static_cast<std::ptrdiff_t>(video->start));
    video->start = 0;
    const unsigned char* bytes = static_cast<const unsigned char*>(data);
    video->data.insert(video->data.end(), bytes, bytes + size);
}

void EndMpegVideo(MpegVideo* video) {
    video->hasEnded = true;
}

bool GetMpegPicture(MpegVideo* video, MpegPicture* picture) {
    std::unique_ptr<Decoder>& decoder = video->decoder;
    while (true) {
        bool isShown = false;
        if (video->isLast) {
            isShown = decoder->Decode(nullptr, 0);
            if (!isShown) {
                decoder.reset();
                video->isLast = false;
            }
        } else if (const std::size_t size = video->FindEnd(); size == 0) {
            if (!video->hasEnded || !decoder) {
                return false;
            }
            decoder->StartLast();
            video->isLast = true;
        } else {
            const unsigned char* data = video->data.data() + video->start;
            if (video->header && size - *video->header >= 8) {
                const unsigned char* header = data + *video->header;
                const int width = header[4] << 4 | header[5] >> 4;
                const int height = (header[5] & 0xF) << 8 | header[6];
                if (decoder && (decoder->width != width || decoder->height != height)) {
                    // The pictures before a change of the size are still to be shown.
                    decoder->StartLast();
                    video->isLast = true;
                    continue;
                }
                const int rate = std::clamp(header[7] & 0xF, 1, static_cast<int>(std::size(kRates)));
                video->rate = kRates[rate - 1];
                if (!decoder) {
                    decoder = std::make_unique<Decoder>(width, height);
                    if (!decoder->Open()) {
                        SDL_LogError(SDL_LOG_CATEGORY_VIDEO, "Video of %d by %d pixels isn't supported", width, height);
                        decoder.reset();
                    }
                }
            }
            // Without a header there's no way to decode a picture.
            isShown = decoder && decoder->Decode(data, size);
            video->Skip(size);
        }
        if (isShown) {
            *picture = {decoder->width,       decoder->height,  decoder->GetPlane(0), decoder->GetPlane(1),
                        decoder->GetPlane(2), video->rate.rate, video->rate.period};
            return true;
        }
    }
}

void ConvertMpegBlock(const MpegPicture& picture, int column, int row, unsigned int* pixels) {
    // The conversion of ITU-R BT.601, for a brightness from 16 to 235 and colours from 16 to 240. The factors are
    // multiplied by 65536.
    constexpr int kBrightness = 76309, kRedInRed = 104597, kRedInGreen = 53279, kBlueInGreen = 25675,
                  kBlueInBlue = 132201;
    const auto round = [](int value) { return static_cast<unsigned int>(std::clamp((value + 0x8000) >> 16, 0, 255)); };
    for (int i = 0; i < 16; i++) {
        const int y = std::min(row * 16 + i, picture.height - 1);
        for (int j = 0; j < 16; j++) {
            const int x = std::min(column * 16 + j, picture.width - 1);
            const int colour = y / 2 * (picture.width / 2) + x / 2;
            const int brightness = (picture.brightness[y * picture.width + x] - 16) * kBrightness;
            const int blue = picture.blue[colour] - 128, red = picture.red[colour] - 128;
            *pixels++ = round(brightness + red * kRedInRed) |
                        round(brightness - red * kRedInGreen - blue * kBlueInGreen) << 8 |
                        round(brightness + blue * kBlueInBlue) << 16 | 0x80000000;
        }
    }
}

} // namespace Ps2Host
