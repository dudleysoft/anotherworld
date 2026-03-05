#ifndef _RESOURCE_H
#define _RESOURCE_H

typedef enum Status {
    Status_NotNeeded = 0,
    Status_Loaded = 1,
    Status_LoadMe = 2,
    Status_EndOfMemList = 255
} Status;

typedef enum ResourceType {
    ResourceType_Sound = 0,
    ResourceType_Music = 1,
    ResourceType_PolyAnim = 2,
    ResourceType_Palette = 3,
    ResourceType_Bytecode = 4,
    ResourceType_PolyCinematic = 5
} ResourceType;

typedef struct MemEntry {
    Status status;
    ResourceType type;
    int rankNum;
    int bankId;
    unsigned char *memptr;
    int offset;
    int packedSize;
    int unpackedSize;
} MemEntry;

typedef struct UnpackContext {
	uint16_t size;
	uint32_t crc;
	uint32_t chk;
	int32_t datasize;
} UnpackContext;

void Res_LoadMemList(const char *filename);
void Res_Init(int cache);
void Res_LoadMarkedAsNeeded();
void Res_InvalidateAll();
void Res_SetupPart(int partId);
void Res_LoadPartsOrMemoryEntry(int resourceId);
int Res_requestNextPart();
int Res_currentPartId();
unsigned char *Res_segPalettes();
unsigned char *Res_segVideo2();
unsigned char *Res_segCinematic();
unsigned char *Res_segBytecode();
unsigned short Res_sizeBytecode();
void Res_setRequestedNextPart(int partId);
void Res_invalidateRes();
void Res_UseAmigaData();

#define MEM_BLOCK_SIZE (600 * 1024)

#endif