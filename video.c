#include "beebScreen/beebScreen.h"
#include "video.h"
#include "data.h"
#include "vm.h"
#include <string.h>

#define MAX_POINTS 50

unsigned char vidBuffer[64000 * 4];

VmPtr _pData;

unsigned char *_pages[4];

unsigned char *_curPagePtr1;
unsigned char *_curPagePtr2;
unsigned char *_curPagePtr3;

unsigned short _interpTable[0x400];

int polygon_bbh;
int polygon_bbw;
int polygon_numPoints;

int ega_pal = FALSE;

unsigned char *getPage(int page)
{
    if (page <= 3)
    {
        return _pages[page];
    }
    else
    {
        switch (page)
        {
        case 0xFF:
            return _curPagePtr3;
        case 0xFE:
            return _curPagePtr2;
        default:
            return _pages[0];
        }
    }
}

unsigned char *Video_getPage(unsigned char page)
{
    return getPage(page);
}

void Video_changePagePtr1(uint8_t pageID) {
	// debug(DBG_VIDEO, "Video::changePagePtr1(%d)", pageID);
	_curPagePtr1 = getPage(pageID);
}

void Video_Init(int nula,int hdmi, int ega)
{
    int flags = BS_INIT_NORMAL;
    if (nula)
    {
        flags |= BS_INIT_NULA;
    }
    if (hdmi)
    {
        flags |= BS_INIT_RGB2HDMI;
    }
	
	ega_pal = ega;

    beebScreen_Init(2,flags);
    beebScreen_SetBuffer(vidBuffer,BS_BUFFER_FORMAT_8BPP,320,200);
    beebScreen_SetGeometry(160,200,TRUE);
    beebScreen_UseDefaultScreenBases();

    // Temporary test pattern
    // for(int i=0;i<64000*4;i++)
    // {
    //     vidBuffer[i]=(i/320)&15;
    // }
    _pages[0]=vidBuffer;
    _pages[1]=vidBuffer+64000;
    _pages[2]=vidBuffer+64000*2;
    _pages[3]=vidBuffer+64000*3;

    _curPagePtr3= getPage(2);
    _curPagePtr2= getPage(1);

    Video_changePagePtr1(0xfe);

    _interpTable[0] = 0x4000;

	for (int i = 1; i < 0x400; ++i) {
		_interpTable[i] = 0x4000 / i;
	}
}

void Video_SetDataPtr(unsigned char *dataPtr,int offset)
{
    _pData.data = dataPtr;
    _pData.ptr = offset;
}

unsigned char fetchByte()
{
    return _pData.data[_pData.ptr++];
}

Point vertices[MAX_POINTS];

void readVertices(uint16_t zoom)
{
	int bbw = fetchByte() * zoom / 64;
	int bbh = fetchByte() * zoom / 64;
	int numPoints = fetchByte();
	polygon_bbh = bbh;
	polygon_bbw = bbw;
	polygon_numPoints = numPoints;
	// assert((numPoints & 1) == 0 && numPoints < MAX_POINTS);

	//Read all points, directly from bytecode segment
	for (int i = 0; i < numPoints; ++i) 
    {
		Point *pt = &vertices[i];
		pt->x = fetchByte() * zoom / 64;
		pt->y = fetchByte() * zoom / 64;
	}
}

typedef void (*DrawLine)(short x1, short x2, unsigned char col);

int _hliney;

int32_t calcStep(const Point p1, const Point p2, unsigned short *dy) {
	*dy = p2.y - p1.y;
	return (p2.x - p1.x) * _interpTable[*dy] * 4;
}

void drawPoint(unsigned char color, short x, short y) {
    if (x >= 0 && x <= 319 && y >= 0 && y <= 199) {
        _curPagePtr1[y * 320 + x] = color;
    }
}


void Video_drawLineN(short x1, short x2, unsigned char color) {
	unsigned char *p;
    if (x1 <= x2) {
		x1&=0x1fe;
		x2&=0x1fe;
		p = &_curPagePtr1[_hliney * 320 + x1];
        for (short x = x1; x <= x2; ++x) {
			*p++ = color;
		}
	}
    else
    {
		x2&=0x1fe;
		x1&=0x1fe;
		p = &_curPagePtr1[_hliney * 320 + x2];
        for (short x = x2; x <= x1; ++x) {
			*p++ = color;
        }
    }
}

void Video_drawLineP(short x1, short x2, unsigned char color) {
	unsigned char *s;
	unsigned char *p;
    if (x1 <= x2) {
		x1&=0x1fe;
		x2&=0x1fe;
		s = &_pages[0][_hliney * 320 + x1];
		p = &_curPagePtr1[_hliney * 320 + x1];	
        for (short x = x1; x <= x2; ++x) {
			*p++ = *s++;
        }
    }
    else
    {
		x2&=0x1fe;
		x1&=0x1fe;
		s = &_pages[0][_hliney * 320 + x2];
		p = &_curPagePtr1[_hliney * 320 + x2];
        for (short x = x2; x <= x1; ++x) {
			*p++ = *s++;
        }
    }
}

