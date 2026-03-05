// bsScreenShot.c
#include "bsScreenShot.h"
#include <stdio.h>
#include <string.h>

int screenIndex = 1;
extern int bsNula;
extern int bsScreenWidth;
extern int bsScreenHeight;
extern int bsMode;
extern int bsCurrentFrame;
extern int bsScreenBase[2];

int screenScale[] = {8,4,2,8,8,4,2,1};

char pathConvert[256];
char oscliBuffer[256];

void beebScreen_ScreenShot(const char *pathTemplate)
{
    int screenSize = bsScreenHeight * (bsScreenWidth >> screenScale[bsMode]);

    char *s=(char *)pathTemplate;
    char *d=pathConvert;
    while(*s)
    {
        if (*s=='%')
        {
            s++;
            switch(*s++)
            {
            case 'M':
                strcpy(d,bsNula?"NULA":"BEEB");
                d+=4;
                break;
            case 'm':
                *d++=bsNula?'N':'B';
                break;
            case 'I':
                sprintf(d,"%02d",screenIndex);
                d+=2;
                break;
            case 'i':
                sprintf(d,"%d",screenIndex);
                d+=(screenIndex<10)?1:2;
                break;
            case '%':
                *d++='%';
                break;
            }
        }
        else
        {
            *d++=*s++;
        }
    }
    *d=0;
    sprintf(oscliBuffer,"SAVE %s FFFF%04x+%x",pathConvert,bsScreenBase[bsCurrentFrame],screenSize);
    screenIndex++;
}