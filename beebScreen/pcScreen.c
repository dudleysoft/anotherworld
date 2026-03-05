// pcScreen.c
// 
#include "beebScreen.h"
#include "../SDL/include/SDL2/SDL.h"
#include "../bbckeycodes.h"

#include <stdlib.h>
#include <string.h>

SDL_Window *sdlWindow;
SDL_Surface *sdlScreen;
SDL_Renderer *sdlRenderer;
SDL_Palette *sdlPalette;

int bsScreenWidth;
int bsScreenHeight;
int bsColours;
int bsScreenBase[2];
int bsMode;
int bsDoubleBuffer;
int bsNula;
int bsRgb2Hdmi;
int bsPiVdu;
int bsMouse;
int bsShowPointer;
int bsMouseX;
int bsMouseY;
int bsMouseB;
int bsMouseColour;
int bsInitialised=FALSE;

unsigned char *bsBuffer;
int bsBufferW;
int bsBufferH;
int bsBufferFormat;
int bsCurrentFrame;
int bsBufferSize;
int bsHostLomem;
unsigned char bsFrameCounter;
unsigned char backBuffer[2][640*256];
unsigned char *piVduBuffer;
void (*bsCallback)(void);

unsigned int psLastTicks;

// Load into UDG memory at &C00, as long as we don't use characters 224-255 we'll be fine
unsigned char *beebCodeBase=(unsigned char*)0xc00;
#define OLD_WRCHV (4)
#define USER1V (7)
#define USER2V (10)
#define VSYNCV (13)
#define TIMERV (16)

void beebScreen_extractRGB444(int v,int *r,int *g,int *b)
{
    *r = v &0x00f;
    *g = (v &0x0f0) >> 4;
    *b = (v & 0xf00) >> 8;
}

void beebScreen_extractRGB555(int v,int *r,int *g,int *b)
{
    *r = (v >> 1) & 0x0f;
    *g = (v >> 6) & 0x0f;
    *b = (v >> 11) & 0x0f;
}

void beebScreen_extractRGB565(int v,int *r,int *g,int *b)
{
    *r = (v >> 1) & 0x0f;
    *g = (v >> 7) & 0x0f;
    *b = (v >> 12) & 0x0f;
}

void beebScreen_extractRGB888(int v,int *r,int *g,int *b)
{
    *r = (v >> 4) & 0x0f;
    *g = (v >> 12) & 0x0f;
    *b = (v >> 20) & 0x0f;
}

void beebScreen_extractBGR444(int v,int *r,int *g,int *b)
{
    *b = v &0x00f;
    *g = (v &0x0f0) >> 4;
    *r = (v & 0xf00) >> 8;
}

void beebScreen_extractBGR555(int v,int *r,int *g,int *b)
{
    *b = (v >> 1) & 0x0f;
    *g = (v >> 6) & 0x0f;
    *r = (v >> 11) & 0x0f;
}

void beebScreen_extractBGR565(int v,int *r,int *g,int *b)
{
    *b = (v >> 1) & 0x0f;
    *g = (v >> 7) & 0x0f;
    *r = (v >> 12) & 0x0f;
}

void beebScreen_extractBGR888(int v,int *r,int *g,int *b)
{
    *b = (v >> 4) & 0x0f;
    *g = (v >> 12) & 0x0f;
    *r = (v >> 20) & 0x0f;
}


#define TRUE (1)
#define FALSE (0)

typedef int BOOL;

unsigned char bsRemap[256];
unsigned char *bsNulaRemap = NULL;

#define GET_R(v) ((v) & 0x000f)
#define GET_G(v) (((v)>> 12) & 0x000f)
#define GET_B(v) (((v)>> 8) & 0x000f)

unsigned char beebScreen_FindPalette(int colour, int *remap,int total)
{
    int sr = GET_R(colour);
    int sg = GET_G(colour);
    int sb = GET_B(colour);

    int dist=10000;
    int idx = -1;

    for(int i = 0; i < total; ++i)
    {
        int rr = GET_R(remap[i]);
        int dr = rr - sr;
        int rg = GET_G(remap[i]);
        int dg = rg - sg;
        int rb = GET_B(remap[i]);
        int db = rb - sb;

        // Weighted distance, 2*red, 3*green, 1*blue
        int newDist = (2 * dr * dr) + (3 * dg * dg) + (1 * db * db);
        
        // If it's the lowest distance
        if (newDist < dist)
        {
            dist = newDist;
            idx = i;
        }
    }

    return idx;
}

void beebScreen_CreateRemapColours(int *source, int *remap, int total, int len)
{
	for(int col = 0; col < len; ++col)
	{

        bsRemap[col]=beebScreen_FindPalette(source[col],remap,total);
	}
}

void beebScreen_SetDefaultNulaRemapColours()
{
    bsNulaRemap = bsRemap;
}

void beebScreen_SetNulaRemapColours(unsigned char *remap)
{
    bsNulaRemap = remap;
}

int beebScreen_MakeNulaPal(int value,int index,void (*extractor)(int v,int *r, int *g, int *b))
{
    int r,g,b;

    extractor(value,&r,&g,&b);
    return ((index & 0x0f) << 4) + r + (g << 12) + (b << 8);
}