void Video_drawLineBlend(short x1, short x2, unsigned char color) 
{
	unsigned char *p;
    if (x1 <= x2)
    {
		x1&=0x1fe;
		x2&=0x1fe;
		p = &_curPagePtr1[_hliney * 320 + x1];
        for(short x = x1; x <= x2; ++x)
        {
			*p++ = (*p &0x7) | 0x8;
        }
    }
    else
    {
		x2&=0x1fe;
		x1&=0x1fe;
		p = &_curPagePtr1[_hliney * 320 + x2];
        for(short x = x2; x <= x1; ++x)
        {
			*p++ = (*p &0x7) | 0x8;
        }
    }
}

void fillPolygon(unsigned short color, unsigned short zoom, const Point pt) {

	if (polygon_bbw == 0 && polygon_bbh == 1 && polygon_numPoints == 4) {
		drawPoint(color, pt.x, pt.y);

		return;
	}
	
	int16_t x1 = pt.x - polygon_bbw / 2;
	int16_t x2 = pt.x + polygon_bbw / 2;
	int16_t y1 = pt.y - polygon_bbh / 2;
	int16_t y2 = pt.y + polygon_bbh / 2;

	if (x1 > 319 || x2 < 0 || y1 > 199 || y2 < 0)
		return;

	_hliney = y1;
	
	unsigned short i, j;
	i = 0;
	j = polygon_numPoints - 1;
	
	x2 = vertices[i].x + x1;
	x1 = vertices[j].x + x1;

	++i;
	--j;

	DrawLine drawFct;
	if (color < 0x10) {
		drawFct = &Video_drawLineN;
	} else if (color > 0x10) {
		drawFct = &Video_drawLineP;
	} else {
		drawFct = &Video_drawLineBlend;
	}

	int cpt1 = x1 << 16;
	int cpt2 = x2 << 16;

	while (1) {
		polygon_numPoints -= 2;
		if (polygon_numPoints == 0) {
			break;
		}
		uint16_t h;
		int32_t step1 = calcStep(vertices[j + 1], vertices[j], &h);
		int32_t step2 = calcStep(vertices[i - 1], vertices[i], &h);

		++i;
		--j;

		cpt1 = (cpt1 & 0xFFFF0000) | 0x7FFF;
		cpt2 = (cpt2 & 0xFFFF0000) | 0x8000;

		if (h == 0) {	
			cpt1 += step1;
			cpt2 += step2;
		} else {
			for (; h != 0; --h) {
				if (_hliney >= 0) {
					x1 = cpt1 >> 16;
					x2 = cpt2 >> 16;
					if (x1 <= 319 && x2 >= 0) {
						if (x1 < 0) x1 = 0;
						if (x2 > 319) x2 = 319;
						drawFct(x1, x2, color);
					}
				}
				cpt1 += step1;
				cpt2 += step2;
				++_hliney;					
				if (_hliney > 199) return;
			}
		}
	}
}

void readAndDrawPolygonHierarchy(unsigned short zoom, const Point pgc) {

	Point pt;
	pt.x = pgc.x - fetchByte() * zoom / 64;
	pt.y = pgc.y - fetchByte() * zoom / 64;

	int16_t childs = fetchByte();
	// debug(DBG_VIDEO, "Video::readAndDrawPolygonHierarchy childs=%d", childs);

	for ( ; childs >= 0; --childs) {

		uint16_t off = (fetchByte()<<8)+fetchByte();

		Point po;
		po.x = pt.x + fetchByte() * zoom / 64;
		po.y = pt.y + fetchByte() * zoom / 64;

		uint16_t color = 0xFF;
		uint16_t _bp = off;
		off &= 0x7FFF;

		if (_bp & 0x8000) {
			color = fetchByte() & 0x7F;
			fetchByte();
		}

		int bak = _pData.ptr;
		_pData.ptr = off * 2;


		Video_readAndDrawPolygon(color, zoom, po);


		_pData.ptr = bak;
	}

}


