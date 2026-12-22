#ifndef APP_BLOCK_H
#define APP_BLOCK_H

#include "core/types.h"

#define BLOCK_FACE_COUNT 6

typedef enum FaceTypeId
{
#define FACE(id, name) FACE_TYPE_ ## id,
#include "face_types.def"
#undef FACE
    FACE_TYPE_COUNT
} FaceTypeId;

typedef u8 FaceType;
typedef char FaceTypeCapacityCheck[FACE_TYPE_COUNT <= 256 ? 1 : -1];

typedef enum BlockTypeId
{
#define BLOCK(id, name, face) BLOCK_TYPE_ ## id,
#define BLOCK_FACES(id, name, east, west, north, south, up, down) BLOCK_TYPE_ ## id,
#include "block_types.def"
#undef BLOCK
#undef BLOCK_FACES
    BLOCK_TYPE_COUNT
} BlockTypeId;

typedef u8 BlockType;
typedef char BlockTypeCapacityCheck[BLOCK_TYPE_COUNT <= 256 ? 1 : -1];

extern const char *const FACE_TYPE_NAME[FACE_TYPE_COUNT];

extern const char *const BLOCK_TYPE_NAME[BLOCK_TYPE_COUNT];

extern const FaceType BLOCK_FACE_TYPE[BLOCK_TYPE_COUNT][BLOCK_FACE_COUNT];

#define SERVER_BLOCK_COUNT 7

typedef enum ComponentType
{
    COMPONENT_TYPE_1,
    COMPONENT_TYPE_2,
    COMPONENT_TYPE_3,
    COMPONENT_TYPE_4,
    COMPONENT_TYPE_5,
    COMPONENT_TYPE_6,
    COMPONENT_TYPE_7,
    COMPONENT_TYPE_8,
    COMPONENT_TYPE_COUNT
} ComponentType;

typedef struct ComponentRecord
{
    const char *name;
    s32 value;
} ComponentRecord;

extern const ComponentRecord COMPONENT_RECORD[COMPONENT_TYPE_COUNT];

typedef struct ServerBlockRecord
{
    s32 gather_cost;
    s32 component_count[COMPONENT_TYPE_COUNT];
} ServerBlockRecord;

extern const ServerBlockRecord SERVER_BLOCK_RECORD[SERVER_BLOCK_COUNT];

s32 block_get_gather_cost(BlockType block_type);

s32 block_get_gather_work(BlockType block_type,
                          s32 floor_number);

s32 block_get_component_count(BlockType block_type,
                              ComponentType component_type);

s32 block_get_value(BlockType block_type);

typedef enum StationType
{
    STATION_TYPE_STORAGE,
    STATION_TYPE_SALVAGE,
    STATION_TYPE_FOOD,
    STATION_TYPE_WATER,
    STATION_TYPE_METALCRAFTING,
    STATION_TYPE_COUNT
} StationType;

typedef struct StationRecord
{
    const char *name;
    BlockType block_type;
} StationRecord;

extern const StationRecord STATION_RECORD[STATION_TYPE_COUNT];

#endif