void beebScreen_SetNulaPal(int *values,int *output,int count, void (*extractor)(int v,int *r,int *g,int *b))
{
    for(int index = 0;index < count; ++index)
    {
        output[index]=beebScreen_MakeNulaPal(values[index],index,extractor);
    }
}

int bsRemapBeebPalette[30]={
  MAPRGB(0,0,0),MAPRGB(15,0,0),MAPRGB(0,15,0),MAPRGB(15,15,0),MAPRGB(0,0,15),MAPRGB(15,0,15),MAPRGB(0,15,15),MAPRGB(15,15,15),
  MAPRGB(0,0,0),MAPRGB(8,0,0),MAPRGB(0,8,0),MAPRGB(8,8,0),MAPRGB(0,0,8),MAPRGB(8,0,8),MAPRGB(0,8,8),MAPRGB(8,8,8),
  MAPRGB(8,8,8),MAPRGB(15,8,8),MAPRGB(8,15,8),MAPRGB(15,15,8),MAPRGB(8,8,15),MAPRGB(15,8,15),MAPRGB(8,15,15),MAPRGB(15,15,15),
  // R+Y         R+M            G+Y            G+C            B+M            B+C
  MAPRGB(15,8,0),MAPRGB(15,0,8),MAPRGB(8,15,0),MAPRGB(0,15,8),MAPRGB(8,0,15),MAPRGB(0,8,15)
}; // I know the beeb doesn't have half bright, but this is the only way to make this work we dither with black for the half bright

// Remap palette for mode 0 remapping to grey scale values
int bsRemapMode0[16]={0x0000,0x1101,0x2202,0x3303,0x4404,0x5505,0x6606,0x7707,0x8808,0x9909,0xaa0a,0xbb0b,0xcc0c,0xdd0d,0xee0e,0xff0f};

int bsHdmiPal[16];
int bsHdmiCols;

SDL_Color beebDefaultPalette[16]={
    {0,0,0,255},
    {255,0,0,255},
    {0,255,0,255},
    {255,255,0,255},
    {0,0,255,255},
    {255,0,255,255},
    {0,255,255,255},
    {255,255,255,255},
    {0,0,0,255},
    {255,0,0,255},
    {0,255,0,255},
    {255,255,0,255},
    {0,0,255,255},
    {255,0,255,255},
    {0,255,255,255},
    {255,255,255,255}
};

void beebScreen_SendPal(int *pal,int count)
{
    SDL_Color outPal[256];
    if (bsNula || bsRgb2Hdmi || bsPiVdu)
    {
        // TODO - Set the sprite palette
        for(int i=0;i<count;++i)
        {
            Uint8 r,g,b,a;
            
            outPal[i].r=GET_R(pal[i]) << 4;
            outPal[i].g=GET_G(pal[i]) << 4;
            outPal[i].b=GET_B(pal[i]) << 4;
        }
        SDL_SetPaletteColors(sdlPalette,outPal,0,count);
        SDL_SetSurfacePalette(sdlScreen,sdlPalette);
    }
    else
    {
        switch(bsMode)
        {
            // 2 colour modes, we'll map to a greyscale dither pattern
        case 0:
        case 3:
        case 4:
        case 6:
            beebScreen_CreateRemapColours(pal, bsRemapMode0, 16, count);
            break;

            // Mode 2 uses a 2/2 dither pattern with 30 entries
        case 2:
            beebScreen_CreateRemapColours(pal, bsRemapBeebPalette, 30, count);
            break;

            // Other modes are more complex since we cant guarantee which colours will be available on
            // non-NULA builds, we can choose 4 from 8, so we're limited.
        default:
            // TODO - Remap to reduced colour palette - needs work since we need to define the colour palette
            for(int i=0; i < count; ++i)
            {
                bsRemap[i]=i;
            }
            break;
        }
    } 
}

int beebScreen_CreatePalMap(int *pal,int count,unsigned char *map)
{
	int used=count;
	map[0] = 0;
	for(int i = 1; i < count; i++)
	{
		map[i] = i;
		for(int j = 0; j < i; j++)
		{
			if ((pal[j] & 0xff0f) == (pal[i] & 0xff0f))
			{
				map[j] = i;
				j = i;
				used--;
			}
		}
	}
	return used;
}

int lastPalIndices[] = {-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1};

