// Draws with a graphics card.
//
// What the chip draws into becomes textures on the card, which can have more pixels than the console's: one for each
// picture or depth buffer, by its address. The rest of video memory stays with the processor. For each page of it, this
// keeps track of who has the newest copy, and copies it over when the other one needs it.
//
// The card can't read the console's textures, so the processor turns them into rows of 32-bit pixels. They're found
// again by what is in memory, because programs copy the same few into the same place over and over. Because each has a
// place of its own on the card, shapes can wait and be drawn together.
#include "graphics/graphics_card.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <deque>
#include <string>
#include <unordered_map>
#include <vector>

#include <SDL3/SDL_log.h>

#include "graphics/chip.h"
#include "video/window.h"

// The text of pixel.h and shaders.metal, then a null pointer. The build makes this.
extern const char* const ps2HostShaders[];

namespace Ps2Host {
namespace {

// The arithmetic has to give the same results as the processor's.
constexpr const char* kShaderStart = "#include <metal_stdlib>\n"
                                     "#pragma METAL fp math_mode(safe)\n"
                                     "#pragma METAL fp contract(off)\n"
                                     "#define PIXEL_CODE static inline\n"
                                     "#define PIXEL_SHAPE const device Shape&\n"
                                     "using metal::floor;\n"
                                     "using wide = long;\n";

constexpr int kRowsAtFirst = 512, kMostRows = 2048;
constexpr uint kMostShapes = 16384;
constexpr uint kMostTexels = 16 * 1024 * 1024;   // on the card
constexpr uint kMostNewTexels = 4 * 1024 * 1024; // between two times that work is sent to it

struct Settings {
    Scale scale;
    uint width, height;
    int left, top;
};

// A picture or a depth buffer on the card.
struct Target {
    Buffer buffer;
    bool isDepth;
    int rows; // of the console's pixels
    SDL_GPUTexture* texture;
};

struct Page {
    int target = -1;        // the one that has a copy that's up to date
    bool isInMemory = true; // whether video memory does
    bool isHashed = false;
    std::uint64_t hash = 0;
};

// Shapes that are drawn with the same things.
struct Batch {
    enum Kind { kDraw, kLoad } kind;
    int colour, depth; // numbers of targets, or -1
    int picture;       // the target that is their texture, or -1
    uint first, count;
};

struct TextureKey {
    std::uint64_t contents, colours; // the second one is about what turns pixels into colours
    int address, width, format, left, top, right, bottom;
    bool operator==(const TextureKey&) const = default;
};

std::uint64_t Mix(std::uint64_t hash, std::uint64_t value) {
    hash = (hash ^ value) * 0x9E3779B97F4A7C15;
    return hash ^ hash >> 32;
}

struct HashKey {
    std::size_t operator()(const TextureKey& key) const {
        std::uint64_t hash = Mix(key.contents, key.colours);
        for (const int part : {key.address, key.width, key.format, key.left, key.top, key.right, key.bottom}) {
            hash = Mix(hash, static_cast<std::uint64_t>(part));
        }
        return static_cast<std::size_t>(hash);
    }
};

std::uint64_t HashBytes(const void* start, std::size_t size) {
    const unsigned char* bytes = static_cast<const unsigned char*>(start);
    std::uint64_t hash = size;
    for (std::size_t i = 0; i < size; i += 8) {
        std::uint64_t word;
        std::memcpy(&word, bytes + i, 8);
        hash = Mix(hash, word);
    }
    return hash;
}

bool LogFailure(const char* what) {
    SDL_LogError(SDL_LOG_CATEGORY_GPU, "%s: %s", what, SDL_GetError());
    return false;
}

class GraphicsCardRenderer : public Renderer {
  public:
    GraphicsCardRenderer(SDL_GPUDevice* device, Scale scale) : device(device), scale(scale) {
    }
    ~GraphicsCardRenderer() override;

    bool Start();

    Scale GetScale() const override {
        return scale;
    }
    void Draw(const Drawing& drawing) override;
    void BeforeRead(const Buffer& buffer, const Area& area) override;
    void BeforeWrite(const Buffer& buffer, const Area& area) override;
    void Show(const Buffer& buffer, const Area& area) override;
    void Reset() override;

  private:
    enum Pipeline {
        kDrawWithDepth,
        kDrawColour,
        kLoadColour,
        kLoadDepth,
        kSaveColour,
        kSaveDepth,
        kShowPicture,
        kPipelines
    };

