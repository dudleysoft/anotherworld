#include "beebScreen/beebScreen.h"
#include "resource.h"
#include "file.h"
#include "data.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "memlist.inc"

MemEntry *memlist = NULL;
int memEntries = 0;

unsigned char *_vidCurPtr;
unsigned char *_vidBakPtr;
unsigned char *_scriptCurPtr;
unsigned char *_scriptBakPtr;
unsigned char *_memPtrStart;

extern int demo;

int readUint32BE(FILE *f)
{
	unsigned char buf[4];
	fread(buf,1,4,f);
	return (buf[0]<<24) | (buf[1]<<16) | (buf[2]<<8) | buf[3];
}

void Res_LoadMemList(const char *filename)
{
	FILE *f = fopen(filename, "rb");
	if (f == NULL)
	{
		memlist = defaultMemlist;
		memEntries = sizeof(defaultMemlist) / sizeof(MemEntry);
		return;
	}
	fseek(f, 0, SEEK_END);
	unsigned int size = ftell(f);
	fseek(f, 0, SEEK_SET);

	int count = size / 20;

	memlist = (MemEntry *)malloc(sizeof(MemEntry) * count);
	for(int i=0;i<count;++i)
	{
		MemEntry *me = &memlist[i];
		me->status = fgetc(f);
		me->type = fgetc(f);
		me->memptr = 0; readUint32BE(f);
		me->rankNum = fgetc(f);
		me->bankId = fgetc(f);
		me->offset = readUint32BE(f);
		me->packedSize = readUint32BE(f);
		me->unpackedSize = readUint32BE(f);
		// printf("%3d: %d %d %d %d %2d %06x %04x %04x\n",i,me->status,me->type,me->memptr,me->rankNum,me->bankId,me->offset,me->packedSize,me->unpackedSize);
	}
	// printf("Loaded %d entries\n",count);
	memEntries = count;
	fclose(f);
}

void Res_UseAmigaData()
{
	memlist = memListAmiga;
	memEntries = sizeof(memListAmiga) / sizeof(MemEntry);
}

void Res_Init(int cache) 
{
    int i;
    for (i = 0; memlist[i].status != Status_EndOfMemList; i++) 
    {
        memlist[i].status = Status_NotNeeded;
        memlist[i].memptr = NULL;
    }
    if (cache)
    {
        printf("Caching banks\n[             ]\r[");
        for(int i=1;i<14;++i)
        {
            printf(".");
            fflush(stdout);
            char filename[16];
            snprintf(filename,sizeof(filename),"BANK%02X",i);
            File *file = File_Open(filename);
            File_Close(file);
            // TODO: Cache bank i
        }
    }
    _memPtrStart = (unsigned char *)malloc(MEM_BLOCK_SIZE);
	_vidBakPtr = _vidCurPtr = _memPtrStart + MEM_BLOCK_SIZE - 0x800 * 16; //0x800 = 2048, so we have 32KB free for vidBack and vidCur
}

void Res_LoadMarkedAsNeeded()
{
	while (1) {
		
		MemEntry *me = NULL;

		// get resource with max rankNum
		unsigned char maxNum = 0;
		unsigned short i = memEntries;
		MemEntry *it = memlist;
		while (i--) {
			if (it->status == Status_LoadMe && maxNum <= it->rankNum) {
				maxNum = it->rankNum;
				me = it;
			}
			it++;
		}
		
		if (me == NULL) {
			break; // no entry found
		}

	
		// At this point the resource descriptor should be pointed to "me"
		// "That's what she said"

		unsigned char *loadDestination = NULL;
		if (me->type == ResourceType_PolyAnim) {
			loadDestination = _vidCurPtr;
		} else {
			loadDestination = _scriptCurPtr;
			if (me->unpackedSize > _vidBakPtr - _scriptCurPtr) {
				// warning("Resource::load() not enough memory");
				me->status = Status_NotNeeded;
				continue;
			}
		}

		// printf("Loading resource: %d (%d)\n",i,me->bankId);


		if (me->bankId == 0) {
			// warning("Resource::load() ec=0x%X (me->bankId == 0)", 0xF00);
			me->status = Status_NotNeeded;
		} else {
			// debug(DBG_BANK, "Resource::load() bufPos=%X size=%X type=%X pos=%X bankId=%X", loadDestination - _memPtrStart, me->packedSize, me->type, me->bankOffset, me->bankId);
			Res_LoadBank(me, loadDestination);
			if(me->type == ResourceType_PolyAnim) 
            {
				Video_copyPage2(_vidCurPtr);
				me->status = Status_NotNeeded;
			} else {
				me->memptr = loadDestination;
				me->status = Status_Loaded;
				_scriptCurPtr += me->unpackedSize;
			}
		}
	}

}