void beebScreen_CreateDynamicPalette(int* inPal,unsigned char *palMap,int colours,int *outPal,int target)
{
	int counts[colours];
	int most[target];

	// clear counts
	memset(counts, 0, colours * sizeof(int));

	// count unique palette colours, note that non-unique palette entries will
	// count all different values, luckily remap will remap them back to the first reference
	unsigned char *p=bsBuffer;
	for(int i = 0; i < bsBufferW * bsBufferH; ++i)
	{
		int col=palMap ? palMap[*p++] : *p++;
		counts[col]++;
	}

	int used[target];
	int allocated[target];

	// Count the most populous colours
	for(int i = 0; i < target; ++i)
	{
		int found = 0;
		int max = counts[0];

		for(int j = 1; j < colours; ++j)
		{
			if (counts[j] > max)
			{
				max = counts[j];
				found = j;
			}
		}
		most[i] = found;
		counts[found] = 0;
		used[i] = FALSE;
		allocated[i] = FALSE;
	}

	// Find palette entries already in use (try to speed up transfer)
	for(int i = 0; i < target; ++i)
	{
		for(int j = 0; j < target; ++j)
		{
			if (lastPalIndices[j] == most[i])
			{
				allocated[i] = TRUE;
				used[j] = TRUE;
				// Update palette (makes pal change work without distrupting the display)
				outPal[j] = (inPal[most[i]] & 0xff0f) | (j<<4);
				j=16;
			}
		}
	}

	// Find space for the remaining colours
	for(int i = 0; i < 16; ++i)
	{
		int j=0;
		if (!allocated[i])
		{
			// Find the first unused slot
			while((j < 16) && used[j]) j++;

			// Place the palette
			outPal[j] = (inPal[most[i]] & 0xff0f) | (j<<4);
			lastPalIndices[j] = most[i];
			used[j] = TRUE;
		}
	}

	beebScreen_CreateRemapColours(inPal,outPal,target,colours);
}

void beebScreen_CreateDynamicPaletteMatch(int* inPal,unsigned char *palMap,int colours,int *outPal,int target)
{
	int counts[colours];
	int most[target];

	// clear counts
	memset(counts, 0, colours * sizeof(int));

	// count unique palette colours, note that non-unique palette entries will
	// count all different values, luckily remap will remap them back to the first reference
	unsigned char *p=bsBuffer;
	for(int i = 0; i < bsBufferW * bsBufferH; ++i)
	{
		int col=palMap ? palMap[*p++] : *p++;
		counts[col]++;
	}

	int used[target];
	int allocated[target];

	// Count the most populous colours
	for(int i = 0; i < target; ++i)
	{
		int found = 0;
		int max = counts[0];

		for(int j = 1; j < colours; ++j)
		{
			if (counts[j] > max)
			{
				max = counts[j];
				found = j;
			}
		}
		most[i] = found;
		counts[found] = 0;
		used[i] = FALSE;
		allocated[i] = FALSE;
	}

	// Find palette entries already in use (try to speed up transfer)
	for(int i = 0; i < target; ++i)
	{
        for(int j = 0; j < target; ++j)
        {
            // Use the previous palette to check for the previous colour
            if ((outPal[j] &0xff0f) == (inPal[most[i]] &0xff0f))
            {
                allocated[i] = TRUE;
                used[j] = TRUE;
                // Update palette (makes pal change work without distrupting the display)
                outPal[j] = (inPal[most[i]] & 0xff0f) | (j<<4);
                j=16;
            }
        }
	}

	// Find space for the remaining colours
	for(int i = 0; i < 16; ++i)
	{
		int j=0;
		if (!allocated[i])
		{
			// Find the first unused slot
			while((j < 16) && used[j]) j++;

			// Place the palette
			outPal[j] = (inPal[most[i]] & 0xff0f) | (j<<4);
			lastPalIndices[j] = most[i];
			used[j] = TRUE;
		}
	}

	beebScreen_CreateRemapColours(inPal,outPal,target,colours);
}


void beebScreen_SetMode(int mode)
{
    bsMode = mode;

    int bufferSize;

    switch(mode)
    {
    case 0:
        bsScreenWidth=640;
        bsScreenHeight=256;
        bsColours=2;
        bsScreenBase[0]=bsScreenBase[1]=0x3000;
        bufferSize=640*256;
        break;
    case 1:
        bsScreenWidth=320;
        bsScreenHeight=256;
        bsColours=4;
        bsScreenBase[0]=bsScreenBase[1]=0x3000;
        bufferSize=320*256;
        break;
    case 2:
        bsScreenWidth=160;
        bsScreenHeight=256;
        bsColours=16;
        bsScreenBase[0]=bsScreenBase[1]=0x3000;
        bufferSize=160*256;
        break;
    case 3:
        bsScreenWidth=640;
        bsScreenHeight=200;
        bsColours=2;
        bsScreenBase[0]=bsScreenBase[1]=0x4000;
        bufferSize=640*200;
        break;
    case 4:
        bsScreenWidth=320;
        bsScreenHeight=256;
        bsColours=2;
        bsScreenBase[0]=0x5800;
        bsScreenBase[1]=0x3000;
        bufferSize=320*256;
        break;
    case 5:
        bsScreenWidth=160;
        bsScreenHeight=256;
        bsColours=4;
        bsScreenBase[0]=0x5800;
        bsScreenBase[1]=0x3000;
        bufferSize=160*256;
        break;
    case 6:
        bsScreenWidth=320;
        bsScreenHeight=200;
        bsColours=2;
        bsScreenBase[0]=0x6000;
        bsScreenBase[1]=0x4000;
        bufferSize=320*200;
        break;
    case 9:
        bsScreenWidth=320;
        bsScreenHeight=256;
        bsColours=16;
        bsScreenBase[0]=bsScreenBase[1]=(int)piVduBuffer;
        bufferSize = 320*256;
        break;
    case 13:
        bsScreenWidth=320;
        bsScreenHeight=256;
        bsColours=256;
        bsScreenBase[0]=bsScreenBase[1]=(int)piVduBuffer;
        bufferSize = 320*256;
        break;
    }

    bsBuffer = NULL;

    if (!bsPiVdu)
    {
        memset(backBuffer[0],0,bufferSize);
    }

    bsBufferSize = bufferSize;
}

