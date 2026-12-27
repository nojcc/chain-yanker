# File formats

Most of the files in the game's archive are packs of parts. This describes packs, models and motions. [Images](images.md) describes textures and layouts, and [Sound](sound.md) describes music and banks of effects.

The game trusts its files. The functions in `chain-yanker/copy/contents.h` check every offset, size and number before they return anything, and refuse damaged files. The port uses them before the game's code loads a texture. The same goes for the meshes of a room's scenery. So far only [`chain-yanker-files show`](BUILDING.md#listing-and-extracting-the-games-files) reads other models and motions.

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

The port can't read the parts for text, areas, doors or effects yet.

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
| Bones | 4 bytes, each four times the number of a bone, then 4 percentages that add up to 100. Only the last three bones are used, with the first three percentages | |

The vertices of a piece are strips of triangles: each vertex makes one with the two before it. If bit 15 of a position's fourth number is set, that vertex doesn't make a triangle, so a new strip can start. The first two vertices always have it. The other bits say which side of the triangle can be seen: if they're all 0, the first two vertices trade places. The three then go clockwise when the triangle faces the viewer.

In a piece that doesn't bend, a position is in hundredths, and texture coordinates are in parts of 4096, where 4096 is the whole texture.

`func_00154E98` makes the packets for a piece that bends, with up to 24 vertices each, and `func_00155800` those for the others, with up to 36. Each packet repeats the last two vertices of the one before.

### Scenery

The scenery of a room is a pack of its own. It has a pack of textures and the models, which are told apart by their numbers. Every mesh is one part of the scenery, with one bone, which `func_0031D3D0` doesn't use. These are more fields of a mesh's description:

| Offset | Size | What it is |
|---|---:|---|
| 0x10 | 12 | How large it is in each direction, in 3 floats |
| 0x1C | 12 | Its angles around x, y and z |
| 0x28 | 12 | Its place in the room |
| 0x34 | 4 | Flags, listed below |
| 0x3C | 4 bits | The kind of fog: 0 is none, 1 the room's, and 2 to 5 are others that the room's light has |
| 0x3C | 4 bits | In the high half: how it mixes with what is behind it. 0 mixes by its opacity, 1 moves what is behind it away from its own colour, 2 makes that brighter, 4 is drawn as it is and adds what is behind it by its opacity, 5 is added and 6 is taken away |
| 0x3D | 1 | How much darker it gets during some attacks |
| 0x3E, 0x40 | 2 each | How fast its texture moves across and down |
| 0x43 | 1 | Its layer. A room can hide a whole layer |
| 0x44 | 4 | How far away it's still drawn, as a float |
| 0x48 | 2 | How close it starts to fade out |
| 0x4A, 0x4B | 1 each | How fast and how much its colour pulses |
| 0x4C | 12 | How fast it turns, in degrees |

The numbers with 2 bytes are floats with 1 bit for the sign, 5 for the exponent and 10 for the fraction. `F16toF32` reads them.

| Flag | What it does |
|---|---|
| 0x10 | Hides it |
| 0x400, 0x800 | The texture swings down or across, and doesn't go round |
| 0x4000 | It never hides what is behind it |
| 0x10000 | The texture turns |
| 0x20000 | Only pixels with enough opacity are drawn |
| 0x40000 | It's drawn however far away it is |
| 0x80000 | It follows the camera |
| 0x800000 | All pixels with any opacity hide what is behind them |
| 0x80000000 | It's drawn after the parts that don't mix |

Without the flags for opacity, every pixel is drawn, but only those with enough opacity hide what is behind them.

## Lights

The light of a room starts with 4 letters for the format. Then come eight settings. Each has 0x70 bytes with colours and distances, 0x104 bytes with the fog for areas, the number of lights, and 0x70 bytes for each light. The port reads these from a setting:

| Offset | Size | What it is |
|---|---:|---|
| 0x00 | 12 | The light on the scenery: 3 floats for red, green and blue |
| 0x10 | 12 | The light that falls on models with bones from everywhere, in 3 floats too |
| 0x30 | 3 | The colour of the sky |
| 0x34, 0x38, 0x3C | 3 each | The colours of the room's fog, and of two other kinds |
| 0x40 | 8 each | Where each of these starts and where nothing else is left, in 2 floats |
| 0x58, 0x64 | 3 each | The colours of two more kinds of fog |
| 0x5C, 0x68 | 8 each | Their distances |

And these from a light, which only shines on models with bones:

| Offset | Size | What it is |
|---|---:|---|
| 0x00 | 2 | Its kind: 0 shines in one direction, 1 from its place, and 2 always, however far away it is |
| 0x02 | 2 | Its number |
| 0x10 | 16 | Its place, in 4 floats |
| 0x20 | 12 | Its direction |
| 0x30 | 12 | Its colour |
| 0x40 | 12 | 3 floats. For a distance d, its strength is 1 / (the first · d² + the second · d) + the third, up to 1 |
| 0x4C | 8 | Which models it's for: one kind, or all if the second number isn't 0 |
| 0x54 | 4 | The one model that it's for, if its flags say so |
| 0x58 | 4 | Flags: the groups of models that it's for, and whether it flickers, follows the model or turns with the camera |

## Floors and walls

The part of a room's file for its floors and walls is a pack, and the part inside of that starts with this:

| Offset | Size | What it is |
|---|---:|---|
| 0x00 | 4 | Where the layers start. A layer has a name, and its faces can be switched off together |
| 0x04 | 4 | Where the kinds of surface start |
| 0x08 | 4 | Where the corners start: 3 floats each |
| 0x0C | 4 | Where the directions start that faces are turned to: 3 floats each |
| 0x10 | 4 | Where the faces start |
| 0x14 | 4 | Where the cells of the grid start |
| 0x18 | 4 | Where the cells' lists of faces start: 2 bytes for each face's number |
| 0x30, 0x3C | 12 each | The lowest and the highest place of all of this |
| 0x48 | 12 | The size of a cell |
| 0x60 | 2 each | The number of cells along x, y and z |

The cells are in order of x, then y, then z. Each has 8 bytes: the number of its first entry in the lists, or 0xFFFFFFFF if it's empty, and then a byte for each of three kinds of faces with how many there are: walls, floors and ceilings.

A face has 0x14 bytes:

| Offset | Size | What it is |
|---|---:|---|
| 0x00 | 2 each | The numbers of its four corners. A triangle only uses three |
| 0x08 | 2 | The number of its direction |
| 0x0A | 2 | Which corners have the lowest x, the highest x, and the same for y and z: 2 bits each |
| 0x0C | 2 | The number of its kind of surface |
| 0x10 | 4 | Flags: 0x1 for a square, 0x2 for one that's switched off. The game uses 0x4 while it searches |

A kind of surface has 0x10 bytes. The 4 at 0x4 are flags, by which a search can leave some out.

## Places

`etc/debugres/RoomJmpTbl.dat` has the places where the player can start in each room. `cRoomJump_getRecord` finds one by the room and the number of the place:

| Offset | Size | What it is |
|---|---:|---|
| 0x00 | 4 | The number of rooms |
| 0x08 | 4 | Where the records start |
| 0x10 | 4 each | For each room: its number in 2 bytes, how many places it has, and the number of its first record |

A record has 0x30 bytes, and starts with 4 floats: the position in 3, and the angle that the player faces. An angle of more than half a turn in radians is in degrees.

## Motions

| Offset | Size | What it is |
|---|---:|---|
| 0x0 | 4 | The name of the format |
| 0x4 | 2 | The number of frames |
| 0x6 | 1 | The number of tracks |
| 0x7 | 1 | 1 if it repeats |
| 0x8 | 12 each | The tracks |

A track changes one number of one bone:

| Offset | Size | What it is |
|---|---:|---|
| 0x0 | 1 | The number of the bone, or -1 for the whole model |
| 0x1 | 4 bits | What it changes: 0 to 2 for the position, 3 to 5 for the angles, 6 to 8 for the size |
| 0x1 | 4 bits | Its kind, in the high half of the byte |
| 0x2 | 2 | The number of points |
| 0x4 | 1 | On the first track of a thigh: which way the leg bends. 1 to 6 are z, -z, -x, x, y and -y, and 0 is for all other bones |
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

In a model's file, each motion comes before its sequence. That starts with `SEQ`, and says what happens in the motion's frames. It has four lists. Each has an offset and a count, 2 bytes each, from 0x8 on, and a byte from 0x19 on that is 1 if it's used:

| List | An entry |
|---|---|
| Speeds | The first and the last frame, 2 bytes each, and how fast the motion is between them, as a float |
| Sounds | 12 bytes. The port doesn't read them |
| Flags | The first and the last frame, and flags for the object, 2 bytes each, then 2 bytes that aren't used |
| Effects | 12 bytes. The port doesn't read them |

The motion of a camera has 8 tracks in a fixed order, and no mark: the position in 3, the point it looks at in 3, its roll, and its field of view.
