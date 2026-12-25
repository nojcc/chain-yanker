# File formats

Most of the files in the game's archive are packs of parts. This describes packs, models and motions. [Images](images.md) describes textures and layouts, and [Sound](sound.md) describes music and banks of effects.

The game trusts its files. The functions in `chain-yanker/copy/contents.h` check every offset, size and number before they return anything, and refuse damaged files. The port uses them before the game's code loads a texture. So far only [`chain-yanker-files show`](BUILDING.md#listing-and-extracting-the-games-files) reads models and motions.

All numbers are little-endian, and offsets count from the start of the part unless a table says otherwise. The port refuses models of an older version, and motions whose tracks are shorter than the game's code expects.

## Packs

| Offset | Size | What it is |
|---|---:|---|
| 0x0 | 4 | The number of parts |
| 0x4 | 4 each | Where each part starts, or 0 if there's nothing in its place |
| After those | 4 each | The name of each part: up to 3 capitals, digits or underscores, then zeros |

Parts are in order and start at multiples of 16. Each goes on until the next one starts. Two can share a place, some packs have no names, and a part can be a pack itself.

`SearchData` finds a part by its name, and by its number among those with the same name. These are some of the functions that use it:

| Function | What it looks for |
|---|---|
| `cModel_setupFromPack` | Models, and the pack of textures for them |
| `cOmBase_setTexChange` | The textures that a model can change to |
| `func_0031D1B0` | The models and textures of a room |
| `SearchCameraData` | The motions of cameras |
| `LightData_Load`, `func_002D6F40` | The lights of a room |
| `func_002C0F90` | The areas of a room where something can happen |
| `cDoor_getJumpData`, `cSceAtManager_findJumpPoint` | The places that a room's doors lead to |
| `System_initPools` | How many things of each kind a room needs memory for |
| `func_003057D0`, `func_00305A68` | Effects |
| `cIDManager_setIDData`, `func_0030D358` | Layouts and their textures |
| `cMenu_loadDataTables`, `cIDBase_setPackedMessData` | Text, and the pictures of its characters |
| `cSndSeTrack_switchSoundData`, `func_002CABE8` | Banks of sound effects |

The port can't read the parts for text, lights, areas, doors or effects yet.

## Models

A model is a list of meshes. Each has bones, and triangles in pieces that use one texture.

| Offset | Size | What it is |
|---|---:|---|
| 0x0 | 4 | The name of the format |
| 0x4 | 4 | The version: 3 |
| 0x8 | 2 | The number of meshes |
| 0x10 | 4 each | Where the description of each mesh starts |

A description is 0x70 bytes. The port reads these from it:

| Offset | Size | What it is |
|---|---:|---|
| 0x00 | 4 | Where the mesh's triangles start, from the description. It can be negative |
| 0x08 | 8 | The name of the mesh |
| 0x34 | 4 | Flags |

The triangles start with a header. Its offsets count from there:

| Offset | Size | What it is |
|---|---:|---|
| 0x00 | 4 | The name of the format |
| 0x04 | 4 | Where the bones start |
| 0x08 | 2 | The number of bones |
| 0x0A | 2 | The number of pieces |
| 0x20 | 4 each | Where each piece starts |

A bone is 16 bytes:

| Offset | Size | What it is |
|---|---:|---|
| 0x0 | 12 | Its position, in 3 floats |
| 0xC | 2 | The number of another bone, or -1 |
| 0xE | 2 | The number of the bone it hangs from, or -1. That one always comes first |

A piece starts with 0x20 bytes. Its offsets count from the start of the piece:

| Offset | Size | What it is |
|---|---:|---|
| 0x00 | 4 | Where the positions start |
| 0x04 | 4 | Where the normals start, or 0 |
| 0x08 | 4 | Where the texture coordinates start. `mdlPkt.h` calls this `ofsNrm` |
| 0x0C | 4 | Where the colours start. `mdlPkt.h` calls this `ofsUv` |
| 0x10 | 4 | Where the bones of the vertices start, or 0 |
| 0x14 | 2 | The number of vertices |
| 0x16 | 1 | The number of its texture |

What each vertex has depends on whether the piece can bend:

| | A piece that bends | A piece that doesn't |
|---|---|---|
| Position | 3 floats, and a number of 32 bits | 4 numbers of 16 bits |
| Normal | 4 bytes with signs | |
| Texture coordinates | 2 numbers of 16 bits | 2 numbers of 16 bits |
| Colour | Red, green, blue and opacity, a byte each. An opacity of 0x80 is fully opaque | The same |
| Bones | 4 bytes, each four times the number of a bone, then 4 percentages that add up to 100 | |

The vertices of a piece are strips of triangles: each vertex makes one with the two before it. If bit 15 of a position's fourth number is set, that vertex doesn't make a triangle, so a new strip can start. The first two vertices always have it.

`func_00154E98` makes the packets for a piece that bends, with up to 24 vertices each, and `func_00155800` those for the others, with up to 36. Each packet repeats the last two vertices of the one before.

## Motions

| Offset | Size | What it is |
|---|---:|---|
| 0x0 | 4 | The name of the format |
| 0x4 | 2 | The number of frames |
| 0x6 | 1 | The number of tracks |
| 0x8 | 12 each | The tracks |

A track changes one number of one bone:

| Offset | Size | What it is |
|---|---:|---|
| 0x0 | 1 | The number of the bone, or -1 for the whole model |
| 0x1 | 4 bits | What it changes: 0 to 2 for the position, 3 to 5 for the angles, 6 to 8 for the size |
| 0x1 | 4 bits | Its kind, in the high half of the byte |
| 0x2 | 2 | The number of points |
| 0x8 | 4 | A float, or where its data starts |

Tracks are in the order of their bones, then of what they change. The last is a mark, 0xFFFFFF7F, which counts as a track.

| Kind | Its data |
|---|---|
| 0 | None: the float in the track is its value in every frame |
| 1 | A curve in bytes. Six floats of 16 bits come first: the lowest value and the size of a unit, for the values, the slopes into the points and the slopes out of them. Then each point has 4 bytes: the frames since the last one, its value and its two slopes |
| 3 | The same, with floats of 32 bits, and 2 bytes for each number of a point. The frame counts from the start |
| 4 | A value for each frame. Two floats come first, the lowest value and the size of a unit, then 2 bytes for each frame |
| 5 | A curve in floats: the frame, the value and the two slopes of each point |

The game's code also takes kinds 2 and 6, which are always 0. The port refuses them.

The motion of a camera has 8 tracks in a fixed order, and no mark: the position in 3, the point it looks at in 3, its roll, and its field of view.