void beebScreen_Init(int mode, int flags)
{
    unsigned char *beebCheck[256];

    bsNula = flags & BS_INIT_NULA;
    bsRgb2Hdmi = flags & BS_INIT_RGB2HDMI;
    bsPiVdu = flags & BS_INIT_PIVDU;
    bsDoubleBuffer = flags & BS_INIT_DOUBLE_BUFFER;
    bsMouse = flags & BS_INIT_MOUSE;

    SDL_Init(SDL_INIT_VIDEO);

    SDL_DisplayMode sdlMode;
    SDL_GetDesktopDisplayMode(0, &sdlMode);
    SDL_ShowCursor(SDL_DISABLE);

    int w = 640;
    int h = 512;

    if (sdlMode.h > 1024)
    {
        w = 1280;
        h = 1024;
    }
    sdlWindow = SDL_CreateWindow("pcScreen", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,w,h, SDL_WINDOW_SHOWN);
    sdlRenderer = SDL_CreateRenderer(sdlWindow, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);

    SDL_RenderSetLogicalSize(sdlRenderer,1280,1024);

    bsShowPointer = 0;
    bsCurrentFrame = 0;
    bsFrameCounter = 0;
    bsCallback = NULL;
    bsHostLomem = (flags & BS_INIT_ADFS ? 0x1600 : 0x1100);
    bsMouseColour = bsNula ? 15 : 7;

    sdlPalette = SDL_AllocPalette(256);

    // Use same routine we've made external
    beebScreen_SetMode(mode);

    if (!bsNula && !bsRgb2Hdmi)
    {
        SDL_SetPaletteColors(sdlPalette,beebDefaultPalette,0,16);
    }

    bsInitialised=TRUE;

    psLastTicks = SDL_GetTicks();
}

void beebScreen_InjectCode(unsigned char *code, int length,int dest)
{
    // memcpytoio_slow((void*)dest,code,length);
}

void beebScreen_SetUserVector(int vector,int addr)
{

}

void beebScreen_SetGeometry(int w,int h,int setCrtc)
{
    bsScreenWidth = w;
    bsScreenHeight = h; 
    if (sdlScreen)
    {
        SDL_FreeSurface(sdlScreen);
    }
    sdlScreen = SDL_CreateRGBSurface(0,w,h,8,0,0,0,0); 
    SDL_SetSurfacePalette(sdlScreen,sdlPalette);
}

void beebScreen_SetScreenBase(int address,int secondBuffer)
{

}

int getScreenSize();

int beebScreen_CalcScreenBase(int secondBuffer)
{
    int size = getScreenSize();
    int base = 0x8000 - (size * (secondBuffer ? 2: 1));

    if (base < bsHostLomem)
    {
        base = 0x8000 - size;
    }
    return base;
}

void beebScreen_UseDefaultScreenBases()
{
    beebScreen_SetScreenBase(beebScreen_CalcScreenBase(0),0);
    if (bsDoubleBuffer)
    {
        beebScreen_SetScreenBase(beebScreen_CalcScreenBase(1),1);
    }
}

void beebScreen_ClearScreens(int screenMemory)
{
    memset((void*)backBuffer[0],0,bsBufferSize);
    // Reset last palette indices
    memset(lastPalIndices,-1,sizeof(lastPalIndices));
}

void beebScreen_SetBuffer(unsigned char *buffer, int format,int w,int h)
{
    bsBuffer = buffer;
    bsBufferFormat = format;
    bsBufferW = w;
    bsBufferH = h;
}

void beebScreen_FlipCallback(void (*callback)(void))
{
    bsCallback = callback;
}

unsigned char beebBuffer[640*256];

unsigned char dither2[16][4]={
    {0x00,0x00,0x00,0x00},  // 0  - &0000
    {0x11,0x00,0x00,0x00},  // 1  - &1101
    {0x11,0x00,0x44,0x00},  // 2  - &2202
    {0x11,0x00,0x44,0x88},  // 3  - &3303
    {0x11,0x22,0x44,0x88},  // 4  - &4404
    {0x55,0x22,0x44,0x88},  // 5  - &5505
    {0x55,0x22,0x55,0x88},  // 6  - &6606
    {0x55,0x22,0x55,0xaa},  // 7  - &7707
    {0x55,0xaa,0x55,0xaa},  // 8  - &8808
    {0x77,0xaa,0x55,0xaa},  // 9  - &9909
    {0x77,0xaa,0x77,0xaa},  // 10 - &aa0a
    {0x77,0xaa,0x77,0xee},  // 11 - &bb0b
    {0x77,0xee,0x77,0xee},  // 12 - &cc0c
    {0xff,0xee,0x77,0xee},  // 13 - &dd0d
    {0xff,0xee,0xff,0xff},  // 14 - &ee0e
    {0xff,0xff,0xff,0xff},  // 15 - &ff0f
};

