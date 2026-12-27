// Opens a made-up room with the tools for looking at rooms and flies the camera with a virtual gamepad. Also checks
// what the game logs about the parts of a room that the port doesn't have.
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include <SDL3/SDL_main.h>

#include "bindings/system.h"
#include "copy/copy.h"
#include "game/game.h"
#include "game_memory.h"
#include "made_up_model.h"
#include "picture.h"
#include "ps2host/input.h"
#include "ps2host/time.h"
#include "ps2host/video.h"
#include "tests/virtual_gamepad.h"
#include "tools/room_tools.h"

extern "C" {
#include "game/data.h"
#include "game/room.h"
#include "godhand/cCamera.h"
#include "godhand/gameWork.h"
}

constexpr int kMiddleX = 256, kMiddleY = 224;
constexpr uint32_t kSquare = 0x28644B; // the larger square, as the room's light shows it

static std::vector<std::string> sLog;

static void SDLCALL KeepLog(void*, int, SDL_LogPriority, const char* message) {
    sLog.push_back(message);
}

static int LogCount(const std::string& text) {
    return static_cast<int>(
        std::count_if(sLog.begin(), sLog.end(), [&](const auto& line) { return line.find(text) != line.npos; }));
}

static bool OpenGame() {
    // The street with a list of 3 objects, one of enemies with nothing in it, and a square for the special pass.
    Bytes street = MakeStreet(3.2f, 1.56f, -20);
    const Bytes objects = Words({0x00424F4F, 3}), enemies = Words({0x00424F4F, 0});
    uint32_t start, record;
    Bytes scenery;
    {
        // The scenery comes second in the room, and its models second in the scenery.
        const auto part = [](const Bytes& pack, uint32_t number) {
            uint32_t place;
            std::memcpy(&place, &pack[4 + number * 4], 4);
            return place;
        };
        const uint32_t end = part(street, 2);
        start = part(street, 1);
        scenery.assign(street.begin() + start, street.begin() + end);
        const uint32_t model = part(scenery, 1);
        std::memcpy(&record, &scenery[model + 0x10], 4);
        Put32(&scenery, model + record + 0x34, CMODEL_MESH_SPECIAL);
    }
    street = MakeNamedPack({{kSizesTag, Words({2 | 2 << 16, 0x2000, 0, 0x4000, 2 | 2 << 16})},
                            {kSceneryTag, scenery},
                            {kLightsTag, MakeLights()},
                            {kObjectsTag, objects},
                            {kEnemiesTag, enemies}});
    const std::vector<std::pair<std::string, Bytes>> files = {
        {StartupFile(2), Pattern(300, 1)},
        {StartupFile(4), Bytes(400)},
        {StartupFile(1), Pattern(500, 3)},
        {ObjectFile(0x100), MakeNamedPack({{"ELS", Bytes(16)}})},
        {ObjectFile(kObject), Pattern(700, 5)},
        {kFont, Pattern(100, 6)},
        {RoomFile(kTitleRoom), MakeRoom()},
        {RoomFile(kFirstRoom), street},
        {StartupFile(kPlacesFile), MakePlaces(kFirstRoom, 3, 0.5f, -20, 180)},
    };
    std::vector<std::pair<std::string, uint32_t>> list;
    std::vector<Bytes> contents;
    for (const auto& [name, data] : files) {
        list.push_back({name, static_cast<uint32_t>(data.size())});
        contents.push_back(data);
    }
    Save("_DATA.AFS", MakeAfs(contents));
    Save("GODHAND.FST", MakeListOf(list));
    Save("SLUS_215.03", MakeGameProgram());
    std::string error;
    return Copy::OpenGame(sFolder.string(), &error) && Game_Start();
}

static int Step() {
    Ps2Host::UpdateWindow();
    const int isOpen = RoomTools_Step();
    Game_RunFrame();
    return isOpen;
}

static void Run(int frames) {
    while (frames-- > 0) {
        Step();
    }
}

static const cCamera& Camera() {
    return *At<Pointer<cCamera>>(0x005CAFF0);
}

static bool IsNear(float a, float b, float distance = 0.01f) {
    if (std::abs(a - b) <= distance) {
        return true;
    }
    SDL_Log("%g isn't %g", a, b);
    return false;
}

static SDL_Joystick* sPad;

// Moves a stick or a trigger all the way for a number of frames.
static void Push(SDL_GamepadAxis axis, bool isMore, int frames) {
    SDL_SetJoystickVirtualAxis(sPad, axis, isMore ? SDL_JOYSTICK_AXIS_MAX : SDL_JOYSTICK_AXIS_MIN);
    Run(frames);
    SDL_SetJoystickVirtualAxis(sPad, axis, 0);
    Run(3);
}

static void Hold(SDL_GamepadButton button, int frames) {
    SDL_SetJoystickVirtualButton(sPad, button, true);
    Run(frames);
    SDL_SetJoystickVirtualButton(sPad, button, false);
    Run(3);
}

