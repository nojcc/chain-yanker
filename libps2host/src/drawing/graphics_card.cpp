#include "drawing/graphics_card.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <deque>
#include <iterator>
#include <string>
#include <unordered_map>
#include <vector>

#include <SDL3/SDL_log.h>

#include "video/window.h"

// The text of pixel.h and shaders.metal, then a null pointer. The build makes this.
extern const char* const ps2HostDrawingShaders[];

namespace Ps2Host::Rendering {
namespace {

constexpr const char* kShaderStart = "#include <metal_stdlib>\n"
                                     "#define PIXEL_CODE static inline\n";

constexpr SDL_GPUTextureFormat kColourFormat = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
constexpr SDL_GPUTextureFormat kDepthFormat = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;

// What the shaders get, in the same order.
struct PictureValues {
    float width, height, side, resolution;
};
struct Look {
    uint blend, opacityTest, opacity, isSmooth;
    bool operator==(const Look&) const = default;
};

// Shapes that are drawn in the same way, one after the other.
struct Batch {
    SDL_GPUTexture* texture;
    SDL_GPUSampler* sampler;
    SDL_GPUGraphicsPipeline* pipeline;
    bool keepsSides;
    Look look;
    uint first, count; // corners
};

bool LogFailure(const char* what) {
    SDL_LogError(SDL_LOG_CATEGORY_GPU, "%s: %s", what, SDL_GetError());
    return false;
}

class GraphicsCardRenderer : public Renderer {
  public:
    GraphicsCardRenderer(SDL_GPUDevice* device, const View& view) : Renderer(view), device(device) {
    }
    ~GraphicsCardRenderer() override;

    bool Open();

    bool MakeTexture(int number, const uint* colours, int width, int height) override;
    void FreeTexture(int number) override;
    void Start(const Size& size, uint colour) override;
    void Draw(const Shape& shape) override;
    void Show() override;
    bool Read(uint* colours) override;

  private:
    // How the card mixes. It can't do it by itself for the last one.
    enum Mixing { kOver, kTakenAway, kStrong, kMixings };
    static constexpr int kDepthTests = 3;

    SDL_GPUShader* MakeShader(const std::string& code, const char* name, SDL_GPUShaderStage stage);
    SDL_GPUGraphicsPipeline* MakePipeline(SDL_GPUShader* vertex, SDL_GPUShader* fragment, Mixing mixing,
                                          DepthTest depthTest);
    SDL_GPUTexture* NewTexture(SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage, int width, int height);
    SDL_GPUTexture* NewTexture(const uint* colours, int width, int height);
    bool SetSize(const Size& newSize);
    bool Upload(SDL_GPUCommandBuffer* commands);
    void DrawBatches(SDL_GPUCommandBuffer* commands);
    void ForgetShapes();

    SDL_GPUDevice* device;
    SDL_GPUGraphicsPipeline* pipelines[kMixings][kDepthTests] = {};
    SDL_GPUSampler* samplers[8] = {}; // by whether they smooth, repeat across and repeat down
    SDL_GPUTexture* plain = nullptr;  // leaves colours as they are

    std::unordered_map<int, SDL_GPUTexture*> textures;
    std::vector<SDL_GPUTexture*> freed; // may still be in a batch