void convert2Dither(unsigned char *map)
{
	unsigned char *src;
	unsigned char *dest;
	int x;
    int yPos=0;

    int w = bsScreenWidth;
    int charW = bsScreenWidth >> 3;
    int Xstep = (bsBufferW << 8) / bsScreenWidth;
    int Ystep = (bsBufferH << 8) / bsScreenHeight;
    int line = 0;

	do
	{
        int y = yPos>>8;
    	src = &bsBuffer[y * bsBufferW];
        int xPos = 0;
        int addr = (line * bsScreenWidth);

    	dest = &beebBuffer[addr];
		for(x=0; x< charW; x++)
		{
            int value = 0;
            for(int x2=0;x2<8;++x2)
            {
                int pix = map ? map[src[xPos>>8]] : src[xPos>>8];
                xPos+=Xstep;
                *dest++ = (dither2[pix & 15][line&3] & (1<<(7-x2))) ? 7 : 0;
            }

		}
		yPos+=Ystep;
        line++;
	} while (line < bsScreenHeight);
}

const unsigned char mode1Mask[] = {
    0x00,
    0x01,
    0x10,
    0x11
};

const unsigned char mode1Dither1[] = {
    0x00,
    0x01,
    0x00,
    0x01
};

const unsigned char mode1Dither2[] = {
    0x01,
    0x00,
    0x01,
    0x00
};

void convert4Col(unsigned char *map)
{
	unsigned char *src;
	unsigned char *dest;
	int x;
    int yPos=0;

    int w = bsScreenWidth * 2;
    int charW = bsScreenWidth >> 2;
    int Xstep = (bsBufferW << 8) / bsScreenWidth;
    int Ystep = (bsBufferH << 8) / bsScreenHeight;
    int line = 0;

	do
	{
        int y = yPos>>8;
    	src = &bsBuffer[y * bsBufferW];
        int xPos = 0;
        int addr = (line * bsScreenWidth);
        //printf("addr: %04x\n",addr);
    	dest = &beebBuffer[addr];
		for(x=0; x< charW; x++)
		{
			int pix1 = map ? map[src[xPos>>8]] : src[xPos>>8];
            *dest++=pix1;
			xPos+=Xstep;
			int pix2 = map ? map[src[xPos>>8]] : src[xPos>>8];
            *dest++=pix2;
			xPos+=Xstep;
			int pix3 = map ? map[src[xPos>>8]] : src[xPos>>8];
            *dest++=pix3;
			xPos+=Xstep;
			int pix4 = map ? map[src[xPos>>8]] : src[xPos>>8];
            *dest++=pix4;
			xPos+=Xstep;
		}
		yPos+=Ystep;
        line++;

	} while (line < bsScreenHeight);
}

void convert4Dither(unsigned char *map)
{
    unsigned char *src;
	unsigned char *dest;
	int x;
    int yPos=0;

    int w = bsScreenWidth * 2;
    int charW = bsScreenWidth >> 2;
    int Xstep = (bsBufferW << 8) / bsScreenWidth;
    int Ystep = (bsBufferH << 8) / bsScreenHeight;
    int line = 0;

	do
	{
        int y = yPos>>8;
    	src = &bsBuffer[y * bsBufferW];
        int xPos = 0;
        int addr = (line * bsScreenWidth);
        //printf("addr: %04x\n",addr);
    	dest = &beebBuffer[addr];
		for(x=0; x< charW; x++)
		{
			int pix1 = map ? map[src[xPos>>8]] : src[xPos>>8];
            *dest++=mode1Dither2[pix1];
			xPos+=Xstep;
			int pix2 = map ? map[src[xPos>>8]] : src[xPos>>8];
            *dest++=mode1Dither1[pix2];
			xPos+=Xstep;
			int pix3 = map ? map[src[xPos>>8]] : src[xPos>>8];
            *dest++=mode1Dither2[pix3];
			xPos+=Xstep;
			int pix4 = map ? map[src[xPos>>8]] : src[xPos>>8];
            *dest++=mode1Dither1[pix4];
			xPos+=Xstep;
		}
		yPos+=Ystep;
        line++;

	} while (line < bsScreenHeight);
}

const unsigned char mode2Mask[] = {
	0x00,
	0x01,
	0x04,
	0x05,

	0x10,
	0x11,
	0x14,
	0x15,

	0x40,
	0x41,
	0x44,
	0x45,
	0x50,
	0x51,
	0x54,
	0x55
};

const unsigned char mode2Dither[2][30] = {
    {
        0x00,
        0x01,
        0x02,
        0x03,
        0x04,
        0x05,
        0x06,
        0x07,

        0x00,
        0x01,
        0x02,
        0x03,
        0x04,
        0x05,
        0x06,
        0x07,

        0x07,
        0x07,
        0x07,
        0x07, 
        0x07,
        0x07,
        0x07,
        0x07,

        0x01,
        0x01,
        0x02,
        0x02,
        0x04,
        0x04
    },
    {
        0x00,
        0x01,
        0x02,
        0x03,
        0x04,
        0x05,
        0x06,
        0x07,

        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,

        0x00,
        0x01,
        0x02,
        0x03,
        0x04,
        0x05,
        0x06,
        0x07,
    
        0x03,
        0x05,
        0x03,
        0x06,
        0x05,
        0x06
    }
};

