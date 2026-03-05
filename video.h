#ifndef _VIDEO_H
#define _VIDEO_H

typedef struct Point {
    int x,y;
} Point;

extern int ega_pal;

void Video_Init(int nula,int hdmi, int ega);
void Video_SetDataPtr(unsigned char *dataPtr,int offset);
void Video_readAndDrawPolygon(uint8_t color, uint16_t zoom, Point pt);
void Video_fillPage(unsigned char pageId, unsigned char color);
unsigned char *Video_getPage(unsigned char page);
void Video_copyPage(unsigned char srcPageId, unsigned char dstPageId, short vscroll);
void Video_copyPage2(const uint8_t *src);
void Video_updateDisplay(unsigned char pageId);

#endif