static void TestOpening() {
    int frames = 0;
    while (!Step() && ++frames < 300) {
    }
    CHECK(D_007474A0.room == kFirstRoom && D_005CAC90.state == GAME_RUN_ROOM);
    CHECK(D_007474A0.startPos[0] == 3 && D_007474A0.startPos[2] == -20);
    CHECK(D_007474A0.frame == 1); // it counts from here
}

// Each part that is missing is logged once.
static void TestLog() {
    Run(5);
    CHECK(LogCount("Room 100 has something") == 3);
    CHECK(LogCount("code of its own") == 1 && LogCount("objects") == 1 && LogCount("special pass") == 1);
    CHECK(LogCount("enemies") == 0 && LogCount("bends") == 0);
}

// The camera starts 4 in front of the square and looks along -z, so x grows to the right.
static void TestFlying() {
    const float x = Camera().eye.x, y = Camera().eye.y, z = Camera().eye.z;
    CHECK(IsNear(x, 3.2f) && IsNear(z, -16, 0.02f));
    CHECK(Distance(TakePicture().At(kMiddleX, kMiddleY), kSquare) <= 1);

    Push(SDL_GAMEPAD_AXIS_LEFTY, false, 4); // forward
    CHECK(Camera().eye.z < z - 0.7f && Camera().eye.z > z - 1.6f && IsNear(Camera().eye.x, x));
    Hold(SDL_GAMEPAD_BUTTON_START, 2); // back to where it was
    CHECK(IsNear(Camera().eye.x, x) && IsNear(Camera().eye.y, y) && IsNear(Camera().eye.z, z));

    // To the right by more than half of the square, which is then on the left.
    Push(SDL_GAMEPAD_AXIS_LEFTX, true, 4);
    CHECK(Camera().eye.x > x + 0.7f && IsNear(Camera().eye.z, z));
    CHECK(Distance(TakePicture().At(kMiddleX, kMiddleY), kSquare) > 1);
    CHECK(Distance(TakePicture().At(kMiddleX - 180, kMiddleY), kSquare) <= 1);
    Hold(SDL_GAMEPAD_BUTTON_START, 2);

    // A turn to the right has the same effect.
    Push(SDL_GAMEPAD_AXIS_RIGHTX, true, 5);
    CHECK(Camera().target.x > Camera().eye.x + 0.1f && IsNear(Camera().eye.x, x));
    CHECK(Distance(TakePicture().At(kMiddleX - 150, kMiddleY), kSquare) <= 1);
    Hold(SDL_GAMEPAD_BUTTON_START, 2);
    Hold(SDL_GAMEPAD_BUTTON_DPAD_RIGHT, 5);
    CHECK(Camera().target.x > Camera().eye.x + 0.1f);
    Hold(SDL_GAMEPAD_BUTTON_START, 2);

    Hold(SDL_GAMEPAD_BUTTON_DPAD_UP, 200); // it stops before it's upside down
    CHECK(Camera().target.y > Camera().eye.y + 0.99f && Camera().target.z < Camera().eye.z);
    Hold(SDL_GAMEPAD_BUTTON_START, 2);
    Hold(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, 4);
    CHECK(Camera().eye.y > y + 0.7f && IsNear(Camera().eye.z, z));
    Hold(SDL_GAMEPAD_BUTTON_START, 2);
    Hold(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, 4);
    CHECK(Camera().eye.y < y - 0.7f);
}

// What it logs is what puts it there again.
static void TestPlacing() {
    RoomTools_PlaceCamera(1, 2, 3, 90, 30);
    D_007474A0.room = kTitleRoom; // as if the room opened again
    RoomTools_Step();
    D_007474A0.room = kFirstRoom;
    Run(1);
    CHECK(IsNear(Camera().eye.x, 1) && IsNear(Camera().eye.y, 2) && IsNear(Camera().eye.z, 3));
    CHECK(IsNear(Camera().target.x, 1.866f) && IsNear(Camera().target.y, 2.5f) && IsNear(Camera().target.z, 3));
    sLog.clear();
    Hold(SDL_GAMEPAD_BUTTON_BACK, 4);
    CHECK(LogCount("--room 100 --camera 1.00,2.00,3.00,90.0,30.0") == 1);
}

int main(int, char**) {
    if (!StartPs2()) {
        return 1;
    }
    IgnoreRealGamepads();
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    Ps2Host::SkipWaits(true);
    Ps2Host::RunHeadless();
    CHECK(Ps2Host::OpenWindow("Test") && Ps2Host::OpenInput());
    sPad = AttachGamepad();
    ReleaseTriggers(sPad);
    SDL_SetLogOutputFunction(KeepLog, nullptr);
    MakeFolder();
    RoomTools_OpenRoom(kFirstRoom, 0);
    RoomTools_UseFreeCamera();
    CHECK(OpenGame());
    TestOpening();
    TestLog();
    TestFlying();
    TestPlacing();
    SDL_SetLogOutputFunction(SDL_GetDefaultLogOutputFunction(), nullptr);
    Game_Stop();
    Copy::CloseGame();
    Ps2Host::CloseInput();
    Ps2Host::CloseWindow();
    return Finish();
}