void convert16Col(unsigned char *map)
{
	unsigned char *src;
	unsigned char *dest;
	int x;
    int yPos=0;

    int w = bsScreenWidth * 4;
    int charW = bsScreenWidth >> 1;
    int Xstep = (bsBufferW << 8) / bsScreenWidth;
    int Ystep = (bsBufferH << 8) / bsScreenHeight;
    int line = 0;

	do
	{
        int y = yPos>>8;
    	src = &bsBuffer[y * bsBufferW];
        int xPos = 0;
        int addr = (line * bsScreenWidth);
        //printf("addr: %04x\n",addr);
    	dest = &beebBuffer[addr];
		for(x=0; x< charW; x++)
		{
			int pix1 = map ? map[src[xPos>>8]] : src[xPos>>8];
            *dest++=pix1;
			xPos+=Xstep;
			int pix2 = map ? map[src[xPos>>8]] : src[xPos>>8];
            *dest++=pix2;
			xPos+=Xstep;
		}
		yPos+=Ystep;
        line++;
	} 
    while (line < bsScreenHeight);
}

void convert16Dither(unsigned char *map)
{
	unsigned char *src;
	unsigned char *dest;
	int x;
    int yPos=0;


    int w = bsScreenWidth * 4;
    int charW = bsScreenWidth >> 1;
    int Xstep = (bsBufferW << 8) / bsScreenWidth;
    int Ystep = (bsBufferH << 8) / bsScreenHeight;
    int line = 0;

	do
	{
        int y = yPos>>8;
    	src = &bsBuffer[y * bsBufferW];
        int xPos = 0;
        int addr = (line * bsScreenWidth);
        //printf("addr: %04x\n",addr);
    	dest = &beebBuffer[addr];
		for(x=0; x< charW; x++)
		{
			int pix1 = map ? map[src[xPos>>8]] : src[xPos>>8];
            *dest++=mode2Dither[1-(line&1)][pix1];
			xPos+=Xstep;
			int pix2 = map ? map[src[xPos>>8]] : src[xPos>>8];
			xPos+=Xstep;
            *dest++=mode2Dither[line&1][pix2];
		}
		yPos+=Ystep;
        line++;

	} while (line < bsScreenHeight);
}

int getScreenSize()
{
    bsScreenWidth * bsScreenHeight;
}

void setBeebPixel0(unsigned char *buffer, int x,int y, int c)
{
    buffer[(y*bsScreenWidth) + x] = c & 1;
}

void setBeebPixel1(unsigned char *buffer, int x,int y,int c)
{
    buffer[(y*bsScreenWidth) + x] = c & 3;
}

void setBeebPixel2(unsigned char *buffer, int x,int y,int c)
{
    buffer[(y*bsScreenWidth) + x] = c & 15;
}

unsigned char ptrData[] = {
    1,1,0,0,0,0,0,0,
    1,2,1,0,0,0,0,0,
    1,2,2,1,0,0,0,0,
    1,2,2,2,1,0,0,0,
    1,2,2,2,2,1,0,0,
    1,2,2,2,1,0,0,0,
    1,2,1,2,1,0,0,0,
    1,1,0,1,2,1,0,0,
    0,0,0,1,2,1,0,0,
    0,0,0,0,1,2,1,0,
    0,0,0,0,1,2,1,0,
    0,0,0,0,0,1,0,0
};

void addMouseCursor(unsigned char *beebBuffer)
{
    int Xstep = 1;
    int Ystep = 1;
    int mx = (bsMouseX * bsScreenWidth / 1280);
    int my = bsScreenHeight - (bsMouseY * bsScreenHeight / 1024);
    void (*ptrFunc)(unsigned char *,int,int,int);
    int ptrColour[]={0,bsMouseColour,0};//{0, bsNula ? 15 : 7, 0};
    switch(bsMode)
    {
    case 0:
    case 3:
    case 4:
    case 6:
        ptrFunc = setBeebPixel0;
        break;

    case 1:
    case 5:
        ptrFunc = setBeebPixel1;
        break;

    case 2:
        ptrFunc = setBeebPixel2;
        break;
    }

    for(int y = my; y< bsScreenHeight & y < my+12; ++y)
    {
        unsigned char *ptr=&ptrData[(y-my)*8];

        for(int x = mx; x < bsScreenWidth & x < mx+8; ++x)
        {
            int c=*ptr++;
            if (c)
            {
                ptrFunc(beebBuffer,x,y,ptrColour[c]);
            }
        }
    }
}

#define ADD_BUFFER(value) *p=value; p+=8;