    SDL_GPUGraphicsPipeline* MakePipeline(const std::string& code, const char* fragment, bool coversAll,
                                          std::initializer_list<SDL_GPUTextureFormat> formats);
    SDL_GPUTexture* MakeTexture(SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage, int width, int height);
    int PixelsAcross(int width) const {
        return FirstPixel(width * 16, scale.across);
    }
    int PixelsDown(int height) const {
        return FirstPixel(height * 16, scale.down);
    }

    int FindTarget(const Buffer& buffer, bool isDepth) const;
    int UseTarget(const Buffer& buffer, bool isDepth, int rows);
    bool GrowTarget(int number, int rows);
    void LoadPages(int number, const Area& area);
    void MarkDrawn(int number, const Area& area);
    void SaveTarget(int number);
    bool UsePicture(Drawing& drawing, int frame, int& picture);
    uint UsePalette(const Drawing& drawing, int count);
    void UseTexture(Drawing& drawing);
    uint AddTexels(uint count);
    void AddShape(const Shape& shape, Batch::Kind kind, int colour, int depth, int picture);
    void DrawBatches(SDL_GPUCommandBuffer* commands);
    SDL_GPUCommandBuffer* Upload();
    void Send();
    void ReadPicture(SDL_GPUCommandBuffer* commands, Pipeline pipeline, int number, SDL_GPUTexture* to,
                     const Settings& settings);
    bool ShowTarget(int number, const Area& area);

    SDL_GPUDevice* device;
    Scale scale;
    SDL_GPUGraphicsPipeline* pipelines[kPipelines] = {};
    SDL_GPUBuffer* shapeBuffer = nullptr;
    SDL_GPUBuffer* texelBuffer = nullptr;
    SDL_GPUTransferBuffer* shapeUpload = nullptr;
    SDL_GPUTransferBuffer* texelUpload = nullptr;
    SDL_GPUTexture* noPicture = nullptr;

    std::vector<Target> targets;
    Page pages[kPages];
    std::unordered_map<TextureKey, uint, HashKey> textures; // where each one is
    std::vector<Batch> batches;
    std::vector<Shape> shapes;
    std::vector<uint> newTexels; // the last ones that are in use
    uint usedTexels = 0;