void Res_invalidateRes() 
{
	MemEntry *me = memlist;
	uint16_t i = sizeof(memlist) / sizeof(MemEntry);
	while (i--) {
		if (me->type <= ResourceType_PolyAnim || me->type > 6) {  // 6 WTF ?!?! ResType goes up to 5 !!
			me->status = Status_NotNeeded;
		}
		++me;
	}
	_scriptCurPtr = _scriptBakPtr;
}

void Res_InvalidateAll()
{
    for(int i=0;memlist[i].status!=Status_EndOfMemList;++i)
    {
        memlist[i].status=Status_NotNeeded;
    }
	_scriptCurPtr = _memPtrStart;
}

int currentPartId = -1;
unsigned char *segPalettes;
unsigned char *segBytecode;
unsigned char *segCinematic;
unsigned char *segVideo2;
unsigned short sizeBytecode;
int requestedNextPart = 0;

void Res_SetupPart(int partId)
{
	if (partId == currentPartId)
		return;

	if (partId < GAME_PART_FIRST || partId > GAME_PART_LAST)
	{
	// 	error("Resource::setupPart() ec=0x%X invalid partId", partId);
	}

	uint16_t memListPartIndex = partId - GAME_PART_FIRST;

	uint8_t paletteIndex = memListParts[memListPartIndex][MEMLIST_PART_PALETTE];
	uint8_t codeIndex    = memListParts[memListPartIndex][MEMLIST_PART_CODE];
	uint8_t videoCinematicIndex  = memListParts[memListPartIndex][MEMLIST_PART_POLY_CINEMATIC];
	uint8_t video2Index  = memListParts[memListPartIndex][MEMLIST_PART_VIDEO2];

	// Mark all resources as located on harddrive.
	Res_InvalidateAll();

	memlist[paletteIndex].status = Status_LoadMe;
	memlist[codeIndex].status = Status_LoadMe;
	memlist[videoCinematicIndex].status = Status_LoadMe;

	// This is probably a cinematic or a non interactive part of the game.
	// Player and enemy polygons are not needed.
	if (video2Index != MEMLIST_PART_NONE) 
		memlist[video2Index].status = Status_LoadMe;
	
	Res_LoadMarkedAsNeeded();

	segPalettes = memlist[paletteIndex].memptr;
	segBytecode     = memlist[codeIndex].memptr;
	sizeBytecode    = memlist[codeIndex].unpackedSize;
	segCinematic   = memlist[videoCinematicIndex].memptr;

	// This is probably a cinematic or a non interactive part of the game.
	// Player and enemy polygons are not needed.
	if (video2Index != MEMLIST_PART_NONE) 
		segVideo2 = memlist[video2Index].memptr;
	

	currentPartId = partId;
	
	// _scriptCurPtr is changed in this->load();
	_scriptBakPtr = _scriptCurPtr;	
	
	requestedNextPart = 0;
}

int Res_requestedNextPart()
{
	return requestedNextPart;
}

void Res_setRequestedNextPart(int partId)
{
	requestedNextPart = partId;
}

int Res_currentPartId()
{
	return currentPartId;
}

unsigned char *Res_segPalettes()
{
	return segPalettes;
}

unsigned char *Res_segVideo2()
{
	return segVideo2;
}

unsigned char *Res_segCinematic()
{
	return segCinematic;
}

unsigned char *Res_segBytecode()
{
	return segBytecode;
}

unsigned short Res_sizeBytecode()
{
	return sizeBytecode;
}

void Res_LoadPartsOrMemoryEntry(int resourceId)
{
	if (resourceId >= memEntries) 
	{
		requestedNextPart = resourceId;
	} 
	else 
	{

		MemEntry *me = &memlist[resourceId];

		if (me->status == Status_NotNeeded) {
			me->status = Status_LoadMe;
			Res_LoadMarkedAsNeeded();
		}
	}
}

unsigned char decompBuffer[256*1024];

