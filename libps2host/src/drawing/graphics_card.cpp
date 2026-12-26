#include "drawing/graphics_card.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <deque>
#include <functional>
#include <iterator>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include <SDL3/SDL_log.h>

#include "video/window.h"

// The text of pixel.h and shaders.metal, then a null pointer. The build makes this.
extern const char* const ps2HostShaders[];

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
struct Placing {
    float matrix[16];
    Tint tint;
    float move[2], unused[2];
};
struct Bones {
    float directions[3][4], colours[3][4];
    float everywhere[4];
    float rows[kMostBones][3][4]; // only as many as a mesh needs are sent
};
struct Look {
    uint blend, opacityTest, opacity, isSmooth;
    float fogStart, fogEnd;
    float fogColour[3];
    bool operator==(const Look&) const = default;
};

static_assert(sizeof(Bones) <= 4096 && sizeof(MeshBend) == 28); // cards take no more at once
static_assert(sizeof(Corner) == sizeof(MeshCorner) && offsetof(Corner, u) == offsetof(MeshCorner, u) &&
              offsetof(Corner, colour) == offsetof(MeshCorner, colour));

struct Mesh {
    SDL_GPUBuffer *corners, *numbers;
    SDL_GPUBuffer* bends; // or null
};

// How the card draws. Each combination has a pipeline.
struct Way {
    enum Mixing { kOver, kTakenAway, kBrighter, kStrong, kMixings }; // it can't do the last one by itself
    Mixing mixing;
    DepthTest depthTest;
    bool hidesFarther;
    bool isMesh; // cut where its depth isn't between 0 and 1. A shape's is limited instead
    bool hidesBacks;
    bool bends;
    bool operator==(const Way&) const = default;
};

// Shapes that are drawn in the same way, one after the other, or a part of a mesh.
struct Batch {
    SDL_GPUTexture* texture;
    SDL_GPUSampler* sampler;
    Way way;
    bool keepsSides;
    Look look;
    std::optional<Mesh> mesh;
    Placing placing;
    std::vector<float> bones; // the start of a Bones, for a mesh that bends
    uint first, count;        // corners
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
    bool MakeMesh(int number, const MeshCorner* corners, const MeshBend* bends, int cornerCount, const uint* numbers,
                  int numberCount) override;
    void FreeMesh(int number) override;
    void Start(const Size& size, uint colour) override;
    void Draw(const Shape& shape) override;
    void Draw(const MeshPart& part) override;
    void Show() override;
    bool Read(uint* colours) override;

  private:
    SDL_GPUShader* MakeShader(const std::string& code, const char* name, SDL_GPUShaderStage stage, int uniforms);
    std::array<SDL_GPUShader*, 8> Shaders() const {
        return {placeCorner[0], placeCorner[1], placeBendingCorner, draw[0],
                draw[1],        drawStrong[0],  drawStrong[1],      brighten};
    }
    SDL_GPUGraphicsPipeline* FindPipeline(const Way& way);
    Batch MakeBatch(const Style& style, bool isStrong) const;
    SDL_GPUTexture* NewTexture(SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage, int width, int height);
    SDL_GPUTexture* NewTexture(const uint* colours, int width, int height);
    SDL_GPUBuffer* NewBuffer(const void* data, std::size_t size, SDL_GPUBufferUsageFlags usage);
    bool Send(const void* data, std::size_t size,
              const std::function<void(SDL_GPUCopyPass*, SDL_GPUTransferBuffer*)>& copy);
    bool SetSize(const Size& newSize);
    bool Upload(SDL_GPUCommandBuffer* commands);
    void DrawBatches(SDL_GPUCommandBuffer* commands);
    void ForgetShapes();
    void Release(const Mesh& mesh);

    SDL_GPUDevice* device;
    // For shapes and for meshes
    SDL_GPUShader *placeCorner[2] = {}, *draw[2] = {}, *drawStrong[2] = {}, *brighten = nullptr;
    SDL_GPUShader* placeBendingCorner = nullptr;
    std::vector<std::pair<Way, SDL_GPUGraphicsPipeline*>> pipelines; // made when they're first needed
    SDL_GPUSampler* samplers[8] = {}; // by whether they smooth, repeat across and repeat down
    SDL_GPUTexture* plain = nullptr;  // leaves colours as they are