    std::shared_ptr<SDL_GPUTexture> screen; // what the window shows
    int screenWidth = 0, screenHeight = 0;
    std::deque<SDL_GPUFence*> frames; // the ones that the card isn't known to be done with
};

SDL_GPUGraphicsPipeline* GraphicsCardRenderer::MakePipeline(const std::string& code, const char* fragment,
                                                            bool coversAll,
                                                            std::initializer_list<SDL_GPUTextureFormat> formats) {
    const auto makeShader = [&](const char* name, bool isVertex) {
        SDL_GPUShaderCreateInfo info = {};
        info.code = reinterpret_cast<const Uint8*>(code.c_str());
        info.code_size = code.size() + 1;
        info.entrypoint = name;
        info.format = kShaderFormat;
        info.stage = isVertex ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT;
        info.num_uniform_buffers = isVertex && coversAll ? 0 : 1;
        info.num_storage_buffers = coversAll ? 0 : isVertex ? 1 : 2;
        info.num_storage_textures = isVertex ? 0 : 1;
        return SDL_CreateGPUShader(device, &info);
    };
    SDL_GPUGraphicsPipelineCreateInfo info = {};
    info.vertex_shader = makeShader(coversAll ? "CoverAll" : "PlaceCorner", true);
    info.fragment_shader = info.vertex_shader ? makeShader(fragment, false) : nullptr;
    SDL_GPUColorTargetDescription descriptions[2] = {};
    for (const SDL_GPUTextureFormat format : formats) {
        descriptions[info.target_info.num_color_targets++].format = format;
    }
    info.target_info.color_target_descriptions = descriptions;
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    SDL_GPUGraphicsPipeline* pipeline = info.fragment_shader ? SDL_CreateGPUGraphicsPipeline(device, &info) : nullptr;
    if (!pipeline) {
        LogFailure("The graphics card can't run a shader");
    }
    SDL_ReleaseGPUShader(device, info.vertex_shader);
    SDL_ReleaseGPUShader(device, info.fragment_shader);
    return pipeline;
}

SDL_GPUTexture* GraphicsCardRenderer::MakeTexture(SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage,
                                                  int width, int height) {
    SDL_GPUTextureCreateInfo info = {};
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = format;
    info.usage = usage;
    info.width = static_cast<Uint32>(width);
    info.height = static_cast<Uint32>(height);
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    SDL_GPUTexture* texture = SDL_CreateGPUTexture(device, &info);
    if (!texture) {
        LogFailure("Can't make a texture");
    }
    return texture;
}

bool GraphicsCardRenderer::Start() {
    std::string code = kShaderStart;
    for (const char* const* text = ps2HostShaders; *text; text++) {
        code += *text;
    }
    constexpr SDL_GPUTextureFormat kColours = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UINT;
    constexpr SDL_GPUTextureFormat kNumbers = SDL_GPU_TEXTUREFORMAT_R32_UINT;
    const struct {
        const char* fragment;
        bool coversAll;
        std::initializer_list<SDL_GPUTextureFormat> formats;
    } kinds[kPipelines] = {{"DrawWithDepth", false, {kColours, kNumbers}},
                           {"DrawColour", false, {kColours}},
                           {"LoadColour", false, {kColours}},
                           {"LoadDepth", false, {kNumbers}},
                           {"SaveColour", true, {kNumbers}},
                           {"SaveDepth", true, {kNumbers}},
                           {"ShowPicture", true, {SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM}}};
    for (int i = 0; i < kPipelines; i++) {
        pipelines[i] = MakePipeline(code, kinds[i].fragment, kinds[i].coversAll, kinds[i].formats);
        if (!pipelines[i]) {
            return false;
        }
    }
    const auto makeBuffer = [&](uint size) {
        SDL_GPUBufferCreateInfo info = {};
        info.usage = SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ;
        info.size = size;
        return SDL_CreateGPUBuffer(device, &info);
    };
    const auto makeUpload = [&](uint size) {
        SDL_GPUTransferBufferCreateInfo info = {};
        info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        info.size = size;
        return SDL_CreateGPUTransferBuffer(device, &info);
    };
    shapeBuffer = makeBuffer(kMostShapes * sizeof(Shape));
    shapeUpload = makeUpload(kMostShapes * sizeof(Shape));
    texelBuffer = makeBuffer(kMostTexels * 4);
    texelUpload = makeUpload(kMostNewTexels * 4);
    noPicture = MakeTexture(kColours, SDL_GPU_TEXTUREUSAGE_GRAPHICS_STORAGE_READ, 1, 1);
    if (!shapeBuffer || !shapeUpload || !texelBuffer || !texelUpload || !noPicture) {
        return LogFailure("Can't get memory on the graphics card");
    }
    return true;
}

GraphicsCardRenderer::~GraphicsCardRenderer() {
    SDL_WaitForGPUIdle(device);
    for (SDL_GPUFence* fence : frames) {
        SDL_ReleaseGPUFence(device, fence);
    }
    for (const Target& target : targets) {
        SDL_ReleaseGPUTexture(device, target.texture);
    }
    for (SDL_GPUGraphicsPipeline* pipeline : pipelines) {
        SDL_ReleaseGPUGraphicsPipeline(device, pipeline);
    }
    SDL_ReleaseGPUTexture(device, noPicture);
    SDL_ReleaseGPUBuffer(device, shapeBuffer);
    SDL_ReleaseGPUBuffer(device, texelBuffer);
    SDL_ReleaseGPUTransferBuffer(device, shapeUpload);
    SDL_ReleaseGPUTransferBuffer(device, texelUpload);
}

int GraphicsCardRenderer::FindTarget(const Buffer& buffer, bool isDepth) const {
    for (std::size_t i = 0; i < targets.size(); i++) {
        const Buffer& other = targets[i].buffer;
        if (other.address == buffer.address && other.width == buffer.width && other.format == buffer.format &&
            targets[i].isDepth == isDepth) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

// Finds or makes the target for a buffer, with at least this many rows. Returns -1, after logging why, if that fails.
int GraphicsCardRenderer::UseTarget(const Buffer& buffer, bool isDepth, int rows) {
    int number = FindTarget(buffer, isDepth);
    if (number < 0) {
        number = static_cast<int>(targets.size());
        targets.push_back({buffer, isDepth, 0, nullptr});
    }
    return GrowTarget(number, rows) ? number : -1;
}

bool GraphicsCardRenderer::GrowTarget(int number, int rows) {
    if (targets[static_cast<std::size_t>(number)].rows >= rows) {
        return true;
    }
    int newRows = kRowsAtFirst;
    while (newRows < rows) {
        newRows *= 2;
    }
    // What was in it comes back from video memory.
    SaveTarget(number);
    Send();
    for (Page& page : pages) {
        page.target = page.target == number ? -1 : page.target;
    }
    Target& target = targets[static_cast<std::size_t>(number)];
    SDL_ReleaseGPUTexture(device, target.texture);
    target.rows = 0;
    target.texture = MakeTexture(target.isDepth ? SDL_GPU_TEXTUREFORMAT_R32_UINT : SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UINT,
                                 SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_GRAPHICS_STORAGE_READ,
                                 PixelsAcross(target.buffer.width * 64), PixelsDown(newRows));
    if (!target.texture) {
        return false;
    }
    target.rows = newRows;
    return true;
}

// Brings part of a target up to date.
void GraphicsCardRenderer::LoadPages(int number, const Area& area) {
    const Buffer buffer = targets[static_cast<std::size_t>(number)].buffer;
    const bool isDepth = targets[static_cast<std::size_t>(number)].isDepth;
    const PageSize size = SizeOfPage(buffer.format);
    const uint count = static_cast<uint>(size.width * size.height);
    ForEachPage(buffer, area, [&](int at, int left, int top) {
        Page& page = pages[at];
        if (page.target == number) {
            return;
        }
        if (!page.isInMemory) {
            SaveTarget(page.target);
        }
        Shape shape = {};
        shape.flags = SHAPE_SPRITE;
        shape.left = PixelsAcross(left);
        shape.top = PixelsDown(top);
        shape.right = PixelsAcross(left + size.width);
        shape.bottom = PixelsDown(top + size.height);
        shape.texels = AddTexels(count);
        shape.texelsLeft = left;
        shape.texelsTop = top;
        shape.texelsWidth = size.width;
        shape.texelsHeight = size.height;
        uint* to = &newTexels[newTexels.size() - count];
        for (int y = 0; y < size.height; y++) {
            for (int x = 0; x < size.width; x++) {
                *to++ = isDepth ? ReadPixel(buffer, left + x, top + y) : ReadColour(buffer, left + x, top + y);
            }
        }
        AddShape(shape, Batch::kLoad, isDepth ? -1 : number, isDepth ? number : -1, -1);
        page.target = number;
    });
}

void GraphicsCardRenderer::MarkDrawn(int number, const Area& area) {
    ForEachPage(targets[static_cast<std::size_t>(number)].buffer, area, [&](int at, int, int) {
        pages[at].target = number;
        pages[at].isInMemory = pages[at].isHashed = false;
    });
}

// Copies everything that only a target has to video memory, in the console's resolution.
void GraphicsCardRenderer::SaveTarget(int number) {
    const Target target = targets[static_cast<std::size_t>(number)];
    const auto isNeeded = [&](const Page& page) { return page.target == number && !page.isInMemory; };
    if (std::none_of(std::begin(pages), std::end(pages), isNeeded)) {
        return;
    }
    const PageSize size = SizeOfPage(target.buffer.format);
    const Area all = {0, 0, target.buffer.width * 64,
                      std::min(target.rows, kPages / target.buffer.width * size.height)};
    int rows = 0;
    ForEachPage(target.buffer, all,
                [&](int at, int, int top) { rows = isNeeded(pages[at]) ? std::max(rows, top + size.height) : rows; });

    SDL_GPUTexture* small =
        MakeTexture(SDL_GPU_TEXTUREFORMAT_R32_UINT, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, all.right, rows);
    SDL_GPUTransferBufferCreateInfo info = {};
    info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    info.size = static_cast<Uint32>(all.right * rows * 4);
    SDL_GPUTransferBuffer* download = SDL_CreateGPUTransferBuffer(device, &info);
    SDL_GPUCommandBuffer* commands = small && download ? Upload() : nullptr;
    if (commands) {
        DrawBatches(commands);
        const Pipeline pipeline = target.isDepth ? kSaveDepth : kSaveColour;
        ReadPicture(commands, pipeline, number, small,
                    {scale, static_cast<uint>(all.right), static_cast<uint>(rows), 0, 0});

        SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(commands);
        SDL_GPUTextureRegion from = {};
        from.texture = small;
        from.w = static_cast<Uint32>(all.right);
        from.h = static_cast<Uint32>(rows);
        from.d = 1;
        SDL_GPUTextureTransferInfo to = {};
        to.transfer_buffer = download;
        SDL_DownloadFromGPUTexture(copy, &from, &to);
        SDL_EndGPUCopyPass(copy);
        SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(commands);
        const void* data = nullptr;
        if (fence && SDL_WaitForGPUFences(device, true, &fence, 1)) {
            data = SDL_MapGPUTransferBuffer(device, download, false);
        }
        if (data) {
            const uint* pixels = static_cast<const uint*>(data);
            const auto write = target.isDepth ? WritePixel : WriteColour;
            ForEachPage(target.buffer, {0, 0, all.right, rows}, [&](int at, int left, int top) {
                if (!isNeeded(pages[at])) {
                    return;
                }
                for (int y = top; y < top + size.height; y++) {
                    for (int x = left; x < left + size.width; x++) {
                        write(target.buffer, x, y, pixels[y * all.right + x]);
                    }
                }
            });
            SDL_UnmapGPUTransferBuffer(device, download);
        } else {
            LogFailure("Can't read what the graphics card drew");
        }
        SDL_ReleaseGPUFence(device, fence);
    }
    SDL_ReleaseGPUTexture(device, small);
    SDL_ReleaseGPUTransferBuffer(device, download);
    for (Page& page : pages) {
        page.isInMemory = page.isInMemory || page.target == number;
    }
}

void GraphicsCardRenderer::BeforeRead(const Buffer& buffer, const Area& area) {
    ForEachPage(buffer, area, [&](int at, int, int) {
        if (!pages[at].isInMemory) {
            SaveTarget(pages[at].target);
        }
    });
}

void GraphicsCardRenderer::BeforeWrite(const Buffer& buffer, const Area& area) {
    BeforeRead(buffer, area);
    ForEachPage(buffer, area, [&](int at, int, int) {
        pages[at].target = -1;
        pages[at].isHashed = false;
    });
}

void GraphicsCardRenderer::Reset() {
    batches.clear();
    shapes.clear();
    std::fill(std::begin(pages), std::end(pages), Page());
}

// Makes room for texels at the end of the new ones, and returns where they will be on the card.
uint GraphicsCardRenderer::AddTexels(uint count) {
    if (usedTexels + count > kMostTexels) {
        // Everything that is drawn after this needs its textures again.
        Send();
        textures.clear();
        usedTexels = 0;
    } else if (newTexels.size() + count > kMostNewTexels) {
        Send();
    }
    newTexels.resize(newTexels.size() + count);
    usedTexels += count;
    return usedTexels - count;
}

void GraphicsCardRenderer::AddShape(const Shape& shape, Batch::Kind kind, int colour, int depth, int picture) {
    if (batches.empty() || batches.back().kind != kind || batches.back().colour != colour ||
        batches.back().depth != depth || batches.back().picture != picture) {
        batches.push_back({kind, colour, depth, picture, static_cast<uint>(shapes.size()), 0});
    }
    shapes.push_back(shape);
    batches.back().count++;
}

// Uses what was drawn as the texture, if it's there in the same form, or if the texture is its opacity as the numbers
// of a palette. Returns false if it isn't there.
bool GraphicsCardRenderer::UsePicture(Drawing& drawing, int frame, int& picture) {
    const Buffer buffer = {drawing.texture.address, drawing.texture.width, kColour32};
    const int format = drawing.texture.format;
    const bool isIndexed = format == kIndexed8H || format == kIndexed4HL || format == kIndexed4HH;
    // Only whole textures can repeat in a picture that has more pixels.
    const auto canWrap = [](const int (&wrap)[2], bool clamps) {
        return clamps || (wrap[1] == 0 && std::has_single_bit(static_cast<uint>(wrap[0]) + 1));
    };
    if ((format != kColour32 && !isIndexed) ||
        !canWrap(drawing.shape.wrapU, (drawing.shape.flags & SHAPE_CLAMP_U) != 0) ||
        !canWrap(drawing.shape.wrapV, (drawing.shape.flags & SHAPE_CLAMP_V) != 0)) {
        return false;
    }
    const int number = FindTarget(buffer, false);
    if (number < 0 || number == frame || drawing.used.right > buffer.width * 64 || drawing.used.bottom > kMostRows) {
        return false;
    }
    bool isThere = false;
    ForEachPage(buffer, drawing.used, [&](int at, int, int) { isThere = isThere || pages[at].target == number; });
    if (!isThere || !GrowTarget(number, drawing.used.bottom)) {
        return false;
    }
    LoadPages(number, drawing.used);
    picture = number;

    Shape& shape = drawing.shape;
    shape.isPicture = 1;
    if (isIndexed) {
        shape.indexShift = format == kIndexed4HH ? 4 : 0;
        shape.indexMask = format == kIndexed8H ? 0xFF : 0xF;
        shape.texels = UsePalette(drawing, static_cast<int>(shape.indexMask) + 1);
    }
    // The place that the console's pixels have in the texture's pixels, if every one of them has the same.
    const auto findPart = [&](float start, int from, float step) {
        const double place = start - static_cast<double>(from) * step;
        return step * 16 == 1 && (shape.flags & SHAPE_SPRITE) != 0 ? static_cast<float>(place - std::floor(place))
                                                                   : 0.5f;
    };
    shape.pictureAcross = findPart(shape.s, shape.x[0], shape.sAcross);
    shape.pictureDown = findPart(shape.t, shape.y[0], shape.tDown);
    return true;
}

// Puts the colours of a palette on the card, unless they're there already, and returns where they are.
uint GraphicsCardRenderer::UsePalette(const Drawing& drawing, int count) {
    uint colours[256];
    for (int i = 0; i < count; i++) {
        colours[i] = drawing.palette[(drawing.firstColour + i) & 0xFF];
    }
    const std::size_t size = static_cast<std::size_t>(count);
    const TextureKey key = {0, HashBytes(colours, size * 4), -1, 0, 0, 0, 0, 0, 0};
    const auto found = textures.find(key);
    if (found != textures.end()) {
        return found->second;
    }
    const uint place = AddTexels(static_cast<uint>(count));
    textures.emplace(key, place);
    std::copy(colours, colours + count, newTexels.end() - count);
    return place;
}

// Puts the texture on the card, unless it's there already.
void GraphicsCardRenderer::UseTexture(Drawing& drawing) {
    Shape& shape = drawing.shape;
    const Buffer& buffer = drawing.texture;
    // Whole pages, because parts of the same texture are often drawn one after the other.
    const PageSize size = SizeOfPage(buffer.format);
    const Area area = {drawing.used.left / size.width * size.width, drawing.used.top / size.height * size.height,
                       std::min((drawing.used.right + size.width - 1) / size.width * size.width,
                                std::max(drawing.used.right, 1 << shape.widthLog)),
                       std::min((drawing.used.bottom + size.height - 1) / size.height * size.height,
                                std::max(drawing.used.bottom, 1 << shape.heightLog))};
    BeforeRead(buffer, area);
    TextureKey key = {0, 0, buffer.address, buffer.width, buffer.format, area.left, area.top, area.right, area.bottom};
    ForEachPage(buffer, area, [&](int at, int, int) {
        if (!pages[at].isHashed) {
            pages[at].hash = HashBytes(&videoMemory[static_cast<std::size_t>(at) * 8192], 8192);
            pages[at].isHashed = true;
        }
        key.contents = Mix(key.contents, pages[at].hash);
    });
    const int bits = PixelBits(buffer.format);
    if (bits <= 8) {
        uint colours[256];
        const int count = 1 << bits;
        for (int i = 0; i < count; i++) {
            colours[i] = drawing.palette[(drawing.firstColour + i) & 0xFF];
        }
        key.colours = HashBytes(colours, static_cast<std::size_t>(count) * 4);
    } else if (bits < 32) {
        key.colours = drawing.opacityClear | drawing.opacitySet << 8 | (drawing.hidesBlack ? 1u << 16 : 0);
    }
    shape.texelsLeft = area.left;
    shape.texelsTop = area.top;
    shape.texelsWidth = area.right - area.left;
    shape.texelsHeight = area.bottom - area.top;
    const auto found = textures.find(key);
    if (found != textures.end()) {
        shape.texels = found->second;
        return;
    }
    const uint count = static_cast<uint>(shape.texelsWidth * shape.texelsHeight);
    shape.texels = AddTexels(count);
    textures.emplace(key, shape.texels);
    uint* to = &newTexels[newTexels.size() - count];
    for (int y = area.top; y < area.bottom; y++) {
        for (int x = area.left; x < area.right; x++) {
            *to++ = ReadTexel(drawing, x, y);
        }
    }
}

void GraphicsCardRenderer::Draw(const Drawing& original) {
    Drawing drawing = original;
    Shape& shape = drawing.shape;
    const int width = drawing.frame.width;
    if (width == 0) {
        return;
    }
    // Past the right edge, or the end of memory, the console goes on in other pages.
    const int mostRows = std::min(kMostRows, (kPages + width - 1) / width * SizeOfPage(drawing.frame.format).height);
    const int right = std::min(shape.right, PixelsAcross(width * 64)),
              bottom = std::min(shape.bottom, PixelsDown(mostRows));
    if (right != shape.right || bottom != shape.bottom) {
        LogUnsupported("drawing past the edge of a buffer on a graphics card");
        shape.right = right;
        shape.bottom = bottom;
        if (shape.left >= right || shape.top >= bottom) {
            return;
        }
    }
    // In the console's pixels.
    const auto toConsole = [](int place, uint size) {
        return static_cast<int>(static_cast<uint>(place) * SCALE_ONE / size);
    };
    const Area area = {toConsole(shape.left, scale.across), toConsole(shape.top, scale.down),
                       toConsole(right - 1, scale.across) + 1, toConsole(bottom - 1, scale.down) + 1};

    // Each of these can send what is waiting, so the shape comes last.
    if (shapes.size() + 3 * kPages + 1 > kMostShapes) {
        Send();
    }
    const int colour = UseTarget(drawing.frame, false, area.bottom);
    int depth = drawing.usesDepth ? UseTarget(drawing.depth, true, area.bottom) : -1;
    if (colour < 0 || (drawing.usesDepth && depth < 0)) {
        return;
    }
    if (depth >= 0) {
        // Both have to be the same size.
        const int rows =
            std::max(targets[static_cast<std::size_t>(colour)].rows, targets[static_cast<std::size_t>(depth)].rows);
        if (!GrowTarget(colour, rows) || !GrowTarget(depth, rows)) {
            return;
        }
    }
    LoadPages(colour, area);
    if (depth >= 0) {
        LoadPages(depth, area);
    }
    // The card cuts off what is outside of the target, and rounds where the cut is.
    const int farX = (width * 64 - 1) * 16, farY = (targets[static_cast<std::size_t>(colour)].rows - 1) * 16;
    for (int i = 0; i < 3 && (shape.flags & SHAPE_SPRITE) == 0; i++) {
        const bool isOutside = shape.x[i] < 0 || shape.x[i] > farX || shape.y[i] < 0 || shape.y[i] > farY;
        shape.flags |= isOutside ? SHAPE_TESTS_EDGES : 0;
    }
    int picture = -1;
    if ((shape.flags & SHAPE_TEXTURED) != 0 && !UsePicture(drawing, colour, picture)) {
        UseTexture(drawing);
    }
    AddShape(shape, Batch::kDraw, colour, depth, picture);
    MarkDrawn(colour, area);
    if (depth >= 0 && (shape.flags & SHAPE_KEEPS_DEPTH) == 0) {
        MarkDrawn(depth, area);
    }
}

// Starts the commands that are sent next, with copying what they need to the card.
SDL_GPUCommandBuffer* GraphicsCardRenderer::Upload() {
    SDL_GPUCommandBuffer* commands = SDL_AcquireGPUCommandBuffer(device);
    if (!commands) {
        LogFailure("Can't use the graphics card");
        return nullptr;
    }
    if (shapes.empty() && newTexels.empty()) {
        return commands;
    }
    SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(commands);
    // What the card may still be using from before stays as it is when these are cycled.
    const auto copy = [&](const void* data, std::size_t size, SDL_GPUTransferBuffer* through, SDL_GPUBuffer* to,
                          std::size_t place, bool cycles) {
        void* mapped = size > 0 ? SDL_MapGPUTransferBuffer(device, through, true) : nullptr;
        if (!mapped) {
            return;
        }
        std::memcpy(mapped, data, size);
        SDL_UnmapGPUTransferBuffer(device, through);
        const SDL_GPUTransferBufferLocation from = {through, 0};
        const SDL_GPUBufferRegion region = {to, static_cast<Uint32>(place), static_cast<Uint32>(size)};
        SDL_UploadToGPUBuffer(pass, &from, &region, cycles);
    };
    const std::size_t firstTexel = usedTexels - newTexels.size();
    copy(shapes.data(), shapes.size() * sizeof(Shape), shapeUpload, shapeBuffer, 0, true);
    copy(newTexels.data(), newTexels.size() * 4, texelUpload, texelBuffer, firstTexel * 4, firstTexel == 0);
    SDL_EndGPUCopyPass(pass);
    newTexels.clear();
    return commands;
}

void GraphicsCardRenderer::DrawBatches(SDL_GPUCommandBuffer* commands) {
    SDL_GPURenderPass* pass = nullptr;
    const Batch* last = nullptr;
    for (const Batch& batch : batches) {
        const bool isColour = batch.colour >= 0, isDepth = batch.depth >= 0;
        const Target& target = targets[static_cast<std::size_t>(isColour ? batch.colour : batch.depth)];
        if (!last || last->colour != batch.colour || last->depth != batch.depth) {
            if (pass) {
                SDL_EndGPURenderPass(pass);
            }
            SDL_GPUColorTargetInfo into[2] = {};
            Uint32 count = 0;
            for (const int number : {batch.colour, batch.depth}) {
                if (number >= 0) {
                    into[count].texture = targets[static_cast<std::size_t>(number)].texture;
                    into[count].load_op = SDL_GPU_LOADOP_LOAD;
                    into[count].store_op = SDL_GPU_STOREOP_STORE;
                    count++;
                }
            }
            pass = SDL_BeginGPURenderPass(commands, into, count, nullptr);
            const Settings settings = {scale, static_cast<uint>(PixelsAcross(target.buffer.width * 64)),
                                       static_cast<uint>(PixelsDown(target.rows)), 0, 0};
            SDL_PushGPUVertexUniformData(commands, 0, &settings, sizeof(settings));
            SDL_PushGPUFragmentUniformData(commands, 0, &settings, sizeof(settings));
        }
        const Pipeline pipeline = batch.kind == Batch::kLoad ? isColour ? kLoadColour : kLoadDepth
                                  : isDepth                  ? kDrawWithDepth
                                                             : kDrawColour;
        SDL_BindGPUGraphicsPipeline(pass, pipelines[pipeline]);
        SDL_BindGPUVertexStorageBuffers(pass, 0, &shapeBuffer, 1);
        SDL_GPUBuffer* const buffers[] = {shapeBuffer, texelBuffer};
        SDL_BindGPUFragmentStorageBuffers(pass, 0, buffers, 2);
        SDL_GPUTexture* const picture =
            batch.picture >= 0 ? targets[static_cast<std::size_t>(batch.picture)].texture : noPicture;
        SDL_BindGPUFragmentStorageTextures(pass, 0, &picture, 1);
        SDL_DrawGPUPrimitives(pass, batch.count * 6, 1, batch.first * 6, 0);
        last = &batch;
    }
    if (pass) {
        SDL_EndGPURenderPass(pass);
    }
    batches.clear();
    shapes.clear();
}

// Sends everything that is waiting to the card.
void GraphicsCardRenderer::Send() {
    if (batches.empty() && newTexels.empty()) {
        return;
    }
    if (SDL_GPUCommandBuffer* commands = Upload()) {
        DrawBatches(commands);
        SDL_SubmitGPUCommandBuffer(commands);
    }
    batches.clear();
    shapes.clear();
    newTexels.clear();
}

// Draws a target into another texture, all of which it covers.
void GraphicsCardRenderer::ReadPicture(SDL_GPUCommandBuffer* commands, Pipeline pipeline, int number,
                                       SDL_GPUTexture* to, const Settings& settings) {
    SDL_GPUColorTargetInfo into = {};
    into.texture = to;
    into.load_op = SDL_GPU_LOADOP_DONT_CARE;
    into.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(commands, &into, 1, nullptr);
    SDL_BindGPUGraphicsPipeline(pass, pipelines[pipeline]);
    SDL_BindGPUFragmentStorageTextures(pass, 0, &targets[static_cast<std::size_t>(number)].texture, 1);
    SDL_PushGPUFragmentUniformData(commands, 0, &settings, sizeof(settings));
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
}

// Shows a target without copying it to video memory. Returns false if that isn't possible.
bool GraphicsCardRenderer::ShowTarget(int number, const Area& area) {
    const Settings settings = {scale, static_cast<uint>(PixelsAcross(area.right) - PixelsAcross(area.left)),
                               static_cast<uint>(PixelsDown(area.bottom) - PixelsDown(area.top)),
                               PixelsAcross(area.left), PixelsDown(area.top)};
    const int width = static_cast<int>(settings.width), height = static_cast<int>(settings.height);
    if (!screen || screenWidth != width || screenHeight != height) {
        screen = {MakeTexture(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                              SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, width, height),
                  [device = device](SDL_GPUTexture* texture) { SDL_ReleaseGPUTexture(device, texture); }};
        screenWidth = width;
        screenHeight = height;
    }
    SDL_GPUCommandBuffer* commands = screen ? Upload() : nullptr;
    if (!commands) {
        return false;
    }
    DrawBatches(commands);
    ReadPicture(commands, kShowPicture, number, screen.get(), settings);
    if (SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(commands)) {
        frames.push_back(fence);
    }
    // The processor stays at most this many pictures ahead.
    while (frames.size() > 2) {
        SDL_WaitForGPUFences(device, true, &frames.front(), 1);
        SDL_ReleaseGPUFence(device, frames.front());
        frames.pop_front();
    }
    return ShowTexture(device, screen, width, height);
}

void GraphicsCardRenderer::Show(const Buffer& buffer, const Area& area) {
    const int number = FindTarget(buffer, false);
    bool isThere = false;
    if (number >= 0 && area.right <= buffer.width * 64 && area.bottom <= kMostRows) {
        ForEachPage(buffer, area, [&](int at, int, int) { isThere = isThere || pages[at].target == number; });
    }
    if (isThere && GrowTarget(number, area.bottom)) {
        LoadPages(number, area);
        if (ShowTarget(number, area)) {
            return;
        }
    }
    BeforeRead(buffer, area);
    ShowMemory(buffer, area);
}

} // namespace

std::unique_ptr<Renderer> MakeGraphicsCardRenderer(SDL_GPUDevice* device, Scale scale) {
    auto renderer = std::make_unique<GraphicsCardRenderer>(device, scale);
    if (!renderer->Start()) {
        return nullptr;
    }
    return renderer;
}

} // namespace Ps2Host