void Res_LoadBank(const MemEntry *me, unsigned char *dstBuf)
{
    unsigned short n = me - memlist;
    char filename[16];
    snprintf(filename,sizeof(filename),"BANK%02X",me->bankId);
    

    File *f = File_Open(filename);
    if (f == NULL) 
    {
        printf("Resource::Res_LoadBank() unable to open 'BANK%02X' file\n",me->bankId);
        return;
    }

	// printf("Loading resource %d from bank %d\n",n,me->bankId);

    File_Seek(f, me->offset, SEEK_SET);
    if (me->packedSize != me->unpackedSize)
    {
        unsigned char *buffer = decompBuffer;
        File_Read(f, dstBuf, me->packedSize);
        decompress(dstBuf,dstBuf,me->packedSize);
    }
    else
    {
        File_Read(f, dstBuf, me->packedSize);
    }
    File_Close(f);
}

UnpackContext _unpCtx;
unsigned char *_startBuf;
unsigned char *_iBuf;
unsigned char *_oBuf;

void decompress(unsigned char *src, unsigned char *dst,unsigned int size)
{
    _startBuf = dst;
    _iBuf = src + size - 4;;
    int res = unpack();
	if (!res)
	{
		printf("Decompression failed\n");
		exit(1);
	}
}

unsigned short getCode(unsigned char numChunks);

void decUnk1(uint8_t numChunks, uint8_t addCount) {
	uint16_t count = getCode(numChunks) + addCount + 1;
	// printf("Bank::decUnk1(%d, %d) count=%d", numChunks, addCount, count);
	// debug(DBG_BANK, "Bank::decUnk1(%d, %d) count=%d", numChunks, addCount, count);
	_unpCtx.datasize -= count;
	while (count--) {
		// assert(_oBuf >= _iBuf && _oBuf >= _startBuf);
		*_oBuf = (uint8_t)getCode(8);
		--_oBuf;
	}
}

/*
   Note from fab: This look like run-length encoding.
*/
void decUnk2(uint8_t numChunks) {
	uint16_t i = getCode(numChunks);
	uint16_t count = _unpCtx.size + 1;
	// printf("Bank::decUnk2(%d) i=%d count=%d", numChunks, i, count);
	// debug(DBG_BANK, "Bank::decUnk2(%d) i=%d count=%d", numChunks, i, count);
	_unpCtx.datasize -= count;
	while (count--) {
		// assert(_oBuf >= _iBuf && _oBuf >= _startBuf);
		*_oBuf = *(_oBuf + i);
		--_oBuf;
	}
}

#define READ_BE_UINT32(ptr) (ptr[0] << 24 | ptr[1] << 16 | ptr[2] << 8 | ptr[3])

/*
	Most resource in the banks are compacted.
*/
int unpack() {
	_unpCtx.size = 0;
	_unpCtx.datasize = READ_BE_UINT32(_iBuf); _iBuf -= 4;
	// printf("Unpacking %d bytes\n",_unpCtx.datasize);
	_oBuf = _startBuf + _unpCtx.datasize - 1;
	_unpCtx.crc = READ_BE_UINT32(_iBuf); _iBuf -= 4;
	_unpCtx.chk = READ_BE_UINT32(_iBuf); _iBuf -= 4;
	_unpCtx.crc ^= _unpCtx.chk;
	do {
		if (!nextChunk()) {
			_unpCtx.size = 1;
			if (!nextChunk()) {
				decUnk1(3, 0);
			} else {
				decUnk2(8);
			}
		} else {
			uint16_t c = getCode(2);
			if (c == 3) {
				decUnk1(8, 8);
			} else {
				if (c < 2) {
					_unpCtx.size = c + 2;
					decUnk2(c + 9);
				} else {
					_unpCtx.size = getCode(8);
					decUnk2(12);
				}
			}
		}
	} while (_unpCtx.datasize > 0);
	// printf("Dataleft: %d\n",_unpCtx.datasize);
	// printf("CRC: %08X\n",_unpCtx.crc);
	return (_unpCtx.crc == 0);
}

unsigned short getCode(unsigned char numChunks) {
	unsigned short c = 0;
	while (numChunks--) {
		c <<= 1;
		if (nextChunk()) {
			c |= 1;
		}			
	}
	return c;
}

int nextChunk() {
	int CF = rcr(FALSE);
	if (_unpCtx.chk == 0) {
		// assert(_iBuf >= _startBuf);
		_unpCtx.chk = READ_BE_UINT32(_iBuf); _iBuf -= 4;
		_unpCtx.crc ^= _unpCtx.chk;
		CF = rcr(TRUE);
	}
	return CF;
}

int rcr(int CF) {
	int rCF = (_unpCtx.chk & 1);
	_unpCtx.chk >>= 1;
	if (CF) _unpCtx.chk |= 0x80000000;
	return rCF;
}