void addHdmiPal(unsigned char *beebBuffer)
{
    char *p=beebBuffer;
    ADD_BUFFER('H');
    ADD_BUFFER('D');
    ADD_BUFFER('M');
    ADD_BUFFER('I');
    ADD_BUFFER(2*bsHdmiCols);
    for(int i=0;i<bsHdmiCols;++i)
    {
        ADD_BUFFER(bsHdmiPal[i]&0xff);
        ADD_BUFFER(bsHdmiPal[i]>>8);
    }
}

void beebScreen_CompressAndCopy(unsigned char *new,unsigned char *old)
{
  SDL_LockSurface(sdlScreen);
  memcpy(sdlScreen->pixels,new,bsScreenWidth*bsScreenHeight);
  SDL_UnlockSurface(sdlScreen);
}

void updateMouse()
{
    int x,y,w,h;
    SDL_GetWindowSize(sdlWindow,&w,&h);
    SDL_GetMouseState(&x,&y);
    bsMouseX = x * 1280 / w;
    bsMouseY = 1023 - (y * 1024 / h);

}

void addPiCursor(unsigned char *buffer)
{
    int Xstep = 1;
    int Ystep = 1;
    int mx = (bsMouseX * bsScreenWidth / 1280);
    int my = bsScreenHeight - (bsMouseY * bsScreenHeight / 1024);

    int ptrColour[]={0,bsMouseColour,0};//{0, bsNula ? 15 : 7, 0};

    for(int y = my; y< bsScreenHeight & y < my+12; ++y)
    {
        unsigned char *ptr=&ptrData[(y-my)*8];

        for(int x = mx; x < bsScreenWidth & x < mx+8; ++x)
        {
            int c=*ptr++;
            if (c)
            {
                buffer[y*bsScreenWidth + x]=ptrColour[c];
            }
        }
    }    
}

int getPixelWidth(int mode)
{
    switch(mode)
    {
        case 0:
        case 3:
            return 2;
        case 1:
        case 4:
        case 6:
            return 4;
        case 2:
        case 5:
            return 8;
    }
    return 1;
}

void beebScreen_Flip()
{  
    if (bsPiVdu)
    {
        if (bsCallback)
        {
            bsCallback();
        }
        else
        {
            // If we've not got a callback then wait for the next VSync
            beebScreen_VSync();
        }
        static unsigned char c=0;
        // Copy to frame buffer
        // memset(piVduBuffer, c++, bsScreenWidth * bsScreenHeight);
        memcpy(piVduBuffer, bsBuffer, bsBufferSize);

        if (bsShowPointer)
        {
            addPiCursor(piVduBuffer);
        }
    }
    else
    {
        // TODO - Add flip screen code
        switch(bsMode)
        {
            case 0:
            case 4:
            case 3:
            case 6:
                // Only really makes sense to dither in mode 0,3,4 or 6
                convert2Dither(bsRemap);
                break;

            case 1:
            case 5:
                if (bsNula || bsRgb2Hdmi)
                    convert4Col(bsNulaRemap);
                else
                    convert4Dither(bsRemap);
                break;

            case 2:
                if (bsNula || bsRgb2Hdmi)
                    convert16Col(bsNulaRemap);
                else
                    convert16Dither(bsRemap);
                break;
        }
        if (bsMouse)
        {
            updateMouse();
            if (bsShowPointer)
            {
                addMouseCursor(beebBuffer);
            }
        }
        // if (bsRgb2Hdmi && bsMode == 2)
        // {
        //     addHdmiPal(beebBuffer);
        // }   
        beebScreen_CompressAndCopy(beebBuffer,backBuffer[bsCurrentFrame]);
        memcpy(backBuffer[bsCurrentFrame],beebBuffer,bsBufferSize);

        SDL_SetRenderDrawColor(sdlRenderer,0,0,0,255);
        SDL_RenderClear(sdlRenderer);
        SDL_Texture *texture = SDL_CreateTextureFromSurface(sdlRenderer,sdlScreen);
        int pixelWidth=getPixelWidth(bsMode);
        SDL_Rect dest = {
            640-(bsScreenWidth*pixelWidth)/2,
            512-(bsScreenHeight*4)/2,
            bsScreenWidth*pixelWidth,
            bsScreenHeight*4
        };
        SDL_RenderCopy(sdlRenderer,texture,NULL,&dest);

        SDL_RenderPresent(sdlRenderer);

        if (bsCallback)
        {
            bsCallback();
        }
        else
        {
            // If we've not got a callback then wait for the next VSync
            beebScreen_VSync();
        }
        psLastTicks = SDL_GetTicks();
        bsFrameCounter = (psLastTicks / 20);
    }

    // Swap buffers if we're double buffering
}

struct KeyMap
{
    int key;
    int beebKey;
};