    std::unordered_map<int, SDL_GPUTexture*> textures;
    std::unordered_map<int, Mesh> meshes;
    std::vector<SDL_GPUTexture*> freedTextures; // may still be in a batch, like these
    std::vector<Mesh> freedMeshes;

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

SDL_GPUShader* GraphicsCardRenderer::MakeShader(const std::string& code, const char* name, SDL_GPUShaderStage stage,
                                                int uniforms) {
    SDL_GPUShaderCreateInfo info = {};
    info.code = reinterpret_cast<const Uint8*>(code.c_str());
    info.code_size = code.size() + 1;
    info.entrypoint = name;
    info.format = kShaderFormat;
    info.stage = stage;
    info.num_uniform_buffers = static_cast<Uint32>(uniforms);
    info.num_samplers = stage == SDL_GPU_SHADERSTAGE_FRAGMENT ? 1 : 0;
    return SDL_CreateGPUShader(device, &info);
}

// Returns null, after logging why, if the card can't draw this way.
SDL_GPUGraphicsPipeline* GraphicsCardRenderer::FindPipeline(const Way& way) {
    for (const auto& [known, pipeline] : pipelines) {
        if (known == way) {
            return pipeline;
        }
    }
    const SDL_GPUVertexBufferDescription buffers[] = {
        {0, sizeof(Corner), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0},
        {1, sizeof(MeshBend), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0},
    };
    const SDL_GPUVertexAttribute attributes[] = {
        {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(Corner, x)},
        {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(Corner, u)},
        {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(Corner, colour)},
        {3, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(MeshBend, normal)},
        {4, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(MeshBend, shares)},
        {5, 1, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4, offsetof(MeshBend, bones)}, // with the unused byte after them
    };
    SDL_GPUColorTargetDescription target = {};
    target.format = kColourFormat;
    if (way.mixing != Way::kStrong) {
        SDL_GPUColorTargetBlendState& state = target.blend_state;
        state.enable_blend = true;
        state.src_color_blendfactor =
            way.mixing == Way::kBrighter ? SDL_GPU_BLENDFACTOR_DST_COLOR : SDL_GPU_BLENDFACTOR_ONE;
        state.dst_color_blendfactor =
            way.mixing == Way::kOver ? SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA : SDL_GPU_BLENDFACTOR_ONE;
        state.color_blend_op = way.mixing == Way::kTakenAway ? SDL_GPU_BLENDOP_REVERSE_SUBTRACT : SDL_GPU_BLENDOP_ADD;
        // The picture has no opacity of its own.
        state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
        state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    }
    SDL_GPUGraphicsPipelineCreateInfo info = {};
    const int kind = way.isMesh ? 1 : 0;
    info.vertex_shader = way.bends ? placeBendingCorner : placeCorner[kind];
    info.fragment_shader = way.mixing == Way::kStrong     ? drawStrong[kind]
                           : way.mixing == Way::kBrighter ? brighten
                                                          : draw[kind];
    info.vertex_input_state = {buffers, way.bends ? 2u : 1u, attributes, way.bends ? 6u : 3u};
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.rasterizer_state.enable_depth_clip = way.isMesh;
    info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_CLOCKWISE;
    info.rasterizer_state.cull_mode = way.hidesBacks ? SDL_GPU_CULLMODE_BACK : SDL_GPU_CULLMODE_NONE;
    info.depth_stencil_state.enable_depth_test = true;
    info.depth_stencil_state.enable_depth_write = way.hidesFarther;
    info.depth_stencil_state.compare_op = way.depthTest == DepthTest::kAll ? SDL_GPU_COMPAREOP_ALWAYS
                                          : way.depthTest == DepthTest::kNearerOrSame
                                              ? SDL_GPU_COMPAREOP_GREATER_OR_EQUAL
                                              : SDL_GPU_COMPAREOP_GREATER;
    info.target_info.color_target_descriptions = &target;
    info.target_info.num_color_targets = 1;
    info.target_info.depth_stencil_format = kDepthFormat;
    info.target_info.has_depth_stencil_target = true;
    SDL_GPUGraphicsPipeline* const pipeline = SDL_CreateGPUGraphicsPipeline(device, &info);
    if (!pipeline) {
        LogFailure("The graphics card can't run a shader");
    }
    pipelines.push_back({way, pipeline});
    return pipeline;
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
    for (const char* const* text = ps2HostShaders; *text; text++) {
        code += *text;
    }
    placeCorner[0] = MakeShader(code, "PlaceCorner", SDL_GPU_SHADERSTAGE_VERTEX, 1);
    placeCorner[1] = MakeShader(code, "PlaceMeshCorner", SDL_GPU_SHADERSTAGE_VERTEX, 2);
    placeBendingCorner = MakeShader(code, "PlaceBendingCorner", SDL_GPU_SHADERSTAGE_VERTEX, 3);
    draw[0] = MakeShader(code, "Draw", SDL_GPU_SHADERSTAGE_FRAGMENT, 1);
    draw[1] = MakeShader(code, "DrawMesh", SDL_GPU_SHADERSTAGE_FRAGMENT, 1);
    drawStrong[0] = MakeShader(code, "DrawStrong", SDL_GPU_SHADERSTAGE_FRAGMENT, 1);
    drawStrong[1] = MakeShader(code, "DrawMeshStrong", SDL_GPU_SHADERSTAGE_FRAGMENT, 1);
    brighten = MakeShader(code, "Brighten", SDL_GPU_SHADERSTAGE_FRAGMENT, 1);
    const auto shaders = Shaders();
    bool isDone = std::find(shaders.begin(), shaders.end(), nullptr) == shaders.end() ||
                  LogFailure("The graphics card can't use the shaders");
    // One with each shader, to see whether the card can do it.
    for (const Way::Mixing mixing : {Way::kOver, Way::kBrighter, Way::kStrong}) {
        for (const bool isMesh : {false, true}) {
            isDone = isDone && FindPipeline({mixing, DepthTest::kAll, true, isMesh, false, false});
        }
    }
    isDone = isDone && FindPipeline({Way::kOver, DepthTest::kAll, true, true, false, true});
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
    for (const auto& [number, mesh] : meshes) {
        Release(mesh);
    }
    SDL_ReleaseGPUTexture(device, plain);
    SDL_ReleaseGPUTexture(device, depths);
    SDL_ReleaseGPUBuffer(device, cornerBuffer);
    SDL_ReleaseGPUTransferBuffer(device, cornerUpload);
    for (SDL_GPUSampler* sampler : samplers) {
        SDL_ReleaseGPUSampler(device, sampler);
    }
    for (const auto& [way, pipeline] : pipelines) {
        SDL_ReleaseGPUGraphicsPipeline(device, pipeline);
    }
    for (SDL_GPUShader* shader : Shaders()) {
        SDL_ReleaseGPUShader(device, shader);
    }
}

// Copies data to the card. `copy` says where to.
bool GraphicsCardRenderer::Send(const void* data, std::size_t size,
                                const std::function<void(SDL_GPUCopyPass*, SDL_GPUTransferBuffer*)>& copy) {
    const SDL_GPUTransferBufferCreateInfo info = {SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, static_cast<Uint32>(size), 0};
    SDL_GPUTransferBuffer* const upload = SDL_CreateGPUTransferBuffer(device, &info);
    void* const mapped = upload ? SDL_MapGPUTransferBuffer(device, upload, false) : nullptr;
    SDL_GPUCommandBuffer* const commands = mapped ? SDL_AcquireGPUCommandBuffer(device) : nullptr;
    if (mapped) {
        std::memcpy(mapped, data, size);
        SDL_UnmapGPUTransferBuffer(device, upload);
    }
    if (commands) {
        SDL_GPUCopyPass* const pass = SDL_BeginGPUCopyPass(commands);
        copy(pass, upload);
        SDL_EndGPUCopyPass(pass);
    }
    const bool isSent = commands && SDL_SubmitGPUCommandBuffer(commands);
    SDL_ReleaseGPUTransferBuffer(device, upload);
    return isSent;
}

// Makes a texture with these colours.
SDL_GPUTexture* GraphicsCardRenderer::NewTexture(const uint* colours, int width, int height) {
    SDL_GPUTexture* const texture = NewTexture(kColourFormat, SDL_GPU_TEXTUREUSAGE_SAMPLER, width, height);
    const std::size_t size = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4;
    if (texture && Send(colours, size, [&](SDL_GPUCopyPass* pass, SDL_GPUTransferBuffer* upload) {
            SDL_GPUTextureTransferInfo from = {};
            from.transfer_buffer = upload;
            SDL_GPUTextureRegion to = {};
            to.texture = texture;
            to.w = static_cast<Uint32>(width);
            to.h = static_cast<Uint32>(height);
            to.d = 1;
            SDL_UploadToGPUTexture(pass, &from, &to, false);
        })) {
        return texture;
    }
    LogFailure("Can't make a texture");
    SDL_ReleaseGPUTexture(device, texture);
    return nullptr;
}

SDL_GPUBuffer* GraphicsCardRenderer::NewBuffer(const void* data, std::size_t size, SDL_GPUBufferUsageFlags usage) {
    const SDL_GPUBufferCreateInfo info = {usage, static_cast<Uint32>(size), 0};
    SDL_GPUBuffer* const buffer = SDL_CreateGPUBuffer(device, &info);
    if (buffer && Send(data, size, [&](SDL_GPUCopyPass* pass, SDL_GPUTransferBuffer* upload) {
            const SDL_GPUTransferBufferLocation from = {upload, 0};
            const SDL_GPUBufferRegion to = {buffer, 0, info.size};
            SDL_UploadToGPUBuffer(pass, &from, &to, false);
        })) {
        return buffer;
    }
    LogFailure("Can't make a mesh");
    SDL_ReleaseGPUBuffer(device, buffer);
    return nullptr;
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
    freedTextures.push_back(found->second);
    textures.erase(found);
}

bool GraphicsCardRenderer::MakeMesh(int number, const MeshCorner* newCorners, const MeshBend* bends, int cornerCount,
                                    const uint* numbers, int numberCount) {
    Mesh mesh = {};
    mesh.corners =
        NewBuffer(newCorners, static_cast<std::size_t>(cornerCount) * sizeof(MeshCorner), SDL_GPU_BUFFERUSAGE_VERTEX);
    mesh.numbers = mesh.corners ? NewBuffer(numbers, static_cast<std::size_t>(numberCount) * sizeof(uint),
                                            SDL_GPU_BUFFERUSAGE_INDEX)
                                : nullptr;
    if (mesh.numbers && bends) {
        mesh.bends =
            NewBuffer(bends, static_cast<std::size_t>(cornerCount) * sizeof(MeshBend), SDL_GPU_BUFFERUSAGE_VERTEX);
    }
    if (!mesh.numbers || (bends && !mesh.bends)) {
        Release(mesh);
        return false;
    }
    meshes[number] = mesh;
    return true;
}

void GraphicsCardRenderer::FreeMesh(int number) {
    const auto found = meshes.find(number);
    freedMeshes.push_back(found->second);
    meshes.erase(found);
}

void GraphicsCardRenderer::Release(const Mesh& mesh) {
    SDL_ReleaseGPUBuffer(device, mesh.corners);
    SDL_ReleaseGPUBuffer(device, mesh.numbers);
    SDL_ReleaseGPUBuffer(device, mesh.bends);
}

// Leaves out what wasn't sent to the card.
void GraphicsCardRenderer::ForgetShapes() {
    batches.clear();
    corners.clear();
    for (SDL_GPUTexture* texture : freedTextures) {
        SDL_ReleaseGPUTexture(device, texture);
    }
    freedTextures.clear();
    for (const Mesh& mesh : freedMeshes) {
        Release(mesh);
    }
    freedMeshes.clear();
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

// Everything but which corners it has.
Batch GraphicsCardRenderer::MakeBatch(const Style& style, bool isStrong) const {
    const Way::Mixing mixing = isStrong                          ? Way::kStrong
                               : style.blend == Blend::kTakeAway ? Way::kTakenAway
                               : style.blend == Blend::kBrighten ? Way::kBrighter
                                                                 : Way::kOver;
    const int sampler = (style.isSmooth ? 1 : 0) | (style.repeatsAcross ? 2 : 0) | (style.repeatsDown ? 4 : 0);
    Batch batch = {};
    batch.texture = style.texture != 0 ? textures.at(style.texture) : plain;
    batch.sampler = samplers[sampler];
    batch.way = {mixing, style.depthTest, style.hidesFarther, false, false, false};
    batch.keepsSides = style.keepsSides;
    batch.look.blend = static_cast<uint>(style.blend);
    batch.look.opacityTest = static_cast<uint>(style.opacityTest);
    batch.look.opacity = static_cast<uint>(style.opacity);
    batch.look.isSmooth = style.isSmooth ? 1 : 0;
    return batch;
}

void GraphicsCardRenderer::Draw(const Shape& shape) {
    Batch batch = MakeBatch(shape.style, shape.isStrong);
    batch.first = static_cast<uint>(corners.size());
    if (batches.empty() || batches.back().mesh || batches.back().texture != batch.texture ||
        batches.back().sampler != batch.sampler || batches.back().way != batch.way ||
        batches.back().keepsSides != batch.keepsSides || batches.back().look != batch.look) {
        batches.push_back(batch);
    }
    for (int i = 2; i < shape.count; i++) {
        corners.insert(corners.end(), {shape.corners[i - 2], shape.corners[i - 1], shape.corners[i]});
    }
    batches.back().count = static_cast<uint>(corners.size()) - batches.back().first;
}

// Gives the part of a Bones that a mesh needs.
std::vector<float> PackBones(const MeshStyle& look) {
    Bones bones = {};
    for (int i = 0; i < 3; i++) {
        const Light& light = look.lights[i];
        const float colour[3] = {light.red, light.green, light.blue};
        std::copy_n(light.direction, 3, bones.directions[i]);
        std::copy_n(colour, look.isLit ? 3 : 0, bones.colours[i]);
        bones.everywhere[i] = look.isLit ? look.everywhere[i] : 1.0f;
    }
    for (int bone = 0; bone < look.boneCount; bone++) {
        for (int i = 0; i < 12; i++) {
            bones.rows[bone][i / 4][i % 4] = look.bones[bone * 16 + i % 4 * 4 + i / 4];
        }
    }
    const float* const first = &bones.directions[0][0];
    return {first, first + (offsetof(Bones, rows) + static_cast<std::size_t>(look.boneCount) * sizeof(bones.rows[0])) /
                               sizeof(float)};
}

void GraphicsCardRenderer::Draw(const MeshPart& part) {
    const MeshStyle& look = part.look;
    Batch batch = MakeBatch(look.style, part.isStrong);
    batch.way.isMesh = true;
    batch.way.hidesBacks = look.hidesBacks;
    batch.mesh = meshes.at(part.mesh);
    batch.first = static_cast<uint>(part.first) * 3;
    batch.count = static_cast<uint>(part.count) * 3;
    std::copy(std::begin(look.matrix), std::end(look.matrix), batch.placing.matrix);
    batch.placing.tint = look.tint;
    batch.placing.move[0] = look.moveU;
    batch.placing.move[1] = look.moveV;
    batch.look.fogStart = look.fogStart;
    batch.look.fogEnd = look.fogEnd;
    for (int i = 0; i < 3; i++) {
        batch.look.fogColour[i] = static_cast<float>(look.fogColour >> i * 8 & 0xFF) / 255;
    }
    if (batch.mesh->bends) {
        batch.way.bends = true;
        batch.bones = PackBones(look);
    }
    batches.push_back(std::move(batch));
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
    for (const Batch& batch : batches) {
        SDL_GPUGraphicsPipeline* const pipeline = FindPipeline(batch.way);
        if (!pipeline) {
            continue;
        }
        const SDL_GPUTextureSamplerBinding texture = {batch.texture, batch.sampler};
        const int side = batch.keepsSides ? size.side : 0;
        const SDL_Rect area = {side, 0, size.width - side * 2, size.height};
        const SDL_GPUBufferBinding buffers[] = {{batch.mesh ? batch.mesh->corners : cornerBuffer, 0},
                                                {batch.way.bends ? batch.mesh->bends : nullptr, 0}};
        SDL_BindGPUGraphicsPipeline(pass, pipeline);
        SDL_SetGPUScissor(pass, &area);
        SDL_BindGPUVertexBuffers(pass, 0, buffers, batch.way.bends ? 2 : 1);
        SDL_BindGPUFragmentSamplers(pass, 0, &texture, 1);
        SDL_PushGPUFragmentUniformData(commands, 0, &batch.look, sizeof(batch.look));
        if (batch.mesh) {
            SDL_PushGPUVertexUniformData(commands, 1, &batch.placing, sizeof(batch.placing));
            if (batch.way.bends) {
                SDL_PushGPUVertexUniformData(commands, 2, batch.bones.data(),
                                             static_cast<Uint32>(batch.bones.size() * sizeof(float)));
            }
            const SDL_GPUBufferBinding numbers = {batch.mesh->numbers, 0};
            SDL_BindGPUIndexBuffer(pass, &numbers, SDL_GPU_INDEXELEMENTSIZE_32BIT);
            SDL_DrawGPUIndexedPrimitives(pass, batch.count, 1, batch.first, 0, 0);
        } else {
            SDL_DrawGPUPrimitives(pass, batch.count, 1, batch.first, 0);
        }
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
        std::erase_if(batches, [](const Batch& batch) { return !batch.mesh; });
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