    Size size = {};
    uint background = 0;
    std::shared_ptr<SDL_GPUTexture> picture; // the window shows it
    SDL_GPUTexture* depths = nullptr;
    std::vector<Batch> batches;
    std::vector<Corner> corners;
    SDL_GPUBuffer* cornerBuffer = nullptr;
    SDL_GPUTransferBuffer* cornerUpload = nullptr;
    std::size_t cornerRoom = 0;
    std::deque<SDL_GPUFence*> pictures; // the ones that the card isn't known to be done with
};

SDL_GPUShader* GraphicsCardRenderer::MakeShader(const std::string& code, const char* name, SDL_GPUShaderStage stage) {
    SDL_GPUShaderCreateInfo info = {};
    info.code = reinterpret_cast<const Uint8*>(code.c_str());
    info.code_size = code.size() + 1;
    info.entrypoint = name;
    info.format = kShaderFormat;
    info.stage = stage;
    info.num_uniform_buffers = 1;
    info.num_samplers = stage == SDL_GPU_SHADERSTAGE_FRAGMENT ? 1 : 0;
    return SDL_CreateGPUShader(device, &info);
}

SDL_GPUGraphicsPipeline* GraphicsCardRenderer::MakePipeline(SDL_GPUShader* vertex, SDL_GPUShader* fragment,
                                                            Mixing mixing, DepthTest depthTest) {
    const SDL_GPUVertexBufferDescription buffer = {0, sizeof(Corner), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
    const SDL_GPUVertexAttribute attributes[] = {
        {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(Corner, x)},
        {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(Corner, u)},
        {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(Corner, colour)},
    };
    SDL_GPUColorTargetDescription target = {};
    target.format = kColourFormat;
    if (mixing != kStrong) {
        SDL_GPUColorTargetBlendState& state = target.blend_state;
        state.enable_blend = true;
        state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        state.dst_color_blendfactor =
            mixing == kOver ? SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA : SDL_GPU_BLENDFACTOR_ONE;
        state.color_blend_op = mixing == kOver ? SDL_GPU_BLENDOP_ADD : SDL_GPU_BLENDOP_REVERSE_SUBTRACT;
        // The picture has no opacity of its own.
        state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
        state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    }
    SDL_GPUGraphicsPipelineCreateInfo info = {};
    info.vertex_shader = vertex;
    info.fragment_shader = fragment;
    info.vertex_input_state = {&buffer, 1, attributes, static_cast<Uint32>(std::size(attributes))};
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.depth_stencil_state.enable_depth_test = true;
    info.depth_stencil_state.enable_depth_write = true;
    info.depth_stencil_state.compare_op = depthTest == DepthTest::kAll            ? SDL_GPU_COMPAREOP_ALWAYS
                                          : depthTest == DepthTest::kNearerOrSame ? SDL_GPU_COMPAREOP_GREATER_OR_EQUAL
                                                                                  : SDL_GPU_COMPAREOP_GREATER;
    info.target_info.color_target_descriptions = &target;
    info.target_info.num_color_targets = 1;
    info.target_info.depth_stencil_format = kDepthFormat;
    info.target_info.has_depth_stencil_target = true;
    return SDL_CreateGPUGraphicsPipeline(device, &info);
}

SDL_GPUTexture* GraphicsCardRenderer::NewTexture(SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage, int width,
                                                 int height) {
    SDL_GPUTextureCreateInfo info = {};
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = format;
    info.usage = usage;
    info.width = static_cast<Uint32>(width);
    info.height = static_cast<Uint32>(height);
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    return SDL_CreateGPUTexture(device, &info);
}

bool GraphicsCardRenderer::Open() {
    std::string code = kShaderStart;
    for (const char* const* text = ps2HostDrawingShaders; *text; text++) {
        code += *text;
    }
    SDL_GPUShader* const vertex = MakeShader(code, "PlaceCorner", SDL_GPU_SHADERSTAGE_VERTEX);
    SDL_GPUShader* const fragment = MakeShader(code, "Draw", SDL_GPU_SHADERSTAGE_FRAGMENT);
    SDL_GPUShader* const strong = MakeShader(code, "DrawStrong", SDL_GPU_SHADERSTAGE_FRAGMENT);
    bool isDone = vertex && fragment && strong;
    for (int i = 0; i < kMixings; i++) {
        for (int k = 0; k < kDepthTests; k++) {
            const Mixing mixing = static_cast<Mixing>(i);
            pipelines[i][k] =
                isDone ? MakePipeline(vertex, mixing == kStrong ? strong : fragment, mixing, static_cast<DepthTest>(k))
                       : nullptr;
            isDone = pipelines[i][k] != nullptr;
        }
    }
    if (!isDone) {
        LogFailure("The graphics card can't run a shader");
    }
    SDL_ReleaseGPUShader(device, vertex);
    SDL_ReleaseGPUShader(device, fragment);
    SDL_ReleaseGPUShader(device, strong);
    for (int i = 0; i < 8 && isDone; i++) {
        SDL_GPUSamplerCreateInfo info = {};
        info.min_filter = info.mag_filter = (i & 1) != 0 ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST;
        info.address_mode_u =
            (i & 2) != 0 ? SDL_GPU_SAMPLERADDRESSMODE_REPEAT : SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        info.address_mode_v =
            (i & 4) != 0 ? SDL_GPU_SAMPLERADDRESSMODE_REPEAT : SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        info.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        samplers[i] = SDL_CreateGPUSampler(device, &info);
        isDone = samplers[i] != nullptr || LogFailure("The graphics card can't read textures");
    }
    constexpr uint kPlain = 0x80808080;
    plain = isDone ? NewTexture(&kPlain, 1, 1) : nullptr;
    return plain != nullptr;
}

GraphicsCardRenderer::~GraphicsCardRenderer() {
    SDL_WaitForGPUIdle(device);
    ForgetShapes();
    for (SDL_GPUFence* fence : pictures) {
        SDL_ReleaseGPUFence(device, fence);
    }
    for (const auto& [number, texture] : textures) {
        SDL_ReleaseGPUTexture(device, texture);
    }
    SDL_ReleaseGPUTexture(device, plain);
    SDL_ReleaseGPUTexture(device, depths);
    SDL_ReleaseGPUBuffer(device, cornerBuffer);
    SDL_ReleaseGPUTransferBuffer(device, cornerUpload);
    for (SDL_GPUSampler* sampler : samplers) {
        SDL_ReleaseGPUSampler(device, sampler);
    }
    for (const auto& kind : pipelines) {
        for (SDL_GPUGraphicsPipeline* pipeline : kind) {
            SDL_ReleaseGPUGraphicsPipeline(device, pipeline);
        }
    }
}

// Makes a texture and copies its colours to the card.
SDL_GPUTexture* GraphicsCardRenderer::NewTexture(const uint* colours, int width, int height) {
    SDL_GPUTransferBufferCreateInfo info = {};
    info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    info.size = static_cast<Uint32>(width) * static_cast<Uint32>(height) * 4;
    SDL_GPUTexture* texture = NewTexture(kColourFormat, SDL_GPU_TEXTUREUSAGE_SAMPLER, width, height);
    SDL_GPUTransferBuffer* upload = texture ? SDL_CreateGPUTransferBuffer(device, &info) : nullptr;
    void* const mapped = upload ? SDL_MapGPUTransferBuffer(device, upload, false) : nullptr;
    SDL_GPUCommandBuffer* const commands = mapped ? SDL_AcquireGPUCommandBuffer(device) : nullptr;
    if (mapped) {
        std::memcpy(mapped, colours, info.size);
        SDL_UnmapGPUTransferBuffer(device, upload);
    }
    if (commands) {
        SDL_GPUCopyPass* const pass = SDL_BeginGPUCopyPass(commands);
        SDL_GPUTextureTransferInfo from = {};
        from.transfer_buffer = upload;
        SDL_GPUTextureRegion to = {};
        to.texture = texture;
        to.w = static_cast<Uint32>(width);
        to.h = static_cast<Uint32>(height);
        to.d = 1;
        SDL_UploadToGPUTexture(pass, &from, &to, false);
        SDL_EndGPUCopyPass(pass);
    }
    if (!commands || !SDL_SubmitGPUCommandBuffer(commands)) {
        LogFailure("Can't make a texture");
        SDL_ReleaseGPUTexture(device, texture);
        texture = nullptr;
    }
    SDL_ReleaseGPUTransferBuffer(device, upload);
    return texture;
}

bool GraphicsCardRenderer::MakeTexture(int number, const uint* colours, int width, int height) {
    SDL_GPUTexture* const texture = NewTexture(colours, width, height);
    if (texture) {
        textures[number] = texture;
    }
    return texture != nullptr;
}

void GraphicsCardRenderer::FreeTexture(int number) {
    const auto found = textures.find(number);
    freed.push_back(found->second);
    textures.erase(found);
}

// Leaves out what wasn't sent to the card.
void GraphicsCardRenderer::ForgetShapes() {
    batches.clear();
    corners.clear();
    for (SDL_GPUTexture* texture : freed) {
        SDL_ReleaseGPUTexture(device, texture);
    }
    freed.clear();
}

void GraphicsCardRenderer::Start(const Size& newSize, uint colour) {
    ForgetShapes();
    background = colour;
    if (!picture || newSize.width != size.width || newSize.height != size.height) {
        SDL_ReleaseGPUTexture(device, depths);
        depths = NewTexture(kDepthFormat, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET, newSize.width, newSize.height);
        picture = {NewTexture(kColourFormat, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
                              newSize.width, newSize.height),
                   [device = device](SDL_GPUTexture* texture) { SDL_ReleaseGPUTexture(device, texture); }};
        if (!depths || !picture) {
            LogFailure("Can't make a picture");
        }
    }
    size = newSize;
}

void GraphicsCardRenderer::Draw(const Shape& shape) {
    const Style& style = shape.style;
    const Mixing mixing = shape.isStrong ? kStrong : style.blend == Blend::kTakeAway ? kTakenAway : kOver;
    const int sampler = (style.isSmooth ? 1 : 0) | (style.repeatsAcross ? 2 : 0) | (style.repeatsDown ? 4 : 0);
    const Batch batch = {style.texture != 0 ? textures.at(style.texture) : plain,
                         samplers[sampler],
                         pipelines[mixing][static_cast<int>(style.depthTest)],
                         style.keepsSides,
                         {static_cast<uint>(style.blend), static_cast<uint>(style.opacityTest),
                          static_cast<uint>(style.opacity), style.isSmooth ? 1u : 0u},
                         static_cast<uint>(corners.size()),
                         0};
    if (batches.empty() || batches.back().texture != batch.texture || batches.back().sampler != batch.sampler ||
        batches.back().pipeline != batch.pipeline || batches.back().keepsSides != batch.keepsSides ||
        batches.back().look != batch.look) {
        batches.push_back(batch);
    }
    for (int i = 2; i < shape.count; i++) {
        corners.insert(corners.end(), {shape.corners[i - 2], shape.corners[i - 1], shape.corners[i]});
    }
    batches.back().count = static_cast<uint>(corners.size()) - batches.back().first;
}

// Copies the corners to the card.
bool GraphicsCardRenderer::Upload(SDL_GPUCommandBuffer* commands) {
    if (corners.empty()) {
        return true;
    }
    if (corners.size() > cornerRoom) {
        SDL_ReleaseGPUBuffer(device, cornerBuffer);
        SDL_ReleaseGPUTransferBuffer(device, cornerUpload);
        const Uint32 room = static_cast<Uint32>(corners.size() * 2 * sizeof(Corner));
        const SDL_GPUBufferCreateInfo buffer = {SDL_GPU_BUFFERUSAGE_VERTEX, room, 0};
        const SDL_GPUTransferBufferCreateInfo upload = {SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, room, 0};
        cornerBuffer = SDL_CreateGPUBuffer(device, &buffer);
        cornerUpload = SDL_CreateGPUTransferBuffer(device, &upload);
        cornerRoom = cornerBuffer && cornerUpload ? corners.size() * 2 : 0;
    }
    // What the card may still be using from the last picture stays as it is when these are cycled.
    void* const mapped = cornerRoom != 0 ? SDL_MapGPUTransferBuffer(device, cornerUpload, true) : nullptr;
    if (!mapped) {
        return LogFailure("Can't get memory on the graphics card");
    }
    const std::size_t count = corners.size() * sizeof(Corner);
    std::memcpy(mapped, corners.data(), count);
    SDL_UnmapGPUTransferBuffer(device, cornerUpload);
    SDL_GPUCopyPass* const pass = SDL_BeginGPUCopyPass(commands);
    const SDL_GPUTransferBufferLocation from = {cornerUpload, 0};
    const SDL_GPUBufferRegion to = {cornerBuffer, 0, static_cast<Uint32>(count)};
    SDL_UploadToGPUBuffer(pass, &from, &to, true);
    SDL_EndGPUCopyPass(pass);
    return true;
}

void GraphicsCardRenderer::DrawBatches(SDL_GPUCommandBuffer* commands) {
    const auto part = [&](int shift) { return static_cast<float>(background >> shift & 0xFF) / 255.0f; };
    SDL_GPUColorTargetInfo colours = {};
    colours.texture = picture.get();
    colours.clear_color = {part(0), part(8), part(16), 1};
    colours.load_op = SDL_GPU_LOADOP_CLEAR;
    colours.store_op = SDL_GPU_STOREOP_STORE;
    colours.cycle = true; // the window can still be showing the last one
    SDL_GPUDepthStencilTargetInfo depth = {};
    depth.texture = depths;
    depth.clear_depth = 0;
    depth.load_op = SDL_GPU_LOADOP_CLEAR;
    depth.store_op = SDL_GPU_STOREOP_DONT_CARE;
    depth.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    depth.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    depth.cycle = true;
    SDL_GPURenderPass* const pass = SDL_BeginGPURenderPass(commands, &colours, 1, &depth);
    const PictureValues values = {static_cast<float>(size.width), static_cast<float>(size.height),
                                  static_cast<float>(size.side), static_cast<float>(size.resolution)};
    SDL_PushGPUVertexUniformData(commands, 0, &values, sizeof(values));
    if (!batches.empty()) {
        const SDL_GPUBufferBinding binding = {cornerBuffer, 0};
        SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
    }
    for (const Batch& batch : batches) {
        const SDL_GPUTextureSamplerBinding texture = {batch.texture, batch.sampler};
        const int side = batch.keepsSides ? size.side : 0;
        const SDL_Rect area = {side, 0, size.width - side * 2, size.height};
        SDL_BindGPUGraphicsPipeline(pass, batch.pipeline);
        SDL_SetGPUScissor(pass, &area);
        SDL_BindGPUFragmentSamplers(pass, 0, &texture, 1);
        SDL_PushGPUFragmentUniformData(commands, 0, &batch.look, sizeof(batch.look));
        SDL_DrawGPUPrimitives(pass, batch.count, 1, batch.first, 0);
    }
    SDL_EndGPURenderPass(pass);
}

void GraphicsCardRenderer::Show() {
    SDL_GPUCommandBuffer* const commands = picture && depths ? SDL_AcquireGPUCommandBuffer(device) : nullptr;
    if (!commands) {
        LogFailure("Can't use the graphics card");
        return;
    }
    if (!Upload(commands)) {
        batches.clear();
    }
    DrawBatches(commands);
    if (SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(commands)) {
        pictures.push_back(fence);
    } else {
        LogFailure("The graphics card can't draw");
    }
    ForgetShapes();
    // The processor stays at most this many pictures ahead.
    while (pictures.size() > 2) {
        SDL_WaitForGPUFences(device, true, &pictures.front(), 1);
        SDL_ReleaseGPUFence(device, pictures.front());
        pictures.pop_front();
    }
    ShowTexture(device, picture, size.width, size.height);
}

bool GraphicsCardRenderer::Read(uint* colours) {
    SDL_GPUTransferBufferCreateInfo info = {};
    info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    info.size = static_cast<Uint32>(size.width) * static_cast<Uint32>(size.height) * 4;
    SDL_GPUTransferBuffer* const download = picture ? SDL_CreateGPUTransferBuffer(device, &info) : nullptr;
    SDL_GPUCommandBuffer* const commands = download ? SDL_AcquireGPUCommandBuffer(device) : nullptr;
    const void* data = nullptr;
    if (commands) {
        SDL_GPUCopyPass* const pass = SDL_BeginGPUCopyPass(commands);
        SDL_GPUTextureRegion from = {};
        from.texture = picture.get();
        from.w = static_cast<Uint32>(size.width);
        from.h = static_cast<Uint32>(size.height);
        from.d = 1;
        SDL_GPUTextureTransferInfo to = {};
        to.transfer_buffer = download;
        SDL_DownloadFromGPUTexture(pass, &from, &to);
        SDL_EndGPUCopyPass(pass);
        SDL_GPUFence* const fence = SDL_SubmitGPUCommandBufferAndAcquireFence(commands);
        if (fence && SDL_WaitForGPUFences(device, true, &fence, 1)) {
            data = SDL_MapGPUTransferBuffer(device, download, false);
        }
        SDL_ReleaseGPUFence(device, fence);
    }
    if (data) {
        std::memcpy(colours, data, info.size);
        SDL_UnmapGPUTransferBuffer(device, download);
    } else {
        LogFailure("Can't read a picture from the graphics card");
    }
    SDL_ReleaseGPUTransferBuffer(device, download);
    return data != nullptr;
}

} // namespace

std::unique_ptr<Renderer> MakeGraphicsCardRenderer(SDL_GPUDevice* device, const View& view) {
    auto renderer = std::make_unique<GraphicsCardRenderer>(device, view);
    if (!renderer->Open()) {
        return nullptr;
    }
    return renderer;
}

} // namespace Ps2Host::Rendering