struct KeyMap bbcKeyMap[]={
    {SDLK_SPACE,BBC_SPACE},
    {SDLK_LSHIFT,BBC_SHIFT},
    {SDLK_RSHIFT,BBC_SHIFT},
    {SDLK_LCTRL,BBC_CTRL},
    {SDLK_RCTRL,BBC_CTRL},
    {SDLK_LALT,BBC_SHFTLK},
    {SDLK_RALT,BBC_SHFTLK},
    {SDLK_RETURN,BBC_RETURN},
    {SDLK_ESCAPE,BBC_ESC},
    {SDLK_TAB,BBC_TAB},
    {SDLK_BACKSPACE,BBC_DELETE},
    {SDLK_PAGEDOWN,BBC_COPY},
    {SDLK_UP,BBC_CURU},
    {SDLK_DOWN,BBC_CURD},
    {SDLK_LEFT,BBC_CURL},
    {SDLK_RIGHT,BBC_CURR},
    {SDLK_F1,BBC_f1},
    {SDLK_F2,BBC_f2},
    {SDLK_F3,BBC_f3},
    {SDLK_F4,BBC_f4},
    {SDLK_F5,BBC_f5},
    {SDLK_F6,BBC_f6},
    {SDLK_F7,BBC_f7},
    {SDLK_F8,BBC_f8},
    {SDLK_F9,BBC_f9},
    {SDLK_F10,BBC_f0},
    {SDLK_1,BBC_1},
    {SDLK_2,BBC_2},
    {SDLK_3,BBC_3},
    {SDLK_4,BBC_4},
    {SDLK_5,BBC_5},
    {SDLK_6,BBC_6},
    {SDLK_7,BBC_7},
    {SDLK_8,BBC_8},
    {SDLK_9,BBC_9},
    {SDLK_0,BBC_0},
    {SDLK_a,BBC_a},
    {SDLK_b,BBC_b},
    {SDLK_c,BBC_c},
    {SDLK_d,BBC_d},
    {SDLK_e,BBC_e},
    {SDLK_f,BBC_f},
    {SDLK_g,BBC_g},
    {SDLK_h,BBC_h},
    {SDLK_i,BBC_i},
    {SDLK_j,BBC_j},
    {SDLK_k,BBC_k},
    {SDLK_l,BBC_l},
    {SDLK_m,BBC_m},
    {SDLK_n,BBC_n},
    {SDLK_o,BBC_o},
    {SDLK_p,BBC_p},
    {SDLK_q,BBC_q},
    {SDLK_r,BBC_r},
    {SDLK_s,BBC_s},
    {SDLK_t,BBC_t},
    {SDLK_u,BBC_u},
    {SDLK_v,BBC_v},
    {SDLK_w,BBC_w},
    {SDLK_x,BBC_x},
    {SDLK_y,BBC_y},
    {SDLK_z,BBC_z},
    {SDLK_COMMA,BBC_LESS},
    {SDLK_PERIOD,BBC_GREATER},
    {SDLK_SLASH,BBC_SLASH},
    {SDLK_SEMICOLON,BBC_SEMICOLON},
    {SDLK_QUOTE,BBC_COLON},
    {SDLK_LEFTBRACKET,BBC_OPENBRACE},
    {SDLK_RIGHTBRACKET,BBC_CLOSEBRACE},
    {SDLK_MINUS,BBC_MINUS},
    {SDLK_CARET,BBC_HAT},
    {SDLK_BACKSLASH,BBC_BACKSLASH},
    {SDLK_UNDERSCORE,BBC_UNDERSCORE},
};

int lastKeyPressed = 0;
BOOL bbcKeys[256];

void handleKeyDown(int key)
{
    for(int i=0;i<72;++i)
    {
        if (key==bbcKeyMap[i].key)
        {
            bbcKeys[bbcKeyMap[i].beebKey]=TRUE;
            lastKeyPressed=bbcKeyMap[i].beebKey;
        }
    }
}

void handleKeyUp(int key)
{
    for(int i=0;i<72;++i)
    {
        if (key==bbcKeyMap[i].key)
        {
            bbcKeys[bbcKeyMap[i].beebKey]=FALSE;
        }
    }
}

void beebScreen_VSync()
{
    SDL_Event event;

    while(SDL_PollEvent(&event))
    {
        switch(event.type)
        {
        case SDL_QUIT:
            exit(0);
            break;
        case SDL_KEYDOWN:
            handleKeyDown(event.key.keysym.sym);
            break;
        case SDL_KEYUP:
            handleKeyUp(event.key.keysym.sym);
            break;
        }
    }
    SDL_Delay(20);
}

void beebScreen_Quit()
{
    SDL_Quit();
}

void beebScreen_GetMouse(int *mx,int *my,int *mb)
{
    if (bsMouse)
    {
        *mx = bsMouseX;
        *my = bsMouseY;
        *mb = bsMouseB;
    }
    else
    {
        // Mouse coordinate space in 0-1280x0-1024 same as the beeb's graphics coordinate system
        *mx = 640;
        *my = 512;
        *mb = 0;
    }
}

void beebScreen_ShowPointer(int show)
{
    bsShowPointer = show;
}

unsigned char beebScreen_GetFrameCounter()
{
    return bsFrameCounter;
}

int beebScreen_ScanKey(int key)
{
    return bbcKeys[key];
}

int beebScreen_WaitForKey()
{
    if (!bsInitialised)
    {
        return 0;
    }
    lastKeyPressed = 0;

    while(lastKeyPressed == 0)
    {
        beebScreen_VSync();
    }

    return lastKeyPressed;
}

void beebScreen_SetMouseColour(int colour)
{
    bsMouseColour = colour;
}