void Video_readAndDrawPolygon(uint8_t color, uint16_t zoom, Point pt) 
{

	uint8_t i = fetchByte();

	//This is 
	if (i >= 0xC0) {	// 0xc0 = 192

		// WTF ?
		if (color & 0x80) {   //0x80 = 128 (1000 0000)
			color = i & 0x3F; //0x3F =  63 (0011 1111)   
		}

		// pc is misleading here since we are not reading bytecode but only
		// vertices informations.
		readVertices(zoom);

		fillPolygon(color, zoom, pt);

	} else {
		i &= 0x3F;  //0x3F = 63
		if (i == 1) {
			// warning("Video::readAndDrawPolygon() ec=0x%X (i != 2)", 0xF80);
		} else if (i == 2) {
			readAndDrawPolygonHierarchy(zoom, pt);

		} else {
			// warning("Video::readAndDrawPolygon() ec=0x%X (i != 2)", 0xFBB);
		}
	}
}

void drawChar(unsigned char character, unsigned short x, unsigned short y, unsigned char color, unsigned char *buf) {
	if (x <= 39 && y <= 192) {
		
		const unsigned char *ft = Video_font + (character - ' ') * 8;

		unsigned char *p = buf + x * 8 + y * 320;

		for (int j = 0; j < 8; ++j) {
			uint8_t ch = ft[j];
			for (int i = 0; i < 8; ++i,ch<<=1) 
            {
				if (ch & 0x80) 
                {
                    p[i]=color;
                }
			}
			p += 320;
		}
	}
}

void Video_drawString(unsigned char color, unsigned short x, unsigned short y, unsigned short stringId) {

	const StrEntry *se = Video_stringsTableEng;

	//Search for the location where the string is located.
	while (se->id != END_OF_STRING_DICTIONARY && se->id != stringId) 
		++se;
	
	// debug(DBG_VIDEO, "drawString(%d, %d, %d, '%s')", color, x, y, se->str);

	//Not found
	if (se->id == END_OF_STRING_DICTIONARY)
		return;
	

    //Used if the string contains a return carriage.
	unsigned short xOrigin = x;
	int len = strlen(se->str);
	for (int i = 0; i < len; ++i) {

		if (se->str[i] == '\n') {
			y += 8;
			x = xOrigin;
			continue;
		} 
		
		drawChar(se->str[i], x, y, color, _curPagePtr1);
		x++;
		
	}
}

void Video_fillPage(unsigned char pageId, unsigned char color) {
	// debug(DBG_VIDEO, "Video::fillPage(%d, %d)", pageId, color);
	uint8_t *p = getPage(pageId);

	// Since a palette indice is coded on 4 bits, we need to duplicate the
	// clearing color to the upper part of the byte.
	uint8_t c = color;

	memset(p, c, 64000);
}

void Video_copyPage(unsigned char srcPageId, unsigned char dstPageId, short vscroll) {

	// debug(DBG_VIDEO, "Video::copyPage(%d, %d)", srcPageId, dstPageId);

	if (srcPageId == dstPageId)
		return;

	uint8_t *p;
	uint8_t *q;

	if (srcPageId >= 0xFE || !((srcPageId &= 0xBF) & 0x80)) {
		p = getPage(srcPageId);
		q = getPage(dstPageId);
		memcpy(q, p, 64000);
			
	} else {
		p = getPage(srcPageId & 3);
		q = getPage(dstPageId);
		if (vscroll >= -199 && vscroll <= 199) {
			uint16_t h = 200;
			if (vscroll < 0) {
				h += vscroll;
				p += -vscroll * 320;
			} else {
				h -= vscroll;
				q += vscroll * 320;
			}
			memcpy(q, p, h * 320);
		}
	}
}

void Video_copyPage2(const uint8_t *src) {
	// debug(DBG_VIDEO, "Video::copyPage()");
	unsigned char *dst = _pages[0];
	int h = 200;
	while (h--) {
		int w = 40;
		while (w--) {
			uint8_t p[] = {
				*(src + 8000 * 3),
				*(src + 8000 * 2),
				*(src + 8000 * 1),
				*(src + 8000 * 0)
			};
			for(int j = 0; j < 4; ++j) 
            {
				uint8_t acc = 0;
				for (int i = 0; i < 4; ++i) {
					acc <<= 1;
					acc |= (p[i] & 0x80) ? 1 : 0;
					p[i] <<= 1;
				}
				*dst++ = acc;
			}
			for(int j = 0; j < 4; ++j) 
            {
				uint8_t acc = 0;
				for (int i = 0; i < 4; ++i) {
					acc <<= 1;
					acc |= (p[i] & 0x80) ? 1 : 0;
					p[i] <<= 1;
				}
				*dst++ = acc;
			}
			++src;
		}
	}
}

void Video_updateDisplay(unsigned char pageId)
{
	if (pageId != 0xFE) {
		if (pageId == 0xFF) {
			unsigned char *tmp = _curPagePtr2;
			_curPagePtr2 = _curPagePtr3;
			_curPagePtr3 = tmp;
		} else {
			_curPagePtr2 = getPage(pageId);
		}
	}
}